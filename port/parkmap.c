/* OpenMagicalRacingTour's port: park map track select, trophy room,
 * high-score screen (0x8C0B3A60-0x8C0B4CC0), and collision subsystem.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "mrt_port.h"

/* ---- global addresses (parkmap / trophy room / high scores) ---------------------------------- */

#define PM_GAME_MODE            0x8C13CE78u
#define PM_RETURN_LEVEL_A       0x8C13CE84u
#define PM_RETURN_LEVEL_B       0x8C13CE88u
#define PM_TRACK_LIST_NAMES     0x8C13CF2Cu     /* 20 bytes/entry, [0] = name ptr */
#define PM_UNLOCK_CHAR_A        0x8C176D4Cu     /* g_176D2C + 32 */
#define PM_UNLOCK_CHAR_B        0x8C176D58u     /* g_176D2C + 44 */
#define PM_SPARKLE_XY           0x8C176D64u     /* int16_t[13][2] */
#define PM_TRACK_TABLE_1P       0x8C176D98u     /* 32 bytes/entry */
#define PM_TRACK_TABLE_MP       0x8C176F38u     /* 32 bytes/entry */
#define PM_HIGHSCORE_MODE       0x8C176C58u
#define PM_TROPHY_BANNER_ID     0x8C1770D8u
#define PM_TROPHY_BANNER_TIMER  0x8C1770DCu
#define PM_TROPHY_VOICE_IDX     0x8C1770E0u
#define PM_TRACK_TITLE_PTRS     0x8C1770E4u     /* uint32_t[] */
#define PM_HIGHSCORE_ORDER      0x8C17712Cu     /* int8_t[13] */
#define PM_HIGHSCORE_INDEX      0x8C17713Cu
#define PM_NUM_PLAYERS          0x8C1CF2B8u
#define PM_CURSOR_INDEX         0x8C1D06B8u
#define PM_CURSOR_REPEAT        0x8C1D06BCu
#define PM_CURSOR_BLINK         0x8C1D06C0u
#define PM_RETURN_FLAG          0x8C1D06C4u
#define PM_SPARKLE_X            0x8C1D06C8u
#define PM_SPARKLE_Y            0x8C1D06CCu
#define PM_SPARKLE_FRAME        0x8C1D06D0u

#define STR_PM_BAR              0x8C119260u     /* "|" */
#define STR_PM_FMT_PCT          0x8C119264u     /* "%s %d@" */

/* External game & library routines */
#define FN_DRAW_SHADED_QUAD     0x8C079700u
#define FN_FONT_PRINT           0x8C07D640u
#define FN_FONT_SET_POS         0x8C07DF80u
#define FN_FONT_GET_WIDTH       0x8C07E020u
#define FN_FONT_DRAW_CENTERED   0x8C07E060u
#define FN_FONT_SET_COLOR       0x8C07E180u
#define FN_LEVEL_SWITCH         0x8C084D20u
#define FN_RAND                 0x8C084FA0u
#define FN_KART_GET_STATS       0x8C0889E0u
#define FN_VOICE_CHECK_SEEN     0x8C088F00u
#define FN_TRACK_IS_UNLOCKED    0x8C08A520u
#define FN_DRAW_TIME_STR        0x8C08B7C0u
#define FN_TRACK_GET_CHALLENGE  0x8C08BD60u
#define FN_TRACK_GET_MEDALS     0x8C08CE80u
#define FN_UNLOCK_HAS_TROPHY    0x8C08CEC0u
#define FN_KART_GET_PERCENT     0x8C08CF80u
#define FN_TRACK_NAME_TO_ID     0x8C098480u
#define FN_FRONTEND_SET_STATE   0x8C0AFCE0u
#define FN_FRONTEND_IS_READY    0x8C0AFF20u
#define FN_DRAW_SCALED_SPRITE   0x8C0B0BE0u
#define FN_DRAW_2D_OBJECT       0x8C0B0E80u
#define FN_LOCALSTR_GET         0x8C0B4E40u
#define FN_LOCALSTR_GET_LANG    0x8C0B4EC0u
#define FN_VOICE_PLAY           0x8C0D54A0u
#define FN_VOICE_STOP           0x8C0D56A0u
#define FN_SOUND_PLAY_SFX       0x8C0D5F80u
#define FN_VOICE_IS_PLAYING     0x8C0D6940u
#define FN_SPRINTF              0x8C0E49D0u

/* ---- thin helpers ---------------------------------------------------------------------------- */

static uint32_t pm_localstr(kr_ctx *c, uint32_t id) {
    c->r[4] = id;
    CALL(FN_LOCALSTR_GET);
    return c->r[0];
}

static void pm_font_pos(kr_ctx *c, int16_t x, int16_t y) {
    c->r[4] = (uint32_t)(int32_t)x;
    c->r[5] = (uint32_t)(int32_t)y;
    CALL(FN_FONT_SET_POS);
}

static void pm_font_color(kr_ctx *c, uint32_t col) {
    c->r[4] = col;
    CALL(FN_FONT_SET_COLOR);
}

static int32_t pm_font_width(kr_ctx *c, uint32_t str) {
    c->r[4] = str;
    CALL(FN_FONT_GET_WIDTH);
    return (int32_t)c->r[0];
}

static void pm_font_centered(kr_ctx *c, uint32_t str, int32_t y) {
    c->r[4] = str;
    c->r[5] = (uint32_t)y;
    CALL(FN_FONT_DRAW_CENTERED);
}

static void pm_font_print0(kr_ctx *c, uint32_t str) {
    ON_STACK(4) {
        *EDIT(uint32_t, c->r[15] + 0u) = str;
        CALL(FN_FONT_PRINT);
    }
}

static void pm_play_sfx(kr_ctx *c, uint32_t id) {
    c->r[4] = id;
    c->r[5] = 80u;
    c->r[6] = 64u;
    c->r[7] = 0u;
    CALL(FN_SOUND_PLAY_SFX);
}

static void pm_draw_scaled_sprite(kr_ctx *c, int32_t tex_idx, int16_t x, int16_t y,
                                  int16_t sx, int16_t sy, uint32_t semi) {
    ON_STACK(8) {
        *EDIT(int32_t, c->r[15] + 0u) = (int32_t)sy;
        *EDIT(uint32_t, c->r[15] + 4u) = semi;
        c->r[4] = (uint32_t)tex_idx;
        c->r[5] = (uint32_t)(int32_t)x;
        c->r[6] = (uint32_t)(int32_t)y;
        c->r[7] = (uint32_t)(int32_t)sx;
        CALL(FN_DRAW_SCALED_SPRITE);
    }
}

/* ---- park map track select ------------------------------------------------------------------- */

/* 0x8C0B3A60: parkmap_get_track_table() -> table ptr */
static uint32_t parkmap_get_track_table(kr_ctx *c) {
    ENTER(0x8c0b3a60u);
    if (*VIEW(uint32_t, PM_GAME_MODE) == 2u && *VIEW(int32_t, PM_NUM_PLAYERS) > 2) {
        return PM_TRACK_TABLE_MP;
    }
    return PM_TRACK_TABLE_1P;
}
PORT(8c0b3a60) { c->r[0] = parkmap_get_track_table(c); }

/* 0x8C0B3AA0: parkmap_draw_unlock_sparkle() */
static void parkmap_draw_unlock_sparkle(kr_ctx *c) {
    ENTER(0x8c0b3aa0u);
    FRAME(48);
    if (*VIEW(int16_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x180F4u) != 0) return;
    if (*VIEW(uint32_t, PM_GAME_MODE) != 1u) return;

    int32_t frame = *VIEW(int32_t, PM_SPARKLE_FRAME);
    if (frame != 0) {
        ON_STACK(16) {
            *EDIT(uint32_t, c->r[15] + 0u) = 0x1555u;
            *EDIT(uint32_t, c->r[15] + 4u) = 0x1555u;
            *EDIT(uint32_t, c->r[15] + 8u) = 0u;
            *EDIT(uint32_t, c->r[15] + 12u) = 2u;
            c->r[4] = 30u;
            c->r[5] = (uint32_t)((frame - 1) / 2);
            c->r[6] = *VIEW(uint32_t, PM_SPARKLE_X);
            c->r[7] = *VIEW(uint32_t, PM_SPARKLE_Y);
            CALL(FN_DRAW_2D_OBJECT);
        }
        int32_t next = *VIEW(int32_t, PM_SPARKLE_FRAME) + 1;
        *EDIT(int32_t, PM_SPARKLE_FRAME) = (next == 41) ? 0 : next;
        return;
    }

    for (int32_t i = 0; i <= 12; i++) {
        if (*VIEW(int32_t, PM_SPARKLE_FRAME) == 0) {
            c->r[4] = *VIEW(uint32_t, PM_TRACK_LIST_NAMES + (uint32_t)(i * 20));
            CALL(FN_TRACK_IS_UNLOCKED);
            if (c->r[0] != 0u) {
                c->r[4] = (uint32_t)(i + 7);
                CALL(FN_VOICE_CHECK_SEEN);
                if (c->r[0] == 0u) {
                    *EDIT(int32_t, PM_SPARKLE_X) = *VIEW(int16_t, PM_SPARKLE_XY + (uint32_t)(i * 4));
                    *EDIT(int32_t, PM_SPARKLE_Y) = *VIEW(int16_t, PM_SPARKLE_XY + (uint32_t)(i * 4 + 2));
                    *EDIT(int32_t, PM_SPARKLE_FRAME) = 1;
                }
            }
        }
        if (i < 12) SPEND(29);
    }
}
PORT(8c0b3aa0) { parkmap_draw_unlock_sparkle(c); }

/* 0x8C0B3BC0: parkmap_init_cursor() */
static void parkmap_init_cursor(kr_ctx *c) {
    ENTER(0x8c0b3bc0u);
    FRAME(36);
    *EDIT(uint32_t, PM_CURSOR_INDEX) = 0u;
    *EDIT(uint32_t, PM_SPARKLE_FRAME) = 0u;
    for (;;) {
        uint32_t tbl = parkmap_get_track_table(c);
        uint32_t idx = *VIEW(uint32_t, PM_CURSOR_INDEX);
        c->r[4] = *VIEW(uint32_t, tbl + idx * 32u + 0x18u);
        CALL(FN_TRACK_IS_UNLOCKED);
        if (c->r[0] != 0u) break;
        idx = *VIEW(uint32_t, PM_CURSOR_INDEX);
        if ((int32_t)idx > 11) break;
        *EDIT(uint32_t, PM_CURSOR_INDEX) = idx + 1u;
        SPEND(18);
    }
}
PORT(8c0b3bc0) { parkmap_init_cursor(c); }

/* 0x8C0B3C40: parkmap_nav_step(pad_ptr, table, cur_idx) -> next_node_id or 0 */
static uint32_t parkmap_nav_step(kr_ctx *c, uint32_t pad_ptr, uint32_t tbl, uint32_t cur_idx) {
    ENTER(0x8c0b3c40u);
    FRAME(16);
    uint32_t bits = *VIEW(uint32_t, pad_ptr);
    uint32_t row = tbl + (cur_idx << 5);
    uint32_t dst = 0u;
    if ((bits & 1u) != 0u) {
        dst = *VIEW(uint32_t, row + 0x0Cu);
    } else if ((bits & 2u) != 0u) {
        dst = *VIEW(uint32_t, row + 0x10u);
    } else if ((bits & 8u) != 0u) {
        dst = *VIEW(uint32_t, row + 0x08u);
    } else if ((bits & 4u) != 0u) {
        dst = *VIEW(uint32_t, row + 0x04u);
    }
    if (dst != 0u) {
        pm_play_sfx(c, 2065u);
    }
    return dst;
}
PORT(8c0b3c40) { c->r[0] = parkmap_nav_step(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0B3CC0: parkmap_draw_land_icon(land_id) (includes 0x8C0B3D3C tail) */
static void parkmap_draw_land_icon(kr_ctx *c, int32_t land_id) {
    ENTER(0x8c0b3cc0u);
    FRAME(16);
    switch (land_id) {
    case 1:
        pm_draw_scaled_sprite(c, 1, 8, 16, 0x1999, 0x1000, 4u);
        break;
    case 2:
        pm_draw_scaled_sprite(c, 2, 48, 16, 0x1999, 0x1000, 4u);
        break;
    case 3:
        pm_draw_scaled_sprite(c, 3, 16, 20, 0x1999, 0x1000, 4u);
        break;
    case 4:
        pm_draw_scaled_sprite(c, 4, 0, 16, 0x1000, 0x0A00, 0u);
        break;
    default:
        break;
    }
}
PORT(8c0b3cc0) { parkmap_draw_land_icon(c, (int32_t)c->r[4]); }

/* 0x8C0B3D80: parkmap_draw_track_medals(track_id) */
static void parkmap_draw_track_medals(kr_ctx *c, int32_t track_id) {
    ENTER(0x8c0b3d80u);
    FRAME(40);
    c->r[4] = (uint32_t)track_id;
    CALL(FN_TRACK_GET_MEDALS);
    int32_t medals = (int32_t)c->r[0];

    if (*VIEW(uint32_t, PM_GAME_MODE) != 1u) return;

    if (track_id <= 9) {
        if (track_id != 6) {
            pm_draw_scaled_sprite(c, (medals > 0) ? 17 : 10, 434, 60, 3072, 3072, 2u);
            pm_draw_scaled_sprite(c, (medals > 1) ? 15 : 8, 430, 85, 3072, 3072, 2u);
            pm_draw_scaled_sprite(c, (medals > 2) ? 16 : 9, 436, 110, 3072, 3072, 2u);
        }
        c->r[4] = (uint32_t)track_id;
        CALL(FN_TRACK_GET_CHALLENGE);
        pm_draw_scaled_sprite(c, ((int32_t)c->r[0] > 7) ? 18 : 11, 372, 60, 0x1000, 0x1000, 2u);
        return;
    }

    if (track_id == 12) {
        pm_draw_scaled_sprite(c, (medals > 0) ? 14 : 7, 420, 60, 0x1000, 0x1000, 2u);
    } else if (track_id == 10) {
        pm_draw_scaled_sprite(c, (medals > 0) ? 12 : 5, 416, 64, 0x1000, 0x1000, 2u);
    } else if (track_id == 11) {
        pm_draw_scaled_sprite(c, (medals > 0) ? 13 : 6, 418, 64, 0x1000, 0x1000, 2u);
    }
}
PORT(8c0b3d80) { parkmap_draw_track_medals(c, (int32_t)c->r[4]); }

/* 0x8C0B3EE0: parkmap_update() (includes 0x8C0B4028 tail) */
static void parkmap_update(kr_ctx *c) {
    ENTER(0x8c0b3ee0u);
    FRAME(56);
    uint32_t pad_held_ptr = IN_FRAME(0);
    uint32_t tbl = parkmap_get_track_table(c);
    CALL(FN_FRONTEND_IS_READY);
    if (c->r[0] == 0u) return;

    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    uint32_t pad_held = 0u;
    uint32_t pad_edge = 0u;
    if (*VIEW(uint32_t, PM_GAME_MODE) == 2u) {
        int32_t np = *VIEW(int32_t, PM_NUM_PLAYERS);
        for (int32_t p = 0; p < np; p++) {
            uint32_t h = *VIEW(uint32_t, gt + 0x17DE0u + (uint32_t)(p * 20));
            uint32_t e = *VIEW(uint32_t, gt + 0x17DE4u + (uint32_t)(p * 20));
            if (*VIEW(int8_t, gt + 0x17DDCu + (uint32_t)p) != 0) {
                uint32_t h2 = h;
                if ((h & 512u) != 0u) h2 |= 32u;
                if ((h & 256u) != 0u) pad_held |= 128u;
                pad_held |= h2;

                uint32_t e2 = e;
                if ((e & 512u) != 0u) e2 |= 32u;
                if ((e & 256u) != 0u) pad_edge |= 128u;
                pad_edge |= e2;
            } else {
                pad_held |= h;
                pad_edge |= e;
            }
            if (p + 1 < np) SPEND(61);
        }
    } else if (*VIEW(int8_t, gt + 0x17DDCu) != 0) {
        uint32_t h = *VIEW(uint32_t, gt + 0x17DE0u);
        uint32_t h2 = h;
        if ((h & 512u) != 0u) h2 |= 32u;
        if ((h & 256u) != 0u) h2 |= 128u;
        pad_held = h2;

        uint32_t e = *VIEW(uint32_t, gt + 0x17DE4u);
        uint32_t e2 = e;
        if ((e & 512u) != 0u) e2 |= 32u;
        if ((e & 256u) != 0u) e2 |= 128u;
        pad_edge = e2;
    } else {
        pad_held = *VIEW(uint32_t, gt + 0x17DE0u);
        pad_edge = *VIEW(uint32_t, gt + 0x17DE4u);
    }
    *EDIT(uint32_t, pad_held_ptr) = pad_held;

    uint32_t all_unlocked = 0u;
    c->r[4] = 1u;
    CALL(FN_UNLOCK_HAS_TROPHY);
    uint32_t mode = *VIEW(uint32_t, PM_GAME_MODE);
    if (c->r[0] != 0u || mode == 2u || mode == 3u) {
        all_unlocked = 1u;
        uint32_t icons = *VIEW(uint32_t, *VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x60u) + 0x118u);
        *EDIT(uint32_t, icons + 32u) = *VIEW(uint32_t, icons + 40u);
    }

    for (int32_t i = 0; i <= 12; i++) {
        uint32_t icons = *VIEW(uint32_t, *VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x60u) + 0x118u);
        uint32_t icon_idx = *VIEW(uint32_t, tbl + (uint32_t)(i * 32));
        uint32_t icon = icons + icon_idx * 32u;
        uint32_t tname = *VIEW(uint32_t, tbl + (uint32_t)(i * 32) + 0x18u);

        c->r[4] = tname;
        CALL(FN_TRACK_IS_UNLOCKED);
        if (c->r[0] == 0u || all_unlocked != 0u) {
            *EDIT(uint16_t, icon + 0x0Cu) = (uint16_t)(*VIEW(uint16_t, icon + 0x0Cu) | 0x0200u);
            *EDIT(uint32_t, icon + 0x00u) = *VIEW(uint32_t, icon + 0x04u);
        } else {
            c->r[4] = tname;
            CALL(FN_TRACK_NAME_TO_ID);
            c->r[4] = c->r[0];
            CALL(FN_TRACK_GET_MEDALS);
            if (c->r[0] == 0u) {
                *EDIT(uint32_t, icon + 0x00u) = *VIEW(uint32_t, icon + 0x04u);
            }
        }
        if (i < 12) SPEND(89);
    }

    uint32_t cur = *VIEW(uint32_t, PM_CURSOR_INDEX);
    uint32_t icons = *VIEW(uint32_t, *VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x60u) + 0x118u);
    uint32_t cur_icon = icons + (*VIEW(uint32_t, tbl + (cur << 5)) << 5);

    uint32_t rep = *VIEW(uint32_t, PM_CURSOR_REPEAT);
    if (rep != 0u && (pad_edge & 0x0Fu) == 0u) {
        *EDIT(uint32_t, PM_CURSOR_REPEAT) = rep - 1u;
    } else {
        uint32_t nav = parkmap_nav_step(c, pad_held_ptr, tbl, cur);
        if (nav != 0u) {
            c->r[4] = *VIEW(uint32_t, tbl + (cur << 5) + 0x18u);
            CALL(FN_TRACK_IS_UNLOCKED);
            if (c->r[0] != 0u || all_unlocked != 0u) {
                *EDIT(uint16_t, cur_icon + 0x0Cu) = (uint16_t)(*VIEW(uint16_t, cur_icon + 0x0Cu) & (uint16_t)~0x0200u);
            } else {
                *EDIT(uint16_t, cur_icon + 0x0Cu) = (uint16_t)(*VIEW(uint16_t, cur_icon + 0x0Cu) | 0x0200u);
            }
            cur = nav - 6u;
            *EDIT(uint32_t, PM_CURSOR_INDEX) = cur;
            icons = *VIEW(uint32_t, *VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x60u) + 0x118u);
            cur_icon = icons + (*VIEW(uint32_t, tbl + (cur << 5)) << 5);
            *EDIT(uint32_t, PM_CURSOR_BLINK) = 0u;
        }
        if ((pad_held & 0x0Fu) != 0u) {
            *EDIT(uint32_t, PM_CURSOR_REPEAT) = 5u;
        }
    }

    uint32_t blink = *VIEW(uint32_t, PM_CURSOR_BLINK);
    *EDIT(uint32_t, PM_CURSOR_BLINK) = blink + 1u;
    if ((blink & 15u) <= 5u) {
        *EDIT(uint16_t, cur_icon + 0x0Cu) = (uint16_t)(*VIEW(uint16_t, cur_icon + 0x0Cu) | 0x0200u);
    } else {
        *EDIT(uint16_t, cur_icon + 0x0Cu) = (uint16_t)(*VIEW(uint16_t, cur_icon + 0x0Cu) & (uint16_t)~0x0200u);
    }

    int32_t preview_spr = *VIEW(int32_t, cur_icon + 0x08u);
    if (preview_spr != 0) {
        pm_draw_scaled_sprite(c, preview_spr, 280, 22, 0x1000, 0x0A00, 1u);
    }

    cur = *VIEW(uint32_t, PM_CURSOR_INDEX);
    parkmap_draw_land_icon(c, *VIEW(int32_t, tbl + (cur << 5) + 0x1Cu));

    c->r[4] = *VIEW(uint32_t, tbl + (cur << 5) + 0x18u);
    CALL(FN_TRACK_IS_UNLOCKED);
    if (c->r[0] != 0u) {
        c->r[4] = *VIEW(uint32_t, tbl + (*VIEW(uint32_t, PM_CURSOR_INDEX) << 5) + 0x18u);
        CALL(FN_TRACK_NAME_TO_ID);
        parkmap_draw_track_medals(c, (int32_t)c->r[0]);
    }
    parkmap_draw_unlock_sparkle(c);

    if ((pad_edge & 0x80u) != 0u) {
        uint32_t row = tbl + (*VIEW(uint32_t, PM_CURSOR_INDEX) << 5);
        c->r[4] = *VIEW(uint32_t, row + 0x18u);
        CALL(FN_TRACK_IS_UNLOCKED);
        if (c->r[0] != 0u) {
            row = tbl + (*VIEW(uint32_t, PM_CURSOR_INDEX) << 5);
            c->r[4] = *VIEW(uint32_t, row + 0x14u);
            c->r[5] = *VIEW(uint32_t, row + 0x18u);
            c->r[6] = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
            CALL(FN_LEVEL_SWITCH);
            pm_play_sfx(c, 2069u);
        } else {
            pm_play_sfx(c, 2053u);
        }
    } else if ((pad_edge & 0x20u) != 0u) {
        uint32_t m = *VIEW(uint32_t, PM_GAME_MODE);
        if ((m - 2u) <= 1u) {
            if (m == 3u) {
                *EDIT(uint32_t, PM_RETURN_FLAG) = 1u;
            }
            c->r[4] = *VIEW(uint32_t, PM_RETURN_LEVEL_A);
            c->r[5] = *VIEW(uint32_t, PM_RETURN_LEVEL_B);
            c->r[6] = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
            CALL(FN_LEVEL_SWITCH);
        } else {
            c->r[4] = 1u;
            CALL(FN_FRONTEND_SET_STATE);
        }
        pm_play_sfx(c, 2058u);
    }

    if (*VIEW(uint32_t, PM_GAME_MODE) == 1u) {
        int32_t w = pm_font_width(c, pm_localstr(c, 107u));
        pm_font_pos(c, (int16_t)(427 - w), 210);
        pm_font_print0(c, pm_localstr(c, 107u));
        pm_font_pos(c, (int16_t)(407 - w), 210);
        pm_font_print0(c, STR_PM_BAR);
    } else {
        int32_t w = pm_font_width(c, pm_localstr(c, 105u));
        pm_font_pos(c, (int16_t)(407 - w), 210);
        pm_font_print0(c, pm_localstr(c, 105u));
    }
    pm_font_pos(c, 44, 210);
    pm_font_print0(c, pm_localstr(c, 109u));
}
PORT(8c0b3ee0) { parkmap_update(c); }

