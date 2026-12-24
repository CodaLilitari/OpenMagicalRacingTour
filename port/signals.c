/* OpenMagicalRacingTour's port: level signal bytecode interpreter and opcode handlers.
 *
 * Levels trigger gameplay events (visibility, camera, fog, sky colors, logic variables,
 * sound, rumble, object spawning, splines) through compact word-aligned signal streams
 * dispatched via signal_opcode_table (0x8C13D3B0) in SIGNAL_HandleSignal (0x8C09C6A0).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "mrt_port.h"

#define SIGNAL_TIMER_TABLE      0x8C1CF7BCu     /* 16 * 40-byte timed signal entries (..0x8C1CFA3C) */
#define SIGNAL_TIMER_END        0x8C1CFA3Cu
#define SIGNAL_LOGIC_VALUES     0x8C1CFA3Cu     /* 56 * 4-byte logic variables */
#define SIGNAL_LAST_LOGIC       0x8C1CFB1Cu     /* 8 * 4-byte last-logic scratch */
#define SIGNAL_FADE_TABLE       0x8C1CFB3Cu     /* 8 * 16-byte fade entries (..0x8C1CFBBC) */
#define SIGNAL_FADE_END         0x8C1CFBBCu
#define SIGNAL_FOG_PARITY       0x8C13D3A4u     /* toggles on fogNear/fogFar; commits every pair */
#define SIGNAL_OPCODE_TABLE     0x8C13D3B0u     /* { name, fn, defaultWords, onlyPlayer }[161] */

#define CAMERA_GET              0x8C06D260u
#define LOAD_SPLIT_AREA         0x8C084BC0u
#define LOAD_CHANGE_LEVEL       0x8C084D20u
#define INSTANCE_BIRTH_BY_INTRO 0x8C0875C0u
#define INSTANCE_BIRTH_OBJECT   0x8C087E00u
#define INSTANCE_VIEW_MASK      0x8C0889A0u
#define GAME_NUM_PLAYERS        0x8C089640u
#define LEVEL_NAME_VALID        0x8C08A520u
#define MAP_SET_SIZE            0x8C08BDE0u
#define LIGHT_SET_CAR_GROUP     0x8C08CC00u
#define LIGHT_REBUILD_LEVEL     0x8C08E700u
#define OBTABLE_FIND_OBJECT     0x8C090C40u
#define OBTABLE_REGISTER_SCRIPT 0x8C090FC0u
#define RUMBLE_STOP_ALL         0x8C0974C0u
#define RUMBLE_PLAY             0x8C097740u
#define RUMBLE_STOP             0x8C0978E0u
#define RUMBLE_SET_VOL          0x8C097960u
#define SIGNAL_START_FADE       0x8C0988A0u
#define SIGNAL_RELOCATE_IMPL    0x8C098F20u
#define SIGNAL_DEBUG_PRINT      0x8C09C540u
#define RACER_FROM_INSTANCE     0x8C0ADB60u
#define SOUND_MUSIC_CTRL        0x8C0D6AA0u
#define SOUND_SIGNAL_CMD        0x8C0D8540u
#define SOUND_FOG_COMMIT        0x8C0D8E00u
#define LIB_PRINTF              0x8C0E48D8u

#define SIGNAL_TIMER_FULL_MSG   0x8C1183D0u
#define CHUNKY_NAME_ADDR        0x8C118678u     /* "chunky__" */

#define OT_FAR_SCALE_A          0x8C1A897Cu
#define OT_FAR_SCALE_B          0x8C1A8CA0u
#define FAR_COLOR_R_INT         0x8C1A8934u
#define FAR_COLOR_G_INT         0x8C1A8CF4u
#define FAR_COLOR_B_INT         0x8C1A8944u
#define FAR_COLOR_R_FLT         0x8C0100DCu
#define FAR_COLOR_G_FLT         0x8C0100E0u
#define FAR_COLOR_B_FLT         0x8C0100E4u

static uint32_t gt_ptr(kr_ctx *c) { (void)c; return *VIEW(uint32_t, MRT_GAME_TRACKER_PTR); }

static void call_signal_handle(kr_ctx *c, uint32_t inst, uint32_t sig);

static uint32_t call_view_mask(kr_ctx *c, uint32_t inst) {
    c->r[4] = inst;
    CALL(INSTANCE_VIEW_MASK);
    return c->r[0];
}

static uint32_t call_racer_from_inst(kr_ctx *c, uint32_t inst) {
    c->r[4] = inst;
    CALL(RACER_FROM_INSTANCE);
    return c->r[0];
}

static uint32_t call_num_players(kr_ctx *c) {
    CALL(GAME_NUM_PLAYERS);
    return c->r[0];
}

static void send_sound_cmd3(kr_ctx *c, uint32_t sig) {
    FRAME(32);
    *EDIT(uint32_t, IN_FRAME(4))  = *VIEW(uint32_t, sig + 0u);
    *EDIT(uint32_t, IN_FRAME(8))  = *VIEW(uint32_t, sig + 4u);
    *EDIT(uint32_t, IN_FRAME(12)) = *VIEW(uint32_t, sig + 8u);
    c->r[4] = IN_FRAME(0);
    CALL(SOUND_SIGNAL_CMD);
}

static void send_sound_cmd2(kr_ctx *c, uint32_t sig) {
    FRAME(32);
    *EDIT(uint32_t, IN_FRAME(4)) = *VIEW(uint32_t, sig + 0u);
    *EDIT(uint32_t, IN_FRAME(8)) = *VIEW(uint32_t, sig + 4u);
    c->r[4] = IN_FRAME(0);
    CALL(SOUND_SIGNAL_CMD);
}

/* ---- initialization & timed signal queue ------------------------------------------------------ */

/* 0x8C098900: SIGNAL_InitSignals() */
static void signal_init_signals(kr_ctx *c) {
    ENTER(0x8c098900u);
    for (uint32_t a = SIGNAL_TIMER_TABLE; a < SIGNAL_TIMER_END; ) {
        *EDIT(uint32_t, a) = 0u;
        a += 40u;
        if (a < SIGNAL_TIMER_END) SPEND(4);
    }
    for (uint32_t a = SIGNAL_FADE_TABLE; a < SIGNAL_FADE_END; ) {
        *EDIT(int16_t, a + 4u) = 0;
        *EDIT(uint32_t, a + 8u) = 0u;
        *EDIT(int16_t, a + 0u) = 0;
        *EDIT(int16_t, a + 2u) = 0;
        a += 16u;
        if (a < SIGNAL_FADE_END) SPEND(10);
    }
    for (int i = 0; i < 56; i++) {
        *EDIT(uint32_t, SIGNAL_LOGIC_VALUES + (uint32_t)i * 4u) = 0u;
        if (i + 1 < 56) SPEND(4);
    }
}
PORT(8c098900) { signal_init_signals(c); }

/* 0x8C098980: SIGNAL_InitLastLogicValues() */
static void signal_init_last_logic_values(kr_ctx *c) {
    ENTER(0x8c098980u);
    for (int i = 0; i < 8; i++) {
        *EDIT(uint32_t, SIGNAL_LAST_LOGIC + (uint32_t)i * 4u) = 0u;
        if (i + 1 < 8) SPEND(4);
    }
}
PORT(8c098980) { signal_init_last_logic_values(c); }

/* 0x8C0989A0: SIGNAL_HideIntro(intro, caller_inst) */
static void signal_hide_intro(kr_ctx *c, uint32_t intro, uint32_t caller) {
    ENTER(0x8c0989a0u);
    FRAME(24);
    if (!intro) return;
    uint32_t inst = *VIEW(uint32_t, intro + 0x20u);
    uint32_t mask = call_view_mask(c, caller);
    uint32_t flags = *VIEW(uint32_t, intro + 0x18u);
    uint32_t was_hidden = (mask << 15) & flags;
    if (mask) {
        *EDIT(uint32_t, intro + 0x18u) = flags | (mask * 0x8000u);
    }
    if (inst && !was_hidden) {
        uint32_t fn = *VIEW(uint32_t, inst + 0xF8u);
        if (fn) {
            c->r[4] = inst;
            c->r[5] = gt_ptr(c);
            c->r[6] = 20u;
            c->r[7] = 0u;
            CALL(fn);
        }
    }
}
PORT(8c0989a0) { signal_hide_intro(c, c->r[4], c->r[5]); }

/* 0x8C098A20: SIGNAL_UnhideIntro(intro, caller_inst) */
static void signal_unhide_intro(kr_ctx *c, uint32_t intro, uint32_t caller) {
    ENTER(0x8c098a20u);
    FRAME(24);
    if (!intro) return;
    uint32_t inst = *VIEW(uint32_t, intro + 0x20u);
    uint32_t mask = call_view_mask(c, caller);
    uint32_t flags = *VIEW(uint32_t, intro + 0x18u);
    uint32_t was_hidden = (mask << 15) & flags;
    if (mask) {
        *EDIT(uint32_t, intro + 0x18u) = flags & ~(mask * 0x8000u);
    }
    if (inst && was_hidden) {
        uint32_t fn = *VIEW(uint32_t, inst + 0xF8u);
        if (fn) {
            c->r[4] = inst;
            c->r[5] = gt_ptr(c);
            c->r[6] = 21u;
            c->r[7] = 0u;
            CALL(fn);
        }
    }
}
PORT(8c098a20) { signal_unhide_intro(c, c->r[4], c->r[5]); }

/* 0x8C098AA0: SIGNAL_HandleHideObject(inst, sig) */
PORT(8c098aa0) {
    ENTER(0x8c098aa0u);
    FRAME(8);
    uint32_t inst = c->r[4], intro = *VIEW(uint32_t, c->r[5] + 4u);
    if (intro) signal_hide_intro(c, intro, inst);
    c->r[0] = 2u;
}

/* 0x8C098AE0: SIGNAL_HandleUnhideObject(inst, sig) */
PORT(8c098ae0) {
    ENTER(0x8c098ae0u);
    FRAME(8);
    uint32_t inst = c->r[4], intro = *VIEW(uint32_t, c->r[5] + 4u);
    if (intro) signal_unhide_intro(c, intro, inst);
    c->r[0] = 2u;
}

/* 0x8C098B20: SIGNAL_QueueTimer(inst, frames, arg2, arg3, sig_ptr) */
static void signal_queue_timer(kr_ctx *c, uint32_t inst, uint32_t frames, uint32_t a2, uint32_t a3, uint32_t sig_ptr) {
    ENTER(0x8c098b20u);
    FRAME(32);
    for (uint32_t slot = SIGNAL_TIMER_TABLE; slot < SIGNAL_TIMER_END; ) {
        if (*VIEW(uint32_t, slot) == 0u) {
            *EDIT(uint32_t, slot + 0x00u) = frames;
            *EDIT(uint32_t, slot + 0x04u) = inst;
            *EDIT(uint32_t, slot + 0x08u) = a2;
            *EDIT(uint32_t, slot + 0x0Cu) = a3;
            *EDIT(uint32_t, slot + 0x10u) = sig_ptr;
            if (inst) {
                *EDIT(int16_t, slot + 0x14u) = *VIEW(int16_t, inst + 0x58u);
                *EDIT(int16_t, slot + 0x16u) = *VIEW(int16_t, inst + 0x5Au);
                *EDIT(int16_t, slot + 0x18u) = *VIEW(int16_t, inst + 0x5Cu);
                *EDIT(int16_t, slot + 0x1Au) = *VIEW(int16_t, inst + 0x60u);
                *EDIT(int16_t, slot + 0x1Cu) = *VIEW(int16_t, inst + 0x62u);
                *EDIT(int16_t, slot + 0x1Eu) = *VIEW(int16_t, inst + 0x64u);
                *EDIT(int16_t, slot + 0x20u) = *VIEW(int16_t, inst + 0x66u);
                *EDIT(uint32_t, slot + 0x24u) = *VIEW(uint32_t, inst + 0x38u);
            }
            return;
        }
        slot += 40u;
        if (slot < SIGNAL_TIMER_END) SPEND(44);
    }
    *EDIT(uint32_t, IN_FRAME(0)) = SIGNAL_TIMER_FULL_MSG;
    c->r[4] = SIGNAL_TIMER_END;
    CALL(LIB_PRINTF);
}
PORT(8c098b20) {
    uint32_t sig_ptr = *VIEW(uint32_t, c->r[15]);
    signal_queue_timer(c, c->r[4], c->r[5], c->r[6], c->r[7], sig_ptr);
}

/* 0x8C098BE0: SIGNAL_HandleTimer(inst, sig) */
PORT(8c098be0) {
    ENTER(0x8c098be0u);
    FRAME(12);
    uint32_t inst = c->r[4], sig = c->r[5];
    *EDIT(uint32_t, IN_FRAME(0)) = sig + 8u;
    signal_queue_timer(c, inst, *VIEW(uint32_t, sig + 4u), 0u, 0u, sig + 8u);
    c->r[0] = 0u;
}

/* 0x8C098C20: SIGNAL_HandleFrame(inst, sig) */
PORT(8c098c20) {
    ENTER(0x8c098c20u);
    FRAME(12);
    uint32_t inst = c->r[4], sig = c->r[5];
    uint32_t target = *VIEW(uint32_t, sig + 4u) - *VIEW(uint32_t, gt_ptr(c) + 0x17DC4u);
    *EDIT(uint32_t, IN_FRAME(0)) = sig + 8u;
    signal_queue_timer(c, inst, target, 0u, 0u, sig + 8u);
    c->r[0] = 0u;
}

/* ---- instance / spline / model / light / camera / OT handlers -------------------------------- */

/* 0x8C098C60: SIGNAL_HandleStartSpline */
PORT(8c098c60) {
    ENTER(0x8c098c60u);
    uint32_t inst = *VIEW(uint32_t, *VIEW(uint32_t, c->r[5] + 4u) + 0x20u);
    if (inst) *EDIT(uint32_t, inst + 0x10u) |= 0x02000000u;
    c->r[0] = 2u;
}

