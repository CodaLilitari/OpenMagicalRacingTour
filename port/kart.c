/* OpenMagicalRacingTour's port: instance helpers, kart tracker, high scores & racer setup (0x8C0880C0..0x8C089BA0).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "mrt_port.h"

#define FX_BOX_COLLIDE_FN       0x8C080500u
#define PRNG_NEXT_FN            0x8C084FA0u
#define GAMEPAD_CLEAR_FN        0x8C085B40u
#define INST_DEACTIVATE_2_FN    0x8C0870A0u
#define INST_BIRTH_INTRO_FN     0x8C0875C0u
#define INST_BIRTH_OBJ_FN       0x8C087E00u
#define KART_CHECK_UNLOCK_FN    0x8C08A5C0u
#define KART_APPLY_UNLOCK_FN    0x8C08A700u
#define IS_DEMO_MODE_FN         0x8C08CDE0u
#define GET_CUP_FOR_LEVEL_FN    0x8C08CE00u
#define IS_RACE_PAUSED_FN       0x8C08CE40u
#define SCRIPT_STOP_SND_FN      0x8C097EA0u
#define SCRIPT_DESTROY_INST_FN  0x8C097F40u
#define SCRIPT_FIND_OBJ_FN      0x8C0984E0u
#define SCRIPT_FIND_BY_NAME_FN  0x8C098820u
#define SIGNAL_HANDLE_FN        0x8C09C6A0u
#define RACER_GET_BY_IDX_FN     0x8C0ADCC0u
#define RACER_GET_LIST_FN       0x8C0ADD00u
#define TEXT_GET_STRING_FN      0x8C0B4E40u
#define SFX_PLAY_LOOP_FN        0x8C0D5F80u
#define SFX_STOP_HANDLE_FN      0x8C0D6400u
#define MEMSET_FN               0x8C0E4870u
#define STRCPY_FN               0x8C0E4A9Cu

#define STR_LOCK_CMD            0x8C118090u
#define STR_UNLOCK_CMD          0x8C11809Cu
#define STR_SIGNAL_CMD          0x8C1180A8u
#define STR_ACTION_CMD          0x8C1180B4u
#define STR_KILL_CMD            0x8C1180C0u
#define STR_BIRTH_CMD           0x8C1180CCu
#define STR_CAR_NAME            0x8C118108u

#define MODE_OVERRIDE_ADDR      0x8C13CE78u
#define INST_UID_COUNTER_ADDR   0x8C13D0A0u
#define KART_TRACKER_PTR_ADDR   0x8C13D0BCu
#define CHAR_NAMES_BASE_ADDR    0x8C13D0C0u
#define CUP_COUNTS_ADDR         0x8C13D128u
#define UNLOCK_TABLE_START      0x8C13D138u
#define UNLOCK_TABLE_LAST       0x8C13D198u
#define UNLOCK_CUR_PTR_ADDR     0x8C13D1A4u
#define AI_DIFFICULTY_ADDR      0x8C13D1A8u
#define DEFAULT_COLOR_NEG_ADDR  0x8C13D1ACu
#define PLAYER_COLORS_ADDR      0x8C13D1B0u
#define TRACK_BOSS_CHAR_ADDR    0x8C13D1C0u
#define DIFF_DATA_PTR_ADDR      0x8C13D300u
#define FX_POOL_PTR_ADDR        0x8C1CED4Cu
#define MULTI_PLAYERS_ADDR      0x8C1CF2B8u
#define RACER_CHAR_IDS_ADDR     0x8C1CF2BCu
#define SAVE_FLAG_ADDR          0x8C1D0684u
#define PLAYER_NAMES_ADDR       0x8C1D0688u

static uint32_t gt_ptr(kr_ctx *c) {
    (void)c;
    return *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
}

static uint32_t kt_ptr(kr_ctx *c) {
    (void)c;
    return *VIEW(uint32_t, KART_TRACKER_PTR_ADDR);
}

/* 0x8C0880C0: query 100x100 horizontal footprint collision box around instance r4 */
PORT(8c0880c0) {
    ENTER(0x8c0880c0u);
    uint32_t inst = c->r[4];
    FRAME(24);
    uint32_t sp = c->r[15];
    uint32_t box = sp + 4u;
    *EDIT(int16_t, box + 0u)  = -50; *EDIT(int16_t, box + 2u)  = -50;
    *EDIT(int16_t, box + 4u)  =  50; *EDIT(int16_t, box + 6u)  = -50;
    *EDIT(int16_t, box + 8u)  =  50; *EDIT(int16_t, box + 10u) =  50;
    *EDIT(int16_t, box + 12u) = -50; *EDIT(int16_t, box + 14u) =  50;
    *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) | 64u;
    *EDIT(uint32_t, sp) = inst + 244u;
    c->r[4] = inst;
    c->r[5] = box;
    c->r[6] = *VIEW(uint32_t, FX_POOL_PTR_ADDR);
    c->r[7] = inst + 240u;
    CALL(FX_BOX_COLLIDE_FN);
    *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) & ~64u;
}

/* 0x8C088140: zero-initialize instance r4 and copy default flags from object r5 */
PORT(8c088140) {
    ENTER(0x8c088140u);
    uint32_t inst = c->r[4], obj = c->r[5];
    c->r[4] = inst + 16u;
    c->r[5] = 0u;
    c->r[6] = 336u;
    CALL(MEMSET_FN);
    for (uint32_t i = 0; i < 4u; i++) {
        if (i > 0u) SPEND(5);
        *EDIT(int8_t, inst + 64u + i * 6u) = -1;
    }
    uint32_t uid = *VIEW(uint32_t, INST_UID_COUNTER_ADDR);
    *EDIT(uint32_t, inst + 0x38u) = uid;
    *EDIT(uint32_t, INST_UID_COUNTER_ADDR) = uid + 1u;
    *EDIT(uint32_t, inst + 0x1Cu) = obj;
    *EDIT(uint32_t, inst + 0x24u) = *VIEW(uint32_t, obj + 0x20u);
    *EDIT(int16_t,  inst + 0x9Eu) = 0;
    *EDIT(uint8_t,  inst + 0xDAu) = 0u;
    *EDIT(uint32_t, inst + 0xA8u) = 0u;
    *EDIT(uint32_t, inst + 0xACu) = 0u;
    *EDIT(int16_t,  inst + 0xB0u) = 0;

    uint32_t oflags = *VIEW(uint32_t, obj);
    uint32_t oflags2 = *VIEW(uint32_t, obj + 4u);
    if ((oflags & 0x80u) != 0u)     *EDIT(uint32_t, inst + 0x14u) = *VIEW(uint32_t, inst + 0x14u) | 8u;
    if ((oflags & 0x200u) != 0u)    *EDIT(uint32_t, inst + 0x14u) = *VIEW(uint32_t, inst + 0x14u) | 64u;
    if ((oflags & 0x10000u) != 0u)  *EDIT(uint32_t, inst + 0x14u) = *VIEW(uint32_t, inst + 0x14u) | 0x10000000u;
    if ((oflags & 0x84000u) == 0u)  *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) | 0x02000000u;
    if ((oflags2 & 4u) != 0u)       *EDIT(uint32_t, inst + 0x14u) = *VIEW(uint32_t, inst + 0x14u) | 0x80000000u;
    *EDIT(uint32_t, inst + 0x14u) = *VIEW(uint32_t, inst + 0x14u) | 0x08000000u;
}

/* 0x8C088240: birth intro r4 or every intro in its multi-intro group list r4[4] */
PORT(8c088240) {
    ENTER(0x8c088240u);
    uint32_t intro = c->r[4];
    uint32_t grp = *VIEW(uint32_t, intro + 4u);
    if (grp == 0u) {
        c->r[4] = intro;
        CALL(INST_BIRTH_INTRO_FN);
    } else {
        uint32_t cnt = *VIEW(uint32_t, grp);
        uint32_t ptr = grp + 4u;
        for (uint32_t i = 0; i < cnt; i++, ptr += 4u) {
            if (i > 0u) SPEND(8);
            uint32_t item = *VIEW(uint32_t, ptr);
            if (item != 0u) {
                c->r[4] = item;
                CALL(INST_BIRTH_INTRO_FN);
            }
        }
    }
}

/* 0x8C088340: mark instance r4 dead/unpinned, stop sound if needed, and deactivate */
PORT(8c088340) {
    ENTER(0x8c088340u);
    uint32_t inst = c->r[4];
    uint32_t flags3 = *VIEW(uint32_t, inst + 0x18u);
    *EDIT(uint32_t, inst + 0x10u) = (*VIEW(uint32_t, inst + 0x10u) | 16u) & ~1024u;
    if ((flags3 & 512u) == 0u) {
        c->r[4] = inst;
        CALL(SCRIPT_STOP_SND_FN);
    }
    c->r[4] = *VIEW(uint32_t, gt_ptr(c) + 0x68u);
    c->r[5] = inst;
    CALL(INST_DEACTIVATE_2_FN);
}

/* 0x8C0883A0: birth intro r4 if within object's activation radius of point r5 */
PORT(8c0883a0) {
    ENTER(0x8c0883a0u);
    uint32_t intro = c->r[4], pt = c->r[5];
    int16_t dx = (int16_t)(*VIEW(int16_t, intro + 0x10u) - *VIEW(int16_t, pt + 0u));
    int16_t dy = (int16_t)(*VIEW(int16_t, intro + 0x12u) - *VIEW(int16_t, pt + 2u));
    int16_t dz = (int16_t)(*VIEW(int16_t, intro + 0x14u) - *VIEW(int16_t, pt + 4u));
    int32_t d2 = (int32_t)dx * dx + (int32_t)dy * dy + (int32_t)dz * dz;
    uint32_t obj = *VIEW(uint32_t, intro);
    if (obj != 0u) {
        int32_t rad = *VIEW(int16_t, obj + 0x1Au);
        if (rad * rad > d2) {
            c->r[4] = intro;
            CALL(0x8c088240u);
        }
    }
}

/* 0x8C088460: INSTANCE_IntroLevelBegin(intros, count) */
PORT(8c088460) {
    ENTER(0x8c088460u);
    uint32_t intro = c->r[4], count = c->r[5];
    if ((*VIEW(uint32_t, gt_ptr(c) + 0x18034u) & 16u) != 0u) return;
    uint32_t end = intro + count * 48u;
    uint32_t start = intro;
    for (; intro < end; intro += 48u) {
        if (intro > start) SPEND(15);
        uint32_t obj = *VIEW(uint32_t, intro);
        if (obj != 0u) {
            uint32_t fn = *VIEW(uint32_t, obj + 0x34u);
            if (fn != 0u) {
                c->r[4] = 0u;
                c->r[5] = gt_ptr(c);
                c->r[6] = 12u;
                c->r[7] = intro;
                CALL(fn);
            }
        }
    }
}

/* 0x8C088620: execute intro camera/script command (lock/unlock/signal/kill/birth) */
PORT(8c088620) {
    ENTER(0x8c088620u);
    uint32_t cam = c->r[4], cmd = c->r[5] + 12u;
    uint32_t w0 = *VIEW(uint32_t, cmd), w1 = *VIEW(uint32_t, cmd + 4u);
    if (w0 == *VIEW(uint32_t, STR_LOCK_CMD) && w1 == *VIEW(uint32_t, STR_LOCK_CMD + 4u)) {
        uint32_t intro = *VIEW(uint32_t, cmd + 12u);
        if (intro != 0u) {
            *EDIT(uint32_t, intro + 0x18u) = *VIEW(uint32_t, intro + 0x18u) | 0x2000u;
            uint32_t inst = *VIEW(uint32_t, intro + 0x20u);
            if (inst != 0u) *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) | 1024u;
        }
    } else if (w0 == *VIEW(uint32_t, STR_UNLOCK_CMD) && w1 == *VIEW(uint32_t, STR_UNLOCK_CMD + 4u)) {
        uint32_t intro = *VIEW(uint32_t, cmd + 12u);
        if (intro != 0u) {
            *EDIT(uint32_t, intro + 0x18u) = *VIEW(uint32_t, intro + 0x18u) & ~0x2000u;
            uint32_t inst = *VIEW(uint32_t, intro + 0x20u);
            if (inst != 0u) *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) & ~1024u;
        }
    } else if (w0 == *VIEW(uint32_t, STR_SIGNAL_CMD) && w1 == *VIEW(uint32_t, STR_SIGNAL_CMD + 4u)) {
        uint32_t intro = *VIEW(uint32_t, cmd + 12u);
        if (intro != 0u) {
            uint32_t inst = *VIEW(uint32_t, intro + 0x20u);
            if (inst != 0u) {
                uint32_t sub = cmd + (*VIEW(uint32_t, cmd + 8u) << 2);
                if (*VIEW(uint32_t, sub) == *VIEW(uint32_t, STR_ACTION_CMD) &&
                    *VIEW(uint32_t, sub + 4u) == *VIEW(uint32_t, STR_ACTION_CMD + 4u)) {
                    c->r[4] = inst;
                    c->r[5] = *VIEW(uint32_t, sub + 12u) + 4u;
                    CALL(SIGNAL_HANDLE_FN);
                }
            }
        }
    } else if (w0 == *VIEW(uint32_t, STR_KILL_CMD) && w1 == *VIEW(uint32_t, STR_KILL_CMD + 4u)) {
        uint32_t intro = *VIEW(uint32_t, cmd + 12u);
        if (intro != 0u) {
            uint32_t inst = *VIEW(uint32_t, intro + 0x20u);
            *EDIT(uint32_t, intro + 0x18u) = *VIEW(uint32_t, intro + 0x18u) & ~0x2000u;
            if (inst != 0u) {
                *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) & ~1024u;
                c->r[4] = *VIEW(uint32_t, intro + 0x20u);
                CALL(SCRIPT_DESTROY_INST_FN);
            }
        }
    } else if (w0 == *VIEW(uint32_t, STR_BIRTH_CMD) && w1 == *VIEW(uint32_t, STR_BIRTH_CMD + 4u)) {
        uint32_t intro = *VIEW(uint32_t, cmd + 12u);
        if (intro != 0u && *VIEW(uint32_t, cmd + 8u) == 4u) {
            uint32_t bit = mrt_shld(0x8000u, *VIEW(int32_t, cam + 0x7Cu));
            *EDIT(uint32_t, intro + 0x18u) = (*VIEW(uint32_t, intro + 0x18u) & ~bit) & ~256u;
            c->r[4] = intro;
            CALL(INST_BIRTH_INTRO_FN);
        }
    }
}

/* 0x8C0888C0: INSTANCE_BackupInstances(gt) — snapshot pos/rot/scale to prev-frame fields */
PORT(8c0888c0) {
    ENTER(0x8c0888c0u);
    uint32_t inst = *VIEW(uint32_t, *VIEW(uint32_t, c->r[4] + 0x68u) + 4u);
    int first = 1;
    while (inst != 0u) {
        if (!first) SPEND(33);
        first = 0;
        *EDIT(int16_t, inst + 0x70u) = *VIEW(int16_t, inst + 0x58u);
        *EDIT(int16_t, inst + 0x72u) = *VIEW(int16_t, inst + 0x5Au);
        *EDIT(int16_t, inst + 0x74u) = *VIEW(int16_t, inst + 0x5Cu);
        *EDIT(int16_t, inst + 0x78u) = *VIEW(int16_t, inst + 0x60u);
        *EDIT(int16_t, inst + 0x7Au) = *VIEW(int16_t, inst + 0x62u);
        *EDIT(int16_t, inst + 0x7Cu) = *VIEW(int16_t, inst + 0x64u);
        *EDIT(int16_t, inst + 0x80u) = *VIEW(int16_t, inst + 0x68u);
        *EDIT(int16_t, inst + 0x82u) = *VIEW(int16_t, inst + 0x6Au);
        *EDIT(int16_t, inst + 0x84u) = *VIEW(int16_t, inst + 0x6Cu);
        inst = *VIEW(uint32_t, inst + 8u);
    }
}

/* 0x8C0889A0: return instance view-mask bits (15 if null, 0 if bit 0x2000 clear) */
PORT(8c0889a0) {
    ENTER(0x8c0889a0u);
    uint32_t inst = c->r[4];
    if (inst == 0u) {
        c->r[0] = 15u;
    } else {
        uint32_t f = *VIEW(uint32_t, inst + 0x18u);
        c->r[0] = (f & 0x2000u) ? ((f & 0x3C000u) >> 14) : 0u;
    }
}

/* 0x8C0889E0: return global KartTracker pointer */
PORT(8c0889e0) {
    ENTER(0x8c0889e0u);
    c->r[0] = kt_ptr(c);
}

