/* OpenMagicalRacingTour: native Audio64 sound library (US V1.001).
 *
 * Replaces the low-level Audio64 ac_ hardware seam (acSystemInstallDriver,
 * acSystemShutdown, acSendCommand, acDigiGetCurrentReadPosition, acIntInstall,
 * acIntUninstall, acIntHandler, acG2, acDma) with Katana's native voice and
 * mixer API (kr_voice.h / kr_mixer.h).
 *
 * Retires AUDIO64.DRV, AICA MMIO registers, the AICA command ring / doorbell,
 * SB_FFST polling, and AICA 0xB20 interrupts while keeping Audio64's pure-software
 * amBank / amHeap / amSound / amStream layer and the game's voice-end (0x8C0D2560)
 * and stream-refill (0x8C0D4160) callbacks working unchanged.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "kr/kr_lib.h"
#include "kr/kr_mixer.h"
#include "kr/kr_state.h"
#include "kr/kr_voice.h"

#include <stdio.h>
#include <string.h>

#define AC_SYS_STRUCT    0x8C1A67A4u    /* Audio64 AC_SYSTEM_STRUCT (116 bytes) */
#define AC_DRIVER_UP     0x8C191484u    /* 1 once acSystemInstallDriver succeeds */
#define AC_DMA_ALT       0x8C191440u    /* acDmaInstallAlt's single callback slot */
#define AC_USER_CB       0x8C19144Cu    /* channel event callback (amSound/amStream) */
#define AC_INT_HANDLER   0x8C191450u
#define AC_INT_REG_FN    0x8C191454u
#define AC_INT_UNREG_FN  0x8C191458u
#define AC_INT_COUNT     0x8C191460u
#define AC_INT_MODE      0x8C191464u
#define AC_INT_VBL_HNDL  0x8C191468u
#define AC_INT_SKIP_LIM  0x8C19146Cu
#define AC_INT_SKIP_CUR  0x8C191470u
#define AC_INT_IRQ_HNDL  0x8C1A67BCu

#define CALL_ON_EVENT    0x8C0489E8u    /* syChainAddHandler(event, fn, prio, arg) */
#define CALL_NO_MORE     0x8C048CF0u    /* syChainDeleteHandler(handle) */
#define EVERY_FRAME      0x900u
#define ON_VBLANK        0x8C0DAF40u    /* mrt_sound_vblank, by native/sound-us-v1.001.csv */
#define FIRST_FREE_OFF   0x00030040u    /* AUDIO64 1.90b.1 first free sound RAM offset */

static struct {
    uint32_t vblank_handle;
    uint16_t base_pitch[KR_VOICES];
    uint32_t pending_mark[KR_VOICES];   /* an Audio64 request that preceded key-on */
    int installed;
    int int_installed;
    unsigned unknown_diag;
} sound;

static int state_registered;

static void register_state(void) {
    if (!state_registered) {
        kr_state_block("mrt-sound", &sound, sizeof sound, KR_STATE_GAME);
        state_registered = 1;
    }
}

__attribute__((constructor))
static void init_sound_state(void) {
    register_state();
}

static uint16_t offset_pitch(uint16_t base, uint32_t fns_off, uint32_t oct_off) {
    uint32_t fns = (base & 0x3FFu) + (fns_off & 0x3FFu);
    uint32_t oct = (base >> 11) + oct_off;
    if (fns >= 0x400u) {
        fns -= 0x400u;
        oct += 1u;
    }
    return (uint16_t)(((oct & 0xFu) << 11) | (fns & 0x3FFu));
}

static void restore_base_pitch(unsigned ch) {
    if (ch >= KR_VOICES) return;
    struct kr_voice_now v;
    kr_voice_look(ch, &v);
    if (!v.length) return;
    uint16_t p = sound.base_pitch[ch];
    kr_voice_pitch(ch, (int)(p >> 11), p & 0x3FFu);
}

static void mix_cd_defaults(void) {
    kr_mixer_cd_send(0, 0);
    kr_mixer_cd_pan(0x0F, 0x1F);
}

