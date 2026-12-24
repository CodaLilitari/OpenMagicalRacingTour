/* OpenMagicalRacingTour's port: frontend sprites, race results, countdown,
 * character select carousel, and name entry screen (0x8C0B0BE0-0x8C0B3080).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "mrt_port.h"

/* ---- global addresses ------------------------------------------------------------------------ */

#define FE_GAME_MODE            0x8C13CE78u
#define FE_UNLOCK_CHEAT_MASK    0x8C13C7CCu
#define FE_SPLIT_SCREEN_MODE    0x8C13D094u
#define FE_SPARKLE_OBJ          0x8C13D308u
#define FE_OT_CUR               0x8C176C54u
#define FE_POLE_POS_XY          0x8C176C5Cu     /* int32_t[8] {x0,y0, x1,y1, x2,y2, x3,y3} */
#define FE_COUNTDOWN_STAGE      0x8C176CF4u
#define FE_CHAR_OBJ_NAMES       0x8C176CF8u     /* uint32_t[13] */
#define FE_CHAR_DISPLAY_NAMES   0x8C176D2Cu     /* uint32_t[13] */
#define FE_CHAR_LOCKED_NAME     0x8C176D60u
#define FE_PSX_PRIM_HOOK        0x8C1789D0u
#define FE_SIN_TABLE            0x8C1A8D50u     /* int16_t[1025] quarter-wave sin table */
#define FE_FONT_SCALE           0x8C1CED1Au     /* int16_t */
#define FE_FX_POOL              0x8C1CED4Cu
#define FE_NUM_PLAYERS          0x8C1CF2B8u
#define FE_CHAR_ANGLE           0x8C1D0670u
#define FE_CHAR_ANGLE_VEL       0x8C1D0674u
#define FE_CHAR_INDEX           0x8C1D0678u
#define FE_CHAR_MODEL_INST      0x8C1D067Cu
#define FE_CHAR_FINISH_TIMER    0x8C1D0680u
#define FE_CUR_PLAYER_SLOT      0x8C1D0684u
#define FE_NAME_ENTRY_ARRAY     0x8C1D0688u     /* 16 bytes per player */

/* Read-only strings & tags in 1ST_READ.BIN */
#define STR_TAG_PLC_HEAD_LO     0x5F636C70u     /* "plc_" */
#define STR_TAG_PLC_HEAD_HI     0x64616568u     /* "head" */
#define STR_TAG_POLEPOS_LO      0x656C6F70u     /* "pole" */
#define STR_TAG_POLEPOS_HI      0x5F736F70u     /* "pos_" */
#define STR_TAG_POLEPOS2_HI     0x32736F70u     /* "pos2" */
#define STR_OBJ_READY           0x8C118FF4u     /* "ready___" */
#define STR_OBJ_SMOKE           0x8C119158u     /* "smoke___" */
#define STR_FMT_CHAR            0x8C119174u     /* "%c" */
#define STR_DASH                0x8C119178u     /* "-" */
#define STR_SELECT              0x8C119164u     /* "select" */
#define STR_SELECT2             0x8C11916Cu     /* "select2" */

/* External game & library routines */
#define FN_FONT_PRINT           0x8C07D640u
#define FN_DRAW_2D_OBJECT       0x8C07DE60u
#define FN_FONT_SET_POS         0x8C07DF80u
#define FN_FONT_GET_WIDTH       0x8C07E020u
#define FN_FONT_DRAW_CENTERED   0x8C07E060u
#define FN_FONT_SET_COLOR       0x8C07E180u
#define FN_FX_GET_TIME          0x8C07E640u
#define FN_FX_HAS_SLOT          0x8C07E6A0u
#define FN_FX_ALLOC             0x8C07E6C0u
#define FN_FX_SETUP_PRIM        0x8C07E720u
#define FN_FX_CALLBACK          0x8C07EA00u
#define FN_FX_INIT_MATRIX       0x8C07ED00u
#define FN_FX_INIT_PARTICLE     0x8C0817E0u
#define FN_LEVEL_SWITCH         0x8C084D20u
#define FN_RAND                 0x8C084FA0u
#define FN_DRAW_READY_MODEL     0x8C085BC0u
#define FN_OBTABLE_FIND_OBJECT  0x8C090C40u
#define FN_INSTANCE_BIRTH_OBJ   0x8C087E00u
#define FN_KART_GET_STATS       0x8C0889E0u
#define FN_RACE_GET_NUM_HUMANS  0x8C089640u
#define FN_RACE_GET_PLACE_KART  0x8C089700u
#define FN_DRAW_POLE_CHAR       0x8C08AAC0u
#define FN_DRAW_POLE_2P         0x8C08B120u
#define FN_DRAW_TIME_STR        0x8C08B7C0u
#define FN_DRAW_PLACE_CHALLENGE 0x8C08C3A0u
#define FN_DRAW_PLACE_RACE      0x8C08CC80u
#define FN_RACE_IS_TIME_TRIAL   0x8C08CDE0u
#define FN_RACE_IS_CHALLENGE    0x8C08CE40u
#define FN_UNLOCK_HAS_TROPHY    0x8C08CEC0u
#define FN_CHAR_SELECT_VOICE    0x8C08D0E0u
#define FN_GET_TEX_DIMS         0x8C0AEC60u
#define FN_FRONTEND_SET_STATE   0x8C0AFCE0u
#define FN_FRONTEND_IS_READY    0x8C0AFF20u
#define FN_PARKMAP_INIT_CURSOR  0x8C0B3BC0u
#define FN_HIGHSCORE_DRAW_ROW   0x8C0B4C40u
#define FN_LOCALSTR_GET         0x8C0B4E40u
#define FN_LOCALSTR_GET_LANG    0x8C0B4EC0u
#define FN_DLIST_ADD            0x8C0B4F40u
#define FN_MENU_SET             0x8C0B53A0u
#define FN_MENU_MAIN_PAGE       0x8C0B5B40u
#define FN_MENU_SET_FADE        0x8C0B8700u
#define FN_PSX_PRIM_HOOK        0x8C0C2740u
#define FN_SOUND_PLAY_SFX       0x8C0D5F80u
#define FN_STRLEN               0x8C0E4AB0u
#define FN_SDIVSI3              0x8C0E840Eu

/* ---- thin helpers ---------------------------------------------------------------------------- */

static uint32_t fe_localstr(kr_ctx *c, uint32_t id) {
    c->r[4] = id;
    CALL(FN_LOCALSTR_GET);
    return c->r[0];
}

static void fe_font_pos(kr_ctx *c, int16_t x, int16_t y) {
    c->r[4] = (uint32_t)(int32_t)x;
    c->r[5] = (uint32_t)(int32_t)y;
    CALL(FN_FONT_SET_POS);
}

static void fe_font_color(kr_ctx *c, uint32_t col) {
    c->r[4] = col;
    CALL(FN_FONT_SET_COLOR);
}

static int32_t fe_font_width(kr_ctx *c, uint32_t str) {
    c->r[4] = str;
    CALL(FN_FONT_GET_WIDTH);
    return (int32_t)c->r[0];
}

static void fe_font_centered(kr_ctx *c, uint32_t str, int32_t y) {
    c->r[4] = str;
    c->r[5] = (uint32_t)y;
    CALL(FN_FONT_DRAW_CENTERED);
}

static void fe_font_print0(kr_ctx *c, uint32_t str) {
    ON_STACK(4) {
        *EDIT(uint32_t, c->r[15] + 0u) = str;
        CALL(FN_FONT_PRINT);
    }
}

static void fe_font_print1(kr_ctx *c, uint32_t fmt, uint32_t arg1) {
    ON_STACK(8) {
        *EDIT(uint32_t, c->r[15] + 0u) = fmt;
        *EDIT(uint32_t, c->r[15] + 4u) = arg1;
        CALL(FN_FONT_PRINT);
    }
}

static void fe_play_sfx(kr_ctx *c, uint32_t id, uint32_t vol, uint32_t pan, uint32_t pitch) {
    c->r[4] = id;
    c->r[5] = vol;
    c->r[6] = pan;
    c->r[7] = pitch;
    CALL(FN_SOUND_PLAY_SFX);
}

static int32_t fe_rcos96(int32_t ang) {
    int32_t a = (ang < 0) ? -ang : ang;
    if (a > 4095) {
        a -= (a >> 12) * 4096;
    }
    int32_t s;
    if (a <= 2047) {
        if (a <= 1023) {
            s = *VIEW(int16_t, FE_SIN_TABLE + (uint32_t)(1024 - a) * 2u);
        } else {
            s = -*VIEW(int16_t, FE_SIN_TABLE + (uint32_t)(a - 1024) * 2u);
        }
    } else {
        if (4096 - a <= 1023) {
            s = *VIEW(int16_t, FE_SIN_TABLE + (uint32_t)(a - 3072) * 2u);
        } else {
            s = -*VIEW(int16_t, FE_SIN_TABLE + (uint32_t)(3072 - a) * 2u);
        }
    }
    return s * 96;
}

static int32_t fe_rsin96(int32_t ang) {
    int32_t neg = (ang < 0);
    int32_t a = neg ? -ang : ang;
    if (a > 4095) {
        a -= (a >> 12) * 4096;
    }
    int32_t s;
    if (a <= 2047) {
        if (a <= 1023) {
            s = *VIEW(int16_t, FE_SIN_TABLE + (uint32_t)a * 2u);
        } else {
            s = *VIEW(int16_t, FE_SIN_TABLE + (uint32_t)(2048 - a) * 2u);
        }
    } else {
        if (a - 2048 <= 1023) {
            s = -*VIEW(int16_t, FE_SIN_TABLE + (uint32_t)(a - 2048) * 2u);
        } else {
            s = -*VIEW(int16_t, FE_SIN_TABLE + (uint32_t)(4096 - a) * 2u);
        }
    }
    if (neg) {
        s = -s;
    }
    return s * 96;
}

/* ---- 2D sprite and split-screen line primitives ---------------------------------------------- */

