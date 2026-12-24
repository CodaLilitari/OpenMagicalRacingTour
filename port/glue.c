/* HUD and menu glue (0x8C0AFB60..0x8C0B0BDF).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "b5_common.h"

#define GLUE_GAMETRACKER_PTR    0x8C12380Cu
#define GLUE_MULTIPLAYER_COUNT  0x8C13D094u
#define GLUE_GAME_MODE          0x8C13CE78u
#define GLUE_ACTIVE_SCREEN      0x8C176C50u
#define GLUE_DRAW_Z             0x8C176C54u

#define GLUE_CHARSEL_STATE      0x8C1D0670u
#define GLUE_CHARSEL_SLOT       0x8C1D0684u
#define GLUE_CHARSEL_FLAG       0x8C1D06C4u

#define GLUE_TAG_HEADSUP        0x8C118EE0u
#define GLUE_TAG_CHARSEL        0x8C118EECu
#define GLUE_TAG__STATUS_       0x8C118EF8u
#define GLUE_TAG_COINSUM2       0x8C118F04u
#define GLUE_TAG_POWERUP2       0x8C118F10u
#define GLUE_TAG_POLEPOS2       0x8C118F1Cu
#define GLUE_TAG_LEVELMAP       0x8C118F28u
#define GLUE_TAG_SPEEDO         0x8C118F34u
#define GLUE_TAG_BACKDROP       0x8C118F40u
#define GLUE_TAG_SEL_HEAD       0x8C118F4Cu
#define GLUE_TAG_WHEELDOT       0x8C118F58u
#define GLUE_TAG_NAME_ENT       0x8C118F64u
#define GLUE_TAG_LVLSELCT       0x8C118F70u
#define GLUE_TAG_STATUS         0x8C118F7Cu
#define GLUE_TAG_BITMAP         0x8C118F88u
#define GLUE_TAG_BITMAPS        0x8C118F94u
#define GLUE_TAG_BITMAPZ        0x8C118FA0u
#define GLUE_TAG_POWERUP        0x8C118FACu
#define GLUE_TAG_POLEPOS        0x8C118FB8u
#define GLUE_TAG_LAPTIME        0x8C118FC4u
#define GLUE_TAG_COINICON       0x8C118FD0u
#define GLUE_TAG_COINSUM        0x8C118FDCu
#define GLUE_TAG_PLC_HEAD       0x8C118FE8u

static inline int glue_tag_eq(uint32_t w0, uint32_t w1, uint32_t tag_addr) {
    return w0 == *VIEW(uint32_t, tag_addr) && w1 == *VIEW(uint32_t, tag_addr + 4u);
}

static inline void glue_draw_sprite(kr_ctx *c, uint32_t sprite, int32_t x, int32_t y,
                                    int32_t sx, int32_t sy, uint32_t flags) {
    ON_STACK(8) {
        *EDIT(uint32_t, IN_FRAME(0)) = (uint32_t)sy;
        *EDIT(uint32_t, IN_FRAME(4)) = flags;
        b5_call4(c, 0x8C0B0BE0u, sprite, (uint32_t)x, (uint32_t)y, (uint32_t)sx);
    }
}

static inline void glue_draw_coin_icon(kr_ctx *c, int32_t id, int32_t frame, int32_t x, int32_t y,
                                       int32_t sx, int32_t sy, int32_t flip, int32_t mode) {
    ON_STACK(16) {
        *EDIT(uint32_t, IN_FRAME(0)) = (uint32_t)sx;
        *EDIT(uint32_t, IN_FRAME(4)) = (uint32_t)sy;
        *EDIT(uint32_t, IN_FRAME(8)) = (uint32_t)flip;
        *EDIT(uint32_t, IN_FRAME(12)) = (uint32_t)mode;
        b5_call4(c, 0x8C0B0E80u, (uint32_t)id, (uint32_t)frame, (uint32_t)x, (uint32_t)y);
    }
}

/* 8C0AFB60: GLUE_Process — per-frame HUD/menu glue update. */
PORT(8c0afb60) {
    ENTER(0x8C0AFB60u);
    FRAME(16);
    uint32_t gt = *VIEW(uint32_t, GLUE_GAMETRACKER_PTR);
    uint32_t base_z = *VIEW(uint32_t, gt + 0x38u);
    *EDIT(uint32_t, GLUE_DRAW_Z) = base_z - 1016u;
    if ((uint16_t)(*VIEW(int16_t, gt + 0x18100u) - 14) <= 1u) {
        *EDIT(uint32_t, GLUE_DRAW_Z) = base_z + 8u;
    }

    int16_t state = *VIEW(int16_t, gt + 0x18104u);
    if (state == 0 || state == 6) {
        if (*VIEW(uint32_t, GLUE_ACTIVE_SCREEN) != 0) {
            uint32_t is_demo = b5_call0(c, 0x8C08CE40u);
            uint32_t screen = *VIEW(uint32_t, GLUE_ACTIVE_SCREEN);
            if (is_demo != 0) {
                b5_call1(c, 0x8C0B11E0u, screen);
            } else {
                b5_call1(c, 0x8C0AFEA0u, screen);
            }
        }
    }

    gt = *VIEW(uint32_t, GLUE_GAMETRACKER_PTR);
    if ((*VIEW(uint32_t, gt + 0x18038u) & 0x00100000u) != 0 ||
        (*VIEW(uint32_t, *VIEW(uint32_t, gt + 0x60u) + 0x70u) & 8u) != 0) {
        *EDIT(uint32_t, gt + 0x1811Cu) = 0;
    }

    gt = *VIEW(uint32_t, GLUE_GAMETRACKER_PTR);
    if (*VIEW(int16_t, gt + 0x18104u) != 6) {
        int32_t timer = *VIEW(int32_t, gt + 0x1811Cu);
        if (timer == 0) {
            b5_call0(c, 0x8C0A00C0u);
        } else if (timer > 0) {
            b5_call0(c, 0x8C0B1720u);
        }
    }

    if (*VIEW(int32_t, GLUE_MULTIPLAYER_COUNT) > 1) {
        b5_call0(c, 0x8C0B0F00u);
    }
    if (*VIEW(int32_t, GLUE_MULTIPLAYER_COUNT) > 2) {
        b5_call0(c, 0x8C0B0FC0u);
    }
}