/* 0x8C0DD522: acSystemInstallDriver(driver, size, max_voices) -> 1 on success */
void mrt_sound_install_driver(kr_ctx *c) {
    uint32_t driver = c->r[4], size = c->r[5], max_voices = c->r[6];
    register_state();
    if (!driver || !size || (max_voices != 32u && max_voices != 64u)) {
        c->r[0] = 0;
        return;
    }

    memset(sound.base_pitch, 0, sizeof sound.base_pitch);
    memset(sound.pending_mark, 0, sizeof sound.pending_mark);
    sound.installed = 1;
    sound.unknown_diag = 0;

    kr_voice_end();
    kr_mixer_master_volume(15u);
    mix_cd_defaults();

    kr_write32(c, AC_SYS_STRUCT + 0x00u, 0xA0702C00u);
    kr_write32(c, AC_SYS_STRUCT + 0x04u, 0xA0800000u);
    kr_write32(c, AC_SYS_STRUCT + 0x08u, 0xA0800000u + FIRST_FREE_OFF);
    kr_write32(c, AC_SYS_STRUCT + 0x0Cu, 0xA080B200u);
    kr_write32(c, AC_SYS_STRUCT + 0x14u, 0xA080B400u);
    kr_write32(c, AC_SYS_STRUCT + 0x1Cu, 0xA08014A8u);
    kr_write32(c, AC_SYS_STRUCT + 0x20u, 0x000014A8u);
    kr_write32(c, AC_SYS_STRUCT + 0x64u, 0xA07028BCu);
    kr_write32(c, AC_SYS_STRUCT + 0x68u, 0xA07028B4u);
    kr_write32(c, AC_SYS_STRUCT + 0x70u, max_voices);
    kr_write32(c, AC_DRIVER_UP, 1u);
    c->r[0] = 1u;
}

/* 0x8C0DBABA: acIntUninstall() */
void mrt_sound_int_uninstall(kr_ctx *c) {
    if (sound.vblank_handle) {
        kr_lib_call(c, CALL_NO_MORE, sound.vblank_handle, 0u, 0u, 0u);
        sound.vblank_handle = 0;
    }
    sound.int_installed = 0;
    kr_write32(c, AC_USER_CB, 0u);
    kr_write32(c, AC_INT_HANDLER, 0u);
    kr_write32(c, AC_INT_REG_FN, 0u);
    kr_write32(c, AC_INT_UNREG_FN, 0u);
    kr_write32(c, AC_INT_COUNT, 0u);
    kr_write32(c, AC_INT_MODE, 0u);
    kr_write32(c, AC_INT_VBL_HNDL, 0u);
    kr_write32(c, AC_INT_IRQ_HNDL, 0u);
    c->r[0] = 0u;
}

/* 0x8C0DBAFA: acIntInstall() -> 1 on success */
void mrt_sound_int_install(kr_ctx *c) {
    register_state();
    if (sound.vblank_handle) {
        kr_lib_call(c, CALL_NO_MORE, sound.vblank_handle, 0u, 0u, 0u);
        sound.vblank_handle = 0;
    }
    sound.vblank_handle = kr_lib_call(c, CALL_ON_EVENT, EVERY_FRAME, ON_VBLANK, 112u, 0x64646464u);
    sound.int_installed = sound.vblank_handle != 0;
    kr_write32(c, AC_INT_VBL_HNDL, sound.vblank_handle);
    kr_write32(c, AC_INT_IRQ_HNDL, sound.vblank_handle);
    kr_write32(c, AC_INT_COUNT, 0u);
    kr_write32(c, AC_INT_SKIP_LIM, 1u);
    kr_write32(c, AC_INT_SKIP_CUR, 0u);
    c->r[0] = sound.int_installed ? 1u : 0u;
}

/* 0x8C0DD15E: acSystemShutdown() -> 1 */
void mrt_sound_shutdown(kr_ctx *c) {
    mrt_sound_int_uninstall(c);
    kr_voice_end();
    sound.installed = 0;
    memset(sound.base_pitch, 0, sizeof sound.base_pitch);
    memset(sound.pending_mark, 0, sizeof sound.pending_mark);
    /* acSystemShutdown releases the alternate DMA callback. Otherwise the
     * game's next Audio64 init (after a movie) rejects a second install. */
    kr_write32(c, AC_DMA_ALT, 0u);
    kr_write32(c, AC_DRIVER_UP, 0u);
    c->r[0] = 1u;
}

/* 0x8C0DAF40: VBLANK voice-marker callback pump (replaces AICA 0xB20 ring polling). */
void mrt_sound_vblank(kr_ctx *c) {
    if (!sound.installed || !sound.int_installed) return;
    if (kr_mixer_active()) kr_mixer_render(kr_audio_tick());
    uint32_t cb = kr_read32(c, AC_USER_CB);
    for (int ch; (ch = kr_voice_come()) >= 0;) {
        if (cb) kr_lib_call(c, cb, (uint32_t)ch, 0u, 0u, 0u);
    }
}