/* 0x8C088A00: reset all 13 tracks' best race/lap time tables to 99:59.9 */
PORT(8c088a00) {
    ENTER(0x8c088a00u);
    uint32_t base = kt_ptr(c) + 652u;
    for (uint32_t t = 0; t <= 12u; t++) {
        if (t > 0u) SPEND(70);
        uint32_t trk = base + (t << 5);
        for (uint32_t s = 0; s <= 2u; s++) {
            if (s > 0u) SPEND(23);
            uint32_t slot = trk + 8u + s * 7u;
            *EDIT(uint8_t, slot + 4u) = 99u;
            *EDIT(uint8_t, slot + 5u) = 59u;
            *EDIT(uint8_t, slot + 6u) = 9u;
            c->r[4] = 56u;
            CALL(TEXT_GET_STRING_FN);
            c->r[5] = c->r[0];
            c->r[4] = slot;
            CALL(STRCPY_FN);
        }
        *EDIT(uint8_t, trk + 0x21u) = 99u;
        *EDIT(uint8_t, trk + 0x22u) = 59u;
        *EDIT(uint8_t, trk + 0x23u) = 9u;
        c->r[4] = 56u;
        CALL(TEXT_GET_STRING_FN);
        c->r[5] = c->r[0];
        c->r[4] = trk + 29u;
        CALL(STRCPY_FN);
    }
}

/* 0x8C088AE0: compare two 3-byte (min, sec, tenth) times: return 1 if r4 > r5 */
PORT(8c088ae0) {
    ENTER(0x8c088ae0u);
    uint32_t a = c->r[4], b = c->r[5];
    int32_t ta = *VIEW(int8_t, a + 0u) * 1000 + *VIEW(int8_t, a + 1u) * 10 + *VIEW(int8_t, a + 2u);
    int32_t tb = *VIEW(int8_t, b + 0u) * 1000 + *VIEW(int8_t, b + 1u) * 10 + *VIEW(int8_t, b + 2u);
    c->r[0] = (ta > tb) ? 1u : 0u;
}

/* 0x8C088B40: insert (name=r4, time=r5) into track r6's top-3 race times */
PORT(8c088b40) {
    ENTER(0x8c088b40u);
    uint32_t name = c->r[4], time_ptr = c->r[5], track = c->r[6];
    uint32_t base = kt_ptr(c) + 652u + (track << 5);
    for (int32_t s = 0; s <= 2; s++) {
        if (s > 0) SPEND(81);
        uint32_t slot = base + 8u + (uint32_t)(s * 7);
        c->r[4] = slot + 4u;
        c->r[5] = time_ptr;
        CALL(0x8c088ae0u);
        if (c->r[0] != 0u) {
            for (int32_t k = 2; k > s; k--) {
                if (k < 2) SPEND(27);
                uint32_t dst = base + 8u + (uint32_t)(k * 7);
                uint32_t src = dst - 7u;
                for (uint32_t b = 0; b < 7u; b++) {
                    *EDIT(uint8_t, dst + b) = *VIEW(uint8_t, src + b);
                }
            }
            *EDIT(uint8_t, slot + 4u) = *VIEW(uint8_t, time_ptr + 0u);
            *EDIT(uint8_t, slot + 5u) = *VIEW(uint8_t, time_ptr + 1u);
            *EDIT(uint8_t, slot + 6u) = *VIEW(uint8_t, time_ptr + 2u);
            c->r[4] = slot;
            c->r[5] = name;
            CALL(STRCPY_FN);
            c->r[0] = 1u;
            return;
        }
    }
    c->r[0] = 0u;
}

/* 0x8C088C40: update track r6's best lap time if (time=r5) beats current record */
PORT(8c088c40) {
    ENTER(0x8c088c40u);
    uint32_t name = c->r[4], time_ptr = c->r[5], track = c->r[6];
    uint32_t trk = kt_ptr(c) + (track << 5);
    uint32_t rec_time = trk + 685u;
    uint32_t rec_name = trk + 681u;
    c->r[4] = rec_time;
    c->r[5] = time_ptr;
    CALL(0x8c088ae0u);
    if (c->r[0] != 0u) {
        *EDIT(uint8_t, rec_time + 0u) = *VIEW(uint8_t, time_ptr + 0u);
        *EDIT(uint8_t, rec_time + 1u) = *VIEW(uint8_t, time_ptr + 1u);
        *EDIT(uint8_t, rec_time + 2u) = *VIEW(uint8_t, time_ptr + 2u);
        c->r[4] = rec_name;
        c->r[5] = name;
        CALL(STRCPY_FN);
        c->r[0] = 2u;
        return;
    }
    c->r[0] = 0u;
}

/* 0x8C088CE0: record player r5's race & lap times from stats r4 if not in demo mode */
PORT(8c088ce0) {
    ENTER(0x8c088ce0u);
    uint32_t stats = c->r[4], player = c->r[5];
    CALL(IS_DEMO_MODE_FN);
    if (c->r[0] != 0u) {
        c->r[0] = 0u;
        return;
    }
    uint32_t track = (uint16_t)*VIEW(int16_t, gt_ptr(c) + 0x18100u);
    uint32_t pname = PLAYER_NAMES_ADDR + (player << 4);
    c->r[4] = pname; c->r[5] = stats + 84u; c->r[6] = track;
    CALL(0x8c088b40u);
    uint32_t r1 = c->r[0];
    c->r[4] = pname; c->r[5] = stats + 65u; c->r[6] = track;
    CALL(0x8c088c40u);
    c->r[0] = r1 | c->r[0];
}

/* 0x8C088D80: merge saved high-score table r4 into active KartTracker */
PORT(8c088d80) {
    ENTER(0x8c088d80u);
    uint32_t src = c->r[4];
    for (uint32_t t = 0; t <= 12u; t++) {
        if (t > 0u) SPEND(46);
        uint32_t trk = src + (t << 5);
        for (uint32_t s = 0; s <= 2u; s++) {
            if (s > 0u) SPEND(12);
            c->r[4] = trk + 8u + s * 7u;
            c->r[5] = trk + 12u + s * 7u;
            c->r[6] = t;
            CALL(0x8c088b40u);
        }
        if (t - 10u > 2u) {
            c->r[4] = trk + 29u;
            c->r[5] = trk + 33u;
            c->r[6] = t;
            CALL(0x8c088c40u);
        }
    }
}

/* 0x8C088E20: reset KartTracker save/progress state and initialize default high scores */
PORT(8c088e20) {
    ENTER(0x8c088e20u);
    *EDIT(uint32_t, UNLOCK_CUR_PTR_ADDR) = UNLOCK_TABLE_START;
    uint32_t kt = kt_ptr(c);
    *EDIT(uint32_t, kt + 0x28Cu) = 0u;
    *EDIT(uint32_t, SAVE_FLAG_ADDR) = 0u;
    *EDIT(uint8_t,  PLAYER_NAMES_ADDR) = 0u;
    *EDIT(uint32_t, gt_ptr(c) + 0x18120u) = 3u;
    *EDIT(uint32_t, kt + 0x430u) = 0u;
    for (uint32_t i = 0; i <= 12u; i++) {
        if (i > 0u) SPEND(20);
        uint32_t base = kt_ptr(c) + (i << 5);
        *EDIT(uint8_t, base + 0x290u) = 0u;
        *EDIT(uint8_t, base + 0x291u) = 0u;
        *EDIT(uint8_t, base + 0x292u) = 0u;
        *EDIT(uint8_t, base + 0x293u) = 0u;
    }
    *EDIT(uint8_t, kt_ptr(c) + 0x350u) = 3u;
    CALL(0x8c088a00u);
}

/* 0x8C088F00: test-and-set unlock/progress bit r4 in kt[0x430], returning previous masked bit */
PORT(8c088f00) {
    ENTER(0x8c088f00u);
    int32_t bit = (int32_t)c->r[4];
    uint32_t word_addr = kt_ptr(c) + (uint32_t)((bit >> 5) << 2) + 0x430u;
    uint32_t mask = 1u << (bit & 31);
    uint32_t cur = *VIEW(uint32_t, word_addr);
    uint32_t prev = cur & mask;
    if (prev == 0u) *EDIT(uint32_t, word_addr) = cur | mask;
    c->r[0] = prev;
}

/* 0x8C088F40: reset save flag and default 4-player character picks */
PORT(8c088f40) {
    ENTER(0x8c088f40u);
    *EDIT(uint32_t, SAVE_FLAG_ADDR) = 0u;
    uint32_t gt = gt_ptr(c);
    *EDIT(uint32_t, gt + 0x18120u) = 3u;
    *EDIT(uint32_t, gt + 0x18128u) = 4u;
    *EDIT(uint32_t, gt + 0x18124u) = 0u;
    *EDIT(uint32_t, gt + 0x1812Cu) = 5u;
}

/* 0x8C088F80: reset save flag, player 1 name, and default character */
PORT(8c088f80) {
    ENTER(0x8c088f80u);
    *EDIT(uint32_t, SAVE_FLAG_ADDR) = 0u;
    *EDIT(uint8_t,  PLAYER_NAMES_ADDR) = 0u;
    *EDIT(uint32_t, gt_ptr(c) + 0x18120u) = 3u;
}

/* 0x8C088FC0: KART_InitTracker(mode) */
PORT(8c088fc0) {
    ENTER(0x8c088fc0u);
    uint32_t mode = c->r[4];
    if ((*VIEW(uint32_t, gt_ptr(c) + 0x18038u) & 0x00200000u) != 0u) {
        *EDIT(uint32_t, MODE_OVERRIDE_ADDR) = 2u;
        mode = 2u;
    }
    if (*VIEW(uint32_t, UNLOCK_CUR_PTR_ADDR) == 0u) {
        *EDIT(uint32_t, UNLOCK_CUR_PTR_ADDR) = UNLOCK_TABLE_START;
    }
    if (mode == 2u) {
        int32_t mp = *VIEW(int32_t, MULTI_PLAYERS_ADDR);
        if (mp <= 1)      *EDIT(int32_t, MULTI_PLAYERS_ADDR) = 2;
        else if (mp > 4)  *EDIT(int32_t, MULTI_PLAYERS_ADDR) = 4;
        *EDIT(uint32_t, kt_ptr(c)) = *VIEW(uint32_t, MULTI_PLAYERS_ADDR);
    } else if (mode <= 4u) {
        *EDIT(uint32_t, kt_ptr(c)) = 1u;
    } else {
        CALL(GAMEPAD_CLEAR_FN);
    }

    uint32_t level_id = (uint16_t)*VIEW(int16_t, gt_ptr(c) + 0x18100u);
    uint32_t kt = kt_ptr(c);
    if (level_id <= 9u) {
        uint32_t unlocked = 0u;
        if (*VIEW(uint32_t, kt + 0x288u) == 1u) {
            unlocked = (*VIEW(int8_t, kt + (level_id << 5) + 0x290u) == 2) ? 1u : 0u;
        }
        *EDIT(uint32_t, kt + 0x448u) = unlocked;
    } else {
        *EDIT(uint32_t, kt + 0x448u) = 0u;
    }
    if ((uint16_t)(*VIEW(int16_t, gt_ptr(c) + 0x18100u) - 13) <= 3u) {
        *EDIT(uint32_t, kt_ptr(c)) = 1u;
    }

    kt = kt_ptr(c);
    *EDIT(uint32_t, gt_ptr(c) + 0x18134u) = *VIEW(uint32_t, kt + 4u);
    *EDIT(uint32_t, kt + 4u) = 0u;

    for (int32_t i = 0; i <= 3; i++) {
        if (i > 0) SPEND(56);
        uint32_t slot = kt_ptr(c) + (uint32_t)(i << 4);
        int32_t nplayers = *VIEW(int32_t, kt_ptr(c));
        *EDIT(int32_t, slot + 8u) = (i < nplayers) ? i : -1;
        *EDIT(uint32_t, slot + 0x0Cu) = 0u;
        uint32_t csrc = (i >= 0) ? (PLAYER_COLORS_ADDR + ((uint32_t)i << 2)) : DEFAULT_COLOR_NEG_ADDR;
        for (uint32_t b = 0; b < 4u; b++) {
            *EDIT(uint8_t, slot + 20u + b) = *VIEW(uint8_t, csrc + b);
        }
        for (uint32_t b = 0; b < 4u; b++) {
            *EDIT(uint8_t, slot + 16u + b) = *VIEW(uint8_t, slot + 20u + b);
        }
    }

    for (int32_t i = 0; i <= 5; i++) {
        if (i > 0) SPEND(17);
        uint32_t r = kt_ptr(c) + (uint32_t)(i * 96);
        *EDIT(int32_t,  r + 100u) = -1;
        *EDIT(uint32_t, r + 104u) = 0u;
        *EDIT(uint32_t, r + 148u) = 0u;
        *EDIT(uint32_t, r + 152u) = 0u;
        *EDIT(uint32_t, r + 160u) = 1u;
        *EDIT(uint32_t, r + 164u) = 1u;
    }

    kt = kt_ptr(c);
    *EDIT(uint32_t, kt + 0x44Cu) = 0u;
    *EDIT(uint32_t, kt + 0x288u) = mode;
    *EDIT(uint32_t, UNLOCK_CUR_PTR_ADDR) = UNLOCK_TABLE_START;
    int first = 1;
    while (*VIEW(uint32_t, UNLOCK_CUR_PTR_ADDR) < UNLOCK_CUR_PTR_ADDR) {
        if (!first) SPEND(10);
        first = 0;
        c->r[4] = *VIEW(uint32_t, UNLOCK_CUR_PTR_ADDR);
        CALL(KART_CHECK_UNLOCK_FN);
        if (c->r[0] == 0u) break;
        *EDIT(uint32_t, UNLOCK_CUR_PTR_ADDR) = *VIEW(uint32_t, UNLOCK_CUR_PTR_ADDR) + 12u;
    }
    uint32_t cur = *VIEW(uint32_t, UNLOCK_CUR_PTR_ADDR);
    if (cur < UNLOCK_CUR_PTR_ADDR) {
        c->r[4] = cur;
        CALL(KART_APPLY_UNLOCK_FN);
    } else {
        *EDIT(uint32_t, UNLOCK_CUR_PTR_ADDR) = UNLOCK_TABLE_LAST;
    }
}

/* 0x8C089280: decide racer count, AI difficulty, spawn car instances, and init lap counters */
PORT(8c089280) {
    ENTER(0x8c089280u);
    uint32_t kt = kt_ptr(c);
    uint32_t trk_base = kt + 652u;
    if ((uint16_t)(*VIEW(int16_t, gt_ptr(c) + 0x18100u) - 13) <= 3u) {
        *EDIT(int16_t, trk_base + 0x1AAu) = 0;
        return;
    }

    uint32_t mode = *VIEW(uint32_t, kt + 0x288u);
    uint32_t num_racers = 1u;
    uint32_t wins = 0u;
    switch (mode) {
    case 0u:
        num_racers = ((uint16_t)(*VIEW(int16_t, gt_ptr(c) + 0x18100u) - 10) > 2u) ? 6u : 1u;
        break;
    case 1u:
        if ((uint16_t)(*VIEW(int16_t, gt_ptr(c) + 0x18100u) - 10) <= 2u) {
            num_racers = 1u;
        } else {
            CALL(IS_DEMO_MODE_FN);
            if (c->r[0] != 0u) {
                num_racers = 1u;
            } else {
                uint32_t lv = (uint16_t)*VIEW(int16_t, gt_ptr(c) + 0x18100u);
                if (lv <= 12u) {
                    uint8_t cnt = *VIEW(uint8_t, kt_ptr(c) + (lv << 5) + 0x291u);
                    c->r[4] = lv;
                    CALL(GET_CUP_FOR_LEVEL_FN);
                    uint32_t cup = c->r[0];
                    num_racers = ((uint32_t)cnt == *VIEW(uint32_t, CUP_COUNTS_ADDR + (cup << 2)) - 1u) ? 2u : 6u;
                } else {
                    num_racers = 6u;
                }
            }
        }
        wins = *VIEW(uint8_t, trk_base + (((uint32_t)(uint16_t)*VIEW(int16_t, gt_ptr(c) + 0x18100u)) << 5) + 5u);
        break;
    case 2u: {
        int32_t mp = *VIEW(int32_t, MULTI_PLAYERS_ADDR);
        if (mp <= 1)      *EDIT(int32_t, MULTI_PLAYERS_ADDR) = 2;
        else if (mp > 4)  *EDIT(int32_t, MULTI_PLAYERS_ADDR) = 4;
        num_racers = *VIEW(uint32_t, MULTI_PLAYERS_ADDR);
        break;
    }
    case 3u:
        num_racers = 1u;
        break;
    case 4u:
        num_racers = 2u;
        break;
    default:
        CALL(GAMEPAD_CLEAR_FN);
        num_racers = 1u;
        break;
    }

    *EDIT(uint32_t, kt_ptr(c) + 4u) = num_racers;
    *EDIT(int32_t, AI_DIFFICULTY_ADDR) = 50;
    uint32_t ddata = *VIEW(uint32_t, DIFF_DATA_PTR_ADDR);
    if (ddata != 0u) {
        uint32_t lv = (uint16_t)*VIEW(int16_t, gt_ptr(c) + 0x18100u);
        if (lv <= 12u) {
            uint32_t table = *VIEW(uint32_t, *VIEW(uint32_t, ddata + 0x20u) + 4u);
            int32_t diff = *VIEW(int32_t, table + (lv << 2));
            *EDIT(int32_t, AI_DIFFICULTY_ADDR) = diff;
            if (*VIEW(uint8_t, trk_base + (lv << 5) + 4u) > 1u && wins == 0u) {
                diff += 4;
                *EDIT(int32_t, AI_DIFFICULTY_ADDR) = diff;
            }
            diff += (int32_t)(wins << 2);
            if (diff > 100) diff = 100;
            *EDIT(int32_t, AI_DIFFICULTY_ADDR) = diff;
        }
    }

    CALL(0x8c0897e0u);
    c->r[4] = STR_CAR_NAME;
    CALL(SCRIPT_FIND_BY_NAME_FN);
    uint32_t car_fn = c->r[0];
    if (car_fn != 0u) {
        uint32_t list = *VIEW(uint32_t, *VIEW(uint32_t, gt_ptr(c) + 0x60u) + 0x3Cu);
        uint32_t cur = list;
        uint32_t car_obj = 0u;
        int first = 1;
        while (*VIEW(uint32_t, cur) != list && car_obj == 0u) {
            if (!first) SPEND(16);
            first = 0;
            uint32_t obj = *VIEW(uint32_t, cur);
            if (obj != 0u && *VIEW(uint32_t, obj + 0x34u) == car_fn) {
                car_obj = obj;
            }
            cur += 4u;
        }
        for (int32_t i = 0; i < (int32_t)num_racers; i++) {
            if (i > 0) SPEND(8);
            c->r[4] = 0u;
            c->r[5] = car_obj;
            CALL(INST_BIRTH_OBJ_FN);
        }
    }

    *EDIT(int16_t, trk_base + 0x1A8u) = 3;
    kt = kt_ptr(c);
    *EDIT(int16_t, trk_base + 0x1AAu) = (int16_t)(4 - *VIEW(int16_t, kt));
    for (int32_t i = 0; i <= 5; i++) {
        if (i > 0) SPEND(8);
        *EDIT(int16_t, trk_base + 428u + ((uint32_t)i << 1)) = 0;
        *EDIT(uint32_t, kt + 164u + (uint32_t)(i * 96)) = *VIEW(uint32_t, RACER_CHAR_IDS_ADDR + ((uint32_t)i << 2));
    }
    CALL(0x8c089560u);
}

