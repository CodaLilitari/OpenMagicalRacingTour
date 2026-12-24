/* Racer AI, spline navigation, and starting-grid logic (0x8C0A00C0..0x8C0A59E0).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "b5_common.h"

#define AI_GAMETRACKER_PTR      0x8C12380Cu
#define AI_DIFFICULTY           0x8C13D1A8u
#define AI_BIRTH_PICKUP_OBJ     0x8C13D2D8u
#define AI_BIRTH_COIN_OBJ       0x8C13D318u
#define AI_BIRTH_HAZARD_OBJ     0x8C13D338u
#define AI_DEBUG_FLAGS          0x8C13E5ECu
#define AI_STEER_DIV            0x8C13E5F0u
#define AI_SLOWDOWN_STEP        0x8C13E5F4u
#define AI_STEER_INTERVAL       0x8C13E5F8u
#define AI_PATH_COUNT           0x8C13E5FCu
#define AI_DEFAULT_PARAMS       0x8C13E600u
#define AI_SKILL_WEIGHTS        0x8C13E630u
#define AI_RACE_STARTED         0x8C13E6C0u
#define AI_GRID_SPACING         0x8C13E6C4u
#define AI_BTN_ACCEL            0x8C13E77Cu
#define AI_BTN_BRAKE            0x8C13E780u
#define AI_BTN_FIRE             0x8C13E78Cu
#define AI_BTN_HOP              0x8C13E790u
#define AI_BTN_CAM              0x8C13E794u
#define AI_BTN_HONK             0x8C13E798u
#define AI_BTN_LOOKBACK         0x8C13E7A0u
#define AI_PATHS_BASE           0x8C196AE4u
#define AI_PAD_OUT              0x8C1980E4u
#define AI_SIN_TABLE            0x8C1A8D50u
#define AI_STATE_BASE           0x8C1CFBFCu

#define AI_STATE_STRIDE         332u
#define AI_PATH_STRIDE          352u

static inline uint32_t ai_state_ptr(int32_t racer_id) {
    return AI_STATE_BASE + (uint32_t)(racer_id * (int32_t)AI_STATE_STRIDE);
}

static inline uint32_t ai_path_ptr(int32_t path_idx) {
    return AI_PATHS_BASE + (uint32_t)(path_idx * (int32_t)AI_PATH_STRIDE);
}

static inline int32_t ai_div2_trunc(int32_t v) {
    return (v + (v < 0 ? 1 : 0)) >> 1;
}

static inline int32_t ai_div4_trunc(int32_t v) {
    return (v + (v < 0 ? 3 : 0)) >> 2;
}

static inline int32_t ai_div8_trunc(int32_t v) {
    return (v + (v < 0 ? 7 : 0)) >> 3;
}

static inline int32_t ai_div16_trunc(int32_t v) {
    return (v + (v < 0 ? 15 : 0)) >> 4;
}

static inline int32_t ai_div32_trunc(int32_t v) {
    return (v + (v < 0 ? 31 : 0)) >> 5;
}

static inline int32_t ai_div128_trunc(int32_t v) {
    return (v + (v < 0 ? 127 : 0)) >> 7;
}

static inline int32_t ai_div4096_trunc(int32_t v) {
    return (v + (v < 0 ? 4095 : 0)) >> 12;
}

static inline int32_t ai_sin4096(int32_t angle) {
    int neg = 0;
    int32_t a = angle;
    if (a < 0) {
        neg = 1;
        a = -a;
    }
    if (a > 4095) {
        int32_t t = a;
        if (t < 0) {
            t += 4095;
        }
        a = a - (t & ~4095);
    }
    int32_t v;
    if (a <= 2047) {
        int32_t idx = (a <= 1023) ? a : (2048 - a);
        v = *VIEW(int16_t, AI_SIN_TABLE + (uint32_t)(idx << 1));
    } else {
        int32_t idx = (a - 2048 <= 1023) ? (a - 2048) : (4096 - a);
        v = -*VIEW(int16_t, AI_SIN_TABLE + (uint32_t)(idx << 1));
    }
    return neg ? -v : v;
}

static inline void ai_fast_norm_vec3(kr_ctx *c, int16_t *px, int16_t *py, int16_t *pz) {
    int16_t vx = *px;
    int16_t vy = *py;
    int16_t vz = *pz;
    int16_t a = (int16_t)((vx < 0) ? -vx : vx);
    int16_t b = (int16_t)((vy < 0) ? -vy : vy);
    int16_t d = (int16_t)((vz < 0) ? -vz : vz);

    if (a > b) {
        int16_t t = a;
        a = b;
        b = t;
    }
    if (b > d) {
        int16_t t = b;
        b = d;
        d = t;
    }
    if (a > b) {
        int16_t t = a;
        a = b;
        b = t;
    }

    int32_t sum = (int32_t)d * 30 + (int32_t)b * 12 + (int32_t)a * 9;
    int32_t len = ai_div8_trunc(sum);
    if (len != 0) {
        *px = (int16_t)b5_sdiv(c, (int32_t)vx << 14, len);
        *py = (int16_t)b5_sdiv(c, (int32_t)vy << 14, len);
        *pz = (int16_t)b5_sdiv(c, (int32_t)vz << 14, len);
    }
}

/* 8C0A00C0: start the race and stamp every racer's lap-start time. */
PORT(8c0a00c0) {
    ENTER(0x8C0A00C0u);
    if (*VIEW(uint32_t, AI_RACE_STARTED) == 0) {
        uint32_t gt = *VIEW(uint32_t, AI_GAMETRACKER_PTR);
        *EDIT(uint32_t, gt + 0x17DCCu) = 0;
        b5_call0(c, 0x8C089560u);
        int32_t i = 0;
        for (;;) {
            uint32_t racer = b5_call1(c, 0x8C0ADCC0u, (uint32_t)i);
            if (racer != 0) {
                gt = *VIEW(uint32_t, AI_GAMETRACKER_PTR);
                *EDIT(uint32_t, racer + 0xE8u) = *VIEW(uint32_t, gt + 0x17DCCu);
            }
            i++;
            if (i > 7) {
                break;
            }
            SPEND(13);
        }
    }
    *EDIT(uint32_t, AI_RACE_STARTED) = 1u;
}

/* 8C0A0140: return whether the race has started. */
PORT(8c0a0140) {
    ENTER(0x8C0A0140u);
    c->r[0] = *VIEW(uint32_t, AI_RACE_STARTED);
}

/* 8C0A0160: initialize per-racer AI state and personality. */
PORT(8c0a0160) {
    ENTER(0x8C0A0160u);
    uint32_t racer = c->r[4];
    uint32_t inst = c->r[5];
    uint32_t ai = ai_state_ptr(*VIEW(int32_t, racer));

    b5_memset(c, ai, 0u, AI_STATE_STRIDE);
    *EDIT(uint32_t, ai + 0x2Cu) = *VIEW(uint32_t, AI_DEFAULT_PARAMS);
    *EDIT(uint32_t, ai + 0x30u) = *VIEW(uint32_t, AI_DEFAULT_PARAMS + 4u);
    *EDIT(uint32_t, ai + 0x34u) = *VIEW(uint32_t, AI_DEFAULT_PARAMS + 8u);
    *EDIT(int32_t, ai) = -1;

    uint32_t gt = *VIEW(uint32_t, AI_GAMETRACKER_PTR);
    *EDIT(uint32_t, ai + 0x24u) = *VIEW(uint32_t, gt + 0x17DC4u) + 30u;

    b5_call2(c, 0x8C0A3160u, racer, *VIEW(uint32_t, AI_DIFFICULTY));
    *EDIT(uint32_t, racer + 0xC0u) = 0;
    *EDIT(uint32_t, racer + 0xD4u) = 0;
    *EDIT(uint32_t, racer + 0xD8u) = 0;
    *EDIT(int32_t, racer + 0xC4u) = -1;

    b5_call2(c, 0x8C09CBC0u, *VIEW(uint32_t, racer), 0u);
    b5_call2(c, 0x8C0A0AC0u, racer, inst);

    gt = *VIEW(uint32_t, AI_GAMETRACKER_PTR);
    uint32_t lvl = (uint16_t)*VIEW(int16_t, gt + 0x18100u);
    if (b5_call1(c, 0x8C08CE00u, lvl) == 1u) {
        *EDIT(int32_t, racer + 0xA8u) = *VIEW(int32_t, racer + 0xA8u) + 16;
    }
}

/* 8C0A0240: update AI / player pad input for one racer and return pad struct pointer. */
PORT(8c0a0240) {
    ENTER(0x8C0A0240u);
    FRAME(4);
    uint32_t buttons_addr = IN_FRAME(0);
    *EDIT(uint32_t, buttons_addr) = 0;

    uint32_t racer = c->r[4];
    uint32_t inst = c->r[5];
    if (racer == 0 || inst == 0) {
        b5_call0(c, B5_GAMEPAD_CLEAR);
    }

    int32_t racer_id = *VIEW(int32_t, racer);
    uint32_t ai = ai_state_ptr(racer_id);
    b5_call2(c, 0x8C0A0AC0u, racer, inst);

    *EDIT(uint32_t, AI_PAD_OUT + 0u) = 0;
    *EDIT(uint32_t, AI_PAD_OUT + 4u) = 0;
    *EDIT(uint32_t, AI_PAD_OUT + 8u) = 0;
    *EDIT(uint32_t, AI_PAD_OUT + 12u) = 0;
    *EDIT(uint32_t, AI_PAD_OUT + 16u) = 0;

    uint32_t gt = *VIEW(uint32_t, AI_GAMETRACKER_PTR);
    if (*VIEW(uint32_t, gt + 0x17DC4u) >= *VIEW(uint32_t, ai + 0x24u)) {
        *EDIT(uint32_t, ai + 0x28u) = 0;
        *EDIT(uint32_t, ai + 0x24u) = *VIEW(uint32_t, gt + 0x17DC4u) + 30u;
    }

    if (*VIEW(uint32_t, gt + 0x18110u) != 0 &&
        *VIEW(int32_t, racer + 4u) >= 0 &&
        *VIEW(uint32_t, AI_RACE_STARTED) != 0 &&
        *VIEW(int32_t, ai) == 5) {
        b5_call3(c, 0x8C0A0F80u, racer, inst, 2u);
    }

    if (*VIEW(uint32_t, AI_RACE_STARTED) == 0) {
        int32_t pad_idx = *VIEW(int32_t, racer + 4u);
        if (pad_idx >= 0) {
            gt = *VIEW(uint32_t, AI_GAMETRACKER_PTR);
            uint32_t held = *VIEW(uint32_t, gt + (uint32_t)(pad_idx * 20) + 0x17DE0u) &
                            *VIEW(uint32_t, AI_BTN_ACCEL);
            if (held != 0) {
                *EDIT(int32_t, ai + 0x134u) = *VIEW(int32_t, ai + 0x134u) + 1;
            } else {
                *EDIT(int32_t, ai + 0x134u) = 0;
            }
        }
    }

    if (*VIEW(int32_t, ai) == 1) {
        *EDIT(int32_t, ai + 8u) = *VIEW(int32_t, racer + 0x68u);
    }

    int32_t state = *VIEW(int32_t, ai);
    uint32_t pad = AI_PAD_OUT;
    if (state == 2) {
        b5_call3(c, 0x8C0A1600u, racer, inst, buttons_addr);
    } else if (state == 3) {
        b5_call2(c, 0x8C0A1E00u, racer, inst);
    } else if (state == 4) {
        b5_call3(c, 0x8C0A3780u, racer, inst, buttons_addr);
    } else if (state == 5) {
        int32_t pad_idx = *VIEW(int32_t, racer + 4u);
        gt = *VIEW(uint32_t, AI_GAMETRACKER_PTR);
        pad = gt + (uint32_t)(pad_idx * 20) + 0x17DE0u;
        if (*VIEW(int8_t, gt + (uint32_t)pad_idx + 0x17DDCu) != 0) {
            uint32_t pressed = *VIEW(uint32_t, pad + 4u);
            if ((pressed & 1u) != 0) {
                *EDIT(uint32_t, pad + 4u) = pressed | 1024u;
            }
        }
        if (*VIEW(int32_t, ai + 12u) <= 0) {
            SPEND(75);
        } else {
            b5_call3(c, 0x8C0A1600u, racer, inst, buttons_addr);
            int32_t blend = *VIEW(int32_t, ai + 12u);
            int32_t sx = blend * *VIEW(int16_t, ai + 0x148u) +
                         (0x1000 - blend) * *VIEW(int32_t, pad + 12u);
            *EDIT(int32_t, pad + 12u) = ai_div4096_trunc(sx);
            int32_t sy = blend * *VIEW(int16_t, ai + 0x14Au) +
                         (0x1000 - blend) * *VIEW(int32_t, pad + 16u);
            *EDIT(int32_t, pad + 16u) = ai_div4096_trunc(sy);
        }
    } else if (state == 6) {
        *EDIT(int32_t, ai + 0x12Cu) = 0;
        *EDIT(int32_t, racer + 0x70u) = 0;
        *EDIT(int32_t, racer + 0x18u) = 0;
        *EDIT(int32_t, racer + 0x14u) = 0;
        *EDIT(int32_t, racer + 0x1Cu) = *VIEW(int32_t, racer + 0x1Cu) + 0x2800;
        if (*VIEW(uint32_t, ai + 16u) == 0) {
            if (*VIEW(int32_t, ai + 4u) > 16) {
                int16_t step = (*VIEW(int16_t, racer + 0x82u) > 3) ? 456 : 128;
                int16_t yaw = (int16_t)((*VIEW(int16_t, racer + 0x30u) + step) & 4095);
                *EDIT(int16_t, racer + 0x30u) = yaw;
            } else {
                int32_t target = *VIEW(int32_t, ai + 0x134u);
                int16_t cur = *VIEW(int16_t, racer + 0x30u);
                if (target < cur) {
                    target += 0x1000;
                    *EDIT(int32_t, ai + 0x134u) = target;
                }
                int32_t avg = cur + target + 1;
                *EDIT(int16_t, racer + 0x30u) = (int16_t)ai_div2_trunc(avg);
            }
        }
        int32_t pad_idx = *VIEW(int32_t, racer + 4u);
        if (pad_idx >= 0) {
            gt = *VIEW(uint32_t, AI_GAMETRACKER_PTR);
            uint32_t lookback = *VIEW(uint32_t, AI_BTN_LOOKBACK);
            if ((*VIEW(uint32_t, gt + (uint32_t)(pad_idx * 20) + 0x17DE0u) & lookback) != 0) {
                *EDIT(uint32_t, buttons_addr) = *VIEW(uint32_t, buttons_addr) | lookback;
            }
        }
        int32_t cam = *VIEW(int32_t, racer + 12u);
        if (cam >= 0) {
            b5_call2(c, 0x8C0A7EE0u, (uint32_t)cam, 23u);
        }
    }

    b5_call2(c, 0x8C0A3F00u, racer, inst);
    gt = *VIEW(uint32_t, AI_GAMETRACKER_PTR);
    if (*VIEW(int32_t, racer + 4u) < 0 || *VIEW(uint32_t, gt + 0x18110u) != 0) {
        b5_call3(c, 0x8C0A3F60u, racer, inst, buttons_addr);
    }

    int32_t wobble = *VIEW(int32_t, ai + 0x12Cu);
    if (wobble > 0) {
        int32_t angle = *VIEW(int32_t, ai + 0x130u);
        int32_t sv = ai_sin4096(angle);
        int32_t steer = ai_div32_trunc(sv) + *VIEW(int32_t, pad + 12u);
        *EDIT(int32_t, pad + 12u) = steer;
        *EDIT(int32_t, ai + 0x130u) = angle + 128;

        int32_t dx = ai_div32_trunc(*VIEW(int16_t, racer + 0x54u) * steer) +
                     (*VIEW(int16_t, racer + 0x4Cu) << 2);
        *EDIT(int32_t, racer + 0x14u) = *VIEW(int32_t, racer + 0x14u) + dx;

        int32_t dy = ai_div32_trunc(*VIEW(int16_t, racer + 0x56u) * steer) +
                     (*VIEW(int16_t, racer + 0x4Eu) << 2);
        *EDIT(int32_t, racer + 0x18u) = *VIEW(int32_t, racer + 0x18u) + dy;

        int32_t dz = ai_div32_trunc(*VIEW(int16_t, racer + 0x58u) * steer) +
                     (*VIEW(int16_t, racer + 0x50u) << 2);
        *EDIT(int32_t, racer + 0x1Cu) = *VIEW(int32_t, racer + 0x1Cu) + dz;
    } else if (wobble < 0) {
        *EDIT(int32_t, ai + 0x12Cu) = 0;
    }

    uint32_t rider = *VIEW(uint32_t, racer + 0x15Cu);
    if (rider != 0 && *VIEW(int32_t, ai + 0x12Cu) != 0) {
        *EDIT(int16_t, rider + 0x6Eu) = 0;
        int32_t rnd = (int32_t)b5_call0(c, 0x8C084FA0u);
        rider = *VIEW(uint32_t, racer + 0x15Cu);
        *EDIT(int16_t, rider + 0x5Eu) = (int16_t)(rnd % 3);
        uint32_t rider_rot = *VIEW(uint32_t, rider + 0xA4u);
        *EDIT(int16_t, rider_rot + 0u) = *VIEW(int16_t, racer + 0x2Cu);
        *EDIT(int16_t, rider_rot + 2u) = *VIEW(int16_t, racer + 0x2Eu);
        *EDIT(int16_t, rider_rot + 4u) = *VIEW(int16_t, racer + 0x30u);
    }

    int32_t target_spd = *VIEW(int32_t, ai + 8u);
    if (target_spd != 0 && *VIEW(int32_t, ai) != 4) {
        int32_t cur_spd = *VIEW(int32_t, racer + 0x64u);
        if (cur_spd <= target_spd ||
            (*VIEW(int16_t, racer + 0x9Cu) == 0 && *VIEW(int16_t, racer + 0x9Eu) != 0) ||
            *VIEW(int16_t, racer + 0x80u) != 0) {
            *EDIT(uint32_t, buttons_addr) =
                *VIEW(uint32_t, buttons_addr) | *VIEW(uint32_t, AI_BTN_ACCEL);
        } else if (cur_spd - 60 > target_spd) {
            *EDIT(uint32_t, buttons_addr) =
                *VIEW(uint32_t, buttons_addr) | *VIEW(uint32_t, AI_BTN_BRAKE);
        } else if (cur_spd - 40 < target_spd) {
            *EDIT(uint32_t, buttons_addr) = *VIEW(uint32_t, buttons_addr) |
                                            *VIEW(uint32_t, AI_BTN_ACCEL) |
                                            *VIEW(uint32_t, AI_BTN_BRAKE);
        }
    }

    if (*VIEW(int32_t, ai) == 3) {
        if (b5_call1(c, 0x8C089AC0u, *VIEW(uint32_t, racer)) == 0 &&
            (*VIEW(uint32_t, buttons_addr) & *VIEW(uint32_t, AI_BTN_FIRE)) != 0) {
            uint32_t inv = *VIEW(uint32_t, racer + 0x100u);
            if (*VIEW(uint32_t, inv + 8u) != 0) {
                b5_call2(c, 0x8C06EBA0u, inv, 0u);
                uint32_t item = *VIEW(uint32_t, inv + 8u);
                if (*VIEW(int16_t, item + 0x1Au) <= 0) {
                    b5_call2(c, 0x8C06EE60u, inv, item);
                    b5_call2(c, 0x8C0899E0u, *VIEW(uint32_t, racer), (uint32_t)-1);
                    b5_call1(c, 0x8C089BA0u, *VIEW(uint32_t, racer));
                }
            }
        }
        c->r[0] = 0;
        return;
    }

    if (pad == AI_PAD_OUT) {
        b5_call2(c, 0x8C0A59E0u, *VIEW(uint32_t, buttons_addr), pad);
    }

    if (*VIEW(uint32_t, ai + 0x10u) != 0 || *VIEW(int32_t, ai + 0x12Cu) != 0) {
        uint32_t p = *VIEW(uint32_t, pad + 4u);
        p &= ~*VIEW(uint32_t, AI_BTN_BRAKE);
        p &= ~*VIEW(uint32_t, AI_BTN_CAM);
        p &= ~*VIEW(uint32_t, AI_BTN_HONK);
        p &= ~*VIEW(uint32_t, AI_BTN_HOP);
        p &= ~*VIEW(uint32_t, AI_BTN_FIRE);
        *EDIT(uint32_t, pad + 4u) = p;
    }

    if (b5_call0(c, 0x8C08CE40u) != 0) {
        uint32_t p = *VIEW(uint32_t, pad + 4u);
        p &= ~*VIEW(uint32_t, AI_BTN_CAM);
        p &= ~*VIEW(uint32_t, AI_BTN_BRAKE);
        p &= ~*VIEW(uint32_t, AI_BTN_HONK);
        p &= ~*VIEW(uint32_t, AI_BTN_HOP);
        p &= ~*VIEW(uint32_t, AI_BTN_FIRE);
        *EDIT(uint32_t, pad + 16u) = 0;
        *EDIT(uint32_t, pad + 4u) = p;
        gt = *VIEW(uint32_t, AI_GAMETRACKER_PTR);
        if ((uint16_t)(*VIEW(int16_t, gt + 0x18100u) - 10) <= 2u &&
            *VIEW(int16_t, racer + 0x82u) <= 3) {
            *EDIT(uint32_t, racer + 0x6Cu) = 0;
        }
    }

    c->r[0] = pad;
}

