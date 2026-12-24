/* OpenMagicalRacingTour's port: high-level sound system, bank/stream loaders, and mixer.
 *
 * Covers PCM/KAT/SNC bank loading, stereo/mono pan routing, logarithmic volume mixing,
 * per-frame sound update, voice stealing, and commentary streams (0x8C0D4480..0x8C0D56A0).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "b7_sound.h"

/* Rodata asset filenames and paths in 1ST_READ.BIN */
#define STR_PCM_SMALLLOOP       0x8C11CDD0u
#define STR_PCM_GOLD            0x8C11CDE0u
#define STR_PCM_SILVER          0x8C11CDECu
#define STR_PCM_GOLDLOOP        0x8C11CDF8u
#define STR_PCM_SILVERLOOP      0x8C11CE08u
#define STR_PCM_INTRO22         0x8C11CE18u
#define STR_PCM_JMC027          0x8C11CE24u
#define STR_DIR_ROOT            0x8C11CE30u /* "\\" */
#define STR_PCM_JMC031          0x8C11CE34u
#define STR_PCM_JMC032          0x8C11CE40u
#define STR_PCM_JMC033          0x8C11CE4Cu
#define STR_PCM_JMC034          0x8C11CE58u
#define STR_PCM_JMC035          0x8C11CE64u
#define STR_KAT_AMDSP           0x8C11CE70u
#define STR_KAT_GENERAL         0x8C11CE7Cu
#define STR_SNC_GENERAL         0x8C11CE88u

#define CB_VOICE_STREAM_DONE    0x8C0D53E0u
#define FN_PLAY_CDDA_TRACK      0x8C0D66E0u

/* ---- Stream & bank loading helpers (0x8C0D4480..0x8C0D4FA4) ---------------------------------- */

/* 0x8C0D4480: allocate streaming buffers (32 KB AICA + 64 KB RAM) for voice commentary */
static void sound_alloc_voice_stream_bufs(kr_ctx *c, uint32_t out_ram_addr,
                                          uint32_t out_size_addr, uint32_t out_aica_addr) {
    ENTER(0x8c0d4480u);
    FRAME(24);
    b7_snd_stream_set_chunk(c, 0x8000u);
    *EDIT(uint32_t, out_size_addr) = 0x10000u;

    uint32_t ok;
    ON_STACK(4) {
        *EDIT(uint32_t, c->r[15]) = 0u;
        c->r[4] = out_aica_addr;
        c->r[5] = 0x8000u;
        c->r[6] = 32u;
        c->r[7] = 2u;
        CALL(LIB_AM_HEAP_ALLOC);
        ok = c->r[0];
    }
    if (ok != 0u) {
        c->r[4] = *VIEW(uint32_t, out_size_addr);
        CALL(LIB_SY_MALLOC);
        *EDIT(uint32_t, out_ram_addr) = c->r[0];
    }
}
PORT(8c0d4480) { sound_alloc_voice_stream_bufs(c, c->r[5], c->r[6], c->r[7]); }

/* 0x8C0D4500: load a PCM file into 32 KB-aligned RAM and allocate a 64 KB AICA stream buffer */
static void sound_load_pcm_file(kr_ctx *c, uint32_t filename, uint32_t out_ram_addr,
                                uint32_t out_size_addr, uint32_t out_aica_addr) {
    ENTER(0x8c0d4500u);
    FRAME(40);
    b7_snd_stream_set_chunk(c, 0x10000u);
    c->r[4] = filename;
    c->r[5] = out_size_addr;
    CALL(LIB_AM_FILE_GET_SIZE);
    if (c->r[0] == 0u) return;

    uint32_t sz = *VIEW(uint32_t, out_size_addr);
    uint32_t q = b7_call_udivsi3(c, sz, 0x8000u);
    uint32_t rem = sz - q * 0x8000u;
    if (rem != 0u) {
        sz += 0x8000u - rem;
        *EDIT(uint32_t, out_size_addr) = sz;
    }

    c->r[4] = *VIEW(uint32_t, out_size_addr);
    CALL(LIB_SY_MALLOC);
    uint32_t ram = c->r[0];
    *EDIT(uint32_t, out_ram_addr) = ram;
    if (ram == 0u) return;

    b7_call_memset(c, ram, 0u, *VIEW(uint32_t, out_size_addr));

    c->r[4] = filename;
    c->r[5] = *VIEW(uint32_t, out_ram_addr);
    CALL(LIB_AM_FILE_LOAD);
    if (c->r[0] == 0u) return;

    ON_STACK(4) {
        *EDIT(uint32_t, c->r[15]) = 0u;
        c->r[4] = out_aica_addr;
        c->r[5] = 0x10000u;
        c->r[6] = 32u;
        c->r[7] = 2u;
        CALL(LIB_AM_HEAP_ALLOC);
    }
}
PORT(8c0d4500) { sound_load_pcm_file(c, c->r[4], c->r[5], c->r[6], c->r[7]); }