/* 0x8C089560: clear per-race lap/timing counters for all 6 racer slots */
PORT(8c089560) {
    ENTER(0x8c089560u);
    for (int32_t i = 0; i <= 5; i++) {
        if (i > 0) SPEND(80);
        uint32_t r = kt_ptr(c) + (uint32_t)(i * 96);
        *EDIT(uint8_t, r + 0x9Cu) = 0u;
        *EDIT(uint8_t, r + 0x9Du) = 0u;
        *EDIT(uint8_t, r + 0x9Eu) = 0u;
        *EDIT(uint8_t, r + 0x89u) = 0u;
        *EDIT(uint8_t, r + 0x8Au) = 0u;
        *EDIT(uint8_t, r + 0x8Bu) = 0u;
        for (uint32_t b = 0x80u; b <= 0x88u; b++) *EDIT(uint8_t, r + b) = 0u;
        *EDIT(uint32_t, r + 0x7Cu) = 0u;
        *EDIT(uint32_t, r + 0x74u) = 0u;
        *EDIT(uint32_t, r + 0x6Cu) = 0u;
        *EDIT(uint32_t, r + 0x70u) = 0u;
        *EDIT(uint32_t, r + 0x68u) = 0u;
        *EDIT(uint32_t, r + 0x8Cu) = 0u;
        *EDIT(uint32_t, r + 0x90u) = 0u;
    }
}

/* 0x8C089620 / 0x8C089640: get total racer count / human player count */
PORT(8c089620) { ENTER(0x8c089620u); c->r[0] = *VIEW(uint32_t, kt_ptr(c) + 4u); }
PORT(8c089640) { ENTER(0x8c089640u); c->r[0] = *VIEW(uint32_t, kt_ptr(c)); }

/* 0x8C089660: set active human player count (0..4) and assign pad slots */
PORT(8c089660) {
    ENTER(0x8c089660u);
    uint32_t n = c->r[4];
    if (n > 4u) return;
    uint32_t kt = kt_ptr(c);
    *EDIT(uint32_t, kt) = n;
    for (int32_t i = 0; i <= 3; i++) {
        if (i > 0) SPEND(10);
        *EDIT(int32_t, kt + 8u + ((uint32_t)i << 4)) = (i < *VIEW(int32_t, kt)) ? i : -1;
    }
}

PORT(8c0896a0) { ENTER(0x8c0896a0u); }

/* 0x8C0896C0: find player index owning pad r4 (or -1) */
PORT(8c0896c0) {
    ENTER(0x8c0896c0u);
    int32_t pad = (int32_t)c->r[4];
    uint32_t kt = kt_ptr(c);
    int32_t n = *VIEW(int32_t, kt);
    for (int32_t i = 0; i < n; i++) {
        if (i > 0) SPEND(7);
        if (*VIEW(int32_t, kt + 8u + ((uint32_t)i << 4)) == pad) {
            c->r[0] = (uint32_t)i;
            return;
        }
    }
    c->r[0] = (uint32_t)-1;
}

/* 0x8C089700: get pad index assigned to player r4 (or -1) */
PORT(8c089700) {
    ENTER(0x8c089700u);
    int32_t idx = (int32_t)c->r[4];
    uint32_t kt = kt_ptr(c);
    if (idx >= *VIEW(int32_t, kt)) {
        c->r[0] = (uint32_t)-1;
    } else {
        c->r[0] = *VIEW(uint32_t, kt + 8u + ((uint32_t)idx << 4));
    }
}

/* 0x8C089740: get finishing order / standing slot for racer r4 */
PORT(8c089740) {
    ENTER(0x8c089740u);
    c->r[0] = (uint32_t)(int32_t)*VIEW(int16_t, kt_ptr(c) + (c->r[4] << 1) + 0x438u);
}

/* 0x8C089780: return highest lap progress of human racers 0 and 1 (or -1) */
PORT(8c089780) {
    ENTER(0x8c089780u);
    CALL(RACER_GET_LIST_FN);
    uint32_t list = c->r[0];
    int32_t best = -1;
    uint32_t r0 = *VIEW(uint32_t, list + 0u);
    if (*VIEW(int32_t, r0 + 4u) >= 0) best = *VIEW(int32_t, r0 + 0xD4u);
    uint32_t r1 = *VIEW(uint32_t, list + 4u);
    if (*VIEW(int32_t, r1 + 4u) >= 0) {
        int32_t v1 = *VIEW(int32_t, r1 + 0xD4u);
        if (best > v1) best = v1;
    }
    c->r[0] = (uint32_t)best;
}

/* 0x8C0897E0: assign character IDs to the 6 racer slots (players + track boss + random AI) */
PORT(8c0897e0) {
    ENTER(0x8c0897e0u);
    uint32_t gt = gt_ptr(c);
    uint32_t lv = (uint16_t)*VIEW(int16_t, gt + 0x18100u);
    int32_t boss = *VIEW(int32_t, TRACK_BOSS_CHAR_ADDR + (lv << 2));
    int32_t nplayers = *VIEW(int32_t, kt_ptr(c));
    int32_t slot = 0;
    int has_boss = 0;
    for (int32_t i = 0; i < nplayers; i++) {
        if (i > 0) SPEND(13);
        int32_t ch = *VIEW(int32_t, gt + 0x18120u + ((uint32_t)i << 2));
        *EDIT(int32_t, RACER_CHAR_IDS_ADDR + ((uint32_t)slot << 2)) = ch;
        slot++;
        if (ch == boss) has_boss = 1;
    }
    if (!has_boss) {
        *EDIT(int32_t, RACER_CHAR_IDS_ADDR + ((uint32_t)slot << 2)) = boss;
        slot++;
    }
    CALL(PRNG_NEXT_FN);
    int32_t rnd = (int32_t)c->r[0];
    int32_t q = ((int32_t)(((int64_t)rnd * (int64_t)0x4EC4EC4F) >> 32) >> 2) - (rnd < 0 ? -1 : 0);
    int32_t cur = rnd - q * 13;
    int first_outer = 1;
    while (slot != 6) {
        if (!first_outer) SPEND(35);
        first_outer = 0;
        int32_t p0 = *VIEW(int32_t, gt + 0x18120u);
        int32_t p1 = *VIEW(int32_t, gt + 0x18124u);
        int first_inner = 1;
        for (;;) {
            if (!first_inner) SPEND(19);
            first_inner = 0;
            int dup = (cur == p0) || (*VIEW(int32_t, kt_ptr(c)) == 2 && cur == p1) || (cur == boss);
            if (!dup) break;
            cur = (cur + 1 == 13) ? 0 : (cur + 1);
        }
        *EDIT(int32_t, RACER_CHAR_IDS_ADDR + ((uint32_t)slot << 2)) = cur;
        cur = (cur + 1 == 13) ? 0 : (cur + 1);
        slot++;
    }
}

/* 0x8C089900: look up character Object* for racer r4 */
PORT(8c089900) {
    ENTER(0x8c089900u);
    uint32_t cid = *VIEW(uint32_t, RACER_CHAR_IDS_ADDR + (c->r[4] << 2));
    c->r[4] = CHAR_NAMES_BASE_ADDR + (cid << 3);
    c->r[5] = gt_ptr(c);
    CALL(SCRIPT_FIND_OBJ_FN);
}

/* 0x8C089940: get character ID for racer r4 */
PORT(8c089940) {
    ENTER(0x8c089940u);
    c->r[0] = *VIEW(uint32_t, RACER_CHAR_IDS_ADDR + (c->r[4] << 2));
}

/* 0x8C089960: find racer index at standing position r4 (0..5) */
PORT(8c089960) {
    ENTER(0x8c089960u);
    int32_t target = (int32_t)c->r[4];
    uint32_t tbl = kt_ptr(c) + 1080u;
    for (uint32_t i = 0; i <= 5u; i++) {
        if (i > 0u) SPEND(6);
        if (*VIEW(int16_t, tbl + (i << 1)) == target) {
            c->r[0] = i;
            return;
        }
    }
    c->r[0] = 0u;
}

/* 0x8C0899A0: bounds-checked character ID lookup for racer r4 */
PORT(8c0899a0) {
    ENTER(0x8c0899a0u);
    int32_t r = (int32_t)c->r[4];
    if (r >= 0 && r < *VIEW(int32_t, kt_ptr(c) + 4u)) {
        c->r[0] = *VIEW(uint32_t, RACER_CHAR_IDS_ADDR + ((uint32_t)r << 2));
    } else {
        c->r[0] = 0u;
    }
}

/* 0x8C0899E0: grant pickup item r5 to racer r4 and start item-roulette sound if human */
PORT(8c0899e0) {
    ENTER(0x8c0899e0u);
    int32_t r = (int32_t)c->r[4];
    int32_t item = (int32_t)c->r[5];
    if (r < 0 || r >= *VIEW(int32_t, kt_ptr(c) + 4u)) return;
    CALL(IS_RACE_PAUSED_FN);
    if (c->r[0] != 0u) return;
    uint32_t slot = kt_ptr(c) + (uint32_t)(r * 96);
    int was_empty = (*VIEW(int32_t, slot + 0x64u) == -1);
    *EDIT(int32_t, slot + 0x64u) = item;
    if (was_empty) {
        c->r[4] = (uint32_t)r;
        CALL(RACER_GET_BY_IDX_FN);
        if (*VIEW(int32_t, c->r[0] + 4u) >= 0) {
            *EDIT(uint32_t, slot + 0x94u) = 30u;
            if (*VIEW(uint32_t, slot + 0x98u) == 0u) {
                c->r[4] = 2072u; c->r[5] = 93u; c->r[6] = 64u; c->r[7] = 0u;
                CALL(SFX_PLAY_LOOP_FN);
                *EDIT(uint32_t, slot + 0x98u) = c->r[0];
            }
        }
    }
}

/* 0x8C089A80: get held item ID for racer r4 (or -1) */
PORT(8c089a80) {
    ENTER(0x8c089a80u);
    int32_t r = (int32_t)c->r[4];
    uint32_t kt = kt_ptr(c);
    if (r >= 0 && r < *VIEW(int32_t, kt + 4u)) {
        c->r[0] = *VIEW(uint32_t, kt + (uint32_t)(r * 96) + 0x64u);
    } else {
        c->r[0] = (uint32_t)-1;
    }
}

/* 0x8C089AC0: get item-roulette countdown timer for racer r4 */
PORT(8c089ac0) {
    ENTER(0x8c089ac0u);
    c->r[0] = *VIEW(uint32_t, kt_ptr(c) + (uint32_t)((int32_t)c->r[4] * 96) + 0x94u);
}

/* 0x8C089B00: decrement item-roulette timer for racer r4 if > 0 and return new value */
PORT(8c089b00) {
    ENTER(0x8c089b00u);
    uint32_t addr = kt_ptr(c) + (uint32_t)((int32_t)c->r[4] * 96) + 0x94u;
    uint32_t v = *VIEW(uint32_t, addr);
    if (v != 0u) {
        v--;
        *EDIT(uint32_t, addr) = v;
    }
    c->r[0] = v;
}

/* 0x8C089B40: stop item-roulette sound for player r4 once countdown reaches 0 */
PORT(8c089b40) {
    ENTER(0x8c089b40u);
    uint32_t r = c->r[4];
    if (r > 3u) return;
    uint32_t slot = kt_ptr(c) + (r * 96u);
    if (*VIEW(uint32_t, slot + 0x94u) == 0u) {
        uint32_t snd = *VIEW(uint32_t, slot + 0x98u);
        if (snd != 0u) {
            c->r[4] = snd;
            CALL(SFX_STOP_HANDLE_FN);
            *EDIT(uint32_t, slot + 0x98u) = 0u;
        }
    }
}

/* 0x8C089BA0: force-stop item-roulette sound and clear countdown for player 0 or 1 */
PORT(8c089ba0) {
    ENTER(0x8c089ba0u);
    uint32_t r = c->r[4];
    uint32_t kt = kt_ptr(c);
    if (r == 0u) {
        uint32_t snd = *VIEW(uint32_t, kt + 0x98u);
        if (snd != 0u) {
            c->r[4] = snd;
            CALL(SFX_STOP_HANDLE_FN);
            *EDIT(uint32_t, kt + 0x98u) = 0u;
        }
        *EDIT(uint32_t, kt + 0x94u) = 0u;
    }
    if (r == 1u && *VIEW(uint32_t, kt) == 2u) {
        uint32_t snd = *VIEW(uint32_t, kt + 0xF8u);
        if (snd != 0u) {
            c->r[4] = snd;
            CALL(SFX_STOP_HANDLE_FN);
            *EDIT(uint32_t, kt + 0xF8u) = 0u;
        }
        *EDIT(uint32_t, kt + 0xF4u) = 0u;
    }
}

/* ---- unlocks, timing display, minimap markers, progress & voice lines ------------------------- */

#define FONT_PRINT_FN           0x8C07D640u
#define FONT_SET_POS_FN         0x8C07DF80u
#define FONT_SET_SCALE_FN       0x8C07E180u
#define HUD_DRAW_SPEED_FN       0x8C0863A0u
#define KART_FINISH_RACE_FN     0x8C089FE0u
#define SCRIPT_NAME_TO_IDX_FN   0x8C098480u
#define HUD_DRAW_ICON_FN        0x8C0B0BE0u
#define DRAW_POLY_SUBMIT_FN     0x8C0C2740u
#define SFX_IS_PLAYING_FN       0x8C0D6540u
#define SFX_PLAY_3D_FN          0x8C0D8060u

#define UNLOCK_TABLE_ZERO_BASE  0x8C13D12Cu
#define MINIMAP_X0_ADDR         0x8C13D1F4u
#define MINIMAP_X1_ADDR         0x8C13D1F8u
#define MINIMAP_Y1_ADDR         0x8C13D1FCu
#define MINIMAP_Y0_ADDR         0x8C13D200u
#define MINIMAP_AI_COLOR_ADDR   0x8C13D204u
#define VOICE_WIN_TABLE_ADDR    0x8C13D208u
#define VOICE_HIT_TABLE_ADDR    0x8C13D23Cu
#define OT_HEAD_PTR_ADDR        0x8C176C54u
#define DRAW_HOOK_FLAG_ADDR     0x8C1789D0u
#define FONT_CTX_ADDR           0x8C1CE0FCu
#define FONT_KERN_ADDR          0x8C1CED1Au
#define FMT_INT_STR             0x8C118134u
#define FMT_COLON_STR           0x8C118138u
#define FMT_ZERO_STR            0x8C11813Cu
#define FMT_DOT_INT_STR         0x8C118140u
#define FMT_LAP_STR             0x8C118144u
#define FMT_ACORN_STR           0x8C11814Cu
#define FMT_COUNT_STR           0x8C118154u

/* 0x8C08A520: test whether track name r4 is currently unlocked/playable */
PORT(8c08a520) {
    ENTER(0x8c08a520u);
    if (*VIEW(uint32_t, MODE_OVERRIDE_ADDR) == 2u) {
        c->r[0] = 1u;
        return;
    }
    CALL(SCRIPT_NAME_TO_IDX_FN);
    int32_t idx = (int32_t)c->r[0];
    if (idx == 6) {
        c->r[4] = 2u;
        CALL(0x8c08cec0u);
        if (c->r[0] != 0u) {
            c->r[0] = 1u;
            return;
        }
    }
    if (idx == -1) {
        c->r[0] = 0u;
        return;
    }
    if (*VIEW(uint32_t, MODE_OVERRIDE_ADDR) == 3u) {
        c->r[0] = 1u;
        return;
    }
    uint32_t kt = kt_ptr(c);
    if (*VIEW(uint32_t, kt + 0x288u) == 0u) {
        c->r[0] = 1u;
        return;
    }
    c->r[0] = ((*VIEW(uint32_t, kt + 0x28Cu) & mrt_shld(1u, idx)) != 0u) ? 1u : 0u;
}