/* 0x8C098CA0: SIGNAL_HandleStopSpline */
PORT(8c098ca0) {
    ENTER(0x8c098ca0u);
    uint32_t inst = *VIEW(uint32_t, *VIEW(uint32_t, c->r[5] + 4u) + 0x20u);
    if (inst) *EDIT(uint32_t, inst + 0x10u) &= ~0x02000000u;
    c->r[0] = 2u;
}

/* 0x8C098CE0: SIGNAL_HandleStartAniTex */
PORT(8c098ce0) {
    ENTER(0x8c098ce0u);
    *EDIT(uint32_t, c->r[4] + 0x10u) |= 0x80u;
    c->r[0] = 2u;
}

/* 0x8C098D00: SIGNAL_HandleStopAniTex */
PORT(8c098d00) {
    ENTER(0x8c098d00u);
    *EDIT(uint32_t, c->r[4] + 0x10u) &= ~0x80u;
    c->r[0] = 2u;
}

/* 0x8C098D20: SIGNAL_HandleGotoFrame */
PORT(8c098d20) {
    ENTER(0x8c098d20u);
    uint32_t sig = c->r[5];
    uint32_t inst = *VIEW(uint32_t, *VIEW(uint32_t, sig + 4u) + 0x20u);
    if (inst) *EDIT(int16_t, inst + 0x5Eu) = (int16_t)(*VIEW(uint8_t, sig + 8u));
    c->r[0] = 2u;
}

/* 0x8C098D40: SIGNAL_HandleChangeModel */
PORT(8c098d40) {
    ENTER(0x8c098d40u);
    uint32_t sig = c->r[5];
    uint32_t inst = *VIEW(uint32_t, *VIEW(uint32_t, sig + 4u) + 0x20u);
    if (inst) *EDIT(int16_t, inst + 0xA2u) = *VIEW(int16_t, sig + 8u);
    c->r[0] = 3u;
}

/* 0x8C098D60: SIGNAL_HandleDsignal */
PORT(8c098d60) {
    ENTER(0x8c098d60u);
    FRAME(8);
    uint32_t inst = c->r[4], sig = c->r[5];
    uint32_t intro = *VIEW(uint32_t, sig + 4u);
    uint32_t target = 0u;
    if (inst && !intro) {
        target = inst;
    } else if (intro) {
        target = *VIEW(uint32_t, intro + 0x20u);
    }
    if (target) {
        uint32_t fn = *VIEW(uint32_t, target + 0xF8u);
        if (fn) {
            c->r[4] = target;
            c->r[5] = gt_ptr(c);
            c->r[6] = 9u;
            c->r[7] = *VIEW(uint32_t, sig + 8u);
            CALL(fn);
        }
    }
    c->r[0] = 3u;
}

/* 0x8C098DE0: SIGNAL_HandleDeathZ */
PORT(8c098de0) {
    ENTER(0x8c098de0u);
    uint32_t level = *VIEW(uint32_t, gt_ptr(c) + 0x60u);
    *EDIT(uint32_t, level + 0x6Cu) = *VIEW(uint32_t, c->r[5] + 4u);
    c->r[0] = 2u;
}

/* 0x8C098E00: SIGNAL_HandleLightGroup */
PORT(8c098e00) {
    ENTER(0x8c098e00u);
    FRAME(16);
    uint32_t inst = c->r[4], sig = c->r[5];
    int16_t group = *VIEW(int16_t, sig + 4u);
    uint32_t racer = call_racer_from_inst(c, inst);
    *EDIT(int16_t, inst + 0x8Eu) = group;
    if (racer) {
        uint32_t extra = *VIEW(uint32_t, racer + 0x15Cu);
        if (extra) *EDIT(int16_t, extra + 0x8Eu) = group;
    }
    c->r[0] = 2u;
}

/* 0x8C098E60: SIGNAL_HandleLightGroupCars */
PORT(8c098e60) {
    ENTER(0x8c098e60u);
    FRAME(8);
    c->r[4] = (uint32_t)(int32_t)(*VIEW(int16_t, c->r[5] + 4u));
    CALL(LIGHT_SET_CAR_GROUP);
    c->r[0] = 2u;
}

/* 0x8C098F00: no-op helper used by SIGNAL_HandleGotoPos */
PORT(8c098f00) { ENTER(0x8c098f00u); }

/* 0x8C099020: SIGNAL_HandleFarPlane */
PORT(8c099020) {
    ENTER(0x8c099020u);
    FRAME(24);
    uint32_t inst = c->r[4], far_plane = *VIEW(uint32_t, c->r[5] + 4u);
    if (!inst) {
        for (int i = 0; i <= 3; i++) {
            c->r[4] = (uint32_t)i;
            CALL(CAMERA_GET);
            *EDIT(uint32_t, c->r[0] + 0x74u) = far_plane;
            if (i + 1 <= 3) SPEND(9);
        }
    } else {
        uint32_t cam = *VIEW(uint32_t, gt_ptr(c) + 0x64u);
        *EDIT(uint32_t, cam + 0x74u) = far_plane;
    }
    c->r[0] = 2u;
}

/* 0x8C0990A0: SIGNAL_HandleOtSize */
PORT(8c0990a0) {
    ENTER(0x8c0990a0u);
    uint32_t gt = gt_ptr(c);
    uint32_t level = *VIEW(uint32_t, gt + 0x60u);
    int32_t shift = *VIEW(int32_t, gt + 0x2Cu);
    int32_t val = mrt_shad(*VIEW(int32_t, c->r[5] + 4u), -shift);
    int32_t max_ot = *VIEW(int32_t, level + 0x100u);
    *EDIT(int32_t, gt + 0x28u) = val > max_ot ? max_ot : val;
    c->r[0] = 2u;
}

/* 0x8C0990E0: SIGNAL_HandleOtShift */
PORT(8c0990e0) {
    ENTER(0x8c0990e0u);
    FRAME(12);
    uint32_t gt = gt_ptr(c);
    uint32_t old_ot = *VIEW(uint32_t, gt + 0x28u);
    int32_t old_shift = *VIEW(int32_t, gt + 0x2Cu);
    int32_t new_shift = *VIEW(int32_t, c->r[5] + 4u);
    *EDIT(int32_t, OT_FAR_SCALE_A) = mrt_shad(1365, -new_shift);
    *EDIT(int32_t, OT_FAR_SCALE_B) = mrt_shad(1024, -new_shift);
    *EDIT(int32_t, gt + 0x2Cu) = new_shift;
    uint32_t level = *VIEW(uint32_t, gt + 0x60u);
    *EDIT(int32_t, level + 0x104u) = new_shift;
    int32_t scaled = mrt_shad((int32_t)mrt_shld(old_ot, old_shift), -new_shift);
    int32_t max_ot = *VIEW(int32_t, level + 0x100u);
    *EDIT(int32_t, gt + 0x28u) = scaled > max_ot ? max_ot : scaled;
    c->r[4] = *VIEW(uint32_t, gt_ptr(c) + 0x60u);
    CALL(LIGHT_REBUILD_LEVEL);
    c->r[0] = 2u;
}

/* 0x8C099160..0x8C0992A0: sound command signal forwarders */
PORT(8c099160) { ENTER(0x8c099160u); send_sound_cmd3(c, c->r[5]); c->r[0] = 3u; }
PORT(8c0991a0) { ENTER(0x8c0991a0u); send_sound_cmd2(c, c->r[5]); c->r[0] = 2u; }
PORT(8c0991e0) { ENTER(0x8c0991e0u); send_sound_cmd2(c, c->r[5]); c->r[0] = 2u; }
PORT(8c099220) { ENTER(0x8c099220u); send_sound_cmd2(c, c->r[5]); c->r[0] = 2u; }
PORT(8c099260) { ENTER(0x8c099260u); send_sound_cmd3(c, c->r[5]); c->r[0] = 3u; }
PORT(8c0992a0) { ENTER(0x8c0992a0u); send_sound_cmd3(c, c->r[5]); c->r[0] = 3u; }

/* 0x8C0992E0: SIGNAL_HandleTimes */
PORT(8c0992e0) {
    ENTER(0x8c0992e0u);
    int32_t *rem = EDIT(int32_t, c->r[5] + 4u);
    if (*rem > 0) {
        *rem -= 1;
        c->r[0] = 2u;
    } else {
        c->r[0] = 0u;
    }
}

/* 0x8C099300: SIGNAL_HandleFreeze */
PORT(8c099300) {
    ENTER(0x8c099300u);
    FRAME(8);
    uint32_t intro = *VIEW(uint32_t, c->r[5] + 4u);
    if (intro) {
        uint32_t old = *VIEW(uint32_t, intro + 0x18u);
        *EDIT(uint32_t, intro + 0x18u) = old | 0x100u;
        uint32_t inst = *VIEW(uint32_t, intro + 0x20u);
        if (inst && !(old & 0x100u)) {
            uint32_t fn = *VIEW(uint32_t, inst + 0xF8u);
            if (fn) {
                c->r[4] = inst;
                c->r[5] = gt_ptr(c);
                c->r[6] = 18u;
                c->r[7] = 0u;
                CALL(fn);
            }
        }
    }
    c->r[0] = 2u;
}

/* 0x8C099360: SIGNAL_HandleUnfreeze */
PORT(8c099360) {
    ENTER(0x8c099360u);
    FRAME(12);
    uint32_t intro = *VIEW(uint32_t, c->r[5] + 4u);
    if (intro) {
        uint32_t old = *VIEW(uint32_t, intro + 0x18u);
        *EDIT(uint32_t, intro + 0x18u) = old & ~0x100u;
        uint32_t inst = *VIEW(uint32_t, intro + 0x20u);
        if (inst) {
            if (old & 0x100u) {
                uint32_t fn = *VIEW(uint32_t, inst + 0xF8u);
                if (fn) {
                    c->r[4] = inst;
                    c->r[5] = gt_ptr(c);
                    c->r[6] = 19u;
                    c->r[7] = 0u;
                    CALL(fn);
                }
            }
            *EDIT(uint32_t, inst + 0x10u) &= ~0x00800000u;
        }
    }
    c->r[0] = 2u;
}

/* 0x8C0993E0: SIGNAL_HandleFreezeAll */
PORT(8c0993e0) {
    ENTER(0x8c0993e0u);
    uint32_t level = *VIEW(uint32_t, gt_ptr(c) + 0x60u);
    uint32_t base = *VIEW(uint32_t, level + 0x80u);
    uint32_t end = base + (*VIEW(uint32_t, level + 0x7Cu) * 48u);
    for (uint32_t p = base; p < end; ) {
        *EDIT(uint32_t, p + 0x18u) |= 0x100u;
        p += 48u;
        if (p < end) SPEND(7);
    }
    c->r[0] = 1u;
}

/* 0x8C099440: SIGNAL_HandleUnfreezeAll */
PORT(8c099440) {
    ENTER(0x8c099440u);
    uint32_t level = *VIEW(uint32_t, gt_ptr(c) + 0x60u);
    uint32_t base = *VIEW(uint32_t, level + 0x80u);
    uint32_t end = base + (*VIEW(uint32_t, level + 0x7Cu) * 48u);
    for (uint32_t p = base; p < end; ) {
        *EDIT(uint32_t, p + 0x18u) &= ~0x100u;
        p += 48u;
        if (p < end) SPEND(7);
    }
    c->r[0] = 1u;
}

/* 0x8C0994A0: SIGNAL_HandleResurrect */
PORT(8c0994a0) {
    ENTER(0x8c0994a0u);
    uint32_t intro = *VIEW(uint32_t, c->r[5] + 4u);
    *EDIT(uint32_t, intro + 0x18u) &= ~0x10u;
    c->r[0] = 2u;
}

/* ---- background, fog, morph, mirror, and logic operators -------------------------------------- */

PORT(8c09a140) { ENTER(0x8c09a140u); *EDIT(uint32_t, gt_ptr(c) + 0x180C0u) = 1u; c->r[0] = 1u; }
PORT(8c09a160) { ENTER(0x8c09a160u); *EDIT(uint32_t, gt_ptr(c) + 0x180C0u) = 0u; c->r[0] = 1u; }

/* 0x8C09A180: SIGNAL_HandleHideBGObject */
PORT(8c09a180) {
    ENTER(0x8c09a180u);
    FRAME(12);
    uint32_t sig = c->r[5];
    uint32_t mask = call_view_mask(c, c->r[4]);
    if (mask) {
        uint32_t bg = *VIEW(uint32_t, sig + 4u);
        *EDIT(int16_t, bg) = (int16_t)(*VIEW(int16_t, bg) | (int16_t)(mask << 3));
    }
    c->r[0] = 2u;
}

/* 0x8C09A1C0: SIGNAL_HandleUnhideBGObject */
PORT(8c09a1c0) {
    ENTER(0x8c09a1c0u);
    FRAME(12);
    uint32_t sig = c->r[5];
    uint32_t mask = call_view_mask(c, c->r[4]);
    if (mask) {
        uint32_t bg = *VIEW(uint32_t, sig + 4u);
        *EDIT(int16_t, bg) = (int16_t)(*VIEW(int16_t, bg) & (int16_t)~(mask << 3));
    }
    c->r[0] = 2u;
}

/* 0x8C09A200: SIGNAL_HandleMirror */
PORT(8c09a200) {
    ENTER(0x8c09a200u);
    uint32_t inst = c->r[4];
    if (inst && !(*VIEW(uint32_t, inst + 0x18u) & 4u)) {
        *EDIT(uint32_t, inst + 0x10u) |= 0x20000000u;
    }
    c->r[0] = 1u;
}

/* 0x8C09A240: SIGNAL_HandleUnmirror */
PORT(8c09a240) {
    ENTER(0x8c09a240u);
    *EDIT(uint32_t, c->r[4] + 0x10u) &= ~0x20000000u;
    c->r[0] = 1u;
}

/* 0x8C09A260: SIGNAL_HandleSetMirror */
PORT(8c09a260) {
    ENTER(0x8c09a260u);
    *EDIT(uint32_t, gt_ptr(c) + 0x17D8Cu) = *VIEW(uint32_t, c->r[5] + 4u);
    c->r[0] = 2u;
}