/* 0x8C0D45E0: allocate a 64 KB AICA stream buffer for a preloaded PCM slot */
static void sound_alloc_pcm_aica_buf(kr_ctx *c, uint32_t out_aica_addr) {
    ENTER(0x8c0d45e0u);
    FRAME(16);
    b7_snd_stream_set_chunk(c, 0x10000u);
    ON_STACK(4) {
        *EDIT(uint32_t, c->r[15]) = 0u;
        c->r[4] = out_aica_addr;
        c->r[5] = 0x10000u;
        c->r[6] = 32u;
        c->r[7] = 2u;
        CALL(LIB_AM_HEAP_ALLOC);
    }
}
PORT(8c0d45e0) { sound_alloc_pcm_aica_buf(c, c->r[7]); }

/* 0x8C0D4640: preload resident menu/trophy/intro PCM streams (slots 0..6) */
static void sound_preload_pcm_streams(kr_ctx *c) {
    ENTER(0x8c0d4640u);
    FRAME(32);
    c->r[4] = 0x186A0u;
    CALL(LIB_SY_MALLOC);
    *EDIT(uint32_t, MRT_SND_TMP_ALLOC_ADDR) = c->r[0];

    c->r[4] = 1u;
    CALL(LIB_SY_MALLOC);
    *EDIT(uint32_t, MRT_SND_DUMMY_ALLOC_ADDR) = c->r[0];

    static const uint32_t files[6] = {
        STR_PCM_SMALLLOOP, STR_PCM_GOLD, STR_PCM_SILVER,
        STR_PCM_GOLDLOOP, STR_PCM_SILVERLOOP, STR_PCM_INTRO22
    };
    ON_STACK(12) {
        for (uint32_t i = 0u; i < 6u; i++) {
            uint32_t base = MRT_SND_PCM_SLOTS_ADDR + i * MRT_SND_PCM_SLOT_STRIDE;
            sound_load_pcm_file(c, files[i], base, base + 4u, base + 8u);
        }

        CALL(FN_GET_LANGUAGE);
        uint32_t lang = c->r[0];
        c->r[4] = *VIEW(uint32_t, MRT_SND_LANG_DIRS_ADDR + (lang << 2));
        CALL(LIB_GDFS_CHANGE_DIR);

        uint32_t slot6 = MRT_SND_PCM_SLOTS_ADDR + 6u * MRT_SND_PCM_SLOT_STRIDE;
        sound_load_pcm_file(c, STR_PCM_JMC027, slot6, slot6 + 4u, slot6 + 8u);

        c->r[4] = STR_DIR_ROOT;
        CALL(LIB_GDFS_CHANGE_DIR);
    }

    uint32_t tmp = *VIEW(uint32_t, MRT_SND_TMP_ALLOC_ADDR);
    if (tmp != 0u) {
        c->r[4] = tmp;
        CALL(LIB_SY_FREE);
    }
    *EDIT(uint32_t, MRT_SND_TMP_ALLOC_ADDR) = 0u;
}
PORT(8c0d4640) { sound_preload_pcm_streams(c); }

/* 0x8C0D4920: free dynamic voice PCM slot 7 */
static void sound_free_slot7(kr_ctx *c) {
    ENTER(0x8c0d4920u);
    FRAME(12);
    uint32_t slot7 = MRT_SND_PCM_SLOTS_ADDR + 7u * MRT_SND_PCM_SLOT_STRIDE;
    uint32_t ram = *VIEW(uint32_t, slot7 + 0x00u);
    if (ram != 0u) {
        c->r[4] = ram;
        CALL(LIB_SY_FREE);
        *EDIT(uint32_t, slot7 + 0x00u) = 0u;
    }
    uint32_t aica = *VIEW(uint32_t, slot7 + 0x08u);
    if (aica != 0u) {
        c->r[4] = aica;
        CALL(LIB_AM_HEAP_FREE);
        *EDIT(uint32_t, slot7 + 0x08u) = 0u;
    }
    uint32_t stream = *VIEW(uint32_t, slot7 + 0x0Cu);
    if (stream != 0u) {
        b7_snd_stream_stop_and_free(c, stream);
        *EDIT(uint32_t, slot7 + 0x0Cu) = 0u;
    }
    *EDIT(uint32_t, slot7 + 0x04u) = 0u;
}
PORT(8c0d4920) { sound_free_slot7(c); }