/* 0x8C08A5C0: recursively evaluate unlock dependency node r4 */
static uint32_t check_unlock_node(kr_ctx *c, uint32_t node) {
    ENTER(0x8c08a5c0u);
    int32_t a = *VIEW(int32_t, node + 0u);
    int32_t b = *VIEW(int32_t, node + 4u);
    if (a < 0 && b < 0) {
        if (check_unlock_node(c, UNLOCK_TABLE_ZERO_BASE - (uint32_t)(a * 12)) == 0u) return 0u;
        return check_unlock_node(c, UNLOCK_TABLE_ZERO_BASE - (uint32_t)(b * 12)) != 0u ? 1u : 0u;
    }
    if (a < 0) {
        if (check_unlock_node(c, UNLOCK_TABLE_ZERO_BASE - (uint32_t)(a * 12)) == 0u) return 0u;
        return (*VIEW(int8_t, kt_ptr(c) + ((uint32_t)b << 5) + 0x290u) != 0) ? 1u : 0u;
    }
    if (b < 0) {
        if (*VIEW(int8_t, kt_ptr(c) + ((uint32_t)a << 5) + 0x290u) == 0) return 0u;
        return check_unlock_node(c, UNLOCK_TABLE_ZERO_BASE - (uint32_t)(b * 12)) != 0u ? 1u : 0u;
    }
    uint32_t kt = kt_ptr(c);
    if (*VIEW(int8_t, kt + ((uint32_t)a << 5) + 0x290u) == 0) return 0u;
    return (*VIEW(int8_t, kt + ((uint32_t)b << 5) + 0x290u) != 0) ? 1u : 0u;
}
PORT(8c08a5c0) { c->r[0] = check_unlock_node(c, c->r[4]); }

/* 0x8C08A700: recursively apply unlock bits in kt[0x28C] for unlock dependency node r4 */
static void apply_unlock_node(kr_ctx *c, uint32_t node) {
    ENTER(0x8c08a700u);
    int32_t a = *VIEW(int32_t, node + 0u);
    if (a < 0) {
        int32_t next_id = *VIEW(int32_t, node + 8u);
        int do_sub = 1;
        if (a == next_id) {
            int32_t b = *VIEW(int32_t, node + 4u);
            if (b < 0) {
                if (check_unlock_node(c, UNLOCK_TABLE_ZERO_BASE - (uint32_t)(b * 12)) == 0u) do_sub = 0;
            }
            if (do_sub) {
                b = *VIEW(int32_t, node + 4u);
                if (b < 0 || *VIEW(int8_t, kt_ptr(c) + ((uint32_t)b << 5) + 0x290u) == 0) do_sub = 0;
            }
        }
        if (do_sub) apply_unlock_node(c, UNLOCK_TABLE_ZERO_BASE - (uint32_t)(*VIEW(int32_t, node + 0u) * 12));
    } else {
        uint32_t kt = kt_ptr(c);
        *EDIT(uint32_t, kt + 0x28Cu) = *VIEW(uint32_t, kt + 0x28Cu) | mrt_shld(1u, a);
    }

    int32_t b = *VIEW(int32_t, node + 4u);
    if (b < 0) {
        int32_t next_id = *VIEW(int32_t, node + 8u);
        int do_sub = 1;
        if (b == next_id) {
            int32_t a2 = *VIEW(int32_t, node + 0u);
            if (a2 < 0) {
                if (check_unlock_node(c, UNLOCK_TABLE_ZERO_BASE - (uint32_t)(a2 * 12)) == 0u) {
                    a2 = *VIEW(int32_t, node + 0u);
                    if (a2 < 0 || *VIEW(int8_t, kt_ptr(c) + ((uint32_t)a2 << 5) + 0x290u) == 0) do_sub = 0;
                }
            } else {
                if (*VIEW(int8_t, kt_ptr(c) + ((uint32_t)a2 << 5) + 0x290u) == 0) do_sub = 0;
            }
        }
        if (do_sub) apply_unlock_node(c, UNLOCK_TABLE_ZERO_BASE - (uint32_t)(*VIEW(int32_t, node + 4u) * 12));
    } else {
        uint32_t kt = kt_ptr(c);
        *EDIT(uint32_t, kt + 0x28Cu) = *VIEW(uint32_t, kt + 0x28Cu) | mrt_shld(1u, b);
    }
}
PORT(8c08a700) { apply_unlock_node(c, c->r[4]); }

/* 0x8C08A820: advance unlock cursor if satisfied and apply unlock mask */
PORT(8c08a820) {
    ENTER(0x8c08a820u);
    uint32_t cur = *VIEW(uint32_t, UNLOCK_CUR_PTR_ADDR);
    if (check_unlock_node(c, cur) != 0u) {
        int32_t nxt = *VIEW(int32_t, *VIEW(uint32_t, UNLOCK_CUR_PTR_ADDR) + 8u);
        uint32_t ptr = (nxt != 0) ? (UNLOCK_TABLE_ZERO_BASE - (uint32_t)(nxt * 12)) : 0u;
        *EDIT(uint32_t, UNLOCK_CUR_PTR_ADDR) = ptr;
        if (ptr != 0u) apply_unlock_node(c, ptr);
    } else {
        apply_unlock_node(c, *VIEW(uint32_t, UNLOCK_CUR_PTR_ADDR));
    }
}

/* 0x8C08A8C0: convert frame ticks r5 (60 Hz) into (minutes, seconds, tenths) bytes at r4 */
PORT(8c08a8c0) {
    ENTER(0x8c08a8c0u);
    uint32_t out = c->r[4];
    int32_t ticks = (int32_t)c->r[5];
    int32_t mins_raw = (((int32_t)(((int64_t)ticks * (int64_t)(int32_t)0x91A2B3C5u) >> 32) + ticks) >> 11) - (ticks < 0 ? -1 : 0);
    int32_t mins = (ticks > 0x5702F) ? 99 : mins_raw;
    int32_t rem = ticks - mins_raw * 3600;
    int32_t secs = (((int32_t)(((int64_t)rem * (int64_t)(int32_t)0x88888889u) >> 32) + rem) >> 5) - (rem < 0 ? -1 : 0);
    int32_t rem2 = rem - ((int8_t)secs) * 60;
    int32_t tenths = (int32_t)(((int64_t)rem2 * (int64_t)0x2AAAAAAB) >> 32) - (rem2 < 0 ? -1 : 0);
    *EDIT(uint8_t, out + 0u) = (uint8_t)mins;
    *EDIT(uint8_t, out + 1u) = (uint8_t)secs;
    *EDIT(uint8_t, out + 2u) = (uint8_t)tenths;
}

/* 0x8C08A960: store racer r4's speed/lap/progress and convert lap & total times */
PORT(8c08a960) {
    ENTER(0x8c08a960u);
    uint32_t sp = c->r[15];
    int32_t r = (int32_t)c->r[4];
    uint32_t a0 = *VIEW(uint32_t, sp + 0u);
    uint32_t a4 = *VIEW(uint32_t, sp + 4u);
    uint32_t a8 = *VIEW(uint32_t, sp + 8u);
    uint32_t ac = *VIEW(uint32_t, sp + 12u);
    uint32_t kt = kt_ptr(c);
    if (r < 0 || r >= *VIEW(int32_t, kt + 4u)) return;
    uint32_t slot = kt + (uint32_t)(r * 96);
    *EDIT(uint32_t, slot + 0x74u) = c->r[5];
    *EDIT(uint32_t, slot + 0x78u) = c->r[6];
    *EDIT(uint32_t, slot + 0x7Cu) = c->r[7];
    c->r[4] = slot + 137u; c->r[5] = ac; CALL(0x8c08a8c0u);
    c->r[4] = slot + 128u; c->r[5] = a0; CALL(0x8c08a8c0u);
    c->r[4] = slot + 131u; c->r[5] = a4; CALL(0x8c08a8c0u);
    c->r[4] = slot + 134u; c->r[5] = a8; CALL(0x8c08a8c0u);
    c->r[4] = slot + 156u; c->r[5] = *VIEW(uint32_t, gt_ptr(c) + 0x17DCCu); CALL(0x8c08a8c0u);
}

/* 0x8C08AA00 / 0x8C08AA40: set racer wrong-way / extra state fields */
PORT(8c08aa00) {
    ENTER(0x8c08aa00u);
    int32_t r = (int32_t)c->r[4];
    uint32_t kt = kt_ptr(c);
    if (r >= 0 && r < *VIEW(int32_t, kt + 4u)) *EDIT(uint32_t, kt + (uint32_t)(r * 96) + 0x8Cu) = c->r[5];
}
PORT(8c08aa40) {
    ENTER(0x8c08aa40u);
    int32_t r = (int32_t)c->r[4];
    uint32_t kt = kt_ptr(c);
    if (r >= 0 && r < *VIEW(int32_t, kt + 4u)) *EDIT(uint32_t, kt + (uint32_t)(r * 96) + 0x90u) = c->r[5];
}

/* 0x8C08B7C0: print formatted MM:SS.T time r4 at screen (r5, r6) */
PORT(8c08b7c0) {
    ENTER(0x8c08b7c0u);
    uint32_t tm = c->r[4];
    int32_t x = (int32_t)c->r[5];
    int16_t y = (int16_t)c->r[6];
    if (*VIEW(int8_t, tm + 0u) > 99) {
        *EDIT(uint8_t, tm + 0u) = 99u;
        *EDIT(uint8_t, tm + 1u) = 59u;
        *EDIT(uint8_t, tm + 2u) = 9u;
    }
    FRAME(8);
    c->r[4] = (uint32_t)(int32_t)(int16_t)(x + (*VIEW(int8_t, tm + 0u) > 9 ? 32 : 44));
    c->r[5] = (uint32_t)(int32_t)y;
    CALL(FONT_SET_POS_FN);
    *EDIT(uint32_t, c->r[15] + 0u) = FMT_INT_STR;
    *EDIT(int32_t,  c->r[15] + 4u) = (int32_t)*VIEW(int8_t, tm + 0u);
    CALL(FONT_PRINT_FN);

    c->r[4] = (uint32_t)(int32_t)(int16_t)(x + 58);
    c->r[5] = (uint32_t)(int32_t)y;
    CALL(FONT_SET_POS_FN);
    *EDIT(uint32_t, c->r[15] + 0u) = FMT_COLON_STR;
    CALL(FONT_PRINT_FN);

    if (*VIEW(int8_t, tm + 1u) <= 9) {
        *EDIT(uint32_t, c->r[15] + 0u) = FMT_ZERO_STR;
        CALL(FONT_PRINT_FN);
    }
    *EDIT(uint32_t, c->r[15] + 0u) = FMT_INT_STR;
    *EDIT(int32_t,  c->r[15] + 4u) = (int32_t)*VIEW(int8_t, tm + 1u);
    CALL(FONT_PRINT_FN);

    c->r[4] = (uint32_t)(int32_t)(int16_t)(x + 91);
    c->r[5] = (uint32_t)(int32_t)y;
    CALL(FONT_SET_POS_FN);
    *EDIT(uint32_t, c->r[15] + 0u) = FMT_DOT_INT_STR;
    *EDIT(int32_t,  c->r[15] + 4u) = (int32_t)*VIEW(int8_t, tm + 2u);
    CALL(FONT_PRINT_FN);
}

/* 0x8C08B8C0: draw HUD timer and lap splits for racer r4 at (r5, r6) */
PORT(8c08b8c0) {
    ENTER(0x8c08b8c0u);
    int32_t r = (int32_t)c->r[4], x = (int32_t)c->r[5], y = (int32_t)c->r[6];
    uint32_t mode = *VIEW(uint32_t, MODE_OVERRIDE_ADDR);
    if (mode == 2u && (uint16_t)(*VIEW(int16_t, gt_ptr(c) + 0x18100u) - 10) <= 2u) {
        c->r[0] = 0x18100u;
        return;
    }
    uint32_t kt = kt_ptr(c);
    if (r < 0 || r >= *VIEW(int32_t, kt + 4u)) {
        c->r[0] = (mode == 2u) ? 0x18100u : mode;
        return;
    }

    FRAME(16);
    uint32_t arg_buf = c->r[15];
    uint32_t tmp_time = c->r[15] + 8u;

    c->r[4] = (uint32_t)(int32_t)(int16_t)(x + 44);
    c->r[5] = (uint32_t)(int32_t)(int16_t)y;
    CALL(FONT_SET_POS_FN);
    *EDIT(int16_t, FONT_KERN_ADDR) = -2;
    c->r[4] = 95u;
    CALL(FONT_SET_SCALE_FN);
    c->r[4] = 101u;
    CALL(TEXT_GET_STRING_FN);
    *EDIT(uint32_t, arg_buf) = c->r[0];
    CALL(FONT_PRINT_FN);
    c->r[4] = 99u;
    CALL(FONT_SET_SCALE_FN);
    *EDIT(int16_t, FONT_KERN_ADDR) = 0;

    y += 17;
    uint32_t slot = kt + (uint32_t)(r * 96) + 72u;
    int show_countdown = 1;
    if ((uint16_t)(*VIEW(int16_t, gt_ptr(c) + 0x18100u) - 10) > 2u) {
        CALL(IS_DEMO_MODE_FN);
        if (c->r[0] == 0u) show_countdown = 0;
    }
    if (!show_countdown) {
        c->r[4] = slot + 84u; c->r[5] = (uint32_t)x; c->r[6] = (uint32_t)y;
        CALL(0x8c08b7c0u);
    } else {
        int32_t elapsed = *VIEW(int8_t, slot + 0x54u) * 3600 +
                          *VIEW(int8_t, slot + 0x55u) * 60 +
                          *VIEW(int8_t, slot + 0x56u) * 6;
        int32_t limit = ((uint16_t)(*VIEW(int16_t, gt_ptr(c) + 0x18100u) - 10) <= 2u) ? 0x3840 : 0x2A30;
        c->r[4] = tmp_time; c->r[5] = (uint32_t)(limit - elapsed);
        CALL(0x8c08a8c0u);
        c->r[4] = tmp_time; c->r[5] = (uint32_t)x; c->r[6] = (uint32_t)y;
        CALL(0x8c08b7c0u);
    }

    y += 19;
    if ((uint16_t)(*VIEW(int16_t, gt_ptr(c) + 0x18100u) - 10) > 2u) {
        CALL(IS_DEMO_MODE_FN);
        if (c->r[0] == 0u) {
            int32_t lap = 0;
            for (;;) {
                int32_t max_lap = *VIEW(int32_t, slot + 0x34u);
                if (max_lap > 2) max_lap = 2;
                if (lap > max_lap) break;
                *EDIT(int16_t, FONT_KERN_ADDR) = -2;
                c->r[4] = (uint32_t)(int32_t)(int16_t)x;
                c->r[5] = (uint32_t)(int32_t)(int16_t)y;
                CALL(FONT_SET_POS_FN);
                *EDIT(uint32_t, arg_buf + 0u) = FMT_LAP_STR;
                *EDIT(int32_t,  arg_buf + 4u) = lap + 1;
                CALL(FONT_PRINT_FN);
                c->r[4] = slot + 56u + (uint32_t)(lap * 3);
                c->r[5] = (uint32_t)x;
                c->r[6] = (uint32_t)y;
                CALL(0x8c08b7c0u);
                lap++;
                y += *VIEW(int16_t, FONT_KERN_ADDR) + 15;
                SPEND(44);
            }
        }
    }
    *EDIT(int16_t, FONT_KERN_ADDR) = 0;
    c->r[0] = FONT_CTX_ADDR;
}

/* 0x8C08BAC0: draw coin/acorn count HUD for racer r4 */
PORT(8c08bac0) {
    ENTER(0x8c08bac0u);
    int32_t r = (int32_t)c->r[4], x = (int32_t)c->r[5], y = (int32_t)c->r[6], kern = (int32_t)c->r[7];
    uint32_t gt = gt_ptr(c);
    if ((uint16_t)(*VIEW(int16_t, gt + 0x18100u) - 10) <= 2u) { c->r[0] = 0x18100u; return; }
    int16_t sub = *VIEW(int16_t, gt + 0x18104u);
    if (sub == 6) { c->r[0] = 6u; return; }
    uint32_t kt = kt_ptr(c);
    if (r < 0 || r >= *VIEW(int32_t, kt + 4u)) { c->r[0] = (uint32_t)(int32_t)sub; return; }
    FRAME(8);
    c->r[4] = (uint32_t)(int32_t)(int16_t)x;
    c->r[5] = (uint32_t)(int32_t)(int16_t)y;
    CALL(FONT_SET_POS_FN);
    *EDIT(int16_t, FONT_KERN_ADDR) = (int16_t)kern;
    *EDIT(uint32_t, c->r[15] + 0u) = FMT_ACORN_STR;
    *EDIT(uint32_t, c->r[15] + 4u) = *VIEW(uint32_t, kt + (uint32_t)(r * 96) + 0x68u);
    CALL(FONT_PRINT_FN);
    *EDIT(int16_t, FONT_KERN_ADDR) = 0;
    c->r[0] = FONT_CTX_ADDR;
}