/* 0x8C0B0BE0: frontend_draw_scaled_sprite(tex_idx, x, y, scale_x, scale_y, semi_trans) */
static void frontend_draw_scaled_sprite(kr_ctx *c, int32_t tex_idx, int16_t x, int16_t y,
                                        int16_t scale_x, int16_t scale_y, uint32_t semi_trans) {
    ENTER(0x8c0b0be0u);
    FRAME(48);
    if (tex_idx < 0) return;

    uint32_t w_ptr = IN_FRAME(0);
    uint32_t h_ptr = IN_FRAME(4);
    *EDIT(int32_t, w_ptr) = 32;
    *EDIT(int32_t, h_ptr) = 32;
    uint32_t ot = *VIEW(uint32_t, FE_OT_CUR);

    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    uint32_t tex_tbl = *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x60u) + 0xF4u);
    uint32_t tex = tex_tbl + (uint32_t)(tex_idx * 20);

    c->r[4] = (uint32_t)(int32_t)*VIEW(int16_t, tex + 6u);
    c->r[5] = w_ptr;
    c->r[6] = h_ptr;
    CALL(FN_GET_TEX_DIMS);

    int32_t tex_w = *VIEW(int32_t, w_ptr);
    int32_t tex_h = *VIEW(int32_t, h_ptr);
    int32_t sw = kr_ftrc_f((float)(tex_w * (int32_t)scale_x) * 1.25f) >> 12;
    int16_t px = (int16_t)kr_ftrc_f((float)(int32_t)x * 1.25f);
    int16_t py = (int16_t)((int32_t)y + (int32_t)y);
    int32_t sh = (int32_t)((uint32_t)(tex_h * (int32_t)scale_y) * 2u) >> 12;

    uint32_t prim_pool = *VIEW(uint32_t, gt + 0x74u);
    uint32_t prim = *VIEW(uint32_t, prim_pool + 4u);

    *EDIT(int16_t, prim + 0x12u) = *VIEW(int16_t, tex + 2u);
    *EDIT(int16_t, prim + 0x1Au) = *VIEW(int16_t, tex + 6u);
    *EDIT(int16_t, prim + 0x0Cu) = px;
    *EDIT(int16_t, prim + 0x0Eu) = py;
    *EDIT(int16_t, prim + 0x14u) = (int16_t)(sw + px);
    *EDIT(int16_t, prim + 0x16u) = py;
    *EDIT(int16_t, prim + 0x1Cu) = px;
    *EDIT(int16_t, prim + 0x1Eu) = (int16_t)(sh + py);
    *EDIT(int16_t, prim + 0x24u) = (int16_t)(sw + px);
    *EDIT(int16_t, prim + 0x26u) = (int16_t)(sh + py);

    *EDIT(uint8_t, prim + 0x08u) = 0x80u;
    *EDIT(uint8_t, prim + 0x09u) = 0x80u;
    *EDIT(uint8_t, prim + 0x0Au) = 0x80u;
    *EDIT(uint8_t, prim + 0x10u) = 0u;
    *EDIT(uint8_t, prim + 0x11u) = 0u;
    *EDIT(uint8_t, prim + 0x18u) = 0xFFu;
    *EDIT(uint8_t, prim + 0x19u) = 0u;
    *EDIT(uint8_t, prim + 0x20u) = 0u;
    *EDIT(uint8_t, prim + 0x21u) = 0xFFu;
    *EDIT(uint8_t, prim + 0x28u) = 0xFFu;
    *EDIT(uint8_t, prim + 0x29u) = 0xFFu;
    *EDIT(uint32_t, prim + 0x00u) = 10u;
    *EDIT(uint8_t, prim + 0x0Bu) = (semi_trans != 0u) ? 47u : 45u;

    if (*VIEW(uint32_t, FE_PSX_PRIM_HOOK) != 0u) {
        c->r[4] = prim;
        CALL(FN_PSX_PRIM_HOOK);
    }
    *EDIT(uint32_t, prim + 4u) = *VIEW(uint32_t, ot + 4u);
    *EDIT(uint32_t, prim + 0u) = 44u;
    *EDIT(uint32_t, ot + 4u) = prim;
    uint32_t pool = *VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x74u);
    *EDIT(uint32_t, pool + 4u) = *VIEW(uint32_t, pool + 4u) + 44u;
}
PORT(8c0b0be0) {
    uint32_t sp = c->r[15];
    frontend_draw_scaled_sprite(c, (int32_t)c->r[4], (int16_t)c->r[5], (int16_t)c->r[6],
                                (int16_t)c->r[7], *VIEW(int16_t, sp + 0u), *VIEW(uint32_t, sp + 4u));
}

/* 0x8C0B0D60: frontend_draw_sprite(tex_idx, x, y, semi_mode) */
static void frontend_draw_sprite(kr_ctx *c, int32_t tex_idx, int16_t x, int16_t y, uint32_t semi) {
    ENTER(0x8c0b0d60u);
    FRAME(36);
    if (tex_idx < 0) return;

    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    uint32_t tex = *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x60u) + 0xF4u) + (uint32_t)(tex_idx * 20);
    int16_t w = (int16_t)((uint32_t)*VIEW(uint8_t, tex + 4u) - (uint32_t)*VIEW(uint8_t, tex + 0u) + 1u);
    int16_t h = (int16_t)((uint32_t)*VIEW(uint8_t, tex + 5u) - (uint32_t)*VIEW(uint8_t, tex + 1u) + 1u);

    uint32_t ot = *VIEW(uint32_t, FE_OT_CUR);
    uint32_t prim = *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x74u) + 4u);
    *EDIT(int16_t, prim + 0x12u) = *VIEW(int16_t, tex + 6u);
    if (semi != 0u) {
        *EDIT(uint8_t, prim + 0x0Bu) = (uint8_t)(*VIEW(uint8_t, prim + 0x0Bu) | 2u);
        uint16_t tp = *VIEW(uint16_t, prim + 0x12u);
        *EDIT(uint16_t, prim + 0x12u) = (uint16_t)(tp | (uint16_t)(((semi - 1u) << 16) >> 2));
    }
    *EDIT(uint32_t, prim + 0x00u) = 5u;
    *EDIT(uint8_t, prim + 0x0Bu) = 100u;
    *EDIT(int16_t, prim + 0x0Cu) = x;
    *EDIT(int16_t, prim + 0x0Eu) = y;
    *EDIT(int16_t, prim + 0x14u) = w;
    *EDIT(int16_t, prim + 0x16u) = h;
    *EDIT(uint8_t, prim + 0x08u) = 0x80u;
    *EDIT(uint8_t, prim + 0x09u) = 0x80u;
    *EDIT(uint8_t, prim + 0x0Au) = 0x80u;
    *EDIT(uint8_t, prim + 0x10u) = *VIEW(uint8_t, tex + 0u);
    *EDIT(uint8_t, prim + 0x11u) = *VIEW(uint8_t, tex + 1u);

    if (*VIEW(uint32_t, FE_PSX_PRIM_HOOK) != 0u) {
        c->r[4] = prim;
        CALL(FN_PSX_PRIM_HOOK);
    }
    *EDIT(uint32_t, prim + 4u) = *VIEW(uint32_t, ot + 4u);
    *EDIT(uint32_t, prim + 0u) = 24u;
    *EDIT(uint32_t, ot + 4u) = prim;
    uint32_t pool = *VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x74u);
    *EDIT(uint32_t, pool + 4u) = *VIEW(uint32_t, pool + 4u) + 24u;
}
PORT(8c0b0d60) { frontend_draw_sprite(c, (int32_t)c->r[4], (int16_t)c->r[5], (int16_t)c->r[6], c->r[7]); }

/* 0x8C0B0E80: frontend_draw_2d_object(id, frame, x, y, sx, sy, rot, mode) */
static void frontend_draw_2d_object(kr_ctx *c, uint32_t id, uint32_t frame, uint32_t x, uint32_t y,
                                    uint32_t sx, uint32_t sy, uint32_t rot, uint16_t mode) {
    ENTER(0x8c0b0e80u);
    FRAME(56);
    uint32_t desc = IN_FRAME(0);
    *EDIT(uint32_t, desc + 0x00u) = id;
    *EDIT(uint32_t, desc + 0x04u) = rot;
    *EDIT(uint32_t, desc + 0x08u) = frame;
    *EDIT(uint32_t, desc + 0x0Cu) = x;
    *EDIT(uint32_t, desc + 0x10u) = y;
    *EDIT(uint16_t, desc + 0x14u) = 0u;
    *EDIT(uint16_t, desc + 0x16u) = mode;
    *EDIT(uint32_t, desc + 0x18u) = sx;
    *EDIT(uint32_t, desc + 0x1Cu) = sy;
    *EDIT(uint32_t, desc + 0x20u) = 16u;
    *EDIT(uint32_t, desc + 0x24u) = 16u;

    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    *EDIT(uint32_t, gt + 0x38u) = *VIEW(uint32_t, gt + 0x38u) - 8u;
    c->r[4] = desc;
    CALL(FN_DRAW_2D_OBJECT);
    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    *EDIT(uint32_t, gt + 0x38u) = *VIEW(uint32_t, gt + 0x38u) + 8u;
}
PORT(8c0b0e80) {
    uint32_t sp = c->r[15];
    frontend_draw_2d_object(c, c->r[4], c->r[5], c->r[6], c->r[7],
                            *VIEW(uint32_t, sp + 0u), *VIEW(uint32_t, sp + 4u),
                            *VIEW(uint32_t, sp + 8u), *VIEW(uint16_t, sp + 12u));
}