static void toggle_fog_commit(kr_ctx *c) {
    uint32_t *parity = EDIT(uint32_t, SIGNAL_FOG_PARITY);
    uint32_t next = *parity ^ 1u;
    *parity = next;
    if (next == 0u) {
        CALL(SOUND_FOG_COMMIT);
        c->r[4] = *VIEW(uint32_t, gt_ptr(c) + 0x60u);
        CALL(LIGHT_REBUILD_LEVEL);
    }
}

/* 0x8C09A280: SIGNAL_HandleFogNear */
PORT(8c09a280) {
    ENTER(0x8c09a280u);
    FRAME(12);
    uint32_t level = *VIEW(uint32_t, gt_ptr(c) + 0x60u);
    *EDIT(int16_t, level + 0x4Eu) = *VIEW(int16_t, c->r[5] + 4u);
    toggle_fog_commit(c);
    c->r[0] = 2u;
}

/* 0x8C09A2E0: SIGNAL_HandleFogFar */
PORT(8c09a2e0) {
    ENTER(0x8c09a2e0u);
    FRAME(12);
    uint32_t level = *VIEW(uint32_t, gt_ptr(c) + 0x60u);
    *EDIT(int16_t, level + 0x4Cu) = *VIEW(int16_t, c->r[5] + 4u);
    toggle_fog_commit(c);
    c->r[0] = 2u;
}

/* 0x8C09A340 / 0x8C09A360: vertex morph toggle */
PORT(8c09a340) { ENTER(0x8c09a340u); *EDIT(uint32_t, *VIEW(uint32_t, c->r[5] + 4u)) &= ~2u; c->r[0] = 2u; }
PORT(8c09a360) { ENTER(0x8c09a360u); *EDIT(uint32_t, *VIEW(uint32_t, c->r[5] + 4u)) |= 2u;  c->r[0] = 2u; }

/* 0x8C09A380: SIGNAL_HandleLogicValue */
PORT(8c09a380) {
    ENTER(0x8c09a380u);
    uint32_t sig = c->r[5];
    uint32_t idx = *VIEW(uint32_t, sig + 4u);
    *EDIT(uint32_t, SIGNAL_LOGIC_VALUES + (idx << 2)) = *VIEW(uint32_t, sig + 8u);
    c->r[0] = 3u;
}

/* 0x8C09A3A0: SIGNAL_HandleCameraShake */
PORT(8c09a3a0) {
    ENTER(0x8c09a3a0u);
    uint32_t sig = c->r[5];
    uint32_t cam = *VIEW(uint32_t, gt_ptr(c) + 0x64u);
    int32_t amp = *VIEW(int32_t, sig + 4u);
    int32_t dur = *VIEW(int32_t, sig + 8u);
    int32_t cur_amp = *VIEW(int32_t, cam + 0xCCu);
    if (cur_amp == 0) {
        *EDIT(int32_t, cam + 0xCCu) = amp;
        *EDIT(int32_t, cam + 0xD0u) = dur;
    } else {
        *EDIT(int32_t, cam + 0xCCu) = cur_amp >= amp ? cur_amp : amp;
        int32_t cur_dur = *VIEW(int32_t, cam + 0xD0u);
        *EDIT(int32_t, cam + 0xD0u) = cur_dur >= dur ? cur_dur : dur;
    }
    c->r[0] = 3u;
}

static uint32_t logic_addr(uint8_t idx) { return SIGNAL_LOGIC_VALUES + ((uint32_t)idx << 2); }

/* 0x8C09A400..0x8C09A5A0: logic binary ALU ops */
PORT(8c09a400) {
    ENTER(0x8c09a400u);
    uint32_t s = c->r[5];
    *EDIT(uint32_t, logic_addr(*VIEW(uint8_t, s + 4u))) =
        *VIEW(uint32_t, logic_addr(*VIEW(uint8_t, s + 5u))) & *VIEW(uint32_t, logic_addr(*VIEW(uint8_t, s + 6u)));
    c->r[0] = 2u;
}
PORT(8c09a440) {
    ENTER(0x8c09a440u);
    uint32_t s = c->r[5];
    *EDIT(uint32_t, logic_addr(*VIEW(uint8_t, s + 4u))) =
        *VIEW(uint32_t, logic_addr(*VIEW(uint8_t, s + 5u))) | *VIEW(uint32_t, logic_addr(*VIEW(uint8_t, s + 6u)));
    c->r[0] = 2u;
}
PORT(8c09a480) {
    ENTER(0x8c09a480u);
    uint32_t s = c->r[5];
    *EDIT(uint32_t, logic_addr(*VIEW(uint8_t, s + 4u))) =
        *VIEW(uint32_t, logic_addr(*VIEW(uint8_t, s + 5u))) ^ *VIEW(uint32_t, logic_addr(*VIEW(uint8_t, s + 6u)));
    c->r[0] = 2u;
}
PORT(8c09a4c0) {
    ENTER(0x8c09a4c0u);
    uint32_t s = c->r[5];
    *EDIT(int32_t, logic_addr(*VIEW(uint8_t, s + 4u))) =
        *VIEW(int32_t, logic_addr(*VIEW(uint8_t, s + 5u))) * *VIEW(int32_t, logic_addr(*VIEW(uint8_t, s + 6u)));
    c->r[0] = 2u;
}
PORT(8c09a500) {
    ENTER(0x8c09a500u);
    FRAME(8);
    uint32_t s = c->r[5];
    uint8_t dst = *VIEW(uint8_t, s + 4u);
    int32_t lhs = *VIEW(int32_t, logic_addr(*VIEW(uint8_t, s + 5u)));
    int32_t rhs = *VIEW(int32_t, logic_addr(*VIEW(uint8_t, s + 6u)));
    *EDIT(int32_t, logic_addr(dst)) = mrt_sdiv(c, lhs, rhs);
    c->r[0] = 2u;
}
PORT(8c09a560) {
    ENTER(0x8c09a560u);
    uint32_t s = c->r[5];
    *EDIT(int32_t, logic_addr(*VIEW(uint8_t, s + 4u))) =
        *VIEW(int32_t, logic_addr(*VIEW(uint8_t, s + 5u))) + *VIEW(int32_t, logic_addr(*VIEW(uint8_t, s + 6u)));
    c->r[0] = 2u;
}
PORT(8c09a5a0) {
    ENTER(0x8c09a5a0u);
    uint32_t s = c->r[5];
    *EDIT(int32_t, logic_addr(*VIEW(uint8_t, s + 4u))) =
        *VIEW(int32_t, logic_addr(*VIEW(uint8_t, s + 5u))) - *VIEW(int32_t, logic_addr(*VIEW(uint8_t, s + 6u)));
    c->r[0] = 2u;
}

/* ---- conditional & control-flow signal handlers ----------------------------------------------- */

static uint32_t branch_signal(kr_ctx *c, uint32_t inst, uint32_t target, int cond, int stop_on_false_null) {
    if (cond) {
        if (!target) return 3u;
        call_signal_handle(c, inst, target);
        return 0u;
    }
    if (stop_on_false_null && !target) return 0u;
    return 3u;
}

PORT(8c09a5e0) {
    ENTER(0x8c09a5e0u); FRAME(8);
    uint32_t inst = c->r[4], s = c->r[5];
    int cond = *VIEW(uint32_t, logic_addr(*VIEW(uint8_t, s + 4u))) != 0u;
    c->r[0] = branch_signal(c, inst, *VIEW(uint32_t, s + 8u), cond, 1);
}
PORT(8c09a640) {
    ENTER(0x8c09a640u); FRAME(8);
    uint32_t inst = c->r[4], s = c->r[5];
    int cond = *VIEW(uint32_t, logic_addr(*VIEW(uint8_t, s + 4u))) == 0u;
    c->r[0] = branch_signal(c, inst, *VIEW(uint32_t, s + 8u), cond, 1);
}
PORT(8c09a6a0) {
    ENTER(0x8c09a6a0u); FRAME(8);
    uint32_t inst = c->r[4], s = c->r[5];
    int cond = *VIEW(uint32_t, logic_addr(*VIEW(uint8_t, s + 4u))) != 0u;
    c->r[0] = branch_signal(c, inst, *VIEW(uint32_t, s + 8u), cond, 0);
}
PORT(8c09a700) {
    ENTER(0x8c09a700u); FRAME(8);
    uint32_t inst = c->r[4], s = c->r[5];
    int cond = *VIEW(uint32_t, logic_addr(*VIEW(uint8_t, s + 4u))) == 0u;
    c->r[0] = branch_signal(c, inst, *VIEW(uint32_t, s + 8u), cond, 0);
}
PORT(8c09a760) {
    ENTER(0x8c09a760u); FRAME(8);
    uint32_t inst = c->r[4], s = c->r[5];
    int cond = *VIEW(uint32_t, logic_addr(*VIEW(uint8_t, s + 4u))) ==
               *VIEW(uint32_t, logic_addr(*VIEW(uint8_t, s + 5u)));
    c->r[0] = branch_signal(c, inst, *VIEW(uint32_t, s + 8u), cond, 1);
}
PORT(8c09a7c0) {
    ENTER(0x8c09a7c0u); FRAME(8);
    uint32_t inst = c->r[4], s = c->r[5];
    int cond = *VIEW(uint32_t, logic_addr(*VIEW(uint8_t, s + 4u))) ==
               (uint32_t)(*VIEW(uint8_t, s + 5u));
    c->r[0] = branch_signal(c, inst, *VIEW(uint32_t, s + 8u), cond, 1);
}

/* 0x8C09A820: SIGNAL_HandleCallSignal */
PORT(8c09a820) {
    ENTER(0x8c09a820u); FRAME(8);
    uint32_t inst = c->r[4], sub = *VIEW(uint32_t, c->r[5] + 4u);
    if (sub) call_signal_handle(c, inst, sub + 4u);
    c->r[0] = 2u;
}

/* 0x8C09A860: SIGNAL_HandleCall2PSignal */
PORT(8c09a860) {
    ENTER(0x8c09a860u); FRAME(16);
    uint32_t inst = c->r[4], sig = c->r[5];
    if ((int32_t)call_num_players(c) > 1) {
        call_signal_handle(c, inst, *VIEW(uint32_t, sig + 4u) + 4u);
    }
    c->r[0] = 2u;
}

/* 0x8C09A8A0: SIGNAL_HandleEnd2p */
PORT(8c09a8a0) {
    ENTER(0x8c09a8a0u); FRAME(8);
    c->r[0] = ((int32_t)call_num_players(c) > 1) ? 0u : 1u;
}

/* 0x8C09A8E0: SIGNAL_HandleEndIfNotPlayer */
PORT(8c09a8e0) {
    ENTER(0x8c09a8e0u);
    c->r[0] = (*VIEW(uint32_t, c->r[4] + 0x18u) & 0x2000u) ? 1u : 0u;
}

/* 0x8C09A900: SIGNAL_HandleMapSize */
PORT(8c09a900) {
    ENTER(0x8c09a900u); FRAME(8);
    uint32_t s = c->r[5];
    c->r[4] = (uint32_t)(int32_t)(*VIEW(int16_t, s + 4u));
    c->r[5] = (uint32_t)(int32_t)(*VIEW(int16_t, s + 6u));
    c->r[6] = (uint32_t)(int32_t)(*VIEW(int16_t, s + 8u));
    c->r[7] = (uint32_t)(int32_t)(*VIEW(int16_t, s + 10u));
    CALL(MAP_SET_SIZE);
    c->r[0] = 3u;
}

/* 0x8C09A940: SIGNAL_HandleObTableChange */
PORT(8c09a940) {
    ENTER(0x8c09a940u); FRAME(8);
    uint32_t s = c->r[5];
    c->r[4] = s + 4u;
    c->r[5] = *VIEW(uint32_t, s + 12u);
    CALL(OBTABLE_REGISTER_SCRIPT);
    c->r[0] = 4u;
}

/* 0x8C09A980: SIGNAL_HandleOffset */
PORT(8c09a980) {
    ENTER(0x8c09a980u); FRAME(8);
    uint32_t inst = c->r[4], s = c->r[5];
    uint32_t fn = *VIEW(uint32_t, inst + 0xF8u);
    if (fn) {
        c->r[4] = inst;
        c->r[5] = gt_ptr(c);
        c->r[6] = 2005u;
        c->r[7] = s + 4u;
        CALL(fn);
    }
    c->r[0] = 3u;
}

/* 0x8C09A9C0..0x8C09AB40: goto / label / end / gosub / zsignal */
PORT(8c09a9c0) {
    ENTER(0x8c09a9c0u); FRAME(8);
    uint32_t inst = c->r[4], target = *VIEW(uint32_t, c->r[5] + 4u);
    if (target) call_signal_handle(c, inst, target);
    c->r[0] = 0u;
}
PORT(8c09aa00) { ENTER(0x8c09aa00u); c->r[0] = 1u; }
PORT(8c09aa20) { ENTER(0x8c09aa20u); c->r[0] = 0u; }
PORT(8c09aa40) {
    ENTER(0x8c09aa40u); FRAME(8);
    call_signal_handle(c, c->r[4], *VIEW(uint32_t, c->r[5] + 4u));
    c->r[0] = 2u;
}
PORT(8c09ab20) { ENTER(0x8c09ab20u); c->r[0] = 4u; }
PORT(8c09ab40) { ENTER(0x8c09ab40u); c->r[0] = 2u; }

/* ---- music, level change, object groups, wipe, voice, sky & zone handlers --------------------- */

PORT(8c09ac20) {
    ENTER(0x8c09ac20u); FRAME(8);
    c->r[4] = *VIEW(uint32_t, c->r[5] + 4u);
    CALL(SOUND_MUSIC_CTRL);
    c->r[0] = 2u;
}
PORT(8c09ac40) { ENTER(0x8c09ac40u); send_sound_cmd3(c, c->r[5]); c->r[0] = 3u; }