/* ---- trophy room ----------------------------------------------------------------------------- */

/* 0x8C0B44E0: trophy_track_index(idx) -> idx + (idx > 5) */
static int32_t trophy_track_index(kr_ctx *c, int32_t idx) {
    ENTER(0x8c0b44e0u);
    return idx + (idx > 5);
}
PORT(8c0b44e0) { c->r[0] = (uint32_t)trophy_track_index(c, (int32_t)c->r[4]); }

/* 0x8C0B4500: trophy_room_update() */
static void trophy_room_update(kr_ctx *c) {
    ENTER(0x8c0b4500u);
    FRAME(196);
    static const uint32_t k_voice_ids[5] = {23u, 24u, 25u, 26u, 31u};

    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    uint32_t pad = gt + 0x17DE0u;
    uint32_t icons = *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x60u) + 0x118u);

    if (*VIEW(int8_t, gt + 0x17DDCu) != 0) {
        uint32_t h = *VIEW(uint32_t, pad + 0u);
        uint32_t h2 = h;
        if ((h & 512u) != 0u) h2 |= 32u;
        if ((h & 256u) != 0u) h2 |= 128u;
        *EDIT(uint32_t, pad + 0u) = h2;

        uint32_t e = *VIEW(uint32_t, pad + 4u);
        uint32_t e2 = e;
        if ((e & 512u) != 0u) e2 |= 32u;
        if ((e & 256u) != 0u) e2 |= 128u;
        *EDIT(uint32_t, pad + 4u) = e2;
    }

    if (*VIEW(int16_t, gt + 0x18104u) != 6) {
        uint32_t lbl = pm_localstr(c, 107u);
        CALL(FN_KART_GET_PERCENT);
        uint32_t pct = c->r[0];
        uint32_t buf = IN_FRAME(0);
        ON_STACK(12) {
            *EDIT(uint32_t, c->r[15] + 0u) = STR_PM_FMT_PCT;
            *EDIT(uint32_t, c->r[15] + 4u) = lbl;
            *EDIT(uint32_t, c->r[15] + 8u) = pct;
            c->r[4] = buf;
            CALL(FN_SPRINTF);
        }
        pm_font_centered(c, buf, 16);
    }

    for (int32_t i = 0; i < 9; i++) {
        c->r[4] = (uint32_t)trophy_track_index(c, i);
        CALL(FN_TRACK_GET_MEDALS);
        if ((int32_t)c->r[0] <= 0) {
            uint32_t p = icons + 812u + (uint32_t)(i * 32);
            *EDIT(uint16_t, p) = (uint16_t)(*VIEW(uint16_t, p) | 0x0200u);
        }
        if (i < 8) SPEND(18);
    }
    for (int32_t i = 0; i < 9; i++) {
        c->r[4] = (uint32_t)trophy_track_index(c, i);
        CALL(FN_TRACK_GET_MEDALS);
        if ((int32_t)c->r[0] <= 1) {
            uint32_t p = icons + 1484u + (uint32_t)(i * 32);
            *EDIT(uint16_t, p) = (uint16_t)(*VIEW(uint16_t, p) | 0x0200u);
        }
        if (i < 8) SPEND(21);
    }
    for (int32_t i = 0; i < 9; i++) {
        c->r[4] = (uint32_t)trophy_track_index(c, i);
        CALL(FN_TRACK_GET_MEDALS);
        if ((int32_t)c->r[0] <= 2) {
            uint32_t p = icons + 1196u + (uint32_t)(i * 32);
            *EDIT(uint16_t, p) = (uint16_t)(*VIEW(uint16_t, p) | 0x0200u);
        }
        if (i < 8) SPEND(21);
    }

    c->r[4] = 11u;
    CALL(FN_TRACK_GET_MEDALS);
    if ((int32_t)c->r[0] <= 0) {
        *EDIT(uint16_t, icons + 0x48Cu) = (uint16_t)(*VIEW(uint16_t, icons + 0x48Cu) | 0x0200u);
    }
    c->r[4] = 10u;
    CALL(FN_TRACK_GET_MEDALS);
    if ((int32_t)c->r[0] <= 0) {
        *EDIT(uint16_t, icons + 0x44Cu) = (uint16_t)(*VIEW(uint16_t, icons + 0x44Cu) | 0x0200u);
    }
    c->r[4] = 12u;
    CALL(FN_TRACK_GET_MEDALS);
    if ((int32_t)c->r[0] <= 0) {
        *EDIT(uint16_t, icons + 0x46Cu) = (uint16_t)(*VIEW(uint16_t, icons + 0x46Cu) | 0x0200u);
    }

    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    if (*VIEW(int16_t, gt + 0x18104u) != 6 && (*VIEW(uint32_t, pad + 4u) & 128u) != 0u) {
        *EDIT(uint32_t, PM_TROPHY_BANNER_TIMER) = 0u;
        c->r[4] = 0u;
        CALL(FN_FRONTEND_SET_STATE);
        CALL(FN_VOICE_STOP);
        pm_play_sfx(c, 2069u);
    } else if (*VIEW(int16_t, gt + 0x18104u) != 6 && (*VIEW(uint32_t, pad + 4u) & 32u) != 0u) {
        *EDIT(uint32_t, PM_TROPHY_BANNER_TIMER) = 0u;
        *EDIT(uint32_t, PM_RETURN_FLAG) = 1u;
        c->r[4] = *VIEW(uint32_t, PM_RETURN_LEVEL_A);
        c->r[5] = *VIEW(uint32_t, PM_RETURN_LEVEL_B);
        c->r[6] = gt;
        CALL(FN_LEVEL_SWITCH);
        pm_play_sfx(c, 2058u);
    }

    CALL(FN_VOICE_IS_PLAYING);
    if (c->r[0] == 0u) {
        c->r[4] = 5u;
        CALL(FN_VOICE_CHECK_SEEN);
        if (c->r[0] == 0u) {
            c->r[4] = 32u;
            c->r[5] = 1u;
            CALL(FN_VOICE_PLAY);
        }
        gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        if (*VIEW(int16_t, gt + 0x18104u) != 6) {
            uint32_t mask = (*VIEW(int8_t, gt + 0x17DDCu) != 0) ? 1u : 1024u;
            if ((*VIEW(uint32_t, pad + 4u) & mask) != 0u) {
                int32_t vi = *VIEW(int32_t, PM_TROPHY_VOICE_IDX);
                if (vi < 0) {
                    CALL(FN_RAND);
                    vi = (int32_t)c->r[0] % 5;
                    *EDIT(int32_t, PM_TROPHY_VOICE_IDX) = vi;
                }
                c->r[4] = k_voice_ids[vi];
                c->r[5] = 1u;
                CALL(FN_VOICE_PLAY);
                int32_t nv = *VIEW(int32_t, PM_TROPHY_VOICE_IDX) + 1;
                *EDIT(int32_t, PM_TROPHY_VOICE_IDX) = (nv == 5) ? 0 : nv;
            }
        }
    }

    if (*VIEW(int16_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x18104u) == 6) return;

    CALL(FN_LOCALSTR_GET_LANG);
    int32_t next_x;
    if (c->r[0] == 1u) {
        pm_font_pos(c, 16, 210);
        pm_font_print0(c, pm_localstr(c, 108u));
        next_x = pm_font_width(c, pm_localstr(c, 108u)) + 24;
    } else {
        CALL(FN_LOCALSTR_GET_LANG);
        if (c->r[0] == 3u) {
            pm_font_pos(c, 16, 210);
            pm_font_print0(c, pm_localstr(c, 108u));
            next_x = pm_font_width(c, pm_localstr(c, 108u)) + 30;
        } else {
            pm_font_pos(c, 24, 210);
            pm_font_print0(c, pm_localstr(c, 108u));
            next_x = pm_font_width(c, pm_localstr(c, 108u)) + 56;
        }
    }

    pm_font_pos(c, (int16_t)next_x, 210);
    pm_font_print0(c, pm_localstr(c, 106u));

    int32_t bw = pm_font_width(c, pm_localstr(c, 105u));
    pm_font_pos(c, (int16_t)(488 - bw), 210);
    pm_font_print0(c, pm_localstr(c, 105u));

    uint32_t banner_t = *VIEW(uint32_t, PM_TROPHY_BANNER_TIMER);
    if (banner_t != 0u) {
        *EDIT(uint32_t, PM_TROPHY_BANNER_TIMER) = banner_t - 1u;
        pm_font_centered(c, pm_localstr(c, 116u), 96);
        uint32_t bid = *VIEW(uint32_t, PM_TROPHY_BANNER_ID);
        if (bid == 1u) {
            pm_font_centered(c, pm_localstr(c, 133u), 120);
        }
        if (*VIEW(uint32_t, PM_TROPHY_BANNER_ID) == 2u) {
            pm_font_centered(c, *VIEW(uint32_t, PM_UNLOCK_CHAR_A), 120);
        }
        if (*VIEW(uint32_t, PM_TROPHY_BANNER_ID) == 3u) {
            pm_font_centered(c, *VIEW(uint32_t, PM_UNLOCK_CHAR_B), 120);
        }
        gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        ON_STACK(40) {
            *EDIT(uint32_t, c->r[15] + 0u) = 80u;
            *EDIT(uint32_t, c->r[15] + 4u) = 288u;
            *EDIT(uint32_t, c->r[15] + 8u) = 560u;
            *EDIT(uint32_t, c->r[15] + 12u) = 288u;
            *EDIT(uint32_t, c->r[15] + 16u) = 0u;
            *EDIT(uint32_t, c->r[15] + 20u) = 0u;
            *EDIT(uint32_t, c->r[15] + 24u) = 0u;
            *EDIT(uint32_t, c->r[15] + 28u) = 0u;
            *EDIT(uint32_t, c->r[15] + 32u) = *VIEW(uint32_t, gt + 0x74u);
            *EDIT(uint32_t, c->r[15] + 36u) = *VIEW(uint32_t, gt + 0x38u) - 8u;
            c->r[4] = 80u;
            c->r[5] = 184u;
            c->r[6] = 560u;
            c->r[7] = 184u;
            CALL(FN_DRAW_SHADED_QUAD);
        }
        return;
    }

    c->r[4] = 1u;
    CALL(FN_UNLOCK_HAS_TROPHY);
    if (c->r[0] != 0u) {
        c->r[4] = 20u;
        CALL(FN_VOICE_CHECK_SEEN);
        if (c->r[0] == 0u) {
            c->r[4] = 27u;
            c->r[5] = 1u;
            CALL(FN_VOICE_PLAY);
            *EDIT(uint32_t, PM_TROPHY_BANNER_TIMER) = 300u;
            *EDIT(uint32_t, PM_TROPHY_BANNER_ID) = 1u;
            return;
        }
    }
    c->r[4] = 3u;
    CALL(FN_UNLOCK_HAS_TROPHY);
    if (c->r[0] != 0u) {
        c->r[4] = 22u;
        CALL(FN_VOICE_CHECK_SEEN);
        if (c->r[0] == 0u) {
            c->r[4] = 13u;
            c->r[5] = 1u;
            CALL(FN_VOICE_PLAY);
            *EDIT(uint32_t, PM_TROPHY_BANNER_TIMER) = 300u;
            *EDIT(uint32_t, PM_TROPHY_BANNER_ID) = 2u;
            return;
        }
    }
    c->r[4] = 4u;
    CALL(FN_UNLOCK_HAS_TROPHY);
    if (c->r[0] != 0u) {
        c->r[4] = 21u;
        CALL(FN_VOICE_CHECK_SEEN);
        if (c->r[0] == 0u) {
            c->r[4] = 28u;
            c->r[5] = 1u;
            CALL(FN_VOICE_PLAY);
            *EDIT(uint32_t, PM_TROPHY_BANNER_TIMER) = 300u;
            *EDIT(uint32_t, PM_TROPHY_BANNER_ID) = 3u;
        }
    }
}
PORT(8c0b4500) { trophy_room_update(c); }