/* 8C0A0AC0: evaluate racer AI state transitions (preserves macl for 8C0A0240). */
PORT(8c0a0ac0) {
    ENTER(0x8C0A0AC0u);
    FRAME(20);
    uint32_t racer = c->r[4];
    uint32_t inst = c->r[5];
    if (racer == 0 || inst == 0) {
        b5_call0(c, B5_GAMEPAD_CLEAR);
    }

    uint32_t key_addr = IN_FRAME(8);
    uint32_t min_dist_addr = IN_FRAME(12);
    uint32_t max_dist_addr = IN_FRAME(16);

    int32_t next_state = -1;
    uint32_t ai = ai_state_ptr(*VIEW(int32_t, racer));
    int32_t state = *VIEW(int32_t, ai);

    if (state == -1) {
        next_state = 0;
    } else if (state == 0) {
        *EDIT(int32_t, racer + 0x14u) = 0;
        *EDIT(int32_t, racer + 0x18u) = 0;
        *EDIT(int32_t, racer + 0x1Cu) = 0;
        *EDIT(int16_t, racer + 0x82u) = 0;
        if (*VIEW(uint32_t, AI_RACE_STARTED) != 0) {
            int32_t delay = *VIEW(int32_t, ai + 0x138u);
            *EDIT(int32_t, ai + 0x138u) = delay - 1;
            if (delay <= 0) {
                *EDIT(int32_t, ai + 4u) = 128;
                next_state = 1;
                int32_t boost = *VIEW(int32_t, ai + 0x134u);
                if (boost != 0) {
                    *EDIT(int16_t, racer + 0x9Cu) = 1;
                    int16_t boost2 = (int16_t)(boost + boost);
                    *EDIT(int16_t, racer + 0x9Eu) = boost2;
                    *EDIT(int32_t, racer + 0x14u) = (int32_t)boost2 * (int32_t)*VIEW(int16_t, racer + 0x4Cu);
                    *EDIT(int32_t, racer + 0x18u) = (int32_t)boost2 * (int32_t)*VIEW(int16_t, racer + 0x4Eu);
                    *EDIT(int32_t, racer + 0x1Cu) = (int32_t)boost2 * (int32_t)*VIEW(int16_t, racer + 0x50u);
                }
                if (*VIEW(int32_t, racer + 4u) >= 0) {
                    int32_t rnd = (int32_t)b5_call0(c, 0x8C084FA0u);
                    int32_t mod64 = rnd - ((rnd < 0 ? (rnd + 63) : rnd) & ~63);
                    *EDIT(int16_t, racer + 0xB8u) = (int16_t)(mod64 - 32);
                }
            }
        }
    } else if (state == 1) {
        int32_t rem = *VIEW(int32_t, ai + 4u) - 1;
        *EDIT(int32_t, ai + 4u) = rem;
        if (rem == -1) {
            *EDIT(int16_t, racer + 0xB8u) = 0;
            next_state = 2;
            if (*VIEW(int32_t, racer + 4u) < 0) {
                SPEND(22);
            } else {
                uint32_t gt = *VIEW(uint32_t, AI_GAMETRACKER_PTR);
                if (*VIEW(uint32_t, gt + 0x18110u) == 0) {
                    next_state = 5;
                }
            }
        } else {
            *EDIT(int32_t, racer + 0x78u) = 0;
        }
    } else if (state == 6) {
        int32_t rem = *VIEW(int32_t, ai + 4u) - 1;
        *EDIT(int32_t, ai + 4u) = rem;
        if (rem != -1) {
            SPEND(20);
        } else {
            uint32_t obj = *VIEW(uint32_t, ai + 0x10u);
            if (obj == 0) {
                *EDIT(int16_t, racer + 0x30u) = 0;
            } else {
                *EDIT(int16_t, obj + 0x6Cu) = 0x1000;
            }
            if (b5_call0(c, 0x8C08CE40u) == 0 &&
                *VIEW(uint32_t, *VIEW(uint32_t, AI_GAMETRACKER_PTR) + 0x18110u) == 0) {
                next_state = (*VIEW(int32_t, racer + 4u) >= 0) ? 5 : 2;
            } else {
                next_state = 2;
            }
            int32_t cam = *VIEW(int32_t, racer + 12u);
            if (cam < 0) {
                SPEND(81);
            } else if (*VIEW(int32_t, ai + 0x138u) != 0) {
                SPEND(85);
            } else {
                b5_call1(c, 0x8C0A7760u, (uint32_t)cam);
            }
        }
    } else if (state == 8) {
        *EDIT(int32_t, ai + 0x12Cu) = 0;
        int16_t yaw = (int16_t)(*VIEW(int16_t, racer + 0x30u) + 256);
        *EDIT(int16_t, racer + 0x30u) = yaw;
        if (yaw <= 0x2FFF) {
            SPEND(20);
        } else {
            *EDIT(int16_t, racer + 0x30u) = 0;
            if (b5_call0(c, 0x8C08CE40u) == 0 &&
                *VIEW(uint32_t, *VIEW(uint32_t, AI_GAMETRACKER_PTR) + 0x18110u) == 0) {
                next_state = (*VIEW(int32_t, racer + 4u) >= 0) ? 5 : 2;
            } else {
                next_state = 2;
            }
        }
    } else if (state == 2) {
        b5_call3(c, 0x8C0A7940u, inst + 88u, min_dist_addr, max_dist_addr);
        int32_t min_d = *VIEW(int32_t, min_dist_addr);
        int far = (((*VIEW(uint32_t, inst + 0x10u) & 512u) == 0) && min_d > 0x1000000) ||
                  (min_d > 0x11000000);
        if (far) {
            int16_t cnt = (int16_t)(*VIEW(int16_t, ai + 0x140u) + 1);
            *EDIT(int16_t, ai + 0x140u) = cnt;
            if (cnt != 8) {
                SPEND(67);
            } else {
                next_state = 3;
            }
        } else {
            *EDIT(int16_t, ai + 0x140u) = 0;
        }
    } else if (state == 3) {
        b5_call3(c, 0x8C0A7940u, inst + 88u, min_dist_addr, max_dist_addr);
        int32_t min_d = *VIEW(int32_t, min_dist_addr);
        int close = (((*VIEW(uint32_t, inst + 0x10u) & 512u) != 0) && min_d <= 0xFFFFFFF) ||
                    (min_d <= 0xFFFFFF);
        if (close) {
            uint32_t spline = b5_call1(c, 0x8C0A52E0u, *VIEW(uint32_t, racer + 0xC0u));
            *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) & ~2048u;
            *EDIT(int16_t, ai + 0x140u) = 0;
            *EDIT(int16_t, ai + 0x148u) = 0;
            *EDIT(int16_t, ai + 0x14Au) = 0;
            next_state = 2;
            uint32_t pos = b5_call1(c, 0x8C0A5100u, racer);
            *EDIT(int16_t, inst + 0x58u) = *VIEW(int16_t, pos + 0u);
            *EDIT(int16_t, inst + 0x5Au) = *VIEW(int16_t, pos + 2u);
            *EDIT(int16_t, inst + 0x5Cu) = *VIEW(int16_t, pos + 4u);
            uint32_t tracker = b5_call1(c, 0x8C0A5080u, racer);
            *EDIT(uint32_t, IN_FRAME(0)) = racer;
            *EDIT(uint32_t, IN_FRAME(4)) = 0x8C0A3FE0u;
            uint32_t next_sp = b5_call4(c, 0x8C0A4A00u, spline, tracker, 16u, key_addr);
            b5_call3(c, 0x8C09EE60u, next_sp, key_addr, ai + 308u);
            *EDIT(int32_t, racer + 0x14u) =
                ((int32_t)*VIEW(int16_t, ai + 0x134u) - (int32_t)*VIEW(int16_t, pos + 0u)) << 12;
            *EDIT(int32_t, racer + 0x18u) =
                ((int32_t)*VIEW(int16_t, ai + 0x136u) - (int32_t)*VIEW(int16_t, pos + 2u)) << 12;
            *EDIT(int32_t, racer + 0x1Cu) = 0;
            b5_call2(c, 0x8C0A3D80u, racer, inst);
        } else {
            *EDIT(int32_t, ai + 0x134u) = 0;
        }
    } else if (state == 4) {
        int32_t rem = *VIEW(int32_t, ai + 4u) - 1;
        *EDIT(int32_t, ai + 4u) = rem;
        if (rem == -1) {
            *EDIT(int32_t, racer + 0x78u) = 0;
            *EDIT(int32_t, ai + 8u) = 0;
            if (b5_call0(c, 0x8C08CE40u) == 0 &&
                *VIEW(uint32_t, *VIEW(uint32_t, AI_GAMETRACKER_PTR) + 0x18110u) == 0) {
                next_state = (*VIEW(int32_t, racer + 4u) >= 0) ? 5 : 2;
            } else {
                next_state = 2;
            }
        }
    }

    if (next_state != -1 && next_state != *VIEW(int32_t, ai)) {
        b5_call3(c, 0x8C0A0F80u, racer, inst, (uint32_t)next_state);
    }
}