/* 0x8C09AC80: SIGNAL_HandleLevelChange */
PORT(8c09ac80) {
    ENTER(0x8c09ac80u); FRAME(48);
    uint32_t name = c->r[5] + 4u;
    c->r[4] = name;
    CALL(LEVEL_NAME_VALID);
    if (c->r[0]) {
        c->r[4] = IN_FRAME(0);
        c->r[5] = IN_FRAME(16);
        c->r[6] = name;
        CALL(LOAD_SPLIT_AREA);
        c->r[4] = IN_FRAME(0);
        c->r[5] = IN_FRAME(16);
        c->r[6] = gt_ptr(c);
        CALL(LOAD_CHANGE_LEVEL);
    }
    c->r[0] = 6u;
}

/* 0x8C09ACE0: SIGNAL_HandleHideObjectGroup */
PORT(8c09ace0) {
    ENTER(0x8c09ace0u); FRAME(24);
    uint32_t inst = c->r[4], grp = *VIEW(uint32_t, c->r[5] + 4u);
    int32_t count = *VIEW(int32_t, grp);
    for (int32_t i = 0; i < count; i++) {
        signal_hide_intro(c, *VIEW(uint32_t, grp + 4u + (uint32_t)i * 4u), inst);
        if (i + 1 < count) SPEND(6);
    }
    c->r[0] = 2u;
}

/* 0x8C09AD40: SIGNAL_HandleUnhideObjectGroup */
PORT(8c09ad40) {
    ENTER(0x8c09ad40u); FRAME(24);
    uint32_t inst = c->r[4], grp = *VIEW(uint32_t, c->r[5] + 4u);
    int32_t count = *VIEW(int32_t, grp);
    for (int32_t i = 0; i < count; i++) {
        signal_unhide_intro(c, *VIEW(uint32_t, grp + 4u + (uint32_t)i * 4u), inst);
        if (i + 1 < count) SPEND(6);
    }
    c->r[0] = 2u;
}

/* 0x8C09B6E0: SIGNAL_HandleScreenWipe */
PORT(8c09b6e0) {
    ENTER(0x8c09b6e0u);
    uint32_t inst = c->r[4], s = c->r[5];
    if (*VIEW(uint32_t, inst + 0x18u) & 0x2000u) {
        uint32_t gt = gt_ptr(c);
        int16_t speed = *VIEW(int16_t, s + 6u);
        *EDIT(int16_t, gt + 0x180F4u) = speed;
        *EDIT(int16_t, gt + 0x180F8u) = (int16_t)(speed < 0 ? -speed : speed);
        *EDIT(int16_t, gt + 0x180FCu) = *VIEW(int16_t, s + 4u);
    }
    c->r[0] = 2u;
}

/* 0x8C09B740..0x8C09B800: legacy voice stubs */
PORT(8c09b740) { ENTER(0x8c09b740u); c->r[0] = 2u; }
PORT(8c09b760) { ENTER(0x8c09b760u); c->r[0] = 2u; }
PORT(8c09b780) { ENTER(0x8c09b780u); c->r[0] = 3u; }
PORT(8c09b7a0) { ENTER(0x8c09b7a0u); c->r[0] = 3u; }
PORT(8c09b7c0) { ENTER(0x8c09b7c0u); c->r[0] = 1u; }
PORT(8c09b7e0) { ENTER(0x8c09b7e0u); c->r[0] = 1u; }
PORT(8c09b800) { ENTER(0x8c09b800u); c->r[0] = 1u; }

/* 0x8C09B820: SIGNAL_HandleIntroActive */
PORT(8c09b820) {
    ENTER(0x8c09b820u); FRAME(8);
    uint32_t inst = c->r[4], s = c->r[5];
    uint32_t intro = *VIEW(uint32_t, s + 4u);
    if (intro && ((*VIEW(uint32_t, intro + 0x18u) & 24u) == 8u)) {
        uint32_t target = *VIEW(uint32_t, s + 8u);
        if (target) {
            call_signal_handle(c, inst, target);
            c->r[0] = 0u;
            return;
        }
    }
    c->r[0] = 2u;
}

/* 0x8C09B880: SIGNAL_HandleGotoPos */
PORT(8c09b880) {
    ENTER(0x8c09b880u); FRAME(16);
    *EDIT(int16_t, IN_FRAME(6)) = 0;
    CALL(0x8c098f00u);
    c->r[0] = 3u;
}

/* 0x8C09B8C0..0x8C09BC80: blend, misc, times, colors, sky/horizon/ground, relocate */
PORT(8c09b8c0) {
    ENTER(0x8c09b8c0u);
    *EDIT(uint32_t, *VIEW(uint32_t, gt_ptr(c) + 0x60u) + 0x50u) = *VIEW(uint32_t, c->r[5] + 4u);
    c->r[0] = 2u;
}
PORT(8c09b8e0) {
    ENTER(0x8c09b8e0u);
    uint32_t s = c->r[5];
    *EDIT(uint32_t, gt_ptr(c) + (*VIEW(uint32_t, s + 4u) << 2) + 0x18144u) = *VIEW(uint32_t, s + 8u);
    c->r[0] = 3u;
}
PORT(8c09b920) {
    ENTER(0x8c09b920u);
    uint32_t s = c->r[5], dst = *VIEW(uint32_t, s + 4u);
    if (dst) *EDIT(uint32_t, dst + 4u) = *VIEW(uint32_t, s + 8u);
    c->r[0] = 3u;
}

static void copy_rgb3(kr_ctx *c, uint32_t dst, uint32_t sig) {
    (void)c;
    *EDIT(uint8_t, dst + 0u) = *VIEW(uint8_t, sig + 4u);
    *EDIT(uint8_t, dst + 1u) = *VIEW(uint8_t, sig + 5u);
    *EDIT(uint8_t, dst + 2u) = *VIEW(uint8_t, sig + 6u);
}

PORT(8c09b940) { ENTER(0x8c09b940u); copy_rgb3(c, gt_ptr(c) + 0x180F0u, c->r[5]); c->r[0] = 2u; }

/* 0x8C09B980: SIGNAL_HandleFarColor */
PORT(8c09b980) {
    ENTER(0x8c09b980u);
    uint32_t level = *VIEW(uint32_t, gt_ptr(c) + 0x60u);
    copy_rgb3(c, level + 0x40u, c->r[5]);
    uint32_t r = *VIEW(uint8_t, level + 0x40u);
    uint32_t g = *VIEW(uint8_t, level + 0x41u);
    uint32_t b = *VIEW(uint8_t, level + 0x42u);
    *EDIT(uint32_t, FAR_COLOR_R_INT) = r;
    *EDIT(uint32_t, FAR_COLOR_G_INT) = g;
    *EDIT(uint32_t, FAR_COLOR_B_INT) = b;
    const float inv256 = 1.0f / 256.0f;
    *EDIT(float, FAR_COLOR_R_FLT) = (float)r * inv256;
    *EDIT(float, FAR_COLOR_G_FLT) = (float)g * inv256;
    *EDIT(float, FAR_COLOR_B_FLT) = (float)b * inv256;
    c->r[0] = 2u;
}

PORT(8c09ba40) { ENTER(0x8c09ba40u); copy_rgb3(c, *VIEW(uint32_t, gt_ptr(c) + 0x60u) + 0x44u, c->r[5]); c->r[0] = 2u; }
PORT(8c09ba80) { ENTER(0x8c09ba80u); copy_rgb3(c, *VIEW(uint32_t, gt_ptr(c) + 0x60u) + 0x48u, c->r[5]); c->r[0] = 2u; }
PORT(8c09bac0) { ENTER(0x8c09bac0u); copy_rgb3(c, gt_ptr(c) + 0x180D0u, c->r[5]); c->r[0] = 2u; }
PORT(8c09bb00) { ENTER(0x8c09bb00u); copy_rgb3(c, gt_ptr(c) + 0x180D4u, c->r[5]); c->r[0] = 2u; }
PORT(8c09bb40) { ENTER(0x8c09bb40u); copy_rgb3(c, gt_ptr(c) + 0x180D8u, c->r[5]); c->r[0] = 2u; }
PORT(8c09bb80) { ENTER(0x8c09bb80u); copy_rgb3(c, gt_ptr(c) + 0x180E0u, c->r[5]); c->r[0] = 2u; }
PORT(8c09bbc0) { ENTER(0x8c09bbc0u); copy_rgb3(c, gt_ptr(c) + 0x180DCu, c->r[5]); c->r[0] = 2u; }
PORT(8c09bc00) { ENTER(0x8c09bc00u); *EDIT(uint32_t, gt_ptr(c) + 0x180E4u) = *VIEW(uint32_t, c->r[5] + 4u); c->r[0] = 2u; }
PORT(8c09bc20) { ENTER(0x8c09bc20u); *EDIT(uint32_t, gt_ptr(c) + 0x180E8u) = *VIEW(uint32_t, c->r[5] + 4u); c->r[0] = 2u; }
PORT(8c09bc40) { ENTER(0x8c09bc40u); *EDIT(uint32_t, gt_ptr(c) + 0x180ECu) = *VIEW(uint32_t, c->r[5] + 4u); c->r[0] = 2u; }
PORT(8c09bc60) { ENTER(0x8c09bc60u); *EDIT(uint32_t, gt_ptr(c) + 0x180CCu) = *VIEW(uint32_t, c->r[5] + 4u); c->r[0] = 2u; }
PORT(8c09bc80) { ENTER(0x8c09bc80u); FRAME(8); CALL(SIGNAL_RELOCATE_IMPL); }

/* 0x8C09BE00 / 0x8C09BE40: no-remove flag toggle */
PORT(8c09be00) {
    ENTER(0x8c09be00u);
    uint32_t intro = *VIEW(uint32_t, c->r[5] + 4u);
    if (intro) {
        *EDIT(uint32_t, intro + 0x18u) |= 0x2000u;
        uint32_t inst = *VIEW(uint32_t, intro + 0x20u);
        if (inst) *EDIT(uint32_t, inst + 0x10u) |= 0x400u;
    }
    c->r[0] = 2u;
}
PORT(8c09be40) {
    ENTER(0x8c09be40u);
    uint32_t intro = *VIEW(uint32_t, c->r[5] + 4u);
    if (intro) {
        uint32_t inst = *VIEW(uint32_t, intro + 0x20u);
        *EDIT(uint32_t, intro + 0x18u) &= ~0x2000u;
        if (inst) *EDIT(uint32_t, inst + 0x10u) &= ~0x400u;
    }
    c->r[0] = 2u;
}

/* 0x8C09BE80 / 0x8C09BF00: hide/unhide zone visibility masks */
PORT(8c09be80) {
    ENTER(0x8c09be80u); FRAME(12);
    uint32_t inst = c->r[4], zones = *VIEW(uint32_t, c->r[5] + 4u);
    if (!inst || !(*VIEW(uint32_t, inst + 0x18u) & 0x40000u)) {
        uint8_t bit = (uint8_t)(call_view_mask(c, inst) << 2);
        if (bit && zones) {
            for (uint32_t p = zones; *VIEW(uint32_t, p); ) {
                *EDIT(uint8_t, *VIEW(uint32_t, p) + 0x0Cu) |= bit;
                p += 4u;
                SPEND(8);
            }
        }
    }
    c->r[0] = 2u;
}
PORT(8c09bf00) {
    ENTER(0x8c09bf00u); FRAME(12);
    uint32_t inst = c->r[4], zones = *VIEW(uint32_t, c->r[5] + 4u);
    uint8_t bit = (uint8_t)(call_view_mask(c, inst) << 2);
    if (bit && zones && *VIEW(uint32_t, zones)) {
        uint8_t keep = (uint8_t)(bit ^ 0xFFu);
        for (uint32_t p = zones; ; ) {
            *EDIT(uint8_t, *VIEW(uint32_t, p) + 0x0Cu) &= keep;
            p += 4u;
            if (!*VIEW(uint32_t, p)) break;
            SPEND(8);
        }
    }
    c->r[0] = 2u;
}

/* 0x8C09BF60..0x8C09C0A0: lightGroupWho, emap, drawObject, forceEmap, animFrame, giveReward */
PORT(8c09bf60) {
    ENTER(0x8c09bf60u);
    uint32_t s = c->r[5], intro = *VIEW(uint32_t, s + 4u);
    if (intro) {
        uint32_t inst = *VIEW(uint32_t, intro + 0x20u);
        if (inst) *EDIT(int16_t, inst + 0x8Eu) = (int16_t)(*VIEW(uint8_t, s + 8u));
    }
    c->r[0] = 3u;
}
PORT(8c09bfa0) {
    ENTER(0x8c09bfa0u);
    int32_t idx = *VIEW(int32_t, c->r[5] + 4u);
    *EDIT(uint8_t, c->r[4] + 0xDAu) = (uint8_t)(idx < 0 ? 0 : idx);
    c->r[0] = 2u;
}
PORT(8c09bfc0) {
    ENTER(0x8c09bfc0u);
    uint32_t *flags = EDIT(uint32_t, c->r[4] + 0x10u);
    *flags = (*VIEW(int16_t, c->r[5] + 4u) != 0) ? (*flags & ~0x800u) : (*flags | 0x800u);
    c->r[0] = 2u;
}
PORT(8c09c000) {
    ENTER(0x8c09c000u);
    uint32_t *flags = EDIT(uint32_t, c->r[4] + 0x18u);
    *flags = (*VIEW(uint32_t, c->r[5] + 4u) != 0u) ? (*flags | 0x10u) : (*flags & ~0x10u);
    c->r[0] = 2u;
}
PORT(8c09c040) { ENTER(0x8c09c040u); c->r[0] = 1u; }
PORT(8c09c060) {
    ENTER(0x8c09c060u);
    uint32_t inst = c->r[4], s = c->r[5];
    uint32_t obj = *VIEW(uint32_t, inst + 0x1Cu);
    int16_t anim = *VIEW(int16_t, s + 4u);
    int16_t frame = *VIEW(int16_t, s + 6u);
    if (obj) {
        uint32_t anim_list = *VIEW(uint32_t, obj + 0x14u);
        if (anim_list && anim < *VIEW(int16_t, obj + 0x0Eu)) {
            uint32_t anim_hdr = *VIEW(uint32_t, anim_list + ((uint32_t)(int32_t)anim << 2));
            if (frame < *VIEW(int16_t, anim_hdr + 2u)) {
                *EDIT(int16_t, inst + 0x6Eu) = anim;
                *EDIT(int16_t, inst + 0x5Eu) = frame;
            }
        }
    }
    c->r[0] = 2u;
}
PORT(8c09c0a0) {
    ENTER(0x8c09c0a0u); FRAME(8);
    uint32_t racer = call_racer_from_inst(c, c->r[4]);
    if (racer && *VIEW(int32_t, racer + 4u) < 0) {
        *EDIT(uint32_t, racer + 0xA0u) = 30u;
    }
    c->r[0] = 1u;
}