/* 0x8C08BB60: draw coin/balloon count HUD (and bonus count in Adventure mode) */
PORT(8c08bb60) {
    ENTER(0x8c08bb60u);
    int32_t r = (int32_t)c->r[4], x = (int32_t)c->r[5], y = (int32_t)c->r[6];
    if ((uint16_t)(*VIEW(int16_t, gt_ptr(c) + 0x18100u) - 10) <= 2u) { c->r[0] = 0x18100u; return; }
    uint32_t kt = kt_ptr(c);
    if (r < 0 || r >= *VIEW(int32_t, kt + 4u)) { c->r[0] = 0x18100u; return; }
    FRAME(8);
    c->r[4] = (uint32_t)(int32_t)(int16_t)x;
    c->r[5] = (uint32_t)(int32_t)(int16_t)y;
    CALL(FONT_SET_POS_FN);
    *EDIT(int16_t, FONT_KERN_ADDR) = 0;
    *EDIT(uint32_t, c->r[15] + 0u) = FMT_COUNT_STR;
    *EDIT(uint32_t, c->r[15] + 4u) = *VIEW(uint32_t, kt + (uint32_t)(r * 96) + 0x68u);
    CALL(FONT_PRINT_FN);
    uint32_t mode = *VIEW(uint32_t, MODE_OVERRIDE_ADDR);
    if (mode != 1u) { c->r[0] = mode; return; }
    CALL(IS_DEMO_MODE_FN);
    if (c->r[0] != 0u) return;
    c->r[4] = (uint32_t)(int32_t)(int16_t)x;
    c->r[5] = (uint32_t)(int32_t)(int16_t)(y + 25);
    CALL(FONT_SET_POS_FN);
    *EDIT(uint32_t, c->r[15] + 0u) = FMT_COUNT_STR;
    *EDIT(uint32_t, c->r[15] + 4u) = *VIEW(uint32_t, kt + (uint32_t)(r * 96) + 0x70u);
    CALL(FONT_PRINT_FN);
}

/* 0x8C08BC40: set racer r4 coin/acorn count to r5 if race active */
PORT(8c08bc40) {
    ENTER(0x8c08bc40u);
    int32_t r = (int32_t)c->r[4];
    uint32_t val = c->r[5];
    if (r < 0 || r >= *VIEW(int32_t, kt_ptr(c) + 4u)) return;
    CALL(IS_RACE_PAUSED_FN);
    if (c->r[0] != 0u) return;
    *EDIT(uint32_t, kt_ptr(c) + (uint32_t)(r * 96) + 0x68u) = val;
}

/* 0x8C08BCA0: set racer r4 balloon/chip count to r5, triggering finish at 8 */
PORT(8c08bca0) {
    ENTER(0x8c08bca0u);
    int32_t r = (int32_t)c->r[4];
    uint32_t val = c->r[5];
    if (r < 0 || r >= *VIEW(int32_t, kt_ptr(c) + 4u)) return;
    CALL(IS_RACE_PAUSED_FN);
    if (c->r[0] != 0u) return;
    *EDIT(uint32_t, kt_ptr(c) + (uint32_t)(r * 96) + 0x6Cu) = val;
    if (val == 8u) {
        c->r[4] = (uint32_t)r;
        CALL(RACER_GET_BY_IDX_FN);
        c->r[4] = c->r[0];
        c->r[5] = 0u;
        CALL(KART_FINISH_RACE_FN);
    }
}

/* 0x8C08BD20: increment bonus counter kt[0x70] up to 8 */
PORT(8c08bd20) {
    ENTER(0x8c08bd20u);
    uint32_t kt = kt_ptr(c);
    int32_t v = *VIEW(int32_t, kt + 0x70u);
    if (v <= 7) *EDIT(int32_t, kt + 0x70u) = v + 1;
}

/* 0x8C08BD60: get collected Hidden Mickey / coin count for track r4 */
PORT(8c08bd60) {
    ENTER(0x8c08bd60u);
    c->r[0] = *VIEW(uint8_t, kt_ptr(c) + (c->r[4] << 5) + 0x293u);
}

/* 0x8C08BDA0: sum Hidden Mickey / coin counts across all 13 tracks */
PORT(8c08bda0) {
    ENTER(0x8c08bda0u);
    uint32_t base = kt_ptr(c) + 659u;
    uint32_t sum = 0u;
    for (uint32_t i = 0; i <= 12u; i++) {
        if (i > 0u) SPEND(7);
        sum += *VIEW(uint8_t, base + (i << 5));
    }
    c->r[0] = sum;
}

/* 0x8C08BDE0: set minimap world bounds (x0, x1, y1, y0) */
PORT(8c08bde0) {
    ENTER(0x8c08bde0u);
    *EDIT(uint32_t, MINIMAP_X0_ADDR) = c->r[4];
    *EDIT(uint32_t, MINIMAP_X1_ADDR) = c->r[5];
    *EDIT(uint32_t, MINIMAP_Y1_ADDR) = c->r[6];
    *EDIT(uint32_t, MINIMAP_Y0_ADDR) = c->r[7];
}

/* 0x8C08BE20: project racer r4 world (x=r5, y=r6) onto 128x64 minimap coords */
PORT(8c08be20) {
    ENTER(0x8c08be20u);
    int32_t r = (int32_t)c->r[4];
    int32_t wx = (int16_t)c->r[5], wy = (int16_t)c->r[6];
    uint32_t kt = kt_ptr(c);
    if (r < 0 || r >= *VIEW(int32_t, kt + 4u)) return;
    int32_t x0 = *VIEW(int32_t, MINIMAP_X0_ADDR), x1 = *VIEW(int32_t, MINIMAP_X1_ADDR);
    int32_t y1 = *VIEW(int32_t, MINIMAP_Y1_ADDR), y0 = *VIEW(int32_t, MINIMAP_Y0_ADDR);
    int32_t mx = mrt_sdiv(c, (wx - x0) * 128, x1 - x0);
    int32_t my = 64 - mrt_sdiv(c, (wy - y0) * 64, y1 - y0);
    if (mx < 0) mx = 0;
    if (mx >= 128) mx = 127;
    if (my < 0) my = 0;
    if (my >= 64) my = 63;
    uint32_t slot = kt_ptr(c) + (uint32_t)(r * 96);
    *EDIT(int32_t, slot + 0x5Cu) = mx;
    *EDIT(int32_t, slot + 0x60u) = my;
}

/* 0x8C08BF20: emit bordered minimap dot primitive at (r4, r5) with RGB color r6 */
PORT(8c08bf20) {
    ENTER(0x8c08bf20u);
    int32_t x = (int32_t)c->r[4], y = (int32_t)c->r[5];
    uint32_t col = c->r[6];
    int is_ai = (col == MINIMAP_AI_COLOR_ADDR);
    uint32_t w = is_ai ? 6u : 10u;
    uint32_t h = is_ai ? 3u : 5u;
    int16_t px = (int16_t)(x - (int32_t)(w >> 1));
    int16_t py = (int16_t)((y - 2) - (int32_t)(h >> 1));

    uint32_t pool = *VIEW(uint32_t, gt_ptr(c) + 0x74u);
    uint32_t p1 = *VIEW(uint32_t, pool + 4u);
    *EDIT(int16_t,  p1 + 0x0Cu) = px;
    *EDIT(int16_t,  p1 + 0x0Eu) = py;
    *EDIT(int16_t,  p1 + 0x10u) = (int16_t)w;
    *EDIT(int16_t,  p1 + 0x12u) = (int16_t)h;
    *EDIT(uint8_t,  p1 + 0x08u) = *VIEW(uint8_t, col + 0u);
    *EDIT(uint8_t,  p1 + 0x09u) = *VIEW(uint8_t, col + 1u);
    *EDIT(uint8_t,  p1 + 0x0Au) = *VIEW(uint8_t, col + 2u);
    *EDIT(uint32_t, p1 + 0x00u) = 4u;
    *EDIT(uint8_t,  p1 + 0x0Bu) = 96u;
    if (*VIEW(uint32_t, DRAW_HOOK_FLAG_ADDR) != 0u) {
        c->r[4] = p1;
        CALL(DRAW_POLY_SUBMIT_FN);
    }
    uint32_t ot = *VIEW(uint32_t, OT_HEAD_PTR_ADDR);
    *EDIT(uint32_t, p1 + 4u) = *VIEW(uint32_t, ot + 4u);
    *EDIT(uint32_t, p1 + 0u) = 20u;
    *EDIT(uint32_t, ot + 4u) = p1;
    pool = *VIEW(uint32_t, gt_ptr(c) + 0x74u);
    *EDIT(uint32_t, pool + 4u) = p1 + 20u;
    *EDIT(uint32_t, pool + 0u) = *VIEW(uint32_t, pool + 0u) + 1u;

    uint32_t p2 = *VIEW(uint32_t, pool + 4u);
    *EDIT(int16_t,  p2 + 0x0Cu) = (int16_t)(px - 2);
    *EDIT(int16_t,  p2 + 0x0Eu) = (int16_t)(py - 1);
    *EDIT(int16_t,  p2 + 0x10u) = (int16_t)(w + 4u);
    *EDIT(int16_t,  p2 + 0x12u) = (int16_t)(h + 2u);
    *EDIT(uint8_t,  p2 + 0x08u) = 20u;
    *EDIT(uint8_t,  p2 + 0x09u) = 20u;
    *EDIT(uint8_t,  p2 + 0x0Au) = 20u;
    *EDIT(uint32_t, p2 + 0x00u) = 4u;
    *EDIT(uint8_t,  p2 + 0x0Bu) = 96u;
    if (*VIEW(uint32_t, DRAW_HOOK_FLAG_ADDR) != 0u) {
        c->r[4] = p2;
        CALL(DRAW_POLY_SUBMIT_FN);
    }
    ot = *VIEW(uint32_t, OT_HEAD_PTR_ADDR);
    *EDIT(uint32_t, p2 + 4u) = *VIEW(uint32_t, ot + 4u);
    *EDIT(uint32_t, p2 + 0u) = 20u;
    *EDIT(uint32_t, ot + 4u) = p2;
    pool = *VIEW(uint32_t, gt_ptr(c) + 0x74u);
    *EDIT(uint32_t, pool + 4u) = p2 + 20u;
    *EDIT(uint32_t, pool + 0u) = *VIEW(uint32_t, pool + 0u) + 1u;
}

/* 0x8C08C060: pulse player marker colors and draw all racer dots on minimap at (r4, r5) */
PORT(8c08c060) {
    ENTER(0x8c08c060u);
    int32_t ox = (int32_t)c->r[4], oy = (int32_t)c->r[5];
    static const int8_t pulse_hi[4][4] = {
        { -1, -1, 105, 0 },
        { 105, -1, -1, 0 },
        { -36, -1, -36, 0 },
        { -1, -1, -1, 0 },
    };
    int32_t nracers = *VIEW(int32_t, kt_ptr(c) + 4u);
    for (int32_t r = 0; r < nracers; r++) {
        if (r > 0) SPEND(232);
        uint32_t col = MINIMAP_AI_COLOR_ADDR;
        int32_t p = *VIEW(int32_t, kt_ptr(c)) - 1;
        int first_p = 1;
        while (p >= 0) {
            if (!first_p) SPEND(181);
            first_p = 0;
            uint32_t kt = kt_ptr(c);
            uint32_t pslot = kt + ((uint32_t)p << 4);
            if (r == *VIEW(int32_t, pslot + 8u)) {
                col = pslot + 20u;
                int8_t dir = *VIEW(int8_t, pslot + 23u);
                if (dir != 0) {
                    const int8_t *tgt = pulse_hi[p & 3];
                    for (uint32_t ch = 0; ch < 3u; ch++) {
                        int8_t cv = *VIEW(int8_t, col + ch);
                        *EDIT(int8_t, col + ch) = (cv > tgt[ch] - 8) ? (int8_t)(cv + 8) : tgt[ch];
                    }
                    if (*VIEW(int8_t, col + 0u) == tgt[0] &&
                        *VIEW(int8_t, col + 1u) == tgt[1] &&
                        *VIEW(int8_t, col + 2u) == tgt[2]) {
                        *EDIT(int8_t, col + 3u) = 0;
                    }
                } else {
                    uint32_t base_col = pslot + 16u;
                    for (uint32_t ch = 0; ch < 3u; ch++) {
                        int8_t cv = *VIEW(int8_t, col + ch);
                        int8_t bv = *VIEW(int8_t, base_col + ch);
                        *EDIT(int8_t, col + ch) = (cv > bv + 8) ? (int8_t)(cv - 8) : bv;
                    }
                    if (*VIEW(int8_t, col + 0u) == *VIEW(int8_t, base_col + 0u) &&
                        *VIEW(int8_t, col + 1u) == *VIEW(int8_t, base_col + 1u) &&
                        *VIEW(int8_t, col + 2u) == *VIEW(int8_t, base_col + 2u)) {
                        *EDIT(int8_t, col + 3u) = 1;
                    }
                }
                break;
            }
            p--;
        }
        uint32_t rslot = kt_ptr(c) + (uint32_t)(r * 96);
        int32_t px = *VIEW(int32_t, rslot + 0x5Cu) + ox;
        int32_t py = *VIEW(int32_t, rslot + 0x60u) + oy;
        if (px != ox || py != oy) {
            c->r[4] = (uint32_t)px;
            c->r[5] = (uint32_t)py;
            c->r[6] = col;
            CALL(0x8c08bf20u);
        }
    }
}

/* 0x8C08C300 / 0x8C08C340: get / toggle player rear-view / minimap toggle flag kt[p*16 + 0x0C] */
PORT(8c08c300) {
    ENTER(0x8c08c300u);
    uint32_t p = c->r[4];
    c->r[0] = (p > 3u) ? 0u : *VIEW(uint32_t, kt_ptr(c) + (p << 4) + 0x0Cu);
}
PORT(8c08c340) {
    ENTER(0x8c08c340u);
    uint32_t p = c->r[4];
    if (p > 3u) return;
    uint32_t addr = kt_ptr(c) + (p << 4) + 0x0Cu;
    if (*VIEW(uint32_t, MODE_OVERRIDE_ADDR) == 2u) {
        *EDIT(uint32_t, addr) = 0u;
    } else {
        *EDIT(uint32_t, addr) = (*VIEW(uint32_t, addr) == 0u) ? 1u : 0u;
    }
}

/* 0x8C08CC00: set light group index r4 on every racer's kart and rider instances */
PORT(8c08cc00) {
    ENTER(0x8c08cc00u);
    int16_t grp = (int16_t)c->r[4];
    for (int32_t i = 0; i < *VIEW(int32_t, kt_ptr(c) + 4u); i++) {
        if (i > 0) SPEND(22);
        c->r[4] = (uint32_t)i;
        CALL(RACER_GET_BY_IDX_FN);
        uint32_t racer = c->r[0];
        if (racer == 0u) continue;
        uint32_t inst = *VIEW(uint32_t, racer + 8u);
        if (inst == 0u) continue;
        *EDIT(int16_t, inst + 0x8Eu) = grp;
        uint32_t rider = *VIEW(uint32_t, racer + 0x15Cu);
        if (rider != 0u) *EDIT(int16_t, rider + 0x8Eu) = grp;
    }
}

/* 0x8C08CC80: draw character portrait icons across standing positions */
PORT(8c08cc80) {
    ENTER(0x8c08cc80u);
    uint32_t tbl = c->r[4];
    if (*VIEW(int16_t, tbl + 0x0Cu) != 0) return;
    uint32_t kt = kt_ptr(c);
    int32_t n = *VIEW(int32_t, kt + 4u);
    int32_t x0 = 256 - n * 30;
    FRAME(8);
    for (int32_t i = 0; i < n; i++) {
        if (i > 0) SPEND(29);
        uint32_t cid = *VIEW(uint32_t, RACER_CHAR_IDS_ADDR + ((uint32_t)i << 2));
        int16_t pos = *VIEW(int16_t, kt + 1080u + ((uint32_t)i << 1));
        *EDIT(uint32_t, c->r[15] + 0u) = 3584u;
        *EDIT(uint32_t, c->r[15] + 4u) = 0u;
        c->r[4] = *VIEW(uint32_t, tbl + (cid << 5) + 8u);
        c->r[5] = (uint32_t)(int32_t)(int16_t)((pos - 1) * 60 + x0);
        c->r[6] = 120u;
        c->r[7] = 0x1C00u;
        CALL(HUD_DRAW_ICON_FN);
    }
}

/* 0x8C08CD40: draw speedometer needle for racer r4 using widget r5 */
PORT(8c08cd40) {
    ENTER(0x8c08cd40u);
    int32_t r = (int32_t)c->r[4];
    uint32_t widget = c->r[5];
    int16_t px = (int16_t)kr_ftrc_f((float)*VIEW(int16_t, widget + 0x0Cu) + 170.0f);
    int16_t py = (int16_t)((int32_t)*VIEW(int16_t, widget + 0x0Eu) * 2 + 64);
    int32_t spd = *VIEW(int32_t, kt_ptr(c) + (uint32_t)(r * 96) + 0x74u) * 11 + 640;
    c->r[4] = (uint32_t)(int32_t)px;
    c->r[5] = (uint32_t)(int32_t)py;
    c->r[6] = (uint32_t)spd;
    CALL(HUD_DRAW_SPEED_FN);
}