/* 0x8C0D47C0: load a localized PCM clip into slot 7 */
static void sound_load_slot7_localized(kr_ctx *c, uint32_t filename) {
    ENTER(0x8c0d47c0u);
    FRAME(20);
    sound_free_slot7(c);

    CALL(FN_GET_LANGUAGE);
    c->r[4] = *VIEW(uint32_t, MRT_SND_LANG_DIRS_ADDR + (c->r[0] << 2));
    CALL(LIB_GDFS_CHANGE_DIR);

    uint32_t slot7 = MRT_SND_PCM_SLOTS_ADDR + 7u * MRT_SND_PCM_SLOT_STRIDE;
    ON_STACK(12) {
        sound_load_pcm_file(c, filename, slot7, slot7 + 4u, slot7 + 8u);
        c->r[4] = STR_DIR_ROOT;
        CALL(LIB_GDFS_CHANGE_DIR);
    }
}
PORT(8c0d47c0) { sound_load_slot7_localized(c, c->r[4]); }

/* 0x8C0D4840: load one of 5 random localized Jiminy victory clips (jmc031..035) into slot 7 */
static void sound_load_slot7_random_victory(kr_ctx *c) {
    ENTER(0x8c0d4840u);
    FRAME(44);
    static const uint32_t clips[5] = {
        STR_PCM_JMC031, STR_PCM_JMC032, STR_PCM_JMC033, STR_PCM_JMC034, STR_PCM_JMC035
    };
    sound_free_slot7(c);

    CALL(FN_GET_LANGUAGE);
    c->r[4] = *VIEW(uint32_t, MRT_SND_LANG_DIRS_ADDR + (c->r[0] << 2));
    CALL(LIB_GDFS_CHANGE_DIR);

    CALL(FN_MRT_RAND);
    int32_t r = (int32_t)c->r[0];
    int32_t pick = r - (r / 5) * 5;

    uint32_t slot7 = MRT_SND_PCM_SLOTS_ADDR + 7u * MRT_SND_PCM_SLOT_STRIDE;
    ON_STACK(12) {
        sound_load_pcm_file(c, clips[pick], slot7, slot7 + 4u, slot7 + 8u);
        c->r[4] = STR_DIR_ROOT;
        CALL(LIB_GDFS_CHANGE_DIR);
    }
}
PORT(8c0d4840) { sound_load_slot7_random_victory(c); }

/* 0x8C0D4980: reallocate AICA stream buffers for resident PCM slots 0..4 */
static void sound_realloc_pcm_aica_bufs(kr_ctx *c) {
    ENTER(0x8c0d4980u);
    FRAME(28);
    ON_STACK(12) {
        for (uint32_t i = 0u; i < 5u; i++) {
            uint32_t base = MRT_SND_PCM_SLOTS_ADDR + i * MRT_SND_PCM_SLOT_STRIDE;
            sound_alloc_pcm_aica_buf(c, base + 8u);
        }
    }
}
PORT(8c0d4980) { sound_realloc_pcm_aica_bufs(c); }

/* 0x8C0D4A60: free all 10 PCM stream slots (RAM, AICA, and active stream handles) */
static void sound_free_all_pcm_slots(kr_ctx *c) {
    ENTER(0x8c0d4a60u);
    FRAME(32);
    uint32_t slot = MRT_SND_PCM_SLOTS_ADDR;
    for (uint32_t i = 0u; i < MRT_SND_PCM_SLOT_COUNT; i++) {
        uint32_t ram = *VIEW(uint32_t, slot + 0x00u);
        if (ram != 0u) {
            c->r[4] = ram;
            CALL(LIB_SY_FREE);
            *EDIT(uint32_t, slot + 0x00u) = 0u;
        }
        uint32_t aica = *VIEW(uint32_t, slot + 0x08u);
        if (aica != 0u) {
            c->r[4] = aica;
            CALL(LIB_AM_HEAP_FREE);
            *EDIT(uint32_t, slot + 0x08u) = 0u;
        }
        uint32_t stream = *VIEW(uint32_t, slot + 0x0Cu);
        if (stream != 0u) {
            CALL(LIB_AC_G2_WAIT_FIFO);
            b7_snd_stream_stop_and_free(c, stream);
            *EDIT(uint32_t, slot + 0x0Cu) = 0u;
        }
        *EDIT(uint32_t, slot + 0x04u) = 0u;
        slot += MRT_SND_PCM_SLOT_STRIDE;
        if (i + 1u < MRT_SND_PCM_SLOT_COUNT) SPEND(35);
    }
}
PORT(8c0d4a60) { sound_free_all_pcm_slots(c); }