/* ---- high-score screen ----------------------------------------------------------------------- */

/* 0x8C0B4B80: highscore_set_mode(v) */
static void highscore_set_mode(kr_ctx *c, uint32_t v) {
    ENTER(0x8c0b4b80u);
    *EDIT(uint32_t, PM_HIGHSCORE_MODE) = v;
}
PORT(8c0b4b80) { highscore_set_mode(c, c->r[4]); }

/* 0x8C0B4BA0: highscore_get_mode() -> mode */
static uint32_t highscore_get_mode(kr_ctx *c) {
    ENTER(0x8c0b4ba0u);
    return *VIEW(uint32_t, PM_HIGHSCORE_MODE);
}
PORT(8c0b4ba0) { c->r[0] = highscore_get_mode(c); }

/* 0x8C0B4BC0: highscore_prev_track() */
static void highscore_prev_track(kr_ctx *c) {
    ENTER(0x8c0b4bc0u);
    FRAME(8);
    int32_t idx = *VIEW(int32_t, PM_HIGHSCORE_INDEX) - 1;
    *EDIT(int32_t, PM_HIGHSCORE_INDEX) = (idx == -1) ? 12 : idx;
    pm_play_sfx(c, 2065u);
}
PORT(8c0b4bc0) { highscore_prev_track(c); }

/* 0x8C0B4C00: highscore_next_track() */
static void highscore_next_track(kr_ctx *c) {
    ENTER(0x8c0b4c00u);
    FRAME(8);
    int32_t idx = *VIEW(int32_t, PM_HIGHSCORE_INDEX) + 1;
    *EDIT(int32_t, PM_HIGHSCORE_INDEX) = (idx == 13) ? 0 : idx;
    pm_play_sfx(c, 2065u);
}
PORT(8c0b4c00) { highscore_next_track(c); }

/* 0x8C0B4C40: highscore_draw_row(x, y, name_str, time_ptr, time_dx) */
static void highscore_draw_row(kr_ctx *c, int32_t x, int32_t y, uint32_t name_str,
                               uint32_t time_ptr, int32_t time_dx) {
    ENTER(0x8c0b4c40u);
    FRAME(36);
    pm_font_pos(c, (int16_t)x, (int16_t)y);
    pm_font_color(c, 95u);
    pm_font_print0(c, name_str);
    pm_font_color(c, 98u);
    c->r[4] = time_ptr;
    c->r[5] = (uint32_t)(x + time_dx);
    c->r[6] = (uint32_t)y;
    CALL(FN_DRAW_TIME_STR);
}
PORT(8c0b4c40) {
    highscore_draw_row(c, (int32_t)c->r[4], (int32_t)c->r[5], c->r[6], c->r[7],
                       *VIEW(int32_t, c->r[15] + 0u));
}

/* 0x8C0B4CC0: highscore_draw_screen() */
static void highscore_draw_screen(kr_ctx *c) {
    ENTER(0x8c0b4cc0u);
    FRAME(48);
    int32_t trk = *VIEW(int8_t, PM_HIGHSCORE_ORDER + *VIEW(uint32_t, PM_HIGHSCORE_INDEX));
    CALL(FN_FRONTEND_IS_READY);
    if (c->r[0] == 0u) return;

    CALL(FN_KART_GET_STATS);
    uint32_t stats = c->r[0];

    pm_font_color(c, 95u);
    pm_font_centered(c, pm_localstr(c, 71u), 24);
    pm_font_color(c, 99u);
    pm_font_centered(c, *VIEW(uint32_t, PM_TRACK_TITLE_PTRS + ((uint32_t)trk << 2)), 48);
    pm_font_color(c, 95u);
    pm_font_centered(c, pm_localstr(c, 5u), 72);
    pm_font_color(c, 99u);

    uint32_t name_p = stats + ((uint32_t)trk << 5) + 660u;
    uint32_t time_p = stats + ((uint32_t)trk << 5) + 664u;
    int32_t y = 96;
    for (int32_t i = 0; i <= 2; i++) {
        ON_STACK(4) {
            *EDIT(uint32_t, c->r[15] + 0u) = 66u;
            highscore_draw_row(c, 166, y, name_p, time_p, 66);
        }
        name_p += 7u;
        time_p += 7u;
        y += 24;
        if (i < 2) SPEND(17);
    }

    if ((uint32_t)(trk - 10) > 2u) {
        pm_font_color(c, 95u);
        pm_font_centered(c, pm_localstr(c, 4u), y);
        pm_font_color(c, 99u);
        ON_STACK(4) {
            *EDIT(uint32_t, c->r[15] + 0u) = 66u;
            highscore_draw_row(c, 166, y + 22, stats + ((uint32_t)trk << 5) + 681u,
                               stats + ((uint32_t)trk << 5) + 685u, 66);
        }
    }
    pm_font_centered(c, pm_localstr(c, 89u), 210);
}
PORT(8c0b4cc0) { highscore_draw_screen(c); }

/* ==============================================================================================
 * Collision subsystem (0x8C0BCFA0, 0x8C0BE0E0-0x8C0BFEA0 — 26 routines)
 * ============================================================================================== */

/* ---- collision globals & external callees ---------------------------------------------------- */

#define COL_GAME_TRACKER_PTR    0x8C12380Cu
#define COL_GROUP_TABLE_A       0x8C17884Cu     /* uint32_t[16] */
#define COL_GROUP_TABLE_B       0x8C17888Cu     /* uint32_t[16] */
#define COL_GROUP_TABLE_C       0x8C1788CCu     /* uint32_t[16] */

#define COL_SCRATCH_BASE        0x8C1A812Cu
#define COL_LINE_WORK           0x8C1A81CCu
#define COL_INST_WORK           0x8C1A81F4u
#define COL_INST_INFO           0x8C1A82B0u
#define COL_TRI2D_VERTS         0x8C1A8520u     /* int16_t[6] */

#define COL_GTE_RT              0x8C1A89A0u     /* 9 x int16_t rotation matrix */
#define COL_GTE_V0              0x8C1A89F8u     /* 3 x int16_t input vector */
#define COL_GTE_MAC0            0x8C1A8C88u
#define COL_GTE_MAC1            0x8C1A8C90u     /* 3 x int32_t result */
#define COL_GTE_TR              0x8C1A8D40u     /* 3 x int32_t translation */
#define COL_GTE_IR_OUT          0x8C1A957Cu     /* 3 x int32_t rotated result */
#define COL_GTE_IR_IN           0x8C1A95C8u     /* 4 x uint32_t input */

#define COL_BOX_P2_PTR          0x8C1D06DCu
#define COL_BOX_N1_PTR          0x8C1D06E0u
#define COL_BOX_T2              0x8C1D06E4u
#define COL_BOX_P1_PTR          0x8C1D06E8u
#define COL_BOX_T1              0x8C1D06ECu
#define COL_BOX_N2_PTR          0x8C1D06F0u

#define FN_GTE_ROTMUL           0x8C05FFC0u
#define FN_GTE_ROTTRANS         0x8C0600C0u
#define FN_GAMEPAD_CLEAR        0x8C085B40u
#define FN_MATH_VECLEN          0x8C090280u
#define FN_PIPE3D_INVERT_MAT    0x8C091820u
#define FN_SIGNAL_HANDLE        0x8C09C6A0u
#define FN_COL_LINE_TRIS        0x8C0C0F60u
#define FN_COL_LINE_BOXES       0x8C0C11C0u
#define FN_COL_SPHERE_FACE      0x8C0C1820u
#define FN_COL_SPHERE_HFACE     0x8C0C1C00u
#define FN_COL_GET_INST_FLAGS   0x8C0C1D00u
#define FN_SDIVSI3              0x8C0E840Eu

#define FN_COL_INST_PAIR        0x8C0BCFA0u
#define FN_COL_INST_BROAD       0x8C0BE0E0u
#define FN_COL_SPHERE_BOX       0x8C0BE3A0u
#define FN_COL_POINT_CLAMP_BOX  0x8C0BE6C0u
#define FN_COL_SPHERE_POINT     0x8C0BE760u
#define FN_COL_GTE_READ_SVEC    0x8C0BE920u
#define FN_COL_INST_TERRAIN     0x8C0BE960u
#define FN_COL_PT_IN_TRI_2D     0x8C0BEC00u
#define FN_COL_INSERT_TWO_HITS  0x8C0BF320u
#define FN_COL_BOX_FACE_YZ      0x8C0BF400u
#define FN_COL_BOX_FACE_XZ      0x8C0BF440u
#define FN_COL_BOX_FACE_XY      0x8C0BF480u
#define FN_COL_LINE_BOX_FACE    0x8C0BF4C0u
#define FN_COL_LINE_BOX         0x8C0BF5A0u
#define FN_COL_CLOSEST_ON_SEG   0x8C0BF7C0u
#define FN_COL_SPHERE_BSP_BBOX  0x8C0BFAA0u
#define FN_COL_BSP_WALK         0x8C0BFB20u
#define FN_COL_TERRAIN_RESOLVE  0x8C0BFDA0u

/* ---- local pure helpers (no static mutable state) -------------------------------------------- */

static inline uint8_t col_r8(uint32_t addr) { return *VIEW(uint8_t, addr); }
static inline uint16_t col_r16(uint32_t addr) { return *VIEW(uint16_t, addr); }
static inline uint32_t col_r32(uint32_t addr) { return *VIEW(uint32_t, addr); }
static inline void col_w16(uint32_t addr, uint16_t v) { *EDIT(uint16_t, addr) = v; }
static inline void col_w32(uint32_t addr, uint32_t v) { *EDIT(uint32_t, addr) = v; }

static int32_t col_sdiv(kr_ctx *c, int32_t num, int32_t den) {
    c->r[4] = (uint32_t)num;
    c->r[5] = (uint32_t)den;
    CALL(FN_SDIVSI3);
    return (int32_t)c->fpul;
}

static int32_t col_abs32(int32_t v) {
    return (v < 0) ? -v : v;
}

/* Fast 3D length approximation scaled by 32: 30*max + 12*mid + 9*min. */
static int32_t col_approx_dist32(int32_t dx, int32_t dy, int32_t dz) {
    int32_t a = col_abs32(dx);
    int32_t b = col_abs32(dy);
    int32_t d = col_abs32(dz);
    if (a < b) { int32_t t = a; a = b; b = t; }
    if (a < d) { int32_t t = a; a = d; d = t; }
    if (b < d) { int32_t t = b; b = d; d = t; }
    return a * 30 + b * 12 + d * 9;
}

static int col_is_solid_type(uint8_t t) {
    return (t == 9u) || ((uint8_t)(t - 3u) <= 2u);
}

static int col_is_attack_type(uint8_t t) {
    return (uint8_t)(t - 6u) <= 3u;
}

static int col_pair_types_match(uint32_t flags_a, uint8_t ta, uint32_t flags_b, uint8_t tb) {
    if ((flags_a & 0x08000000u) != 0u && col_is_attack_type(ta) && col_is_solid_type(tb)) {
        return 1;
    }
    if ((flags_b & 0x08000000u) != 0u && col_is_attack_type(tb) && col_is_solid_type(ta)) {
        return 1;
    }
    if (col_is_solid_type(ta) && (col_is_solid_type(tb) || tb <= 2u)) {
        return 1;
    }
    if (ta <= 2u && col_is_solid_type(tb)) {
        return 1;
    }
    return 0;
}

static void col_gte_load_rot(uint32_t m) {
    col_w16(COL_GTE_RT + 0x00u, col_r16(m + 0x00u));
    col_w16(COL_GTE_RT + 0x02u, col_r16(m + 0x02u));
    col_w16(COL_GTE_RT + 0x04u, col_r16(m + 0x04u));
    col_w16(COL_GTE_RT + 0x06u, col_r16(m + 0x06u));
    col_w16(COL_GTE_RT + 0x08u, col_r16(m + 0x08u));
    col_w16(COL_GTE_RT + 0x0Au, col_r16(m + 0x0Au));
    col_w16(COL_GTE_RT + 0x0Cu, col_r16(m + 0x0Cu));
    col_w16(COL_GTE_RT + 0x0Eu, col_r16(m + 0x0Eu));
    col_w16(COL_GTE_RT + 0x10u, col_r16(m + 0x10u));
}

static void col_gte_load_trans(uint32_t m) {
    col_w32(COL_GTE_TR + 0x00u, col_r32(m + 0x14u));
    col_w32(COL_GTE_TR + 0x04u, col_r32(m + 0x18u));
    col_w32(COL_GTE_TR + 0x08u, col_r32(m + 0x1Cu));
}

static void col_gte_load_vec_addr(uint32_t v) {
    col_w16(COL_GTE_V0 + 0x00u, col_r16(v + 0x00u));
    col_w16(COL_GTE_V0 + 0x02u, col_r16(v + 0x02u));
    col_w16(COL_GTE_V0 + 0x04u, col_r16(v + 0x04u));
}

static void col_gte_rottrans(kr_ctx *c, uint32_t m, uint32_t v) {
    col_gte_load_rot(m);
    col_gte_load_trans(m);
    col_gte_load_vec_addr(v);
    CALL(FN_GTE_ROTTRANS);
}

static void col_gte_rot(kr_ctx *c, uint32_t m, uint32_t v) {
    col_gte_load_rot(m);
    col_gte_load_vec_addr(v);
    CALL(FN_GTE_ROTMUL);
}

static void col_copy_svec(uint32_t dst, uint32_t src) {
    col_w16(dst + 0u, col_r16(src + 0u));
    col_w16(dst + 2u, col_r16(src + 2u));
    col_w16(dst + 4u, col_r16(src + 4u));
}

/* ---- 0x8C0BCFA0: collide_instances_pair ------------------------------------------------------ */