/* 0x8C08CDE0..0x8C08CE80: progress / mode state queries */
PORT(8c08cde0) { ENTER(0x8c08cde0u); c->r[0] = *VIEW(uint32_t, kt_ptr(c) + 0x448u); }
PORT(8c08ce00) {
    ENTER(0x8c08ce00u);
    int32_t trk = (int32_t)c->r[4];
    c->r[0] = (trk > 12) ? 0u : (uint32_t)*VIEW(uint8_t, kt_ptr(c) + ((uint32_t)trk << 5) + 0x292u);
}
PORT(8c08ce40) { ENTER(0x8c08ce40u); c->r[0] = (*VIEW(int16_t, kt_ptr(c) + 0x436u) == 4) ? 1u : 0u; }
PORT(8c08ce80) { ENTER(0x8c08ce80u); c->r[0] = *VIEW(uint8_t, kt_ptr(c) + (c->r[4] << 5) + 0x290u); }

/* 0x8C08CEC0: test completion tier r4 across tracks (1=all beaten, 2/3=trophies, 4=coins) */
PORT(8c08cec0) {
    ENTER(0x8c08cec0u);
    uint32_t tier = c->r[4];
    int32_t need = (tier == 1u) ? 12 : 9;
    int32_t total = (tier == 1u) ? 13 : 10;
    int32_t count = 0;
    if (tier == 4u) {
        need++;
        uint32_t base = kt_ptr(c) + 659u;
        for (int32_t i = 0; i < total; i++) {
            if (i > 0) SPEND(9);
            if (*VIEW(uint8_t, base + ((uint32_t)i << 5)) > 7u) count++;
        }
    } else {
        for (int32_t i = 0; i < total; i++) {
            if (i > 0) SPEND(15);
            if (i != 6 && (uint32_t)*VIEW(uint8_t, kt_ptr(c) + ((uint32_t)i << 5) + 0x290u) >= tier) {
                count++;
            }
        }
    }
    c->r[0] = (count >= need) ? 1u : 0u;
}

/* 0x8C08CF80: compute overall Adventure completion percentage (0..100) */
PORT(8c08cf80) {
    ENTER(0x8c08cf80u);
    int32_t pct = 0;
    for (int32_t i = 0; i <= 9; i++) {
        if (i > 0) SPEND(21);
        if (i == 6) continue;
        uint8_t st = *VIEW(uint8_t, kt_ptr(c) + ((uint32_t)i << 5) + 0x290u);
        if (st != 0u) pct += 5;
        if (st > 1u)  pct += 2;
        if (st > 2u)  pct += 2;
    }
    uint32_t bonus = kt_ptr(c) + 976u;
    for (int32_t i = 10; i <= 12; i++, bonus += 32u) {
        if (i > 10) SPEND(8);
        if (*VIEW(int8_t, bonus) != 0) pct += 6;
    }
    uint32_t coins = kt_ptr(c) + 659u;
    int32_t csum = 0;
    for (int32_t i = 0; i <= 9; i++, coins += 32u) {
        if (i > 0) SPEND(7);
        csum += *VIEW(uint8_t, coins);
    }
    int32_t total = pct + (csum >> 4);
    c->r[0] = (uint32_t)(total + (total > 98 ? 1 : 0));
}

/* 0x8C08D040 / 0x8C08D060: save-block payload pointer & size (424 bytes) */
PORT(8c08d040) { ENTER(0x8c08d040u); c->r[0] = kt_ptr(c) + 652u; }
PORT(8c08d060) { ENTER(0x8c08d060u); c->r[0] = 424u; }

/* 0x8C08D080..0x8C08D180: character voice-line playback helpers */
PORT(8c08d080) {
    ENTER(0x8c08d080u);
    uint32_t inst = c->r[4], sfx = c->r[5];
    c->r[4] = sfx;
    CALL(SFX_IS_PLAYING_FN);
    if (c->r[0] == 0u) {
        FRAME(4);
        *EDIT(uint32_t, c->r[15]) = 0x1F40u;
        c->r[4] = inst + 88u;
        c->r[5] = sfx;
        c->r[6] = 0u;
        c->r[7] = 93u;
        CALL(SFX_PLAY_3D_FN);
    }
}
PORT(8c08d0e0) {
    ENTER(0x8c08d0e0u);
    uint32_t idx = c->r[4];
    uint32_t sfx = *VIEW(uint32_t, VOICE_WIN_TABLE_ADDR + (idx << 2));
    c->r[4] = sfx;
    CALL(SFX_IS_PLAYING_FN);
    if (c->r[0] == 0u) {
        c->r[4] = *VIEW(uint32_t, VOICE_WIN_TABLE_ADDR + (idx << 2));
        c->r[5] = 93u;
        c->r[6] = 64u;
        c->r[7] = 0u;
        CALL(SFX_PLAY_LOOP_FN);
    }
}
PORT(8c08d140) {
    ENTER(0x8c08d140u);
    uint32_t r = c->r[4], inst = c->r[5];
    c->r[4] = r;
    CALL(0x8c089940u);
    c->r[4] = inst;
    c->r[5] = *VIEW(uint32_t, VOICE_WIN_TABLE_ADDR + (c->r[0] << 2));
    CALL(0x8c08d080u);
}
/* 0x8C08D180: play hit voice line for racer r4 */
PORT(8c08d180) {
    ENTER(0x8c08d180u);
    uint32_t r = c->r[4], inst = c->r[5];
    c->r[4] = r;
    CALL(0x8c089940u);
    c->r[4] = inst;
    c->r[5] = *VIEW(uint32_t, VOICE_HIT_TABLE_ADDR + (c->r[0] << 2));
    CALL(0x8c08d080u);
}

/* ---- main per-frame race tracker, finish handler, and HUD/leaderboard drawers ----------------- */

#define FONT_CENTER_ALL_FN      0x8C07E060u
#define FONT_CENTER_LEFT_FN     0x8C07E0C0u
#define FONT_CENTER_RIGHT_FN    0x8C07E120u
#define GAMELOOP_GOTO_LEVEL_FN  0x8C084D20u
#define HUD_DRAW_MODEL_FN       0x8C085BC0u
#define RACE_ACTIVE_FN          0x8C0A0140u
#define RACER_SET_STATE_FN      0x8C0A0F80u
#define AI_WRONG_WAY_CNT_FN     0x8C0A5200u
#define RACER_GET_PLACE_FN      0x8C0A9FE0u
#define MUSIC_PLAY_TRACK_FN     0x8C0D41A0u

#define STR_WINNER_AREA         0x8C118114u
#define STR_WINNER_UNIT         0x8C11811Cu
#define FMT_NTH_STR             0x8C118124u
#define FMT_LAP_FRAC_STR        0x8C11812Cu
#define FMT_SCORE_STR           0x8C11815Cu
#define PREV_AREA_PTR_ADDR      0x8C13CE8Cu
#define PREV_UNIT_PTR_ADDR      0x8C13CE90u
#define PLACE_MODEL_OBJ_ADDR    0x8C13D2F8u
#define PREV_COINS_SAVED_ADDR   0x8C1969FCu

/* 0x8C089C20: per-frame update for racer r4 (minimap, finish triggers, lap stats, post-race exit) */
PORT(8c089c20) {
    ENTER(0x8c089c20u);
    uint32_t racer = c->r[4];
    uint32_t trk_base = kt_ptr(c) + 652u;
    uint32_t rinst = *VIEW(uint32_t, racer + 8u);
    c->r[4] = *VIEW(uint32_t, racer);
    c->r[5] = (uint32_t)(int32_t)*VIEW(int16_t, rinst + 0x58u);
    c->r[6] = (uint32_t)(int32_t)*VIEW(int16_t, rinst + 0x5Au);
    CALL(0x8c08be20u);

    CALL(RACE_ACTIVE_FN);
    if (c->r[0] == 0u) return;

    uint32_t ridx = *VIEW(uint32_t, racer);
    if (*VIEW(int16_t, trk_base + 0x1ACu + (ridx << 1)) == 0) {
        uint32_t lv = (uint16_t)*VIEW(int16_t, gt_ptr(c) + 0x18100u);
        if ((uint16_t)(lv - 10u) <= 2u) {
            uint32_t coins = *VIEW(uint32_t, kt_ptr(c) + ridx * 96u + 0x68u);
            CALL(0x8c089640u);
            int32_t nplayers = (int32_t)c->r[0];
            c->r[4] = (uint16_t)*VIEW(int16_t, gt_ptr(c) + 0x18100u);
            CALL(0x8c08bd60u);
            *EDIT(uint32_t, PREV_COINS_SAVED_ADDR) = c->r[0];
            int finish = 0;
            if (nplayers == 1 && (*VIEW(uint32_t, gt_ptr(c) + 0x17DCCu) > 0x383Fu || coins == 30u)) finish = 1;
            if (nplayers > 1 && coins == 30u) finish = 1;
            if (finish) {
                c->r[4] = racer;
                c->r[5] = (coins == 30u && nplayers == 1) ? 1u : 0u;
                CALL(0x8c089fe0u);
            }
        } else {
            CALL(0x8c08cde0u);
            if (c->r[0] != 0u) {
                if (*VIEW(uint32_t, gt_ptr(c) + 0x17DCCu) > 0x2A2Fu) {
                    c->r[4] = racer;
                    c->r[5] = 0u;
                    CALL(0x8c089fe0u);
                    *EDIT(int16_t, trk_base + 0x1ACu) = 4;
                }
            } else if (*VIEW(int32_t, racer + 0xD4u) == (int32_t)*VIEW(int16_t, trk_base + 0x1A8u)) {
                c->r[4] = racer;
                c->r[5] = 1u;
                CALL(0x8c089fe0u);
            }
        }
    }

    if (*VIEW(int32_t, racer + 0x0Cu) >= 0 && *VIEW(int16_t, trk_base + 0x1ACu + (ridx << 1)) == 0) {
        CALL(0x8c08cde0u);
        if (c->r[0] == 0u && (uint16_t)(*VIEW(int16_t, gt_ptr(c) + 0x18100u) - 10) > 2u) {
            uint32_t id = *VIEW(uint32_t, racer);
            c->r[4] = racer;
            CALL(AI_WRONG_WAY_CNT_FN);
            c->r[4] = id;
            c->r[5] = ((int32_t)c->r[0] > 4) ? 1u : 0u;
            CALL(0x8c08aa00u);
        }
        int32_t lap = *VIEW(int32_t, racer + 0xD4u);
        uint32_t race_ticks = *VIEW(uint32_t, gt_ptr(c) + 0x17DCCu);
        uint32_t lap_start = *VIEW(uint32_t, racer + 0xE8u);
        uint32_t t0 = (lap == 0) ? (race_ticks - lap_start) : *VIEW(uint32_t, racer + 0xF0u);
        uint32_t t1 = (lap == 1) ? (race_ticks - lap_start) : *VIEW(uint32_t, racer + 0xF4u);
        uint32_t t2 = (lap == 2) ? (race_ticks - lap_start) : *VIEW(uint32_t, racer + 0xF8u);
        int32_t best_lap = *VIEW(int32_t, racer + 0xECu);
        uint32_t best_arg = (best_lap <= 0x7FFFFFFE) ? (uint32_t)best_lap : 0u;
        int32_t spd = *VIEW(int32_t, racer + 0x64u);
        FRAME(16);
        *EDIT(uint32_t, c->r[15] + 0u) = t0;
        *EDIT(uint32_t, c->r[15] + 4u) = t1;
        *EDIT(uint32_t, c->r[15] + 8u) = t2;
        *EDIT(uint32_t, c->r[15] + 12u) = best_arg;
        c->r[4] = *VIEW(uint32_t, racer);
        c->r[5] = (spd > 5) ? (uint32_t)spd : 0u;
        c->r[6] = *VIEW(uint32_t, racer + 0xDCu);
        c->r[7] = (uint32_t)lap;
        CALL(0x8c08a960u);
    }

    uint32_t gt = gt_ptr(c);
    uint32_t wait = *VIEW(uint32_t, gt + 0x18140u);
    if (wait != 0u) *EDIT(uint32_t, gt + 0x18140u) = wait - 1u;

    CALL(0x8c08ce40u);
    if (c->r[0] == 0u) return;
    int32_t pad = *VIEW(int32_t, racer + 4u);
    if (pad < 0) return;
    gt = gt_ptr(c);
    if (*VIEW(uint32_t, gt + 0x18140u) != 0u) return;

    uint32_t btn = *VIEW(uint32_t, gt + (uint32_t)(pad * 20) + 0x17DE4u);
    if (*VIEW(int8_t, gt + (uint32_t)pad + 0x17DDCu) != 0) {
        if ((btn & 512u) != 0u) btn |= 32u;
        if ((btn & 256u) != 0u) btn |= 128u;
    }
    if ((btn & 128u) == 0u) return;

    uint32_t mode = *VIEW(uint32_t, MODE_OVERRIDE_ADDR);
    int go_winner = 0;
    if (mode == 1u) {
        if (*VIEW(int16_t, trk_base + 0x1ACu + ((uint32_t)pad << 1)) <= 3 ||
            *VIEW(uint32_t, gt + 0x18130u) != 0u ||
            (*VIEW(int32_t, PREV_COINS_SAVED_ADDR) <= 7 &&
             *VIEW(int32_t, kt_ptr(c) + *VIEW(uint32_t, racer) * 96u + 0x70u) > 7)) {
            go_winner = 1;
        }
    }
    if (!go_winner && mode == 3u && *VIEW(uint32_t, gt + 0x18130u) != 0u) go_winner = 1;
    if (go_winner) {
        c->r[4] = STR_WINNER_AREA;
        c->r[5] = STR_WINNER_UNIT;
        c->r[6] = gt_ptr(c);
        CALL(GAMELOOP_GOTO_LEVEL_FN);
    } else {
        c->r[4] = *VIEW(uint32_t, PREV_AREA_PTR_ADDR);
        c->r[5] = *VIEW(uint32_t, PREV_UNIT_PTR_ADDR);
        c->r[6] = gt_ptr(c);
        CALL(GAMELOOP_GOTO_LEVEL_FN);
    }
}