/* 0x8C0D4B80: stop all 10 PCM streams without freeing their buffers */
static void sound_stop_all_pcm_streams(kr_ctx *c) {
    ENTER(0x8c0d4b80u);
    FRAME(32);
    *EDIT(uint32_t, MRT_SND_STREAMS_LIVE_ADDR) = 0u;
    uint32_t slot = MRT_SND_PCM_SLOTS_ADDR;
    for (uint32_t i = 0u; i < MRT_SND_PCM_SLOT_COUNT; i++) {
        uint32_t stream = *VIEW(uint32_t, slot + 0x0Cu);
        if (stream != 0u) {
            CALL(LIB_AC_G2_WAIT_FIFO);
            b7_snd_stream_stop_and_free(c, stream);
            *EDIT(uint32_t, slot + 0x0Cu) = 0u;
        }
        slot += MRT_SND_PCM_SLOT_STRIDE;
        if (i + 1u < MRT_SND_PCM_SLOT_COUNT) SPEND(13);
    }
}
PORT(8c0d4b80) { sound_stop_all_pcm_streams(c); }

/* 0x8C0D4C00: query stereo mode flag (0=mono, 1=stereo) */
static uint32_t sound_get_stereo_mode(kr_ctx *c) {
    ENTER(0x8c0d4c00u);
    return *VIEW(uint32_t, MRT_SND_STEREO_MODE_ADDR);
}
PORT(8c0d4c00) { c->r[0] = sound_get_stereo_mode(c); }

/* 0x8C0D4C20: set stereo/mono mode and update CDDA + stream pan */
static void sound_set_stereo_mode(kr_ctx *c, uint32_t stereo) {
    ENTER(0x8c0d4c20u);
    FRAME(32);
    *EDIT(uint32_t, MRT_SND_STEREO_MODE_ADDR) = stereo;
    if (stereo == 0u) {
        c->r[4] = 0u;
        c->r[5] = 0u;
        CALL(LIB_AC_CD_SET_PAN);

        uint32_t slot = MRT_SND_PCM_SLOTS_ADDR;
        for (uint32_t i = 0u; i < MRT_SND_PCM_SLOT_COUNT; i++) {
            uint32_t stream = *VIEW(uint32_t, slot + 0x0Cu);
            if (stream != 0u) {
                CALL(LIB_AC_G2_WAIT_FIFO);
                c->r[4] = stream;
                c->r[5] = 127u;
                c->r[6] = 0u;
                CALL(LIB_AM_STREAM_SET_PAN);
            }
            slot += MRT_SND_PCM_SLOT_STRIDE;
            if (i + 1u < MRT_SND_PCM_SLOT_COUNT) SPEND(14);
        }

        uint32_t vs = *VIEW(uint32_t, MRT_SND_VSTREAM_HDL_ADDR);
        if (vs != 0u) {
            c->r[4] = vs;
            c->r[5] = 127u;
            c->r[6] = 0u;
            CALL(LIB_AM_STREAM_SET_PAN);
            c->r[4] = *VIEW(uint32_t, MRT_SND_VSTREAM_HDL_ADDR);
            c->r[5] = 127u;
            c->r[6] = 1u;
            CALL(LIB_AM_STREAM_SET_PAN);
        }
    } else {
        uint32_t slot = MRT_SND_PCM_SLOTS_ADDR;
        for (uint32_t i = 0u; i < MRT_SND_PCM_SLOT_COUNT; i++) {
            uint32_t stream = *VIEW(uint32_t, slot + 0x0Cu);
            if (stream != 0u) {
                CALL(LIB_AC_G2_WAIT_FIFO);
                c->r[4] = stream;
                c->r[5] = 64u;
                c->r[6] = 0u;
                CALL(LIB_AM_STREAM_SET_PAN);
            }
            slot += MRT_SND_PCM_SLOT_STRIDE;
            if (i + 1u < MRT_SND_PCM_SLOT_COUNT) SPEND(14);
        }

        c->r[4] = 0u;
        c->r[5] = 127u;
        CALL(LIB_AC_CD_SET_PAN);

        uint32_t vs = *VIEW(uint32_t, MRT_SND_VSTREAM_HDL_ADDR);
        if (vs != 0u) {
            c->r[4] = vs;
            c->r[5] = 64u;
            c->r[6] = 0u;
            CALL(LIB_AM_STREAM_SET_PAN);
            c->r[4] = *VIEW(uint32_t, MRT_SND_VSTREAM_HDL_ADDR);
            c->r[5] = 64u;
            c->r[6] = 1u;
            CALL(LIB_AM_STREAM_SET_PAN);
        }
    }
}
PORT(8c0d4c20) { sound_set_stereo_mode(c, c->r[4]); }