/* 8C0AFC80: look up a glue screen entry by index. */
PORT(8c0afc80) {
    ENTER(0x8C0AFC80u);
    int32_t idx = (int32_t)c->r[4];
    uint32_t gt = *VIEW(uint32_t, GLUE_GAMETRACKER_PTR);
    uint32_t lvl = *VIEW(uint32_t, gt + 0x60u) + 252u;
    uint32_t ptr = *VIEW(uint32_t, lvl + 20u);
    if (idx < 0 || idx >= *VIEW(int32_t, lvl + 24u)) {
        c->r[0] = 0;
        return;
    }
    if (idx > 0) {
        int32_t rem = idx;
        for (;;) {
            uint32_t count = *VIEW(uint32_t, ptr + 68u);
            ptr += (count << 2) + 72u;
            rem--;
            if (rem == 0) {
                break;
            }
            SPEND(8);
        }
    }
    c->r[0] = ptr;
}

/* 8C0AFCE0: activate a glue screen by index. */
PORT(8c0afce0) {
    ENTER(0x8C0AFCE0u);
    FRAME(20);
    int32_t idx = (int32_t)c->r[4];
    uint32_t screen = b5_call1(c, 0x8C0AFC80u, (uint32_t)idx);
    if (screen == 0) {
        return;
    }

    uint32_t w0 = *VIEW(uint32_t, screen);
    uint32_t w1 = *VIEW(uint32_t, screen + 4u);
    if (glue_tag_eq(w0, w1, GLUE_TAG_HEADSUP)) {
        b5_call0(c, 0x8C0889E0u);
        if (b5_call0(c, 0x8C089640u) == 2u) {
            screen = b5_call1(c, 0x8C0AFC80u, (uint32_t)(idx + 1));
            if (screen == 0) {
                return;
            }
        }
    } else if (glue_tag_eq(w0, w1, GLUE_TAG_CHARSEL)) {
        if (*VIEW(uint32_t, GLUE_CHARSEL_FLAG) != 0) {
            *EDIT(uint32_t, GLUE_CHARSEL_FLAG) = 0;
            screen = b5_call1(c, 0x8C0AFC80u, (uint32_t)(idx + 1));
            b5_call0(c, 0x8C0B3020u);
        }
        uint32_t gt = *VIEW(uint32_t, GLUE_GAMETRACKER_PTR);
        uint32_t slot = *VIEW(uint32_t, GLUE_CHARSEL_SLOT);
        *EDIT(uint32_t, GLUE_CHARSEL_STATE + 8u) = *VIEW(uint32_t, gt + (slot << 2) + 0x18120u);
        *EDIT(uint32_t, GLUE_CHARSEL_STATE + 12u) = b5_call0(c, 0x8C0B1F20u);
        *EDIT(uint32_t, GLUE_CHARSEL_STATE + 16u) = 0;
    } else if (glue_tag_eq(w0, w1, GLUE_TAG__STATUS_)) {
        uint32_t mode = *VIEW(uint32_t, GLUE_GAME_MODE);
        uint32_t gt = *VIEW(uint32_t, GLUE_GAMETRACKER_PTR);
        uint16_t sub = (uint16_t)*VIEW(int16_t, gt + 0x18102u);
        if ((uint32_t)(mode - 2u) <= 1u ||
            (sub != 16u && sub != 14u && sub != 17u && sub != 13u)) {
            screen = b5_call1(c, 0x8C0AFC80u, 0u);
            *EDIT(int16_t, *VIEW(uint32_t, GLUE_GAMETRACKER_PTR) + 0x18102u) = 14;
        }
    }

    *EDIT(uint32_t, screen + 24u) = 1u;
    *EDIT(uint32_t, GLUE_ACTIVE_SCREEN) = screen;
}