/* 8C0A0F80: enter a new AI state for a racer. */
PORT(8c0a0f80) {
    ENTER(0x8C0A0F80u);
    FRAME(20);
    uint32_t racer = c->r[4];
    uint32_t inst = c->r[5];
    uint32_t new_state = c->r[6];
    uint32_t coins = *VIEW(uint32_t, racer + 0x104u);

    if (racer == 0 || inst == 0 || new_state > 9u) {
        b5_call0(c, B5_GAMEPAD_CLEAR);
    }

    uint32_t key_addr = IN_FRAME(8);
    uint32_t vec_addr = IN_FRAME(12);

    uint32_t ai = ai_state_ptr(*VIEW(int32_t, racer));
    uint32_t tracker = b5_call1(c, 0x8C0A5180u, racer);
    uint32_t spline = b5_call1(c, 0x8C0A52E0u, *VIEW(uint32_t, racer + 0xC0u));
    int32_t prev_state = *VIEW(int32_t, ai);
    *EDIT(uint32_t, ai) = new_state;

    if (new_state == 0u) {
        *EDIT(uint32_t, racer + 0x70u) = 0;
        *EDIT(uint32_t, ai + 0x134u) = 0;
        *EDIT(uint32_t, ai + 0x138u) = 0;
        *EDIT(uint32_t, ai + 8u) = 0;
        b5_call1(c, 0x8C0A38C0u, (uint32_t)(*VIEW(int32_t, racer) + 1));
        *EDIT(uint32_t, racer + 0x14u) = 0;
        *EDIT(uint32_t, racer + 0x18u) = 0;
        *EDIT(uint32_t, racer + 0x1Cu) = 0;
        if (b5_call2(c, 0x8C0A34C0u, racer, 9u) != 0) {
            int32_t rnd = (int32_t)b5_call0(c, 0x8C084FA0u);
            *EDIT(int32_t, ai + 0x134u) = (rnd % 30) + 16;
        } else if (b5_call2(c, 0x8C0A34C0u, racer, 7u) != 0) {
            SPEND(20);
        } else {
            int32_t rnd = (int32_t)b5_call0(c, 0x8C084FA0u);
            *EDIT(int32_t, ai + 0x138u) = rnd - ((rnd < 0 ? (rnd + 15) : rnd) & ~15);
        }
        return;
    }

    if (new_state == 7u) {
        *EDIT(int16_t, inst + 0x58u) = *VIEW(int16_t, tracker + 4u);
        *EDIT(int16_t, inst + 0x5Au) = *VIEW(int16_t, tracker + 6u);
        *EDIT(int16_t, inst + 0x5Cu) = (int16_t)(*VIEW(int16_t, tracker + 8u) + 512);
        *EDIT(uint32_t, IN_FRAME(0)) = racer;
        *EDIT(uint32_t, IN_FRAME(4)) = 0x8C0A3FE0u;
        spline = b5_call4(c, 0x8C0A4A00u, spline, tracker, 16u, key_addr);
        if ((*VIEW(int16_t, key_addr + 2u) & 1) != 0) {
            b5_call0(c, B5_GAMEPAD_CLEAR);
        }
        b5_call3(c, 0x8C09EE60u, spline, key_addr, ai + 308u);
        int32_t dx = (int32_t)*VIEW(int16_t, ai + 0x134u) - (int32_t)*VIEW(int16_t, tracker + 4u);
        int32_t dy = (int32_t)*VIEW(int16_t, ai + 0x136u) - (int32_t)*VIEW(int16_t, tracker + 6u);
        int32_t dz = (int32_t)*VIEW(int16_t, ai + 0x138u) - (int32_t)*VIEW(int16_t, tracker + 8u);
        *EDIT(int32_t, racer + 0x14u) = dx << 4;
        *EDIT(int32_t, racer + 0x18u) = dy << 4;
        *EDIT(int32_t, racer + 0x1Cu) = dz << 4;
        b5_call2(c, 0x8C0A3D80u, racer, inst);
        *EDIT(int32_t, ai + 0x12Cu) = 0;
        *EDIT(int32_t, racer + 0x14u) = 0;
        *EDIT(int32_t, racer + 0x18u) = 0;
        *EDIT(int32_t, racer + 0x1Cu) = 0;
        uint32_t resume_state = (*VIEW(int32_t, racer + 4u) >= 0) ? 5u : 2u;
        b5_call3(c, 0x8C0A0F80u, racer, inst, resume_state);
        b5_call2(c, 0x8C0A7A20u, *VIEW(uint32_t, racer + 12u), racer);
        return;
    }

    if (new_state == 6u) {
        *EDIT(int32_t, ai + 0x12Cu) = 0;
        *EDIT(int32_t, ai + 4u) = 39;
        *EDIT(int32_t, racer + 0x14u) = 0;
        *EDIT(int32_t, racer + 0x18u) = 0;
        *EDIT(int32_t, racer + 0x1Cu) = 0;
        uint32_t obj = *VIEW(uint32_t, ai + 0x10u);
        if (obj == 0) {
            *EDIT(int32_t, racer + 0x1Cu) = 0x32000;
            int16_t yaw = (int16_t)(*VIEW(int16_t, racer + 0x30u) & 4095);
            *EDIT(int16_t, racer + 0x30u) = yaw;
            *EDIT(int32_t, ai + 0x134u) = (int32_t)yaw;
        } else {
            *EDIT(int16_t, obj + 0x5Eu) = 0;
            *EDIT(int16_t, obj + 0x6Cu) = 1024;
        }
        int32_t cam = *VIEW(int32_t, racer + 12u);
        if (cam >= 0) {
            uint32_t cam_mode = b5_call1(c, 0x8C0A77C0u, (uint32_t)cam);
            *EDIT(uint32_t, ai + 0x138u) = cam_mode;
            if (cam_mode == 0) {
                uint32_t camera = b5_call1(c, 0x8C06C980u, *VIEW(uint32_t, racer + 12u));
                b5_call2(c, 0x8C0A7A20u, *VIEW(uint32_t, racer + 12u), racer);
                b5_call1(c, 0x8C0A7760u, *VIEW(uint32_t, racer + 12u));
                uint32_t rinst = *VIEW(uint32_t, racer + 8u);
                *EDIT(int16_t, camera + 4u) = (int16_t)(*VIEW(int16_t, rinst + 0x5Cu) + 256);
                b5_call2(c, 0x8C0A7EE0u, *VIEW(uint32_t, racer + 12u), 49u);
            }
        }
        if (coins == 0) {
            SPEND(112);
            return;
        }
        if (*VIEW(int16_t, coins + 0x1Au) <= 1) {
            SPEND(121);
            return;
        }
        int32_t drop = 1;
        if (b5_call2(c, 0x8C0A34C0u, racer, 7u) == 0) {
            int32_t rnd = (int32_t)b5_call0(c, 0x8C084FA0u);
            drop = (rnd - ((rnd < 0 ? (rnd + 3) : rnd) & ~3)) + 2;
        }
        int16_t have = *VIEW(int16_t, coins + 0x1Au);
        if (drop > have) {
            drop = have;
        }
        int16_t left = (int16_t)(have - drop);
        *EDIT(int16_t, coins + 0x1Au) = left;
        b5_call2(c, 0x8C08BC40u, *VIEW(uint32_t, racer), (uint32_t)(int32_t)left);
        int32_t rem = drop - 1;
        if (rem != -1) {
            for (;;) {
                b5_call2(c, 0x8C087E00u, inst, *VIEW(uint32_t, AI_BIRTH_PICKUP_OBJ));
                rem--;
                if (rem == -1) {
                    break;
                }
                SPEND(8);
            }
        }
        return;
    }

    if ((uint32_t)(new_state - 1u) <= 1u) {
        if (*VIEW(int32_t, racer + 4u) >= 0 && new_state == 2u) {
            uint32_t dist = b5_call4(c, 0x8C0A4D40u, inst + 88u, racer + 192u, key_addr, vec_addr);
            int32_t sp_idx = *VIEW(int32_t, racer + 0xC0u);
            if (sp_idx < 0 || sp_idx >= *VIEW(int32_t, AI_PATH_COUNT)) {
                b5_call0(c, B5_GAMEPAD_CLEAR);
            }
            sp_idx = *VIEW(int32_t, racer + 0xC0u);
            *EDIT(int32_t, racer + 0xC4u) = (sp_idx == 0) ? -1 : sp_idx;
            uint32_t tr = b5_call1(c, 0x8C0A5180u, racer);
            int16_t k0 = *VIEW(int16_t, key_addr);
            int16_t k1 = *VIEW(int16_t, key_addr + 2u);
            *EDIT(int16_t, tr + 0u) = k0;
            *EDIT(int16_t, tr + 2u) = k1;
            *EDIT(int16_t, tr + 12u) = k0;
            *EDIT(int16_t, tr + 14u) = k1;
            uint32_t sp = *VIEW(uint32_t, ai_path_ptr(*VIEW(int32_t, racer + 0xC0u)));
            b5_call3(c, 0x8C09EE60u, sp, key_addr, tr + 4u);
            *EDIT(uint32_t, tr + 16u) = dist;
            *EDIT(int32_t, tr + 20u) = 1;
        }
        b5_call3(c, 0x8C0A1A60u, ai, racer, inst);
        *EDIT(int32_t, ai + 8u) = *VIEW(int32_t, racer + 0x68u);
        *EDIT(uint32_t, inst + 0x14u) = *VIEW(uint32_t, inst + 0x14u) | 64u;
        *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) & ~0xE000u;
        *EDIT(int16_t, ai + 0x144u) = 0;
        *EDIT(int16_t, ai + 0x142u) = 0;
        *EDIT(int16_t, ai + 0x140u) = 0;
        int32_t rid = *VIEW(int32_t, racer);
        *EDIT(int32_t, ai + 4u) = rid - ((rid < 0 ? (rid + 7) : rid) & ~7);
        return;
    }

    if (new_state == 3u) {
        uint32_t pos = b5_call1(c, 0x8C0A5100u, racer);
        *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) | 0xE800u;
        *EDIT(uint32_t, inst + 0x14u) = *VIEW(uint32_t, inst + 0x14u) & ~64u;
        int32_t dx = (int32_t)*VIEW(int16_t, inst + 0x58u) - (int32_t)*VIEW(int16_t, pos + 0u);
        int32_t dy = (int32_t)*VIEW(int16_t, inst + 0x5Au) - (int32_t)*VIEW(int16_t, pos + 2u);
        if (dx > 1024) {
            dx = 1024;
        } else if (dx < -1024) {
            dx = -1024;
        }
        if (dy > 1024) {
            dy = 1024;
        } else if (dy < -1024) {
            dy = -1024;
        }
        *EDIT(int16_t, ai + 0x138u) = (int16_t)dx;
        *EDIT(int16_t, ai + 0x13Au) = (int16_t)dy;
        *EDIT(int32_t, ai + 4u) = 16;
        *EDIT(int32_t, ai + 0x13Cu) = 8;
        return;
    }

    if (new_state == 4u) {
        *EDIT(int32_t, ai + 4u) = 40;
        b5_call3(c, 0x8C0A1A60u, ai, racer, inst);
        return;
    }

    if (new_state == 5u) {
        *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) & ~0xE000u;
        return;
    }

    if (new_state == 9u) {
        int32_t spd = *VIEW(int32_t, racer + 0x64u);
        if (spd > 20) {
            *EDIT(int32_t, racer + 0x148u) = spd;
        }
        *EDIT(int32_t, ai + 0x14u) = 0;
        int32_t hits = *VIEW(int32_t, ai + 0x28u) + 1;
        *EDIT(int32_t, ai + 0x28u) = hits;
        if (hits == 8 && prev_state == 2) {
            b5_call3(c, 0x8C0A0F80u, racer, inst, 4u);
        } else {
            *EDIT(int32_t, ai) = prev_state;
        }
        int32_t alt = *VIEW(int32_t, racer + 0xC4u);
        if (alt != -1) {
            if (*VIEW(int32_t, racer + 0xC0u) == alt) {
                uint32_t tr = b5_call1(c, 0x8C0A5180u, racer);
                if (*VIEW(int32_t, tr + 16u) > 15) {
                    return;
                }
            }
            *EDIT(int32_t, racer + 0xC4u) = -1;
            *EDIT(int32_t, racer + 0xC0u) = 0;
            *EDIT(int32_t, ai + 0x110u) = 0;
            *EDIT(int32_t, ai + 0xF0u) = 0;
            b5_call3(c, 0x8C0A1A60u, ai, racer, inst);
            *EDIT(int32_t, ai + 4u) = 0;
        }
    }
}

/* 8C0A1600: compute normal AI steering and target speed from lookahead segments. */
PORT(8c0a1600) {
    ENTER(0x8C0A1600u);
    FRAME(8);
    uint32_t vec_addr = IN_FRAME(0);

    uint32_t racer = c->r[4];
    uint32_t inst = c->r[5];
    uint32_t buttons_ptr = c->r[6];
    if (racer == 0 || inst == 0 || buttons_ptr == 0) {
        b5_call0(c, B5_GAMEPAD_CLEAR);
    }

    uint32_t ai = ai_state_ptr(*VIEW(int32_t, racer));
    b5_call1(c, 0x8C0A5180u, racer);
    if (*VIEW(uint32_t, ai_path_ptr(*VIEW(int32_t, racer + 0xC0u))) == 0) {
        return;
    }

    if (*VIEW(int32_t, racer + 0xCCu) >= *VIEW(int32_t, ai + 0xF0u)) {
        b5_call3(c, 0x8C0A1A60u, ai, racer, inst);
        *EDIT(int32_t, ai + 4u) = 0;
    }

    int32_t timer = *VIEW(int32_t, ai + 4u);
    *EDIT(int32_t, ai + 4u) = timer - 1;
    if (timer <= 0) {
        int32_t steer[2];
        int32_t i = 0;
        for (;;) {
            uint32_t seg = ai + (uint32_t)(i * 32);
            int32_t dist = *VIEW(int32_t, seg + 0xF4u) - *VIEW(int32_t, racer + 0xCCu);
            if (dist < 0) {
                dist = 0;
            }
            if (dist > 128) {
                dist = 128;
            }
            steer[i] = 0;
            if (dist > 11) {
                int16_t tx = *VIEW(int16_t, seg + 0x104u);
                int16_t ty = *VIEW(int16_t, seg + 0x106u);
                int16_t tz = *VIEW(int16_t, seg + 0x108u);
                int32_t back = (dist > 43) ? 512 : ((dist - 12) * 8);
                tx = (int16_t)(tx - ((back * *VIEW(int16_t, seg + 0xFCu)) >> 12));
                ty = (int16_t)(ty - ((back * *VIEW(int16_t, seg + 0xFEu)) >> 12));
                tz = (int16_t)(tz - ((back * *VIEW(int16_t, seg + 0x100u)) >> 12));
                uint32_t rinst = *VIEW(uint32_t, racer + 8u);
                tx = (int16_t)(tx - *VIEW(int16_t, rinst + 0x58u));
                ty = (int16_t)(ty - *VIEW(int16_t, rinst + 0x5Au));
                tz = (int16_t)(tz - *VIEW(int16_t, rinst + 0x5Cu));
                *EDIT(int16_t, vec_addr + 0u) = tx;
                *EDIT(int16_t, vec_addr + 2u) = ty;
                *EDIT(int16_t, vec_addr + 4u) = tz;
                b5_call1(c, 0x8C0905C0u, vec_addr);
                int32_t dot = (int32_t)*VIEW(int16_t, vec_addr + 0u) * (int32_t)*VIEW(int16_t, racer + 0x54u) +
                              (int32_t)*VIEW(int16_t, vec_addr + 2u) * (int32_t)*VIEW(int16_t, racer + 0x56u) +
                              (int32_t)*VIEW(int16_t, vec_addr + 4u) * (int32_t)*VIEW(int16_t, racer + 0x58u);
                steer[i] += b5_sdiv(c, dot >> 12, *VIEW(int32_t, AI_STEER_DIV));
            } else {
                int32_t dot = (int32_t)*VIEW(int16_t, seg + 0xFCu) * (int32_t)*VIEW(int16_t, racer + 0x54u) +
                              (int32_t)*VIEW(int16_t, seg + 0xFEu) * (int32_t)*VIEW(int16_t, racer + 0x56u) +
                              (int32_t)*VIEW(int16_t, seg + 0x100u) * (int32_t)*VIEW(int16_t, racer + 0x58u);
                steer[i] = b5_sdiv(c, dot >> 12, *VIEW(int32_t, AI_STEER_DIV));
            }
            int32_t spd = *VIEW(int32_t, racer + 0x64u);
            if (spd > 128) {
                steer[i] = ai_div128_trunc(spd * steer[i]);
            }
            i++;
            if (i > 1) {
                break;
            }
            SPEND(221);
        }

        int32_t half1 = ai_div2_trunc(steer[1]);
        int16_t blended = (int16_t)((int16_t)steer[0] + half1 + *VIEW(int16_t, ai + 0x148u));
        int16_t final_steer = (int16_t)ai_div2_trunc((int32_t)blended);
        *EDIT(int16_t, ai + 0x148u) = final_steer;

        int32_t sum_s = steer[0] + half1;
        int32_t abs_s = (sum_s < 0) ? -sum_s : sum_s;
        int32_t fwd_dot = (int32_t)*VIEW(int16_t, ai + 0xFCu) * (int32_t)*VIEW(int16_t, racer + 0x4Cu) +
                          (int32_t)*VIEW(int16_t, ai + 0xFEu) * (int32_t)*VIEW(int16_t, racer + 0x4Eu) +
                          (int32_t)*VIEW(int16_t, ai + 0x100u) * (int32_t)*VIEW(int16_t, racer + 0x50u);
        if (abs_s > 140 || fwd_dot <= 0) {
            int32_t tspd = *VIEW(int32_t, ai + 8u) - *VIEW(int32_t, AI_SLOWDOWN_STEP);
            if (tspd <= 29) {
                tspd = 30;
            }
            *EDIT(int32_t, ai + 8u) = tspd;
        } else {
            *EDIT(int32_t, ai + 8u) = *VIEW(int32_t, racer + 0x68u);
        }

        int16_t cur = *VIEW(int16_t, ai + 0x148u);
        if (cur < -127) {
            *EDIT(int16_t, ai + 0x148u) = -127;
        } else if (cur > 127) {
            *EDIT(int16_t, ai + 0x148u) = 127;
        }
        *EDIT(int32_t, ai + 4u) = *VIEW(int32_t, AI_STEER_INTERVAL);
    }

    *EDIT(int32_t, AI_PAD_OUT + 12u) = (int32_t)*VIEW(int16_t, ai + 0x148u);
}

/* 8C0A1980: step a spline node key forward by delta nodes, crossing path joins. */
PORT(8c0a1980) {
    ENTER(0x8C0A1980u);
    int32_t path_idx = (int32_t)c->r[4];
    int32_t alt_idx = (int32_t)c->r[5];
    uint32_t src_key = c->r[6];
    uint32_t dst_key = c->r[7];
    int32_t delta = *VIEW(int32_t, c->r[15]);

    *EDIT(int16_t, dst_key + 2u) = (int16_t)(*VIEW(int16_t, dst_key + 2u) & 1);
    uint32_t p_entry = ai_path_ptr(path_idx);
    uint32_t sp = *VIEW(uint32_t, p_entry);
    int32_t cur_node = (int32_t)*VIEW(int16_t, src_key);
    int32_t num_nodes = (int32_t)*VIEW(int16_t, sp + 4u);
    int32_t rem = num_nodes - cur_node - 1;

    uint32_t out_sp;
    if (path_idx != 0 && delta >= rem) {
        int32_t merge_node = (int32_t)*VIEW(int16_t, p_entry + 16u);
        *EDIT(int16_t, dst_key) = (int16_t)((delta - rem) + merge_node);
        out_sp = *VIEW(uint32_t, AI_PATHS_BASE);
    } else if (path_idx == 0 && alt_idx != -1) {
        uint32_t alt_entry = ai_path_ptr(alt_idx);
        int32_t branch_node = *VIEW(int32_t, alt_entry + 12u);
        *EDIT(int16_t, dst_key) = (int16_t)(delta - (branch_node - cur_node));
        out_sp = *VIEW(uint32_t, alt_entry);
    } else {
        int32_t sum = delta + cur_node;
        int32_t q = b5_sdiv(c, sum, num_nodes);
        *EDIT(int16_t, dst_key) = (int16_t)(sum - q * num_nodes);
        out_sp = sp;
    }
    c->r[0] = out_sp;
}

/* 8C0A1A60: build two lookahead spline segments for AI steering. */
PORT(8c0a1a60) {
    ENTER(0x8C0A1A60u);
    FRAME(20);
    uint32_t ai = c->r[4];
    uint32_t racer = c->r[5];
    uint32_t inst = c->r[6];
    if (racer == 0 || inst == 0 || ai == 0) {
        b5_call0(c, B5_GAMEPAD_CLEAR);
    }

    uint32_t keys_addr = IN_FRAME(4);
    uint32_t tracker = b5_call1(c, 0x8C0A5180u, racer);
    uint32_t cur_sp = *VIEW(uint32_t, ai_path_ptr(*VIEW(int32_t, racer + 0xC0u)));

    int32_t start_off;
    if (*VIEW(int32_t, ai) == 4) {
        start_off = -2;
    } else {
        start_off = 1;
        if (*VIEW(int32_t, racer + 0xC0u) == 0) {
            int32_t pcnt = *VIEW(int32_t, AI_PATH_COUNT);
            if (pcnt > 1) {
                int32_t p = 1;
                for (;;) {
                    uint32_t main_sp = *VIEW(uint32_t, AI_PATHS_BASE);
                    int32_t n_nodes = (int32_t)*VIEW(int16_t, main_sp + 4u);
                    int32_t next_node = (int32_t)*VIEW(int16_t, tracker) + 1;
                    int32_t q = b5_sdiv(c, next_node, n_nodes);
                    if (next_node - q * n_nodes == *VIEW(int32_t, ai_path_ptr(p) + 12u)) {
                        if (b5_call2(c, 0x8C0A3FE0u, (uint32_t)p, racer) != 0) {
                            break;
                        }
                    }
                    p++;
                    if (p >= *VIEW(int32_t, AI_PATH_COUNT)) {
                        break;
                    }
                    SPEND(32);
                }
            }
        }
    }

    uint32_t splines[4];
    int32_t off = start_off;
    int32_t k = 0;
    for (;;) {
        *EDIT(int32_t, IN_FRAME(0)) = off;
        splines[k] = b5_call4(c, 0x8C0A1980u,
                              *VIEW(uint32_t, racer + 0xC0u),
                              *VIEW(uint32_t, racer + 0xC4u),
                              tracker, keys_addr + (uint32_t)(k * 4));
        off++;
        k++;
        if (k == 4) {
            break;
        }
        SPEND(17);
    }

    int32_t seg_idx = 0;
    for (;;) {
        uint32_t n0 = *VIEW(uint32_t, splines[seg_idx]) +
                      (uint32_t)((int32_t)*VIEW(int16_t, keys_addr + (uint32_t)(seg_idx * 4)) * 40);
        int32_t next_idx = (seg_idx == 0) ? 2 : (seg_idx + 1);
        uint32_t n1 = *VIEW(uint32_t, splines[next_idx]) +
                      (uint32_t)((int32_t)*VIEW(int16_t, keys_addr + (uint32_t)(next_idx * 4)) * 40);

        int16_t dx = (int16_t)(*VIEW(int16_t, n1 + 2u) - *VIEW(int16_t, n0 + 2u));
        int16_t dy = (int16_t)(*VIEW(int16_t, n1 + 4u) - *VIEW(int16_t, n0 + 4u));
        int16_t dz = (int16_t)(*VIEW(int16_t, n1 + 6u) - *VIEW(int16_t, n0 + 6u));
        ai_fast_norm_vec3(c, &dx, &dy, &dz);

        uint32_t seg = ai + (uint32_t)(seg_idx * 32);
        *EDIT(int16_t, seg + 0xFCu) = dx;
        *EDIT(int16_t, seg + 0xFEu) = dy;
        *EDIT(int16_t, seg + 0x100u) = dz;
        *EDIT(int32_t, seg + 0xF8u) = (int32_t)*VIEW(int16_t, n0 + 0x26u);
        *EDIT(int16_t, seg + 0x104u) = *VIEW(int16_t, n0 + 2u);
        *EDIT(int16_t, seg + 0x106u) = *VIEW(int16_t, n0 + 4u);
        *EDIT(int16_t, seg + 0x108u) = *VIEW(int16_t, n0 + 6u);
        *EDIT(int32_t, seg + 0xF4u) = (int32_t)*VIEW(int16_t, n0 + 0u);

        seg_idx++;
        if (seg_idx > 1) {
            break;
        }
        SPEND(282);
    }

    int32_t frac = (int32_t)(*VIEW(uint32_t, tracker) >> 17);
    uint32_t cur_node_ptr = *VIEW(uint32_t, cur_sp) + (uint32_t)((int32_t)*VIEW(int16_t, tracker) * 40);
    int32_t node_len = (int32_t)*VIEW(int16_t, cur_node_ptr);
    int32_t cur_dist = *VIEW(int32_t, racer + 0xCCu);
    *EDIT(int32_t, ai + 0xECu) = cur_dist - frac;
    int32_t end_dist = cur_dist + (node_len - frac);
    *EDIT(int32_t, ai + 0xF4u) = end_dist;
    *EDIT(int32_t, ai + 0xF0u) = end_dist;
    int32_t next_len = *VIEW(int32_t, ai + 0x114u);
    *EDIT(int32_t, ai + 0x10Cu) = end_dist;
    *EDIT(int32_t, ai + 0x114u) = next_len + end_dist;
    *EDIT(int32_t, ai + 0x110u) = next_len + end_dist;
}