/* 0x8C0B0F00: frontend_draw_split_h() - horizontal 3px split-screen divider */
static void frontend_draw_split_h(kr_ctx *c) {
    ENTER(0x8c0b0f00u);
    FRAME(32);
    for (int32_t dy = -1; dy <= 1; dy++) {
        uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        uint32_t prim = *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x74u) + 4u);
        uint32_t ot = *VIEW(uint32_t, FE_OT_CUR) + 1008u;

        *EDIT(int16_t, prim + 0x0Cu) = 0;
        *EDIT(int16_t, prim + 0x10u) = 640;
        *EDIT(int16_t, prim + 0x0Eu) = (int16_t)(dy + 240);
        *EDIT(int16_t, prim + 0x12u) = (int16_t)(dy + 240);
        *EDIT(uint8_t, prim + 0x08u) = 10u;
        *EDIT(uint8_t, prim + 0x09u) = 10u;
        *EDIT(uint8_t, prim + 0x0Au) = 10u;
        *EDIT(uint32_t, prim + 0x00u) = 4u;
        *EDIT(uint8_t, prim + 0x0Bu) = 64u;

        if (*VIEW(uint32_t, FE_PSX_PRIM_HOOK) != 0u) {
            c->r[4] = prim;
            CALL(FN_PSX_PRIM_HOOK);
        }
        *EDIT(uint32_t, prim + 4u) = *VIEW(uint32_t, ot + 4u);
        *EDIT(uint32_t, prim + 0u) = 20u;
        *EDIT(uint32_t, ot + 4u) = prim;
        uint32_t pool = *VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x74u);
        *EDIT(uint32_t, pool + 4u) = prim + 100u;
        if (dy < 1) SPEND(52);
    }
}
PORT(8c0b0f00) { frontend_draw_split_h(c); }

/* 0x8C0B0FC0: frontend_draw_split_v() - vertical 3px split-screen divider */
static void frontend_draw_split_v(kr_ctx *c) {
    ENTER(0x8c0b0fc0u);
    FRAME(32);
    for (int32_t dx = -1; dx <= 1; dx++) {
        uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        uint32_t prim = *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x74u) + 4u);
        uint32_t ot = *VIEW(uint32_t, FE_OT_CUR) + 1008u;

        *EDIT(int16_t, prim + 0x0Cu) = (int16_t)(dx + 320);
        *EDIT(int16_t, prim + 0x10u) = (int16_t)(dx + 320);
        *EDIT(int16_t, prim + 0x0Eu) = 0;
        *EDIT(int16_t, prim + 0x12u) = 480;
        *EDIT(uint8_t, prim + 0x08u) = 10u;
        *EDIT(uint8_t, prim + 0x09u) = 10u;
        *EDIT(uint8_t, prim + 0x0Au) = 10u;
        *EDIT(uint32_t, prim + 0x00u) = 4u;
        *EDIT(uint8_t, prim + 0x0Bu) = 64u;

        if (*VIEW(uint32_t, FE_PSX_PRIM_HOOK) != 0u) {
            c->r[4] = prim;
            CALL(FN_PSX_PRIM_HOOK);
        }
        *EDIT(uint32_t, prim + 4u) = *VIEW(uint32_t, ot + 4u);
        *EDIT(uint32_t, prim + 0u) = 20u;
        *EDIT(uint32_t, ot + 4u) = prim;
        uint32_t pool = *VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x74u);
        *EDIT(uint32_t, pool + 4u) = prim + 100u;
        if (dx < 1) SPEND(52);
    }
}
PORT(8c0b0fc0) { frontend_draw_split_v(c); }

/* ---- post-race results & countdown ----------------------------------------------------------- */

/* 0x8C0B1080: frontend_draw_pole_pos(player_slot, marker) */
static void frontend_draw_pole_pos(kr_ctx *c, uint32_t slot, uint32_t marker) {
    ENTER(0x8c0b1080u);
    FRAME(20);
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    uint16_t track = (uint16_t)(*VIEW(int16_t, gt + 0x18100u) - 10);
    int32_t x_off;
    if (track <= 2u) {
        CALL(FN_RACE_IS_CHALLENGE);
        if (c->r[0] == 0u) return;
        x_off = (*VIEW(uint32_t, FE_GAME_MODE) == 2u) ? 20 : 200;
    } else {
        if (*VIEW(uint32_t, FE_GAME_MODE) == 3u) return;
        x_off = 20;
    }
    int32_t x = (int32_t)*VIEW(int16_t, marker + 0x0Cu) + x_off;
    int32_t y = (int32_t)*VIEW(int16_t, marker + 0x0Eu) + 35;
    ON_STACK(4) {
        *EDIT(uint32_t, c->r[15] + 0u) = 0x1388u;
        c->r[4] = slot;
        c->r[5] = (uint32_t)x;
        c->r[6] = (uint32_t)y;
        c->r[7] = 0u;
        CALL(FN_DRAW_POLE_2P);
    }
}
PORT(8c0b1080) { frontend_draw_pole_pos(c, c->r[4], c->r[5]); }

/* 0x8C0B1140: frontend_draw_place_header(marker) */
static void frontend_draw_place_header(kr_ctx *c, uint32_t marker) {
    ENTER(0x8c0b1140u);
    FRAME(16);
    uint32_t mode = *VIEW(uint32_t, FE_GAME_MODE);
    if ((mode - 2u) > 1u) {
        CALL(FN_RACE_IS_TIME_TRIAL);
        if (c->r[0] == 0u) {
            uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
            uint16_t track = (uint16_t)(*VIEW(int16_t, gt + 0x18100u) - 10);
            c->r[4] = marker;
            CALL((track > 2u) ? FN_DRAW_PLACE_RACE : FN_DRAW_PLACE_CHALLENGE);
        }
    }
    if (*VIEW(uint32_t, FE_GAME_MODE) == 2u) {
        uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        uint16_t track = (uint16_t)(*VIEW(int16_t, gt + 0x18100u) - 10);
        if (track <= 2u) {
            c->r[4] = marker;
            CALL(FN_DRAW_PLACE_CHALLENGE);
        }
    }
}
PORT(8c0b1140) { frontend_draw_place_header(c, c->r[4]); }

/* 0x8C0B11E0: frontend_draw_race_results(screen) */
static void frontend_draw_race_results(kr_ctx *c, uint32_t screen) {
    ENTER(0x8c0b11e0u);
    FRAME(68);
    CALL(FN_FRONTEND_IS_READY);
    if (c->r[0] == 0u) return;

    c->r[4] = 0u;
    CALL(FN_RACE_GET_PLACE_KART);
    int32_t winner_slot = (int32_t)c->r[0];
    CALL(FN_KART_GET_STATS);
    uint32_t stats = c->r[0];
    uint32_t winner_rec = stats + (uint32_t)(winner_slot * 96) + 72u;

    int32_t count = *VIEW(int32_t, screen + 0x44u);
    for (int32_t i = 0; i < count; i++) {
        uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        uint32_t marker = *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x60u) + 0x118u) + (uint32_t)(i * 32);
        uint32_t tag0 = *VIEW(uint32_t, marker + 0x14u);
        uint32_t tag1 = *VIEW(uint32_t, marker + 0x18u);

        if (tag0 == STR_TAG_PLC_HEAD_LO && tag1 == STR_TAG_PLC_HEAD_HI) {
            frontend_draw_place_header(c, marker);
        } else if (tag0 == STR_TAG_POLEPOS_LO && tag1 == STR_TAG_POLEPOS_HI) {
            CALL(FN_RACE_GET_NUM_HUMANS);
            int32_t nh = (int32_t)c->r[0];
            if (nh <= 2) {
                frontend_draw_pole_pos(c, 0u, marker);
            } else {
                for (int32_t p = 0; p < 3; p++) {
                    c->r[4] = (uint32_t)p;
                    CALL(FN_RACE_GET_PLACE_KART);
                    c->r[4] = c->r[0];
                    c->r[5] = *VIEW(uint32_t, FE_POLE_POS_XY + (uint32_t)(p * 8));
                    c->r[6] = *VIEW(uint32_t, FE_POLE_POS_XY + (uint32_t)(p * 8 + 4));
                    c->r[7] = (uint32_t)-2;
                    CALL(FN_DRAW_POLE_CHAR);
                }
                if (nh > 3 && *VIEW(int16_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x18104u) != 6) {
                    c->r[4] = 3u;
                    CALL(FN_RACE_GET_PLACE_KART);
                    c->r[4] = c->r[0];
                    c->r[5] = *VIEW(uint32_t, FE_POLE_POS_XY + 24u);
                    c->r[6] = *VIEW(uint32_t, FE_POLE_POS_XY + 28u);
                    c->r[7] = (uint32_t)-2;
                    CALL(FN_DRAW_POLE_CHAR);
                }
            }
        } else if (tag0 == STR_TAG_POLEPOS_LO && tag1 == STR_TAG_POLEPOS2_HI) {
            CALL(FN_RACE_GET_NUM_HUMANS);
            if ((int32_t)c->r[0] <= 2) {
                frontend_draw_pole_pos(c, 1u, marker);
            }
        }
        if (i + 1 < count) SPEND(173);
    }

    uint32_t mode = *VIEW(uint32_t, FE_GAME_MODE);
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    if (mode != 2u && (uint16_t)(*VIEW(int16_t, gt + 0x18100u) - 10) > 2u) {
        CALL(FN_RACE_IS_TIME_TRIAL);
        if (c->r[0] == 0u) {
            int32_t col_x = 220;
            int32_t rec_dy = 0;
            int32_t base_y = 21;
            if (*VIEW(uint32_t, FE_GAME_MODE) == 3u) {
                rec_dy = -30;
                col_x = 180;
                base_y = 40;
            }
            fe_font_pos(c, (int16_t)(col_x + 35), (int16_t)(base_y - 4));
            fe_font_color(c, 95u);
            fe_font_print0(c, fe_localstr(c, 1u));
            fe_font_color(c, 99u);

            int32_t y_lap1 = base_y + 17;
            fe_font_pos(c, (int16_t)col_x, (int16_t)y_lap1);
            fe_font_print0(c, fe_localstr(c, 6u));
            fe_font_pos(c, (int16_t)col_x, (int16_t)(base_y + 34));
            fe_font_print0(c, fe_localstr(c, 7u));
            fe_font_pos(c, (int16_t)col_x, (int16_t)(base_y + 51));
            fe_font_print0(c, fe_localstr(c, 8u));
            fe_font_pos(c, (int16_t)col_x, (int16_t)(base_y + 73));
            fe_font_print0(c, fe_localstr(c, 3u));

            int32_t w4 = fe_font_width(c, fe_localstr(c, 4u));
            fe_font_pos(c, (int16_t)(256 - w4), (int16_t)(rec_dy + base_y + 136));
            fe_font_print0(c, fe_localstr(c, 4u));

            int32_t w5 = fe_font_width(c, fe_localstr(c, 5u));
            fe_font_pos(c, (int16_t)(256 - w5), (int16_t)(rec_dy + base_y + 153));
            fe_font_print0(c, fe_localstr(c, 5u));

            int32_t time_x = col_x + 80;
            c->r[4] = winner_rec + 56u; c->r[5] = (uint32_t)time_x; c->r[6] = (uint32_t)y_lap1;
            CALL(FN_DRAW_TIME_STR);
            c->r[4] = winner_rec + 59u; c->r[5] = (uint32_t)time_x; c->r[6] = (uint32_t)(y_lap1 + 17);
            CALL(FN_DRAW_TIME_STR);
            c->r[4] = winner_rec + 62u; c->r[5] = (uint32_t)time_x; c->r[6] = (uint32_t)(y_lap1 + 34);
            CALL(FN_DRAW_TIME_STR);
            c->r[4] = winner_rec + 84u; c->r[5] = (uint32_t)time_x; c->r[6] = (uint32_t)(y_lap1 + 56);
            CALL(FN_DRAW_TIME_STR);

            int32_t rec_y = y_lap1 + rec_dy + 119;
            uint32_t trk = (uint32_t)*VIEW(uint16_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x18100u);
            ON_STACK(4) {
                *EDIT(uint32_t, c->r[15] + 0u) = 24u;
                c->r[4] = 276u;
                c->r[5] = (uint32_t)rec_y;
                c->r[6] = stats + (trk << 5) + 681u;
                c->r[7] = stats + (trk << 5) + 685u;
                CALL(FN_HIGHSCORE_DRAW_ROW);
            }
            gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
            if ((*VIEW(uint32_t, gt + 0x18130u) & 2u) != 0u && (*VIEW(uint32_t, gt + 0x17DC4u) & 8u) != 0u) {
                fe_font_pos(c, 432, (int16_t)rec_y);
                fe_font_color(c, 95u);
                fe_font_print0(c, fe_localstr(c, 112u));
                fe_font_color(c, 100u);
            }
            rec_y += 17;
            trk = (uint32_t)*VIEW(uint16_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x18100u);
            ON_STACK(4) {
                *EDIT(uint32_t, c->r[15] + 0u) = 24u;
                c->r[4] = 276u;
                c->r[5] = (uint32_t)rec_y;
                c->r[6] = stats + 652u + (trk << 5) + 8u;
                c->r[7] = stats + 652u + (trk << 5) + 12u;
                CALL(FN_HIGHSCORE_DRAW_ROW);
            }
            gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
            if ((*VIEW(uint32_t, gt + 0x18130u) & 1u) != 0u && (*VIEW(uint32_t, gt + 0x17DC4u) & 8u) == 0u) {
                fe_font_pos(c, 432, (int16_t)rec_y);
                fe_font_color(c, 95u);
                fe_font_print0(c, fe_localstr(c, 112u));
                fe_font_color(c, 100u);
            }
        }
    }

    if (*VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x18140u) == 0u) {
        CALL(FN_RACE_GET_NUM_HUMANS);
        int32_t y = ((int32_t)c->r[0] > 2) ? 180 : 210;
        fe_font_centered(c, fe_localstr(c, 89u), y);
    }
}
PORT(8c0b11e0) { frontend_draw_race_results(c, c->r[4]); }