/* 0x8C0D4D20: load a .kat sound bank from disc and transfer to AICA RAM */
static void sound_load_kat_bank(kr_ctx *c, uint32_t filename, uint32_t out_aica_addr, uint32_t heap_kind) {
    ENTER(0x8c0d4d20u);
    FRAME(32);
    uint32_t size_var = IN_FRAME(0);
    *EDIT(uint32_t, size_var) = 0u;

    c->r[4] = filename;
    c->r[5] = size_var;
    CALL(LIB_AM_BANK_GET_SIZE);
    if (c->r[0] == 0u) return;

    c->r[4] = *VIEW(uint32_t, size_var);
    CALL(LIB_SY_MALLOC);
    uint32_t tmp = c->r[0];
    if (tmp == 0u) return;

    c->r[4] = filename;
    c->r[5] = tmp;
    CALL(LIB_AM_BANK_LOAD);
    if (c->r[0] == 0u) return;

    uint32_t alloc_ok;
    ON_STACK(4) {
        *EDIT(uint32_t, c->r[15]) = 0u;
        c->r[4] = out_aica_addr;
        c->r[5] = *VIEW(uint32_t, size_var);
        c->r[6] = 32u;
        c->r[7] = (heap_kind == 0u) ? 1u : 2u;
        CALL(LIB_AM_HEAP_ALLOC);
        alloc_ok = c->r[0];
    }
    if (alloc_ok == 0u) return;

    c->r[4] = *VIEW(uint32_t, out_aica_addr);
    c->r[5] = tmp;
    c->r[6] = *VIEW(uint32_t, size_var);
    CALL(LIB_AM_BANK_TRANSFER);
    if (c->r[0] != 0u) {
        c->r[4] = tmp;
        CALL(LIB_SY_FREE);
    } else {
        c->r[4] = *VIEW(uint32_t, out_aica_addr);
        CALL(LIB_AM_HEAP_FREE);
        *EDIT(uint32_t, out_aica_addr) = 0u;
    }
}
PORT(8c0d4d20) { sound_load_kat_bank(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0D4E00: logarithmic volume combiner: min(127, (log10(v1+1)/2.1072) * ((log10(v2+1)/2.1072) * 127)) */
uint32_t b7_snd_log_volume(kr_ctx *c, uint32_t v1, uint32_t v2) {
    ENTER(0x8c0d4e00u);
    FRAME(20);
    const float log128 = b7_bits_to_float(0x4006DC5Du);

    kr_setf(c, 4, b7_u32_to_float(v1) + 1.0f);
    CALL(LIB_LOG10F);
    float l1 = kr_f(c, 0);

    kr_setf(c, 4, b7_u32_to_float(v2) + 1.0f);
    CALL(LIB_LOG10F);
    float l2 = kr_f(c, 0);

    float res = (l1 / log128) * ((l2 / log128) * 127.0f);
    if (res > 127.0f) res = 127.0f;
    return b7_call_fixunssfsi(c, res);
}
PORT(8c0d4e00) { c->r[0] = b7_snd_log_volume(c, c->r[4], c->r[5]); }

/* 0x8C0D4EA0: fetch DSP program bank and output mixer bank */
static void sound_init_dsp_banks(kr_ctx *c, uint32_t bank, uint32_t prog_idx, uint32_t out_idx) {
    ENTER(0x8c0d4ea0u);
    FRAME(16);
    c->r[4] = bank;
    c->r[5] = prog_idx;
    c->r[6] = out_idx;
    CALL(LIB_AM_DSP_FETCH_PROG);
    if (c->r[0] == 0u) return;
    c->r[4] = bank;
    c->r[5] = out_idx;
    CALL(LIB_AM_DSP_FETCH_OUT);
}
PORT(8c0d4ea0) { sound_init_dsp_banks(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0D4F00: SOUND_LoadSNC(filename, dst) — read 12 sectors of .snc metadata */
static void sound_load_snc(kr_ctx *c, uint32_t filename, uint32_t dst) {
    ENTER(0x8c0d4f00u);
    FRAME(16);
    c->r[4] = filename;
    c->r[5] = 0u;
    CALL(LIB_GDFS_OPEN);
    uint32_t fd = c->r[0];
    c->r[4] = fd;
    c->r[5] = 12u;
    c->r[6] = dst;
    CALL(LIB_GDFS_READ);
    c->r[4] = fd;
    CALL(LIB_GDFS_CLOSE);
}
PORT(8c0d4f00) { sound_load_snc(c, c->r[4], c->r[5]); }

/* 0x8C0D4F60: SOUND_LoadDspBank() — load amdsp.kat and general.kat/.snc if not yet loaded */
static void sound_load_dsp_bank(kr_ctx *c) {
    ENTER(0x8c0d4f60u);
    FRAME(12);
    if (*VIEW(uint32_t, MRT_SND_DSP_BANK_ADDR) == 0u) {
        sound_load_kat_bank(c, STR_KAT_AMDSP, MRT_SND_DSP_BANK_ADDR, 0u);
        sound_init_dsp_banks(c, *VIEW(uint32_t, MRT_SND_DSP_BANK_ADDR), 5u, 4u);
    }
    if (*VIEW(uint32_t, MRT_SND_GEN_BANK_ADDR) == 0u) {
        sound_load_kat_bank(c, STR_KAT_GENERAL, MRT_SND_GEN_BANK_ADDR, 0u);
        sound_load_snc(c, STR_SNC_GENERAL, MRT_SND_GEN_SNC_ADDR);
    }
}
PORT(8c0d4f60) { sound_load_dsp_bank(c); }

/* ---- Per-frame mixer, voice stealing, and voice commentary streams (0x8C0D4FE0..0x8C0D56A0) -- */

/* 0x8C0D4FE0: per-frame sound update (stream/CDDA volume mixing, stream service, voice queues) */
void b7_snd_update(kr_ctx *c) {
    ENTER(0x8c0d4fe0u);
    FRAME(36);
    /* Mask interrupts (IMASK=15) while updating stream/CDDA mixer state */
    kr_set_sr(c, kr_get_sr(c) | 0xF0u);

    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    if (*VIEW(int16_t, gt + GT_OFF_GAME_MODE) != 6) {
        const float scale72 = b7_bits_to_float(0x3F3851ECu);
        uint32_t slot = MRT_SND_PCM_SLOTS_ADDR;
        for (uint32_t i = 0u; i < MRT_SND_PCM_SLOT_COUNT; i++) {
            uint32_t stream = *VIEW(uint32_t, slot + 0x0Cu);
            if (stream != 0u) {
                uint32_t vol = 0u;
                gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
                if (*VIEW(int16_t, gt + GT_OFF_GAME_MODE) != 6) {
                    if ((i - 6u) > 1u) {
                        float music_scale = *VIEW(float, MRT_SND_MUSIC_SCALE_ADDR);
                        float f_mus = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MUSIC_VOL));
                        int32_t v1 = kr_ftrc_f((f_mus * scale72) * music_scale);
                        gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
                        float f_master = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MASTER_VOL)) / 127.0f;
                        gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
                        float f_mus2 = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MUSIC_VOL));
                        int32_t v2 = kr_ftrc_f(f_master * ((f_mus2 * scale72) * music_scale));
                        vol = b7_snd_log_volume(c, (uint32_t)v1, (uint32_t)v2);
                    } else {
                        float f_vox = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_VOICE_VOL));
                        int32_t v1 = kr_ftrc_f(f_vox * scale72);
                        gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
                        float f_master = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MASTER_VOL)) / 127.0f;
                        gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
                        float f_vox2 = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_VOICE_VOL));
                        int32_t v2 = kr_ftrc_f(f_master * (f_vox2 * scale72));
                        vol = b7_snd_log_volume(c, (uint32_t)v1, (uint32_t)v2);
                    }
                }
                CALL(LIB_AC_G2_WAIT_FIFO);
                c->r[4] = *VIEW(uint32_t, slot + 0x0Cu);
                c->r[5] = vol & 0xFFu;
                c->r[6] = 0u;
                CALL(LIB_AM_STREAM_SET_VOL);
            }
            slot += MRT_SND_PCM_SLOT_STRIDE;
            if (i + 1u < MRT_SND_PCM_SLOT_COUNT) SPEND(193);
        }

        gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        float music_scale = *VIEW(float, MRT_SND_MUSIC_SCALE_ADDR);
        float f_mus = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MUSIC_VOL));
        int32_t v1 = kr_ftrc_f((f_mus * scale72) * music_scale);
        gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        float f_master = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MASTER_VOL)) / 127.0f;
        gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        float f_mus2 = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MUSIC_VOL));
        int32_t v2 = kr_ftrc_f(f_master * ((f_mus2 * scale72) * music_scale));
        uint32_t cd_vol = b7_snd_log_volume(c, (uint32_t)v1, (uint32_t)v2);
        c->r[4] = cd_vol;
        c->r[5] = cd_vol;
        CALL(LIB_AC_CD_SET_VOLUME);
    }

    b7_snd_stream_update_all(c);

    /* Match original SH-4 SR restore quirk: (sr & ~0xF0) | (sr << 4) after b7_snd_stream_update_all */
    uint32_t cur_sr = kr_get_sr(c);
    kr_set_sr(c, (cur_sr & 0xFFFFFF0Fu) | (cur_sr << 4));

    b7_snd_process_voice_queues(c);

    if (*VIEW(uint32_t, MRT_SND_FLUSH_FLAG_ADDR) != 0u) {
        *EDIT(uint32_t, MRT_SND_FLUSH_FLAG_ADDR) = 0u;
    }
}
PORT(8c0d4fe0) { b7_snd_update(c); }