/* 0x8C09C160..0x8C09C440: rumble, fade, chunks, voice env, shortcut */
PORT(8c09c160) {
    ENTER(0x8c09c160u); FRAME(8);
    int16_t ch = *VIEW(int16_t, c->r[5] + 4u);
    if (ch < 0) {
        CALL(RUMBLE_STOP_ALL);
    } else {
        c->r[4] = (uint32_t)(int32_t)ch;
        CALL(RUMBLE_STOP);
    }
    c->r[0] = 2u;
}
PORT(8c09c1a0) { ENTER(0x8c09c1a0u); FRAME(16); CALL(RUMBLE_SET_VOL); c->r[0] = 3u; }

PORT(8c09c200) {
    ENTER(0x8c09c200u); FRAME(16);
    uint32_t inst = c->r[4], s = c->r[5];
    uint32_t mask = call_view_mask(c, inst);
    uint32_t intro = *VIEW(uint32_t, s + 4u);
    if (intro && mask) {
        *EDIT(uint32_t, intro + 0x18u) &= ~(mask << 15);
        int32_t rate = *VIEW(int32_t, s + 8u);
        if (rate > 255) rate = 255;
        c->r[4] = intro;
        CALL(INSTANCE_BIRTH_BY_INTRO);
        if (c->r[0]) {
            c->r[4] = c->r[0];
            c->r[5] = (uint32_t)rate;
            c->r[6] = 1u;
            CALL(SIGNAL_START_FADE);
        }
    }
    c->r[0] = 3u;
}
PORT(8c09c280) {
    ENTER(0x8c09c280u); FRAME(16);
    uint32_t inst = c->r[4], s = c->r[5];
    uint32_t mask = call_view_mask(c, inst);
    uint32_t intro = *VIEW(uint32_t, s + 4u);
    if (intro && mask) {
        int32_t rate = *VIEW(int32_t, s + 8u);
        if (rate > 255) rate = 255;
        uint32_t obj_inst = *VIEW(uint32_t, intro + 0x20u);
        if (obj_inst) {
            c->r[4] = obj_inst;
            c->r[5] = (uint32_t)rate;
            c->r[6] = 0u;
            CALL(SIGNAL_START_FADE);
        } else {
            *EDIT(uint32_t, intro + 0x18u) |= (mask << 15);
        }
    }
    c->r[0] = 3u;
}
PORT(8c09c300) {
    ENTER(0x8c09c300u); FRAME(24);
    uint32_t inst = c->r[4];
    int32_t count = *VIEW(int32_t, c->r[5] + 4u);
    c->r[4] = CHUNKY_NAME_ADDR;
    CALL(OBTABLE_FIND_OBJECT);
    uint32_t obj = c->r[0];
    if (obj) {
        for (int32_t i = count - 1; i >= 0; i--) {
            c->r[4] = inst;
            c->r[5] = obj;
            CALL(INSTANCE_BIRTH_OBJECT);
            if (i > 0) SPEND(8);
        }
    }
    c->r[0] = 2u;
}
PORT(8c09c360) { ENTER(0x8c09c360u); c->r[0] = 3u; }
PORT(8c09c380) { ENTER(0x8c09c380u); c->r[0] = 1u; }
PORT(8c09c3a0) { ENTER(0x8c09c3a0u); c->r[0] = 1u; }
PORT(8c09c440) { ENTER(0x8c09c440u); c->r[0] = 4u; }

/* ---- remaining complex signal handlers & timer/lookup engine ---------------------------------- */

#define ROT_MATRIX_FN           0x8C062800u
#define CAM_CINEMATIC_CMD       0x8C06CDC0u
#define FONT_PRINT_FN           0x8C07D640u
#define FX_INIT_SHARD_POS       0x8C07ED00u
#define FX_UPDATE_SHARD         0x8C07EDE0u
#define FX_SPAWN_SHARD          0x8C07F440u
#define FX_REGISTER_SHARD       0x8C081AA0u
#define PRNG_NEXT               0x8C084FA0u
#define GAMEPAD_CLEAR_FN        0x8C085B40u
#define STUB_ASSERT_FN          0x8C085B60u
#define INSTANCE_BIRTH_INTRO    0x8C0875C0u
#define INSTANCE_INTRO_CMD      0x8C088620u
#define INSTANCE_GET_PLAYER_BIT 0x8C0889A0u
#define MATH3D_ROT_Z            0x8C08FD40u
#define RUMBLE_PLAY_FN          0x8C097740u
#define GAMEVAL_DEFAULT_FN      0x8C097BA0u
#define SCRIPT_TRANSFORM_PT     0x8C0980C0u
#define SIGNAL_RELOCATE_STUB    0x8C098F00u
#define RACER_GET_BY_IDX        0x8C0ADCC0u
#define GLUE_MENU_SHOW          0x8C0AFCE0u
#define GLUE_MENU_HIDE          0x8C0AFE60u
#define SFX_MUTE_A              0x8C0D5740u
#define SFX_UNMUTE_A            0x8C0D5780u
#define SFX_MUTE_B              0x8C0D5B40u
#define SFX_UNMUTE_B            0x8C0D5B80u
#define SFX_PLAY_ID             0x8C0D5D80u
#define PRINTF_FN               0x8C0E48D8u
#define MEMSET_FN               0x8C0E4870u

#define SIG_CINEMATIC_STR       0x8C1183E8u
#define SIG_INTRO_STR           0x8C1183F4u
#define SIG_MISSING_ORPHAN_STR  0x8C118400u
#define SIG_DBGPRINT_FMT        0x8C118458u
#define SIG_DBGDISP_FMT         0x8C118460u
#define SIG_VARS_FMT            0x8C118AE4u
#define SIG_GAMEVAL_TABLE       0x8C13D3A0u
#define SIG_DBG_HEAD_ADDR       0x8C13D3A8u
#define SIG_DBG_COUNT_ADDR      0x8C13D3ACu
#define SIG_FONT_CURSOR_ADDR    0x8C1CECF8u
#define SIG_FX_POOL_ADDR        0x8C1CED4Cu
#define SIG_DBG_RING_ADDR       0x8C1CF73Cu
#define SIG_TIMERS_ADDR         0x8C1CF7BCu
#define SIG_TIMERS_END          0x8C1CFA3Cu
#define SIG_VARS_ADDR           0x8C1CFA3Cu
#define SIG_MAX_VAL_ADDR        0x8C1CFB38u
#define SIG_PRINTS_ADDR         0x8C1CFB3Cu
#define SIG_PRINTS_END          0x8C1CFBBCu

/* 0x8C098E80: SIGNAL_HandleCameraCommand */
PORT(8c098e80) {
    ENTER(0x8c098e80u);
    uint32_t sig = c->r[5];
    uint32_t arg = sig + 4u;
    uint32_t words = *VIEW(uint32_t, sig + 0x0Cu);
    uint32_t w0 = *VIEW(uint32_t, arg);
    uint32_t w1 = *VIEW(uint32_t, arg + 4u);
    if (w0 == *VIEW(uint32_t, SIG_CINEMATIC_STR) && w1 == *VIEW(uint32_t, SIG_CINEMATIC_STR + 4u)) {
        c->r[4] = *VIEW(uint32_t, gt_ptr(c) + 0x64u);
        c->r[5] = arg;
        CALL(CAM_CINEMATIC_CMD);
    } else if (w0 == *VIEW(uint32_t, SIG_INTRO_STR) && w1 == *VIEW(uint32_t, SIG_INTRO_STR + 4u)) {
        c->r[4] = *VIEW(uint32_t, gt_ptr(c) + 0x64u);
        c->r[5] = arg;
        CALL(INSTANCE_INTRO_CMD);
    }
    c->r[0] = words + 1u;
}

/* 0x8C098F20: SIGNAL_HandleRelocate_Impl */
PORT(8c098f20) {
    ENTER(0x8c098f20u);
    uint32_t inst = c->r[4], sig = c->r[5];
    FRAME(24);
    uint32_t rot_vec = c->r[15];
    uint32_t delta = c->r[15] + 16u;
    int16_t dx = (int16_t)(*VIEW(int16_t, inst + 0x58u) - *VIEW(int16_t, sig + 4u));
    int16_t dy = (int16_t)(*VIEW(int16_t, inst + 0x5Au) - *VIEW(int16_t, sig + 6u));
    int16_t dz = (int16_t)(*VIEW(int16_t, inst + 0x5Cu) - *VIEW(int16_t, sig + 8u));
    *EDIT(int16_t, rot_vec + 0u) = dx;
    *EDIT(int16_t, rot_vec + 2u) = dy;
    *EDIT(int16_t, rot_vec + 4u) = dz;
    *EDIT(int16_t, rot_vec + 6u) = 0;
    c->r[4] = rot_vec;
    c->r[5] = (uint32_t)(int32_t)*VIEW(int16_t, sig + 0x0Au);
    CALL(MATH3D_ROT_Z);
    *EDIT(int16_t, delta + 0u) = (int16_t)(-dx + *VIEW(int16_t, sig + 0x0Cu) + *VIEW(int16_t, rot_vec + 0u));
    *EDIT(int16_t, delta + 2u) = (int16_t)(-dy + *VIEW(int16_t, sig + 0x0Eu) + *VIEW(int16_t, rot_vec + 2u));
    *EDIT(int16_t, delta + 4u) = (int16_t)(-dz + *VIEW(int16_t, sig + 0x10u) + *VIEW(int16_t, rot_vec + 4u));
    *EDIT(int16_t, delta + 6u) = *VIEW(int16_t, sig + 0x0Au);
    c->r[4] = inst;
    c->r[5] = delta;
    CALL(SIGNAL_RELOCATE_STUB);
    c->r[0] = 5u;
}

/* 0x8C0994C0: SIGNAL_HandleBirthObject */
PORT(8c0994c0) {
    ENTER(0x8c0994c0u);
    uint32_t inst = c->r[4];
    uint32_t intro = *VIEW(uint32_t, c->r[5] + 4u);
    if (intro != 0u && (*VIEW(uint32_t, intro + 0x18u) & 24u) == 0u) {
        c->r[4] = inst;
        CALL(INSTANCE_GET_PLAYER_BIT);
        *EDIT(uint32_t, intro + 0x18u) = *VIEW(uint32_t, intro + 0x18u) & ~(c->r[0] << 15);
        c->r[4] = intro;
        CALL(INSTANCE_BIRTH_INTRO);
        uint32_t born = c->r[0];
        if (born != 0u && inst != 0u) {
            *EDIT(int16_t, born + 0x58u) = *VIEW(int16_t, inst + 0x58u);
            *EDIT(int16_t, born + 0x5Au) = *VIEW(int16_t, inst + 0x5Au);
            *EDIT(int16_t, born + 0x5Cu) = *VIEW(int16_t, inst + 0x5Cu);
            *EDIT(int16_t, born + 0x60u) = *VIEW(int16_t, inst + 0x60u);
            *EDIT(int16_t, born + 0x62u) = *VIEW(int16_t, inst + 0x62u);
            *EDIT(int16_t, born + 0x64u) = *VIEW(int16_t, inst + 0x64u);
            *EDIT(int16_t, born + 0x66u) = *VIEW(int16_t, inst + 0x66u);
            int16_t ox, oy, oz;
            uint32_t pintro = *VIEW(uint32_t, inst + 0x20u);
            if (pintro != 0u) {
                ox = (int16_t)(*VIEW(int16_t, intro + 0x10u) - *VIEW(int16_t, pintro + 0x10u));
                oy = (int16_t)(*VIEW(int16_t, intro + 0x12u) - *VIEW(int16_t, pintro + 0x12u));
                oz = (int16_t)(*VIEW(int16_t, intro + 0x14u) - *VIEW(int16_t, pintro + 0x14u));
            } else {
                ox = *VIEW(int16_t, intro + 0x10u);
                oy = *VIEW(int16_t, intro + 0x12u);
                oz = *VIEW(int16_t, intro + 0x14u);
            }
            FRAME(32);
            uint32_t mat = c->r[15];
            c->r[4] = born + 0x60u;
            c->r[5] = mat;
            CALL(ROT_MATRIX_FN);
            int16_t m[9];
            for (uint32_t i = 0; i < 9u; i++) m[i] = *VIEW(int16_t, mat + (i << 1));
            int16_t rx = (int16_t)((((int32_t)ox * m[0]) >> 12) + (((int32_t)oy * m[1]) >> 12) + (((int32_t)oz * m[2]) >> 12));
            int16_t ry = (int16_t)((((int32_t)ox * m[3]) >> 12) + (((int32_t)oy * m[4]) >> 12) + (((int32_t)oz * m[5]) >> 12));
            int16_t rz = (int16_t)((((int32_t)ox * m[6]) >> 12) + (((int32_t)oy * m[7]) >> 12) + (((int32_t)oz * m[8]) >> 12));
            *EDIT(int16_t, born + 0x58u) = (int16_t)(*VIEW(int16_t, born + 0x58u) + rx);
            *EDIT(int16_t, born + 0x5Au) = (int16_t)(*VIEW(int16_t, born + 0x5Au) + ry);
            *EDIT(int16_t, born + 0x5Cu) = (int16_t)(*VIEW(int16_t, born + 0x5Cu) + rz);
        }
    }
    c->r[0] = 2u;
}