/* 0x8C0B1720: frontend_draw_countdown() - 3-2-1-GO start countdown */
static void frontend_draw_countdown(kr_ctx *c) {
    ENTER(0x8c0b1720u);
    FRAME(40);
    c->r[4] = STR_OBJ_READY;
    CALL(FN_OBTABLE_FIND_OBJECT);
    uint32_t obj = c->r[0];
    int32_t y_off = (*VIEW(uint32_t, FE_SPLIT_SCREEN_MODE) == 2u) ? 30 : 0;

    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    if (obj == 0u) {
        *EDIT(uint32_t, gt + 0x1811Cu) = 0u;
        return;
    }

    int32_t timer = *VIEW(int32_t, gt + 0x1811Cu);
    int32_t idx;
    int32_t thresh;
    if (timer > 90) {
        idx = 0; thresh = 90;
    } else if (timer > 60) {
        idx = 1; thresh = 60;
    } else if (timer > 30) {
        idx = 2; thresh = 30;
    } else {
        idx = 2; thresh = 0;
    }

    if (timer == 120) {
        if (*VIEW(int32_t, FE_COUNTDOWN_STAGE) == 0) {
            fe_play_sfx(c, 2083u, 93u, 64u, 0u);
            *EDIT(int32_t, FE_COUNTDOWN_STAGE) = *VIEW(int32_t, FE_COUNTDOWN_STAGE) + 1;
        }
    } else if (timer == 90) {
        if (*VIEW(int32_t, FE_COUNTDOWN_STAGE) == 1) {
            fe_play_sfx(c, 2083u, 93u, 64u, 0u);
            *EDIT(int32_t, FE_COUNTDOWN_STAGE) = *VIEW(int32_t, FE_COUNTDOWN_STAGE) + 1;
        }
    } else if (timer == 60) {
        if (*VIEW(int32_t, FE_COUNTDOWN_STAGE) == 2) {
            fe_play_sfx(c, 2082u, 93u, 64u, 0u);
            *EDIT(int32_t, FE_COUNTDOWN_STAGE) = 0;
        }
    }

    if (thresh == 0) {
        uint32_t model = *VIEW(uint32_t, *VIEW(uint32_t, obj + 0x10u) + (uint32_t)(idx << 2));
        ON_STACK(16) {
            *EDIT(uint32_t, c->r[15] + 0u) = 0x1000u;
            *EDIT(uint32_t, c->r[15] + 4u) = 0u;
            *EDIT(uint32_t, c->r[15] + 8u) = 0u;
            *EDIT(uint32_t, c->r[15] + 12u) = 0u;
            c->r[4] = 320u;
            c->r[5] = (uint32_t)(y_off + 240);
            c->r[6] = model;
            c->r[7] = 0x1000u;
            CALL(FN_DRAW_READY_MODEL);
        }
    } else {
        CALL(FN_LOCALSTR_GET_LANG);
        if (c->r[0] == 0u) {
            int32_t cur_t = *VIEW(int32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x1811Cu);
            int32_t num = ((thresh - cur_t) + 30) << 11;
            int32_t scale = (num / 30) + 2048;
            int32_t fade = (scale <= 3071 || idx == 2) ? 0 : (256 - (scale >> 4));
            uint32_t model = *VIEW(uint32_t, *VIEW(uint32_t, obj + 0x10u) + (uint32_t)(idx << 2));
            ON_STACK(16) {
                *EDIT(int32_t, c->r[15] + 0u) = scale;
                *EDIT(uint32_t, c->r[15] + 4u) = 0u;
                *EDIT(uint32_t, c->r[15] + 8u) = 0u;
                *EDIT(int32_t, c->r[15] + 12u) = fade;
                c->r[4] = 320u;
                c->r[5] = (uint32_t)(y_off + 240);
                c->r[6] = model;
                c->r[7] = (uint32_t)scale;
                CALL(FN_DRAW_READY_MODEL);
            }
        } else if (idx == 0) {
            fe_font_color(c, 95u);
            fe_font_centered(c, fe_localstr(c, 128u), 106);
            fe_font_color(c, 100u);
        } else if (idx == 1) {
            fe_font_color(c, 95u);
            fe_font_centered(c, fe_localstr(c, 129u), 106);
            fe_font_color(c, 99u);
        } else if (idx == 2) {
            fe_font_color(c, 95u);
            fe_font_centered(c, fe_localstr(c, 130u), 106);
            if ((*VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x17DC4u) & 4u) != 0u) {
                fe_font_color(c, 98u);
            }
        }
    }

    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    int32_t next_t = *VIEW(int32_t, gt + 0x1811Cu) - 1;
    *EDIT(int32_t, gt + 0x1811Cu) = next_t;
    if (next_t == 30) {
        *EDIT(int32_t, gt + 0x1811Cu) = 0;
    } else {
        CALL(FN_RACE_IS_CHALLENGE);
        if (c->r[0] != 0u) {
            *EDIT(int32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x1811Cu) = 0;
        }
    }

    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    if ((uint16_t)(*VIEW(int16_t, gt + 0x18100u) - 10) <= 2u) {
        if (*VIEW(uint32_t, FE_GAME_MODE) == 2u) {
            fe_font_centered(c, fe_localstr(c, 113u), 32);
            fe_font_centered(c, fe_localstr(c, 113u), 160);
        } else {
            fe_font_centered(c, fe_localstr(c, 113u), 128);
            fe_font_centered(c, fe_localstr(c, 115u), 144);
        }
    }

    if (*VIEW(uint32_t, FE_GAME_MODE) == 1u) {
        CALL(FN_RACE_IS_TIME_TRIAL);
        if (c->r[0] != 0u) {
            fe_font_centered(c, fe_localstr(c, 114u), 128);
            fe_font_centered(c, fe_localstr(c, 115u), 144);
        }
    }
}
PORT(8c0b1720) { frontend_draw_countdown(c); }

/* ---- character select screen & preview effects ----------------------------------------------- */

/* 0x8C0B1AE0: frontend_char_is_unlocked(char_idx) -> 0/1 */
static uint32_t frontend_char_is_unlocked(kr_ctx *c, uint32_t char_idx) {
    ENTER(0x8c0b1ae0u);
    FRAME(12);
    if (*VIEW(uint32_t, FE_GAME_MODE) == 2u) return 1u;

    if (char_idx == 12u) {
        c->r[4] = 1u;
        CALL(FN_UNLOCK_HAS_TROPHY);
        if (c->r[0] == 0u && (*VIEW(uint32_t, FE_UNLOCK_CHEAT_MASK) & 1u) == 0u) return 0u;
    }
    if (char_idx == 8u) {
        c->r[4] = 3u;
        CALL(FN_UNLOCK_HAS_TROPHY);
        if (c->r[0] == 0u && (*VIEW(uint32_t, FE_UNLOCK_CHEAT_MASK) & 2u) == 0u) return 0u;
    }
    if (char_idx == 11u) {
        c->r[4] = 4u;
        CALL(FN_UNLOCK_HAS_TROPHY);
        if (c->r[0] == 0u && (*VIEW(uint32_t, FE_UNLOCK_CHEAT_MASK) & 4u) == 0u) return 0u;
    }
    return 1u;
}
PORT(8c0b1ae0) { c->r[0] = frontend_char_is_unlocked(c, c->r[4]); }

