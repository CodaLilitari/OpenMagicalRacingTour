/* OpenMagicalRacingTour: native Shinobi console / timer / RTC / config library (US V1.001).
 *
 * Replaces Shinobi syHw / syChain / syTmrGen / syRtc / syCfg / syBt / syG2Dma and the
 * game's two direct TMU1 timer helpers (0x8C09F8A0, 0x8C09F920) with Katana's clean-room
 * console API (kr_console.h), retiring SH-4 VBR interrupt chains, Holly IRQ mask
 * registers, TMU1/TMU2 hardware registers, RTC MMIO, FlashROM BIOS reads, and G2 DMA
 * suspend/resume registers.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "kr/kr_console.h"
#include "kr/kr_lib.h"
#include "kr/kr_state.h"

#include <string.h>

#define MAX_CHAIN_HANDLERS  64u
#define EVENT_VBLANK_IN     0x0900u
#define TMU1_INIT_FLAG_ADDR 0x8C13E560u
#define SYS_SOUND_MODE_ADDR 0x8C00007Eu
#define SYS_LANG_ADDR       0x8C00007Du

__attribute__((weak)) void mrt_graphics_on_vblank(void);
__attribute__((weak)) void mrt_graphics_on_eor(void);

struct chain_entry {
    uint32_t event;
    uint32_t fn;
    uint32_t prio;
    uint32_t arg;
    int active;
};

static struct {
    struct chain_entry chain[MAX_CHAIN_HANDLERS];
    uint64_t tmu2_base;
    uint64_t tmu1_base;
    uint32_t tmu2_int_fn;
    uint32_t tmu2_int_arg;
    uint32_t sound_mode;            /* 0 = stereo, 1 = mono */
    int cfg_inited;
    int tmu2_started;
} con;

static int state_registered;

static void register_state(void) {
    if (!state_registered) {
        kr_state_block("mrt-console", &con, sizeof con, KR_STATE_GAME);
        state_registered = 1;
    }
}

static void dispatch_vblank_chain(kr_ctx *c) {
    /* Collect active 0x900 handlers and run in ascending priority order (matching syChain). */
    uint32_t idx[MAX_CHAIN_HANDLERS];
    uint32_t count = 0u;
    for (uint32_t i = 0; i < MAX_CHAIN_HANDLERS; i++) {
        if (con.chain[i].active && con.chain[i].event == EVENT_VBLANK_IN && con.chain[i].fn) {
            idx[count++] = i;
        }
    }
    for (uint32_t i = 1u; i < count; i++) {
        uint32_t key = idx[i];
        uint32_t key_prio = con.chain[key].prio;
        uint32_t j = i;
        while (j > 0u && con.chain[idx[j - 1u]].prio > key_prio) {
            idx[j] = idx[j - 1u];
            j--;
        }
        idx[j] = key;
    }
    for (uint32_t i = 0; i < count; i++) {
        struct chain_entry e = con.chain[idx[i]];
        if (!e.active || !e.fn) continue;
        kr_lib_call(c, e.fn, e.arg, 0u, 0u, 0u);
    }
}

static void mrt_console_events(kr_ctx *c, unsigned what) {
    if (what & KR_PICTURE_DRAWN) {
        if (mrt_graphics_on_eor) mrt_graphics_on_eor();
    }
    if (what & KR_AT_BLANK) {
        if (mrt_graphics_on_vblank) mrt_graphics_on_vblank();
        dispatch_vblank_chain(c);
    }
}

__attribute__((constructor))
static void install_console_events(void) {
    register_state();
    kr_events_to(mrt_console_events, 0u);
}

/* 0x8C048E5C: syHwInit */
void mrt_console_hw_init(kr_ctx *c) {
    register_state();
    memset(&con, 0, sizeof con);
    kr_events_to(mrt_console_events, 0u);
    kr_set_sr(c, kr_get_sr(c) & ~(KR_SR_BL | KR_SR_IMASK));
    kr_write8(c, SYS_SOUND_MODE_ADDR, 0u);  /* stereo */
    kr_write8(c, SYS_LANG_ADDR, 1u);        /* English */
    c->r[0] = 0u;
}