static void collide_instances_pair(kr_ctx *c) {
    ENTER(0x8c0bcfa0u);
    uint32_t inst1 = c->r[4];
    uint32_t inst2 = c->r[5];
    uint32_t do_sph_sph = c->r[6];
    FRAME(232);

    uint32_t model1 = col_r32(col_r32(col_r32(inst1 + 0x1Cu) + 0x10u) +
                              ((uint32_t)(int32_t)(int16_t)col_r16(inst1 + 0xA2u) << 2));
    uint32_t model2 = col_r32(col_r32(col_r32(inst2 + 0x1Cu) + 0x10u) +
                              ((uint32_t)(int32_t)(int16_t)col_r16(inst2 + 0xA2u) << 2));
    uint32_t flags1 = col_r32(inst1 + 0x14u);
    uint32_t flags2 = col_r32(inst2 + 0x14u);
    int32_t mask1_sph = ((flags1 & 0x20000000u) != 0u) ? (int32_t)col_r32(inst1 + 0x14Cu) : 0;
    int32_t mask2_sph_init = ((flags2 & 0x20000000u) != 0u) ? (int32_t)col_r32(inst2 + 0x14Cu) : 0;
    int32_t mask2_tri_init = ((flags2 & 0x20000000u) != 0u) ? (int32_t)col_r32(inst2 + 0x150u) : 0;
    int32_t mask2_box_init = ((flags2 & 0x20000000u) != 0u) ? (int32_t)col_r32(inst2 + 0x154u) : 0;

    uint32_t mat1 = col_r32(inst1 + 0x30u);
    uint32_t old_mat1 = col_r32(inst1 + 0x34u);
    uint32_t seg1 = col_r32(model1 + 0x18u);
    uint32_t seg1_end = seg1 + (uint32_t)((int32_t)(int16_t)col_r16(model1 + 0x06u) * 24);

    while (seg1 < seg1_end) {
        uint32_t hinfo1 = col_r32(seg1 + 0x14u);
        if (hinfo1 != 0u && col_r32(hinfo1 + 0x08u) != 0u && (mask1_sph & 1) == 0) {
            uint32_t sph1 = col_r32(hinfo1 + 0x0Cu);
            uint32_t sph1_end = sph1 + (col_r32(hinfo1 + 0x08u) << 4);
            while (sph1 < sph1_end) {
                uint8_t t1 = col_r8(sph1 + 5u);
                if (!((uint8_t)(t1 - 6u) <= 2u && (col_r32(inst1 + 0x14u) & 0x08000000u) == 0u)) {
                    col_gte_rottrans(c, mat1, sph1 + 8u);
                    col_w32(0x8C1A8254u, col_r32(COL_GTE_MAC1 + 0u));
                    col_w32(0x8C1A8258u, col_r32(COL_GTE_MAC1 + 4u));
                    col_w32(0x8C1A825Cu, col_r32(COL_GTE_MAC1 + 8u));
                    col_w16(0x8C1A8290u, col_r16(0x8C1A8254u));
                    col_w16(0x8C1A8292u, col_r16(0x8C1A8258u));
                    col_w16(0x8C1A8294u, col_r16(0x8C1A825Cu));

                    col_gte_rottrans(c, old_mat1, sph1 + 8u);
                    col_w32(0x8C1A8254u, col_r32(COL_GTE_MAC1 + 0u));
                    col_w32(0x8C1A8258u, col_r32(COL_GTE_MAC1 + 4u));
                    col_w32(0x8C1A825Cu, col_r32(COL_GTE_MAC1 + 8u));
                    col_w16(0x8C1A82A0u, col_r16(0x8C1A8254u));
                    col_w16(0x8C1A82A2u, col_r16(0x8C1A8258u));
                    col_w16(0x8C1A82A4u, col_r16(0x8C1A825Cu));

                    int32_t m2_sph = mask2_sph_init;
                    int32_t m2_tri = mask2_tri_init;
                    int32_t m2_box = mask2_box_init;
                    uint32_t mat2 = col_r32(inst2 + 0x30u);
                    uint32_t old_mat2 = col_r32(inst2 + 0x34u);
                    uint32_t seg2 = col_r32(model2 + 0x18u);
                    uint32_t seg2_end = seg2 +
                        (uint32_t)((int32_t)(int16_t)col_r16(model2 + 0x06u) * 24);

                    while (seg2 < seg2_end) {
                        uint32_t hinfo2 = col_r32(seg2 + 0x14u);
                        if (hinfo2 != 0u) {
                            /* Sphere vs sphere */
                            uint32_t nsph2 = col_r32(hinfo2 + 0x08u);
                            if (nsph2 != 0u && do_sph_sph != 0u && (m2_sph & 1) == 0) {
                                uint32_t sph2 = col_r32(hinfo2 + 0x0Cu);
                                uint32_t sph2_end = sph2 + (nsph2 << 4);
                                while (sph2 < sph2_end) {
                                    uint8_t t1_now = col_r8(sph1 + 5u);
                                    uint8_t t2 = col_r8(sph2 + 5u);
                                    if (col_pair_types_match(col_r32(inst1 + 0x14u), t1_now,
                                                             col_r32(inst2 + 0x14u), t2)) {
                                        col_gte_rottrans(c, mat2, sph2 + 8u);
                                        col_w32(0x8C1A8254u, col_r32(COL_GTE_MAC1 + 0u));
                                        col_w32(0x8C1A8258u, col_r32(COL_GTE_MAC1 + 4u));
                                        col_w32(0x8C1A825Cu, col_r32(COL_GTE_MAC1 + 8u));
                                        col_w16(0x8C1A8298u, col_r16(0x8C1A8254u));
                                        col_w16(0x8C1A829Au, col_r16(0x8C1A8258u));
                                        col_w16(0x8C1A829Cu, col_r16(0x8C1A825Cu));

                                        int32_t dx = (int16_t)col_r16(0x8C1A8290u) -
                                                     (int16_t)col_r16(0x8C1A8298u);
                                        int32_t dy = (int16_t)col_r16(0x8C1A8292u) -
                                                     (int16_t)col_r16(0x8C1A829Au);
                                        int32_t dz = (int16_t)col_r16(0x8C1A8294u) -
                                                     (int16_t)col_r16(0x8C1A829Cu);
                                        col_w32(0x8C1A823Cu, (uint32_t)dx);
                                        col_w32(0x8C1A8240u, (uint32_t)dy);
                                        col_w32(0x8C1A8244u, (uint32_t)dz);

                                        int32_t rad_sum = (int32_t)(uint16_t)col_r16(sph1 + 0x0Eu) +
                                                          (int32_t)(uint16_t)col_r16(sph2 + 0x0Eu);
                                        if (dx * dx + dy * dy + dz * dz < rad_sum * rad_sum) {
                                            int32_t dist32 = col_approx_dist32(dx, dy, dz);
                                            if (dist32 != 0 && dist32 <= (rad_sum << 5)) {
                                                int32_t pen = rad_sum - (dist32 >> 5);
                                                int32_t px = dx * pen;
                                                int32_t py = dy * pen;
                                                int32_t pz = dz * pen;
                                                col_w32(0x8C1A823Cu, (uint32_t)px);
                                                col_w32(0x8C1A8240u, (uint32_t)py);
                                                col_w32(0x8C1A8244u, (uint32_t)pz);

                                                col_w16(0x8C1A82D0u,
                                                        (uint16_t)col_sdiv(c, px << 5, dist32));
                                                col_w16(0x8C1A82D2u,
                                                        (uint16_t)col_sdiv(c, py << 5, dist32));
                                                col_w16(0x8C1A82D4u,
                                                        (uint16_t)col_sdiv(c, pz << 5, dist32));
                                                col_w16(0x8C1A82B4u, 1u);
                                                col_w16(0x8C1A82B6u, 1u);

                                                uint32_t cb1 = col_r32(inst1 + 0xF8u);
                                                if (cb1 != 0u && col_r8(sph1 + 5u) > 2u) {
                                                    col_w32(0x8C1A82B8u, sph1);
                                                    col_w32(0x8C1A82BCu, sph2);
                                                    col_w32(0x8C1A82C0u, inst1);
                                                    col_w32(0x8C1A82C4u, inst2);
                                                    col_w32(inst1 + 0xBCu, COL_INST_INFO);
                                                    c->r[4] = inst1;
                                                    c->r[5] = col_r32(COL_GAME_TRACKER_PTR);
                                                    c->r[6] = 3u;
                                                    c->r[7] = COL_INST_INFO;
                                                    CALL(cb1);
                                                }
                                                uint32_t cb2 = col_r32(inst2 + 0xF8u);
                                                if (cb2 != 0u && col_r8(sph2 + 5u) > 2u) {
                                                    col_w16(0x8C1A82D0u,
                                                            (uint16_t)(-(int16_t)col_r16(0x8C1A82D0u)));
                                                    col_w16(0x8C1A82D2u,
                                                            (uint16_t)(-(int16_t)col_r16(0x8C1A82D2u)));
                                                    col_w16(0x8C1A82D4u,
                                                            (uint16_t)(-(int16_t)col_r16(0x8C1A82D4u)));
                                                    col_w32(0x8C1A82B8u, sph2);
                                                    col_w32(0x8C1A82BCu, sph1);
                                                    col_w32(0x8C1A82C0u, inst2);
                                                    col_w32(0x8C1A82C4u, inst1);
                                                    col_w32(inst2 + 0xBCu, COL_INST_INFO);
                                                    c->r[4] = inst2;
                                                    c->r[5] = col_r32(COL_GAME_TRACKER_PTR);
                                                    c->r[6] = 3u;
                                                    c->r[7] = COL_INST_INFO;
                                                    CALL(cb2);
                                                }
                                            }
                                        }
                                    }
                                    sph2 += 16u;
                                    if (sph2 < sph2_end) {
                                        SPEND(618);
                                    }
                                }
                            }

                            /* Invert segment matrices once if tris or boxes are active */
                            int want_tris = (col_r32(hinfo2 + 0x00u) != 0u && (m2_tri & 1) == 0);
                            int want_boxes = (col_r32(hinfo2 + 0x10u) != 0u && (m2_box & 1) == 0);
                            if (want_tris || want_boxes) {
                                col_w32(0x8C1A82DCu, col_r32(model2 + 0x10u));
                                col_w32(0x8C1A82E0u, col_r32(model2 + 0x08u));

                                c->r[4] = 0x8C1A81F4u;
                                c->r[5] = mat2;
                                CALL(FN_PIPE3D_INVERT_MAT);
                                col_gte_rottrans(c, 0x8C1A81F4u, 0x8C1A8290u);
                                col_w32(0x8C1A8260u, col_r32(COL_GTE_MAC1 + 0u));
                                col_w32(0x8C1A8264u, col_r32(COL_GTE_MAC1 + 4u));
                                col_w32(0x8C1A8268u, col_r32(COL_GTE_MAC1 + 8u));
                                col_w16(0x8C1A8280u, col_r16(0x8C1A8260u));
                                col_w16(0x8C1A8282u, col_r16(0x8C1A8264u));
                                col_w16(0x8C1A8284u, col_r16(0x8C1A8268u));
                                col_w16(0x8C1A8286u, col_r16(sph1 + 0x0Eu));

                                c->r[4] = 0x8C1A8214u;
                                c->r[5] = old_mat2;
                                CALL(FN_PIPE3D_INVERT_MAT);
                                col_gte_rottrans(c, 0x8C1A8214u, 0x8C1A82A0u);
                                col_w32(0x8C1A826Cu, col_r32(COL_GTE_MAC1 + 0u));
                                col_w32(0x8C1A8270u, col_r32(COL_GTE_MAC1 + 4u));
                                col_w32(0x8C1A8274u, col_r32(COL_GTE_MAC1 + 8u));
                                col_w16(0x8C1A8288u, col_r16(0x8C1A826Cu));
                                col_w16(0x8C1A828Au, col_r16(0x8C1A8270u));
                                col_w16(0x8C1A828Cu, col_r16(0x8C1A8274u));
                            }

                            /* Sphere vs triangles */
                            if (want_tris) {
                                col_copy_svec(0x8C1A8234u, 0x8C1A8280u);
                                uint32_t face = col_r32(hinfo2 + 0x04u);
                                uint32_t face_end = face + col_r32(hinfo2 + 0x00u) * 12u;
                                while (face < face_end) {
                                    col_w32(0x8C1A82D8u, face);
                                    c->r[4] = 0x8C1A8280u;
                                    c->r[5] = 0x8C1A8288u;
                                    c->r[6] = 0x8C1A82D8u;
                                    CALL(FN_COL_SPHERE_HFACE);
                                    if ((int32_t)c->r[0] > 0) {
                                        col_w16(0x8C1A8278u,
                                                (uint16_t)((int16_t)col_r16(0x8C1A8280u) -
                                                           (int16_t)col_r16(0x8C1A8234u)));
                                        col_w16(0x8C1A827Au,
                                                (uint16_t)((int16_t)col_r16(0x8C1A8282u) -
                                                           (int16_t)col_r16(0x8C1A8236u)));
                                        col_w16(0x8C1A827Cu,
                                                (uint16_t)((int16_t)col_r16(0x8C1A8284u) -
                                                           (int16_t)col_r16(0x8C1A8238u)));
                                        col_gte_rot(c, mat2, 0x8C1A8278u);
                                        col_w32(0x8C1A8248u, col_r32(COL_GTE_MAC1 + 0u));
                                        col_w32(0x8C1A824Cu, col_r32(COL_GTE_MAC1 + 4u));
                                        col_w32(0x8C1A8250u, col_r32(COL_GTE_MAC1 + 8u));
                                        col_w16(0x8C1A82D0u,
                                                (uint16_t)(-(int16_t)col_r16(0x8C1A8248u)));
                                        col_w16(0x8C1A82D2u,
                                                (uint16_t)(-(int16_t)col_r16(0x8C1A824Cu)));
                                        col_w16(0x8C1A82D4u,
                                                (uint16_t)(-(int16_t)col_r16(0x8C1A8250u)));

                                        uint32_t cb2 = col_r32(inst2 + 0xF8u);
                                        if (cb2 != 0u) {
                                            col_w16(0x8C1A82B4u, 2u);
                                            col_w16(0x8C1A82B6u, 1u);
                                            col_w32(0x8C1A82B8u, face);
                                            col_w32(0x8C1A82BCu, sph1);
                                            col_w32(0x8C1A82C0u, inst2);
                                            col_w32(0x8C1A82C4u, inst1);
                                            col_w32(inst2 + 0xBCu, COL_INST_INFO);
                                            c->r[4] = inst2;
                                            c->r[5] = col_r32(COL_GAME_TRACKER_PTR);
                                            c->r[6] = 3u;
                                            c->r[7] = COL_INST_INFO;
                                            CALL(cb2);
                                        }
                                        uint32_t cb1 = col_r32(inst1 + 0xF8u);
                                        if (cb1 != 0u && col_r8(sph1 + 5u) > 2u) {
                                            col_w16(0x8C1A82B4u, 1u);
                                            col_w16(0x8C1A82B6u, 2u);
                                            col_w32(0x8C1A82B8u, sph1);
                                            col_w32(0x8C1A82BCu, face);
                                            col_w32(0x8C1A82C0u, inst1);
                                            col_w32(0x8C1A82C4u, inst2);
                                            col_w16(0x8C1A82D0u,
                                                    (uint16_t)(-(int16_t)col_r16(0x8C1A82D0u)));
                                            col_w16(0x8C1A82D2u,
                                                    (uint16_t)(-(int16_t)col_r16(0x8C1A82D2u)));
                                            col_w16(0x8C1A82D4u,
                                                    (uint16_t)(-(int16_t)col_r16(0x8C1A82D4u)));
                                            col_w32(inst1 + 0xBCu, COL_INST_INFO);
                                            c->r[4] = inst1;
                                            c->r[5] = col_r32(COL_GAME_TRACKER_PTR);
                                            c->r[6] = 3u;
                                            c->r[7] = COL_INST_INFO;
                                            CALL(cb1);
                                        }
                                        col_copy_svec(0x8C1A8234u, 0x8C1A8280u);
                                    }
                                    face += 12u;
                                    if (face < face_end) {
                                        SPEND(270);
                                    }
                                }
                            }

                            /* Sphere vs boxes */
                            if (want_boxes) {
                                uint32_t box = col_r32(hinfo2 + 0x14u);
                                uint32_t box_end = box + col_r32(hinfo2 + 0x10u) * 28u;
                                while (box < box_end) {
                                    uint8_t t1_now = col_r8(sph1 + 5u);
                                    uint8_t t_box = col_r8(box + 3u);
                                    if (col_pair_types_match(col_r32(inst1 + 0x14u), t1_now,
                                                             col_r32(inst2 + 0x14u), t_box)) {
                                        int32_t sx = (int16_t)col_r16(inst2 + 0x68u);
                                        int32_t sy = (int16_t)col_r16(inst2 + 0x6Au);
                                        int32_t sz = (int16_t)col_r16(inst2 + 0x6Cu);
                                        col_w16(box + 0x0Au,
                                                (uint16_t)(((int16_t)col_r16(box + 0x16u) * sx) >> 12));
                                        col_w16(box + 0x0Cu,
                                                (uint16_t)(((int16_t)col_r16(box + 0x18u) * sy) >> 12));
                                        col_w16(box + 0x0Eu,
                                                (uint16_t)(((int16_t)col_r16(box + 0x1Au) * sz) >> 12));
                                        col_w16(box + 0x04u,
                                                (uint16_t)(((int16_t)col_r16(box + 0x10u) * sx) >> 12));
                                        col_w16(box + 0x06u,
                                                (uint16_t)(((int16_t)col_r16(box + 0x12u) * sy) >> 12));
                                        col_w16(box + 0x08u,
                                                (uint16_t)(((int16_t)col_r16(box + 0x14u) * sz) >> 12));

                                        col_copy_svec(0x8C1A8234u, 0x8C1A8280u);
                                        c->r[4] = box;
                                        c->r[5] = 0x8C1A8280u;
                                        c->r[6] = 0x8C1A8288u;
                                        c->r[7] = 0x8C1A82C8u;
                                        CALL(FN_COL_SPHERE_BOX);
                                        if (c->r[0] != 0u) {
                                            col_w16(0x8C1A8278u,
                                                    (uint16_t)((int16_t)col_r16(0x8C1A8280u) -
                                                               (int16_t)col_r16(0x8C1A8234u)));
                                            col_w16(0x8C1A827Au,
                                                    (uint16_t)((int16_t)col_r16(0x8C1A8282u) -
                                                               (int16_t)col_r16(0x8C1A8236u)));
                                            col_w16(0x8C1A827Cu,
                                                    (uint16_t)((int16_t)col_r16(0x8C1A8284u) -
                                                               (int16_t)col_r16(0x8C1A8238u)));
                                            col_gte_rot(c, mat2, 0x8C1A8278u);
                                            col_w32(0x8C1A8248u, col_r32(COL_GTE_MAC1 + 0u));
                                            col_w32(0x8C1A824Cu, col_r32(COL_GTE_MAC1 + 4u));
                                            col_w32(0x8C1A8250u, col_r32(COL_GTE_MAC1 + 8u));
                                            col_w16(0x8C1A82D0u,
                                                    (uint16_t)(-(int16_t)col_r16(0x8C1A8248u)));
                                            col_w16(0x8C1A82D2u,
                                                    (uint16_t)(-(int16_t)col_r16(0x8C1A824Cu)));
                                            col_w16(0x8C1A82D4u,
                                                    (uint16_t)(-(int16_t)col_r16(0x8C1A8250u)));

                                            uint32_t cb2 = col_r32(inst2 + 0xF8u);
                                            if (cb2 != 0u && col_r8(box + 3u) > 2u) {
                                                col_w16(0x8C1A82B4u, 5u);
                                                col_w16(0x8C1A82B6u, 1u);
                                                col_w32(0x8C1A82B8u, box);
                                                col_w32(0x8C1A82BCu, sph1);
                                                col_w32(0x8C1A82C0u, inst2);
                                                col_w32(0x8C1A82C4u, inst1);
                                                col_w32(inst2 + 0xBCu, COL_INST_INFO);
                                                c->r[4] = inst2;
                                                c->r[5] = col_r32(COL_GAME_TRACKER_PTR);
                                                c->r[6] = 3u;
                                                c->r[7] = COL_INST_INFO;
                                                CALL(cb2);
                                            }
                                            uint32_t cb1 = col_r32(inst1 + 0xF8u);
                                            if (cb1 != 0u && col_r8(sph1 + 5u) > 2u) {
                                                col_w16(0x8C1A82B4u, 1u);
                                                col_w16(0x8C1A82B6u, 5u);
                                                col_w32(0x8C1A82B8u, sph1);
                                                col_w32(0x8C1A82BCu, box);
                                                col_w32(0x8C1A82C0u, inst1);
                                                col_w32(0x8C1A82C4u, inst2);
                                                col_w16(0x8C1A82D0u,
                                                        (uint16_t)(-(int16_t)col_r16(0x8C1A82D0u)));
                                                col_w16(0x8C1A82D2u,
                                                        (uint16_t)(-(int16_t)col_r16(0x8C1A82D2u)));
                                                col_w16(0x8C1A82D4u,
                                                        (uint16_t)(-(int16_t)col_r16(0x8C1A82D4u)));
                                                col_w32(inst1 + 0xBCu, COL_INST_INFO);
                                                c->r[4] = inst1;
                                                c->r[5] = col_r32(COL_GAME_TRACKER_PTR);
                                                c->r[6] = 3u;
                                                c->r[7] = COL_INST_INFO;
                                                CALL(cb1);
                                            }
                                        }
                                    }
                                    box += 28u;
                                    if (box < box_end) {
                                        SPEND(479);
                                    }
                                }
                            }
                        }
                        m2_sph >>= 1;
                        m2_tri >>= 1;
                        m2_box >>= 1;
                        mat2 += 32u;
                        old_mat2 += 32u;
                        seg2 += 24u;
                        if (seg2 < seg2_end) {
                            SPEND(1769);
                        }
                    }
                }
                sph1 += 16u;
                if (sph1 < sph1_end) {
                    SPEND(1996);
                }
            }
        }
        mask1_sph >>= 1;
        mat1 += 32u;
        old_mat1 += 32u;
        seg1 += 24u;
        if (seg1 < seg1_end) {
            SPEND(2055);
        }
    }
}