/* 8C0AFE60: deactivate a glue screen (or the active screen if idx < 0). */
PORT(8c0afe60) {
    ENTER(0x8C0AFE60u);
    FRAME(8);
    int32_t idx = (int32_t)c->r[4];
    uint32_t screen = (idx < 0) ? *VIEW(uint32_t, GLUE_ACTIVE_SCREEN)
                                : b5_call1(c, 0x8C0AFC80u, (uint32_t)idx);
    if (screen != 0) {
        *EDIT(uint32_t, screen + 24u) = 0;
        *EDIT(uint32_t, GLUE_ACTIVE_SCREEN) = 0;
    }
}

/* 8C0AFEA0: draw every element in a glue screen. */
PORT(8c0afea0) {
    ENTER(0x8C0AFEA0u);
    FRAME(36);
    uint32_t screen = c->r[4];
    int32_t count = *VIEW(int32_t, screen + 68u);
    if (count <= 0) {
        return;
    }
    int32_t i = 0;
    for (;;) {
        uint32_t elem_idx = *VIEW(uint32_t, screen + 72u + (uint32_t)i * 4u);
        uint32_t gt = *VIEW(uint32_t, GLUE_GAMETRACKER_PTR);
        uint32_t lvl = *VIEW(uint32_t, gt + 0x60u) + 252u;
        uint32_t elem = *VIEW(uint32_t, lvl + 28u) + elem_idx * 32u;
        b5_call1(c, 0x8C0AFF80u, elem);
        i++;
        if (i >= *VIEW(int32_t, screen + 68u)) {
            break;
        }
        SPEND(16);
    }
}

/* 8C0AFF20: check whether standard HUD elements should draw. */
PORT(8c0aff20) {
    ENTER(0x8C0AFF20u);
    FRAME(12);
    uint32_t gt = *VIEW(uint32_t, GLUE_GAMETRACKER_PTR);
    uint32_t result = 1u;
    if (*VIEW(int16_t, gt + 0x18104u) == 6) {
        uint32_t lvl = (uint32_t)(int32_t)*VIEW(int16_t, gt + 0x18100u);
        if (lvl > 12u || b5_call0(c, 0x8C08CE40u) != 0) {
            result = 0u;
        }
    }
    c->r[0] = result;
}