/* 0x8C0996A0: SIGNAL_HandleBirthAt */
PORT(8c0996a0) {
    ENTER(0x8c0996a0u);
    uint32_t intro = *VIEW(uint32_t, c->r[5] + 4u);
    if (intro != 0u && (*VIEW(uint32_t, intro + 0x18u) & 24u) == 0u) {
        c->r[4] = intro;
        CALL(INSTANCE_BIRTH_INTRO);
    }
    c->r[0] = 2u;
}

/* 0x8C0996E0: SIGNAL_HandleBirthOrphan */
PORT(8c0996e0) {
    ENTER(0x8c0996e0u);
    uint32_t inst = c->r[4];
    uint32_t sig = c->r[5];
    uint32_t parent = ((*VIEW(int32_t, inst + 0x38u)) >= 0) ? inst : 0u;
    int16_t count = *VIEW(int16_t, sig + 8u);
    int32_t angle_step = mrt_sdiv(c, 0x1000, (int32_t)count);
    int32_t angle = parent ? (int32_t)*VIEW(int16_t, parent + 0x64u) : 0;
    int16_t radius_raw = *VIEW(int16_t, sig + 0x0Au);
    int scatter = (radius_raw < 0);
    int32_t radius = scatter ? -(int32_t)radius_raw : (int32_t)radius_raw;

    FRAME(32);
    uint32_t msg_buf = c->r[15] + 8u;
    for (int16_t i = 0; i < *VIEW(int16_t, sig + 8u); i++, angle += angle_step) {
        if (i > 0) SPEND(1244);
        uint32_t obj = *VIEW(uint32_t, sig + 4u);
        if (obj == 0u) {
            *EDIT(uint32_t, c->r[15]) = SIG_MISSING_ORPHAN_STR;
            CALL(PRINTF_FN);
            *EDIT(uint32_t, c->r[15]) = SIG_MISSING_ORPHAN_STR;
            CALL(FONT_PRINT_FN);
            CALL(GAMEPAD_CLEAR_FN);
        }
        if (scatter) {
            CALL(PRNG_NEXT);
            int32_t rv = (int32_t)c->r[0];
            int32_t ang = rv - ((rv < 0 ? (rv + 4095) : rv) >> 12) * 4096;
            *EDIT(int16_t, msg_buf + 0u) = (int16_t)((mrt_rcos(c, ang) * 64) >> 12);
            *EDIT(int16_t, msg_buf + 2u) = (int16_t)((mrt_rsin(c, ang) * 64) >> 12);
            CALL(PRNG_NEXT);
            *EDIT(int16_t, msg_buf + 4u) = (int16_t)((c->r[0] & 63u) << 1);
            *EDIT(int16_t, msg_buf + 8u) = 0;
            *EDIT(int16_t, msg_buf + 10u) = 0;
            *EDIT(int16_t, msg_buf + 12u) = -9;
            c->r[4] = parent;
            c->r[5] = obj;
            CALL(INSTANCE_BIRTH_OBJECT);
            uint32_t born = c->r[0];
            if (born != 0u) {
                if (parent == 0u) {
                    *EDIT(int16_t, born + 0x58u) = *VIEW(int16_t, inst + 0x58u);
                    *EDIT(int16_t, born + 0x5Au) = *VIEW(int16_t, inst + 0x5Au);
                    *EDIT(int16_t, born + 0x5Cu) = *VIEW(int16_t, inst + 0x5Cu);
                    *EDIT(int16_t, born + 0x60u) = *VIEW(int16_t, inst + 0x60u);
                    *EDIT(int16_t, born + 0x62u) = *VIEW(int16_t, inst + 0x62u);
                    *EDIT(int16_t, born + 0x64u) = *VIEW(int16_t, inst + 0x64u);
                    *EDIT(int16_t, born + 0x66u) = *VIEW(int16_t, inst + 0x66u);
                }
                uint32_t fn = *VIEW(uint32_t, born + 0xF8u);
                if (fn != 0u) {
                    c->r[4] = born;
                    c->r[5] = gt_ptr(c);
                    c->r[6] = 2004u;
                    c->r[7] = msg_buf;
                    CALL(fn);
                }
            }
        } else {
            c->r[4] = parent;
            c->r[5] = obj;
            CALL(INSTANCE_BIRTH_OBJECT);
            uint32_t born = c->r[0];
            if (born != 0u) {
                if (parent == 0u) {
                    *EDIT(int16_t, born + 0x58u) = *VIEW(int16_t, inst + 0x58u);
                    *EDIT(int16_t, born + 0x5Au) = *VIEW(int16_t, inst + 0x5Au);
                    *EDIT(int16_t, born + 0x5Cu) = *VIEW(int16_t, inst + 0x5Cu);
                    *EDIT(int16_t, born + 0x60u) = *VIEW(int16_t, inst + 0x60u);
                    *EDIT(int16_t, born + 0x62u) = *VIEW(int16_t, inst + 0x62u);
                    *EDIT(int16_t, born + 0x64u) = *VIEW(int16_t, inst + 0x64u);
                    *EDIT(int16_t, born + 0x66u) = *VIEW(int16_t, inst + 0x66u);
                }
                *EDIT(int16_t, born + 0x58u) = (int16_t)(*VIEW(int16_t, born + 0x58u) + ((radius * mrt_rcos(c, angle)) >> 12));
                *EDIT(int16_t, born + 0x5Au) = (int16_t)(*VIEW(int16_t, born + 0x5Au) + ((radius * mrt_rsin(c, angle)) >> 12));
            }
        }
    }
    c->r[0] = 3u;
}

/* 0x8C09AA60: SIGNAL_HandleGameValue */
PORT(8c09aa60) {
    ENTER(0x8c09aa60u);
    uint32_t sig = c->r[5];
    int32_t key = *VIEW(int32_t, sig + 4u);
    if (key < 0) {
        int32_t sub = *VIEW(int16_t, sig + 4u);
        int32_t fn_idx = *VIEW(int16_t, sig + 6u) & 0x7FFF;
        int32_t val = *VIEW(int32_t, sig + 8u);
        uint32_t arg;
        if (val > 0x7FFFFFBC && val <= 0x7FFFFFFC) {
            if (0x7FFFFFFC - val > 63) CALL(GAMEPAD_CLEAR_FN);
            int32_t v = *VIEW(int32_t, sig + 8u);
            arg = *VIEW(uint32_t, SIG_VARS_ADDR + (uint32_t)((0x7FFFFFFC - v) << 2));
        } else {
            arg = (uint32_t)val;
        }
        if (fn_idx != 0) CALL(GAMEPAD_CLEAR_FN);
        uint32_t fn = *VIEW(uint32_t, SIG_GAMEVAL_TABLE + ((uint32_t)fn_idx << 2));
        c->r[4] = (uint32_t)sub;
        c->r[5] = arg;
        CALL(fn);
    } else {
        c->r[4] = (uint32_t)key;
        c->r[5] = *VIEW(uint32_t, sig + 8u);
        CALL(GAMEVAL_DEFAULT_FN);
    }
    c->r[0] = 3u;
}

/* 0x8C09AB60: SIGNAL_HandleSoundEffect */
PORT(8c09ab60) {
    ENTER(0x8c09ab60u);
    uint32_t id = *VIEW(uint32_t, c->r[5] + 4u);
    if (id == 0xFFFFu) {
        uint32_t gt = gt_ptr(c);
        *EDIT(uint8_t, gt + 0x17DA8u) = 1u;
        *EDIT(uint8_t, gt + 0x17DA9u) = 1u;
        CALL(SFX_MUTE_B);
        CALL(SFX_MUTE_A);
    } else if (id == 0xFFFEu) {
        uint32_t gt = gt_ptr(c);
        *EDIT(uint8_t, gt + 0x17DA8u) = 0u;
        *EDIT(uint8_t, gt + 0x17DA9u) = 0u;
        CALL(SFX_UNMUTE_B);
        CALL(SFX_UNMUTE_A);
    } else if ((int32_t)id > 127) {
        c->r[4] = id;
        CALL(SFX_PLAY_ID);
    }
    c->r[0] = 2u;
}

/* 0x8C09ADA0: shard particle initializer callback */
PORT(8c09ada0) {
    ENTER(0x8c09ada0u);
    uint32_t sp = c->r[15];
    uint32_t shard = c->r[4], arg5 = c->r[5], arg6 = c->r[6];
    uint32_t face = *VIEW(uint32_t, sp + 0x00u);
    uint32_t verts = *VIEW(uint32_t, sp + 0x04u);
    uint32_t pos = *VIEW(uint32_t, sp + 0x08u);
    uint32_t vel = *VIEW(uint32_t, sp + 0x0Cu);
    uint32_t accel = *VIEW(uint32_t, sp + 0x10u);
    int16_t life = *VIEW(int16_t, sp + 0x18u);

    uint32_t v0 = verts + ((uint32_t)(uint16_t)*VIEW(int16_t, face + 0u) << 3);
    uint32_t v1 = verts + ((uint32_t)(uint16_t)*VIEW(int16_t, face + 2u) << 3);
    uint32_t v2 = verts + ((uint32_t)(uint16_t)*VIEW(int16_t, face + 4u) << 3);

    *EDIT(int16_t, shard + 0x1Cu) = *VIEW(int16_t, pos + 0u);
    *EDIT(int16_t, shard + 0x1Eu) = *VIEW(int16_t, pos + 2u);
    *EDIT(int16_t, shard + 0x20u) = *VIEW(int16_t, pos + 4u);
    *EDIT(int16_t, shard + 0x24u) = *VIEW(int16_t, v0 + 0u);
    *EDIT(int16_t, shard + 0x26u) = *VIEW(int16_t, v0 + 2u);
    *EDIT(int16_t, shard + 0x28u) = *VIEW(int16_t, v0 + 4u);
    *EDIT(int16_t, shard + 0x2Cu) = *VIEW(int16_t, v1 + 0u);
    *EDIT(int16_t, shard + 0x2Eu) = *VIEW(int16_t, v1 + 2u);
    *EDIT(int16_t, shard + 0x30u) = *VIEW(int16_t, v1 + 4u);
    *EDIT(int16_t, shard + 0x34u) = *VIEW(int16_t, v2 + 0u);
    *EDIT(int16_t, shard + 0x36u) = *VIEW(int16_t, v2 + 2u);
    *EDIT(int16_t, shard + 0x38u) = *VIEW(int16_t, v2 + 4u);

    if ((*VIEW(int8_t, face + 7u) & 2) != 0) {
        *EDIT(uint32_t, shard + 0x0Cu) = *VIEW(uint32_t, shard + 0x0Cu) | 1u;
        uint32_t tpage = *VIEW(uint32_t, face + 8u);
        *EDIT(uint32_t, shard + 0x08u) = tpage;
        *EDIT(uint32_t, shard + 0x18u) = (*VIEW(uint32_t, tpage + 0x0Cu) & 0x03FFFFFFu) | 0x24000000u;
    } else {
        *EDIT(uint32_t, shard + 0x0Cu) = *VIEW(uint32_t, shard + 0x0Cu) & ~1u;
        *EDIT(uint32_t, shard + 0x18u) = (*VIEW(uint32_t, face + 8u) & 0x03FFFFFFu) | 0x20000000u;
    }
    *EDIT(uint32_t, shard + 0x10u) = arg5;
    *EDIT(int16_t, shard + 0x4Cu) = *VIEW(int16_t, vel + 0u);
    *EDIT(int16_t, shard + 0x4Eu) = *VIEW(int16_t, vel + 2u);
    *EDIT(int16_t, shard + 0x50u) = *VIEW(int16_t, vel + 4u);
    *EDIT(int16_t, shard + 0x52u) = *VIEW(int16_t, accel + 0u);
    *EDIT(int16_t, shard + 0x54u) = *VIEW(int16_t, accel + 2u);
    *EDIT(int16_t, shard + 0x56u) = *VIEW(int16_t, accel + 4u);

    c->r[4] = arg6 + 12u;
    c->r[5] = *VIEW(uint32_t, gt_ptr(c) + 0x64u);
    c->r[6] = shard + 0x1Cu;
    c->r[7] = 0u;
    CALL(FX_INIT_SHARD_POS);

    *EDIT(int16_t, shard + 0x22u) = life;
    *EDIT(int16_t, shard + 0x44u) = *VIEW(int16_t, shard + 0x20u);
    *EDIT(int16_t, shard + 0x48u) = 0;
    *EDIT(int16_t, shard + 0x46u) = *VIEW(int16_t, shard + 0x50u);
    *EDIT(uint32_t, shard + 0x14u) = arg6;
    c->r[0] = arg6;
}