/* 0x8C0B1B80: frontend_spawn_sparkle_fx(inst) */
static void frontend_spawn_sparkle_fx(kr_ctx *c, uint32_t inst) {
    ENTER(0x8c0b1b80u);
    FRAME(88);
    uint32_t obj = *VIEW(uint32_t, FE_SPARKLE_OBJ);
    if (obj == 0u) return;

    uint32_t model = *VIEW(uint32_t, *VIEW(uint32_t, obj + 0x10u));
    uint32_t pos = IN_FRAME(0);
    uint32_t vel = IN_FRAME(8);
    uint32_t acc = IN_FRAME(16);

    CALL(FN_RAND);
    *EDIT(int16_t, pos + 0u) = (int16_t)(((int32_t)(c->r[0] & 127u) + *VIEW(int16_t, inst + 0x58u)) - 127);
    CALL(FN_RAND);
    *EDIT(int16_t, pos + 2u) = (int16_t)(((int32_t)(c->r[0] & 127u) + *VIEW(int16_t, inst + 0x5Au)) - 63);
    CALL(FN_RAND);
    *EDIT(int16_t, pos + 4u) = (int16_t)(((int32_t)(c->r[0] & 255u) + *VIEW(int16_t, inst + 0x5Cu)) + 1);

    uint32_t pool = *VIEW(uint32_t, FE_FX_POOL);
    c->r[4] = pool;
    CALL(FN_FX_HAS_SLOT);
    if (c->r[0] == 0u) return;

    c->r[4] = *VIEW(uint32_t, FE_FX_POOL);
    CALL(FN_FX_ALLOC);
    uint32_t fx = c->r[0];
    if (fx == 0u) return;

    CALL(FN_RAND);
    *EDIT(int16_t, vel + 0u) = (int16_t)(15 - (int32_t)(c->r[0] & 31u));
    CALL(FN_RAND);
    *EDIT(int16_t, vel + 2u) = (int16_t)(15 - (int32_t)(c->r[0] & 31u));
    CALL(FN_RAND);
    *EDIT(int16_t, vel + 4u) = (int16_t)(c->r[0] & 31u);
    *EDIT(int16_t, acc + 0u) = 0;
    *EDIT(int16_t, acc + 2u) = 0;
    *EDIT(int16_t, acc + 4u) = -1;

    c->r[4] = *VIEW(uint32_t, FE_FX_POOL);
    CALL(FN_FX_GET_TIME);
    uint32_t cur_time = c->r[0];

    ON_STACK(28) {
        *EDIT(uint32_t, c->r[15] + 0u) = *VIEW(uint32_t, model + 0x14u);
        *EDIT(uint32_t, c->r[15] + 4u) = *VIEW(uint32_t, model + 0x08u);
        *EDIT(uint32_t, c->r[15] + 8u) = pos;
        *EDIT(uint32_t, c->r[15] + 12u) = vel;
        *EDIT(uint32_t, c->r[15] + 16u) = acc;
        *EDIT(uint32_t, c->r[15] + 20u) = *VIEW(uint32_t, FE_FX_POOL);
        *EDIT(uint32_t, c->r[15] + 24u) = 28u;
        c->r[4] = fx;
        c->r[5] = FN_FX_CALLBACK;
        c->r[6] = cur_time;
        c->r[7] = inst;
        CALL(FN_FX_INIT_PARTICLE);
    }

    uint32_t vsrc = *VIEW(uint32_t, model + 0x08u);
    *EDIT(int16_t, fx + 0x24u) = *VIEW(int16_t, vsrc + 0x08u);
    *EDIT(int16_t, fx + 0x26u) = *VIEW(int16_t, vsrc + 0x0Au);
    *EDIT(int16_t, fx + 0x28u) = *VIEW(int16_t, vsrc + 0x0Cu);
    *EDIT(int16_t, fx + 0x2Cu) = *VIEW(int16_t, vsrc + 0x10u);
    *EDIT(int16_t, fx + 0x2Eu) = *VIEW(int16_t, vsrc + 0x12u);
    *EDIT(int16_t, fx + 0x30u) = *VIEW(int16_t, vsrc + 0x14u);
    *EDIT(int16_t, fx + 0x34u) = *VIEW(int16_t, vsrc + 0x00u);
    *EDIT(int16_t, fx + 0x36u) = *VIEW(int16_t, vsrc + 0x02u);
    *EDIT(int16_t, fx + 0x38u) = *VIEW(int16_t, vsrc + 0x04u);
    *EDIT(int16_t, fx + 0x3Cu) = *VIEW(int16_t, vsrc + 0x18u);
    *EDIT(int16_t, fx + 0x3Eu) = *VIEW(int16_t, vsrc + 0x1Au);
    *EDIT(int16_t, fx + 0x40u) = *VIEW(int16_t, vsrc + 0x1Cu);

    c->r[4] = fx;
    c->r[5] = *VIEW(uint32_t, model + 0x14u);
    c->r[6] = model;
    c->r[7] = *VIEW(uint32_t, FE_FX_POOL);
    CALL(FN_FX_SETUP_PRIM);

    uint32_t col = *VIEW(uint32_t, *VIEW(uint32_t, fx + 0x08u) + 0x0Cu);
    *EDIT(uint32_t, fx + 0x18u) = (col & 0x03FFFFFFu) | 0x2C000000u;
    *EDIT(uint32_t, *VIEW(uint32_t, fx + 0x70u) + 0x08u) = 1u;

    c->r[4] = *VIEW(uint32_t, fx + 0x14u) + 12u;
    c->r[5] = *VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x64u);
    c->r[6] = fx + 28u;
    c->r[7] = 0u;
    CALL(FN_FX_INIT_MATRIX);

    *EDIT(uint32_t, fx + 0x0Cu) = *VIEW(uint32_t, fx + 0x0Cu) | 0x2000u;
    *EDIT(int16_t, fx + 0x26u) = 1365;
    *EDIT(int16_t, fx + 0x36u) = 1365;

    c->r[4] = *VIEW(uint32_t, FE_FX_POOL) + 0x15010u;
    c->r[5] = fx;
    CALL(FN_DLIST_ADD);
}
PORT(8c0b1b80) { frontend_spawn_sparkle_fx(c, c->r[4]); }

/* 0x8C0B1D80: frontend_spawn_smoke_fx(inst) */
static void frontend_spawn_smoke_fx(kr_ctx *c, uint32_t inst) {
    ENTER(0x8c0b1d80u);
    FRAME(68);
    c->r[4] = STR_OBJ_SMOKE;
    CALL(FN_OBTABLE_FIND_OBJECT);
    uint32_t obj = c->r[0];
    if (obj == 0u) return;

    uint32_t pos = IN_FRAME(0);
    *EDIT(int16_t, pos + 0u) = (int16_t)(*VIEW(int16_t, inst + 0x58u) - 256);
    *EDIT(int16_t, pos + 2u) = (int16_t)(*VIEW(int16_t, inst + 0x5Au) + 48);
    uint32_t model = *VIEW(uint32_t, *VIEW(uint32_t, obj + 0x10u));

    CALL(FN_RAND);
    int32_t rnd = (int32_t)c->r[0];
    *EDIT(int16_t, pos + 4u) = (int16_t)((rnd % 320) + *VIEW(int16_t, inst + 0x5Cu) + 32);

    c->r[4] = *VIEW(uint32_t, FE_FX_POOL);
    CALL(FN_FX_HAS_SLOT);
    if (c->r[0] == 0u) return;

    c->r[4] = *VIEW(uint32_t, FE_FX_POOL);
    CALL(FN_FX_ALLOC);
    uint32_t fx = c->r[0];
    if (fx == 0u) return;

    c->r[4] = *VIEW(uint32_t, FE_FX_POOL);
    CALL(FN_FX_GET_TIME);
    uint32_t cur_time = c->r[0];

    ON_STACK(28) {
        *EDIT(uint32_t, c->r[15] + 0u) = *VIEW(uint32_t, model + 0x14u);
        *EDIT(uint32_t, c->r[15] + 4u) = *VIEW(uint32_t, model + 0x08u);
        *EDIT(uint32_t, c->r[15] + 8u) = pos;
        *EDIT(uint32_t, c->r[15] + 12u) = 0u;
        *EDIT(uint32_t, c->r[15] + 16u) = 0u;
        *EDIT(uint32_t, c->r[15] + 20u) = *VIEW(uint32_t, FE_FX_POOL);
        *EDIT(uint32_t, c->r[15] + 24u) = 10u;
        c->r[4] = fx;
        c->r[5] = FN_FX_CALLBACK;
        c->r[6] = cur_time;
        c->r[7] = inst;
        CALL(FN_FX_INIT_PARTICLE);
    }

    c->r[4] = fx;
    c->r[5] = *VIEW(uint32_t, model + 0x14u);
    c->r[6] = model;
    c->r[7] = *VIEW(uint32_t, FE_FX_POOL);
    CALL(FN_FX_SETUP_PRIM);

    uint32_t col = *VIEW(uint32_t, *VIEW(uint32_t, fx + 0x08u) + 0x0Cu);
    *EDIT(uint32_t, fx + 0x18u) = (col & 0x03FFFFFFu) | 0x2C000000u;
    *EDIT(uint32_t, *VIEW(uint32_t, fx + 0x70u) + 0x08u) = 2u;

    c->r[4] = *VIEW(uint32_t, fx + 0x14u) + 12u;
    c->r[5] = *VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x64u);
    c->r[6] = fx + 28u;
    c->r[7] = 0u;
    CALL(FN_FX_INIT_MATRIX);

    *EDIT(uint32_t, fx + 0x0Cu) = *VIEW(uint32_t, fx + 0x0Cu) | 0x2000u;
    *EDIT(int16_t, fx + 0x26u) = 1365;
    *EDIT(int16_t, fx + 0x36u) = 1365;

    c->r[4] = *VIEW(uint32_t, FE_FX_POOL) + 0x15010u;
    c->r[5] = fx;
    CALL(FN_DLIST_ADD);
}
PORT(8c0b1d80) { frontend_spawn_smoke_fx(c, c->r[4]); }