/* ---- 0x8C0BE0E0: collide_instances_broadphase ------------------------------------------------ */

static void collide_instances_broadphase(kr_ctx *c) {
    ENTER(0x8c0be0e0u);
    uint32_t inst_a = c->r[4];
    uint32_t inst_b = c->r[5];
    FRAME(28);

    if (inst_a == inst_b) {
        CALL(FN_GAMEPAD_CLEAR);
    }
    if (col_r32(inst_a + 0x30u) != 0u && col_r32(inst_a + 0x34u) != 0u &&
        col_r32(inst_b + 0x30u) != 0u && col_r32(inst_b + 0x34u) != 0u) {
        int overlap = 1;
        for (uint32_t axis = 0u; axis < 3u; axis++) {
            int32_t ca = (int32_t)col_r32(inst_a + 0xC8u + (axis << 2));
            int32_t ra = (int16_t)col_r16(inst_a + 0xD4u + (axis << 1));
            int32_t cb = (int32_t)col_r32(inst_b + 0xC8u + (axis << 2));
            int32_t rb = (int16_t)col_r16(inst_b + 0xD4u + (axis << 1));
            int32_t hi = (cb + rb > ca + ra) ? (ca + ra) : (cb + rb);
            int32_t lo = (cb - rb >= ca - ra) ? (cb - rb) : (ca - ra);
            if (hi < lo) {
                overlap = 0;
                break;
            }
        }
        if (overlap) {
            c->r[4] = inst_a;
            c->r[5] = inst_b;
            c->r[6] = 1u;
            CALL(FN_COL_INST_PAIR);

            c->r[4] = inst_b;
            c->r[5] = inst_a;
            c->r[6] = 0u;
            CALL(FN_COL_INST_PAIR);
        }
    }
}

/* ---- 0x8C0BE200: collide_instance_list_pairs ------------------------------------------------- */

static void collide_instance_list_pairs(kr_ctx *c) {
    ENTER(0x8c0be200u);
    uint32_t inst_list = c->r[4];
    FRAME(44);

    for (int32_t i = 0; ; ) {
        uint32_t grp_a = col_r32(COL_GROUP_TABLE_A + ((uint32_t)i << 2));
        uint32_t inst_a = col_r32(inst_list + (grp_a << 3) + 0x10u);
        while (inst_a != 0u) {
            if ((col_r32(inst_a + 0x10u) & 0x4000u) == 0u) {
                uint32_t inst_b = col_r32(inst_a + 0x04u);
                while (inst_b != 0u) {
                    if (((col_r32(inst_a + 0x18u) & 64u) != 0u ||
                         (col_r32(inst_b + 0x18u) & 64u) != 0u) &&
                        (col_r32(inst_b + 0x10u) & 0x4000u) == 0u) {
                        c->r[4] = inst_a;
                        c->r[5] = inst_b;
                        CALL(FN_COL_INST_BROAD);
                    }
                    inst_b = col_r32(inst_b + 0x04u);
                    if (inst_b != 0u) {
                        SPEND(22);
                    }
                }
                int32_t j = i + 1;
                while (j <= 15) {
                    uint32_t grp_b = col_r32(COL_GROUP_TABLE_A + ((uint32_t)j << 2));
                    uint32_t other = col_r32(inst_list + (grp_b << 3) + 0x10u);
                    while (other != 0u) {
                        if (((col_r32(inst_a + 0x18u) & 64u) != 0u ||
                             (col_r32(other + 0x18u) & 64u) != 0u) &&
                            (col_r32(other + 0x10u) & 0x4000u) == 0u) {
                            c->r[4] = inst_a;
                            c->r[5] = other;
                            CALL(FN_COL_INST_BROAD);
                        }
                        other = col_r32(other + 0x04u);
                        if (other != 0u) {
                            SPEND(24);
                        }
                    }
                    j++;
                    if (j <= 15) {
                        SPEND(39);
                    }
                }
            }
            inst_a = col_r32(inst_a + 0x04u);
            if (inst_a != 0u) {
                SPEND(75);
            }
        }
        i++;
        if (i > 15) {
            break;
        }
        SPEND(91);
    }

    for (int32_t i = 0; ; ) {
        uint32_t grp_c = col_r32(COL_GROUP_TABLE_C + ((uint32_t)i << 2));
        uint32_t inst_a = col_r32(inst_list + (grp_c << 3) + 0x10u);
        while (inst_a != 0u) {
            if ((col_r32(inst_a + 0x10u) & 0x2000u) == 0u) {
                int32_t j = 0;
                for (;;) {
                    uint32_t grp_b = col_r32(COL_GROUP_TABLE_B + ((uint32_t)j << 2));
                    uint32_t inst_b = col_r32(inst_list + (grp_b << 3) + 0x10u);
                    while (inst_b != 0u) {
                        if (((col_r32(inst_a + 0x18u) & 64u) != 0u ||
                             (col_r32(inst_b + 0x18u) & 64u) != 0u) &&
                            (col_r32(inst_b + 0x10u) & 0x4000u) == 0u) {
                            c->r[4] = inst_a;
                            c->r[5] = inst_b;
                            CALL(FN_COL_INST_BROAD);
                        }
                        inst_b = col_r32(inst_b + 0x04u);
                        if (inst_b != 0u) {
                            SPEND(24);
                        }
                    }
                    j++;
                    if (j > 15) {
                        break;
                    }
                    SPEND(38);
                }
            }
            inst_a = col_r32(inst_a + 0x04u);
            if (inst_a != 0u) {
                SPEND(47);
            }
        }
        i++;
        if (i > 15) {
            break;
        }
        SPEND(63);
    }
}

/* ---- 0x8C0BE3A0: collide_sphere_box ---------------------------------------------------------- */

static void collide_sphere_box(kr_ctx *c) {
    ENTER(0x8c0be3a0u);
    uint32_t box = c->r[4];
    uint32_t sphere = c->r[5];
    uint32_t old_pos = c->r[6];
    uint32_t normal_out = c->r[7];
    FRAME(116);

    uint32_t closest = IN_FRAME(0u);
    uint32_t p1 = IN_FRAME(8u);
    uint32_t p2 = IN_FRAME(16u);
    uint32_t n1 = IN_FRAME(24u);        /* exact r14+24: read unconditionally after line_box */
    uint32_t n2 = IN_FRAME(32u);
    uint32_t n_sph = IN_FRAME(40u);

    c->r[4] = closest;
    c->r[5] = box;
    c->r[6] = sphere;
    CALL(FN_COL_POINT_CLAMP_BOX);

    if (c->r[0] != 0u) {
        uint32_t hit = 0u;
        ON_STACK(12) {
            col_w32(c->r[15] + 0u, sphere);
            col_w32(c->r[15] + 4u, old_pos);
            col_w32(c->r[15] + 8u, box);
            c->r[4] = p1;
            c->r[5] = n1;
            c->r[6] = p2;
            c->r[7] = n2;
            CALL(FN_COL_LINE_BOX);
            hit = c->r[0];
        }
        if (hit != 0u) {
            col_copy_svec(normal_out, n1);
            uint32_t rad = (uint16_t)col_r16(sphere + 6u);
            col_w16(sphere + 0u,
                    (uint16_t)((((int16_t)col_r16(normal_out + 0u) * (int32_t)rad) >> 12) +
                               (int16_t)col_r16(p1 + 0u)));
            col_w16(sphere + 2u,
                    (uint16_t)((((int16_t)col_r16(normal_out + 2u) * (int32_t)rad) >> 12) +
                               (int16_t)col_r16(p1 + 2u)));
            col_w16(sphere + 4u,
                    (uint16_t)((((int16_t)col_r16(normal_out + 4u) * (int32_t)rad) >> 12) +
                               (int16_t)col_r16(p1 + 4u)));
            c->r[0] = hit;
        } else {
            int16_t dx = (int16_t)((int16_t)col_r16(sphere + 0u) - (int16_t)col_r16(old_pos + 0u));
            int16_t dy = (int16_t)((int16_t)col_r16(sphere + 2u) - (int16_t)col_r16(old_pos + 2u));
            int16_t dz = (int16_t)((int16_t)col_r16(sphere + 4u) - (int16_t)col_r16(old_pos + 4u));
            int16_t ax = (int16_t)((dx < 0) ? -dx : dx);
            int16_t ay = (int16_t)((dy < 0) ? -dy : dy);
            int16_t az = (int16_t)((dz < 0) ? -dz : dz);
            int16_t rad = (int16_t)col_r16(sphere + 6u);

            if (ax >= ay && ax >= az) {
                if (dx < 0) {
                    col_w16(sphere + 0u, (uint16_t)((int16_t)col_r16(box + 0x0Au) + rad));
                    col_w16(normal_out + 0u, 0x1000u);
                } else {
                    col_w16(sphere + 0u, (uint16_t)((int16_t)col_r16(box + 0x04u) - rad));
                    col_w16(normal_out + 0u, 0xF000u);
                }
                col_w16(normal_out + 2u, 0u);
                col_w16(normal_out + 4u, 0u);
            } else if (ay >= ax && ay >= az) {
                if (dy < 0) {
                    col_w16(sphere + 2u, (uint16_t)((int16_t)col_r16(box + 0x0Cu) + rad));
                    col_w16(normal_out + 2u, 0x1000u);
                } else {
                    col_w16(sphere + 2u, (uint16_t)((int16_t)col_r16(box + 0x06u) - rad));
                    col_w16(normal_out + 2u, 0xF000u);
                }
                col_w16(normal_out + 0u, 0u);
                col_w16(normal_out + 4u, 0u);
            } else {
                col_w16(sphere + 4u, (uint16_t)((int16_t)col_r16(box + 0x0Eu) + rad));
                col_w16(normal_out + 0u, 0u);
                col_w16(normal_out + 2u, 0u);
                col_w16(normal_out + 4u, 0x1000u);
            }
            c->r[0] = 1u;
        }
    } else {
        c->r[4] = sphere;
        c->r[5] = closest;
        c->r[6] = n_sph;
        CALL(FN_COL_SPHERE_POINT);
        if (c->r[0] != 0u) {
            col_copy_svec(normal_out, n_sph);
            c->r[0] = 1u;
        } else {
            uint32_t ret = 0u;
            ON_STACK(12) {
                col_w32(c->r[15] + 0u, sphere);
                col_w32(c->r[15] + 4u, old_pos);
                col_w32(c->r[15] + 8u, box);
                c->r[4] = p1;
                c->r[5] = n1;
                c->r[6] = p2;
                c->r[7] = n2;
                CALL(FN_COL_LINE_BOX);
                ret = c->r[0];
            }
            col_copy_svec(normal_out, n1);
            c->r[0] = ret;
        }
    }
}

/* ---- 0x8C0BE6C0: collide_point_clamp_box ----------------------------------------------------- */

static void collide_point_clamp_box(kr_ctx *c) {
    ENTER(0x8c0be6c0u);
    uint32_t out = c->r[4];
    uint32_t box = c->r[5];
    uint32_t pt = c->r[6];
    uint32_t inside = 1u;

    for (uint32_t axis = 0u; axis < 3u; axis++) {
        int16_t v = (int16_t)col_r16(pt + (axis << 1));
        int16_t lo = (int16_t)col_r16(box + 4u + (axis << 1));
        int16_t hi = (int16_t)col_r16(box + 10u + (axis << 1));
        if (v < lo) {
            col_w16(out + (axis << 1), (uint16_t)lo);
            inside = 0u;
        } else if (v > hi) {
            col_w16(out + (axis << 1), (uint16_t)hi);
            inside = 0u;
        } else {
            col_w16(out + (axis << 1), (uint16_t)v);
        }
    }
    c->r[0] = inside;
}

/* ---- 0x8C0BE760: collide_sphere_point -------------------------------------------------------- */

static void collide_sphere_point(kr_ctx *c) {
    ENTER(0x8c0be760u);
    uint32_t sphere = c->r[4];
    uint32_t pt = c->r[5];
    uint32_t normal_out = c->r[6];
    FRAME(32);

    int32_t dx = (int16_t)col_r16(sphere + 0u) - (int16_t)col_r16(pt + 0u);
    int32_t dy = (int16_t)col_r16(sphere + 2u) - (int16_t)col_r16(pt + 2u);
    int32_t dz = (int16_t)col_r16(sphere + 4u) - (int16_t)col_r16(pt + 4u);
    col_w32(0x8C1A812Cu, (uint32_t)dx);
    col_w32(0x8C1A8130u, (uint32_t)dy);
    col_w32(0x8C1A8134u, (uint32_t)dz);

    uint32_t rad = (uint16_t)col_r16(sphere + 6u);
    uint32_t dist_sq = (uint32_t)(dx * dx + dy * dy + dz * dz);
    if (dist_sq >= rad * rad) {
        c->r[0] = 0u;
        return;
    }

    int32_t dist32 = col_approx_dist32(dx, dy, dz);
    int32_t dist = dist32 >> 5;
    if (dist == 0) {
        c->r[0] = 0u;
        return;
    }

    col_w16(normal_out + 0u, (uint16_t)col_sdiv(c, dx << 12, dist));
    col_w16(normal_out + 2u, (uint16_t)col_sdiv(c, dy << 12, dist));
    col_w16(normal_out + 4u, (uint16_t)col_sdiv(c, dz << 12, dist));

    uint32_t r_now = (uint16_t)col_r16(sphere + 6u);
    int32_t gx = (int32_t)col_r32(0x8C1A812Cu) * (int32_t)r_now;
    col_w32(0x8C1A812Cu, (uint32_t)gx);
    int32_t gy = (int32_t)col_r32(0x8C1A8130u) * (int32_t)r_now;
    col_w32(0x8C1A8130u, (uint32_t)gy);
    int32_t gz = (int32_t)col_r32(0x8C1A8134u) * (int32_t)r_now;

    int32_t ox = col_sdiv(c, gx << 5, dist32);
    int32_t oy = col_sdiv(c, gy << 5, dist32);
    int32_t oz = col_sdiv(c, gz << 5, dist32);
    col_w32(0x8C1A812Cu, (uint32_t)ox);
    col_w32(0x8C1A8130u, (uint32_t)oy);
    col_w32(0x8C1A8134u, (uint32_t)oz);

    col_w16(sphere + 0u, (uint16_t)((int16_t)col_r16(pt + 0u) + (int16_t)ox));
    col_w16(sphere + 2u, (uint16_t)((int16_t)col_r16(pt + 2u) + (int16_t)oy));
    col_w16(sphere + 4u, (uint16_t)((int16_t)col_r16(pt + 4u) + (int16_t)oz));
    c->r[0] = 1u;
}

/* ---- 0x8C0BE920: collide_gte_read_svector ---------------------------------------------------- */

static void collide_gte_read_svector(kr_ctx *c) {
    ENTER(0x8c0be920u);
    uint32_t out = c->r[4];
    col_w16(out + 0u, col_r16(COL_GTE_MAC1 + 0u));
    col_w16(out + 2u, col_r16(COL_GTE_MAC1 + 4u));
    col_w16(out + 4u, col_r16(COL_GTE_MAC1 + 8u));
}

/* ---- 0x8C0BE960: collide_instance_terrain ---------------------------------------------------- */

static void collide_instance_terrain(kr_ctx *c) {
    ENTER(0x8c0be960u);
    uint32_t inst = c->r[4];
    uint32_t terrain = c->r[5];
    FRAME(32);

    if (col_r32(inst + 0x30u) == 0u || col_r32(inst + 0x34u) == 0u || col_r32(inst + 0xF8u) == 0u) {
        return;
    }
    uint32_t model = col_r32(col_r32(col_r32(inst + 0x1Cu) + 0x10u) +
                             ((uint32_t)(int32_t)(int16_t)col_r16(inst + 0xA2u) << 2));
    uint32_t seg0 = col_r32(model + 0x18u);
    uint32_t hinfo = col_r32(seg0 + 0x14u);
    if (hinfo == 0u || col_r32(hinfo + 0x08u) == 0u) {
        return;
    }

    c->r[4] = inst;
    CALL(FN_COL_GET_INST_FLAGS);
    col_w32(0x8C1A8160u, c->r[0]);
    col_w32(0x8C1A8158u, terrain);
    col_w32(0x8C1A815Cu, inst);

    uint32_t hinfo_now = col_r32(seg0 + 0x14u);
    uint32_t sph = col_r32(hinfo_now + 0x0Cu);
    uint32_t sph_end = sph + (col_r32(hinfo_now + 0x08u) << 4);
    while (sph < sph_end) {
        uint8_t t = col_r8(sph + 5u);
        if (col_is_solid_type(t)) {
            col_gte_load_vec_addr(sph + 8u);
            uint32_t cur_mat = col_r32(inst + 0x30u);
            col_gte_load_rot(cur_mat);
            col_gte_load_trans(cur_mat);
            CALL(FN_GTE_ROTTRANS);
            c->r[4] = 0x8C1A812Cu;
            CALL(FN_COL_GTE_READ_SVEC);

            uint32_t old_mat = col_r32(inst + 0x34u);
            col_gte_load_rot(old_mat);
            col_gte_load_trans(old_mat);
            CALL(FN_GTE_ROTTRANS);
            c->r[4] = 0x8C1A8134u;
            CALL(FN_COL_GTE_READ_SVEC);

            col_w16(0x8C1A8132u, col_r16(sph + 0x0Eu));
            c->r[4] = 0x8C1A812Cu;
            CALL(FN_COL_TERRAIN_RESOLVE);
        }
        sph += 16u;
        if (sph < sph_end) {
            SPEND(160);
        }
    }
}

/* ---- 0x8C0BEB80: collide_instance_list_terrain ----------------------------------------------- */

static void collide_instance_list_terrain(kr_ctx *c) {
    ENTER(0x8c0beb80u);
    uint32_t inst_list = c->r[4];
    uint32_t terrain = c->r[5];
    FRAME(32);

    for (int32_t grp = 1; ; ) {
        uint32_t inst = col_r32(inst_list + ((uint32_t)grp << 3) + 0x10u);
        while (inst != 0u) {
            if ((col_r32(inst + 0x18u) & 64u) != 0u && (col_r32(inst + 0x10u) & 0x8000u) == 0u) {
                c->r[4] = inst;
                c->r[5] = terrain;
                CALL(FN_COL_INST_TERRAIN);
            }
            inst = col_r32(inst + 0x04u);
            if (inst != 0u) {
                SPEND(14);
            }
        }
        grp += 2;
        if (grp > 127) {
            break;
        }
        SPEND(27);
    }
}