/* 8C0AFF80: draw one HUD/menu glue element (spans 0x8C0AFF80..0x8C0B0BDF). */
PORT(8c0aff80) {
    ENTER(0x8C0AFF80u);
    FRAME(60);
    uint32_t elem = c->r[4];
    int32_t scale_x = 0x2000;
    int32_t scale_y = 0x1000;

    uint32_t tag0 = *VIEW(uint32_t, elem + 20u);
    uint32_t tag1 = *VIEW(uint32_t, elem + 24u);
    int32_t player = 0;
    if (glue_tag_eq(tag0, tag1, GLUE_TAG_COINSUM2) ||
        glue_tag_eq(tag0, tag1, GLUE_TAG_POWERUP2) ||
        glue_tag_eq(tag0, tag1, GLUE_TAG_POLEPOS2)) {
        player = 1;
    }

    uint32_t racer_id = b5_call1(c, 0x8C089700u, (uint32_t)player);
    tag0 = *VIEW(uint32_t, elem + 20u);
    tag1 = *VIEW(uint32_t, elem + 24u);

    if (glue_tag_eq(tag0, tag1, GLUE_TAG_LEVELMAP)) {
        if (b5_call1(c, 0x8C08C300u, (uint32_t)player) != 0) {
            return;
        }
        if (b5_call0(c, 0x8C089640u) == 4u) {
            uint32_t gt = *VIEW(uint32_t, GLUE_GAMETRACKER_PTR);
            if (*VIEW(int16_t, gt + 0x18104u) == 6 || *VIEW(uint32_t, gt + 0x1811Cu) != 0) {
                return;
            }
            b5_call2(c, 0x8C08C060u, *VIEW(uint32_t, 0x8C176CECu), *VIEW(uint32_t, 0x8C176CF0u));
            int32_t sprite = *VIEW(int32_t, elem);
            if (sprite < 0 || b5_call0(c, 0x8C0AFF20u) == 0) {
                return;
            }
            glue_draw_sprite(c, (uint32_t)sprite,
                             *VIEW(int16_t, 0x8C176CECu), *VIEW(int16_t, 0x8C176CF0u),
                             (int16_t)scale_x, scale_y, 0u);
            return;
        }
        if (b5_call0(c, 0x8C089640u) == 3u) {
            b5_call2(c, 0x8C08C060u, *VIEW(uint32_t, 0x8C176CE4u), *VIEW(uint32_t, 0x8C176CE8u));
            int32_t sprite = *VIEW(int32_t, elem);
            if (sprite < 0 || b5_call0(c, 0x8C0AFF20u) == 0) {
                return;
            }
            glue_draw_sprite(c, (uint32_t)sprite,
                             *VIEW(int16_t, 0x8C176CE4u), *VIEW(int16_t, 0x8C176CE8u),
                             (int16_t)scale_x, scale_y, 0u);
            return;
        }
        b5_call2(c, 0x8C08C060u, (uint32_t)(int32_t)*VIEW(int16_t, elem + 12u),
                 (uint32_t)(int32_t)*VIEW(int16_t, elem + 14u));
    } else {
        tag0 = *VIEW(uint32_t, elem + 20u);
        tag1 = *VIEW(uint32_t, elem + 24u);
        if (glue_tag_eq(tag0, tag1, GLUE_TAG_SPEEDO)) {
            if (b5_call1(c, 0x8C08C300u, (uint32_t)player) == 0) {
                return;
            }
            b5_call2(c, 0x8C08CD40u, racer_id, elem);
        } else if (glue_tag_eq(tag0, tag1, GLUE_TAG_BACKDROP)) {
            uint32_t gt = *VIEW(uint32_t, GLUE_GAMETRACKER_PTR);
            int32_t delta = (*VIEW(int32_t, gt + 0x28u) << 3) - 16;
            *EDIT(uint32_t, GLUE_DRAW_Z) = *VIEW(uint32_t, GLUE_DRAW_Z) + (uint32_t)delta;
            b5_call4(c, 0x8C0B0D60u, *VIEW(uint32_t, elem),
                     (uint32_t)(int32_t)*VIEW(int16_t, elem + 12u),
                     (uint32_t)(int32_t)*VIEW(int16_t, elem + 14u), 0u);
            gt = *VIEW(uint32_t, GLUE_GAMETRACKER_PTR);
            delta = (*VIEW(int32_t, gt + 0x28u) << 3) - 16;
            *EDIT(uint32_t, GLUE_DRAW_Z) = *VIEW(uint32_t, GLUE_DRAW_Z) - (uint32_t)delta;
            return;
        } else if (glue_tag_eq(tag0, tag1, GLUE_TAG_SEL_HEAD)) {
            b5_call1(c, 0x8C0B2120u, elem);
            return;
        } else if (glue_tag_eq(tag0, tag1, GLUE_TAG_WHEELDOT)) {
            b5_call1(c, 0x8C0B2BC0u, elem);
            return;
        } else if (glue_tag_eq(tag0, tag1, GLUE_TAG_NAME_ENT)) {
            b5_call1(c, 0x8C0B3080u, elem);
            return;
        } else if (glue_tag_eq(tag0, tag1, GLUE_TAG_LVLSELCT)) {
            b5_call0(c, 0x8C0B3EE0u);
            return;
        } else if (glue_tag_eq(tag0, tag1, GLUE_TAG_STATUS)) {
            b5_call0(c, 0x8C0B4500u);
            return;
        }
    }

    int32_t sprite_id = *VIEW(int32_t, elem);
    if (sprite_id >= 0) {
        if (b5_call0(c, 0x8C0AFF20u) == 0) {
            SPEND(13);
            return;
        }
        tag0 = *VIEW(uint32_t, elem + 20u);
        tag1 = *VIEW(uint32_t, elem + 24u);
        sprite_id = *VIEW(int32_t, elem);
        if (glue_tag_eq(tag0, tag1, GLUE_TAG_BITMAP)) {
            b5_call4(c, 0x8C0B0D60u, (uint32_t)sprite_id,
                     (uint32_t)(int32_t)*VIEW(int16_t, elem + 12u),
                     (uint32_t)(int32_t)*VIEW(int16_t, elem + 14u), 0u);
            return;
        }
        if (glue_tag_eq(tag0, tag1, GLUE_TAG_BITMAPS)) {
            b5_call4(c, 0x8C0B0D60u, (uint32_t)sprite_id,
                     (uint32_t)(int32_t)*VIEW(int16_t, elem + 12u),
                     (uint32_t)(int32_t)*VIEW(int16_t, elem + 14u), 1u);
            return;
        }
        if (glue_tag_eq(tag0, tag1, GLUE_TAG_BITMAPZ)) {
            *EDIT(uint32_t, GLUE_DRAW_Z) = *VIEW(uint32_t, GLUE_DRAW_Z) + 160u;
            b5_call4(c, 0x8C0B0D60u, (uint32_t)sprite_id,
                     (uint32_t)(int32_t)*VIEW(int16_t, elem + 12u),
                     (uint32_t)(int32_t)*VIEW(int16_t, elem + 14u), 0u);
            *EDIT(uint32_t, GLUE_DRAW_Z) = *VIEW(uint32_t, GLUE_DRAW_Z) - 160u;
            return;
        }
        glue_draw_sprite(c, (uint32_t)sprite_id,
                         *VIEW(int16_t, elem + 12u), *VIEW(int16_t, elem + 14u),
                         (int16_t)scale_x, scale_y, 0u);
        return;
    }

    tag0 = *VIEW(uint32_t, elem + 20u);
    tag1 = *VIEW(uint32_t, elem + 24u);

    if (glue_tag_eq(tag0, tag1, GLUE_TAG_POWERUP) ||
        glue_tag_eq(tag0, tag1, GLUE_TAG_POWERUP2)) {
        int32_t num_players = (int32_t)b5_call0(c, 0x8C089640u);
        if (num_players <= 2) {
            uint32_t pw = b5_call1(c, 0x8C089A80u, racer_id);
            if (pw > 6u) {
                uint32_t gt = *VIEW(uint32_t, GLUE_GAMETRACKER_PTR);
                if (*VIEW(int16_t, gt + 0x18104u) == 6) {
                    SPEND(20);
                    return;
                }
                int32_t port = (int32_t)b5_call1(c, 0x8C05FE80u, racer_id);
                gt = *VIEW(uint32_t, GLUE_GAMETRACKER_PTR);
                if (port < 0 || *VIEW(uint32_t, gt + 0x18110u) != 0) {
                    SPEND(36);
                    return;
                }
                uint32_t slot = b5_call1(c, 0x8C0ADEC0u, racer_id);
                if (b5_call1(c, 0x8C0ADF00u, slot) == 11u) {
                    SPEND(46);
                    return;
                }
                uint32_t slot2 = b5_call1(c, 0x8C0ADEC0u, (uint32_t)port);
                b5_call2(c, 0x8C0AE0A0u, slot2, 11u);
                return;
            }

            uint32_t gt = *VIEW(uint32_t, GLUE_GAMETRACKER_PTR);
            int32_t spin = (*VIEW(int16_t, gt + 0x18104u) == 6)
                               ? (int32_t)b5_call1(c, 0x8C089AC0u, racer_id)
                               : (int32_t)b5_call1(c, 0x8C089B00u, racer_id);
            if (spin != 0) {
                int32_t sum = (int32_t)pw + (spin >> 1);
                int32_t q = b5_sdiv(c, sum, 6);
                pw = (uint32_t)(sum - q * 6);
            } else {
                b5_call1(c, 0x8C089B40u, racer_id);
            }

            gt = *VIEW(uint32_t, GLUE_GAMETRACKER_PTR);
            if (*VIEW(int16_t, gt + 0x18104u) != 6) {
                int32_t port = (int32_t)b5_call1(c, 0x8C05FE80u, racer_id);
                gt = *VIEW(uint32_t, GLUE_GAMETRACKER_PTR);
                if (port >= 0 && *VIEW(uint32_t, gt + 0x18110u) == 0) {
                    uint32_t slot = b5_call1(c, 0x8C0ADEC0u, (uint32_t)port);
                    b5_call2(c, 0x8C0AE0A0u, slot, pw + 4u);
                }
            }

            uint32_t sprite = *VIEW(uint32_t, elem + (pw << 5) + 40u);
            if (*VIEW(int32_t, GLUE_MULTIPLAYER_COUNT) > 1) {
                scale_x = 0x1BE8;
                scale_y = 3092;
            }
            glue_draw_sprite(c, sprite,
                             *VIEW(int16_t, elem + 12u), *VIEW(int16_t, elem + 14u),
                             (int16_t)scale_x, scale_y, 0u);
            return;
        }

        if (num_players <= 0) {
            SPEND(11);
            return;
        }
        int32_t i = 0;
        for (;;) {
            uint32_t rid = b5_call1(c, 0x8C089700u, (uint32_t)i);
            uint32_t pw = b5_call1(c, 0x8C089A80u, rid);
            if (pw > 6u) {
                uint32_t gt = *VIEW(uint32_t, GLUE_GAMETRACKER_PTR);
                if (*VIEW(int16_t, gt + 0x18104u) != 6) {
                    int32_t port = (int32_t)b5_call1(c, 0x8C05FE80u, (uint32_t)i);
                    gt = *VIEW(uint32_t, GLUE_GAMETRACKER_PTR);
                    if (port >= 0 && *VIEW(uint32_t, gt + 0x18110u) == 0) {
                        uint32_t slot = b5_call1(c, 0x8C0ADEC0u, rid);
                        if (b5_call1(c, 0x8C0ADF00u, slot) != 11u) {
                            uint32_t slot2 = b5_call1(c, 0x8C0ADEC0u, (uint32_t)port);
                            b5_call2(c, 0x8C0AE0A0u, slot2, 11u);
                        }
                    }
                }
            } else {
                int32_t spin = (int32_t)b5_call1(c, 0x8C089B00u, rid);
                if (spin != 0) {
                    int32_t sum = (int32_t)pw + (spin >> 1);
                    int32_t q = b5_sdiv(c, sum, 6);
                    pw = (uint32_t)(sum - q * 6);
                } else {
                    b5_call1(c, 0x8C089B40u, rid);
                }
                uint32_t gt = *VIEW(uint32_t, GLUE_GAMETRACKER_PTR);
                if (*VIEW(int16_t, gt + 0x18104u) != 6) {
                    int32_t port = (int32_t)b5_call1(c, 0x8C05FE80u, (uint32_t)i);
                    gt = *VIEW(uint32_t, GLUE_GAMETRACKER_PTR);
                    if (port >= 0 && *VIEW(uint32_t, gt + 0x18110u) == 0) {
                        uint32_t slot = b5_call1(c, 0x8C0ADEC0u, (uint32_t)port);
                        b5_call2(c, 0x8C0AE0A0u, slot, pw + 4u);
                    }
                }
                uint32_t sprite = *VIEW(uint32_t, elem + (pw << 5) + 40u);
                int32_t x = *VIEW(int16_t, 0x8C176CC4u + (uint32_t)i * 8u);
                int32_t y = *VIEW(int16_t, 0x8C176CC8u + (uint32_t)i * 8u);
                int32_t sx = *VIEW(int16_t, 0x8C176CBCu);
                int32_t sy = *VIEW(int16_t, 0x8C176CC0u);
                glue_draw_sprite(c, sprite, x, y, sx, sy, 0u);
            }
            i++;
            if (i >= num_players) {
                break;
            }
            SPEND(193);
        }
        return;
    }

    if (glue_tag_eq(tag0, tag1, GLUE_TAG_POLEPOS)) {
        uint32_t gt = *VIEW(uint32_t, GLUE_GAMETRACKER_PTR);
        if ((uint16_t)(*VIEW(int16_t, gt + 0x18100u) - 10) <= 2u) {
            SPEND(28);
            return;
        }
        int32_t num_players = (int32_t)b5_call0(c, 0x8C089640u);
        if (num_players > 2) {
            uint32_t r0 = b5_call1(c, 0x8C089700u, 0u);
            b5_call4(c, 0x8C08AAC0u, r0, *VIEW(uint32_t, 0x8C176C5Cu),
                     *VIEW(uint32_t, 0x8C176C60u), (uint32_t)-2);
            uint32_t r1 = b5_call1(c, 0x8C089700u, 1u);
            b5_call4(c, 0x8C08AAC0u, r1, *VIEW(uint32_t, 0x8C176C64u),
                     *VIEW(uint32_t, 0x8C176C68u), (uint32_t)-2);
            uint32_t r2 = b5_call1(c, 0x8C089700u, 2u);
            b5_call4(c, 0x8C08AAC0u, r2, *VIEW(uint32_t, 0x8C176C6Cu),
                     *VIEW(uint32_t, 0x8C176C70u), (uint32_t)-2);
            if (num_players <= 3) {
                SPEND(72);
                return;
            }
            gt = *VIEW(uint32_t, GLUE_GAMETRACKER_PTR);
            if (*VIEW(int16_t, gt + 0x18104u) == 6) {
                SPEND(77);
                return;
            }
            uint32_t r3 = b5_call1(c, 0x8C089700u, 3u);
            b5_call4(c, 0x8C08AAC0u, r3, *VIEW(uint32_t, 0x8C176C74u),
                     *VIEW(uint32_t, 0x8C176C78u), (uint32_t)-2);
            return;
        }
        ON_STACK(4) {
            *EDIT(uint32_t, IN_FRAME(0)) = 3000u;
            b5_call4(c, 0x8C08B120u, racer_id,
                     (uint32_t)(int32_t)*VIEW(int16_t, elem + 12u),
                     (uint32_t)(int32_t)*VIEW(int16_t, elem + 14u), 1u);
        }
        return;
    }

    if (glue_tag_eq(tag0, tag1, GLUE_TAG_POLEPOS2)) {
        uint32_t gt = *VIEW(uint32_t, GLUE_GAMETRACKER_PTR);
        if ((uint16_t)(*VIEW(int16_t, gt + 0x18100u) - 10) <= 2u) {
            SPEND(21);
            return;
        }
        if ((int32_t)b5_call0(c, 0x8C089640u) > 2) {
            SPEND(26);
            return;
        }
        ON_STACK(4) {
            *EDIT(uint32_t, IN_FRAME(0)) = 3000u;
            b5_call4(c, 0x8C08B120u, racer_id,
                     (uint32_t)(int32_t)*VIEW(int16_t, elem + 12u),
                     (uint32_t)(int32_t)*VIEW(int16_t, elem + 14u), 1u);
        }
        return;
    }

    if (glue_tag_eq(tag0, tag1, GLUE_TAG_LAPTIME)) {
        uint32_t gt = *VIEW(uint32_t, GLUE_GAMETRACKER_PTR);
        if (*VIEW(int16_t, gt + 0x18108u) == 1) {
            SPEND(29);
            return;
        }
        if ((uint16_t)(*VIEW(int16_t, gt + 0x18100u) - 10) > 2u) {
            if (b5_call0(c, 0x8C089640u) != 1u) {
                SPEND(41);
                return;
            }
        }
        b5_call3(c, 0x8C08B8C0u, racer_id,
                 (uint32_t)(int32_t)*VIEW(int16_t, elem + 12u),
                 (uint32_t)(int32_t)*VIEW(int16_t, elem + 14u));
        return;
    }

    if (glue_tag_eq(tag0, tag1, GLUE_TAG_COINICON)) {
        uint32_t gt = *VIEW(uint32_t, GLUE_GAMETRACKER_PTR);
        if ((uint16_t)(*VIEW(int16_t, gt + 0x18100u) - 10) <= 2u) {
            SPEND(67);
            return;
        }
        int32_t num_players = (int32_t)b5_call0(c, 0x8C089640u);
        if (num_players <= 2) {
            int32_t frame = *VIEW(int32_t, elem + 28u);
            int32_t mod20 = frame % 20;
            int32_t x = *VIEW(int16_t, elem + 12u);
            int32_t y = *VIEW(int16_t, elem + 14u);
            if (mod20 > 9) {
                glue_draw_coin_icon(c, 9, frame, x, y, 3072, 3072, 0, 0);
            } else {
                glue_draw_coin_icon(c, 9, frame, x, y, -3072, 3072, 1, 0);
            }
            if (*VIEW(int32_t, GLUE_GAME_MODE) == 1 && b5_call0(c, 0x8C08CDE0u) == 0) {
                x = *VIEW(int16_t, elem + 12u);
                y = *VIEW(int16_t, elem + 14u) + 25;
                glue_draw_coin_icon(c, 17, 0, x, y, 4096, 4096, 1, 2);
            }
        } else {
            gt = *VIEW(uint32_t, GLUE_GAMETRACKER_PTR);
            if (*VIEW(int16_t, gt + 0x18108u) != 1 && *VIEW(int16_t, gt + 0x18104u) != 6) {
                int32_t frame = *VIEW(int32_t, elem + 28u);
                int32_t mod20 = frame % 20;
                int32_t sx = (mod20 > 9) ? 2048 : -2048;
                int32_t flip = (mod20 > 9) ? 0 : 1;
                glue_draw_coin_icon(c, 9, frame,
                                    *VIEW(int32_t, 0x8C176C7Cu), *VIEW(int32_t, 0x8C176C80u),
                                    sx, 2048, flip, 0);
                glue_draw_coin_icon(c, 9, *VIEW(int32_t, elem + 28u),
                                    *VIEW(int32_t, 0x8C176C84u), *VIEW(int32_t, 0x8C176C88u),
                                    sx, 2048, flip, 0);
                if (num_players > 3) {
                    gt = *VIEW(uint32_t, GLUE_GAMETRACKER_PTR);
                    if (*VIEW(int16_t, gt + 0x18104u) != 6) {
                        glue_draw_coin_icon(c, 9, *VIEW(int32_t, elem + 28u),
                                            *VIEW(int32_t, 0x8C176C8Cu), *VIEW(int32_t, 0x8C176C90u),
                                            sx, 2048, flip, 0);
                    }
                    glue_draw_coin_icon(c, 9, *VIEW(int32_t, elem + 28u),
                                        *VIEW(int32_t, 0x8C176C94u), *VIEW(int32_t, 0x8C176C98u),
                                        sx, 2048, flip, 0);
                } else {
                    glue_draw_coin_icon(c, 9, *VIEW(int32_t, elem + 28u),
                                        *VIEW(int32_t, 0x8C176C8Cu), *VIEW(int32_t, 0x8C176C90u),
                                        sx, 2048, flip, 0);
                }
            }
        }
        *EDIT(int32_t, elem + 28u) = *VIEW(int32_t, elem + 28u) + 1;
        return;
    }

    if (glue_tag_eq(tag0, tag1, GLUE_TAG_COINSUM) ||
        glue_tag_eq(tag0, tag1, GLUE_TAG_COINSUM2)) {
        int32_t num_players = (int32_t)b5_call0(c, 0x8C089640u);
        if (num_players <= 2) {
            b5_call3(c, 0x8C08BB60u, racer_id,
                     (uint32_t)(int32_t)*VIEW(int16_t, elem + 12u),
                     (uint32_t)(int32_t)*VIEW(int16_t, elem + 14u));
            return;
        }
        uint32_t gt = *VIEW(uint32_t, GLUE_GAMETRACKER_PTR);
        if (*VIEW(int16_t, gt + 0x18108u) == 1) {
            SPEND(25);
            return;
        }
        uint32_t r0 = b5_call1(c, 0x8C089700u, 0u);
        b5_call4(c, 0x8C08BAC0u, r0, *VIEW(uint32_t, 0x8C176C9Cu),
                 *VIEW(uint32_t, 0x8C176CA0u), (uint32_t)-2);
        uint32_t r1 = b5_call1(c, 0x8C089700u, 1u);
        b5_call4(c, 0x8C08BAC0u, r1, *VIEW(uint32_t, 0x8C176CA4u),
                 *VIEW(uint32_t, 0x8C176CA8u), (uint32_t)-2);
        if (num_players > 3) {
            gt = *VIEW(uint32_t, GLUE_GAMETRACKER_PTR);
            if (*VIEW(int16_t, gt + 0x18104u) != 6) {
                uint32_t r2 = b5_call1(c, 0x8C089700u, 2u);
                b5_call4(c, 0x8C08BAC0u, r2, *VIEW(uint32_t, 0x8C176CACu),
                         *VIEW(uint32_t, 0x8C176CB0u), (uint32_t)-2);
            }
            uint32_t r3 = b5_call1(c, 0x8C089700u, 3u);
            b5_call4(c, 0x8C08BAC0u, r3, *VIEW(uint32_t, 0x8C176CB4u),
                     *VIEW(uint32_t, 0x8C176CB8u), (uint32_t)-2);
            return;
        }
        uint32_t r2 = b5_call1(c, 0x8C089700u, 2u);
        b5_call4(c, 0x8C08BAC0u, r2, *VIEW(uint32_t, 0x8C176CACu),
                 *VIEW(uint32_t, 0x8C176CB0u), (uint32_t)-2);
        return;
    }

    if (glue_tag_eq(tag0, tag1, GLUE_TAG_PLC_HEAD)) {
        uint32_t gt = *VIEW(uint32_t, GLUE_GAMETRACKER_PTR);
        if ((uint16_t)(*VIEW(int16_t, gt + 0x18100u) - 10) > 2u) {
            if (b5_call0(c, 0x8C089640u) != 1u) {
                return;
            }
        }
        if (*VIEW(int32_t, GLUE_GAME_MODE) == 3) {
            gt = *VIEW(uint32_t, GLUE_GAMETRACKER_PTR);
            if ((uint16_t)(*VIEW(int16_t, gt + 0x18100u) - 10) > 2u) {
                return;
            }
        }
        if (b5_call0(c, 0x8C08CDE0u) == 0) {
            b5_call1(c, 0x8C08C3A0u, elem);
        }
    }
}