/* 0x8C0B1F20: frontend_spawn_char_preview() -> instance */
static uint32_t frontend_spawn_char_preview(kr_ctx *c) {
    ENTER(0x8c0b1f20u);
    FRAME(28);
    uint32_t char_idx = *VIEW(uint32_t, FE_CHAR_INDEX);
    c->r[4] = *VIEW(uint32_t, FE_CHAR_OBJ_NAMES + (char_idx << 2));
    CALL(FN_OBTABLE_FIND_OBJECT);
    c->r[5] = c->r[0];
    c->r[4] = 0u;
    CALL(FN_INSTANCE_BIRTH_OBJ);
    uint32_t inst = c->r[0];
    if (inst == 0u) return 0u;

    *EDIT(int16_t, inst + 0x64u) = -1024;
    *EDIT(int16_t, inst + 0x58u) = 1050;
    *EDIT(int16_t, inst + 0x5Au) = (int16_t)-4610; /* 0xEDFE */
    *EDIT(int16_t, inst + 0x5Cu) = 675;

    CALL(FN_RAND);
    int32_t rnd = (int32_t)c->r[0];
    int32_t n_anims = (int32_t)*VIEW(int16_t, *VIEW(uint32_t, inst + 0x1Cu) + 0x0Eu) - 2;
    c->r[4] = (uint32_t)rnd;
    c->r[5] = (uint32_t)n_anims;
    CALL(FN_SDIVSI3);
    int32_t quot = (int32_t)c->fpul;
    *EDIT(int16_t, inst + 0x6Eu) = (int16_t)((rnd - quot * n_anims) + 2);

    uint32_t already_picked = 0u;
    if (*VIEW(uint32_t, FE_GAME_MODE) == 2u) {
        int32_t cur_p = *VIEW(int32_t, FE_CUR_PLAYER_SLOT);
        if (cur_p > 0) {
            uint32_t picks = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x18120u;
            uint32_t ci = *VIEW(uint32_t, FE_CHAR_INDEX);
            for (int32_t p = 0; p < cur_p; p++) {
                if (ci == *VIEW(uint32_t, picks + (uint32_t)(p << 2))) {
                    already_picked = 1u;
                }
                if (p + 1 < cur_p) SPEND(6);
            }
        }
    }
    if (frontend_char_is_unlocked(c, *VIEW(uint32_t, FE_CHAR_INDEX)) == 0u || already_picked != 0u) {
        *EDIT(int16_t, inst + 0x8Eu) = 1;
    }

    if (*VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x17DC4u) != 0u) {
        for (int32_t i = 0; i < 12; i++) {
            frontend_spawn_smoke_fx(c, inst);
            if (i + 1 < 12) SPEND(5);
        }
        for (int32_t i = 0; i < 40; i++) {
            frontend_spawn_sparkle_fx(c, inst);
            if (i + 1 < 40) SPEND(5);
        }
    }
    return inst;
}
PORT(8c0b1f20) { c->r[0] = frontend_spawn_char_preview(c); }

/* 0x8C0B2060: frontend_draw_player_label(y) */
static void frontend_draw_player_label(kr_ctx *c, int32_t y) {
    ENTER(0x8c0b2060u);
    FRAME(16);
    if (*VIEW(uint32_t, FE_GAME_MODE) != 2u) return;

    fe_font_color(c, 95u);
    uint32_t p = *VIEW(uint32_t, FE_CUR_PLAYER_SLOT);
    uint32_t str_id = (p == 0u) ? 95u : (p == 2u) ? 97u : (p == 3u) ? 98u : 96u;
    fe_font_centered(c, fe_localstr(c, str_id), y);
    fe_font_color(c, 99u);
}
PORT(8c0b2060) { frontend_draw_player_label(c, (int32_t)c->r[4]); }

/* 0x8C0B20E0: frontend_draw_colored_title(y, str) */
static void frontend_draw_colored_title(kr_ctx *c, int32_t y, uint32_t str) {
    ENTER(0x8c0b20e0u);
    FRAME(20);
    fe_font_color(c, 95u);
    fe_font_centered(c, str, y);
    fe_font_color(c, 99u);
}
PORT(8c0b20e0) { frontend_draw_colored_title(c, (int32_t)c->r[4], c->r[5]); }