/* ---- 0x8C0BEC00: collide_point_in_tri_2d ----------------------------------------------------- */

static void collide_point_in_tri_2d(kr_ctx *c) {
    ENTER(0x8c0bec00u);
    uint32_t verts = c->r[4];
    int32_t px = (int16_t)c->r[5];
    int32_t py = (int16_t)c->r[6];
    FRAME(44);

    uint32_t v_prev = verts + 8u;
    uint32_t v_curr = verts;
    int yflag0 = ((int16_t)col_r16(v_prev + 2u) >= py);
    uint32_t inside = 0u;
    int crossed = 0;

    for (int32_t edge = 3; ; ) {
        int yflag1 = ((int16_t)col_r16(v_curr + 2u) >= py);
        if (yflag0 != yflag1) {
            int32_t x0 = (int16_t)col_r16(v_prev + 0u);
            int32_t x1 = (int16_t)col_r16(v_curr + 0u);
            int xflag0 = (x0 >= px);
            int xflag1 = (x1 >= px);
            int skip_flip = 0;

            if (xflag0 == xflag1) {
                if (col_abs32(px - x0) <= 3 && col_abs32(px - x1) <= 3) {
                    inside = 1u;
                    break;
                }
                skip_flip = (xflag0 == 0);
            } else {
                int32_t y0 = (int16_t)col_r16(v_prev + 2u);
                int32_t y1 = (int16_t)col_r16(v_curr + 2u);
                int32_t t = col_sdiv(c, (py - y0) << 12, y1 - y0);
                int32_t x_int = ((t * (x1 - x0)) >> 12) + x0;
                if (col_abs32(x_int - px) <= 3) {
                    inside = 1u;
                    break;
                }
                skip_flip = (px >= x_int);
            }
            if (!skip_flip) {
                inside ^= 1u;
            }
            if (crossed) {
                break;
            }
            crossed = 1;
        } else {
            int32_t y0 = (int16_t)col_r16(v_prev + 2u);
            if (col_abs32(py - y0) <= 3) {
                int32_t y1 = (int16_t)col_r16(v_curr + 2u);
                int32_t x0 = (int16_t)col_r16(v_prev + 0u);
                if (col_abs32(py - y1) <= 3) {
                    int32_t x1 = (int16_t)col_r16(v_curr + 0u);
                    if ((px > x0) != (px > x1) ||
                        col_abs32(px - x0) <= 3 || col_abs32(px - x1) <= 3) {
                        inside = 1u;
                        break;
                    }
                } else if (col_abs32(px - x0) <= 3) {
                    inside = 1u;
                    break;
                }
            }
        }
        v_prev = v_curr;
        v_curr += 4u;
        yflag0 = yflag1;
        edge--;
        if (edge == 0) {
            break;
        }
        SPEND(226);
    }
    c->r[0] = inside;
}

/* ---- 0x8C0BEE20: collide_point_in_tri_3d ----------------------------------------------------- */

static void collide_point_in_tri_3d(kr_ctx *c) {
    ENTER(0x8c0bee20u);
    uint32_t v0 = c->r[4];
    uint32_t v1 = c->r[5];
    uint32_t v2 = c->r[6];
    uint32_t pt = c->r[7];
    uint32_t axis = col_r32(c->r[15] + 0u);
    uint32_t pu = c->r[8];
    uint32_t pv = c->r[3];
    FRAME(12);

    if (axis == 0u) {
        col_w16(COL_TRI2D_VERTS + 0u, col_r16(v0 + 2u));
        col_w16(COL_TRI2D_VERTS + 2u, col_r16(v0 + 4u));
        col_w16(COL_TRI2D_VERTS + 4u, col_r16(v1 + 2u));
        col_w16(COL_TRI2D_VERTS + 6u, col_r16(v1 + 4u));
        col_w16(COL_TRI2D_VERTS + 8u, col_r16(v2 + 2u));
        col_w16(COL_TRI2D_VERTS + 10u, col_r16(v2 + 4u));
        pu = (uint32_t)(int32_t)(int16_t)col_r16(pt + 2u);
        pv = (uint32_t)(int32_t)(int16_t)col_r16(pt + 4u);
    } else if (axis == 1u) {
        col_w16(COL_TRI2D_VERTS + 0u, col_r16(v0 + 0u));
        col_w16(COL_TRI2D_VERTS + 2u, col_r16(v0 + 4u));
        col_w16(COL_TRI2D_VERTS + 4u, col_r16(v1 + 0u));
        col_w16(COL_TRI2D_VERTS + 6u, col_r16(v1 + 4u));
        col_w16(COL_TRI2D_VERTS + 8u, col_r16(v2 + 0u));
        col_w16(COL_TRI2D_VERTS + 10u, col_r16(v2 + 4u));
        pu = (uint32_t)(int32_t)(int16_t)col_r16(pt + 0u);
        pv = (uint32_t)(int32_t)(int16_t)col_r16(pt + 4u);
    } else if (axis == 2u) {
        col_w16(COL_TRI2D_VERTS + 0u, col_r16(v0 + 0u));
        col_w16(COL_TRI2D_VERTS + 2u, col_r16(v0 + 2u));
        col_w16(COL_TRI2D_VERTS + 4u, col_r16(v1 + 0u));
        col_w16(COL_TRI2D_VERTS + 6u, col_r16(v1 + 2u));
        col_w16(COL_TRI2D_VERTS + 8u, col_r16(v2 + 0u));
        col_w16(COL_TRI2D_VERTS + 10u, col_r16(v2 + 2u));
        pu = (uint32_t)(int32_t)(int16_t)col_r16(pt + 0u);
        pv = (uint32_t)(int32_t)(int16_t)col_r16(pt + 2u);
    }
    c->r[4] = COL_TRI2D_VERTS;
    c->r[5] = pu;
    c->r[6] = pv;
    CALL(FN_COL_PT_IN_TRI_2D);
}

/* ---- 0x8C0BEF20: collide_point_in_pcollide_tri ----------------------------------------------- */

static void collide_point_in_pcollide_tri(kr_ctx *c) {
    ENTER(0x8c0bef20u);
    uint32_t pcol = c->r[4];
    uint32_t pu = c->r[5];
    uint32_t pv = c->r[6];
    FRAME(8);

    uint32_t axis = col_r32(pcol + 0xB0u);
    if (axis == 0u) {
        col_w16(COL_TRI2D_VERTS + 0u, col_r16(pcol + 0x9Au));
        col_w16(COL_TRI2D_VERTS + 2u, col_r16(pcol + 0x9Cu));
        col_w16(COL_TRI2D_VERTS + 4u, col_r16(pcol + 0xA2u));
        col_w16(COL_TRI2D_VERTS + 6u, col_r16(pcol + 0xA4u));
        col_w16(COL_TRI2D_VERTS + 8u, col_r16(pcol + 0xAAu));
        col_w16(COL_TRI2D_VERTS + 10u, col_r16(pcol + 0xACu));
        pu = (uint32_t)(int32_t)(int16_t)col_r16(pcol + 0x8Au);
        pv = (uint32_t)(int32_t)(int16_t)col_r16(pcol + 0x8Cu);
    } else if (axis == 1u) {
        col_w16(COL_TRI2D_VERTS + 0u, col_r16(pcol + 0x98u));
        col_w16(COL_TRI2D_VERTS + 2u, col_r16(pcol + 0x9Cu));
        col_w16(COL_TRI2D_VERTS + 4u, col_r16(pcol + 0xA0u));
        col_w16(COL_TRI2D_VERTS + 6u, col_r16(pcol + 0xA4u));
        col_w16(COL_TRI2D_VERTS + 8u, col_r16(pcol + 0xA8u));
        col_w16(COL_TRI2D_VERTS + 10u, col_r16(pcol + 0xACu));
        pu = (uint32_t)(int32_t)(int16_t)col_r16(pcol + 0x88u);
        pv = (uint32_t)(int32_t)(int16_t)col_r16(pcol + 0x8Cu);
    } else if (axis == 2u) {
        col_w32(COL_TRI2D_VERTS + 0u, col_r32(pcol + 0x98u));
        col_w32(COL_TRI2D_VERTS + 4u, col_r32(pcol + 0xA0u));
        col_w32(COL_TRI2D_VERTS + 8u, col_r32(pcol + 0xA8u));
        pu = (uint32_t)(int32_t)(int16_t)col_r16(pcol + 0x88u);
        pv = (uint32_t)(int32_t)(int16_t)col_r16(pcol + 0x8Au);
    }
    c->r[4] = COL_TRI2D_VERTS;
    c->r[5] = pu;
    c->r[6] = pv;
    CALL(FN_COL_PT_IN_TRI_2D);
}

/* ---- 0x8C0BF000: collide_unpack_normal ------------------------------------------------------- */

static void collide_unpack_normal(kr_ctx *c) {
    ENTER(0x8c0bf000u);
    int32_t idx = (int16_t)c->r[4];
    uint32_t table = c->r[5];
    uint32_t out = c->r[6];

    if (idx >= 0) {
        uint32_t entry = table + (uint32_t)(idx * 6);
        int16_t raw0 = (int16_t)col_r16(entry + 0u);
        uint32_t x = (uint32_t)(int32_t)(int16_t)(raw0 << 2) >> 2;
        col_w16(out + 0u, (uint16_t)x);
        col_w16(out + 2u, col_r16(entry + 2u));
        col_w16(out + 4u, col_r16(entry + 4u));
        c->r[0] = ((uint32_t)((int32_t)raw0 >> 14)) & 3u;
    } else {
        uint32_t entry = table + (uint32_t)((-idx) * 6);
        int16_t raw0 = (int16_t)col_r16(entry + 0u);
        uint32_t x = (uint32_t)(-(int32_t)(int16_t)(raw0 << 2)) >> 2;
        col_w16(out + 0u, (uint16_t)x);
        col_w16(out + 2u, (uint16_t)(-(int16_t)col_r16(entry + 2u)));
        col_w16(out + 4u, (uint16_t)(-(int16_t)col_r16(entry + 4u)));
        c->r[0] = ((uint32_t)((int32_t)raw0 >> 14)) & 3u;
    }
}

/* ---- 0x8C0BF080: collide_offset_matrices ----------------------------------------------------- */

static void collide_offset_matrices(kr_ctx *c) {
    ENTER(0x8c0bf080u);
    uint32_t inst = c->r[4];
    uint32_t offset = c->r[5];
    uint32_t mat = col_r32(inst + 0x30u);
    if (mat == 0u) {
        return;
    }
    int16_t ox = (int16_t)col_r16(offset + 0u);
    int16_t oy = (int16_t)col_r16(offset + 2u);
    int16_t oz = (int16_t)col_r16(offset + 4u);
    if (ox == 0 && oy == 0 && oz == 0) {
        return;
    }

    col_w32(inst + 0x18u, col_r32(inst + 0x18u) | 0x100u);
    uint32_t model = col_r32(col_r32(col_r32(inst + 0x1Cu) + 0x10u) +
                             ((uint32_t)(int32_t)(int16_t)col_r16(inst + 0xB0u) << 2));
    uint32_t mat_end = mat + ((uint32_t)(int32_t)(int16_t)col_r16(model + 0x06u) << 5);
    while (mat < mat_end) {
        col_w32(mat + 0x14u, col_r32(mat + 0x14u) + (uint32_t)(int32_t)(int16_t)col_r16(offset + 0u));
        col_w32(mat + 0x18u, col_r32(mat + 0x18u) + (uint32_t)(int32_t)(int16_t)col_r16(offset + 2u));
        col_w32(mat + 0x1Cu, col_r32(mat + 0x1Cu) + (uint32_t)(int32_t)(int16_t)col_r16(offset + 4u));
        mat += 32u;
        if (mat < mat_end) {
            SPEND(17);
        }
    }
}

/* ---- 0x8C0BF1A0: collide_line_plane ---------------------------------------------------------- */

static void collide_line_plane(kr_ctx *c) {
    ENTER(0x8c0bf1a0u);
    uint32_t out = c->r[4];
    uint32_t p0 = c->r[5];
    uint32_t p1 = c->r[6];
    uint32_t normal = c->r[7];
    int32_t plane_d = (int32_t)col_r32(c->r[15] + 0u);
    FRAME(52);

    int16_t dx = (int16_t)((int16_t)col_r16(p1 + 0u) - (int16_t)col_r16(p0 + 0u));
    int16_t dy = (int16_t)((int16_t)col_r16(p1 + 2u) - (int16_t)col_r16(p0 + 2u));
    int16_t dz = (int16_t)((int16_t)col_r16(p1 + 4u) - (int16_t)col_r16(p0 + 4u));
    col_w16(0x8C1A814Cu, (uint16_t)dx);
    col_w16(0x8C1A814Eu, (uint16_t)dy);
    col_w16(0x8C1A8150u, (uint16_t)dz);

    col_w16(0x8C1A812Cu, col_r16(p0 + 0u));
    col_w16(0x8C1A812Eu, col_r16(p0 + 2u));
    col_w16(0x8C1A8130u, col_r16(p0 + 4u));
    col_w16(0x8C1A8132u, (uint16_t)dx);
    col_w16(0x8C1A8134u, (uint16_t)dy);
    col_w16(0x8C1A8136u, (uint16_t)dz);

    col_gte_rot(c, 0x8C1A812Cu, normal);
    int32_t dot_p0 = (int32_t)col_r32(COL_GTE_MAC1 + 0u);
    int32_t dot_d = (int32_t)col_r32(COL_GTE_MAC1 + 4u);
    col_w32(0x8C1A8154u, (uint32_t)dot_p0);
    col_w32(0x8C1A8158u, (uint32_t)dot_d);
    col_w32(0x8C1A815Cu, col_r32(COL_GTE_MAC1 + 8u));

    if (dot_d == 0) {
        c->r[0] = 0u;
        return;
    }

    uint32_t t = (uint32_t)col_sdiv(c, -((dot_p0 - plane_d) << 12), dot_d);
    if (t > 0x1000u) {
        c->r[0] = 0u;
        return;
    }

    col_w16(out + 0u, (uint16_t)((((int16_t)col_r16(0x8C1A814Cu) * (int32_t)t) >> 12) +
                                 (int16_t)col_r16(p0 + 0u)));
    col_w16(out + 2u, (uint16_t)((((int16_t)col_r16(0x8C1A814Eu) * (int32_t)t) >> 12) +
                                 (int16_t)col_r16(p0 + 2u)));
    col_w16(out + 4u, (uint16_t)((((int16_t)col_r16(0x8C1A8150u) * (int32_t)t) >> 12) +
                                 (int16_t)col_r16(p0 + 4u)));
    c->r[0] = 1u;
}

/* ---- 0x8C0BF320: collide_insert_two_hits ----------------------------------------------------- */

static void collide_insert_two_hits(kr_ctx *c) {
    ENTER(0x8c0bf320u);
    uint32_t pt = c->r[4];
    uint32_t nrm = c->r[5];
    uint32_t t_ptr = c->r[6];
    uint32_t p1 = c->r[7];
    uint32_t sp = c->r[15];
    uint32_t n1 = col_r32(sp + 0u);
    uint32_t t1_ptr = col_r32(sp + 4u);
    uint32_t p2 = col_r32(sp + 8u);
    uint32_t n2 = col_r32(sp + 12u);
    uint32_t t2_ptr = col_r32(sp + 16u);

    int32_t t = (int32_t)col_r32(t_ptr);
    if (t < (int32_t)col_r32(t1_ptr)) {
        col_copy_svec(p2, p1);
        col_copy_svec(n2, n1);
        col_w32(t2_ptr, col_r32(t1_ptr));
        col_copy_svec(p1, pt);
        col_copy_svec(n1, nrm);
        col_w32(t1_ptr, (uint32_t)t);
    } else if (t < (int32_t)col_r32(t2_ptr)) {
        col_copy_svec(p2, pt);
        col_copy_svec(n2, nrm);
        col_w32(t2_ptr, (uint32_t)t);
    }
}

/* ---- 0x8C0BF400 / 0x8C0BF440 / 0x8C0BF480: collide_box_face_{yz,xz,xy} ----------------------- */

static void collide_box_face_yz(kr_ctx *c) {
    ENTER(0x8c0bf400u);
    uint32_t pt = c->r[4];
    uint32_t box = c->r[5];
    int16_t y = (int16_t)col_r16(pt + 2u);
    int16_t z = (int16_t)col_r16(pt + 4u);
    c->r[0] = (y >= (int16_t)col_r16(box + 6u) && y <= (int16_t)col_r16(box + 12u) &&
               z >= (int16_t)col_r16(box + 8u) && z <= (int16_t)col_r16(box + 14u)) ? 1u : 0u;
}

static void collide_box_face_xz(kr_ctx *c) {
    ENTER(0x8c0bf440u);
    uint32_t pt = c->r[4];
    uint32_t box = c->r[5];
    int16_t x = (int16_t)col_r16(pt + 0u);
    int16_t z = (int16_t)col_r16(pt + 4u);
    c->r[0] = (x >= (int16_t)col_r16(box + 4u) && x <= (int16_t)col_r16(box + 10u) &&
               z >= (int16_t)col_r16(box + 8u) && z <= (int16_t)col_r16(box + 14u)) ? 1u : 0u;
}

static void collide_box_face_xy(kr_ctx *c) {
    ENTER(0x8c0bf480u);
    uint32_t pt = c->r[4];
    uint32_t box = c->r[5];
    int16_t x = (int16_t)col_r16(pt + 0u);
    int16_t y = (int16_t)col_r16(pt + 2u);
    c->r[0] = (x >= (int16_t)col_r16(box + 4u) && x <= (int16_t)col_r16(box + 10u) &&
               y >= (int16_t)col_r16(box + 6u) && y <= (int16_t)col_r16(box + 12u)) ? 1u : 0u;
}