/* 8C0A1E00: off-camera AI catchup spline advancement (state 3). */
PORT(8c0a1e00) {
    ENTER(0x8C0A1E00u);
    FRAME(12);
    uint32_t racer = c->r[4];
    uint32_t inst = c->r[5];
    uint32_t key_addr = IN_FRAME(8);

    uint32_t sp = b5_call1(c, 0x8C0A52E0u, *VIEW(uint32_t, racer + 0xC0u));
    uint32_t tracker = b5_call1(c, 0x8C0A5180u, racer);
    if (sp == 0) {
        return;
    }

    uint32_t p_entry = ai_path_ptr(*VIEW(int32_t, racer + 0xC0u));
    *EDIT(int32_t, racer + 0x14u) = 0;
    *EDIT(int32_t, racer + 0x18u) = 0;
    *EDIT(int32_t, racer + 0x1Cu) = 0;

    uint32_t ai = ai_state_ptr(*VIEW(int32_t, racer));
    int32_t rem = *VIEW(int32_t, ai + 4u) - 1;
    *EDIT(int32_t, ai + 4u) = rem;
    if (rem > 0) {
        return;
    }

    uint32_t node = *VIEW(uint32_t, sp) + (uint32_t)((int32_t)*VIEW(int16_t, tracker) * 40);
    int32_t curv = ai_div4096_trunc((int32_t)*VIEW(int16_t, node + 0x26u) * 0x1388);
    if (curv > 0x1000) {
        curv = 0x1000;
    }
    int32_t prod = curv * *VIEW(int32_t, racer + 0x68u);
    int32_t tmp = (prod + (prod < 0 ? 255 : 0)) >> 8;
    int32_t step = ai_div128_trunc(tmp);

    *EDIT(uint32_t, IN_FRAME(0)) = racer;
    *EDIT(uint32_t, IN_FRAME(4)) = 0x8C0A3FE0u;
    uint32_t next_sp = b5_call4(c, 0x8C0A4A00u, sp, tracker, (uint32_t)step, key_addr);

    if (next_sp != sp) {
        int32_t new_idx = (int32_t)b5_call1(c, 0x8C0A5980u, next_sp);
        *EDIT(int32_t, racer + 0xC0u) = new_idx;
        uint32_t new_tr = b5_call1(c, 0x8C0A5180u, racer);
        uint32_t new_entry = ai_path_ptr(new_idx);
        if (new_idx == 0) {
            *EDIT(int32_t, racer + 0xC4u) = -1;
            int32_t d = step - (*VIEW(int32_t, p_entry + 20u) - *VIEW(int32_t, tracker + 16u));
            *EDIT(int32_t, new_tr + 16u) = d + *VIEW(int32_t, p_entry + 8u);
        } else {
            *EDIT(int32_t, new_tr + 16u) =
                step - (*VIEW(int32_t, new_entry + 4u) - *VIEW(int32_t, tracker + 16u));
        }
        tracker = new_tr;
        p_entry = new_entry;
    } else {
        *EDIT(int32_t, tracker + 16u) = *VIEW(int32_t, tracker + 16u) + step;
    }

    *EDIT(int16_t, tracker + 12u) = *VIEW(int16_t, tracker + 0u);
    *EDIT(int16_t, tracker + 14u) = *VIEW(int16_t, tracker + 2u);
    *EDIT(int16_t, tracker + 0u) = *VIEW(int16_t, key_addr + 0u);
    *EDIT(int16_t, tracker + 2u) = *VIEW(int16_t, key_addr + 2u);

    b5_call3(c, 0x8C09EE60u, next_sp, tracker, tracker + 4u);
    *EDIT(int16_t, inst + 0x58u) = *VIEW(int16_t, tracker + 4u);
    *EDIT(int16_t, inst + 0x5Au) = *VIEW(int16_t, tracker + 6u);
    *EDIT(int16_t, inst + 0x5Cu) = (int16_t)(*VIEW(int16_t, tracker + 8u) + 256);

    int32_t p_start = *VIEW(int32_t, p_entry + 4u);
    int32_t p_span = *VIEW(int32_t, p_entry + 8u) - p_start;
    int32_t p_len = *VIEW(int32_t, p_entry + 20u);
    int32_t q = b5_sdiv(c, *VIEW(int32_t, tracker + 16u) * p_span, p_len);
    int32_t track_pos = q + p_start;
    *EDIT(int32_t, racer + 0xD0u) = track_pos - 1;
    int32_t lap_len = *VIEW(int32_t, AI_PATHS_BASE + 20u);
    *EDIT(int32_t, racer + 0xCCu) = (track_pos + *VIEW(int32_t, racer + 0xD4u) * lap_len) - 1;
    *EDIT(int32_t, racer + 0xC8u) = 1;
    *EDIT(int32_t, ai + 4u) = 16;
    b5_call1(c, 0x8C0A35C0u, racer);
}

/* 8C0A2C60: check a spline hazard zone and steer approaching AI racers around it. */
PORT(8c0a2c60) {
    ENTER(0x8C0A2C60u);
    FRAME(36);
    uint32_t inst = c->r[4];
    uint32_t zone = c->r[5];
    int32_t interval = (int32_t)c->r[6];
    uint32_t skill = c->r[7];

    int32_t zone_pos = *VIEW(int32_t, zone + 4u);
    int32_t dist_min = zone_pos - 48;
    int32_t dist_max = zone_pos - 8;
    uint32_t new_arr = IN_FRAME(4);

    int32_t timer = *VIEW(int32_t, zone + 8u);
    *EDIT(int32_t, zone + 8u) = timer - 1;
    if (timer <= 0) {
        *EDIT(uint32_t, IN_FRAME(0)) = new_arr;
        int32_t cnt = (int32_t)b5_call4(c, 0x8C0A4EC0u,
                                        *VIEW(uint32_t, zone),
                                        (uint32_t)dist_min, (uint32_t)dist_max,
                                        zone + 16u);
        *EDIT(int32_t, zone + 12u) = cnt;
        int32_t i = 0;
        for (;;) {
            uint32_t new_racer = *VIEW(uint32_t, new_arr + (uint32_t)(i * 4));
            if (new_racer != 0) {
                int skip = 0;
                if (*VIEW(int32_t, zone + 12u) > 2) {
                    int32_t rnd = (int32_t)b5_call0(c, 0x8C084FA0u);
                    int32_t rmod = rnd - (ai_div4096_trunc(rnd) << 12);
                    int16_t stat = *VIEW(int16_t, ai_state_ptr(i) + 0x56u);
                    if (rmod > stat) {
                        skip = 1;
                    }
                }
                if (skip != 0 || b5_call2(c, 0x8C0A34C0u, new_racer, skill) == 0) {
                    *EDIT(int32_t, zone + 16u + (uint32_t)(i * 4)) = -1;
                }
                if ((*VIEW(uint32_t, AI_DEBUG_FLAGS) & 4u) != 0 ||
                    b5_call0(c, 0x8C08CE40u) != 0) {
                    *EDIT(int32_t, zone + 16u + (uint32_t)(i * 4)) = -1;
                }
            }
            i++;
            if (i > 7) {
                break;
            }
            SPEND(56);
        }
        *EDIT(int32_t, zone + 8u) = (interval < 1) ? 1 : interval;
    }

    int32_t i = 0;
    for (;;) {
        uint32_t r = *VIEW(uint32_t, zone + 16u + (uint32_t)(i * 4));
        if (r != 0 && r != 0xFFFFFFFFu) {
            uint32_t tr = b5_call1(c, 0x8C0A5180u, r);
            int32_t d = *VIEW(int32_t, tr + 16u);
            if (d >= dist_min && d <= dist_max) {
                *EDIT(uint32_t, IN_FRAME(0)) = zone + 48u;
                b5_call4(c, 0x8C0A2DC0u, r, inst, *VIEW(uint32_t, zone),
                         *VIEW(uint32_t, zone + 4u));
            }
        }
        i++;
        if (i > 7) {
            break;
        }
        SPEND(32);
    }
}

/* 8C0A2DC0: compute hazard-avoidance steering offset for one racer. */
PORT(8c0a2dc0) {
    ENTER(0x8C0A2DC0u);
    uint32_t racer = c->r[4];
    uint32_t inst = c->r[5];
    int32_t target_dist = (int32_t)c->r[7];
    uint32_t tangent = *VIEW(uint32_t, c->r[15]);

    if (racer == 0 || inst == 0 || target_dist < 0) {
        b5_call0(c, B5_GAMEPAD_CLEAR);
    }

    uint32_t tr = b5_call1(c, 0x8C0A5180u, racer);
    int32_t tr_dist = *VIEW(int32_t, tr + 16u);
    int32_t rel = (tr_dist - target_dist) + 64;
    if (rel <= 0) {
        return;
    }

    uint32_t ai = ai_state_ptr(*VIEW(int32_t, racer));
    int32_t total_dist = *VIEW(int32_t, racer + 0xCCu);
    if (*VIEW(int32_t, ai + 0x20u) != total_dist) {
        *EDIT(int32_t, ai + 0x20u) = total_dist;
        if (*VIEW(uint32_t, ai + 0x14u) != 0 && target_dist > tr_dist) {
            int32_t avg = (int32_t)*VIEW(int16_t, ai + 0x148u) + *VIEW(int32_t, ai + 0x18u);
            *EDIT(int16_t, ai + 0x148u) = (int16_t)ai_div2_trunc(avg);
        }
        *EDIT(uint32_t, ai + 0x14u) = 0;
    }

    if (*VIEW(int32_t, ai + 0x28u) > 3) {
        return;
    }

    int32_t lead = (((rel << 6) - 3584) * 3200) >> 12;
    uint32_t rinst = *VIEW(uint32_t, racer + 8u);
    int16_t vx = (int16_t)(((lead * (int32_t)*VIEW(int16_t, tangent + 0u)) >> 12) +
                           *VIEW(int16_t, inst + 0x58u) - *VIEW(int16_t, rinst + 0x58u));
    int16_t vy = (int16_t)(((lead * (int32_t)*VIEW(int16_t, tangent + 2u)) >> 12) +
                           *VIEW(int16_t, inst + 0x5Au) - *VIEW(int16_t, rinst + 0x5Au));
    int16_t vz = (int16_t)(((lead * (int32_t)*VIEW(int16_t, tangent + 4u)) >> 12) +
                           *VIEW(int16_t, inst + 0x5Cu) - *VIEW(int16_t, rinst + 0x5Cu));

    int32_t side_dot = (int32_t)vx * (int32_t)*VIEW(int16_t, racer + 0x54u) +
                       (int32_t)vy * (int32_t)*VIEW(int16_t, racer + 0x56u) +
                       (int32_t)vz * (int32_t)*VIEW(int16_t, racer + 0x58u);
    int32_t steer_off = (rel * ((side_dot >> 12) << 5)) >> 12;
    int32_t abs_off = (steer_off < 0) ? -steer_off : steer_off;
    if (abs_off > 1024) {
        return;
    }
    if (*VIEW(uint32_t, ai + 0x14u) != 0) {
        int32_t prev_off = *VIEW(int32_t, ai + 0x18u);
        int32_t abs_prev = (prev_off < 0) ? -prev_off : prev_off;
        if (abs_prev <= abs_off) {
            return;
        }
    }

    ai_fast_norm_vec3(c, &vx, &vy, &vz);
    int32_t align = (int32_t)vx * (int32_t)*VIEW(int16_t, tangent + 0u) +
                    (int32_t)vy * (int32_t)*VIEW(int16_t, tangent + 2u) +
                    (int32_t)vz * (int32_t)*VIEW(int16_t, tangent + 4u);
    int32_t align12 = align >> 12;
    int32_t abs_align = (align < 0) ? -align12 : align12;
    int32_t cone = 0x1000 - ai_div4096_trunc((0x1000 - rel * rel) * 1500);
    if (cone > abs_align) {
        *EDIT(uint32_t, ai + 0x14u) = 0;
    } else {
        *EDIT(uint32_t, ai + 0x14u) = inst;
        *EDIT(int32_t, ai + 0x18u) = steer_off;
    }
}

/* 8C0A3160: initialize AI personality stats and 12 skill-check probabilities. */
PORT(8c0a3160) {
    ENTER(0x8C0A3160u);
    uint32_t racer = c->r[4];
    int32_t diff = (int32_t)c->r[5];
    if (racer == 0) {
        b5_call0(c, B5_GAMEPAD_CLEAR);
    }

    if (diff < 0) {
        diff = 0;
    }
    uint32_t ai = ai_state_ptr(*VIEW(int32_t, racer));
    uint32_t rider = *VIEW(uint32_t, racer + 0x15Cu);
    uint32_t char_data = (rider != 0) ? *VIEW(uint32_t, rider + 0x24u) : 0u;

    int32_t num_players = (int32_t)b5_call0(c, 0x8C089640u);
    b5_call0(c, 0x8C089620u);
    int32_t rid = *VIEW(int32_t, racer);

    if (rid < num_players) {
        *EDIT(int16_t, ai + 0x50u) = 2048;
        *EDIT(int16_t, ai + 0x52u) = 2048;
        *EDIT(int16_t, ai + 0x54u) = 2048;
        *EDIT(int16_t, ai + 0x56u) = 2048;
        *EDIT(int16_t, ai + 0x58u) = 2048;
        *EDIT(int16_t, ai + 0x5Au) = 2048;
        uint32_t race_info = b5_call0(c, 0x8C0889E0u);
        if (*VIEW(int32_t, race_info + 0x288u) == 1 && *VIEW(int32_t, racer + 4u) == 0) {
            int32_t pts = (int32_t)b5_call1(c, 0x8C08BDA0u, (uint32_t)rid);
            *EDIT(int16_t, ai + 0x52u) = (int16_t)((pts * 0x1800) / 72 + 1024);
        }
    } else {
        int32_t rank = rid - num_players;
        if (char_data != 0) {
            uint32_t gt = *VIEW(uint32_t, AI_GAMETRACKER_PTR);
            uint16_t lvl = (uint16_t)*VIEW(int16_t, gt + 0x18100u);
            if (lvl <= 12u) {
                if (*VIEW(int32_t, char_data + (uint32_t)(lvl << 2) + 0x14u) > 89) {
                    rank = 0;
                }
            }
        }
        int32_t q = b5_sdiv(c, rank << 12, 8 - num_players);
        int32_t rnd = (int32_t)b5_call0(c, 0x8C084FA0u);
        int32_t base = (0x1000 - q - 256) + (rnd - ((rnd < 0 ? (rnd + 511) : rnd) & ~511));
        if (base <= 0) {
            base = 1;
        }

        rnd = (int32_t)b5_call0(c, 0x8C084FA0u);
        int16_t s0 = (int16_t)((base - 512) + (rnd - ((rnd < 0 ? (rnd + 1023) : rnd) & ~1023)));
        *EDIT(int16_t, ai + 0x50u) = (int16_t)((diff * (int32_t)s0) / 100);

        rnd = (int32_t)b5_call0(c, 0x8C084FA0u);
        int16_t s1 = (int16_t)(rnd - ai_div4096_trunc(rnd) * 0x1000);
        *EDIT(int16_t, ai + 0x52u) = (int16_t)((diff * (int32_t)s1) / 100);

        int16_t s2 = (base > 2047) ? (int16_t)base : 2048;
        *EDIT(int16_t, ai + 0x54u) = (int16_t)((diff * (int32_t)s2) / 100);

        rnd = (int32_t)b5_call0(c, 0x8C084FA0u);
        int16_t s3 = (int16_t)((base - 256) + (rnd - ((rnd < 0 ? (rnd + 511) : rnd) & ~511)));
        *EDIT(int16_t, ai + 0x56u) = (int16_t)((diff * (int32_t)s3) / 100);

        *EDIT(int16_t, ai + 0x58u) = (int16_t)((diff * 2048) / 100);
        *EDIT(int16_t, ai + 0x5Au) = 2048;
    }

    int32_t i = 0;
    for (;;) {
        uint32_t w = AI_SKILL_WEIGHTS + (uint32_t)(i * 12);
        uint32_t cur_ai = ai_state_ptr(*VIEW(int32_t, racer));
        int32_t dot = (int32_t)*VIEW(int16_t, cur_ai + 0x50u) * (int32_t)*VIEW(int16_t, w + 0u) +
                      (int32_t)*VIEW(int16_t, cur_ai + 0x52u) * (int32_t)*VIEW(int16_t, w + 2u) +
                      (int32_t)*VIEW(int16_t, cur_ai + 0x54u) * (int32_t)*VIEW(int16_t, w + 4u) +
                      (int32_t)*VIEW(int16_t, cur_ai + 0x56u) * (int32_t)*VIEW(int16_t, w + 6u) +
                      (int32_t)*VIEW(int16_t, cur_ai + 0x58u) * (int32_t)*VIEW(int16_t, w + 8u);
        int32_t prob = dot >> 12;
        if (prob < 0) {
            prob = 1;
        }
        uint32_t slot = cur_ai + 0x5Cu + (uint32_t)(i * 12);
        *EDIT(int32_t, slot + 0u) = prob;
        *EDIT(int32_t, slot + 4u) = 0;
        *EDIT(int32_t, slot + 8u) = 0;
        i++;
        if (i > 11) {
            break;
        }
        SPEND(63);
    }
}