/* 0x8C0B2120: frontend_char_select_update(ring_slot_array) */
static void frontend_char_select_update(kr_ctx *c, uint32_t slot_arr) {
    ENTER(0x8c0b2120u);
    FRAME(64);
    uint32_t base_spr = *VIEW(uint32_t, slot_arr + 8u);
    uint32_t cur_p = *VIEW(uint32_t, FE_CUR_PLAYER_SLOT);
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    uint32_t pad = gt + cur_p * 20u + 0x17DE0u;
    int32_t ang = *VIEW(int32_t, FE_CHAR_ANGLE) - 1217;

    if (*VIEW(int8_t, gt + cur_p + 0x17DDCu) != 0) {
        uint32_t held = *VIEW(uint32_t, pad + 0u);
        uint32_t h2 = held;
        if ((held & 512u) != 0u) h2 |= 32u;
        if ((held & 256u) != 0u) h2 |= 128u;
        *EDIT(uint32_t, pad + 0u) = h2;

        uint32_t edge = *VIEW(uint32_t, pad + 4u);
        uint32_t e2 = edge;
        if ((edge & 512u) != 0u) e2 |= 32u;
        if ((edge & 256u) != 0u) e2 |= 128u;
        *EDIT(uint32_t, pad + 4u) = e2;
    }

    *EDIT(uint32_t, FE_CHAR_INDEX) = *VIEW(uint32_t, gt + (cur_p << 2) + 0x18120u);
    frontend_draw_player_label(c, 45);
    frontend_draw_colored_title(c, 26, fe_localstr(c, 103u));

    uint32_t item = slot_arr;
    for (int32_t i = 0; i <= 6; i++) {
        int32_t ci = (*VIEW(int32_t, FE_CHAR_INDEX) + i + 10) % 13;
        int32_t spr;
        if (frontend_char_is_unlocked(c, (uint32_t)ci) != 0u) {
            int32_t rel = (*VIEW(int32_t, item + 8u) - (int32_t)base_spr) + *VIEW(int32_t, FE_CHAR_INDEX) + 10;
            spr = (rel % 13) + (int32_t)base_spr;
        } else {
            spr = (int32_t)base_spr + 13;
        }
        int32_t r2 = (fe_rcos96(ang) >> 12) - 17;
        int32_t s96 = fe_rsin96(ang);
        int16_t sx = (int16_t)(((r2 << 9) / 320) - 26);
        int16_t sy = (int16_t)((s96 >> 12) + 112);
        ON_STACK(8) {
            *EDIT(uint32_t, c->r[15] + 0u) = 0x1000u;
            *EDIT(uint32_t, c->r[15] + 4u) = 0u;
            frontend_draw_scaled_sprite(c, spr, sx, sy, 0x1999, 0x1000, 0u);
        }
        item += 32u;
        ang += 409;
        if (i < 6) SPEND(630);
    }

    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    if (*VIEW(int16_t, gt + 0x18104u) != 6) {
        uint32_t held = *VIEW(uint32_t, pad + 0u);
        if ((held & 5u) != 0u) {
            if (*VIEW(int32_t, FE_CHAR_ANGLE_VEL) == 0) {
                fe_play_sfx(c, 2304u, 93u, 64u, 0u);
            }
            *EDIT(int32_t, FE_CHAR_ANGLE_VEL) = -51;
        }
        if ((held & 10u) != 0u) {
            if (*VIEW(int32_t, FE_CHAR_ANGLE_VEL) == 0) {
                fe_play_sfx(c, 2304u, 93u, 64u, 0u);
            }
            *EDIT(int32_t, FE_CHAR_ANGLE_VEL) = 51;
        }

        int32_t vel = *VIEW(int32_t, FE_CHAR_ANGLE_VEL);
        if (vel != 0) {
            int32_t na = *VIEW(int32_t, FE_CHAR_ANGLE) + vel;
            *EDIT(int32_t, FE_CHAR_ANGLE) = na;
            if ((uint32_t)(na + 358) > 716u) {
                *EDIT(int32_t, FE_CHAR_ANGLE) = 0;
                if (vel > 0) {
                    int32_t nxt = *VIEW(int32_t, FE_CHAR_INDEX) - 1;
                    *EDIT(int32_t, FE_CHAR_INDEX) = (nxt < 0) ? 12 : nxt;
                } else {
                    int32_t nxt = *VIEW(int32_t, FE_CHAR_INDEX) + 1;
                    *EDIT(int32_t, FE_CHAR_INDEX) = (nxt > 12) ? 0 : nxt;
                }
                *EDIT(int32_t, FE_CHAR_ANGLE_VEL) = 0;
                uint32_t m = *VIEW(uint32_t, FE_CHAR_MODEL_INST);
                if (m != 0u) {
                    *EDIT(uint32_t, m + 0x10u) = *VIEW(uint32_t, m + 0x10u) | 32u;
                    *EDIT(uint32_t, FE_CHAR_MODEL_INST) = 0u;
                }
            }
        } else {
            uint32_t edge = *VIEW(uint32_t, pad + 4u);
            if ((edge & 32u) != 0u) {
                if (*VIEW(uint32_t, FE_GAME_MODE) == 2u && *VIEW(int32_t, FE_CUR_PLAYER_SLOT) > 0) {
                    uint32_t m = *VIEW(uint32_t, FE_CHAR_MODEL_INST);
                    *EDIT(uint32_t, m + 0x10u) = *VIEW(uint32_t, m + 0x10u) | 32u;
                    *EDIT(uint32_t, FE_CHAR_MODEL_INST) = 0u;
                    *EDIT(uint32_t, FE_CHAR_FINISH_TIMER) = 0u;
                    int32_t prev_p = *VIEW(int32_t, FE_CUR_PLAYER_SLOT) - 1;
                    *EDIT(int32_t, FE_CUR_PLAYER_SLOT) = prev_p;
                    *EDIT(uint32_t, FE_CHAR_INDEX) =
                        *VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + ((uint32_t)prev_p << 2) + 0x18120u);
                    fe_play_sfx(c, 2058u, 80u, 64u, 0u);
                } else {
                    c->r[4] = 0u;
                    CALL(FN_MENU_SET_FADE);
                    c->r[4] = *VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x17D90u);
                    c->r[5] = FN_MENU_MAIN_PAGE;
                    c->r[6] = 2u;
                    c->r[7] = 0u;
                    CALL(FN_MENU_SET);
                    *EDIT(int16_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x18104u) = 6;
                }
            } else if ((edge & 128u) == 0u) {
                SPEND(63); /* non-loop backward branch L2840 -> L27CA */
            } else {
                uint32_t ci = *VIEW(uint32_t, FE_CHAR_INDEX);
                if (frontend_char_is_unlocked(c, ci) != 0u && *VIEW(uint32_t, FE_CHAR_FINISH_TIMER) == 0u) {
                    if (*VIEW(uint32_t, FE_GAME_MODE) == 2u) {
                        uint32_t taken = 0u;
                        int32_t cp = *VIEW(int32_t, FE_CUR_PLAYER_SLOT);
                        uint32_t picks = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x18120u;
                        for (int32_t p = 0; p < cp; p++) {
                            if (ci == *VIEW(uint32_t, picks + (uint32_t)(p << 2))) {
                                taken = 1u;
                                SPEND(84); /* non-loop backward branch L2882 -> L27E0 */
                                break;
                            }
                            if (p + 1 < cp) SPEND(8);
                        }
                        if (taken != 0u) {
                            fe_play_sfx(c, 2053u, 80u, 64u, 0u);
                        } else if (cp < *VIEW(int32_t, FE_NUM_PLAYERS) - 1) {
                            c->r[4] = ci;
                            CALL(FN_CHAR_SELECT_VOICE);
                            uint32_t m = *VIEW(uint32_t, FE_CHAR_MODEL_INST);
                            *EDIT(uint32_t, m + 0x10u) = *VIEW(uint32_t, m + 0x10u) | 32u;
                            *EDIT(uint32_t, FE_CHAR_MODEL_INST) = 0u;
                            int32_t np = cp + 1;
                            *EDIT(int32_t, FE_CUR_PLAYER_SLOT) = np;
                            *EDIT(uint32_t, FE_CHAR_INDEX) =
                                *VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + ((uint32_t)np << 2) + 0x18120u);
                        } else {
                            c->r[4] = ci;
                            CALL(FN_CHAR_SELECT_VOICE);
                            *EDIT(uint32_t, FE_CHAR_FINISH_TIMER) = 35u;
                        }
                    } else {
                        c->r[4] = ci;
                        CALL(FN_CHAR_SELECT_VOICE);
                        CALL(0x8C0B3020u);
                        c->r[4] = 1u;
                        CALL(FN_FRONTEND_SET_STATE);
                    }
                } else {
                    fe_play_sfx(c, 2053u, 80u, 64u, 0u);
                }
            }
        }
    }

    if (*VIEW(uint32_t, FE_CHAR_MODEL_INST) == 0u &&
        *VIEW(int16_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x18106u) == 0) {
        *EDIT(uint32_t, FE_CHAR_MODEL_INST) = frontend_spawn_char_preview(c);
    }

    uint32_t ft = *VIEW(uint32_t, FE_CHAR_FINISH_TIMER);
    if (ft != 0u) {
        ft--;
        *EDIT(uint32_t, FE_CHAR_FINISH_TIMER) = ft;
        if (ft == 0u) {
            CALL(FN_PARKMAP_INIT_CURSOR);
            c->r[4] = STR_SELECT;
            c->r[5] = STR_SELECT2;
            c->r[6] = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
            CALL(FN_LEVEL_SWITCH);
            *EDIT(uint32_t, FE_CHAR_MODEL_INST) = 0u;
        }
    }

    if (*VIEW(int16_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x18104u) != 6) {
        uint32_t ci = *VIEW(uint32_t, FE_CHAR_INDEX);
        uint32_t name_str;
        if (ci == 3u) {
            name_str = fe_localstr(c, 131u);
        } else if (ci == 0u) {
            name_str = fe_localstr(c, 132u);
        } else {
            name_str = *VIEW(uint32_t, FE_CHAR_DISPLAY_NAMES + (ci << 2));
        }
        if (frontend_char_is_unlocked(c, ci) == 0u) {
            name_str = *VIEW(uint32_t, FE_CHAR_LOCKED_NAME);
        }
        int32_t nw = fe_font_width(c, name_str);
        fe_font_pos(c, (int16_t)(358 - (nw >> 1)), 194);
        fe_font_print0(c, name_str);

        uint32_t sel_str = fe_localstr(c, 109u);
        uint32_t back_id = (*VIEW(uint32_t, FE_GAME_MODE) == 2u && *VIEW(int32_t, FE_CUR_PLAYER_SLOT) > 0) ? 105u : 136u;
        uint32_t back_str = fe_localstr(c, back_id);
        int32_t sw = fe_font_width(c, sel_str);
        int32_t bw = fe_font_width(c, back_str);

        int32_t sel_x = 256 - (sw / 2);
        int32_t back_x = 480 - bw;
        if (sel_x + sw + 10 > back_x) {
            back_x += 16;
            if (sel_x + sw + 10 > back_x) {
                sel_x = back_x - (sw + 10);
            }
        }
        fe_font_pos(c, (int16_t)sel_x, 212);
        fe_font_print0(c, sel_str);
        fe_font_pos(c, (int16_t)back_x, 212);
        fe_font_print0(c, back_str);
    }

    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    *EDIT(uint32_t, gt + (*VIEW(uint32_t, FE_CUR_PLAYER_SLOT) << 2) + 0x18120u) = *VIEW(uint32_t, FE_CHAR_INDEX);
}
PORT(8c0b2120) { frontend_char_select_update(c, c->r[4]); }

/* 0x8C0B2BC0: frontend_char_select_draw_ring(ring_obj) (includes 0x8C0B2F12 tail) */
static void frontend_char_select_draw_ring(kr_ctx *c, uint32_t ring_obj) {
    ENTER(0x8c0b2bc0u);
    FRAME(48);
    int32_t ang = *VIEW(int32_t, FE_CHAR_ANGLE) - 1012;
    for (int32_t i = 0; i <= 6; i++) {
        int32_t r2 = ((fe_rcos96(ang) >> 12) - 17) - 8;
        int32_t s96 = fe_rsin96(ang);
        int16_t sx = (int16_t)((r2 << 9) / 320);
        int16_t sy = (int16_t)(((s96 >> 12) + 128) - 8);

        *EDIT(uint32_t, FE_OT_CUR) = *VIEW(uint32_t, FE_OT_CUR) + 1024u;
        ON_STACK(8) {
            *EDIT(uint32_t, c->r[15] + 0u) = 0x1000u;
            *EDIT(uint32_t, c->r[15] + 4u) = 0u;
            frontend_draw_scaled_sprite(c, *VIEW(int32_t, ring_obj + 8u), sx, sy, 0x1000, 0x1000, 0u);
        }
        *EDIT(uint32_t, FE_OT_CUR) = *VIEW(uint32_t, FE_OT_CUR) - 1024u;
        ang += 409;
        if (i < 6) SPEND(507);
    }
}
PORT(8c0b2bc0) { frontend_char_select_draw_ring(c, c->r[4]); }

/* ---- name entry screen ----------------------------------------------------------------------- */

/* 0x8C0B3020: frontend_name_entry_init() */
static void frontend_name_entry_init(kr_ctx *c) {
    ENTER(0x8c0b3020u);
    FRAME(12);
    uint32_t entry = FE_NAME_ENTRY_ARRAY + (*VIEW(uint32_t, FE_CUR_PLAYER_SLOT) << 4);
    if (*VIEW(int8_t, entry) == 0) {
        *EDIT(uint32_t, entry + 4u) = 0u;
    } else {
        c->r[4] = entry;
        CALL(FN_STRLEN);
        *EDIT(uint32_t, entry + 4u) = c->r[0];
    }
    *EDIT(int8_t, entry + 12u) = 'a';
}
PORT(8c0b3020) { frontend_name_entry_init(c); }