/* 0x8C09AF40: shard particle bounce & tumble update callback */
PORT(8c09af40) {
    ENTER(0x8c09af40u);
    uint32_t shard = c->r[4], arg5 = c->r[5];
    if ((int32_t)*VIEW(int16_t, shard + 0x20u) + (int32_t)*VIEW(int16_t, shard + 0x50u) <=
        (int32_t)*VIEW(int16_t, shard + 0x44u)) {
        int8_t bounces = *VIEW(int8_t, shard + 0x48u);
        if (bounces == 0) {
            *EDIT(int16_t, shard + 0x48u) = (int16_t)(int8_t)(bounces + 1);
            int16_t nv = (int16_t)(*VIEW(int16_t, shard + 0x46u) - 15);
            *EDIT(int16_t, shard + 0x50u) = nv;
            *EDIT(int16_t, shard + 0x46u) = nv;
        } else if (bounces == 1) {
            *EDIT(int16_t, shard + 0x48u) = (int16_t)(int8_t)(bounces + 1);
            int16_t nv = (int16_t)(*VIEW(int16_t, shard + 0x46u) - 15);
            *EDIT(int16_t, shard + 0x50u) = nv;
            *EDIT(int16_t, shard + 0x46u) = nv;
        } else if (bounces == 2) {
            *EDIT(int16_t, shard + 0x48u) = (int16_t)(int8_t)(bounces + 1);
            int16_t nv = (int16_t)(*VIEW(int16_t, shard + 0x46u) - 10);
            *EDIT(int16_t, shard + 0x50u) = nv;
            *EDIT(int16_t, shard + 0x46u) = nv;
        }
    }
    *EDIT(int16_t, shard + 0x24u) = (int16_t)(*VIEW(int16_t, shard + 0x24u) - 1);
    *EDIT(int16_t, shard + 0x28u) = (int16_t)(*VIEW(int16_t, shard + 0x28u) + 3);
    *EDIT(int16_t, shard + 0x2Cu) = (int16_t)(*VIEW(int16_t, shard + 0x2Cu) - 1);
    *EDIT(int16_t, shard + 0x30u) = (int16_t)(*VIEW(int16_t, shard + 0x30u) - 1);
    *EDIT(int16_t, shard + 0x34u) = (int16_t)(*VIEW(int16_t, shard + 0x34u) + 3);
    *EDIT(int16_t, shard + 0x38u) = (int16_t)(*VIEW(int16_t, shard + 0x38u) - 1);
    c->r[4] = shard;
    c->r[5] = arg5;
    CALL(FX_UPDATE_SHARD);
}

/* 0x8C09B000: SIGNAL_HandleShards */
PORT(8c09b000) {
    ENTER(0x8c09b000u);
    uint32_t inst = c->r[4], sig = c->r[5];
    int32_t count = *VIEW(int8_t, sig + 4u);
    uint32_t obj = *VIEW(uint32_t, sig + 0x0Cu);
    if (obj == 0u) CALL(GAMEPAD_CLEAR_FN);
    uint32_t model = *VIEW(uint32_t, *VIEW(uint32_t, obj + 0x10u));
    uint32_t face = 0u;
    if (*VIEW(int16_t, model + 4u) == 1) {
        face = *VIEW(uint32_t, model + 0x14u);
    }
    int use_xform = 0;
    if (*VIEW(uint32_t, inst + 0x60u) != 0u) {
        use_xform = 1;
    } else {
        uint32_t intro = *VIEW(uint32_t, inst + 0x20u);
        if (intro != 0u && *VIEW(uint32_t, intro + 8u) != 0u) use_xform = 1;
    }
    int32_t spread = (*VIEW(int8_t, sig + 5u) != 0) ? (int32_t)*VIEW(int8_t, sig + 5u) : 60;
    int32_t life = (*VIEW(int8_t, sig + 9u) != 0) ? (int32_t)*VIEW(int8_t, sig + 9u) : 25;

    FRAME(48);
    uint32_t vel_buf = c->r[15] + 20u;
    uint32_t acc_buf = c->r[15] + 28u;
    uint32_t xform_buf = c->r[15] + 36u;

    for (int16_t i = 0; i < count; i++) {
        if (i > 0) SPEND(732);
        CALL(PRNG_NEXT);
        int32_t r1 = (int32_t)c->r[0];
        int16_t ang = (int16_t)(r1 - ((r1 < 0 ? (r1 + 4095) : r1) >> 12) * 4096);
        CALL(PRNG_NEXT);
        int32_t r2 = (int32_t)c->r[0];
        int32_t q2 = mrt_sdiv(c, r2, spread);
        int32_t spd_x = r2 - q2 * spread;
        *EDIT(int16_t, vel_buf + 0u) = (int16_t)((spd_x * mrt_rcos(c, ang)) >> 12);

        CALL(PRNG_NEXT);
        int32_t r3 = (int32_t)c->r[0];
        int32_t q3 = mrt_sdiv(c, r3, spread);
        int32_t spd_y = r3 - q3 * spread;
        *EDIT(int16_t, vel_buf + 2u) = (int16_t)((spd_y * mrt_rsin(c, ang)) >> 12);

        CALL(PRNG_NEXT);
        int32_t r4 = (int32_t)c->r[0];
        int32_t q4 = mrt_sdiv(c, r4, spread);
        int16_t vz = (int16_t)((r4 - q4 * spread) + 25);
        *EDIT(int16_t, vel_buf + 4u) = vz;

        if (use_xform) {
            *EDIT(uint32_t, c->r[15]) = xform_buf;
            c->r[4] = inst;
            c->r[5] = (uint32_t)(int32_t)*VIEW(int16_t, vel_buf + 0u);
            c->r[6] = (uint32_t)(int32_t)*VIEW(int16_t, vel_buf + 2u);
            c->r[7] = (uint32_t)(int32_t)vz;
            CALL(SCRIPT_TRANSFORM_PT);
            *EDIT(int16_t, vel_buf + 0u) = (int16_t)(*VIEW(int16_t, xform_buf + 0u) - *VIEW(int16_t, inst + 0x58u));
            *EDIT(int16_t, vel_buf + 2u) = (int16_t)(*VIEW(int16_t, xform_buf + 2u) - *VIEW(int16_t, inst + 0x5Au));
            *EDIT(int16_t, vel_buf + 4u) = (int16_t)(*VIEW(int16_t, xform_buf + 4u) - *VIEW(int16_t, inst + 0x5Cu));
        }

        *EDIT(int16_t, acc_buf + 0u) = 0;
        *EDIT(int16_t, acc_buf + 2u) = -1;
        *EDIT(int16_t, acc_buf + 4u) = -5;

        int16_t nfaces = *VIEW(int16_t, model + 4u);
        if (nfaces > 1) {
            CALL(PRNG_NEXT);
            int32_t rf = (int32_t)c->r[0];
            int32_t qf = mrt_sdiv(c, rf, (int32_t)nfaces);
            int16_t fidx = (int16_t)(rf - qf * (int32_t)nfaces);
            face = *VIEW(uint32_t, model + 0x14u) + (uint32_t)((int32_t)fidx * 12);
        }

        *EDIT(uint32_t, c->r[15] + 0u) = acc_buf;
        *EDIT(uint32_t, c->r[15] + 4u) = *VIEW(uint32_t, SIG_FX_POOL_ADDR);
        *EDIT(uint32_t, c->r[15] + 8u) = 0x8C09ADA0u;
        *EDIT(uint32_t, c->r[15] + 12u) = 0x8C09AF40u;
        *EDIT(uint32_t, c->r[15] + 16u) = (uint32_t)life;
        c->r[4] = model;
        c->r[5] = face;
        c->r[6] = inst + 0x58u;
        c->r[7] = vel_buf;
        CALL(FX_SPAWN_SHARD);
        uint32_t shard = c->r[0];
        if (shard != 0u) {
            int8_t sflags = *VIEW(int8_t, sig + 8u);
            if ((sflags & 8) != 0) {
                c->r[4] = shard;
                CALL(FX_REGISTER_SHARD);
            }
            uint32_t anim_tex = *VIEW(uint32_t, model + 0x1Cu);
            if (anim_tex != 0u) {
                int32_t num_at = *VIEW(int32_t, anim_tex);
                uint32_t entry = anim_tex + 4u;
                uint32_t stpage = *VIEW(uint32_t, shard + 8u);
                for (int32_t j = 0; j < num_at; j++, entry += 12u) {
                    if (j > 0) SPEND(9);
                    if (stpage == *VIEW(uint32_t, entry)) {
                        *EDIT(uint32_t, shard + 0x0Cu) = *VIEW(uint32_t, shard + 0x0Cu) | 4u;
                        *EDIT(uint32_t, shard + 0x60u) = *VIEW(uint32_t, stpage + 0u);
                        *EDIT(uint32_t, shard + 0x64u) = *VIEW(uint32_t, stpage + 4u);
                        *EDIT(uint32_t, shard + 0x68u) = *VIEW(uint32_t, stpage + 8u);
                        *EDIT(uint32_t, shard + 0x6Cu) = *VIEW(uint32_t, stpage + 0x0Cu);
                        *EDIT(uint32_t, shard + 0x70u) = entry;
                        CALL(PRNG_NEXT);
                        *EDIT(int16_t, shard + 0x74u) = (int16_t)c->r[0];
                        break;
                    }
                }
            }
            sflags = *VIEW(int8_t, sig + 8u);
            if ((sflags & 1) != 0) {
                *EDIT(int16_t, shard + 0x48u) = -1;
            } else if ((sflags & 2) != 0) {
                *EDIT(int16_t, shard + 0x44u) = (int16_t)*VIEW(int8_t, sig + 5u);
            }
        }
    }
    c->r[0] = 4u;
}

/* 0x8C09BCA0: SIGNAL_HandlePrint */
PORT(8c09bca0) {
    ENTER(0x8c09bca0u);
    uint32_t sig = c->r[5];
    for (int32_t i = 0; i <= 7; i++) {
        if (i > 0) SPEND(29);
        uint32_t slot = SIG_PRINTS_ADDR + ((uint32_t)i << 4);
        if (*VIEW(uint32_t, slot + 8u) == 0u) {
            int16_t var_idx = *VIEW(int16_t, sig + 0x10u);
            *EDIT(int16_t, slot + 4u) = var_idx;
            *EDIT(int16_t, slot + 6u) = 0;
            *EDIT(int32_t, SIG_VARS_ADDR + ((uint32_t)(int32_t)var_idx << 2)) = (int32_t)*VIEW(int16_t, sig + 8u);
            *EDIT(int16_t, slot + 0u) = *VIEW(int16_t, sig + 4u);
            *EDIT(int16_t, slot + 2u) = *VIEW(int16_t, sig + 6u);
            *EDIT(uint32_t, slot + 8u) = *VIEW(uint32_t, sig + 0x0Cu);
            break;
        }
    }
    c->r[0] = 4u;
}

/* 0x8C09BD40: SIGNAL_HandlePrint3d */
PORT(8c09bd40) {
    ENTER(0x8c09bd40u);
    uint32_t sig = c->r[5];
    for (int32_t i = 0; i <= 7; i++) {
        if (i > 0) SPEND(43);
        uint32_t slot = SIG_PRINTS_ADDR + ((uint32_t)i << 4);
        if (*VIEW(uint32_t, slot + 8u) == 0u) {
            int16_t var_idx = *VIEW(int16_t, sig + 0x10u);
            *EDIT(int16_t, slot + 4u) = var_idx;
            *EDIT(int16_t, slot + 6u) = 1;
            *EDIT(int32_t, SIG_VARS_ADDR + ((uint32_t)(int32_t)var_idx << 2)) = (int32_t)*VIEW(int16_t, sig + 8u);
            *EDIT(int16_t, slot + 0u) = *VIEW(int16_t, sig + 4u);
            *EDIT(int16_t, slot + 2u) = *VIEW(int16_t, sig + 6u);
            *EDIT(uint32_t, slot + 8u) = *VIEW(uint32_t, sig + 0x0Cu);
            *EDIT(uint32_t, slot + 12u) = *VIEW(uint32_t, sig + 0x10u);
            break;
        }
    }
    c->r[0] = 5u;
}

/* 0x8C09C0E0: SIGNAL_HandleRumblePlay */
PORT(8c09c0e0) {
    ENTER(0x8c09c0e0u);
    uint32_t sig = c->r[5];
    int32_t p0 = *VIEW(int16_t, sig + 4u);
    int32_t p2 = *VIEW(int16_t, sig + 6u);
    int32_t p1 = *VIEW(int16_t, sig + 8u);
    int32_t raw_dur = (int32_t)((uint32_t)(int32_t)*VIEW(int16_t, sig + 0x0Au) << 12);
    int32_t hi = (int32_t)(((int64_t)raw_dur * (int64_t)0x10624DD3) >> 32);
    int16_t p3 = (int16_t)((hi >> 6) - (raw_dur < 0 ? -1 : 0));
    int32_t s0 = *VIEW(int16_t, sig + 0x0Cu);
    uint32_t s1 = (*VIEW(int16_t, sig + 0x0Eu) != 0) ? 1u : 0u;
    FRAME(8);
    *EDIT(int32_t, c->r[15] + 0u) = s0;
    *EDIT(uint32_t, c->r[15] + 4u) = s1;
    c->r[4] = (uint32_t)p0;
    c->r[5] = (uint32_t)p1;
    c->r[6] = (uint32_t)p2;
    c->r[7] = (uint32_t)(int32_t)p3;
    CALL(RUMBLE_PLAY_FN);
    c->r[0] = 4u;
}

/* 0x8C09C3C0: SIGNAL_HandleGlueMenu */
PORT(8c09c3c0) {
    ENTER(0x8c09c3c0u);
    uint32_t sig = c->r[5];
    uint32_t arg = *VIEW(uint32_t, sig + 4u);
    if (*VIEW(uint32_t, sig + 8u) != 0u) {
        if ((uint16_t)(*VIEW(int16_t, gt_ptr(c) + 0x18100u) - 13) <= 3u) {
            c->r[4] = arg;
            CALL(GLUE_MENU_SHOW);
        }
    } else {
        c->r[4] = arg;
        CALL(GLUE_MENU_HIDE);
    }
    c->r[0] = 3u;
}