/* 8C0A34C0: roll a probabilistic AI skill check (0..11). */
PORT(8c0a34c0) {
    ENTER(0x8C0A34C0u);
    uint32_t racer = c->r[4];
    int32_t skill = (int32_t)c->r[5];
    if (skill < 0 || racer == 0 || skill > 11) {
        b5_call0(c, B5_GAMEPAD_CLEAR);
    }

    uint32_t slot = ai_state_ptr(*VIEW(int32_t, racer)) + 0x5Cu + (uint32_t)(skill * 12);
    if (*VIEW(int32_t, slot) <= 0) {
        b5_call0(c, B5_GAMEPAD_CLEAR);
    }

    int32_t rnd = (int32_t)b5_call0(c, 0x8C084FA0u);
    int32_t rmod = rnd - (ai_div4096_trunc(rnd) << 12);
    slot = ai_state_ptr(*VIEW(int32_t, racer)) + 0x5Cu + (uint32_t)(skill * 12);
    *EDIT(int32_t, slot + 8u) = *VIEW(int32_t, slot + 8u) + 1;
    int32_t prob = *VIEW(int32_t, slot);
    if (prob < rmod) {
        c->r[0] = 0;
    } else {
        *EDIT(int32_t, slot + 4u) = *VIEW(int32_t, slot + 4u) + 1;
        c->r[0] = (uint32_t)prob;
    }
}

/* 8C0A35C0: trigger simulated off-camera pickup/hazard actions for a catchup AI racer. */
PORT(8c0a35c0) {
    ENTER(0x8C0A35C0u);
    FRAME(4);
    uint32_t msg_addr = IN_FRAME(0);
    uint32_t racer = c->r[4];

    uint32_t tracker = b5_call1(c, 0x8C0A5180u, racer);
    uint32_t p_entry = ai_path_ptr(*VIEW(int32_t, racer + 0xC0u));
    int32_t bucket_len = ai_div16_trunc(*VIEW(int32_t, p_entry + 20u)) + 1;
    int32_t tr_dist = *VIEW(int32_t, tracker + 16u);
    int32_t bucket = b5_sdiv(c, tr_dist, bucket_len);
    if (bucket < 0) {
        bucket = 0;
    } else if (bucket > 15) {
        bucket = 15;
    }

    int32_t rel = tr_dist - (*VIEW(int32_t, p_entry + 4u) + bucket_len * bucket);
    uint32_t counts = p_entry + 0xE0u + (uint32_t)(bucket * 8);

    int32_t n_haz = (int32_t)*VIEW(int16_t, counts + 0u);
    if (n_haz > 3) {
        n_haz = ai_div2_trunc(n_haz);
    }
    if (n_haz != 0) {
        if (rel <= b5_sdiv(c, bucket_len, n_haz + 1) &&
            b5_call2(c, 0x8C0A34C0u, racer, 5u) != 0 &&
            *VIEW(int16_t, racer + 0xB6u) == 0) {
            uint32_t heavy = b5_call2(c, 0x8C0A34C0u, racer, 5u);
            uint32_t obj = b5_call2(c, 0x8C087E00u,
                                    *VIEW(uint32_t, racer + 8u),
                                    *VIEW(uint32_t, AI_BIRTH_HAZARD_OBJ));
            int16_t dmg = (heavy != 0) ? 42 : 32;
            if (obj != 0) {
                *EDIT(int16_t, msg_addr + 0u) = dmg;
                *EDIT(int16_t, msg_addr + 2u) = 120;
                uint32_t fn = *VIEW(uint32_t, obj + 0xF8u);
                if (fn != 0) {
                    b5_call4(c, fn, obj, *VIEW(uint32_t, AI_GAMETRACKER_PTR), 2011u, msg_addr);
                }
            }
        }
    }

    int32_t n_coin = (int32_t)*VIEW(int16_t, counts + 2u);
    if (n_coin != 0) {
        if (rel <= b5_sdiv(c, bucket_len, n_coin + 1) &&
            b5_call2(c, 0x8C0A34C0u, racer, 3u) != 0) {
            b5_call1(c, 0x8C0ABFA0u, racer);
        }
    }

    int32_t n_pw = (int32_t)*VIEW(int16_t, counts + 4u);
    if (n_pw != 0) {
        if (rel <= b5_sdiv(c, bucket_len, n_pw + 1) &&
            b5_call2(c, 0x8C0A34C0u, racer, 4u) != 0) {
            b5_call2(c, 0x8C0CF7E0u, racer, (uint32_t)-1);
        }
    }
}

/* 8C0A3780: compute recovery/reverse steering when an AI racer is stuck (state 4). */
PORT(8c0a3780) {
    ENTER(0x8C0A3780u);
    FRAME(8);
    uint32_t vec_addr = IN_FRAME(0);
    uint32_t racer = c->r[4];
    uint32_t ai = ai_state_ptr(*VIEW(int32_t, racer));
    uint32_t rinst = *VIEW(uint32_t, racer + 8u);

    int16_t vx = (int16_t)(*VIEW(int16_t, ai + 0x104u) -
                           (((int32_t)*VIEW(int16_t, ai + 0xFCu) << 9) >> 12) -
                           *VIEW(int16_t, rinst + 0x58u));
    int16_t vy = (int16_t)(*VIEW(int16_t, ai + 0x106u) -
                           (((int32_t)*VIEW(int16_t, ai + 0xFEu) << 9) >> 12) -
                           *VIEW(int16_t, rinst + 0x5Au));
    int16_t vz = (int16_t)(*VIEW(int16_t, ai + 0x108u) -
                           (((int32_t)*VIEW(int16_t, ai + 0x100u) << 9) >> 12) -
                           *VIEW(int16_t, rinst + 0x5Cu));
    *EDIT(int16_t, vec_addr + 0u) = vx;
    *EDIT(int16_t, vec_addr + 2u) = vy;
    *EDIT(int16_t, vec_addr + 4u) = vz;
    b5_call1(c, 0x8C0905C0u, vec_addr);

    int32_t dot = (int32_t)*VIEW(int16_t, vec_addr + 0u) * (int32_t)*VIEW(int16_t, racer + 0x54u) +
                  (int32_t)*VIEW(int16_t, vec_addr + 2u) * (int32_t)*VIEW(int16_t, racer + 0x56u) +
                  (int32_t)*VIEW(int16_t, vec_addr + 4u) * (int32_t)*VIEW(int16_t, racer + 0x58u);
    int32_t q = b5_sdiv(c, dot >> 12, *VIEW(int32_t, AI_STEER_DIV));
    if (*VIEW(int32_t, ai + 4u) > 28) {
        q = -q;
    }

    int16_t steer = (int16_t)ai_div2_trunc((int32_t)*VIEW(int16_t, ai + 0x148u) + q);
    if (steer < -127) {
        steer = -127;
    } else if (steer > 127) {
        steer = 127;
    }
    *EDIT(int16_t, ai + 0x148u) = steer;
    *EDIT(int32_t, AI_PAD_OUT + 16u) = (*VIEW(int32_t, ai + 4u) > 16) ? 128 : 0;
    *EDIT(int32_t, AI_PAD_OUT + 12u) = (int32_t)steer;
}

/* 8C0A38C0: position up to 8 racers on the 2-row starting grid. */
PORT(8c0a38c0) {
    ENTER(0x8C0A38C0u);
    FRAME(32);
    int32_t count = (int32_t)c->r[4];
    uint32_t sp = *VIEW(uint32_t, AI_PATHS_BASE);
    if (sp == 0) {
        return;
    }

    uint32_t k0_addr = IN_FRAME(0);
    uint32_t k1_addr = IN_FRAME(4);
    uint32_t p0_addr = IN_FRAME(8);
    uint32_t p1_addr = IN_FRAME(16);

    *EDIT(int16_t, k0_addr + 0u) = 0;
    *EDIT(int16_t, k0_addr + 2u) = 0;
    *EDIT(int16_t, k1_addr + 0u) = 1;
    *EDIT(int16_t, k1_addr + 2u) = 0;

    b5_call3(c, 0x8C09EE60u, sp, k0_addr, p0_addr);
    b5_call3(c, 0x8C09EE60u, *VIEW(uint32_t, AI_PATHS_BASE), k1_addr, p1_addr);

    *EDIT(int16_t, p1_addr + 0u) = (int16_t)(*VIEW(int16_t, p1_addr + 0u) - *VIEW(int16_t, p0_addr + 0u));
    *EDIT(int16_t, p1_addr + 2u) = (int16_t)(*VIEW(int16_t, p1_addr + 2u) - *VIEW(int16_t, p0_addr + 2u));
    *EDIT(int16_t, p1_addr + 4u) = (int16_t)(*VIEW(int16_t, p1_addr + 4u) - *VIEW(int16_t, p0_addr + 4u));
    b5_call1(c, 0x8C0905C0u, p1_addr);

    int16_t fx = *VIEW(int16_t, p1_addr + 0u);
    int16_t fy = *VIEW(int16_t, p1_addr + 2u);
    int16_t rx = (int16_t)(((int32_t)fy * 0x1000) >> 12);
    int16_t ry = (int16_t)(-((int32_t)fx * 0x1000 >> 12));

    int32_t spacing = *VIEW(int32_t, AI_GRID_SPACING);
    int16_t base_x = (int16_t)(*VIEW(int16_t, p0_addr + 0u) - ((int32_t)rx * spacing * 3 >> 12));
    int16_t base_y = (int16_t)(*VIEW(int16_t, p0_addr + 2u) - ((int32_t)ry * spacing * 3 >> 12));
    int16_t base_z = *VIEW(int16_t, p0_addr + 4u);

    int32_t row1 = (count > 4) ? ((count > 6) ? 4 : 3) : count;
    int16_t gx = base_x;
    int16_t gy = base_y;
    if (row1 > 0) {
        int32_t mult = 4 - row1;
        int32_t i = 0;
        for (;;) {
            uint32_t r = b5_call1(c, 0x8C0ADCC0u, (uint32_t)i);
            int32_t spc = *VIEW(int32_t, AI_GRID_SPACING);
            gx = (int16_t)((((int32_t)rx * spc * mult) >> 12) + gx);
            gy = (int16_t)((((int32_t)ry * spc * mult) >> 12) + gy);
            *EDIT(int32_t, r + 0x14u) = (int32_t)fx * 32;
            *EDIT(int32_t, r + 0x18u) = (int32_t)fy * 32;
            *EDIT(int32_t, r + 0x1Cu) = 0;
            uint32_t rinst = *VIEW(uint32_t, r + 8u);
            *EDIT(int16_t, rinst + 0x58u) = gx;
            *EDIT(int16_t, rinst + 0x5Au) = gy;
            *EDIT(int16_t, rinst + 0x5Cu) = base_z;
            b5_call2(c, 0x8C0A3D80u, r, rinst);
            mult = 2;
            i++;
            if (i >= row1) {
                break;
            }
            SPEND(66);
        }
    }

    if (count > 4 && row1 < count) {
        int32_t spc = *VIEW(int32_t, AI_GRID_SPACING);
        gx = (int16_t)(base_x - (((int32_t)fx * spc * 2) >> 12));
        gy = (int16_t)(base_y - (((int32_t)fy * spc * 2) >> 12));
        int32_t mult = (row1 - count) + 5;
        int32_t i = row1;
        for (;;) {
            uint32_t r = b5_call1(c, 0x8C0ADCC0u, (uint32_t)i);
            spc = *VIEW(int32_t, AI_GRID_SPACING);
            gx = (int16_t)((((int32_t)rx * spc * mult) >> 12) + gx);
            gy = (int16_t)((((int32_t)ry * spc * mult) >> 12) + gy);
            *EDIT(int32_t, r + 0x14u) = (int32_t)fx * 32;
            *EDIT(int32_t, r + 0x18u) = (int32_t)fy * 32;
            *EDIT(int32_t, r + 0x1Cu) = 0;
            uint32_t rinst = *VIEW(uint32_t, r + 8u);
            *EDIT(int16_t, rinst + 0x58u) = gx;
            *EDIT(int16_t, rinst + 0x5Au) = gy;
            *EDIT(int16_t, rinst + 0x5Cu) = base_z;
            b5_call2(c, 0x8C0A3D80u, r, rinst);
            mult = 2;
            i++;
            if (i >= count) {
                break;
            }
            SPEND(65);
        }
    }
}

/* 8C0A3C00: spawn 8 pickups spaced along the main track spline. */
PORT(8c0a3c00) {
    ENTER(0x8C0A3C00u);
    uint32_t sp = b5_call0(c, 0x8C0A52C0u);
    if (sp == 0) {
        return;
    }

    int32_t step = (int32_t)(int16_t)ai_div8_trunc((int32_t)*VIEW(int16_t, sp + 4u));
    int32_t rnd = (int32_t)b5_call0(c, 0x8C084FA0u);
    int32_t q = b5_sdiv(c, rnd, step);
    int32_t node = rnd - q * step;
    if (node == 0) {
        node = 1;
    }
    int32_t half_step = ai_div2_trunc(step);

    int32_t i = 0;
    for (;;) {
        uint32_t obj = b5_call2(c, 0x8C087E00u, 0u, *VIEW(uint32_t, AI_BIRTH_COIN_OBJ));
        if (obj != 0) {
            *EDIT(uint32_t, obj + 0x10u) = *VIEW(uint32_t, obj + 0x10u) | 1024u;
            uint32_t nptr = *VIEW(uint32_t, sp) + (uint32_t)(node * 40);
            *EDIT(int16_t, obj + 0x58u) = *VIEW(int16_t, nptr + 2u);
            *EDIT(int16_t, obj + 0x5Au) = *VIEW(int16_t, nptr + 4u);
            *EDIT(int16_t, obj + 0x5Cu) = (int16_t)(*VIEW(int16_t, nptr + 6u) + 96);
            int32_t total = (int32_t)*VIEW(int16_t, sp + 4u);
            int32_t sum = node + step;
            q = b5_sdiv(c, sum, total);
            node = sum - q * total;
            if (node == 0) {
                node = half_step;
            }
        }
        i++;
        if (i > 7) {
            break;
        }
        SPEND(55);
    }
}

/* 8C0A3D20: set AI steering blend factor on a player racer. */
PORT(8c0a3d20) {
    ENTER(0x8C0A3D20u);
    uint32_t racer = c->r[4];
    int32_t blend = (int32_t)c->r[5];
    uint32_t ai = ai_state_ptr(*VIEW(int32_t, racer));
    if (*VIEW(int32_t, ai + 12u) == 0) {
        b5_call3(c, 0x8C0A1A60u, ai, racer, *VIEW(uint32_t, racer + 8u));
    }
    *EDIT(int32_t, ai + 12u) = blend;
    *EDIT(int32_t, ai + 4u) = 0;
}

/* 8C0A3D80: raycast downward to snap a racer onto the track surface and align yaw. */
PORT(8c0a3d80) {
    ENTER(0x8C0A3D80u);
    FRAME(40);
    uint32_t racer = c->r[4];
    uint32_t inst = c->r[5];
    uint32_t end_addr = IN_FRAME(0);
    uint32_t start_addr = IN_FRAME(8);
    uint32_t vel_addr = IN_FRAME(16);
    uint32_t norm_addr = IN_FRAME(32);

    uint32_t gt = *VIEW(uint32_t, AI_GAMETRACKER_PTR);
    uint32_t terrain = *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x60u));
    *EDIT(int16_t, racer + 0x82u) = 0;

    int16_t px = *VIEW(int16_t, inst + 0x58u);
    int16_t py = *VIEW(int16_t, inst + 0x5Au);
    int16_t pz = *VIEW(int16_t, inst + 0x5Cu);
    *EDIT(int16_t, end_addr + 0u) = px;
    *EDIT(int16_t, end_addr + 2u) = py;
    *EDIT(int16_t, end_addr + 4u) = (int16_t)(pz - 1424);
    *EDIT(int16_t, start_addr + 0u) = px;
    *EDIT(int16_t, start_addr + 2u) = py;
    *EDIT(int16_t, start_addr + 4u) = (int16_t)(pz + 512);

    uint32_t face = b5_call4(c, 0x8C0C1300u, terrain, end_addr, start_addr, 0u);
    if (face == 0) {
        return;
    }

    b5_call3(c, 0x8C0BF000u,
             (uint32_t)(int32_t)*VIEW(int16_t, face + 8u),
             *VIEW(uint32_t, terrain + 0x40u),
             norm_addr);
    *EDIT(int32_t, racer + 0x90u) = (int32_t)*VIEW(int16_t, norm_addr + 0u);
    *EDIT(int32_t, racer + 0x94u) = (int32_t)*VIEW(int16_t, norm_addr + 2u);
    *EDIT(int32_t, racer + 0x98u) = (int32_t)*VIEW(int16_t, norm_addr + 4u);

    *EDIT(int16_t, vel_addr + 0u) = (int16_t)(*VIEW(int32_t, racer + 0x14u) >> 12);
    *EDIT(int16_t, vel_addr + 2u) = (int16_t)(*VIEW(int32_t, racer + 0x18u) >> 12);
    *EDIT(int16_t, vel_addr + 4u) = (int16_t)(*VIEW(int32_t, racer + 0x1Cu) >> 12);
    b5_call1(c, 0x8C0905C0u, vel_addr);

    uint32_t rinst = *VIEW(uint32_t, racer + 8u);
    *EDIT(int16_t, rinst + 0x60u) = 0;
    *EDIT(int16_t, rinst + 0x62u) = 0;
    *EDIT(int16_t, rinst + 0x64u) = 0;

    uint32_t yaw = b5_call2(c, 0x8C08EB40u,
                            (uint32_t)(-(int32_t)*VIEW(int16_t, vel_addr + 0u)),
                            (uint32_t)(int32_t)*VIEW(int16_t, vel_addr + 2u));
    rinst = *VIEW(uint32_t, racer + 8u);
    *EDIT(int16_t, rinst + 0x64u) = (int16_t)yaw;

    int16_t hx = *VIEW(int16_t, end_addr + 0u);
    int16_t hy = *VIEW(int16_t, end_addr + 2u);
    int16_t hz = *VIEW(int16_t, end_addr + 4u);
    *EDIT(int16_t, inst + 0x58u) = hx;
    *EDIT(int16_t, inst + 0x5Au) = hy;
    *EDIT(int16_t, inst + 0x5Cu) = hz;

    uint32_t mat = *VIEW(uint32_t, inst + 0x30u);
    if (mat != 0) {
        *EDIT(int16_t, end_addr + 0u) = (int16_t)(hx - *VIEW(int16_t, mat + 0x14u));
        *EDIT(int16_t, end_addr + 2u) = (int16_t)(hy - *VIEW(int16_t, mat + 0x18u));
        *EDIT(int16_t, end_addr + 4u) = (int16_t)(hz - *VIEW(int16_t, mat + 0x1Cu));
        b5_call3(c, 0x8C0BF080u, inst, end_addr, *VIEW(uint32_t, AI_GAMETRACKER_PTR));
    }
}