/* 0x8C0D52E0: allocate (or steal lowest-priority) voice and queue sample playback */
static uint32_t sound_play_voice_slot(kr_ctx *c, uint32_t bank, uint32_t entry_idx, uint32_t vol,
                                      uint32_t pan, uint32_t pitch, uint32_t prio, uint32_t fx_level) {
    ENTER(0x8c0d52e0u);
    FRAME(32);
    if (*VIEW(uint32_t, MRT_SND_STEREO_MODE_ADDR) == 0u) {
        pan = 127u;
    }
    uint32_t voice = b7_snd_voice_alloc(c);
    if (voice == 0u) {
        uint32_t best_prio = 0x7FFFFFFFu;
        uint32_t addr = MRT_SND_VOICES_ADDR;
        for (uint32_t i = 0u; i < 44u; i++) {
            if (*VIEW(uint32_t, addr + 0x08u) == 0u && *VIEW(uint32_t, addr + 0x3Cu) == 0u) {
                uint32_t cur_prio = *VIEW(uint32_t, addr + 0x30u);
                if (cur_prio < best_prio && prio > cur_prio) {
                    voice = addr;
                    best_prio = cur_prio;
                }
            }
            addr += 128u;
            if (i + 1u < 44u) SPEND(17);
        }
    }
    if (voice == 0u) return 0u;

    uint32_t handle;
    ON_STACK(16) {
        handle = b7_snd_voice_queue_start(c, voice, bank, entry_idx, vol, pan, pitch, prio, fx_level);
    }
    return handle;
}
PORT(8c0d52e0) {
    const uint32_t *args = VIEW(uint32_t, c->r[15]);
    c->r[0] = sound_play_voice_slot(c, c->r[4], c->r[5], c->r[6], c->r[7],
                                    args[0], args[1], args[2]);
}