/* ---- 0x8C0BF4C0: collide_line_box_face ------------------------------------------------------- */

static void collide_line_box_face(kr_ctx *c) {
    ENTER(0x8c0bf4c0u);
    int32_t coord = (int16_t)c->r[4];
    int32_t d = (int32_t)c->r[5];
    int32_t plane = (int16_t)c->r[6];
    uint32_t p0 = c->r[7];
    uint32_t sp = c->r[15];
    uint32_t delta = col_r32(sp + 0u);
    uint32_t box = col_r32(sp + 4u);
    uint32_t face_fn = col_r32(sp + 8u);
    uint32_t normal = col_r32(sp + 12u);
    FRAME(36);

    if (d == 0) {
        return;
    }

    uint32_t hit_pt = IN_FRAME(0u);
    uint32_t t_slot = IN_FRAME(8u);
    uint32_t t = (uint32_t)col_sdiv(c, -((coord - plane) << 12), d);
    col_w32(t_slot, t);
    if (t > 0x1000u) {
        return;
    }

    col_w16(hit_pt + 0u, (uint16_t)((((int32_t)col_r32(delta + 0u) * (int32_t)t) >> 12) +
                                    (int16_t)col_r16(p0 + 0u)));
    col_w16(hit_pt + 2u, (uint16_t)((((int32_t)col_r32(delta + 4u) * (int32_t)t) >> 12) +
                                    (int16_t)col_r16(p0 + 2u)));
    col_w16(hit_pt + 4u, (uint16_t)((((int32_t)col_r32(delta + 8u) * (int32_t)t) >> 12) +
                                    (int16_t)col_r16(p0 + 4u)));
    c->r[4] = hit_pt;
    c->r[5] = box;
    CALL(face_fn);
    if (c->r[0] != 0u) {
        ON_STACK(20) {
            col_w32(c->r[15] + 0u, col_r32(COL_BOX_N1_PTR));
            col_w32(c->r[15] + 4u, COL_BOX_T1);
            col_w32(c->r[15] + 8u, col_r32(COL_BOX_P2_PTR));
            col_w32(c->r[15] + 12u, col_r32(COL_BOX_N2_PTR));
            col_w32(c->r[15] + 16u, COL_BOX_T2);
            c->r[4] = hit_pt;
            c->r[5] = normal;
            c->r[6] = t_slot;
            c->r[7] = col_r32(COL_BOX_P1_PTR);
            CALL(FN_COL_INSERT_TWO_HITS);
        }
    }
}

/* ---- 0x8C0BF5A0: collide_line_box ------------------------------------------------------------ */

static void col_call_box_face(kr_ctx *c, uint32_t normal_slot, int16_t nx, int16_t ny, int16_t nz,
                              int32_t coord, int32_t d, int32_t plane, uint32_t p0,
                              uint32_t delta_slot, uint32_t box, uint32_t face_fn) {
    col_w16(normal_slot + 0u, (uint16_t)nx);
    col_w16(normal_slot + 2u, (uint16_t)ny);
    col_w16(normal_slot + 4u, (uint16_t)nz);
    ON_STACK(16) {
        col_w32(c->r[15] + 0u, delta_slot);
        col_w32(c->r[15] + 4u, box);
        col_w32(c->r[15] + 8u, face_fn);
        col_w32(c->r[15] + 12u, normal_slot);
        c->r[4] = (uint32_t)coord;
        c->r[5] = (uint32_t)d;
        c->r[6] = (uint32_t)plane;
        c->r[7] = p0;
        CALL(FN_COL_LINE_BOX_FACE);
    }
}

static void collide_line_box(kr_ctx *c) {
    ENTER(0x8c0bf5a0u);
    uint32_t p1_out = c->r[4];
    uint32_t n1_out = c->r[5];
    uint32_t p2_out = c->r[6];
    uint32_t n2_out = c->r[7];
    uint32_t sp = c->r[15];
    uint32_t p1 = col_r32(sp + 0u);
    uint32_t p0 = col_r32(sp + 4u);
    uint32_t box = col_r32(sp + 8u);
    FRAME(68);

    col_w32(COL_BOX_T1, 0x1001u);
    col_w32(COL_BOX_T2, 0x1001u);
    col_w32(COL_BOX_P1_PTR, p1_out);
    col_w32(COL_BOX_P2_PTR, p2_out);
    col_w32(COL_BOX_N1_PTR, n1_out);
    col_w32(COL_BOX_N2_PTR, n2_out);

    uint32_t normal_slot = IN_FRAME(0u);
    uint32_t delta_slot = IN_FRAME(8u);
    int32_t dx = (int16_t)col_r16(p1 + 0u) - (int16_t)col_r16(p0 + 0u);
    int32_t dy = (int16_t)col_r16(p1 + 2u) - (int16_t)col_r16(p0 + 2u);
    int32_t dz = (int16_t)col_r16(p1 + 4u) - (int16_t)col_r16(p0 + 4u);
    col_w32(delta_slot + 0u, (uint32_t)dx);
    col_w32(delta_slot + 4u, (uint32_t)dy);
    col_w32(delta_slot + 8u, (uint32_t)dz);

    /* -X and +X faces (SH-4 advances its incoming stack param slot at sp+8 by +6, then +2) */
    col_w32(sp + 8u, box + 6u);
    col_call_box_face(c, normal_slot, -0x1000, 0, 0,
                      (int32_t)(int16_t)(-(int16_t)col_r16(p0 + 0u)),
                      -dx,
                      (int32_t)(int16_t)(-(int16_t)col_r16(box + 4u)),
                      p0, delta_slot, box, FN_COL_BOX_FACE_YZ);
    col_call_box_face(c, normal_slot, 0x1000, 0, 0,
                      (int16_t)col_r16(p0 + 0u),
                      dx,
                      (int16_t)col_r16(box + 10u),
                      p0, delta_slot, box, FN_COL_BOX_FACE_YZ);

    /* -Y and +Y faces (-Y loads 16-bit low half of dy, negates, sign-extends) */
    col_w32(sp + 8u, box + 8u);
    col_call_box_face(c, normal_slot, 0, -0x1000, 0,
                      (int32_t)(int16_t)(-(int16_t)col_r16(p0 + 2u)),
                      (int32_t)(int16_t)(-(int16_t)dy),
                      (int32_t)(int16_t)(-(int16_t)col_r16(box + 6u)),
                      p0, delta_slot, box, FN_COL_BOX_FACE_XZ);
    col_call_box_face(c, normal_slot, 0, 0x1000, 0,
                      (int16_t)col_r16(p0 + 2u),
                      dy,
                      (int16_t)col_r16(box + 12u),
                      p0, delta_slot, box, FN_COL_BOX_FACE_XZ);

    /* -Z and +Z faces (-Z loads 16-bit low half of dz, negates, sign-extends) */
    col_call_box_face(c, normal_slot, 0, 0, -0x1000,
                      (int32_t)(int16_t)(-(int16_t)col_r16(p0 + 4u)),
                      (int32_t)(int16_t)(-(int16_t)dz),
                      (int32_t)(int16_t)(-(int16_t)col_r16(box + 8u)),
                      p0, delta_slot, box, FN_COL_BOX_FACE_XY);
    col_call_box_face(c, normal_slot, 0, 0, 0x1000,
                      (int16_t)col_r16(p0 + 4u),
                      dz,
                      (int16_t)col_r16(box + 14u),
                      p0, delta_slot, box, FN_COL_BOX_FACE_XY);

    if (col_r32(COL_BOX_T2) != 0x1001u) {
        c->r[0] = 2u;
    } else if (col_r32(COL_BOX_T1) != 0x1001u) {
        c->r[0] = 1u;
    } else {
        c->r[0] = 0u;
    }
}

/* ---- 0x8C0BF7C0: collide_closest_point_on_segment -------------------------------------------- */

static void collide_closest_point_on_segment(kr_ctx *c) {
    ENTER(0x8c0bf7c0u);
    uint32_t out = c->r[4];
    uint32_t p0 = c->r[5];
    uint32_t p1 = c->r[6];
    uint32_t pt = c->r[7];
    FRAME(76);

    int16_t dx = (int16_t)((int16_t)col_r16(p1 + 0u) - (int16_t)col_r16(p0 + 0u));
    int16_t dy = (int16_t)((int16_t)col_r16(p1 + 2u) - (int16_t)col_r16(p0 + 2u));
    int16_t dz = (int16_t)((int16_t)col_r16(p1 + 4u) - (int16_t)col_r16(p0 + 4u));
    col_w16(0x8C1A814Cu, (uint16_t)dx);
    col_w16(0x8C1A814Eu, (uint16_t)dy);
    col_w16(0x8C1A8150u, (uint16_t)dz);

    col_w16(0x8C1A812Cu, (uint16_t)dx);
    col_w16(0x8C1A812Eu, (uint16_t)dy);
    col_w16(0x8C1A8130u, (uint16_t)dz);
    col_w16(0x8C1A8132u, col_r16(p0 + 0u));
    col_w16(0x8C1A8134u, col_r16(p0 + 2u));
    col_w16(0x8C1A8136u, col_r16(p0 + 4u));
    col_w16(0x8C1A8138u, col_r16(pt + 0u));
    col_w16(0x8C1A813Au, col_r16(pt + 2u));
    col_w16(0x8C1A813Cu, col_r16(pt + 4u));

    col_gte_rot(c, 0x8C1A812Cu, 0x8C1A812Cu);
    int32_t den = (int32_t)col_r32(COL_GTE_MAC1 + 0u);
    int32_t dot_p0 = (int32_t)col_r32(COL_GTE_MAC1 + 4u);
    int32_t dot_pt = (int32_t)col_r32(COL_GTE_MAC1 + 8u);
    col_w32(0x8C1A815Cu, (uint32_t)den);
    col_w32(0x8C1A8160u, (uint32_t)dot_p0);
    col_w32(0x8C1A8164u, (uint32_t)dot_pt);

    int32_t t = (dot_p0 - dot_pt) << 12;
    if (den != 0) {
        t = col_sdiv(c, -t, den);
    }

    if (t <= 0) {
        col_copy_svec(out, p0);
    } else if (t > 4095) {
        col_copy_svec(out, p1);
    } else {
        col_w16(out + 0u, (uint16_t)((((int16_t)col_r16(0x8C1A814Cu) * t) >> 12) +
                                     (int16_t)col_r16(p0 + 0u)));
        col_w16(out + 2u, (uint16_t)((((int16_t)col_r16(0x8C1A814Eu) * t) >> 12) +
                                     (int16_t)col_r16(p0 + 2u)));
        col_w16(out + 4u, (uint16_t)((((int16_t)col_r16(0x8C1A8150u) * t) >> 12) +
                                     (int16_t)col_r16(p0 + 4u)));
    }
    c->r[0] = (uint32_t)t;
}

/* ---- 0x8C0BFAA0: collide_sphere_bsp_bbox ----------------------------------------------------- */

static void collide_sphere_bsp_bbox(kr_ctx *c) {
    ENTER(0x8c0bfaa0u);
    uint32_t center = c->r[4];
    int32_t rad = (int16_t)c->r[5];
    uint32_t bbox = c->r[6];

    int32_t cz = (int16_t)col_r16(center + 4u);
    int32_t cy = (int16_t)col_r16(center + 2u);
    int32_t cx = (int16_t)col_r16(center + 0u);
    c->r[0] = (cz - rad < (int16_t)col_r16(bbox + 0x0Au) &&
               cz + rad > (int16_t)col_r16(bbox + 0x04u) &&
               cy - rad < (int16_t)col_r16(bbox + 0x08u) &&
               cy + rad > (int16_t)col_r16(bbox + 0x02u) &&
               cx - rad < (int16_t)col_r16(bbox + 0x06u) &&
               cx + rad > (int16_t)col_r16(bbox + 0x00u)) ? 1u : 0u;
}

/* ---- 0x8C0BFB20: collide_bsp_tree_walk ------------------------------------------------------- */

static void collide_bsp_tree_walk(kr_ctx *c) {
    ENTER(0x8c0bfb20u);
    uint32_t pcol = c->r[4];
    FRAME(52);

    col_w16(pcol + 0x10u, (uint16_t)(((int16_t)col_r16(pcol + 0u) + (int16_t)col_r16(pcol + 8u)) >> 1));
    col_w16(pcol + 0x12u, (uint16_t)(((int16_t)col_r16(pcol + 2u) + (int16_t)col_r16(pcol + 10u)) >> 1));
    col_w16(pcol + 0x14u, (uint16_t)(((int16_t)col_r16(pcol + 4u) + (int16_t)col_r16(pcol + 12u)) >> 1));
    col_w16(pcol + 0x18u, (uint16_t)((int16_t)col_r16(pcol + 0u) - (int16_t)col_r16(pcol + 8u)));
    col_w16(pcol + 0x1Au, (uint16_t)((int16_t)col_r16(pcol + 2u) - (int16_t)col_r16(pcol + 10u)));
    col_w16(pcol + 0x1Cu, (uint16_t)((int16_t)col_r16(pcol + 4u) - (int16_t)col_r16(pcol + 12u)));

    c->r[4] = pcol + 0x18u;
    CALL(FN_MATH_VECLEN);
    int32_t len = (int32_t)c->r[0];
    int32_t rad = (int16_t)(((len + (len << 3)) >> 3) + (int32_t)(uint16_t)col_r16(pcol + 6u));

    col_w32(pcol + 0xB4u, 0u);
    col_w32(pcol + 0xB8u, pcol + 0xB8u);
    uint32_t node = col_r32(col_r32(pcol + 0x2Cu));
    uint32_t stack_top = pcol + 0xBCu;
    col_w32(stack_top, node);

    uint32_t result = 0u;
    if (node != stack_top) {
        for (;;) {
            stack_top -= 4u;
            if ((col_r8(node + 0x0Cu) & 2u) != 0u) {
                int32_t count = (int32_t)col_r8(node + 0x0Du);
                uint32_t face = col_r32(node + 0x10u);
                for (int32_t i = 0; i < count; ) {
                    int16_t attr = (int16_t)col_r16(face + 6u);
                    if (((1u << (attr & 31)) & col_r32(pcol + 0x34u)) != 0u) {
                        col_w32(pcol + 0xB4u, 1u);
                    } else {
                        col_w32(pcol + 0x20u, face);
                        c->r[4] = pcol;
                        CALL(FN_COL_SPHERE_FACE);
                        int32_t hit = (int32_t)c->r[0];
                        if (hit > 0) {
                            int16_t fa = (int16_t)col_r16(face + 6u);
                            int is_type4 = ((fa & 14) == 4);
                            int is_type10 = ((fa & 14) == 10);
                            if ((fa & 1) != 0 && (is_type4 || is_type10)) {
                                int32_t sig_idx = (int16_t)col_r16(face + 0x0Au);
                                uint32_t sig_tbl = col_r32(col_r32(pcol + 0x2Cu) + 0x3Cu);
                                uint32_t sig_ptr = col_r32(sig_tbl + ((uint32_t)sig_idx << 2));
                                if ((is_type4 && hit == 1) || is_type10) {
                                    if (sig_idx >= 0 &&
                                        col_r32(pcol + 0x38u) != sig_ptr &&
                                        col_r32(pcol + 0x3Cu) != sig_ptr) {
                                        int32_t nsig = (int32_t)col_r32(pcol + 0x40u);
                                        if (nsig <= 1 && col_r32(pcol + 0x30u) != 0u) {
                                            col_w32(pcol + 0x38u + ((uint32_t)nsig << 2), sig_ptr);
                                            col_w32(pcol + 0x40u, (uint32_t)(nsig + 1));
                                            c->r[4] = col_r32(pcol + 0x30u);
                                            c->r[5] = sig_ptr + 4u;
                                            CALL(FN_SIGNAL_HANDLE);
                                        }
                                    }
                                }
                            } else {
                                result = 1u;
                                goto done;
                            }
                        } else if (hit == -1) {
                            face += 12u;
                            while (i < count) {
                                if (((uint16_t)col_r16(face + 6u) & 0x8000u) == 0u) {
                                    break;
                                }
                                col_w32(pcol + 0xB4u, 1u);
                                i++;
                                face += 12u;
                                if (i < count) {
                                    SPEND(14);
                                }
                            }
                            face -= 12u;
                        }
                    }
                    i++;
                    face += 12u;
                    if (i < count) {
                        SPEND(142);
                    }
                }
            } else {
                uint32_t left = col_r32(node + 0x10u);
                uint32_t right = col_r32(node + 0x14u);
                c->r[4] = pcol + 0x10u;
                c->r[5] = (uint32_t)rad;
                c->r[6] = left;
                CALL(FN_COL_SPHERE_BSP_BBOX);
                if (c->r[0] != 0u) {
                    stack_top += 4u;
                    col_w32(stack_top, left);
                }
                c->r[4] = pcol + 0x10u;
                c->r[5] = (uint32_t)rad;
                c->r[6] = right;
                CALL(FN_COL_SPHERE_BSP_BBOX);
                if (c->r[0] != 0u) {
                    stack_top += 4u;
                    col_w32(stack_top, right);
                }
            }
            node = col_r32(stack_top);
            if (node == stack_top) {
                break;
            }
            SPEND(213);
        }
    }
done:
    c->r[0] = result;
}

/* ---- 0x8C0BFDA0: collide_terrain_resolve ----------------------------------------------------- */