/* 8C0A3F00: trigger track-reset state (7) if a racer stays airborne too long. */
PORT(8c0a3f00) {
    ENTER(0x8C0A3F00u);
    uint32_t racer = c->r[4];
    uint32_t inst = c->r[5];
    int32_t state = *VIEW(int32_t, ai_state_ptr(*VIEW(int32_t, racer)));
    if (state != 0 && state != 3 && state != 6 && state != 7 &&
        *VIEW(int16_t, racer + 0x82u) > 128) {
        b5_call3(c, 0x8C0A0F80u, racer, inst, 7u);
    }
}

/* 8C0A3F60: poll held item callback to decide whether an AI racer fires it. */
PORT(8c0a3f60) {
    ENTER(0x8C0A3F60u);
    uint32_t racer = c->r[4];
    uint32_t buttons_ptr = c->r[6];

    uint32_t item = *VIEW(uint32_t, *VIEW(uint32_t, racer + 0x100u) + 8u);
    if (item == 0) {
        return;
    }
    uint32_t obj = *VIEW(uint32_t, item + 16u);
    if (obj == 0) {
        return;
    }
    uint32_t fn = *VIEW(uint32_t, obj + 52u);
    if (fn == 0) {
        return;
    }

    int32_t res = (int32_t)b5_call4(c, fn, 0u, *VIEW(uint32_t, AI_GAMETRACKER_PTR), 2009u, racer);
    if (res != 0) {
        *EDIT(uint32_t, buttons_ptr) = *VIEW(uint32_t, buttons_ptr) | *VIEW(uint32_t, AI_BTN_FIRE);
        if (res < 0) {
            *EDIT(int32_t, AI_PAD_OUT + 16u) = 128;
        }
    }
}

/* 8C0A3FE0: decide whether a racer takes an alternate branch spline. */
PORT(8c0a3fe0) {
    ENTER(0x8C0A3FE0u);
    FRAME(28);
    int32_t path_idx = (int32_t)c->r[4];
    uint32_t racer = c->r[5];
    if (path_idx <= 0 || path_idx >= *VIEW(int32_t, AI_PATH_COUNT) || racer == 0) {
        b5_call0(c, B5_GAMEPAD_CLEAR);
    }

    if (b5_call0(c, 0x8C08CE40u) != 0 ||
        *VIEW(uint32_t, *VIEW(uint32_t, AI_GAMETRACKER_PTR) + 0x18110u) != 0) {
        c->r[0] = 0;
        return;
    }

    uint32_t tr = ai_path_ptr(*VIEW(int32_t, racer + 0xC0u)) + 32u +
                  (uint32_t)(*VIEW(int32_t, racer) * 24);
    if (*VIEW(int32_t, racer + 4u) < 0) {
        uint32_t lead = b5_call1(c, 0x8C0ADCC0u, 0u);
        if (b5_call2(c, 0x8C0A34C0u, lead, 7u) != 0) {
            int32_t rnd = (int32_t)b5_call0(c, 0x8C084FA0u);
            int32_t rmod = rnd - ((rnd < 0 ? (rnd + 31) : rnd) & ~31);
            if (rmod <= 2) {
                c->r[0] = 0;
                return;
            }
        }
    }

    if (*VIEW(uint32_t, ai_path_ptr(path_idx) + 24u) == 0) {
        c->r[0] = 0;
        return;
    }
    if (*VIEW(int32_t, racer + 4u) >= 0 &&
        *VIEW(int32_t, ai_state_ptr(*VIEW(int32_t, racer)) + 12u) > 0) {
        c->r[0] = 0;
        return;
    }

    if (*VIEW(int16_t, tr + 0u) == *VIEW(int16_t, tr + 12u)) {
        c->r[0] = (*VIEW(int32_t, racer + 0xC4u) == path_idx) ? 1u : 0u;
        return;
    }

    uint32_t take = b5_call2(c, 0x8C0A34C0u, racer, 0u);
    uint32_t dbg = *VIEW(uint32_t, AI_DEBUG_FLAGS);
    if ((dbg & 1u) != 0) {
        take = 0u;
    } else if ((dbg & 2u) != 0) {
        take = 1u;
    }
    if (take != 0) {
        *EDIT(int32_t, racer + 0xC4u) = path_idx;
    }
    c->r[0] = take;
}

/* 8C0A4160: advance or back up one racer's spline tracker on path_idx and return squared distance. */
PORT(8c0a4160) {
    ENTER(0x8C0A4160u);
    FRAME(148);
    UNSET_ROOM(IN_FRAME(8), 140);
    uint32_t racer = c->r[4];
    int32_t path_idx = (int32_t)c->r[5];

    if (path_idx < 0 || path_idx >= *VIEW(int32_t, AI_PATH_COUNT) || racer == 0) {
        b5_call0(c, B5_GAMEPAD_CLEAR);
    }

    uint32_t p_entry = ai_path_ptr(path_idx);
    uint32_t sp = *VIEW(uint32_t, p_entry);
    uint32_t tr = p_entry + 32u + (uint32_t)(*VIEW(int32_t, racer) * 24);
    if (sp == 0) {
        b5_call0(c, B5_GAMEPAD_CLEAR);
    }

    uint32_t fwd_pos_addr = IN_FRAME(8);
    uint32_t bwd_pos_addr = IN_FRAME(16);
    uint32_t fwd_key_addr = IN_FRAME(48);
    uint32_t bwd_key_addr = IN_FRAME(52);

    int16_t cur_node = *VIEW(int16_t, tr + 0u);
    if (cur_node == -1) {
        *EDIT(int16_t, tr + 12u) = -1;
        *EDIT(int16_t, tr + 14u) = *VIEW(int16_t, tr + 2u);
        uint32_t rinst = *VIEW(uint32_t, racer + 8u);
        uint32_t pt = b5_call3(c, 0x8C09E0C0u, sp, rinst + 88u, tr);
        *EDIT(int16_t, tr + 4u) = *VIEW(int16_t, pt + 0u);
        *EDIT(int16_t, tr + 6u) = *VIEW(int16_t, pt + 2u);
        *EDIT(int16_t, tr + 8u) = *VIEW(int16_t, pt + 4u);
        int32_t base = (int32_t)b5_call2(c, 0x8C09CD00u, sp, (uint32_t)(int32_t)*VIEW(int16_t, tr + 0u));
        *EDIT(int32_t, tr + 16u) = (int32_t)(*VIEW(uint32_t, tr) >> 17) + base;
    } else {
        int32_t spd = *VIEW(int32_t, racer + 0x64u);
        int32_t step = ((spd + (spd < 0 ? 63 : 0)) >> 6) + 1;

        *EDIT(uint32_t, IN_FRAME(0)) = 0;
        *EDIT(uint32_t, IN_FRAME(4)) = 0;
        b5_call4(c, 0x8C0A4A00u, sp, tr, (uint32_t)step, fwd_key_addr);
        b5_call3(c, 0x8C09EE60u, sp, fwd_key_addr, fwd_pos_addr);

        *EDIT(uint32_t, IN_FRAME(0)) = 0;
        *EDIT(uint32_t, IN_FRAME(4)) = 0;
        b5_call4(c, 0x8C0A4A00u, sp, tr, (uint32_t)(-step), bwd_key_addr);
        b5_call3(c, 0x8C09EE60u, sp, bwd_key_addr, bwd_pos_addr);

        uint32_t rinst = *VIEW(uint32_t, racer + 8u);
        int32_t rx = *VIEW(int16_t, rinst + 0x58u);
        int32_t ry = *VIEW(int16_t, rinst + 0x5Au);

        int32_t fx = rx - *VIEW(int16_t, fwd_pos_addr + 0u);
        int32_t fy = ry - *VIEW(int16_t, fwd_pos_addr + 2u);
        int32_t cx = rx - *VIEW(int16_t, tr + 4u);
        int32_t cy = ry - *VIEW(int16_t, tr + 6u);
        int32_t fwd_d2 = fx * fx + fy * fy;
        int32_t cur_d2 = cx * cx + cy * cy;

        int32_t chosen = step;
        if (fwd_d2 >= cur_d2) {
            int32_t bx = rx - *VIEW(int16_t, bwd_pos_addr + 0u);
            int32_t by = ry - *VIEW(int16_t, bwd_pos_addr + 2u);
            int32_t bwd_d2 = bx * bx + by * by;
            chosen = (cur_d2 > bwd_d2) ? -step : 0;
        }

        if (chosen != 0) {
            *EDIT(int32_t, racer + 0xC8u) = 1;
            if (chosen >= 0) {
                int32_t streak = *VIEW(int32_t, tr + 20u);
                *EDIT(int32_t, tr + 20u) = (streak >= 0) ? (streak + 1) : 0;
                *EDIT(int16_t, tr + 12u) = *VIEW(int16_t, tr + 0u);
                *EDIT(int16_t, tr + 14u) = *VIEW(int16_t, tr + 2u);
                *EDIT(int16_t, tr + 0u) = *VIEW(int16_t, fwd_key_addr + 0u);
                *EDIT(int16_t, tr + 2u) = *VIEW(int16_t, fwd_key_addr + 2u);
                *EDIT(int16_t, tr + 4u) = *VIEW(int16_t, fwd_pos_addr + 0u);
                *EDIT(int16_t, tr + 6u) = *VIEW(int16_t, fwd_pos_addr + 2u);
                *EDIT(int16_t, tr + 8u) = *VIEW(int16_t, fwd_pos_addr + 4u);
                *EDIT(int16_t, tr + 10u) = *VIEW(int16_t, fwd_pos_addr + 6u);

                if (path_idx != 0 && path_idx == *VIEW(int32_t, racer + 0xC0u) &&
                    *VIEW(int16_t, tr + 0u) >= *VIEW(int16_t, sp + 4u) - 2) {
                    uint32_t main_tr = AI_PATHS_BASE + 32u + (uint32_t)(*VIEW(int32_t, racer) * 24);
                    *EDIT(int16_t, main_tr + 0u) = *VIEW(int16_t, p_entry + 16u);
                    *EDIT(uint32_t, main_tr) = *VIEW(uint32_t, main_tr) & 0x0001FFFFu;
                    b5_call3(c, 0x8C09EE60u, *VIEW(uint32_t, AI_PATHS_BASE), main_tr, main_tr + 4u);
                    int32_t dist = *VIEW(int32_t, p_entry + 8u) + 1;
                    *EDIT(int32_t, main_tr + 20u) = 0;
                    *EDIT(int32_t, main_tr + 16u) = dist;
                    *EDIT(int32_t, racer + 0xD0u) = dist;
                    *EDIT(int32_t, racer + 0xC0u) = 0;
                    *EDIT(int32_t, racer + 0xCCu) =
                        dist + *VIEW(int32_t, racer + 0xD4u) * *VIEW(int32_t, AI_PATHS_BASE + 20u);
                    *EDIT(int32_t, racer + 0xC4u) = -1;
                    c->r[0] = 0x7FFFFFFFu;
                    return;
                }
            } else {
                int32_t streak = *VIEW(int32_t, tr + 20u);
                *EDIT(int32_t, tr + 20u) = (streak <= 0) ? (streak - 1) : 0;
                *EDIT(int16_t, tr + 12u) = *VIEW(int16_t, tr + 0u);
                *EDIT(int16_t, tr + 14u) = *VIEW(int16_t, tr + 2u);
                *EDIT(int16_t, tr + 0u) = *VIEW(int16_t, bwd_key_addr + 0u);
                *EDIT(int16_t, tr + 2u) = *VIEW(int16_t, bwd_key_addr + 2u);
                *EDIT(int16_t, tr + 4u) = *VIEW(int16_t, bwd_pos_addr + 0u);
                *EDIT(int16_t, tr + 6u) = *VIEW(int16_t, bwd_pos_addr + 2u);
                *EDIT(int16_t, tr + 8u) = *VIEW(int16_t, bwd_pos_addr + 4u);
                *EDIT(int16_t, tr + 10u) = *VIEW(int16_t, bwd_pos_addr + 6u);

                if (path_idx != 0 && path_idx == *VIEW(int32_t, racer + 0xC0u) &&
                    *VIEW(int16_t, tr + 0u) <= 1) {
                    uint32_t main_tr = AI_PATHS_BASE + 32u + (uint32_t)(*VIEW(int32_t, racer) * 24);
                    *EDIT(int16_t, main_tr + 0u) = *VIEW(int16_t, p_entry + 12u);
                    *EDIT(uint32_t, main_tr) = *VIEW(uint32_t, main_tr) & 0x0001FFFFu;
                    b5_call3(c, 0x8C09EE60u, *VIEW(uint32_t, AI_PATHS_BASE), main_tr, main_tr + 4u);
                    int32_t dist = *VIEW(int32_t, p_entry + 4u);
                    *EDIT(int32_t, main_tr + 16u) = dist;
                    *EDIT(int32_t, main_tr + 20u) = 0;
                    *EDIT(int32_t, racer + 0xD0u) = dist;
                    *EDIT(int32_t, racer + 0xC0u) = 0;
                    *EDIT(int32_t, racer + 0xCCu) =
                        dist + *VIEW(int32_t, racer + 0xD4u) * *VIEW(int32_t, AI_PATHS_BASE + 20u);
                    *EDIT(int32_t, racer + 0xC4u) = -1;
                    c->r[0] = 0x7FFFFFFFu;
                    return;
                }
            }
            *EDIT(int32_t, tr + 16u) = *VIEW(int32_t, tr + 16u) + chosen;
        }
    }

    uint32_t rinst = *VIEW(uint32_t, racer + 8u);
    int16_t dx = (int16_t)(*VIEW(int16_t, tr + 4u) - *VIEW(int16_t, rinst + 0x58u));
    int16_t dy = (int16_t)(*VIEW(int16_t, tr + 6u) - *VIEW(int16_t, rinst + 0x5Au));
    int16_t dz = (int16_t)(*VIEW(int16_t, tr + 8u) - *VIEW(int16_t, rinst + 0x5Cu));
    c->r[0] = (uint32_t)((int32_t)dx * dx + (int32_t)dy * dy + (int32_t)dz * dz);
}

/* 8C0A4600: compute race progress adjusted for wrong-way lap flag. */
PORT(8c0a4600) {
    ENTER(0x8C0A4600u);
    uint32_t racer = c->r[4];
    int32_t lap_len = *VIEW(int32_t, AI_PATHS_BASE + 20u);
    c->r[0] = (uint32_t)(*VIEW(int32_t, racer + 0xCCu) - *VIEW(int32_t, racer + 0xD8u) * lap_len);
}