/* 0x8C0D53E0: voice commentary stream completion callback — free buffers and resume CDDA */
static uint32_t sound_voice_stream_done_cb(kr_ctx *c) {
    ENTER(0x8c0d53e0u);
    FRAME(20);
    CALL(LIB_AC_G2_WAIT_FIFO);
    uint32_t stream = *VIEW(uint32_t, MRT_SND_VSTREAM_HDL_ADDR);
    if (stream != 0u) {
        b7_snd_stream_close_and_free(c, stream);
    }
    CALL(LIB_AC_G2_WAIT_FIFO);
    uint32_t ram = *VIEW(uint32_t, MRT_SND_VSTREAM_RAM_ADDR);
    if (ram != 0u) {
        c->r[4] = ram;
        CALL(LIB_SY_FREE);
    }
    uint32_t aica = *VIEW(uint32_t, MRT_SND_VSTREAM_AICA_ADDR);
    if (aica != 0u) {
        c->r[4] = aica;
        CALL(LIB_AM_HEAP_FREE);
    }
    *EDIT(uint32_t, MRT_SND_VSTREAM_AICA_ADDR) = 0u;
    *EDIT(uint32_t, MRT_SND_VSTREAM_RAM_ADDR) = 0u;
    *EDIT(uint32_t, MRT_SND_VSTREAM_HDL_ADDR) = 0u;

    c->r[4] = *VIEW(uint32_t, MRT_MUSIC_TRACK_ADDR);
    CALL(FN_PLAY_CDDA_TRACK);
    return c->r[0];
}
PORT(8c0d53e0) { c->r[0] = sound_voice_stream_done_cb(c); }