/* 0x8C089FE0: finalize race standings, save records, unlock tracks, and play win/lose fanfare */
PORT(8c089fe0) {
    ENTER(0x8c089fe0u);
    uint32_t racer = c->r[4], record_flag = c->r[5];
    uint32_t trk_base = kt_ptr(c) + 652u;
    if (*VIEW(int32_t, racer + 4u) >= 0) {
        int32_t nracers = *VIEW(int32_t, kt_ptr(c) + 4u);
        for (int32_t i = 0; i < nracers; i++) {
            if (i > 0) SPEND(204);
            uint32_t rslot = kt_ptr(c) + (uint32_t)(i * 96) + 72u;
            c->r[4] = (uint32_t)i;
            CALL(RACER_GET_BY_IDX_FN);
            uint32_t robj = c->r[0];
            if (robj == 0u) continue;
            c->r[4] = rslot + 65u; c->r[5] = *VIEW(uint32_t, robj + 0xECu); CALL(0x8c08a8c0u);
            c->r[4] = rslot + 62u; c->r[5] = *VIEW(uint32_t, robj + 0xF8u); CALL(0x8c08a8c0u);

            int32_t mins = 0, secs = 0, tenths = 0;
            for (int32_t l = 0; l < 3; l++) {
                if (l > 0) SPEND(13);
                mins   += *VIEW(int8_t, rslot + 56u + (uint32_t)(l * 3));
                secs   += *VIEW(int8_t, rslot + 57u + (uint32_t)(l * 3));
                tenths += *VIEW(int8_t, rslot + 58u + (uint32_t)(l * 3));
            }
            int32_t carry_s = ((int32_t)(((int64_t)tenths * (int64_t)0x66666667) >> 32) >> 2) - (tenths < 0 ? -1 : 0);
            tenths -= carry_s * 10;
            int32_t s_tot = secs + carry_s;
            int32_t carry_m = (((int32_t)(((int64_t)s_tot * (int64_t)(int32_t)0x88888889u) >> 32) + s_tot) >> 5) - (s_tot < 0 ? -1 : 0);
            secs = s_tot - carry_m * 60;
            mins += carry_m;
            if (mins > 99) mins = 99;
            *EDIT(uint8_t, rslot + 84u) = (uint8_t)mins;
            *EDIT(uint8_t, rslot + 85u) = (uint8_t)secs;
            *EDIT(uint8_t, rslot + 86u) = (uint8_t)tenths;

            uint32_t lv = (uint16_t)*VIEW(int16_t, gt_ptr(c) + 0x18100u);
            int16_t place;
            if ((uint16_t)(lv - 10u) > 2u) {
                c->r[4] = robj;
                CALL(RACER_GET_PLACE_FN);
                place = (int16_t)c->r[0];
            } else {
                place = (int16_t)*VIEW(uint32_t, robj + 0xDCu);
            }
            *EDIT(int16_t, trk_base + 0x1ACu + ((uint32_t)i << 1)) = place;
            uint32_t lv_rec = trk_base + ((uint32_t)(uint16_t)*VIEW(int16_t, gt_ptr(c) + 0x18100u) << 5);
            if (*VIEW(int32_t, rslot + 0x28u) > (int32_t)*VIEW(uint8_t, lv_rec + 7u)) {
                *EDIT(uint8_t, lv_rec + 7u) = (uint8_t)*VIEW(int32_t, rslot + 0x28u);
            }
            if ((uint16_t)(*VIEW(int16_t, gt_ptr(c) + 0x18100u) - 10) <= 2u) {
                *EDIT(int16_t, trk_base + 0x1ACu + ((uint32_t)i << 1)) = (*VIEW(uint32_t, rslot + 0x20u) == 30u) ? 1 : 4;
            }
        }

        uint32_t mode = *VIEW(uint32_t, MODE_OVERRIDE_ADDR);
        if (mode == 1u || mode == 3u) {
            *EDIT(uint32_t, gt_ptr(c) + 0x18130u) = 0u;
            if (record_flag != 0u) {
                c->r[4] = kt_ptr(c) + 72u;
                c->r[5] = 0u;
                CALL(0x8c088ce0u);
                uint32_t rec = c->r[0];
                uint32_t gt = gt_ptr(c);
                *EDIT(uint32_t, gt + 0x18130u) = rec;
                if ((uint16_t)(*VIEW(int16_t, gt + 0x18100u) - 10) <= 2u) {
                    *EDIT(uint32_t, gt + 0x18130u) = rec & ~2u;
                }
            }
        } else if (mode == 2u) {
            int32_t n = *VIEW(int32_t, kt_ptr(c) + 4u);
            for (int32_t i = 0; i < n; i++) {
                if (i > 0) SPEND(24);
                if ((uint32_t)i == *VIEW(uint32_t, racer)) continue;
                c->r[4] = (uint32_t)i;
                CALL(RACER_GET_BY_IDX_FN);
                uint32_t robj = c->r[0];
                if (robj != 0u && *VIEW(int32_t, robj + 4u) >= 0) {
                    c->r[4] = robj;
                    c->r[5] = *VIEW(uint32_t, robj + 8u);
                    c->r[6] = 8u;
                    CALL(RACER_SET_STATE_FN);
                }
            }
        }

        *EDIT(int16_t, trk_base + 0x1AAu) = 4;
        CALL(0x8c097ae0u);
        CALL(0x8c0978a0u);
        *EDIT(uint32_t, gt_ptr(c) + 0x18140u) = 90u;

        uint32_t kt_mode = *VIEW(uint32_t, kt_ptr(c) + 0x288u);
        if (kt_mode == 1u) {
            uint32_t lv_off = (uint16_t)(*VIEW(int16_t, gt_ptr(c) + 0x18100u) - 10);
            int won = 0;
            if (lv_off <= 2u) {
                if (*VIEW(uint32_t, kt_ptr(c) + *VIEW(uint32_t, racer) * 96u + 0x68u) == 30u) won = 1;
            } else {
                c->r[4] = racer;
                CALL(RACER_GET_PLACE_FN);
                if (c->r[0] == 1u) {
                    CALL(0x8c08cde0u);
                    if (c->r[0] == 0u) won = 1;
                }
                if (!won) {
                    CALL(0x8c08cde0u);
                    if (c->r[0] != 0u && *VIEW(uint32_t, kt_ptr(c) + *VIEW(uint32_t, racer) * 96u + 0x6Cu) == 8u) won = 1;
                }
            }
            if (won) {
                uint32_t lv = (uint16_t)*VIEW(int16_t, gt_ptr(c) + 0x18100u);
                *EDIT(uint8_t, trk_base + (lv << 5) + 4u) = (uint8_t)(*VIEW(uint8_t, trk_base + (lv << 5) + 4u) + 1u);
                CALL(0x8c08a820u);
                lv = (uint16_t)*VIEW(int16_t, gt_ptr(c) + 0x18100u);
                if (lv <= 12u) {
                    uint8_t wins = *VIEW(uint8_t, kt_ptr(c) + (lv << 5) + 0x291u);
                    c->r[4] = lv;
                    CALL(0x8c08ce00u);
                    if ((uint32_t)wins == *VIEW(uint32_t, CUP_COUNTS_ADDR + (c->r[0] << 2)) - 1u) {
                        uint32_t lv2 = (uint16_t)*VIEW(int16_t, gt_ptr(c) + 0x18100u);
                        uint8_t cup = (uint8_t)(*VIEW(uint8_t, trk_base + (lv2 << 5) + 6u) + 1u);
                        if (cup > 3u) cup = 3u;
                        *EDIT(uint8_t, trk_base + (lv2 << 5) + 6u) = cup;
                    }
                }
                uint32_t lv3 = (uint16_t)*VIEW(int16_t, gt_ptr(c) + 0x18100u);
                *EDIT(uint8_t, trk_base + (lv3 << 5) + 5u) = (uint8_t)(*VIEW(uint8_t, trk_base + (lv3 << 5) + 5u) + 1u);
                c->r[4] = 6u;
                CALL(MUSIC_PLAY_TRACK_FN);
                c->r[4] = *VIEW(uint32_t, racer);
                c->r[5] = *VIEW(uint32_t, racer + 8u);
                CALL(0x8c08d140u);
            } else {
                uint32_t lv = (uint16_t)*VIEW(int16_t, gt_ptr(c) + 0x18100u);
                *EDIT(uint8_t, trk_base + (lv << 5) + 5u) = 0u;
                c->r[4] = 7u;
                CALL(MUSIC_PLAY_TRACK_FN);
                c->r[4] = *VIEW(uint32_t, racer);
                c->r[5] = *VIEW(uint32_t, racer + 8u);
                CALL(0x8c08d180u);
            }
        } else if (kt_mode >= 4u) {
            CALL(GAMEPAD_CLEAR_FN);
        }
    }

    if (*VIEW(int32_t, racer + 4u) >= 0) {
        c->r[4] = racer;
        c->r[5] = *VIEW(uint32_t, racer + 8u);
        c->r[6] = 2u;
        CALL(RACER_SET_STATE_FN);
    }
}

/* 0x8C08AAC0: draw multiplayer split-screen position, lap, wrong-way, and finish banners */
PORT(8c08aac0) {
    ENTER(0x8c08aac0u);
    int32_t r = (int32_t)c->r[4], x = (int32_t)c->r[5], y = (int32_t)c->r[6], kern = (int32_t)c->r[7];
    int32_t ww_yoff = (r > 1) ? -14 : 46;
    int32_t fl_yoff = (r > 1) ? -22 : 32;
    int32_t xoff = (r & 1) ? 4 : 16;
    int odd = (r & 1);
    if (r < 0 || r >= *VIEW(int32_t, kt_ptr(c) + 4u) || *VIEW(int16_t, gt_ptr(c) + 0x18108u) == 1) return;

    FRAME(16);
    c->r[4] = (uint32_t)r;
    CALL(RACER_GET_BY_IDX_FN);
    uint32_t robj = c->r[0];
    uint32_t rslot = kt_ptr(c) + (uint32_t)(r * 96) + 72u;

    if (*VIEW(int16_t, gt_ptr(c) + 0x18104u) != 6) {
        int32_t place;
        if ((uint16_t)(*VIEW(int16_t, gt_ptr(c) + 0x18100u) - 10) <= 2u) {
            place = *VIEW(int32_t, robj + 0xDCu);
        } else if (*VIEW(uint32_t, MODE_OVERRIDE_ADDR) == 2u) {
            c->r[4] = robj;
            CALL(RACER_GET_PLACE_FN);
            place = (int32_t)c->r[0];
        } else {
            place = *VIEW(int32_t, kt_ptr(c) + (uint32_t)(r * 96) + 0xA4u);
        }

        *EDIT(int16_t, FONT_KERN_ADDR) = (int16_t)kern;
        c->r[4] = 95u;
        CALL(FONT_SET_SCALE_FN);
        c->r[4] = (uint32_t)(int32_t)(int16_t)(x + xoff);
        c->r[5] = (uint32_t)(int32_t)(int16_t)y;
        CALL(FONT_SET_POS_FN);
        if ((uint32_t)(place - 1) <= 5u) {
            c->r[4] = (uint32_t)(117 + place);
            CALL(TEXT_GET_STRING_FN);
            *EDIT(uint32_t, c->r[15]) = c->r[0];
            CALL(FONT_PRINT_FN);
        } else {
            *EDIT(uint32_t, c->r[15] + 0u) = FMT_NTH_STR;
            *EDIT(int32_t,  c->r[15] + 4u) = place;
            CALL(FONT_PRINT_FN);
        }

        if (*VIEW(uint32_t, kt_ptr(c) + (uint32_t)(r * 96) + 0x8Cu) != 0u &&
            (*VIEW(uint32_t, gt_ptr(c) + 0x17DC4u) & 8u) != 0u) {
            *EDIT(int16_t, FONT_KERN_ADDR) = 0;
            c->r[4] = 95u; CALL(FONT_SET_SCALE_FN);
            c->r[4] = 102u; CALL(TEXT_GET_STRING_FN);
            c->r[4] = c->r[0]; c->r[5] = (uint32_t)(y + ww_yoff);
            CALL(odd ? FONT_CENTER_RIGHT_FN : FONT_CENTER_LEFT_FN);
            c->r[4] = 100u; CALL(FONT_SET_SCALE_FN);
        }
        if (*VIEW(uint32_t, kt_ptr(c) + (uint32_t)(r * 96) + 0x90u) != 0u &&
            (*VIEW(uint32_t, gt_ptr(c) + 0x17DC4u) & 8u) != 0u) {
            *EDIT(int16_t, FONT_KERN_ADDR) = 0;
            c->r[4] = 95u; CALL(FONT_SET_SCALE_FN);
            c->r[4] = 117u; CALL(TEXT_GET_STRING_FN);
            c->r[4] = c->r[0]; c->r[5] = (uint32_t)(y + fl_yoff);
            CALL(odd ? FONT_CENTER_RIGHT_FN : FONT_CENTER_LEFT_FN);
            c->r[4] = 99u; CALL(FONT_SET_SCALE_FN);
            uint32_t addr = kt_ptr(c) + (uint32_t)(r * 96) + 0x90u;
            *EDIT(uint32_t, addr) = *VIEW(uint32_t, addr) - 1u;
        }

        CALL(0x8c08ce40u);
        if (c->r[0] != 0u) {
            uint32_t mode = *VIEW(uint32_t, MODE_OVERRIDE_ADDR);
            int show_win = 0;
            if ((mode - 2u <= 1u) || (uint16_t)(*VIEW(int16_t, gt_ptr(c) + 0x18100u) - 10) <= 2u) {
                c->r[4] = (uint32_t)r; CALL(0x8c089740u);
                if (c->r[0] == 1u) show_win = 1;
            }
            if (!show_win) {
                CALL(0x8c08cde0u);
                if (c->r[0] != 0u && *VIEW(uint32_t, rslot + 0x24u) == 8u) show_win = 1;
            }
            if (show_win) {
                c->r[4] = 95u; CALL(FONT_SET_SCALE_FN);
                int tie = 0;
                if (*VIEW(uint32_t, MODE_OVERRIDE_ADDR) == 2u &&
                    (uint16_t)(*VIEW(int16_t, gt_ptr(c) + 0x18100u) - 10) <= 2u) {
                    c->r[4] = 0u; CALL(0x8c089740u); uint32_t p0 = c->r[0];
                    c->r[4] = 1u; CALL(0x8c089740u);
                    if (p0 == c->r[0]) tie = 1;
                }
                if (tie) {
                    c->r[4] = 10u; CALL(TEXT_GET_STRING_FN);
                    c->r[4] = c->r[0]; c->r[5] = (uint32_t)(r > 1 ? (y - 24) : y);
                    CALL(odd ? FONT_CENTER_RIGHT_FN : FONT_CENTER_LEFT_FN);
                } else {
                    c->r[4] = (uint32_t)r; CALL(0x8c089740u);
                    if (c->r[0] == 1u) {
                        c->r[4] = 9u; CALL(TEXT_GET_STRING_FN);
                        c->r[4] = c->r[0]; c->r[5] = (uint32_t)(r > 1 ? (y - 24) : y);
                        CALL(odd ? FONT_CENTER_RIGHT_FN : FONT_CENTER_LEFT_FN);
                    }
                }
                c->r[4] = 98u; CALL(FONT_SET_SCALE_FN);
            } else {
                int show_lose = 0;
                uint32_t m2 = *VIEW(uint32_t, MODE_OVERRIDE_ADDR);
                if ((m2 == 3u || m2 == 1u) && (uint16_t)(*VIEW(int16_t, gt_ptr(c) + 0x18100u) - 10) <= 2u) {
                    show_lose = 1;
                } else {
                    CALL(0x8c08cde0u);
                    if (c->r[0] != 0u) show_lose = 1;
                }
                if (show_lose) {
                    c->r[4] = (uint32_t)r; CALL(0x8c089740u);
                    if (c->r[0] != 1u) {
                        c->r[4] = 95u; CALL(FONT_SET_SCALE_FN);
                        c->r[4] = 11u; CALL(TEXT_GET_STRING_FN);
                        c->r[4] = c->r[0]; c->r[5] = (uint32_t)(y - 20);
                        CALL(FONT_CENTER_ALL_FN);
                        c->r[4] = 98u; CALL(FONT_SET_SCALE_FN);
                    }
                }
            }
        }
    }

    if ((uint16_t)(*VIEW(int16_t, gt_ptr(c) + 0x18100u) - 10) > 2u &&
        *VIEW(int16_t, gt_ptr(c) + 0x18104u) != 6) {
        *EDIT(int16_t, FONT_KERN_ADDR) = (int16_t)(kern - 2);
        int16_t lx = (int16_t)(x + xoff);
        c->r[4] = (uint32_t)(int32_t)lx; c->r[5] = (uint32_t)(int32_t)(int16_t)(y + 12);
        CALL(FONT_SET_POS_FN);
        c->r[4] = 95u; CALL(FONT_SET_SCALE_FN);
        c->r[4] = 2u; CALL(TEXT_GET_STRING_FN);
        *EDIT(uint32_t, c->r[15]) = c->r[0];
        CALL(FONT_PRINT_FN);
        c->r[4] = 99u; CALL(FONT_SET_SCALE_FN);
        c->r[4] = (uint32_t)(int32_t)lx; c->r[5] = (uint32_t)(int32_t)(int16_t)(y + 24);
        CALL(FONT_SET_POS_FN);
        *EDIT(uint32_t, c->r[15] + 0u) = FMT_LAP_FRAC_STR;
        *EDIT(int32_t,  c->r[15] + 4u) = *VIEW(int32_t, rslot + 0x34u) + 1;
        CALL(FONT_PRINT_FN);
    }
    *EDIT(int16_t, FONT_KERN_ADDR) = 0;
}