/* 8C0A4640: update spline progress, path selection, and lap transitions for one racer. */
PORT(8c0a4640) {
    ENTER(0x8C0A4640u);
    FRAME(48);
    uint32_t racer = c->r[4];
    int32_t best_path = *VIEW(int32_t, racer + 0xC0u);
    if (*VIEW(uint32_t, AI_PATHS_BASE) == 0) {
        return;
    }

    if (*VIEW(int32_t, ai_state_ptr(*VIEW(int32_t, racer))) != 3) {
        int32_t best_dist2 = 0x7FFFFFFF;
        int32_t kept_alt = 0;
        *EDIT(int32_t, racer + 0xC8u) = 0;
        int32_t best_pos = -1;
        int32_t pcnt = *VIEW(int32_t, AI_PATH_COUNT);
        if (pcnt > 0) {
            int32_t i = 0;
            for (;;) {
                uint32_t p_entry = ai_path_ptr(i);
                int32_t cur_track_pos = *VIEW(int32_t, racer + 0xD0u);
                if (i == 0 || (cur_track_pos >= *VIEW(int32_t, p_entry + 4u) - 16 &&
                               cur_track_pos <= *VIEW(int32_t, p_entry + 8u))) {
                    if (i == *VIEW(int32_t, racer + 0xC4u)) {
                        kept_alt = 1;
                    }
                    int32_t d2 = (int32_t)b5_call2(c, 0x8C0A4160u, racer, (uint32_t)i);
                    int32_t p_start = *VIEW(int32_t, p_entry + 4u);
                    int32_t p_span = *VIEW(int32_t, p_entry + 8u) - p_start;
                    uint32_t tr = p_entry + 32u + (uint32_t)(*VIEW(int32_t, racer) * 24);
                    int32_t q = b5_sdiv(c, *VIEW(int32_t, tr + 16u) * p_span,
                                        *VIEW(int32_t, p_entry + 20u));
                    int32_t pos = q + p_start;
                    if (d2 < best_dist2) {
                        best_dist2 = d2;
                        best_path = i;
                        best_pos = pos;
                    }
                } else if (i > 0) {
                    uint32_t tr = p_entry + 32u + (uint32_t)(*VIEW(int32_t, racer) * 24);
                    *EDIT(int16_t, tr + 0u) = -1;
                    if (*VIEW(int32_t, racer + 0xC4u) == i &&
                        cur_track_pos - 32 > *VIEW(int32_t, p_entry + 4u)) {
                        *EDIT(int32_t, racer + 0xC4u) = -1;
                    }
                }
                i++;
                if (i >= *VIEW(int32_t, AI_PATH_COUNT)) {
                    break;
                }
                SPEND(74);
            }
        }

        if (best_pos != -1) {
            *EDIT(int32_t, racer + 0xD0u) = best_pos;
            *EDIT(int32_t, racer + 0xCCu) =
                best_pos + *VIEW(int32_t, racer + 0xD4u) * *VIEW(int32_t, AI_PATHS_BASE + 20u);
        }

        int32_t rid = *VIEW(int32_t, racer);
        uint32_t main_tr = AI_PATHS_BASE + 32u + (uint32_t)(rid * 24);
        if (kept_alt != 0 && *VIEW(int32_t, racer + 0xC4u) >= 0) {
            int32_t alt = *VIEW(int32_t, racer + 0xC4u);
            *EDIT(int32_t, racer + 0xC0u) = alt;
            uint32_t alt_entry = ai_path_ptr(alt);
            if (*VIEW(int16_t, main_tr + 0u) < *VIEW(int32_t, alt_entry + 12u)) {
                *EDIT(int16_t, main_tr + 0u) = *VIEW(int16_t, alt_entry + 12u);
                *EDIT(uint32_t, main_tr) = *VIEW(uint32_t, main_tr) & 0x0001FFFFu;
                b5_call3(c, 0x8C09EE60u, *VIEW(uint32_t, AI_PATHS_BASE), main_tr, main_tr + 4u);
                *EDIT(int32_t, main_tr + 16u) = *VIEW(int32_t, alt_entry + 4u);
                *EDIT(int32_t, main_tr + 20u) = 0;
            }
        } else if (*VIEW(int32_t, ai_state_ptr(rid)) == 5) {
            uint32_t best_entry = ai_path_ptr(best_path);
            if (best_path != *VIEW(int32_t, racer + 0xC0u) &&
                *VIEW(int16_t, main_tr + 0u) < *VIEW(int32_t, best_entry + 12u)) {
                *EDIT(int16_t, main_tr + 0u) = *VIEW(int16_t, best_entry + 12u);
                *EDIT(uint32_t, main_tr) = *VIEW(uint32_t, main_tr) & 0x0001FFFFu;
                b5_call3(c, 0x8C09EE60u, *VIEW(uint32_t, AI_PATHS_BASE), main_tr, main_tr + 4u);
                *EDIT(int32_t, main_tr + 16u) = *VIEW(int32_t, best_entry + 4u);
                *EDIT(int32_t, main_tr + 20u) = 0;
            }
            *EDIT(int32_t, racer + 0xC0u) = best_path;
        } else {
            uint32_t best_entry = ai_path_ptr(best_path);
            uint32_t best_tr = best_entry + 32u + (uint32_t)(rid * 24);
            if (*VIEW(int32_t, racer + 0xC0u) == 0 &&
                *VIEW(int32_t, best_tr + 20u) > 0 &&
                (ai_div4_trunc(*VIEW(int32_t, best_entry + 20u)) <= *VIEW(int32_t, best_tr + 16u) ||
                 *VIEW(int32_t, main_tr + 20u) < 0)) {
                if (best_path != 0) {
                    *EDIT(int32_t, racer + 0xC4u) = best_path;
                }
                *EDIT(int32_t, racer + 0xC0u) = best_path;
            } else {
                *EDIT(int32_t, racer + 0xC0u) = 0;
            }
        }
    }

    uint32_t gt = *VIEW(uint32_t, AI_GAMETRACKER_PTR);
    if ((uint16_t)(*VIEW(int16_t, gt + 0x18100u) - 10) <= 2u) {
        return;
    }

    uint32_t tr = b5_call1(c, 0x8C0A5180u, racer);
    int32_t lap_len = *VIEW(int32_t, AI_PATHS_BASE + 20u);
    if (*VIEW(int32_t, racer + 0xCCu) >= lap_len * (*VIEW(int32_t, racer + 0xD4u) + 1)) {
        int32_t wrong_way = *VIEW(int32_t, racer + 0xD8u);
        if (wrong_way == 0) {
            uint32_t lead = b5_call1(c, 0x8C0ADCC0u, 0u);
            uint32_t race_info = b5_call0(c, 0x8C0889E0u);
            gt = *VIEW(uint32_t, AI_GAMETRACKER_PTR);
            int32_t now = *VIEW(int32_t, gt + 0x17DCCu);
            int32_t lap_time = now - *VIEW(int32_t, racer + 0xE8u);
            *EDIT(int32_t, racer + 0xE8u) = lap_time;
            if (lap_time < *VIEW(int32_t, racer + 0xECu)) {
                *EDIT(int32_t, racer + 0xECu) = lap_time;
            }
            int32_t lap_num = *VIEW(int32_t, racer + 0xD4u);
            int32_t lap_slot = lap_num - ((lap_num < 0 ? (lap_num + 3) : lap_num) & ~3);
            *EDIT(int32_t, racer + 0xF0u + (uint32_t)(lap_slot << 2)) = *VIEW(int32_t, racer + 0xE8u);
            *EDIT(int32_t, racer + 0xE8u) = now;
            int32_t next_lap = lap_num + 1;
            *EDIT(int32_t, racer + 0xD4u) = next_lap;
            if (next_lap == (int32_t)*VIEW(int16_t, race_info + 0x434u) - 1) {
                b5_call2(c, 0x8C08AA40u, *VIEW(uint32_t, racer), 60u);
            }
            b5_call2(c, 0x8C09CBC0u, *VIEW(uint32_t, racer), (uint32_t)next_lap);
            if (*VIEW(int32_t, racer + 4u) >= 0) {
                *EDIT(uint32_t, lead + 0x170u) = 0;
                *EDIT(uint32_t, lead + 0x198u) = 0;
                *EDIT(uint32_t, lead + 0x19Cu) = 0;
                *EDIT(uint32_t, lead + 0x1A0u) = 0;
            }
        }
        *EDIT(int32_t, racer + 0xD8u) = 0;
        int32_t adj = *VIEW(int32_t, tr + 16u) - *VIEW(int32_t, AI_PATHS_BASE + 20u);
        *EDIT(int32_t, tr + 16u) = adj;
        *EDIT(int32_t, racer + 0xD0u) = adj;
    }

    if (*VIEW(int32_t, racer + 4u) >= 0 && *VIEW(int32_t, racer + 0xD0u) < 0) {
        int32_t adj = *VIEW(int32_t, tr + 16u) + *VIEW(int32_t, AI_PATHS_BASE + 20u);
        *EDIT(int32_t, tr + 16u) = adj;
        *EDIT(int32_t, racer + 0xD0u) = adj;
        *EDIT(int32_t, racer + 0xD8u) = 1;
    }
}

/* 8C0A4A00: advance or rewind a spline key by delta units, optionally following branch callbacks. */
PORT(8c0a4a00) {
    ENTER(0x8C0A4A00u);
    uint32_t cb_arg = *VIEW(uint32_t, c->r[15] + 0u);
    uint32_t cb_fn = *VIEW(uint32_t, c->r[15] + 4u);
    FRAME(72);

    uint32_t sp = c->r[4];
    uint32_t src_key = c->r[5];
    int32_t delta = (int32_t)c->r[6];
    uint32_t dst_key = c->r[7];

    int is_main = (sp == *VIEW(uint32_t, AI_PATHS_BASE));
    int32_t chosen_branch = -1;
    if (sp == 0) {
        b5_call0(c, B5_GAMEPAD_CLEAR);
    }

    *EDIT(int16_t, src_key + 2u) = (int16_t)(*VIEW(int16_t, src_key + 2u) & 0xFFFE);
    *EDIT(int16_t, dst_key + 0u) = *VIEW(int16_t, src_key + 0u);
    int16_t frac_w = *VIEW(int16_t, src_key + 2u);
    *EDIT(int16_t, dst_key + 2u) = frac_w;

    if (delta > 0) {
        if (is_main && cb_fn != 0) {
            int32_t src_node = (int32_t)*VIEW(int16_t, src_key + 0u);
            uint32_t node_ptr = *VIEW(uint32_t, sp) + (uint32_t)(src_node * 40);
            int32_t rem = (int32_t)*VIEW(int16_t, node_ptr) -
                          (int32_t)((uint16_t)*VIEW(int16_t, src_key + 2u) >> 1);
            if (rem <= delta && *VIEW(int32_t, AI_PATH_COUNT) > 1) {
                int32_t p = 1;
                for (;;) {
                    int32_t num_nodes = (int32_t)*VIEW(int16_t, sp + 4u);
                    int32_t next_node = (int32_t)*VIEW(int16_t, src_key + 0u) + 1;
                    int32_t q = b5_sdiv(c, next_node, num_nodes);
                    if (next_node - q * num_nodes == *VIEW(int32_t, ai_path_ptr(p) + 12u)) {
                        if (b5_call2(c, cb_fn, (uint32_t)p, cb_arg) != 0) {
                            chosen_branch = p;
                        }
                    }
                    p++;
                    if (p >= *VIEW(int32_t, AI_PATH_COUNT)) {
                        break;
                    }
                    SPEND(37);
                }
            }
        }

        if (chosen_branch != -1) {
            int32_t src_node = (int32_t)*VIEW(int16_t, src_key + 0u);
            uint32_t node_ptr = *VIEW(uint32_t, sp) + (uint32_t)(src_node * 40);
            int32_t rem = (int32_t)*VIEW(int16_t, node_ptr) -
                          (int32_t)((uint16_t)*VIEW(int16_t, src_key + 2u) >> 1);
            sp = *VIEW(uint32_t, ai_path_ptr(chosen_branch));
            *EDIT(int16_t, dst_key + 0u) = 0;
            *EDIT(int16_t, dst_key + 2u) = 0;
            delta -= rem;
        }

        for (;;) {
            int32_t node = (int32_t)*VIEW(int16_t, dst_key + 0u);
            uint32_t node_ptr = *VIEW(uint32_t, sp) + (uint32_t)(node * 40);
            int32_t node_len = (int32_t)*VIEW(int16_t, node_ptr);
            int16_t raw = *VIEW(int16_t, dst_key + 2u);
            int32_t frac = (int32_t)((uint16_t)raw >> 1);
            if (frac + delta < node_len) {
                break;
            }
            SPEND(64);
            delta -= (node_len - frac);
            *EDIT(int16_t, dst_key + 2u) = (int16_t)(raw & 1);
            if (node == (int32_t)*VIEW(int16_t, sp + 4u) - 1) {
                if (is_main) {
                    *EDIT(int16_t, dst_key + 0u) = 0;
                } else if (cb_fn == 0) {
                    *EDIT(int16_t, dst_key + 2u) =
                        (int16_t)((raw & 1) | ((node_len + node_len) - 2));
                    c->r[0] = sp;
                    return;
                } else {
                    int32_t idx = (int32_t)b5_call1(c, 0x8C0A5980u, sp);
                    sp = *VIEW(uint32_t, AI_PATHS_BASE);
                    *EDIT(int16_t, dst_key + 0u) = *VIEW(int16_t, ai_path_ptr(idx) + 16u);
                    *EDIT(int16_t, dst_key + 2u) = (int16_t)(*VIEW(int16_t, dst_key + 2u) & 1);
                }
            } else {
                *EDIT(int16_t, dst_key + 0u) = (int16_t)(node + 1);
            }
        }
    } else {
        if ((int32_t)((uint16_t)frac_w >> 1) + delta < 0) {
            for (;;) {
                int32_t node = (int32_t)*VIEW(int16_t, dst_key + 0u);
                int16_t raw = *VIEW(int16_t, dst_key + 2u);
                delta += (int32_t)((uint16_t)raw >> 1) + 1;
                if (node == 0) {
                    if (is_main) {
                        int16_t last = (int16_t)(*VIEW(int16_t, sp + 4u) - 1);
                        *EDIT(int16_t, dst_key + 0u) = last;
                        uint32_t nptr = *VIEW(uint32_t, sp) + (uint32_t)((int32_t)last * 40);
                        int32_t nlen = (int32_t)*VIEW(int16_t, nptr);
                        *EDIT(int16_t, dst_key + 2u) =
                            (int16_t)((raw & 1) | ((nlen + nlen) - 2));
                    } else if (cb_fn == 0) {
                        SPEND(57);
                        *EDIT(int16_t, dst_key + 2u) = (int16_t)(raw & 1);
                        c->r[0] = sp;
                        return;
                    } else {
                        int32_t idx = (int32_t)b5_call1(c, 0x8C0A5980u, sp);
                        sp = *VIEW(uint32_t, AI_PATHS_BASE);
                        *EDIT(int16_t, dst_key + 0u) = *VIEW(int16_t, ai_path_ptr(idx) + 12u);
                        *EDIT(int16_t, dst_key + 2u) = (int16_t)(*VIEW(int16_t, dst_key + 2u) & 1);
                    }
                } else {
                    int16_t prev = (int16_t)(node - 1);
                    *EDIT(int16_t, dst_key + 0u) = prev;
                    uint32_t nptr = *VIEW(uint32_t, sp) + (uint32_t)((int32_t)prev * 40);
                    int32_t nlen = (int32_t)*VIEW(int16_t, nptr);
                    *EDIT(int16_t, dst_key + 2u) =
                        (int16_t)((*VIEW(int16_t, dst_key + 2u) & 1) | ((nlen + nlen) - 2));
                }
                if ((int32_t)((uint16_t)*VIEW(int16_t, dst_key + 2u) >> 1) + delta >= 0) {
                    break;
                }
                SPEND(79);
            }
        }
    }

    int16_t raw = *VIEW(int16_t, dst_key + 2u);
    int32_t new_frac = (int32_t)((uint16_t)raw >> 1) + delta;
    *EDIT(int16_t, dst_key + 2u) = (int16_t)((raw & 1) | ((new_frac + new_frac) & 0xFFFF));
    c->r[0] = sp;
}

/* 8C0A4D40: project a world position onto the nearest spline path and return spline distance. */
PORT(8c0a4d40) {
    ENTER(0x8C0A4D40u);
    FRAME(96);
    uint32_t pos = c->r[4];
    uint32_t out_path = c->r[5];
    uint32_t out_key = c->r[6];
    uint32_t out_tan = c->r[7];
    if (out_path == 0 || out_tan == 0) {
        b5_call0(c, B5_GAMEPAD_CLEAR);
    }

    uint32_t best_key_addr = IN_FRAME(0);
    uint32_t tmp_key_addr = IN_FRAME(4);
    int32_t best_d2 = 0x7FFFFFFF;
    int32_t best_idx = 0;
    uint32_t best_sp = 0;

    int32_t i = *VIEW(int32_t, AI_PATH_COUNT) - 1;
    if (i != -1) {
        for (;;) {
            uint32_t sp = *VIEW(uint32_t, ai_path_ptr(i));
            uint32_t pt = b5_call3(c, 0x8C09E0C0u, sp, pos, tmp_key_addr);
            int32_t dx = ((int32_t)*VIEW(int16_t, pos + 0u) - (int32_t)*VIEW(int16_t, pt + 0u)) >> 8;
            int32_t dy = ((int32_t)*VIEW(int16_t, pos + 2u) - (int32_t)*VIEW(int16_t, pt + 2u)) >> 8;
            int32_t dz = ((int32_t)*VIEW(int16_t, pos + 4u) - (int32_t)*VIEW(int16_t, pt + 4u)) >> 8;
            int32_t d2 = dx * dx + dy * dy + dz * dz;
            if (d2 <= best_d2) {
                best_d2 = d2;
                *EDIT(int16_t, best_key_addr + 0u) = *VIEW(int16_t, tmp_key_addr + 0u);
                *EDIT(int16_t, best_key_addr + 2u) = *VIEW(int16_t, tmp_key_addr + 2u);
                best_idx = i;
                best_sp = sp;
            }
            i--;
            if (i == -1) {
                break;
            }
            SPEND(59);
        }
    }

    *EDIT(int32_t, out_path) = best_idx;
    *EDIT(int16_t, out_key + 0u) = *VIEW(int16_t, best_key_addr + 0u);
    *EDIT(int16_t, out_key + 2u) = *VIEW(int16_t, best_key_addr + 2u);
    b5_call3(c, 0x8C09DE40u, out_tan, best_sp, best_key_addr);
    if (*VIEW(int16_t, out_tan + 0u) == 0 &&
        *VIEW(int16_t, out_tan + 2u) == 0 &&
        *VIEW(int16_t, out_tan + 4u) == 0) {
        b5_call0(c, B5_GAMEPAD_CLEAR);
    }

    int32_t base = (int32_t)b5_call2(c, 0x8C09CD00u, best_sp,
                                     (uint32_t)(int32_t)*VIEW(int16_t, best_key_addr + 0u));
    c->r[0] = (uint32_t)((int32_t)(*VIEW(uint32_t, best_key_addr) >> 17) + base);
}

/* 8C0A4EC0: find racers on path_idx within [min_dist, max_dist], tracking newly entered slots. */
PORT(8c0a4ec0) {
    ENTER(0x8C0A4EC0u);
    uint32_t new_arr = *VIEW(uint32_t, c->r[15] + 0u);
    FRAME(52);
    int32_t path_idx = (int32_t)c->r[4];
    int32_t min_dist = (int32_t)c->r[5];
    int32_t max_dist = (int32_t)c->r[6];
    uint32_t cur_arr = c->r[7];

    if (path_idx < 0 || path_idx >= *VIEW(int32_t, AI_PATH_COUNT) || cur_arr == 0) {
        b5_call0(c, B5_GAMEPAD_CLEAR);
    }

    int32_t count = 0;
    uint32_t racers = b5_call0(c, 0x8C0ADD00u);
    int32_t i = 0;
    for (;;) {
        uint32_t prev = *VIEW(uint32_t, cur_arr + (uint32_t)(i * 4));
        *EDIT(uint32_t, cur_arr + (uint32_t)(i * 4)) = 0;
        *EDIT(uint32_t, new_arr + (uint32_t)(i * 4)) = 0;
        uint32_t r = *VIEW(uint32_t, racers + (uint32_t)(i * 4));
        if (r != 0 && *VIEW(int32_t, r + 0xC0u) == path_idx) {
            uint32_t tr = b5_call1(c, 0x8C0A5180u, r);
            int32_t d = *VIEW(int32_t, tr + 16u);
            if (d >= min_dist && d <= max_dist) {
                *EDIT(uint32_t, cur_arr + (uint32_t)(i * 4)) =
                    (prev == 0 || prev == r) ? r : prev;
                if (prev == 0) {
                    *EDIT(uint32_t, new_arr + (uint32_t)(i * 4)) = r;
                }
                count++;
            }
        }
        i++;
        if (i > 7) {
            break;
        }
        SPEND(50);
    }
    c->r[0] = (uint32_t)count;
}