/* 0x8C0D54A0: start a localized streaming voice commentary clip by index */
static void sound_play_voice_stream(kr_ctx *c, uint32_t clip_idx) {
    ENTER(0x8c0d54a0u);
    FRAME(36);
    CALL(LIB_AC_G2_WAIT_FIFO);

    const float scale72 = b7_bits_to_float(0x3F3851ECu);
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    float f_vox = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_VOICE_VOL));
    int32_t v1 = kr_ftrc_f(f_vox * scale72);
    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    float f_master = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MASTER_VOL)) / 127.0f;
    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    float f_vox2 = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_VOICE_VOL));
    int32_t v2 = kr_ftrc_f(f_master * (f_vox2 * scale72));
    uint32_t vol = b7_snd_log_volume(c, (uint32_t)v1, (uint32_t)v2);

    if (*VIEW(uint32_t, MRT_SND_VOICE_STREAM_EN) == 0u) return;

    c->r[4] = *VIEW(uint32_t, MRT_SND_VSTREAM_HDL_ADDR);
    CALL(LIB_AM_STREAM_PLAYING);
    if (c->r[0] != 0u) return;

    CALL(LIB_AC_G2_WAIT_FIFO);
    uint32_t prev = *VIEW(uint32_t, MRT_SND_VSTREAM_HDL_ADDR);
    if (prev != 0u) {
        b7_snd_stream_close_and_free(c, prev);
    }

    CALL(LIB_AC_G2_WAIT_FIFO);
    b7_snd_update(c);

    CALL(FN_GET_LANGUAGE);
    c->r[4] = *VIEW(uint32_t, MRT_SND_LANG_DIRS_ADDR + (c->r[0] << 2));
    CALL(LIB_GDFS_CHANGE_DIR);

    sound_alloc_voice_stream_bufs(c, MRT_SND_VSTREAM_RAM_ADDR,
                                  MRT_SND_VSTREAM_SIZE_ADDR, MRT_SND_VSTREAM_AICA_ADDR);
    b7_snd_update(c);

    uint32_t filename = *VIEW(uint32_t, MRT_SND_VOICE_FILES_ADDR + (clip_idx << 2));
    uint32_t stream;
    ON_STACK(12) {
        stream = b7_snd_stream_open_file(c, filename, vol, 64u,
                                         *VIEW(uint32_t, MRT_SND_VSTREAM_RAM_ADDR),
                                         *VIEW(uint32_t, MRT_SND_VSTREAM_AICA_ADDR), 0u);
    }
    *EDIT(uint32_t, MRT_SND_VSTREAM_HDL_ADDR) = stream;

    c->r[4] = stream;
    c->r[5] = CB_VOICE_STREAM_DONE;
    CALL(LIB_AM_STREAM_SET_USER_CB);

    c->r[4] = *VIEW(uint32_t, MRT_SND_VSTREAM_HDL_ADDR);
    c->r[5] = vol & 0xFFu;
    c->r[6] = 0u;
    CALL(LIB_AM_STREAM_SET_VOL);

    b7_snd_stream_set_chunk(c, 0x8000u);
    b7_snd_stream_start_with_pan(c, *VIEW(uint32_t, MRT_SND_VSTREAM_HDL_ADDR));

    c->r[4] = STR_DIR_ROOT;
    CALL(LIB_GDFS_CHANGE_DIR);
}
PORT(8c0d54a0) { sound_play_voice_stream(c, c->r[4]); }

/* 0x8C0D56A0: stop and free any active voice commentary stream */
static void sound_stop_voice_stream(kr_ctx *c) {
    ENTER(0x8c0d56a0u);
    FRAME(24);
    *EDIT(uint32_t, MRT_SND_CDDA_ACTIVE_ADDR) = 0u;
    CALL(LIB_AC_G2_WAIT_FIFO);
    uint32_t stream = *VIEW(uint32_t, MRT_SND_VSTREAM_HDL_ADDR);
    if (stream != 0u) {
        b7_snd_stream_close_and_free(c, stream);
    }
    CALL(LIB_AC_G2_WAIT_FIFO);
    uint32_t ram = *VIEW(uint32_t, MRT_SND_VSTREAM_RAM_ADDR);
    if (ram != 0u) {
        c->r[4] = ram;
        CALL(LIB_SY_FREE);
    }
    uint32_t aica = *VIEW(uint32_t, MRT_SND_VSTREAM_AICA_ADDR);
    if (aica != 0u) {
        c->r[4] = aica;
        CALL(LIB_AM_HEAP_FREE);
    }
    *EDIT(uint32_t, MRT_SND_VSTREAM_AICA_ADDR) = 0u;
    *EDIT(uint32_t, MRT_SND_VSTREAM_RAM_ADDR) = 0u;
    *EDIT(uint32_t, MRT_SND_VSTREAM_HDL_ADDR) = 0u;
}
PORT(8c0d56a0) { sound_stop_voice_stream(c); }