/* 0x8C08B120: draw single-player 3D position badge, lap, wrong-way, final lap, and finish banners */
PORT(8c08b120) {
    ENTER(0x8c08b120u);
    int32_t r = (int32_t)c->r[4], x = (int32_t)c->r[5], y = (int32_t)c->r[6];
    uint32_t show_lap = c->r[7];
    uint32_t scale = *VIEW(uint32_t, c->r[15]);
    if (r < 0 || r >= *VIEW(int32_t, kt_ptr(c) + 4u)) {
        *EDIT(int16_t, FONT_KERN_ADDR) = 0;
        return;
    }

    FRAME(68);
    c->r[4] = (uint32_t)r;
    CALL(RACER_GET_BY_IDX_FN);
    uint32_t robj = c->r[0];
    uint32_t rslot = kt_ptr(c) + (uint32_t)(r * 96) + 72u;

    int32_t place;
    if ((uint16_t)(*VIEW(int16_t, gt_ptr(c) + 0x18100u) - 10) <= 2u) {
        place = *VIEW(int32_t, robj + 0xDCu);
    } else if (*VIEW(uint32_t, MODE_OVERRIDE_ADDR) == 2u) {
        c->r[4] = robj;
        CALL(RACER_GET_PLACE_FN);
        place = (int32_t)c->r[0];
    } else {
        place = *VIEW(int32_t, kt_ptr(c) + (uint32_t)(r * 96) + 0xA4u);
    }

    if (*VIEW(uint32_t, MODE_OVERRIDE_ADDR) == 2u) {
        if ((uint32_t)place <= 7u && (uint16_t)(*VIEW(int16_t, gt_ptr(c) + 0x18100u) - 10) > 2u) {
            CALL(0x8c08ce40u);
            if (c->r[0] == 0u) {
                c->r[4] = (uint32_t)(int32_t)(int16_t)(x + 30);
                c->r[5] = (uint32_t)(int32_t)(int16_t)(y - 34);
                CALL(FONT_SET_POS_FN);
                if ((uint32_t)(place - 1) <= 5u) {
                    c->r[4] = (uint32_t)(117 + place);
                    CALL(TEXT_GET_STRING_FN);
                    *EDIT(uint32_t, c->r[15]) = c->r[0];
                    CALL(FONT_PRINT_FN);
                } else {
                    *EDIT(uint32_t, c->r[15] + 0u) = FMT_NTH_STR;
                    *EDIT(int32_t,  c->r[15] + 4u) = place;
                    CALL(FONT_PRINT_FN);
                }
            }
        }
    } else {
        CALL(0x8c08cde0u);
        if (c->r[0] != 0u) {
            CALL(0x8c08ce40u);
            place = (c->r[0] != 0u) ? -1 : *VIEW(int32_t, rslot + 0x24u);
        } else if ((uint16_t)(*VIEW(int16_t, gt_ptr(c) + 0x18100u) - 10) <= 2u ||
                   *VIEW(uint32_t, MODE_OVERRIDE_ADDR) == 3u) {
            place = -1;
        }
        int32_t midx = place - 1;
        uint32_t pobj = *VIEW(uint32_t, PLACE_MODEL_OBJ_ADDR);
        if ((uint32_t)midx <= 7u && pobj != 0u) {
            if (*VIEW(uint32_t, MODE_OVERRIDE_ADDR) != 2u) {
                CALL(0x8c08ce40u);
                if (c->r[0] != 0u) x += 60;
            }
            *EDIT(uint32_t, gt_ptr(c) + 0x14u) = 1u;
            *EDIT(uint32_t, c->r[15] + 0u) = scale + scale;
            *EDIT(uint32_t, c->r[15] + 4u) = 0u;
            *EDIT(uint32_t, c->r[15] + 8u) = 0u;
            *EDIT(uint32_t, c->r[15] + 12u) = 0u;
            uint32_t model = *VIEW(uint32_t, *VIEW(uint32_t, *VIEW(uint32_t, PLACE_MODEL_OBJ_ADDR) + 0x10u) + ((uint32_t)midx << 2));
            c->r[4] = (uint32_t)(int32_t)(int16_t)kr_ftrc_f((float)x + 36.25f);
            c->r[5] = (uint32_t)(int32_t)(int16_t)(y * 2 + 38);
            c->r[6] = model;
            c->r[7] = scale;
            CALL(HUD_DRAW_MODEL_FN);
            *EDIT(uint32_t, gt_ptr(c) + 0x14u) = 0u;

            CALL(0x8c08cde0u);
            if (c->r[0] == 0u) {
                int show_suf = 1;
                if ((uint16_t)(*VIEW(int16_t, gt_ptr(c) + 0x18100u) - 10) <= 2u) {
                    CALL(0x8c08ce40u);
                    if (c->r[0] == 0u) show_suf = 0;
                }
                if (show_suf && midx >= 0) {
                    c->r[4] = (uint32_t)(int32_t)(int16_t)(x + 50);
                    c->r[5] = (uint32_t)(int32_t)(int16_t)y;
                    CALL(FONT_SET_POS_FN);
                    int32_t p = midx + 1;
                    uint32_t tid = (p == 1) ? 124u : (p == 2 ? 125u : (p == 3 ? 126u : 127u));
                    c->r[4] = tid; CALL(TEXT_GET_STRING_FN);
                    *EDIT(uint32_t, c->r[15]) = c->r[0];
                    CALL(FONT_PRINT_FN);
                }
            }
        }
    }

    if (show_lap != 0u && *VIEW(int16_t, gt_ptr(c) + 0x18108u) != 1 &&
        (uint16_t)(*VIEW(int16_t, gt_ptr(c) + 0x18100u) - 10) > 2u) {
        CALL(0x8c08cde0u);
        uint32_t demo = c->r[0];
        if (demo == 0u && !(*VIEW(uint32_t, MODE_OVERRIDE_ADDR) == 2u && *VIEW(int16_t, gt_ptr(c) + 0x18104u) == 6)) {
            c->r[4] = (uint32_t)(int32_t)(int16_t)(x + 108);
            c->r[5] = (uint32_t)(int32_t)(int16_t)(y - 34);
            CALL(FONT_SET_POS_FN);
            *EDIT(int16_t, FONT_KERN_ADDR) = -2;
            c->r[4] = 95u; CALL(FONT_SET_SCALE_FN);
            c->r[4] = 2u; CALL(TEXT_GET_STRING_FN);
            *EDIT(uint32_t, c->r[15]) = c->r[0];
            CALL(FONT_PRINT_FN);
            c->r[4] = 99u; CALL(FONT_SET_SCALE_FN);
            c->r[4] = (uint32_t)(int32_t)(int16_t)(x + 108);
            c->r[5] = (uint32_t)(int32_t)(int16_t)(y - 16);
            CALL(FONT_SET_POS_FN);
            *EDIT(int16_t, FONT_KERN_ADDR) = (int16_t)demo;
            *EDIT(uint32_t, c->r[15] + 0u) = FMT_LAP_FRAC_STR;
            *EDIT(int32_t,  c->r[15] + 4u) = *VIEW(int32_t, rslot + 0x34u) + 1;
            CALL(FONT_PRINT_FN);
        }
    }

    if (*VIEW(int16_t, gt_ptr(c) + 0x18104u) != 6) {
        if (*VIEW(uint32_t, kt_ptr(c) + (uint32_t)(r * 96) + 0x8Cu) != 0u &&
            (*VIEW(uint32_t, gt_ptr(c) + 0x17DC4u) & 8u) != 0u) {
            *EDIT(int16_t, FONT_KERN_ADDR) = 0;
            c->r[4] = 95u; CALL(FONT_SET_SCALE_FN);
            c->r[4] = 102u; CALL(TEXT_GET_STRING_FN);
            c->r[4] = c->r[0]; c->r[5] = (uint32_t)(y + 10);
            CALL(FONT_CENTER_ALL_FN);
            c->r[4] = 100u; CALL(FONT_SET_SCALE_FN);
        }
        if (*VIEW(uint32_t, kt_ptr(c) + (uint32_t)(r * 96) + 0x90u) != 0u) {
            CALL(0x8c08cde0u);
            if (c->r[0] == 0u && (*VIEW(uint32_t, gt_ptr(c) + 0x17DC4u) & 8u) != 0u) {
                *EDIT(int16_t, FONT_KERN_ADDR) = 0;
                c->r[4] = 95u; CALL(FONT_SET_SCALE_FN);
                c->r[4] = 117u; CALL(TEXT_GET_STRING_FN);
                c->r[4] = c->r[0]; c->r[5] = (uint32_t)(y + 30);
                CALL(FONT_CENTER_ALL_FN);
                c->r[4] = 99u; CALL(FONT_SET_SCALE_FN);
                uint32_t addr = kt_ptr(c) + (uint32_t)(r * 96) + 0x90u;
                *EDIT(uint32_t, addr) = *VIEW(uint32_t, addr) - 1u;
            }
        }
        CALL(0x8c08ce40u);
        if (c->r[0] != 0u) {
            uint32_t mode = *VIEW(uint32_t, MODE_OVERRIDE_ADDR);
            int show_win = 0;
            if ((mode - 2u <= 1u) || (uint16_t)(*VIEW(int16_t, gt_ptr(c) + 0x18100u) - 10) <= 2u) {
                c->r[4] = (uint32_t)r; CALL(0x8c089740u);
                if (c->r[0] == 1u) show_win = 1;
            }
            if (!show_win) {
                CALL(0x8c08cde0u);
                if (c->r[0] != 0u && *VIEW(uint32_t, rslot + 0x24u) == 8u) show_win = 1;
            }
            if (show_win) {
                c->r[4] = 95u; CALL(FONT_SET_SCALE_FN);
                int tie = 0;
                if (*VIEW(uint32_t, MODE_OVERRIDE_ADDR) == 2u &&
                    (uint16_t)(*VIEW(int16_t, gt_ptr(c) + 0x18100u) - 10) <= 2u) {
                    c->r[4] = 0u; CALL(0x8c089740u); uint32_t p0 = c->r[0];
                    c->r[4] = 1u; CALL(0x8c089740u);
                    if (p0 == c->r[0]) tie = 1;
                }
                if (tie) {
                    c->r[4] = 10u; CALL(TEXT_GET_STRING_FN);
                    c->r[4] = c->r[0]; c->r[5] = (uint32_t)(y - 24);
                    CALL(FONT_CENTER_ALL_FN);
                } else {
                    c->r[4] = (uint32_t)r; CALL(0x8c089740u);
                    if (c->r[0] == 1u) {
                        c->r[4] = 9u; CALL(TEXT_GET_STRING_FN);
                        c->r[4] = c->r[0]; c->r[5] = (uint32_t)(y - 24);
                        CALL(FONT_CENTER_ALL_FN);
                    }
                }
                c->r[4] = 98u; CALL(FONT_SET_SCALE_FN);
            } else {
                int show_lose = 0;
                uint32_t m2 = *VIEW(uint32_t, MODE_OVERRIDE_ADDR);
                if ((m2 == 3u || m2 == 1u) && (uint16_t)(*VIEW(int16_t, gt_ptr(c) + 0x18100u) - 10) <= 2u) {
                    show_lose = 1;
                } else {
                    CALL(0x8c08cde0u);
                    if (c->r[0] != 0u) show_lose = 1;
                }
                if (show_lose) {
                    c->r[4] = (uint32_t)r; CALL(0x8c089740u);
                    if (c->r[0] != 1u) {
                        c->r[4] = 95u; CALL(FONT_SET_SCALE_FN);
                        c->r[4] = 11u; CALL(TEXT_GET_STRING_FN);
                        c->r[4] = c->r[0]; c->r[5] = (uint32_t)(y - 20);
                        CALL(FONT_CENTER_ALL_FN);
                        c->r[4] = 98u; CALL(FONT_SET_SCALE_FN);
                    }
                }
            }
        }
    }
    *EDIT(int16_t, FONT_KERN_ADDR) = 0;
}

/* 0x8C08C3A0: draw animated side leaderboard / balloon-mode character portraits */
PORT(8c08c3a0) {
    ENTER(0x8c08c3a0u);
    uint32_t tbl = c->r[4];
    if (*VIEW(int16_t, tbl + 0x0Cu) != 0) return;

    FRAME(16);
    if ((uint16_t)(*VIEW(int16_t, gt_ptr(c) + 0x18100u) - 10) <= 2u) {
        int32_t n = *VIEW(int32_t, kt_ptr(c) + 4u);
        int32_t ybase = (n == 1) ? 24 : 124;
        if (n <= 2) {
            int32_t iy = ybase, ty = ybase + 5;
            for (int32_t i = 0; i < n; i++, iy += 30, ty += 30) {
                if (i > 0) SPEND(47);
                uint32_t cid = *VIEW(uint32_t, RACER_CHAR_IDS_ADDR + ((uint32_t)i << 2));
                *EDIT(uint32_t, c->r[15] + 0u) = 3584u;
                *EDIT(uint32_t, c->r[15] + 4u) = 0u;
                c->r[4] = *VIEW(uint32_t, tbl + (cid << 5) + 8u);
                c->r[5] = 16u;
                c->r[6] = (uint32_t)(int32_t)(int16_t)iy;
                c->r[7] = 0x1C00u;
                CALL(HUD_DRAW_ICON_FN);
                c->r[4] = 88u;
                c->r[5] = (uint32_t)(int32_t)(int16_t)ty;
                CALL(FONT_SET_POS_FN);
                *EDIT(uint32_t, c->r[15] + 0u) = FMT_SCORE_STR;
                *EDIT(uint32_t, c->r[15] + 4u) = *VIEW(uint32_t, kt_ptr(c) + (uint32_t)(i * 96) + 0x68u);
                CALL(FONT_PRINT_FN);
            }
        } else {
            for (int32_t i = 0; i < n; i++) {
                if (i > 0) SPEND(67);
                int32_t row_y = (i >> 1) * 30;
                uint32_t cid = *VIEW(uint32_t, RACER_CHAR_IDS_ADDR + ((uint32_t)i << 2));
                *EDIT(uint32_t, c->r[15] + 0u) = 3584u;
                *EDIT(uint32_t, c->r[15] + 4u) = 0u;
                c->r[4] = *VIEW(uint32_t, tbl + (cid << 5) + 8u);
                c->r[5] = (i & 1) ? 456u : 16u;
                c->r[6] = (uint32_t)(int32_t)(int16_t)(ybase + row_y);
                c->r[7] = 0x1C00u;
                CALL(HUD_DRAW_ICON_FN);
                c->r[4] = (i & 1) ? 400u : 88u;
                c->r[5] = (uint32_t)(int32_t)(int16_t)(ybase + row_y + 5);
                CALL(FONT_SET_POS_FN);
                *EDIT(uint32_t, c->r[15] + 0u) = FMT_SCORE_STR;
                *EDIT(uint32_t, c->r[15] + 4u) = *VIEW(uint32_t, kt_ptr(c) + (uint32_t)(i * 96) + 0x68u);
                CALL(FONT_PRINT_FN);
            }
        }
        return;
    }

    if (*VIEW(int16_t, gt_ptr(c) + 0x18104u) == 6 && *VIEW(int32_t, kt_ptr(c) + 0x44Cu) <= 0) {
        *EDIT(int32_t, kt_ptr(c) + 0x44Cu) = -20;
    }

    if (*VIEW(int32_t, kt_ptr(c) + 0x44Cu) <= 0) {
        int32_t n = *VIEW(int32_t, kt_ptr(c) + 4u);
        for (int32_t i = 0; i < n; i++) {
            if (i > 0) SPEND(40);
            int32_t place = *VIEW(int32_t, kt_ptr(c) + (uint32_t)(i * 96) + 0xA4u);
            if (place > 4) continue;
            uint32_t cid = *VIEW(uint32_t, RACER_CHAR_IDS_ADDR + ((uint32_t)i << 2));
            *EDIT(uint32_t, c->r[15] + 0u) = 3584u;
            *EDIT(uint32_t, c->r[15] + 4u) = 0u;
            c->r[4] = *VIEW(uint32_t, tbl + (cid << 5) + 8u);
            c->r[5] = 16u;
            c->r[6] = (uint32_t)(int32_t)(int16_t)((place - 1) * 30 + 85);
            c->r[7] = 0x1C00u;
            CALL(HUD_DRAW_ICON_FN);
        }
    }

    int32_t anim = *VIEW(int32_t, kt_ptr(c) + 0x44Cu);
    if (anim == 0) {
        int32_t n = *VIEW(int32_t, kt_ptr(c) + 4u);
        for (int32_t i = 0; i < n; i++) {
            if (i > 0) SPEND(29);
            c->r[4] = (uint32_t)i;
            CALL(RACER_GET_BY_IDX_FN);
            uint32_t robj = c->r[0];
            if (robj == 0u) continue;
            uint32_t slot = kt_ptr(c) + (uint32_t)(i * 96);
            *EDIT(uint32_t, slot + 0xA0u) = *VIEW(uint32_t, slot + 0xA4u);
            c->r[4] = robj;
            CALL(RACER_GET_PLACE_FN);
            *EDIT(uint32_t, kt_ptr(c) + (uint32_t)(i * 96) + 0xA4u) = c->r[0];
        }
    } else if (anim > 0) {
        int32_t n = *VIEW(int32_t, kt_ptr(c) + 4u);
        for (int32_t i = 0; i < n; i++) {
            if (i > 0) SPEND(648);
            uint32_t slot = kt_ptr(c) + (uint32_t)(i * 96);
            int32_t prev_p = *VIEW(int32_t, slot + 0xA0u);
            int32_t cur_p = *VIEW(int32_t, slot + 0xA4u);
            if (cur_p > 4 && prev_p > 4) continue;
            if (cur_p > 4) cur_p = 6;
            if (prev_p > 4) prev_p = 6;

            uint32_t cid = *VIEW(uint32_t, RACER_CHAR_IDS_ADDR + ((uint32_t)i << 2));
            int16_t px, py;
            if (cur_p == prev_p) {
                px = 16;
                py = (int16_t)((cur_p - 1) * 30 + 85);
            } else {
                int32_t a2048 = *VIEW(int32_t, kt_ptr(c) + 0x44Cu) * 2048;
                int32_t step = (((int32_t)(((int64_t)a2048 * (int64_t)(int32_t)0x88888889u) >> 32) + a2048) >> 3) - (a2048 < 0 ? -1 : 0);
                int32_t ang = step + 1024;
                int32_t dy = (cur_p - prev_p) * 15;
                int32_t dir = (prev_p >= cur_p) ? -1 : 1;
                int32_t dx = dir * ((mrt_rcos(c, ang) * 15) >> 12);
                int32_t sy = dy - ((dy * mrt_rsin(c, ang)) >> 12);
                px = (int16_t)(dx + 16);
                py = (int16_t)(sy + (prev_p - 1) * 30 + 85);
            }
            *EDIT(uint32_t, c->r[15] + 0u) = 3584u;
            *EDIT(uint32_t, c->r[15] + 4u) = 0u;
            c->r[4] = *VIEW(uint32_t, tbl + (cid << 5) + 8u);
            c->r[5] = (uint32_t)(int32_t)px;
            c->r[6] = (uint32_t)(int32_t)py;
            c->r[7] = 0x1C00u;
            CALL(HUD_DRAW_ICON_FN);
        }
        if (*VIEW(int32_t, kt_ptr(c) + 0x44Cu) == 15) {
            *EDIT(int32_t, kt_ptr(c) + 0x44Cu) = -20;
        }
    } else {
        SPEND(31);
    }
    *EDIT(int32_t, kt_ptr(c) + 0x44Cu) = *VIEW(int32_t, kt_ptr(c) + 0x44Cu) + 1;
}