static void collide_terrain_resolve(kr_ctx *c) {
    ENTER(0x8c0bfda0u);
    uint32_t pcol = c->r[4];
    FRAME(44);

    col_w32(pcol + 0x48u, 0x7FFFFFFFu);
    col_w32(pcol + 0x38u, 0u);
    col_w32(pcol + 0x3Cu, 0u);
    col_w32(pcol + 0x40u, 0u);
    uint32_t terrain = col_r32(pcol + 0x2Cu);
    col_w32(pcol + 0x24u, col_r32(terrain + 0x40u));
    col_w32(pcol + 0x28u, col_r32(terrain + 0x30u));

    c->r[4] = pcol;
    CALL(FN_COL_BSP_WALK);
    if (c->r[0] != 0u) {
        int32_t iter = 0;
        for (;;) {
            uint32_t inst = col_r32(pcol + 0x30u);
            uint32_t cb = col_r32(inst + 0xF8u);
            if (cb != 0u) {
                c->r[4] = inst;
                c->r[5] = col_r32(COL_GAME_TRACKER_PTR);
                c->r[6] = 17u;
                c->r[7] = pcol;
                CALL(cb);
            }
            col_w16(pcol + 0u, (uint16_t)((int16_t)col_r16(pcol + 0u) + (int16_t)col_r16(pcol + 0x54u)));
            col_w16(pcol + 2u, (uint16_t)((int16_t)col_r16(pcol + 2u) + (int16_t)col_r16(pcol + 0x56u)));
            col_w16(pcol + 4u, (uint16_t)((int16_t)col_r16(pcol + 4u) + (int16_t)col_r16(pcol + 0x58u)));
            col_w32(pcol + 0x48u, 0x7FFFFFFFu);

            int done = 0;
            if (col_r32(pcol + 0x54u) != 0u || (int16_t)col_r16(pcol + 0x58u) != 0) {
                c->r[4] = pcol;
                CALL(FN_COL_BSP_WALK);
                if (c->r[0] == 0u) {
                    done = 1;
                }
            } else {
                done = 1;
            }
            iter++;
            if (done || iter > 4) {
                break;
            }
            SPEND(52);
        }
    }
}

/* ---- 0x8C0BFEA0: collide_line_instance ------------------------------------------------------- */

static void collide_line_instance(kr_ctx *c) {
    ENTER(0x8c0bfea0u);
    uint32_t lcol = c->r[4];
    uint32_t inst = c->r[5];
    FRAME(292);

    uint32_t tri_nrm = IN_FRAME(0u);
    uint32_t box_nrm = IN_FRAME(8u);
    uint32_t work = COL_LINE_WORK;
    uint32_t model = col_r32(col_r32(col_r32(inst + 0x1Cu) + 0x10u) +
                             ((uint32_t)(int32_t)(int16_t)col_r16(inst + 0xA2u) << 2));
    uint32_t flags = col_r32(inst + 0x14u);
    int32_t mask_sph = ((flags & 0x20000000u) != 0u) ? (int32_t)col_r32(inst + 0x14Cu) : 0;
    int32_t mask_tri = ((flags & 0x20000000u) != 0u) ? (int32_t)col_r32(inst + 0x150u) : 0;
    int32_t mask_box = ((flags & 0x20000000u) != 0u) ? (int32_t)col_r32(inst + 0x154u) : 0;

    uint32_t mat = col_r32(inst + 0x30u);
    uint32_t seg = col_r32(model + 0x18u);
    uint32_t seg_end = seg + (uint32_t)((int32_t)(int16_t)col_r16(model + 0x06u) * 24);

    while (seg < seg_end) {
        uint32_t hinfo = col_r32(seg + 0x14u);
        if (hinfo != 0u) {
            c->r[4] = work;
            c->r[5] = mat;
            CALL(FN_PIPE3D_INVERT_MAT);

            col_w32(work + 0x34u, col_r32(mat + 0x14u));
            col_w32(work + 0x38u, col_r32(mat + 0x18u));
            col_w32(work + 0x3Cu, col_r32(mat + 0x1Cu));

            /* Transpose inverse rotation back to forward rotation at work+0x20 */
            col_w16(work + 0x20u, col_r16(work + 0x00u));
            col_w16(work + 0x26u, col_r16(work + 0x02u));
            col_w16(work + 0x2Cu, col_r16(work + 0x04u));
            col_w16(work + 0x22u, col_r16(work + 0x06u));
            col_w16(work + 0x28u, col_r16(work + 0x08u));
            col_w16(work + 0x2Eu, col_r16(work + 0x0Au));
            col_w16(work + 0x24u, col_r16(work + 0x0Cu));
            col_w16(work + 0x2Au, col_r16(work + 0x0Eu));
            col_w16(work + 0x30u, col_r16(work + 0x10u));

            /* Transform line endpoints into segment local space */
            col_gte_rottrans(c, work, col_r32(lcol + 0x14u));
            col_w32(work + 0x70u, col_r32(COL_GTE_MAC1 + 0u));
            col_w32(work + 0x74u, col_r32(COL_GTE_MAC1 + 4u));
            col_w32(work + 0x78u, col_r32(COL_GTE_MAC1 + 8u));
            col_w32(work + 0x94u, col_r32(COL_GTE_MAC0));

            col_gte_load_vec_addr(col_r32(lcol + 0x18u));
            CALL(FN_GTE_ROTTRANS);
            col_w32(work + 0x40u, col_r32(COL_GTE_MAC1 + 0u));
            col_w32(work + 0x44u, col_r32(COL_GTE_MAC1 + 4u));
            col_w32(work + 0x48u, col_r32(COL_GTE_MAC1 + 8u));
            col_w32(work + 0x94u, col_r32(COL_GTE_MAC0));

            col_w16(work + 0x7Cu, col_r16(work + 0x40u));
            col_w16(work + 0x7Eu, col_r16(work + 0x44u));
            col_w16(work + 0x80u, col_r16(work + 0x48u));
            col_w16(work + 0x84u, col_r16(work + 0x70u));
            col_w16(work + 0x86u, col_r16(work + 0x74u));
            col_w16(work + 0x88u, col_r16(work + 0x78u));

            /* Line vs spheres */
            uint32_t nsph = col_r32(hinfo + 0x08u);
            if (nsph != 0u && (mask_sph & 1) == 0 && (col_r32(lcol + 0x24u) & 32u) == 0u) {
                uint32_t sph = col_r32(hinfo + 0x0Cu);
                uint32_t sph_end = sph + (nsph << 4);
                while (sph < sph_end) {
                    uint8_t t = col_r8(sph + 5u);
                    if ((col_r32(sph + 0u) & 0x2000u) != 0u && (col_is_solid_type(t) || t <= 2u)) {
                        c->r[4] = work + 0x8Cu;
                        c->r[5] = work + 0x7Cu;
                        c->r[6] = work + 0x84u;
                        c->r[7] = sph + 8u;
                        CALL(FN_COL_CLOSEST_ON_SEG);

                        int32_t cdx = (int16_t)col_r16(work + 0x8Cu) - (int16_t)col_r16(sph + 8u);
                        int32_t cdy = (int16_t)col_r16(work + 0x8Eu) - (int16_t)col_r16(sph + 10u);
                        int32_t cdz = (int16_t)col_r16(work + 0x90u) - (int16_t)col_r16(sph + 12u);
                        col_w32(work + 0x64u, (uint32_t)cdx);
                        col_w32(work + 0x68u, (uint32_t)cdy);
                        col_w32(work + 0x6Cu, (uint32_t)cdz);

                        uint32_t rad = (uint16_t)col_r16(sph + 0x0Eu);
                        if ((uint32_t)(cdx * cdx + cdy * cdy + cdz * cdz) < rad * rad) {
                            int32_t dx = (int16_t)col_r16(work + 0x7Cu) - (int16_t)col_r16(sph + 8u);
                            int32_t dy = (int16_t)col_r16(work + 0x7Eu) - (int16_t)col_r16(sph + 10u);
                            int32_t dz = (int16_t)col_r16(work + 0x80u) - (int16_t)col_r16(sph + 12u);
                            col_w32(work + 0x64u, (uint32_t)dx);
                            col_w32(work + 0x68u, (uint32_t)dy);
                            col_w32(work + 0x6Cu, (uint32_t)dz);

                            int32_t dist32 = col_approx_dist32(dx, dy, dz);
                            int32_t dist = dist32 >> 5;
                            if (dist != 0) {
                                col_w32(work + 0x4Cu, (uint32_t)col_sdiv(c, dx << 12, dist));
                                col_w32(work + 0x50u, (uint32_t)col_sdiv(c, dy << 12, dist));
                                col_w32(work + 0x54u, (uint32_t)col_sdiv(c, dz << 12, dist));

                                int32_t pen = (int32_t)(uint16_t)col_r16(sph + 0x0Eu) - dist;
                                int32_t px = dx * pen;
                                int32_t py = dy * pen;
                                int32_t pz = dz * pen;
                                col_w32(work + 0x64u, (uint32_t)px);
                                col_w32(work + 0x68u, (uint32_t)py);
                                col_w32(work + 0x6Cu, (uint32_t)pz);

                                int32_t ox = col_sdiv(c, px << 5, dist32);
                                int32_t oy = col_sdiv(c, py << 5, dist32);
                                int32_t oz = col_sdiv(c, pz << 5, dist32);
                                col_w32(work + 0x64u, (uint32_t)ox);
                                col_w32(work + 0x68u, (uint32_t)oy);
                                col_w32(work + 0x6Cu, (uint32_t)oz);

                                col_w16(work + 0x84u,
                                        (uint16_t)((int16_t)col_r16(work + 0x7Cu) + (int16_t)ox));
                                col_w16(work + 0x86u,
                                        (uint16_t)((int16_t)col_r16(work + 0x7Eu) + (int16_t)oy));
                                col_w16(work + 0x88u,
                                        (uint16_t)((int16_t)col_r16(work + 0x80u) + (int16_t)oz));

                                col_gte_load_rot(work + 0x20u);
                                col_gte_load_trans(mat);
                                col_gte_load_vec_addr(work + 0x84u);
                                CALL(FN_GTE_ROTTRANS);
                                col_w32(work + 0x70u, col_r32(COL_GTE_MAC1 + 0u));
                                col_w32(work + 0x74u, col_r32(COL_GTE_MAC1 + 4u));
                                col_w32(work + 0x78u, col_r32(COL_GTE_MAC1 + 8u));
                                col_w32(work + 0x94u, col_r32(COL_GTE_MAC0));

                                col_gte_load_rot(work + 0x20u);
                                col_w32(COL_GTE_IR_IN + 0x00u, col_r32(work + 0x4Cu));
                                col_w32(COL_GTE_IR_IN + 0x04u, col_r32(work + 0x50u));
                                col_w32(COL_GTE_IR_IN + 0x08u, col_r32(work + 0x54u));
                                col_w32(COL_GTE_IR_IN + 0x0Cu, col_r32(work + 0x58u));
                                CALL(FN_GTE_ROTMUL);
                                col_w32(work + 0x58u, col_r32(COL_GTE_IR_OUT + 0u));
                                col_w32(work + 0x5Cu, col_r32(COL_GTE_IR_OUT + 4u));
                                col_w32(work + 0x60u, col_r32(COL_GTE_IR_OUT + 8u));

                                uint32_t new_pt = col_r32(lcol + 0x14u);
                                col_w16(new_pt + 0u, col_r16(work + 0x70u));
                                col_w16(new_pt + 2u, col_r16(work + 0x74u));
                                col_w16(new_pt + 4u, col_r16(work + 0x78u));
                                col_w16(lcol + 0x0Cu, col_r16(work + 0x58u));
                                col_w16(lcol + 0x0Eu, col_r16(work + 0x5Cu));
                                col_w16(lcol + 0x10u, col_r16(work + 0x60u));
                                col_w32(lcol + 0x00u, 1u);
                                col_w32(lcol + 0x04u, sph);
                                col_w32(lcol + 0x08u, inst);
                            }
                        }
                    }
                    sph += 16u;
                    if (sph < sph_end) {
                        SPEND(580);
                    }
                }
            }

            /* Line vs triangles */
            if (col_r32(hinfo + 0x00u) != 0u && (mask_tri & 1) == 0) {
                uint32_t hit_face = 0u;
                ON_STACK(4) {
                    col_w32(c->r[15] + 0u, tri_nrm);
                    c->r[4] = work + 0x84u;
                    c->r[5] = work + 0x7Cu;
                    c->r[6] = hinfo;
                    c->r[7] = model;
                    CALL(FN_COL_LINE_TRIS);
                    hit_face = c->r[0];
                }
                if (hit_face != 0u) {
                    col_gte_rot(c, work + 0x20u, tri_nrm);
                    col_w16(lcol + 0x0Cu, col_r16(COL_GTE_MAC1 + 0u));
                    col_w16(lcol + 0x0Eu, col_r16(COL_GTE_MAC1 + 4u));
                    col_w16(lcol + 0x10u, col_r16(COL_GTE_MAC1 + 8u));
                    col_w32(lcol + 0x00u, 2u);
                    col_w32(lcol + 0x04u, hit_face);
                    col_w32(lcol + 0x08u, inst);
                }
            }

            /* Line vs boxes */
            uint32_t nbox = col_r32(hinfo + 0x10u);
            if (nbox != 0u && (mask_box & 1) == 0) {
                uint32_t box = col_r32(hinfo + 0x14u);
                uint32_t box_end = box + nbox * 28u;
                while (box < box_end) {
                    int32_t sx = (int16_t)col_r16(inst + 0x68u);
                    int32_t sy = (int16_t)col_r16(inst + 0x6Au);
                    int32_t sz = (int16_t)col_r16(inst + 0x6Cu);
                    col_w16(box + 0x0Au, (uint16_t)(((int16_t)col_r16(box + 0x16u) * sx) >> 12));
                    col_w16(box + 0x0Cu, (uint16_t)(((int16_t)col_r16(box + 0x18u) * sy) >> 12));
                    col_w16(box + 0x0Eu, (uint16_t)(((int16_t)col_r16(box + 0x1Au) * sz) >> 12));
                    col_w16(box + 0x04u, (uint16_t)(((int16_t)col_r16(box + 0x10u) * sx) >> 12));
                    col_w16(box + 0x06u, (uint16_t)(((int16_t)col_r16(box + 0x12u) * sy) >> 12));
                    col_w16(box + 0x08u, (uint16_t)(((int16_t)col_r16(box + 0x14u) * sz) >> 12));
                    box += 28u;
                    if (box < box_end) {
                        SPEND(143);
                    }
                }
                c->r[4] = work + 0x84u;
                c->r[5] = work + 0x7Cu;
                c->r[6] = hinfo;
                c->r[7] = box_nrm;
                CALL(FN_COL_LINE_BOXES);
                uint32_t hit_box = c->r[0];
                if (hit_box != 0u) {
                    col_gte_rot(c, work + 0x20u, box_nrm);
                    col_w16(lcol + 0x0Cu, col_r16(COL_GTE_MAC1 + 0u));
                    col_w16(lcol + 0x0Eu, col_r16(COL_GTE_MAC1 + 4u));
                    col_w16(lcol + 0x10u, col_r16(COL_GTE_MAC1 + 8u));
                    col_w32(lcol + 0x00u, 5u);
                    col_w32(lcol + 0x04u, hit_box);
                    col_w32(lcol + 0x08u, inst);
                }
            }

            /* Transform modified local hit point back to world space */
            if ((int32_t)(int16_t)col_r16(work + 0x84u) != (int32_t)col_r32(work + 0x70u) ||
                (int32_t)(int16_t)col_r16(work + 0x86u) != (int32_t)col_r32(work + 0x74u) ||
                (int32_t)(int16_t)col_r16(work + 0x88u) != (int32_t)col_r32(work + 0x78u)) {
                col_copy_svec(lcol + 0x1Cu, work + 0x84u);
                col_gte_load_rot(work + 0x20u);
                col_gte_load_trans(mat);
                col_gte_load_vec_addr(work + 0x84u);
                CALL(FN_GTE_ROTTRANS);
                col_w32(work + 0x70u, col_r32(COL_GTE_MAC1 + 0u));
                col_w32(work + 0x74u, col_r32(COL_GTE_MAC1 + 4u));
                col_w32(work + 0x78u, col_r32(COL_GTE_MAC1 + 8u));
                col_w32(work + 0x94u, col_r32(COL_GTE_MAC0));
                uint32_t new_pt = col_r32(lcol + 0x14u);
                col_w16(new_pt + 0u, col_r16(work + 0x70u));
                col_w16(new_pt + 2u, col_r16(work + 0x74u));
                col_w16(new_pt + 4u, col_r16(work + 0x78u));
            }
        }
        mask_sph >>= 1;
        mask_tri >>= 1;
        mask_box >>= 1;
        mat += 32u;
        seg += 24u;
        if (seg < seg_end) {
            SPEND(1595);
        }
    }
}

/* ---- collision entry points ------------------------------------------------------------------ */

PORT(8c0bcfa0) { collide_instances_pair(c); }
PORT(8c0be0e0) { collide_instances_broadphase(c); }
PORT(8c0be200) { collide_instance_list_pairs(c); }
PORT(8c0be3a0) { collide_sphere_box(c); }
PORT(8c0be6c0) { collide_point_clamp_box(c); }
PORT(8c0be760) { collide_sphere_point(c); }
PORT(8c0be920) { collide_gte_read_svector(c); }
PORT(8c0be960) { collide_instance_terrain(c); }
PORT(8c0beb80) { collide_instance_list_terrain(c); }
PORT(8c0bec00) { collide_point_in_tri_2d(c); }
PORT(8c0bee20) { collide_point_in_tri_3d(c); }
PORT(8c0bef20) { collide_point_in_pcollide_tri(c); }
PORT(8c0bf000) { collide_unpack_normal(c); }
PORT(8c0bf080) { collide_offset_matrices(c); }
PORT(8c0bf1a0) { collide_line_plane(c); }
PORT(8c0bf320) { collide_insert_two_hits(c); }
PORT(8c0bf400) { collide_box_face_yz(c); }
PORT(8c0bf440) { collide_box_face_xz(c); }
PORT(8c0bf480) { collide_box_face_xy(c); }
PORT(8c0bf4c0) { collide_line_box_face(c); }
PORT(8c0bf5a0) { collide_line_box(c); }
PORT(8c0bf7c0) { collide_closest_point_on_segment(c); }
PORT(8c0bfaa0) { collide_sphere_bsp_bbox(c); }
PORT(8c0bfb20) { collide_bsp_tree_walk(c); }
PORT(8c0bfda0) { collide_terrain_resolve(c); }
PORT(8c0bfea0) { collide_line_instance(c); }