/* 0x8C09C460: SIGNAL_HandleCarcheck */
PORT(8c09c460) {
    ENTER(0x8c09c460u);
    uint32_t inst = c->r[4], sig = c->r[5];
    uint32_t intro = *VIEW(uint32_t, sig + 4u);
    if (intro != 0u) {
        int32_t thresh = *VIEW(int32_t, sig + 8u);
        int32_t r = *VIEW(int16_t, intro + 0x16u);
        int32_t r2 = r * r;
        if (r2 > thresh) thresh = r2;
        int32_t min_d2 = 0x7FFFFFFF;
        for (int32_t i = 0; i <= 7; i++) {
            if (i > 0) SPEND(35);
            c->r[4] = (uint32_t)i;
            CALL(RACER_GET_BY_IDX);
            uint32_t racer = c->r[0];
            if (racer == 0u) continue;
            uint32_t rinst = *VIEW(uint32_t, racer + 8u);
            if (rinst == 0u) continue;
            int32_t dx = *VIEW(int16_t, rinst + 0x58u) - *VIEW(int16_t, intro + 0x10u);
            int32_t dy = *VIEW(int16_t, rinst + 0x5Au) - *VIEW(int16_t, intro + 0x12u);
            int32_t dz = *VIEW(int16_t, rinst + 0x5Cu) - *VIEW(int16_t, intro + 0x14u);
            int32_t d2 = dx * dx + dy * dy + dz * dz;
            if (d2 < min_d2) min_d2 = d2;
        }
        if (min_d2 < thresh) {
            FRAME(4);
            *EDIT(uint32_t, c->r[15]) = sig;
            c->r[4] = inst;
            c->r[5] = 4u;
            c->r[6] = 0u;
            c->r[7] = 0u;
            CALL(0x8c098b20u);
            c->r[0] = 0u;
            return;
        }
    }
    c->r[0] = 3u;
}

/* 0x8C09C540: SIGNAL_DebugPrint */
PORT(8c09c540) {
    ENTER(0x8c09c540u);
    uint32_t msg = c->r[4];
    FRAME(12);
    *EDIT(uint32_t, c->r[15] + 0u) = SIG_DBGPRINT_FMT;
    *EDIT(uint32_t, c->r[15] + 4u) = *VIEW(uint32_t, gt_ptr(c) + 0x17DC4u);
    *EDIT(uint32_t, c->r[15] + 8u) = msg;
    CALL(PRINTF_FN);
    int32_t cnt = *VIEW(int32_t, SIG_DBG_COUNT_ADDR);
    if (cnt <= 15) {
        int32_t idx = *VIEW(int32_t, SIG_DBG_HEAD_ADDR) + cnt;
        int32_t mod = idx - ((idx < 0 ? (idx + 15) : idx) & ~15);
        uint32_t slot = SIG_DBG_RING_ADDR + (uint32_t)(mod << 3);
        *EDIT(uint32_t, slot + 0u) = msg;
        *EDIT(uint32_t, slot + 4u) = *VIEW(uint32_t, gt_ptr(c) + 0x17DC4u);
        *EDIT(int32_t, SIG_DBG_COUNT_ADDR) = cnt + 1;
    }
}

/* 0x8C09C5E0: render and expire signal debug ring messages */
PORT(8c09c5e0) {
    ENTER(0x8c09c5e0u);
    uint32_t gt = c->r[4];
    int32_t start = *VIEW(int32_t, SIG_DBG_HEAD_ADDR);
    int32_t end = start + *VIEW(int32_t, SIG_DBG_COUNT_ADDR);
    FRAME(12);
    for (int32_t i = start; i < end; i++) {
        if (i > start) SPEND(45);
        int32_t mod = i - ((i < 0 ? (i + 15) : i) & ~15);
        uint32_t slot = SIG_DBG_RING_ADDR + (uint32_t)(mod << 3);
        *EDIT(uint32_t, c->r[15] + 0u) = SIG_DBGDISP_FMT;
        *EDIT(uint32_t, c->r[15] + 4u) = *VIEW(uint32_t, slot + 4u);
        *EDIT(uint32_t, c->r[15] + 8u) = *VIEW(uint32_t, slot + 0u);
        CALL(FONT_PRINT_FN);
        if (*VIEW(uint32_t, slot + 4u) + 60u < *VIEW(uint32_t, gt + 0x17DC4u)) {
            *EDIT(int32_t, SIG_DBG_COUNT_ADDR) = *VIEW(int32_t, SIG_DBG_COUNT_ADDR) - 1;
            int32_t nh = *VIEW(int32_t, SIG_DBG_HEAD_ADDR) + 1;
            if (nh > 15) nh = 0;
            *EDIT(int32_t, SIG_DBG_HEAD_ADDR) = nh;
        }
    }
}

/* ---- main bytecode dispatcher ----------------------------------------------------------------- */

/* 0x8C09C6A0: SIGNAL_HandleSignal(instance, signal_stream) */
static void signal_handle_signal(kr_ctx *c, uint32_t inst, uint32_t sig) {
    ENTER(0x8c09c6a0u);
    FRAME(28);
    for (;;) {
        uint32_t dbg = *VIEW(uint32_t, gt_ptr(c) + 0x18034u);
        uint32_t raw_op = *VIEW(uint32_t, sig);
        if (dbg & 0x00800000u) {
            c->r[4] = dbg;
            c->r[5] = *VIEW(uint32_t, SIGNAL_OPCODE_TABLE + (raw_op << 4));
            CALL(SIGNAL_DEBUG_PRINT);
            raw_op = *VIEW(uint32_t, sig);
        }
        uint32_t op = raw_op & 0x7FFFFFFFu;
        uint32_t info = SIGNAL_OPCODE_TABLE + (op << 4);
        uint32_t fn = *VIEW(uint32_t, info + 4u);
        uint32_t step;
        if (!fn) {
            step = *VIEW(uint32_t, info + 8u);
        } else if (*VIEW(uint32_t, info + 12u) == 0u) {
            c->r[4] = inst;
            c->r[5] = sig;
            CALL(fn);
            step = c->r[0];
        } else if (!inst || (*VIEW(uint32_t, inst + 0x18u) & 0x2000u)) {
            c->r[4] = inst;
            c->r[5] = sig;
            CALL(*VIEW(uint32_t, info + 4u));
            step = c->r[0];
        } else {
            step = *VIEW(uint32_t, info + 8u);
        }
        sig += step << 2;
        if (step == 0u) return;
        SPEND(73);
    }
}
PORT(8c09c6a0) { signal_handle_signal(c, c->r[4], c->r[5]); }

static void call_signal_handle(kr_ctx *c, uint32_t inst, uint32_t sig) {
    signal_handle_signal(c, inst, sig);
}

/* 0x8C09C7C0: tick active print overlays, delayed signal timers, and optional variable watch */
PORT(8c09c7c0) {
    ENTER(0x8c09c7c0u);
    FRAME(428);
    uint32_t arg_area = c->r[15];
    uint32_t dummy_inst = IN_FRAME(12u);    /* s_1A0, 352 bytes */
    c->r[4] = dummy_inst;
    c->r[5] = 0u;
    c->r[6] = 352u;
    CALL(MEMSET_FN);

    for (uint32_t slot = SIG_PRINTS_ADDR; slot < SIG_PRINTS_END; slot += 16u) {
        if (slot > SIG_PRINTS_ADDR) SPEND(72);
        uint32_t text = *VIEW(uint32_t, slot + 8u);
        if (text == 0u) continue;
        int16_t vidx = *VIEW(int16_t, slot + 4u);
        uint32_t vaddr = SIG_VARS_ADDR + ((uint32_t)(int32_t)vidx << 2);
        if (*VIEW(int32_t, vaddr) > 0) {
            int32_t sx = (int32_t)*VIEW(int16_t, slot + 0u) * 640;
            int32_t sy = (int32_t)*VIEW(int16_t, slot + 2u) * 480;
            int32_t hx = (int32_t)(((int64_t)sx * (int64_t)0x51EB851F) >> 32);
            int32_t hy = (int32_t)(((int64_t)sy * (int64_t)0x51EB851F) >> 32);
            *EDIT(int32_t, SIG_FONT_CURSOR_ADDR + 4u) = (hx >> 5) - (sx < 0 ? -1 : 0);
            *EDIT(int32_t, SIG_FONT_CURSOR_ADDR + 8u) = (hy >> 5) - (sy < 0 ? -1 : 0);
            *EDIT(uint32_t, arg_area) = text;
            CALL(FONT_PRINT_FN);
            *EDIT(int32_t, vaddr) = *VIEW(int32_t, vaddr) - 1;
        } else {
            *EDIT(uint32_t, slot + 8u) = 0u;
        }
    }

    for (uint32_t tm = SIG_TIMERS_ADDR; tm < SIG_TIMERS_END; tm += 40u) {
        if (tm > SIG_TIMERS_ADDR) SPEND(117);
        if (*VIEW(int32_t, tm) <= 0) continue;
        uint32_t inst = *VIEW(uint32_t, tm + 4u);
        uint32_t target = inst;
        if (inst != 0u && *VIEW(uint32_t, inst + 0x38u) != *VIEW(uint32_t, tm + 0x24u)) {
            *EDIT(int16_t, dummy_inst + 0x58u) = *VIEW(int16_t, tm + 0x14u);
            *EDIT(int16_t, dummy_inst + 0x5Au) = *VIEW(int16_t, tm + 0x16u);
            *EDIT(int16_t, dummy_inst + 0x5Cu) = *VIEW(int16_t, tm + 0x18u);
            *EDIT(int16_t, dummy_inst + 0x60u) = *VIEW(int16_t, tm + 0x1Au);
            *EDIT(int16_t, dummy_inst + 0x62u) = *VIEW(int16_t, tm + 0x1Cu);
            *EDIT(int16_t, dummy_inst + 0x64u) = *VIEW(int16_t, tm + 0x1Eu);
            *EDIT(int16_t, dummy_inst + 0x66u) = *VIEW(int16_t, tm + 0x20u);
            *EDIT(int32_t, dummy_inst + 0x38u) = -1;
            target = dummy_inst;
        }
        uint32_t cb = *VIEW(uint32_t, tm + 8u);
        if (cb != 0u && *VIEW(uint32_t, tm + 0x0Cu) != 0u) {
            c->r[4] = target;
            CALL(cb);
            if (c->r[0] != 0u) {
                *EDIT(int32_t, tm) = *VIEW(int32_t, tm) + 1;
            }
        }
        int32_t rem = *VIEW(int32_t, tm) - 1;
        *EDIT(int32_t, tm) = rem;
        if (rem == 0) {
            uint32_t sig = *VIEW(uint32_t, tm + 0x10u);
            if (sig != 0u) {
                call_signal_handle(c, target, sig);
            }
        }
    }

    if ((*VIEW(uint32_t, gt_ptr(c) + 0x18034u) & 0x01000000u) != 0u) {
        for (int32_t i = 0; i <= 63; i++) {
            if (i > 0) SPEND(33);
            int32_t q = (i < 0 ? (i + 15) : i) >> 4;
            *EDIT(int32_t, SIG_FONT_CURSOR_ADDR + 4u) = q * 80 + 180;
            *EDIT(int32_t, SIG_FONT_CURSOR_ADDR + 8u) = (i - (q << 4)) * 12 + 16;
            *EDIT(uint32_t, arg_area + 0u) = SIG_VARS_FMT;
            *EDIT(int32_t,  arg_area + 4u) = i;
            *EDIT(uint32_t, arg_area + 8u) = *VIEW(uint32_t, SIG_VARS_ADDR + ((uint32_t)i << 2));
            CALL(FONT_PRINT_FN);
        }
        *EDIT(int32_t, SIG_FONT_CURSOR_ADDR + 4u) = 10;
        *EDIT(int32_t, SIG_FONT_CURSOR_ADDR + 8u) = 16;
    }
}

/* 0x8C09CA60: search (mask, signal_ptr) table for entry matching bitmask r5 */
PORT(8c09ca60) {
    ENTER(0x8c09ca60u);
    uint32_t entry = c->r[4];
    uint32_t mask = c->r[5];
    uint32_t found = 0u;
    int first = 1;
    while (entry != 0u) {
        if (!first) SPEND(25);
        first = 0;
        uint32_t flags = *VIEW(uint32_t, entry);
        if (flags == 0u) break;
        if ((flags & mask) != 0u) {
            if (*VIEW(uint32_t, entry + 4u) == 0u) CALL(STUB_ASSERT_FN);
            uint32_t ptr = *VIEW(uint32_t, entry + 4u);
            if (ptr != 0u) found = ptr + 4u;
            break;
        }
        entry += 8u;
    }
    c->r[0] = found;
}

/* 0x8C09CAE0: look up signal matching mask r4 on instance r5 (intro list then object list) */
PORT(8c09cae0) {
    ENTER(0x8c09cae0u);
    uint32_t mask = c->r[4], inst = c->r[5];
    if (inst == 0u) CALL(GAMEPAD_CLEAR_FN);
    if (mask == 0u) {
        c->r[0] = 0u;
        return;
    }
    uint32_t res = 0u;
    uint32_t intro = *VIEW(uint32_t, inst + 0x20u);
    if (intro != 0u) {
        uint32_t list = *VIEW(uint32_t, intro + 0x28u);
        if (list != 0u) {
            c->r[4] = list;
            c->r[5] = mask;
            CALL(0x8c09ca60u);
            res = c->r[0];
        }
    }
    if (res == 0u) {
        uint32_t obj = *VIEW(uint32_t, inst + 0x1Cu);
        if ((*VIEW(uint32_t, obj) & 0x3F000000u) != 0u ||
            (*VIEW(uint32_t, obj + 4u) & 1u) != 0u ||
            (*VIEW(uint32_t, obj + 4u) & 6u) != 0u) {
            uint32_t list = *VIEW(uint32_t, obj + 0x38u);
            if (list != 0u) {
                c->r[4] = list;
                c->r[5] = mask;
                CALL(0x8c09ca60u);
                res = c->r[0];
            }
        }
    }
    c->r[0] = res;
}

/* 0x8C09CB80: find signal matching mask r4 on instance r5 and dispatch it */
PORT(8c09cb80) {
    ENTER(0x8c09cb80u);
    uint32_t mask = c->r[4], inst = c->r[5];
    c->r[4] = mask;
    c->r[5] = inst;
    CALL(0x8c09cae0u);
    if (c->r[0] != 0u) {
        call_signal_handle(c, inst, c->r[0]);
    }
}

/* 0x8C09CBC0: update high-water mark at 0x8C1CFB38 */
PORT(8c09cbc0) {
    ENTER(0x8c09cbc0u);
    int32_t val = (int32_t)c->r[5];
    if (val > *VIEW(int32_t, SIG_MAX_VAL_ADDR)) {
        *EDIT(int32_t, SIG_MAX_VAL_ADDR) = val;
    }
}