/* 8C0A4FC0: add hazard/coin/powerup counts to a spline bucket for catchup simulation. */
PORT(8c0a4fc0) {
    ENTER(0x8C0A4FC0u);
    int16_t add_pw = (int16_t)*VIEW(int32_t, c->r[15] + 0u);
    FRAME(32);
    int32_t path_idx = (int32_t)c->r[4];
    int32_t dist = (int32_t)c->r[5];
    int16_t add_haz = (int16_t)c->r[6];
    int16_t add_coin = (int16_t)c->r[7];

    if (path_idx < 0 || path_idx >= *VIEW(int32_t, AI_PATH_COUNT)) {
        b5_call0(c, B5_GAMEPAD_CLEAR);
    }
    uint32_t p_entry = ai_path_ptr(path_idx);
    int32_t bucket_len = ai_div16_trunc(*VIEW(int32_t, p_entry + 20u)) + 1;
    int32_t bucket = b5_sdiv(c, dist, bucket_len);
    if (bucket < 0) {
        bucket = 0;
    } else if (bucket > 15) {
        bucket = 15;
    }

    uint32_t slot = p_entry + 0xE0u + (uint32_t)(bucket * 8);
    *EDIT(int16_t, slot + 0u) = (int16_t)(*VIEW(int16_t, slot + 0u) + add_haz);
    *EDIT(int16_t, slot + 2u) = (int16_t)(*VIEW(int16_t, slot + 2u) + add_coin);
    *EDIT(int16_t, slot + 4u) = (int16_t)(*VIEW(int16_t, slot + 4u) + add_pw);
}

/* 8C0A5080: return pointer to a racer's current spline key (offset +0 of tracker). */
PORT(8c0a5080) {
    ENTER(0x8C0A5080u);
    FRAME(16);
    uint32_t racer = c->r[4];
    int32_t path_idx = *VIEW(int32_t, racer + 0xC0u);
    if (path_idx < 0 || path_idx >= *VIEW(int32_t, AI_PATH_COUNT)) {
        b5_call0(c, B5_GAMEPAD_CLEAR);
    }
    c->r[0] = ai_path_ptr(*VIEW(int32_t, racer + 0xC0u)) + 32u +
              (uint32_t)(*VIEW(int32_t, racer) * 24);
}

/* 8C0A5100: return pointer to a racer's tracked spline world position (offset +4 of tracker). */
PORT(8c0a5100) {
    ENTER(0x8C0A5100u);
    FRAME(16);
    uint32_t racer = c->r[4];
    int32_t path_idx = *VIEW(int32_t, racer + 0xC0u);
    if (path_idx < 0 || path_idx >= *VIEW(int32_t, AI_PATH_COUNT)) {
        b5_call0(c, B5_GAMEPAD_CLEAR);
    }
    c->r[0] = ai_path_ptr(*VIEW(int32_t, racer + 0xC0u)) + 36u +
              (uint32_t)(*VIEW(int32_t, racer) * 24);
}

/* 8C0A5180: return pointer to a racer's full spline tracker struct. */
PORT(8c0a5180) {
    ENTER(0x8C0A5180u);
    FRAME(16);
    uint32_t racer = c->r[4];
    int32_t path_idx = *VIEW(int32_t, racer + 0xC0u);
    if (path_idx < 0 || path_idx >= *VIEW(int32_t, AI_PATH_COUNT)) {
        b5_call0(c, B5_GAMEPAD_CLEAR);
    }
    c->r[0] = ai_path_ptr(*VIEW(int32_t, racer + 0xC0u)) + 32u +
              (uint32_t)(*VIEW(int32_t, racer) * 24);
}

/* 8C0A5200: return wrong-way count for a racer (0 in battle arenas or while reversing). */
PORT(8c0a5200) {
    ENTER(0x8C0A5200u);
    FRAME(16);
    uint32_t racer = c->r[4];
    int32_t path_idx = *VIEW(int32_t, racer + 0xC0u);
    if (path_idx < 0 || path_idx >= *VIEW(int32_t, AI_PATH_COUNT)) {
        b5_call0(c, B5_GAMEPAD_CLEAR);
    }

    uint32_t streak_addr = ai_path_ptr(*VIEW(int32_t, racer + 0xC0u)) + 52u +
                           (uint32_t)(*VIEW(int32_t, racer) * 24);
    uint32_t gt = *VIEW(uint32_t, AI_GAMETRACKER_PTR);
    if ((uint16_t)(*VIEW(int16_t, gt + 0x18100u) - 10) <= 2u ||
        *VIEW(int16_t, racer + 0x84u) != 0) {
        *EDIT(int32_t, streak_addr) = 0;
        c->r[0] = 0;
        return;
    }
    c->r[0] = (uint32_t)(-*VIEW(int32_t, streak_addr));
}

/* 8C0A52C0: return the main track spline pointer. */
PORT(8c0a52c0) {
    ENTER(0x8C0A52C0u);
    c->r[0] = *VIEW(uint32_t, AI_PATHS_BASE);
}

/* 8C0A52E0: return the spline pointer for path_idx. */
PORT(8c0a52e0) {
    ENTER(0x8C0A52E0u);
    FRAME(16);
    int32_t path_idx = (int32_t)c->r[4];
    if (path_idx < 0 || path_idx >= *VIEW(int32_t, AI_PATH_COUNT)) {
        b5_call0(c, B5_GAMEPAD_CLEAR);
    }
    c->r[0] = *VIEW(uint32_t, ai_path_ptr(path_idx));
}

/* 8C0A53A0: map a spline key on path_idx onto main-track progress units. */
PORT(8c0a53a0) {
    ENTER(0x8C0A53A0u);
    FRAME(28);
    int32_t path_idx = (int32_t)c->r[4];
    uint32_t key = c->r[5];
    if (path_idx < 0 || path_idx >= *VIEW(int32_t, AI_PATH_COUNT)) {
        b5_call0(c, B5_GAMEPAD_CLEAR);
    }
    uint32_t p_entry = ai_path_ptr(path_idx);
    int32_t p_start = *VIEW(int32_t, p_entry + 4u);
    int32_t p_span = *VIEW(int32_t, p_entry + 8u) - p_start;
    int32_t base = (int32_t)b5_call2(c, 0x8C09CD00u, *VIEW(uint32_t, p_entry),
                                     (uint32_t)(int32_t)*VIEW(int16_t, key + 0u));
    int32_t frac = (int32_t)((uint16_t)*VIEW(int16_t, key + 2u) >> 1);
    int32_t q = b5_sdiv(c, (frac + base) * p_span, *VIEW(int32_t, p_entry + 20u));
    c->r[0] = (uint32_t)(p_start + q);
}

/* 8C0A5440: precompute spline node curvature weights and return total spline length. */
PORT(8c0a5440) {
    ENTER(0x8C0A5440u);
    FRAME(76);
    uint32_t sp = c->r[4];
    int32_t path_idx = (int32_t)b5_call1(c, 0x8C0A5980u, sp);
    if (sp == 0) {
        b5_call0(c, B5_GAMEPAD_CLEAR);
    }
    if ((*VIEW(int8_t, sp + 7u) & 8) != 0) {
        c->r[0] = 0;
        return;
    }

    int32_t total_len = (int32_t)b5_call2(c, 0x8C09F4A0u, sp, 128u);
    int32_t num_nodes = (int32_t)*VIEW(int16_t, sp + 4u);
    uint32_t nodes = *VIEW(uint32_t, sp);
    uint32_t end_ptr = nodes + (uint32_t)(num_nodes * 40);
    uint32_t last_node = end_ptr - 40u;

    if (path_idx != 0) {
        total_len -= (int32_t)*VIEW(int16_t, last_node);
        *EDIT(int16_t, last_node) = 1;
    } else {
        *EDIT(uint32_t, nodes + 0x14u) = *VIEW(uint32_t, end_ptr - 0x20u);
        *EDIT(uint32_t, nodes + 0x18u) = *VIEW(uint32_t, end_ptr - 0x1Cu);
        *EDIT(uint32_t, nodes + 0x1Cu) = *VIEW(uint32_t, end_ptr - 0x18u);
        *EDIT(uint32_t, nodes + 0x08u) = *VIEW(uint32_t, nodes + 0x3Cu);
        *EDIT(uint32_t, nodes + 0x0Cu) = *VIEW(uint32_t, nodes + 0x40u);
        *EDIT(uint32_t, nodes + 0x10u) = *VIEW(uint32_t, nodes + 0x44u);
    }

    uint32_t v0_addr = IN_FRAME(0);
    uint32_t v1_addr = IN_FRAME(8);
    uint32_t cur = nodes;
    uint32_t prev = last_node;
    uint32_t next = nodes + 40u;
    int32_t rem = num_nodes - 1;
    if (rem != -1) {
        for (;;) {
            *EDIT(int16_t, v1_addr + 0u) = (int16_t)(*VIEW(int16_t, next + 2u) - *VIEW(int16_t, cur + 2u));
            *EDIT(int16_t, v1_addr + 2u) = (int16_t)(*VIEW(int16_t, next + 4u) - *VIEW(int16_t, cur + 4u));
            *EDIT(int16_t, v1_addr + 4u) = (int16_t)(*VIEW(int16_t, next + 6u) - *VIEW(int16_t, cur + 6u));

            *EDIT(int16_t, v0_addr + 0u) = (int16_t)(*VIEW(int16_t, cur + 2u) - *VIEW(int16_t, prev + 2u));
            *EDIT(int16_t, v0_addr + 2u) = (int16_t)(*VIEW(int16_t, cur + 4u) - *VIEW(int16_t, prev + 4u));
            *EDIT(int16_t, v0_addr + 4u) = (int16_t)(*VIEW(int16_t, cur + 6u) - *VIEW(int16_t, prev + 6u));

            b5_call1(c, 0x8C0905C0u, v0_addr);
            b5_call1(c, 0x8C0905C0u, v1_addr);

            int32_t dot = (int32_t)*VIEW(int16_t, v0_addr + 0u) * (int32_t)*VIEW(int16_t, v1_addr + 0u) +
                          (int32_t)*VIEW(int16_t, v0_addr + 2u) * (int32_t)*VIEW(int16_t, v1_addr + 2u) +
                          (int32_t)*VIEW(int16_t, v0_addr + 4u) * (int32_t)*VIEW(int16_t, v1_addr + 4u);
            int16_t curv = (int16_t)((((dot >> 12) + (dot < 0 ? 1 : 0)) >> 1) + 2048);
            *EDIT(int16_t, cur + 0x26u) = curv;
            *EDIT(int16_t, prev + 0x24u) =
                (int16_t)((((int32_t)curv * (int32_t)*VIEW(int16_t, cur + 0u)) >> 12) +
                          (int32_t)*VIEW(int16_t, prev + 0u));

            prev = cur;
            cur = next;
            next = (cur == last_node) ? *VIEW(uint32_t, sp) : (cur + 40u);
            rem--;
            if (rem == -1) {
                break;
            }
            SPEND(99);
        }
    }

    c->r[0] = (uint32_t)total_len;
}

/* 8C0A5600: connect alternate branch splines to their start/end nodes on the main spline. */
PORT(8c0a5600) {
    ENTER(0x8C0A5600u);
    FRAME(116);
    if (*VIEW(uint32_t, AI_PATHS_BASE) == 0) {
        b5_call0(c, B5_GAMEPAD_CLEAR);
    }

    int32_t pcnt = *VIEW(int32_t, AI_PATH_COUNT);
    if (pcnt > 1) {
        int32_t p = pcnt - 1;
        for (;;) {
            uint32_t pe = ai_path_ptr(p);
            *EDIT(int32_t, pe + 12u) = -1;
            *EDIT(int32_t, pe + 16u) = -1;
            int32_t was = p;
            p--;
            if (was <= 1) {
                break;
            }
            SPEND(8);
        }
    }

    uint32_t v0_addr = IN_FRAME(0);
    uint32_t v1_addr = IN_FRAME(8);
    int32_t accum_dist = 0;
    int32_t node_idx = 0;
    uint32_t main_sp = *VIEW(uint32_t, AI_PATHS_BASE);
    uint32_t main_node = *VIEW(uint32_t, main_sp);
    uint32_t last_branch_end = 0;

    if (*VIEW(int16_t, main_sp + 4u) > 0) {
        for (;;) {
            pcnt = *VIEW(int32_t, AI_PATH_COUNT);
            uint32_t sentinel = ai_path_ptr(pcnt);
            *EDIT(int32_t, sentinel + 12u) = -1;
            *EDIT(int32_t, sentinel + 16u) = -1;

            if (pcnt > 1) {
                int32_t p = pcnt - 1;
                for (;;) {
                    uint32_t pe = ai_path_ptr(p);
                    uint32_t bsp = *VIEW(uint32_t, pe);
                    uint32_t bnodes = *VIEW(uint32_t, bsp);
                    int32_t mx = *VIEW(int16_t, main_node + 2u);
                    int32_t my = *VIEW(int16_t, main_node + 4u);

                    int32_t dx0 = *VIEW(int16_t, bnodes + 2u) - mx;
                    if (dx0 < 0) dx0 = -dx0;
                    int32_t dy0 = *VIEW(int16_t, bnodes + 4u) - my;
                    if (dy0 < 0) dy0 = -dy0;
                    if (dx0 + dy0 <= 511) {
                        *EDIT(int32_t, pe + 4u) = accum_dist;
                        *EDIT(int32_t, pe + 12u) = node_idx;
                        uint32_t prev_m = (node_idx == 0) ? last_branch_end : (main_node - 40u);
                        *EDIT(int16_t, v0_addr + 0u) =
                            (int16_t)(*VIEW(int16_t, bnodes + 0x2Au) - *VIEW(int16_t, bnodes + 2u));
                        *EDIT(int16_t, v0_addr + 2u) =
                            (int16_t)(*VIEW(int16_t, bnodes + 0x2Cu) - *VIEW(int16_t, bnodes + 4u));
                        *EDIT(int16_t, v0_addr + 4u) =
                            (int16_t)(*VIEW(int16_t, bnodes + 0x2Eu) - *VIEW(int16_t, bnodes + 6u));
                        *EDIT(int16_t, v1_addr + 0u) =
                            (int16_t)(*VIEW(int16_t, bnodes + 2u) - *VIEW(int16_t, prev_m + 2u));
                        *EDIT(int16_t, v1_addr + 2u) =
                            (int16_t)(*VIEW(int16_t, bnodes + 4u) - *VIEW(int16_t, prev_m + 4u));
                        *EDIT(int16_t, v1_addr + 4u) =
                            (int16_t)(*VIEW(int16_t, bnodes + 6u) - *VIEW(int16_t, prev_m + 6u));
                        b5_call1(c, 0x8C0905C0u, v1_addr);
                        b5_call1(c, 0x8C0905C0u, v0_addr);
                        int32_t dot =
                            (int32_t)*VIEW(int16_t, v1_addr + 0u) * (int32_t)*VIEW(int16_t, v0_addr + 0u) +
                            (int32_t)*VIEW(int16_t, v1_addr + 2u) * (int32_t)*VIEW(int16_t, v0_addr + 2u) +
                            (int32_t)*VIEW(int16_t, v1_addr + 4u) * (int32_t)*VIEW(int16_t, v0_addr + 4u);
                        *EDIT(int16_t, bnodes + 0x26u) =
                            (int16_t)((((dot >> 12) + (dot < 0 ? 1 : 0)) >> 1) + 2048);
                        *EDIT(int16_t, bnodes + 0x24u) = *VIEW(int16_t, bnodes + 0u);
                    }

                    int32_t bcount = (int32_t)*VIEW(int16_t, bsp + 4u);
                    uint32_t bend = bnodes + (uint32_t)(bcount * 40);
                    last_branch_end = bend - 40u;
                    int32_t dx1 = *VIEW(int16_t, last_branch_end + 2u) - mx;
                    if (dx1 < 0) dx1 = -dx1;
                    int32_t dy1 = *VIEW(int16_t, last_branch_end + 4u) - my;
                    if (dy1 < 0) dy1 = -dy1;
                    if (dx1 + dy1 <= 511) {
                        *EDIT(int32_t, pe + 8u) = accum_dist;
                        *EDIT(int32_t, pe + 16u) = node_idx;
                        *EDIT(int16_t, last_branch_end + 0x26u) = *VIEW(int16_t, main_node + 0x26u);
                        *EDIT(int16_t, last_branch_end + 0x24u) = *VIEW(int16_t, main_node + 0x24u);
                        *EDIT(int16_t, last_branch_end - 4u) =
                            (int16_t)(*VIEW(int16_t, last_branch_end - 4u) +
                                      *VIEW(int16_t, main_node + 0u));
                    }

                    int32_t was = p;
                    p--;
                    if (was <= 1) {
                        break;
                    }
                    SPEND(239);
                }
            }

            node_idx++;
            accum_dist += (int32_t)*VIEW(int16_t, main_node + 0u);
            main_node += 40u;
            if (node_idx >= (int32_t)*VIEW(int16_t, *VIEW(uint32_t, AI_PATHS_BASE) + 4u)) {
                break;
            }
            SPEND(315);
        }
    }

    pcnt = *VIEW(int32_t, AI_PATH_COUNT);
    if (pcnt > 1) {
        int32_t p = pcnt - 1;
        for (;;) {
            uint32_t pe = ai_path_ptr(p);
            if (*VIEW(int32_t, pe + 12u) == -1 || *VIEW(int32_t, pe + 16u) == -1) {
                b5_call0(c, B5_GAMEPAD_CLEAR);
            }
            int32_t was = p;
            p--;
            if (was <= 1) {
                break;
            }
            SPEND(18);
        }
    }
}

/* 8C0A5980: look up a path index by spline pointer. */
PORT(8c0a5980) {
    ENTER(0x8C0A5980u);
    FRAME(12);
    uint32_t sp = c->r[4];
    int32_t i = *VIEW(int32_t, AI_PATH_COUNT) - 1;
    if (i != -1) {
        for (;;) {
            if (*VIEW(uint32_t, ai_path_ptr(i)) == sp) {
                c->r[0] = (uint32_t)i;
                return;
            }
            i--;
            if (i == -1) {
                break;
            }
            SPEND(7);
        }
    }
    b5_call0(c, B5_GAMEPAD_CLEAR);
    c->r[0] = 0xFFFFFFFFu;
}

/* 8C0A59E0: update digital button held/pressed/released bitmasks in a pad struct. */
PORT(8c0a59e0) {
    ENTER(0x8C0A59E0u);
    uint32_t cur = c->r[4];
    uint32_t pad = c->r[5];
    uint32_t prev = *VIEW(uint32_t, pad + 0u);
    *EDIT(uint32_t, pad + 4u) = ~prev & cur;
    *EDIT(uint32_t, pad + 0u) = cur;
    *EDIT(uint32_t, pad + 8u) = prev & ~cur;
}
