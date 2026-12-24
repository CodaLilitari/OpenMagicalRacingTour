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