/* 0x8C048E86: syHwInit2 */
void mrt_console_hw_init2(kr_ctx *c) {
    kr_set_sr(c, kr_get_sr(c) & ~(KR_SR_BL | KR_SR_IMASK));
    c->r[0] = 0u;
}

/* 0x8C048E96: syHwFinish */
void mrt_console_hw_finish(kr_ctx *c) {
    memset(con.chain, 0, sizeof con.chain);
    c->r[0] = 0u;
}

/* 0x8C0489E8: syChainAddHandler(event, fn, priority, arg) -> handle (1..64) */
void mrt_console_chain_add(kr_ctx *c) {
    uint32_t event = c->r[4] & 0xFFFFu;
    uint32_t fn = c->r[5];
    uint32_t prio = c->r[6];
    uint32_t arg = c->r[7];
    register_state();
    for (uint32_t i = 0; i < MAX_CHAIN_HANDLERS; i++) {
        if (!con.chain[i].active) {
            con.chain[i].event = event;
            con.chain[i].fn = fn;
            con.chain[i].prio = prio;
            con.chain[i].arg = arg;
            con.chain[i].active = 1;
            c->r[0] = i + 1u;
            return;
        }
    }
    c->r[0] = 0u;
}

/* 0x8C048CF0: syChainDeleteHandler(handle) */
void mrt_console_chain_del(kr_ctx *c) {
    uint32_t handle = c->r[4];
    if (handle >= 1u && handle <= MAX_CHAIN_HANDLERS) {
        con.chain[handle - 1u].active = 0;
    }
    c->r[0] = 0u;
}

/* 0x8C047DA0: syTmrGenStart() */
void mrt_console_tmr_start(kr_ctx *c) {
    register_state();
    con.tmu2_base = kr_cycles;
    con.tmu2_started = 1;
    c->r[0] = 0u;
}

/* 0x8C047DBA: syTmrGenSetInt(fn, arg) */
void mrt_console_tmr_set_int(kr_ctx *c) {
    register_state();
    con.tmu2_int_fn = c->r[4];
    con.tmu2_int_arg = c->r[5];
    c->r[0] = 0u;
}

/* 0x8C047EC4: syTmrGenGetCount() -> ticks at Pphi/4 = 12.5 MHz (KR_CPU_HZ / 16) */
void mrt_console_tmr_get_count(kr_ctx *c) {
    if (!con.tmu2_started) {
        c->r[0] = 0u;
        return;
    }
    c->r[0] = (uint32_t)((kr_cycles - con.tmu2_base) / 16u);
}

/* 0x8C09F8A0: TIMER_InitTmu1() */
void mrt_console_tmu1_init(kr_ctx *c) {
    register_state();
    if (!kr_read32(c, TMU1_INIT_FLAG_ADDR)) {
        kr_write32(c, TMU1_INIT_FLAG_ADDR, 1u);
        con.tmu1_base = kr_cycles;
    }
}

/* 0x8C09F920: TIMER_ReadTmu1(out_ptr) -> 1 */
void mrt_console_tmu1_read(kr_ctx *c) {
    uint32_t ticks = (uint32_t)((kr_cycles - con.tmu1_base) / 16u);
    if (c->r[4]) kr_write32(c, c->r[4], ticks);
    c->r[0] = 1u;
}

static int is_leap(uint32_t y) {
    return (y % 4u == 0u) && ((y % 100u != 0u) || (y % 400u == 0u));
}

/* 0x8C0E33D2: syRtcGetDate(out_date) -> 0 on success
 * SY_RTC_DATE: +0 u16 year, +2 u8 month (1..12), +3 u8 day (1..31),
 *              +4 u8 hour, +5 u8 minute, +6 u8 second, +7 u8 dayofweek (0=Sun), +8 u8 ageofmoon
 */