/* 0x8C0DB120: acDigiGetCurrentReadPosition(ch, out_ptr) -> 1 on success */
void mrt_sound_get_position(kr_ctx *c) {
    uint32_t ch = c->r[4], out = c->r[5];
    if (!sound.installed || ch >= KR_VOICES || !out) {
        if (out) kr_write32(c, out, 0u);
        c->r[0] = 0u;
        return;
    }
    kr_write32(c, out, kr_voice_position(ch));
    c->r[0] = 1u;
}

/* The game submits open, group stop, mark, group start for its streams.
 * kr_voice_mark applies to a running voice and key-on clears the old marker.
 * Hold a pre-start request in the adapter until this specific channel starts.
 * Later half-buffer callbacks set their next marker on the already live voice. */
static void mark_sample(unsigned ch, uint32_t sample) {
    if (ch >= KR_VOICES) return;
    struct kr_voice_now v;
    kr_voice_look(ch, &v);
    sound.pending_mark[ch] = 0;
    if (v.playing) kr_voice_mark(ch, sample);
    else if (sample <= v.length) sound.pending_mark[ch] = sample;
}

static void apply_marker(unsigned ch, uint32_t explicit_mark) {
    if (ch >= KR_VOICES) return;
    uint32_t sample = explicit_mark ? explicit_mark : sound.pending_mark[ch];
    sound.pending_mark[ch] = 0;
    if (sample) kr_voice_mark(ch, sample);
}

/* 0x8C0DB310: acSendCommand(pkt_ptr) -> 1 on success
 * Implements AUDIO64 1.90b.1 request semantics (4-bit DISDL in 0x96 / 0xAD,
 * relative pitch offset 0x98, master volume 0x81, DSP bank 0x9A/0x9B no-ops). */
void mrt_sound_send_command(kr_ctx *c) {
    uint32_t pkt_addr = c->r[4];
    if (!sound.installed || !pkt_addr) {
        c->r[0] = 0u;
        return;
    }
    uint32_t words[4];
    uint8_t packet[16];
    for (unsigned i = 0; i < 4u; i++) words[i] = kr_read32(c, pkt_addr + i * 4u);
    memcpy(packet, words, sizeof packet);

    unsigned channel = packet[2];
    if (kr_mixer_active()) kr_mixer_render(kr_audio_tick());

    switch (packet[0]) {
    case 0x35:
        kr_voice_disc_level(packet[2], packet[3]);
        break;
    case 0x36:
        kr_voice_disc_side(packet[2], packet[3]);
        break;
    case 0x3E:
        mix_cd_defaults();
        kr_mixer_cd_send(15, 15);
        break;
    case 0x81:
        kr_mixer_master_volume((packet[2] >> 4) & 0xFu);
        break;
    case 0x90: {
        unsigned pitch = ((unsigned)packet[13] << 8) | packet[14];
        if (channel < KR_VOICES) {
            sound.base_pitch[channel] = (uint16_t)pitch;
            sound.pending_mark[channel] = 0;
        }
        kr_voice_open(channel, words[1], words[2], packet[12], (int)(pitch >> 11), pitch);
        break;
    }
    case 0x91:
        if (channel < KR_VOICES) {
            sound.base_pitch[channel] = 0;
            sound.pending_mark[channel] = 0;
        }
        kr_voice_close(channel);
        break;
    case 0x92:
        mark_sample(channel, words[1]);
        break;
    case 0x93:
        restore_base_pitch(channel);
        kr_voice_start(channel, (words[2] & 1u) != 0, words[3] & 0xFFFFu, words[3] >> 16);
        apply_marker(channel, 0);
        break;
    case 0xAD:
        kr_voice_send(channel, packet[3] & 15u);
        kr_voice_side(channel, packet[4]);
        restore_base_pitch(channel);
        kr_voice_start(channel, words[3] != 0, words[3] & 0xFFFFu, words[3] >> 16);
        apply_marker(channel, words[2] & 0xFFFFu);
        break;
    case 0x94:
        if (channel < KR_VOICES) sound.pending_mark[channel] = 0;
        kr_voice_stop(channel);
        break;
    case 0x95:
        break;                          /* 1.90b.1 DSP effect send (unmodelled DSP) */
    case 0x96:
        kr_voice_send(channel, packet[3] & 15u);
        break;
    case 0x97:
        kr_voice_side(channel, packet[3]);
        break;
    case 0x98:
        if (channel < KR_VOICES) {
            uint16_t p = offset_pitch(sound.base_pitch[channel], words[1], words[2]);
            kr_voice_pitch(channel, (int)(p >> 11), p & 0x3FFu);
        }
        break;
    case 0x9A:
    case 0x9B:
        break;                          /* DSP program / output mix banks */
    case 0x30:
        if (words[2] <= 0xFFFFu) kr_voice_loop(channel, words[1], words[2]);
        break;
    case 0xAC:
        if (channel < KR_VOICES)
            sound.base_pitch[channel] = (uint16_t)(((words[2] & 0xFu) << 11) | (words[1] & 0x3FFu));
        kr_voice_pitch(channel, (int)words[2], words[1]);
        break;
    case 0x9C:
    case 0x9D: {
        uint64_t mask = ((uint64_t)words[1] << 32) | words[2];
        for (unsigned i = 0; i < KR_VOICES; i++, mask >>= 1) {
            if (!(mask & 1u)) continue;
            if (packet[0] == 0x9C) {
                restore_base_pitch(i);
                kr_voice_start_again(i, packet[2] & 1u);
                apply_marker(i, 0);
            } else {
                sound.pending_mark[i] = 0;
                kr_voice_stop(i);
            }
        }
        break;
    }
    default:
        if (sound.unknown_diag < 8u) {
            sound.unknown_diag++;
            fprintf(stderr, "mrt-sound: unhandled Audio64 request 0x%02x\n", (unsigned)packet[0]);
        }
        break;
    }
    c->r[0] = 1u;
}