/* 0x8C0B3080: frontend_name_entry_update() */
static void frontend_name_entry_update(kr_ctx *c) {
    ENTER(0x8c0b3080u);
    FRAME(60);
    uint32_t cur_p = *VIEW(uint32_t, FE_CUR_PLAYER_SLOT);
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    uint32_t pad = gt + cur_p * 20u + 0x17DE0u;
    uint32_t entry = FE_NAME_ENTRY_ARRAY + (cur_p << 4);

    CALL(FN_LOCALSTR_GET_LANG);
    uint32_t lang = c->r[0];

    if (*VIEW(int8_t, gt + cur_p + 0x17DDCu) != 0) {
        uint32_t held = *VIEW(uint32_t, pad + 0u);
        uint32_t h2 = held;
        if ((held & 512u) != 0u) h2 |= 32u;
        if ((held & 256u) != 0u) h2 |= 128u;
        *EDIT(uint32_t, pad + 0u) = h2;

        uint32_t edge = *VIEW(uint32_t, pad + 4u);
        uint32_t e2 = edge;
        if ((edge & 512u) != 0u) e2 |= 32u;
        if ((edge & 256u) != 0u) e2 |= 128u;
        *EDIT(uint32_t, pad + 4u) = e2;
    }

    CALL(FN_FRONTEND_IS_READY);
    if (c->r[0] == 0u) return;

    frontend_draw_player_label(c, 45);
    frontend_draw_colored_title(c, 26, fe_localstr(c, 104u));

    if (*VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x18138u) == 0u) {
        int16_t saved_scale = *VIEW(int16_t, FE_FONT_SCALE);
        *EDIT(int16_t, FE_FONT_SCALE) = 3;

        int32_t x = 115;
        int32_t len = *VIEW(int32_t, entry + 4u);
        for (int32_t i = 0; i < len; i++) {
            fe_font_pos(c, (int16_t)x, 80);
            fe_font_print1(c, STR_FMT_CHAR, (uint32_t)(int32_t)*VIEW(int8_t, entry + (uint32_t)i));
            x += 24;
            if (i + 1 < *VIEW(int32_t, entry + 4u)) SPEND(19);
        }

        int32_t rem = 3 - *VIEW(int32_t, entry + 4u);
        for (int32_t i = 0; i < rem; i++) {
            if (i == 0 && (*VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x17DC4u) & 8u) != 0u) {
                fe_font_color(c, 95u);
            }
            fe_font_pos(c, (int16_t)x, 80);
            fe_font_print0(c, STR_DASH);
            if (i == 0 && (*VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x17DC4u) & 8u) != 0u) {
                fe_font_color(c, 98u);
            }
            x += 24;
            if (i + 1 < 3 - *VIEW(int32_t, entry + 4u)) SPEND(45);
        }
        *EDIT(int16_t, FE_FONT_SCALE) = saved_scale;
    }

    if (*VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x18138u) == 0u) {
        int32_t gx = 55;
        int32_t gy = 120;
        for (int32_t ch = 97; ch <= 124; ch++) {
            int32_t sel_ch = (int32_t)*VIEW(int8_t, entry + 12u);
            if (ch == sel_ch || ch == 123 || ch == 124) {
                fe_font_color(c, 95u);
            }
            if (ch == 123) {
                fe_font_pos(c, (int16_t)((lang >= 2u && lang <= 3u) ? gx : gx + 22), (int16_t)gy);
                fe_font_print1(c, fe_localstr(c, 99u), (uint32_t)ch);
            } else if (ch == 124) {
                if (lang == 2u) {
                    fe_font_pos(c, 103, 196);
                } else if (lang == 1u || lang == 3u) {
                    fe_font_pos(c, (int16_t)(gx + 72), (int16_t)gy);
                } else {
                    fe_font_pos(c, (int16_t)(gx + 64), (int16_t)gy);
                }
                fe_font_print1(c, fe_localstr(c, 100u), (uint32_t)ch);
            } else {
                fe_font_pos(c, (int16_t)gx, (int16_t)gy);
                fe_font_print1(c, STR_FMT_CHAR, (uint32_t)ch);
            }

            if (ch == *VIEW(int8_t, entry + 12u)) {
                uint32_t blink = *VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x17DC4u) & 4u;
                fe_font_color(c, (blink != 0u) ? 100u : 99u);
            } else if (ch == 123) {
                fe_font_color(c, 100u);
            } else if (ch == 124) {
                fe_font_color(c, 99u);
            }

            gx += 24;
            if (gx > 246) {
                gx = 55;
                gy += 20;
            }
            if (ch < 124) SPEND(302);
        }
    }

    uint32_t repeat = *VIEW(uint32_t, entry + 8u);
    uint32_t held = *VIEW(uint32_t, pad + 0u);
    uint32_t edge = *VIEW(uint32_t, pad + 4u);

    if (repeat != 0u && (edge & 15u) == 0u) {
        *EDIT(uint32_t, entry + 8u) = repeat - 1u;
    } else {
        /* Up */
        if ((held & 1u) != 0u) {
            int8_t ch = *VIEW(int8_t, entry + 12u);
            if (lang == 2u) {
                if (ch == 123) ch = 116;
                else if (ch == 124) ch = 123;
                else if (ch > 104) ch = (int8_t)(ch - 8);
                else ch = 124;
            } else {
                if (ch == 123) ch = 116;
                else if (ch == 124) ch = 119;
                else if (ch > 104) ch = (int8_t)(ch - 8);
                else if (ch <= 99) ch = (int8_t)(ch + 24);
                else if (ch <= 101) ch = 123;
                else ch = 124;
            }
            *EDIT(int8_t, entry + 12u) = ch;
        }
        /* Down */
        if ((held & 2u) != 0u) {
            int8_t ch = *VIEW(int8_t, entry + 12u);
            if (lang == 2u) {
                if (ch <= 115) {
                    ch = (int8_t)(ch + 8);
                } else if (ch <= 120) {
                    ch = 123;
                } else if (ch <= 123) {
                    ch = 124;
                } else if (ch == 124) {
                    ch = 101;
                } else {
                    ch = (int8_t)(ch - 24);
                }
            } else {
                if ((uint8_t)(ch - 116) <= 1u) ch = 123;
                else if ((uint8_t)(ch - 118) <= 2u) ch = 124;
                else if (ch <= 116) ch = (int8_t)(ch + 8);
                else if (ch == 123) ch = 100;
                else if (ch == 124) ch = 103;
                else ch = (int8_t)(ch - 24);
            }
            *EDIT(int8_t, entry + 12u) = ch;
        }
        /* Right */
        if ((held & 8u) != 0u) {
            int8_t ch = *VIEW(int8_t, entry + 12u);
            if (lang == 2u) {
                if (ch == 122) {
                    ch = 123;
                } else if (ch == 123) {
                    ch = 121;
                } else if (ch != 124) {
                    int32_t d = (int32_t)ch - 97;
                    ch = (int8_t)((d % 8 == 7) ? (ch - 7) : (ch + 1));
                }
            } else {
                if (ch > 123) {
                    ch = 121;
                } else {
                    int32_t d = (int32_t)ch - 97;
                    ch = (int8_t)((d % 8 == 7) ? (ch - 7) : (ch + 1));
                }
            }
            *EDIT(int8_t, entry + 12u) = ch;
        }
        /* Left */
        if ((held & 4u) != 0u) {
            int8_t ch = *VIEW(int8_t, entry + 12u);
            if (lang == 2u) {
                if (ch == 121) {
                    ch = 123;
                } else if (ch != 124) {
                    int32_t d = (int32_t)ch - 97;
                    if (d != 24) {
                        ch = (int8_t)(((d & 7) == 0) ? (ch + 7) : (ch - 1));
                    }
                }
            } else {
                int32_t d = (int32_t)ch - 97;
                if (d == 24) ch = 124;
                else if ((d & 7) == 0) ch = (int8_t)(ch + 7);
                else ch = (int8_t)(ch - 1);
            }
            *EDIT(int8_t, entry + 12u) = ch;
        }
        if ((held & 15u) != 0u) {
            *EDIT(uint32_t, entry + 8u) = 5u;
            fe_play_sfx(c, 2065u, 80u, 64u, 0u);
        }
    }

    edge = *VIEW(uint32_t, pad + 4u);
    if ((edge & 32u) != 0u) {
        uint32_t m = *VIEW(uint32_t, FE_CHAR_MODEL_INST);
        *EDIT(uint32_t, m + 0x10u) = *VIEW(uint32_t, m + 0x10u) | 32u;
        *EDIT(uint32_t, FE_CHAR_MODEL_INST) = 0u;
        c->r[4] = 0u;
        CALL(FN_FRONTEND_SET_STATE);
        fe_play_sfx(c, 2058u, 80u, 64u, 0u);
    } else if ((edge & 128u) != 0u) {
        int8_t ch = *VIEW(int8_t, entry + 12u);
        if (ch == 123) {
            int32_t len = *VIEW(int32_t, entry + 4u);
            if (len > 0) {
                len--;
                *EDIT(int32_t, entry + 4u) = len;
            }
            *EDIT(int8_t, entry + (uint32_t)len) = 0;
        } else if (ch == 124) {
            if (*VIEW(uint32_t, FE_GAME_MODE) == 2u && *VIEW(uint32_t, FE_CUR_PLAYER_SLOT) == 0u) {
                *EDIT(uint32_t, FE_CUR_PLAYER_SLOT) = 1u;
                uint32_t m = *VIEW(uint32_t, FE_CHAR_MODEL_INST);
                *EDIT(uint32_t, m + 0x10u) = *VIEW(uint32_t, m + 0x10u) | 32u;
                *EDIT(uint32_t, FE_CHAR_MODEL_INST) = 0u;
                c->r[4] = 0u;
                CALL(FN_FRONTEND_SET_STATE);
            } else {
                if (*VIEW(int8_t, entry) == 0) {
                    uint32_t def_name = fe_localstr(c, 56u);
                    c->r[4] = entry;
                    c->r[5] = def_name;
                    CALL(0x8C0E4A9Cu); /* strcpy */
                }
                CALL(FN_PARKMAP_INIT_CURSOR);
                c->r[4] = STR_SELECT;
                c->r[5] = STR_SELECT2;
                c->r[6] = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
                CALL(FN_LEVEL_SWITCH);
                *EDIT(uint32_t, FE_CHAR_MODEL_INST) = 0u;
            }
        } else {
            int32_t len = *VIEW(int32_t, entry + 4u);
            *EDIT(int8_t, entry + (uint32_t)len) = ch;
            len++;
            *EDIT(int32_t, entry + 4u) = len;
            if (len == 4) {
                *EDIT(int32_t, entry + 4u) = 3;
                *EDIT(int8_t, entry + 3u) = 0;
                len = 3;
            }
            if (len == 3) {
                *EDIT(int8_t, entry + 12u) = 124;
            }
        }
        fe_play_sfx(c, 2069u, 80u, 64u, 0u);
    }

    fe_font_centered(c, fe_localstr(c, 109u), 212);
    int32_t bw = fe_font_width(c, fe_localstr(c, 105u));
    int32_t bx = (lang == 2u || lang == 4u) ? (496 - bw) : (480 - bw);
    fe_font_pos(c, (int16_t)bx, 212);
    fe_font_print0(c, fe_localstr(c, 105u));
}
PORT(8c0b3080) { frontend_name_entry_update(c); }