void mrt_console_rtc_get_date(kr_ctx *c) {
    uint32_t out = c->r[4];
    if (!out) { c->r[0] = (uint32_t)-1; return; }
    uint32_t secs = kr_clock();
    uint32_t sec = secs % 60u; secs /= 60u;
    uint32_t min = secs % 60u; secs /= 60u;
    uint32_t hour = secs % 24u;
    uint32_t days = secs / 24u;
    /* 1950-01-01 was a Sunday (0). */
    uint32_t dow = days % 7u;
    uint32_t year = 1950u;
    for (;;) {
        uint32_t yd = is_leap(year) ? 366u : 365u;
        if (days < yd) break;
        days -= yd;
        year++;
    }
    static const uint8_t mdays[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    uint32_t month = 0u;
    for (; month < 12u; month++) {
        uint32_t md = mdays[month] + (month == 1u && is_leap(year) ? 1u : 0u);
        if (days < md) break;
        days -= md;
    }
    kr_write16(c, out + 0u, (uint16_t)year);
    kr_write8(c, out + 2u, (uint8_t)(month + 1u));
    kr_write8(c, out + 3u, (uint8_t)(days + 1u));
    kr_write8(c, out + 4u, (uint8_t)hour);
    kr_write8(c, out + 5u, (uint8_t)min);
    kr_write8(c, out + 6u, (uint8_t)sec);
    kr_write8(c, out + 7u, (uint8_t)dow);
    kr_write8(c, out + 8u, 0u);
    c->r[0] = 0u;
}

/* 0x8C047478: syCfgInit(buf) */
void mrt_console_cfg_init(kr_ctx *c) {
    register_state();
    if (!c->r[4]) { c->r[0] = (uint32_t)-1; return; }
    con.cfg_inited = 1;
    c->r[0] = 0u;
}

/* 0x8C04748A: syCfgExit() */
void mrt_console_cfg_exit(kr_ctx *c) {
    con.cfg_inited = 0;
    c->r[0] = 0u;
}

/* 0x8C047494: syCfgSetSoundMode(mode) */
void mrt_console_cfg_set_sound_mode(kr_ctx *c) {
    if (!con.cfg_inited || (c->r[4] != 0u && c->r[4] != 1u)) {
        c->r[0] = (uint32_t)-1;
        return;
    }
    con.sound_mode = c->r[4];
    kr_write8(c, SYS_SOUND_MODE_ADDR, (uint8_t)con.sound_mode);
    c->r[0] = 0u;
}

/* 0x8C0474CA: syCfgGetSoundMode(out) */
void mrt_console_cfg_get_sound_mode(kr_ctx *c) {
    if (!c->r[4] || !con.cfg_inited) { c->r[0] = (uint32_t)-1; return; }
    kr_write32(c, c->r[4], con.sound_mode);
    c->r[0] = 0u;
}

/* 0x8C047548: syCfgGetLanguage(out) -> 1 (English) */
void mrt_console_cfg_get_language(kr_ctx *c) {
    if (!c->r[4] || !con.cfg_inited) { c->r[0] = (uint32_t)-1; return; }
    kr_write32(c, c->r[4], 1u);
    c->r[0] = 0u;
}

/* 0x8C0475A6: syCfgGetBroadcast(out) -> '0' (0x30, NTSC in Dreamcast FlashROM) */
void mrt_console_cfg_get_broadcast(kr_ctx *c) {
    if (!c->r[4]) { c->r[0] = (uint32_t)-1; return; }
    kr_write32(c, c->r[4], (uint32_t)'0');
    c->r[0] = 0u;
}

/* 0x8C0475D0: syCfgGetRegion(out) -> '1' (0x31, North America in Dreamcast FlashROM) */
void mrt_console_cfg_get_region(kr_ctx *c) {
    if (!c->r[4]) { c->r[0] = (uint32_t)-1; return; }
    kr_write32(c, c->r[4], (uint32_t)'1');
    c->r[0] = 0u;
}

/* 0x8C0E32C0: syBtGetBootSystemID() -> 1 (North America) */
void mrt_console_bt_get_system_id(kr_ctx *c) {
    c->r[0] = 1u;
}

/* 0x8C0E32FA: syBtCheckBoot() -> 1 (VGA 640x480 progressive) */
void mrt_console_bt_check_boot(kr_ctx *c) {
    c->r[0] = 1u;
}

/* 0x8C047454: syBtExit() */
void mrt_console_bt_exit(kr_ctx *c) {
    (void)c;
    kr_leave();
}

void mrt_console_zero(kr_ctx *c) { c->r[0] = 0u; }
void mrt_console_noop(kr_ctx *c) { (void)c; }