/* 0x8C0DB46A: acG2Fill(dst, byte_val, size) -> 1 */
void mrt_sound_g2_fill(kr_ctx *c) {
    uint32_t dst = c->r[4], val = c->r[5] & 0xFFu, size = c->r[6];
    if (!dst || size < 4u || (size & 3u) || (dst & 3u)) {
        c->r[0] = 0u;
        return;
    }
    void *p = kr_voice_edit(dst, size);
    if (p) memset(p, (int)val, size);
    c->r[0] = 1u;
}

/* 0x8C0DB5A8: acG2Read(dst, src, size) -> 1 */
void mrt_sound_g2_read(kr_ctx *c) {
    uint32_t dst = c->r[4], src = c->r[5], size = c->r[6];
    if (!dst || !src || size < 4u || (size & 3u) || (src & 3u)) {
        c->r[0] = 0u;
        return;
    }
    const uint8_t *p = (const uint8_t *)kr_voice_view(src, size);
    for (uint32_t i = 0; i < size; i += 4u) {
        uint32_t w = 0;
        if (p) memcpy(&w, p + i, 4u);
        kr_write32(c, dst + i, w);
    }
    c->r[0] = 1u;
}

/* 0x8C0DB6CE: acG2ReadLong(src, out_ptr) -> 1 */
void mrt_sound_g2_read_long(kr_ctx *c) {
    uint32_t src = c->r[4], out = c->r[5];
    if (!src || !out || (src & 3u)) {
        c->r[0] = 0u;
        return;
    }
    const void *p = kr_voice_view(src, 4u);
    uint32_t w = 0;
    if (p) memcpy(&w, p, 4u);
    kr_write32(c, out, w);
    c->r[0] = 1u;
}

/* 0x8C0DB81C: acG2WriteLong(dst, val) -> 1 */
void mrt_sound_g2_write_long(kr_ctx *c) {
    uint32_t dst = c->r[4], val = c->r[5];
    if (!dst || (dst & 3u)) {
        c->r[0] = 0u;
        return;
    }
    void *p = kr_voice_edit(dst, 4u);
    if (p) memcpy(p, &val, 4u);
    c->r[0] = 1u;
}

/* 0x8C0DB8DE: acG2Write(dst, src, size) -> 1 */
void mrt_sound_g2_write(kr_ctx *c) {
    uint32_t dst = c->r[4], src = c->r[5], size = c->r[6];
    if (!dst || !src || size < 4u || (size & 3u) || (dst & 3u)) {
        c->r[0] = 0u;
        return;
    }
    uint8_t *p = (uint8_t *)kr_voice_edit(dst, size);
    if (p) {
        for (uint32_t i = 0; i < size; i += 4u) {
            uint32_t w = kr_read32(c, src + i);
            memcpy(p + i, &w, 4u);
        }
    }
    c->r[0] = 1u;
}

void mrt_sound_ok(kr_ctx *c) { c->r[0] = 1u; }
void mrt_sound_noop(kr_ctx *c) { (void)c; }
