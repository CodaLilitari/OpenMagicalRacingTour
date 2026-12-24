/* Racer camera (carcam), physics, audio, particle FX, and lifecycle (0x8C0A5CE0..0x8C0ADD00).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "b5_common.h"

#define RACER_GAMETRACKER_PTR   0x8C12380Cu
#define RACER_GAME_MODE         0x8C13CE78u
#define RACER_SPLITSCREEN_CNT   0x8C1CF2B8u

#define CARCAM_SLOPE_THRESH     0x8C13E6CCu
#define CARCAM_CFG_BASE         0x8C13E6D0u     /* 5 modes x {height, dist, pitch_off} (12 bytes) */
#define CARCAM_MP_DELTA_BASE    0x8C13E70Cu     /* 5 modes x {dh, dd, dp} for split-screen */
#define CARCAM_FOV_MIN          0x8C13E748u
#define CARCAM_FOV_MAX          0x8C13E74Cu
#define CARCAM_INTRO_ENABLED    0x8C13E750u
#define CARCAM_INTRO_SPLINE     0x8C13E754u
#define CARCAM_STATE_BASE       0x8C1980F8u     /* 4 slots x 124 bytes */
#define CARCAM_STATE_STRIDE     124u

#define RACER_TABLE_BASE        0x8C13E758u     /* Racer *[8] */
#define RACER_DBG_WEAPON_CYCLE  0x8C13E778u
#define RACER_BTN_ACCEL         0x8C13E77Cu
#define RACER_BTN_BRAKE         0x8C13E780u
#define RACER_BTN_FIRE          0x8C13E78Cu
#define RACER_BTN_HOP           0x8C13E790u
#define RACER_BTN_CAM           0x8C13E794u
#define RACER_BTN_HONK          0x8C13E798u
#define RACER_BTN_DBG_WPN       0x8C13E79Cu
#define RACER_BTN_LOOKBACK      0x8C13E7A0u
#define RACER_ENGINE_PITCH_OFF  0x8C13E7A4u     /* int32_t[8] */
#define RACER_EXHAUST_SCALE_TBL 0x8C13E7C4u     /* int32_t[5] */
#define RACER_EXHAUST_LIFE_TBL  0x8C13E7D8u     /* int32_t[5] */
#define RACER_OBJ_COIN          0x8C13D2D8u
#define RACER_OBJ_EXHAUST       0x8C13D2E0u
#define RACER_OBJ_SPARK         0x8C13D2E8u
#define RACER_OBJ_SKID          0x8C13D2F0u
#define RACER_OBJ_FLAME         0x8C13D310u
#define RACER_OBJ_STAR          0x8C13D328u
#define RACER_LEADER_PTR        0x8C1982E8u
#define RACER_EXHAUST_TIME_TBL  0x8C1982ECu
#define RACER_FX_POOL_PTR       0x8C1CED4Cu
#define RACER_AI_STATE_BASE     0x8C1CFBFCu
#define RACER_DYN_FLAG          0x8C1D0660u
#define RACER_GTE_MAT           0x8C1A89A0u
#define RACER_GTE_VEC           0x8C1A89F8u
#define RACER_GTE_OUT           0x8C1A8C90u
#define RACER_MOVSTRSI          0x8C0E83C8u

static inline uint32_t racer_ai_ptr(int32_t racer_id) {
    return RACER_AI_STATE_BASE + (uint32_t)(racer_id * 332);
}

static inline int32_t r_shad(int32_t v, int32_t s) {
    if (s >= 0) {
        return (int32_t)((uint32_t)v << (uint32_t)(s & 31));
    }
    if (s <= -32) {
        return (v < 0) ? -1 : 0;
    }
    return v >> (uint32_t)((-s) & 31);
}

static inline int32_t r_abs32(int32_t v) {
    return (v < 0) ? -v : v;
}

static inline int32_t r_div2_trunc(int32_t v) {
    return (v + (v < 0 ? 1 : 0)) >> 1;
}

static inline int32_t r_div4_trunc(int32_t v) {
    return (v + (v < 0 ? 3 : 0)) >> 2;
}

static inline int32_t r_div8_trunc(int32_t v) {
    return (v + (v < 0 ? 7 : 0)) >> 3;
}

static inline int32_t r_div16_trunc(int32_t v) {
    return (v + (v < 0 ? 15 : 0)) >> 4;
}

static inline int32_t r_div32_trunc(int32_t v) {
    return (v + (v < 0 ? 31 : 0)) >> 5;
}

static inline int32_t r_div128_trunc(int32_t v) {
    return (v + (v < 0 ? 127 : 0)) >> 7;
}

static inline int32_t r_div512_trunc(int32_t v) {
    return (v + (v < 0 ? 511 : 0)) >> 9;
}

static inline int32_t r_div4096_trunc(int32_t v) {
    return (v + (v < 0 ? 4095 : 0)) >> 12;
}

static inline void r_fast_norm_vec3(kr_ctx *c, int16_t *px, int16_t *py, int16_t *pz) {
    int16_t vx = *px;
    int16_t vy = *py;
    int16_t vz = *pz;
    int16_t a = (int16_t)((vx < 0) ? -vx : vx);
    int16_t b = (int16_t)((vy < 0) ? -vy : vy);
    int16_t d = (int16_t)((vz < 0) ? -vz : vz);
    if (a > b) { int16_t t = a; a = b; b = t; }
    if (b > d) { int16_t t = b; b = d; d = t; }
    if (a > b) { int16_t t = a; a = b; b = t; }
    int32_t len = r_div8_trunc((int32_t)d * 30 + (int32_t)b * 12 + (int32_t)a * 9);
    if (len != 0) {
        *px = (int16_t)b5_sdiv(c, (int32_t)vx << 14, len);
        *py = (int16_t)b5_sdiv(c, (int32_t)vy << 14, len);
        *pz = (int16_t)b5_sdiv(c, (int32_t)vz << 14, len);
    }
}

static inline uint32_t r_sound_play3d(kr_ctx *c, uint32_t pos_addr, uint32_t sfx,
                                      int32_t pitch, int32_t vol, uint32_t max_dist) {
    uint32_t res;
    ON_STACK(4) {
        *EDIT(uint32_t, IN_FRAME(0)) = max_dist;
        res = b5_call4(c, 0x8C0D8060u, pos_addr, sfx, (uint32_t)pitch, (uint32_t)vol);
    }
    return res;
}

static inline uint32_t r_sound_update3d(kr_ctx *c, uint32_t pos_addr, uint32_t handle,
                                        int32_t pitch, int32_t vol, uint32_t max_dist) {
    uint32_t res;
    ON_STACK(4) {
        *EDIT(uint32_t, IN_FRAME(0)) = max_dist;
        res = b5_call4(c, 0x8C0D82E0u, pos_addr, handle, (uint32_t)pitch, (uint32_t)vol);
    }
    return res;
}

static inline void r_rumble(kr_ctx *c, int16_t port, int32_t type, int32_t ch,
                            int16_t strength, int32_t dur, int32_t flag) {
    ON_STACK(8) {
        *EDIT(int32_t, IN_FRAME(0)) = dur;
        *EDIT(int32_t, IN_FRAME(4)) = flag;
        b5_call4(c, 0x8C097740u, (uint32_t)(int32_t)port, (uint32_t)type,
                 (uint32_t)ch, (uint32_t)(int32_t)strength);
    }
}

static inline int32_t r_rank_score(kr_ctx *c, uint32_t racer) {
    uint32_t gt = *VIEW(uint32_t, RACER_GAMETRACKER_PTR);
    if ((uint16_t)(*VIEW(int16_t, gt + 0x18100u) - 10) <= 2u) {
        uint32_t coins = *VIEW(uint32_t, racer + 0x104u);
        return (coins != 0) ? (int32_t)*VIEW(int16_t, coins + 0x1Au) : 0;
    }
    return (int32_t)b5_call1(c, 0x8C0A4600u, racer);
}

static inline uint32_t carcam_ptr(uint32_t idx) {
    return CARCAM_STATE_BASE + idx * CARCAM_STATE_STRIDE;
}

static inline int32_t carcam_cfg_val(int32_t mode, uint32_t field_off, int is_mp) {
    uint32_t off = (uint32_t)(mode * 12) + field_off;
    int32_t v = *VIEW(int32_t, CARCAM_CFG_BASE + off);
    if (is_mp) {
        v += *VIEW(int32_t, CARCAM_MP_DELTA_BASE + off);
    }
    return v;
}

static inline int32_t fast_hypot2d(int32_t dx, int32_t dy) {
    int32_t a = r_abs32(dx);
    int32_t b = r_abs32(dy);
    if (a > b) {
        int32_t t = a;
        a = b;
        b = t;
    }
    return (b * 30 + a * 12) >> 5;
}

/* ============================================================================================== */
/* CarCam Subsystem (0x8C0A5CE0 .. 0x8C0A7F20)                                                    */
/* ============================================================================================== */

/* 8C0A5CE0: clear all 4 carcam slots and the intro flythrough spline pointer. */
PORT(8c0a5ce0) {
    ENTER(0x8C0A5CE0u);
    FRAME(8);
    *EDIT(uint32_t, CARCAM_INTRO_SPLINE) = 0;
    b5_memset(c, CARCAM_STATE_BASE, 0u, 496u);
}

/* 8C0A5D40: initialize a carcam slot for a racer. */
PORT(8c0a5d40) {
    ENTER(0x8C0A5D40u);
    FRAME(40);
    uint32_t cam_idx = c->r[4];
    uint32_t racer = c->r[5];
    int is_mp = ((int32_t)b5_call0(c, 0x8C089620u) > 1);
    if (cam_idx > 3u) {
        return;
    }

    if (*VIEW(int32_t, racer + 0x0Cu) < 0) {
        *EDIT(uint32_t, racer + 0x0Cu) = cam_idx;
    } else {
        *EDIT(uint32_t, racer + 0x10u) = cam_idx;
    }

    uint32_t camera = b5_call1(c, 0x8C06D260u, cam_idx);
    uint32_t rinst = *VIEW(uint32_t, racer + 8u);
    *EDIT(int16_t, camera + 0x08u) = 0;
    *EDIT(int16_t, camera + 0x0Au) = 0;
    *EDIT(int16_t, camera + 0x0Cu) = *VIEW(int16_t, rinst + 0x64u);
    *EDIT(uint32_t, camera + 0x78u) = *VIEW(uint32_t, CARCAM_FOV_MAX);

    uint32_t cc = carcam_ptr(cam_idx);
    uint32_t mode = (*VIEW(uint32_t, CARCAM_INTRO_ENABLED) != 0 &&
                     *VIEW(uint32_t, CARCAM_INTRO_SPLINE) != 0)
                        ? 0u
                        : 1u;
    *EDIT(uint32_t, cc + 0x00u) = mode;
    *EDIT(uint32_t, cc + 0x04u) = *VIEW(uint32_t, racer);
    *EDIT(int32_t, cc + 0x30u) = -1;
    *EDIT(int32_t, cc + 0x2Cu) = 0;

    *EDIT(int32_t, cc + 0x20u) = carcam_cfg_val(0, 0u, is_mp);
    *EDIT(int32_t, cc + 0x24u) = carcam_cfg_val(0, 4u, is_mp);
    *EDIT(int32_t, cc + 0x28u) = carcam_cfg_val(0, 8u, is_mp);
    *EDIT(int32_t, cc + 0x14u) = 0;
    *EDIT(int32_t, cc + 0x18u) = 0;
    *EDIT(int32_t, cc + 0x1Cu) = 0;

    if (mode == 0u) {
        uint32_t gt = *VIEW(uint32_t, RACER_GAMETRACKER_PTR);
        *EDIT(int16_t, gt + 0x180F6u) = 128;
        *EDIT(int16_t, gt + 0x180FAu) = 128;
        *EDIT(int16_t, gt + 0x180FEu) = 11;
        *EDIT(int32_t, gt + 0x1811Cu) = -1;

        *EDIT(int32_t, cc + 0x38u) = 0;
        *EDIT(int32_t, cc + 0x5Cu) = 0;
        *EDIT(int32_t, cc + 0x60u) = 0;
        *EDIT(int32_t, cc + 0x64u) = 0;

        uint32_t key_addr = IN_FRAME(0);
        uint32_t sp = *VIEW(uint32_t, CARCAM_INTRO_SPLINE);
        int16_t last_node = (int16_t)(*VIEW(int16_t, sp + 4u) - 1);
        uint32_t last_ptr = *VIEW(uint32_t, sp) + (uint32_t)((int32_t)last_node * 40);
        int32_t last_len = (int32_t)*VIEW(int16_t, last_ptr);
        uint32_t key_word = ((uint32_t)(uint16_t)last_node) |
                            ((uint32_t)((last_len - 1) << 1) << 16);
        *EDIT(uint32_t, key_addr) = key_word;

        int32_t base = (int32_t)b5_call2(c, 0x8C09CD00u, sp, (uint32_t)(int32_t)last_node);
        *EDIT(int32_t, cc + 0x68u) = (int32_t)(*VIEW(uint32_t, key_addr) >> 17) + base;

        *EDIT(uint32_t, key_addr) = 0u;
        *EDIT(int32_t, cc + 0x28u) = 0;
        ON_STACK(4) {
            *EDIT(uint32_t, IN_FRAME(0)) = 0u;
            b5_call4(c, 0x8C0A7460u, cam_idx, *VIEW(uint32_t, CARCAM_INTRO_SPLINE), key_addr, 350u);
        }
        *EDIT(int32_t, cc + 0x3Cu) = 0;
        *EDIT(int32_t, cc + 0x40u) = 0;
        *EDIT(int32_t, cc + 0x44u) = 0;
    } else {
        uint32_t gt = *VIEW(uint32_t, RACER_GAMETRACKER_PTR);
        *EDIT(int32_t, gt + 0x1811Cu) = 120;
        b5_call1(c, 0x8C0AFCE0u, 0u);
        b5_call2(c, 0x8C0A7A20u, cam_idx, racer);
    }

    *EDIT(int16_t, cc + 0x0Cu) = *VIEW(int16_t, camera + 0x08u);
    *EDIT(int16_t, cc + 0x0Eu) = *VIEW(int16_t, camera + 0x0Au);
    *EDIT(int16_t, cc + 0x10u) = *VIEW(int16_t, camera + 0x0Cu);
    *EDIT(int16_t, cc + 0x12u) = *VIEW(int16_t, camera + 0x0Eu);
    b5_call2(c, 0x8C06D3E0u, camera, *VIEW(uint32_t, CARCAM_FOV_MIN));
}

/* 8C0A5F60: dispatch per-frame carcam update to flythrough (0) or chase (1). */
PORT(8c0a5f60) {
    ENTER(0x8C0A5F60u);
    uint32_t a0 = *VIEW(uint32_t, c->r[15] + 0u);
    uint32_t a1 = *VIEW(uint32_t, c->r[15] + 4u);
    uint32_t a2 = *VIEW(uint32_t, c->r[15] + 8u);
    uint32_t a3 = *VIEW(uint32_t, c->r[15] + 12u);
    FRAME(20);
    uint32_t cam_idx = c->r[4];
    if (cam_idx > 3u) {
        return;
    }
    uint32_t mode = *VIEW(uint32_t, carcam_ptr(cam_idx));
    uint32_t fn = 0;
    if (mode == 0u) {
        fn = 0x8C0A5FC0u;
    } else if (mode == 1u) {
        fn = 0x8C0A68C0u;
    } else {
        return;
    }
    ON_STACK(16) {
        *EDIT(uint32_t, IN_FRAME(0)) = a0;
        *EDIT(uint32_t, IN_FRAME(4)) = a1;
        *EDIT(uint32_t, IN_FRAME(8)) = a2;
        *EDIT(uint32_t, IN_FRAME(12)) = a3;
        b5_call4(c, fn, cam_idx, c->r[5], c->r[6], c->r[7]);
    }
}

/* 8C0A5FC0: update pre-race spline flythrough camera (mode 0). */
PORT(8c0a5fc0) {
    ENTER(0x8C0A5FC0u);
    int32_t speed = *VIEW(int32_t, c->r[15] + 0u);
    FRAME(168);
    UNSET_ROOM(IN_FRAME(0), 168);

    uint32_t cam_idx = c->r[4];
    uint32_t inst = c->r[5];
    uint32_t fwd_vec = c->r[6];
    uint32_t right_vec = c->r[7];

    uint32_t pt_addr = IN_FRAME(0);     /* s_A8 (8 bytes, uninit .pad at +6) */
    uint32_t up_addr = IN_FRAME(8);     /* s_A0 (8 bytes: {0, 0, 0x1000, 0}) */
    uint32_t tan_addr = IN_FRAME(16);   /* s_98 (8 bytes) */
    uint32_t key_addr = IN_FRAME(48);   /* s_78 (4 bytes) */

    uint32_t camera = b5_call1(c, 0x8C06D260u, cam_idx);
    int32_t done = 0;
    *EDIT(int16_t, up_addr + 0u) = 0;
    *EDIT(int16_t, up_addr + 2u) = 0;
    *EDIT(int16_t, up_addr + 4u) = 0x1000;
    *EDIT(int16_t, up_addr + 6u) = 0;
    int32_t num_players = (int32_t)b5_call0(c, 0x8C089640u);

    if (*VIEW(uint32_t, inst + 0x30u) == 0) {
        return;
    }

    b5_call1(c, 0x8C0AFE60u, (uint32_t)-1);
    uint32_t cc = carcam_ptr(cam_idx);

    if (*VIEW(int32_t, cc + 0x60u) == 0) {
        int32_t i = 0;
        for (;;) {
            uint32_t r = b5_call1(c, 0x8C0ADCC0u, (uint32_t)i);
            if (r != 0) {
                uint32_t ri = *VIEW(uint32_t, r + 8u);
                if (ri != 0) {
                    *EDIT(uint32_t, ri + 0x18u) = *VIEW(uint32_t, ri + 0x18u) | 0x00080000u;
                    uint32_t rider = *VIEW(uint32_t, r + 0x15Cu);
                    if (rider != 0) {
                        *EDIT(uint32_t, rider + 0x18u) =
                            *VIEW(uint32_t, rider + 0x18u) | 0x00080000u;
                    }
                }
            }
            i++;
            if (i > 7) {
                break;
            }
            SPEND(28);
        }
    }

    int32_t fov = *VIEW(int32_t, CARCAM_FOV_MAX);
    if (speed > 8) {
        fov -= r_div4_trunc(speed);
    }
    int32_t fov_min = *VIEW(int32_t, CARCAM_FOV_MIN);
    if (fov < fov_min) {
        fov = fov_min;
    }
    *EDIT(int32_t, camera + 0x78u) = fov;

    int32_t eff_mode = *VIEW(int32_t, cc + 0x30u);
    if (eff_mode == -1) {
        eff_mode = *VIEW(int32_t, cc + 0x2Cu);
    }

    int32_t step = r_div32_trunc(*VIEW(int32_t, cc + 0x38u)) + 1;
    ON_STACK(8) {
        *EDIT(uint32_t, IN_FRAME(0)) = 0;
        *EDIT(uint32_t, IN_FRAME(4)) = 0;
        b5_call4(c, 0x8C0A4A00u, *VIEW(uint32_t, CARCAM_INTRO_SPLINE), cc + 0x50u,
                 (uint32_t)step, key_addr);
    }
    b5_call3(c, 0x8C09EE60u, *VIEW(uint32_t, CARCAM_INTRO_SPLINE), key_addr, pt_addr);

    int32_t cx = *VIEW(int16_t, camera + 0u);
    int32_t cy = *VIEW(int16_t, camera + 2u);
    int32_t cz = *VIEW(int16_t, camera + 4u);

    int32_t dnx = cx - *VIEW(int16_t, pt_addr + 0u);
    int32_t dny = cy - *VIEW(int16_t, pt_addr + 2u);
    int32_t dnz = cz - *VIEW(int16_t, pt_addr + 4u);
    int32_t dcx = cx - *VIEW(int16_t, cc + 0x54u);
    int32_t dcy = cy - *VIEW(int16_t, cc + 0x56u);
    int32_t dcz = cz - *VIEW(int16_t, cc + 0x58u);

    int32_t d2_new = dnx * dnx + dny * dny + dnz * dnz;
    int32_t d2_cur = dcx * dcx + dcy * dcy + dcz * dcz;

    if (d2_new < d2_cur + 0x1000) {
        *EDIT(int16_t, cc + 0x50u) = *VIEW(int16_t, key_addr + 0u);
        *EDIT(int16_t, cc + 0x52u) = *VIEW(int16_t, key_addr + 2u);
        *EDIT(int16_t, cc + 0x54u) = *VIEW(int16_t, pt_addr + 0u);
        *EDIT(int16_t, cc + 0x56u) = *VIEW(int16_t, pt_addr + 2u);
        *EDIT(int16_t, cc + 0x58u) = *VIEW(int16_t, pt_addr + 4u);
        *EDIT(int16_t, cc + 0x5Au) = *VIEW(int16_t, pt_addr + 6u);

        b5_call3(c, 0x8C09DE40u, tan_addr, *VIEW(uint32_t, CARCAM_INTRO_SPLINE), key_addr);
        int16_t tx = *VIEW(int16_t, tan_addr + 0u);
        int16_t ty = *VIEW(int16_t, tan_addr + 2u);
        int16_t tz = *VIEW(int16_t, tan_addr + 4u);
        int16_t ux = *VIEW(int16_t, up_addr + 0u);
        int16_t uy = *VIEW(int16_t, up_addr + 2u);
        int16_t uz = *VIEW(int16_t, up_addr + 4u);
        *EDIT(int16_t, cc + 0x74u) = (int16_t)(((int32_t)ty * uz - (int32_t)tz * uy) >> 12);
        *EDIT(int16_t, cc + 0x76u) = (int16_t)(-(((int32_t)tx * uz - (int32_t)tz * ux) >> 12));
        *EDIT(int16_t, cc + 0x78u) = (int16_t)(((int32_t)tx * uy - (int32_t)ty * ux) >> 12);

        *EDIT(int32_t, cc + 0x5Cu) = *VIEW(int32_t, cc + 0x5Cu) + step;
        ON_STACK(8) {
            *EDIT(uint32_t, IN_FRAME(0)) = 0;
            *EDIT(uint32_t, IN_FRAME(4)) = 0;
            b5_call4(c, 0x8C0A4A00u, *VIEW(uint32_t, CARCAM_INTRO_SPLINE), cc + 0x50u, 2u, key_addr);
        }
        b5_call3(c, 0x8C09EE60u, *VIEW(uint32_t, CARCAM_INTRO_SPLINE), key_addr, cc + 0x6Cu);
    }

    if (*VIEW(int32_t, cc + 0x60u) <= 32) {
        *EDIT(int16_t, *VIEW(uint32_t, RACER_GAMETRACKER_PTR) + 0x180F6u) = 128;
    } else if (*VIEW(int16_t, cc + 0x50u) <
               *VIEW(int16_t, *VIEW(uint32_t, CARCAM_INTRO_SPLINE) + 4u) - 1) {
        *EDIT(int32_t, cc + 0x28u) = 0;
        *EDIT(int16_t, *VIEW(uint32_t, RACER_GAMETRACKER_PTR) + 0x180F6u) = 128;

        *EDIT(int16_t, pt_addr + 0u) =
            (int16_t)(*VIEW(int16_t, pt_addr + 0u) - *VIEW(int16_t, camera + 0u));
        *EDIT(int16_t, pt_addr + 2u) =
            (int16_t)(*VIEW(int16_t, pt_addr + 2u) - *VIEW(int16_t, camera + 2u));
        *EDIT(int16_t, pt_addr + 4u) =
            (int16_t)(*VIEW(int16_t, pt_addr + 4u) - *VIEW(int16_t, camera + 4u));
        b5_call1(c, 0x8C0905C0u, pt_addr);

        int32_t cspd = *VIEW(int32_t, cc + 0x38u);
        int32_t vx = cspd * (int32_t)*VIEW(int16_t, pt_addr + 0u);
        int32_t vy = cspd * (int32_t)*VIEW(int16_t, pt_addr + 2u);
        int32_t vz = cspd * (int32_t)*VIEW(int16_t, pt_addr + 4u);

        *EDIT(int32_t, cc + 0x3Cu) = r_div8_trunc(*VIEW(int32_t, cc + 0x3Cu) * 7 + vx);
        *EDIT(int32_t, cc + 0x40u) = r_div8_trunc(*VIEW(int32_t, cc + 0x40u) * 7 + vy);
        *EDIT(int32_t, cc + 0x44u) = r_div8_trunc(*VIEW(int32_t, cc + 0x44u) * 7 + vz);

        *EDIT(int16_t, camera + 0u) =
            (int16_t)(((*VIEW(int32_t, cc + 0x3Cu) + 2048) >> 12) + *VIEW(int16_t, camera + 0u));
        *EDIT(int16_t, camera + 2u) =
            (int16_t)(((*VIEW(int32_t, cc + 0x40u) + 2048) >> 12) + *VIEW(int16_t, camera + 2u));
        *EDIT(int16_t, camera + 4u) =
            (int16_t)(((*VIEW(int32_t, cc + 0x44u) + 2048) >> 12) + *VIEW(int16_t, camera + 4u));

        int32_t target_spd = (*VIEW(int32_t, cc + 0x68u) - *VIEW(int32_t, cc + 0x5Cu) > 16) ? 69 : 48;
        *EDIT(int32_t, cc + 0x38u) = r_div16_trunc(*VIEW(int32_t, cc + 0x38u) * 15 + target_spd);

        if (*VIEW(int16_t, cc + 0x50u) <
            *VIEW(int16_t, *VIEW(uint32_t, CARCAM_INTRO_SPLINE) + 4u) - 2) {
            uint32_t main_sp = b5_call0(c, 0x8C0A52C0u);
            ON_STACK(8) {
                *EDIT(int32_t, IN_FRAME(0)) = speed;
                *EDIT(int32_t, IN_FRAME(4)) = 3800;
                b5_call4(c, 0x8C0A7180u, cam_idx, *VIEW(uint32_t, main_sp) + 2u, right_vec, 0u);
            }
        } else {
            int32_t cur_p = *VIEW(int32_t, cc + 0x28u);
            int32_t want_p = carcam_cfg_val(eff_mode, 8u, num_players != 0);
            *EDIT(int32_t, cc + 0x28u) = cur_p + r_div2_trunc(want_p - cur_p);
            ON_STACK(8) {
                *EDIT(int32_t, IN_FRAME(0)) = speed;
                *EDIT(int32_t, IN_FRAME(4)) = 3800;
                b5_call4(c, 0x8C0A7180u, cam_idx, inst + 88u, fwd_vec, 0u);
            }
        }
    } else {
        int32_t dist = carcam_cfg_val(eff_mode, 4u, num_players != 0);
        *EDIT(int16_t, cc + 0x48u) =
            (int16_t)(((dist * (int32_t)*VIEW(int16_t, fwd_vec + 0u)) >> 12) +
                      *VIEW(int16_t, inst + 0x58u));
        *EDIT(int16_t, cc + 0x4Au) =
            (int16_t)(((dist * (int32_t)*VIEW(int16_t, fwd_vec + 2u)) >> 12) +
                      *VIEW(int16_t, inst + 0x5Au));
        *EDIT(int16_t, cc + 0x4Cu) =
            (int16_t)(*VIEW(int16_t, cc + 0x20u) + *VIEW(int16_t, inst + 0x5Cu));

        *EDIT(int16_t, pt_addr + 0u) =
            (int16_t)(*VIEW(int16_t, cc + 0x48u) - *VIEW(int16_t, camera + 0u));
        *EDIT(int16_t, pt_addr + 2u) =
            (int16_t)(*VIEW(int16_t, cc + 0x4Au) - *VIEW(int16_t, camera + 2u));
        *EDIT(int16_t, pt_addr + 4u) =
            (int16_t)(*VIEW(int16_t, cc + 0x4Cu) - *VIEW(int16_t, camera + 4u));
        int32_t rem_len = (int32_t)b5_call1(c, 0x8C0905C0u, pt_addr);

        if (rem_len > 63) {
            int32_t cspd = r_div4_trunc(*VIEW(int32_t, cc + 0x38u) * 3 + 24);
            int32_t half_rem = r_div2_trunc(rem_len);
            if (cspd > half_rem) {
                cspd = half_rem;
            }
            *EDIT(int32_t, cc + 0x38u) = cspd;
            int32_t vx = cspd * (int32_t)*VIEW(int16_t, pt_addr + 0u);
            int32_t vy = cspd * (int32_t)*VIEW(int16_t, pt_addr + 2u);
            int32_t vz = cspd * (int32_t)*VIEW(int16_t, pt_addr + 4u);
            *EDIT(int32_t, cc + 0x3Cu) = r_div2_trunc(*VIEW(int32_t, cc + 0x3Cu) + vx);
            *EDIT(int32_t, cc + 0x40u) = r_div2_trunc(*VIEW(int32_t, cc + 0x40u) + vy);
            *EDIT(int32_t, cc + 0x44u) = r_div2_trunc(*VIEW(int32_t, cc + 0x44u) + vz);
            *EDIT(int16_t, camera + 0u) =
                (int16_t)(((*VIEW(int32_t, cc + 0x3Cu) + 2048) >> 12) + *VIEW(int16_t, camera + 0u));
            *EDIT(int16_t, camera + 2u) =
                (int16_t)(((*VIEW(int32_t, cc + 0x40u) + 2048) >> 12) + *VIEW(int16_t, camera + 2u));
            *EDIT(int16_t, camera + 4u) =
                (int16_t)(((*VIEW(int32_t, cc + 0x44u) + 2048) >> 12) + *VIEW(int16_t, camera + 4u));
        } else {
            *EDIT(int32_t, cc + 0x38u) = 8;
            done = 1;
        }

        int32_t cur_p = *VIEW(int32_t, cc + 0x28u);
        int32_t want_p = carcam_cfg_val(eff_mode, 8u, num_players != 0);
        *EDIT(int32_t, cc + 0x28u) = cur_p + r_div2_trunc(want_p - cur_p);
        ON_STACK(8) {
            *EDIT(int32_t, IN_FRAME(0)) = speed;
            *EDIT(int32_t, IN_FRAME(4)) = 3800;
            b5_call4(c, 0x8C0A7180u, cam_idx, inst + 88u, fwd_vec, 0u);
        }
        *EDIT(int32_t, cc + 0x14u) = (int32_t)*VIEW(int16_t, fwd_vec + 0u);
        *EDIT(int32_t, cc + 0x18u) = (int32_t)*VIEW(int16_t, fwd_vec + 2u);
        *EDIT(int32_t, cc + 0x1Cu) = (int32_t)*VIEW(int16_t, fwd_vec + 4u);
    }

    int skip = (done != 0);
    if (!skip) {
        uint32_t gt = *VIEW(uint32_t, RACER_GAMETRACKER_PTR);
        uint32_t accel = *VIEW(uint32_t, RACER_BTN_ACCEL);
        if ((*VIEW(uint32_t, gt + 0x17DE0u) & accel) != 0) {
            skip = 1;
        } else if ((*VIEW(uint32_t, gt + 0x17DF4u) & accel) != 0 &&
                   *VIEW(int32_t, RACER_GAME_MODE) == 2) {
            skip = 1;
        } else if ((*VIEW(uint32_t, gt + 0x17E08u) & accel) != 0 &&
                   *VIEW(int32_t, RACER_GAME_MODE) == 2 &&
                   *VIEW(int32_t, RACER_SPLITSCREEN_CNT) > 2) {
            skip = 1;
        } else if ((*VIEW(uint32_t, gt + 0x17E1Cu) & accel) != 0 &&
                   *VIEW(int32_t, RACER_GAME_MODE) == 2 &&
                   *VIEW(int32_t, RACER_SPLITSCREEN_CNT) > 3) {
            skip = 1;
        } else if (b5_call0(c, 0x8C08CE40u) != 0) {
            skip = 1;
        }
    }

    if (skip) {
        b5_call0(c, 0x8C0D6840u);
        *EDIT(int32_t, *VIEW(uint32_t, RACER_GAMETRACKER_PTR) + 0x1811Cu) = 120;
        *EDIT(uint32_t, cc + 0x00u) = 1u;
        b5_call1(c, 0x8C0AFCE0u, 0u);
        if (done == 0) {
            b5_call2(c, 0x8C0A7AE0u, cam_idx, *VIEW(uint32_t, inst + 0x30u));
        }
        int32_t i = 0;
        for (;;) {
            uint32_t r = b5_call1(c, 0x8C0ADCC0u, (uint32_t)i);
            if (r != 0) {
                uint32_t ri = *VIEW(uint32_t, r + 8u);
                if (ri != 0 && *VIEW(int32_t, r + 4u) < 0) {
                    *EDIT(uint32_t, ri + 0x18u) = *VIEW(uint32_t, ri + 0x18u) & ~0x00080000u;
                    uint32_t rider = *VIEW(uint32_t, r + 0x15Cu);
                    if (rider != 0) {
                        *EDIT(uint32_t, rider + 0x18u) =
                            *VIEW(uint32_t, rider + 0x18u) & ~0x00080000u;
                    }
                }
            }
            i++;
            if (i > 7) {
                break;
            }
            SPEND(26);
        }
    }

    *EDIT(int32_t, cc + 0x60u) = *VIEW(int32_t, cc + 0x60u) + 1;
}

/* 8C0A68C0: update active race chase/overhead camera (mode 1). */
PORT(8c0a68c0) {
    ENTER(0x8C0A68C0u);
    uint32_t blend_slot = c->r[15] + 8u;
    int32_t max_spd = *VIEW(int32_t, c->r[15] + 4u);
    int32_t blend = *VIEW(int32_t, blend_slot);
    int32_t rot_blend = *VIEW(int32_t, c->r[15] + 12u);
    FRAME(184);

    uint32_t cam_idx = c->r[4];
    uint32_t inst = c->r[5];
    uint32_t fwd_vec = c->r[6];
    uint32_t right_vec = c->r[7];

    uint32_t camera = b5_call1(c, 0x8C06D260u, cam_idx);
    int is_mp = ((int32_t)b5_call0(c, 0x8C089640u) > 1);
    if (cam_idx > 3u || *VIEW(uint32_t, inst + 0x30u) == 0 || *VIEW(uint32_t, inst + 0x34u) == 0) {
        return;
    }

    uint32_t cc = carcam_ptr(cam_idx);
    int32_t eff_mode = *VIEW(int32_t, cc + 0x30u);
    if (eff_mode == -1) {
        eff_mode = *VIEW(int32_t, cc + 0x2Cu);
    }

    if (eff_mode == 2) {
        *EDIT(int16_t, camera + 0u) = *VIEW(int16_t, inst + 0x58u);
        *EDIT(int16_t, camera + 2u) = *VIEW(int16_t, inst + 0x5Au);
        int32_t z_off = carcam_cfg_val(2, 4u, is_mp);
        *EDIT(int16_t, camera + 4u) = (int16_t)(*VIEW(int16_t, inst + 0x5Cu) + z_off);
        *EDIT(int16_t, camera + 8u) = -1024;
        *EDIT(int16_t, camera + 10u) = 0;
        *EDIT(int16_t, camera + 12u) = 0;
    } else {
        uint32_t tface = *VIEW(uint32_t, inst + 0xB4u);
        int airborne = (tface == 0 ||
                        (*VIEW(int16_t, inst + 0x5Cu) - *VIEW(int16_t, inst + 0xECu)) > 32);

        int32_t dcx = *VIEW(int16_t, camera + 0u) - *VIEW(int16_t, inst + 0x58u);
        int32_t dcy = *VIEW(int16_t, camera + 2u) - *VIEW(int16_t, inst + 0x5Au);
        int32_t dcz = *VIEW(int16_t, camera + 4u) - *VIEW(int16_t, inst + 0x5Cu);

        uint32_t m0 = *VIEW(uint32_t, inst + 0x30u);
        uint32_t m1 = *VIEW(uint32_t, inst + 0x34u);
        int32_t vx = *VIEW(int32_t, m0 + 0x14u) - *VIEW(int32_t, m1 + 0x14u);
        int32_t vy = *VIEW(int32_t, m0 + 0x18u) - *VIEW(int32_t, m1 + 0x18u);
        int32_t vz = *VIEW(int32_t, m0 + 0x1Cu) - *VIEW(int32_t, m1 + 0x1Cu);

        int32_t spd = ((int32_t)b5_call2(c, 0x8C08EEA0u, (uint32_t)((vx * vx + vy * vy) << 4), 4u) + 8) >> 4;

        int32_t fov = *VIEW(int32_t, CARCAM_FOV_MAX);
        if (spd > 8) {
            fov -= r_div4_trunc(spd);
        }
        int32_t fov_min = *VIEW(int32_t, CARCAM_FOV_MIN);
        if (fov < fov_min) {
            fov = fov_min;
        }
        *EDIT(int32_t, camera + 0x78u) = fov;

        int32_t cfg_dist = carcam_cfg_val(eff_mode, 4u, is_mp);
        int32_t dist = cfg_dist;
        if (spd > 16) {
            dist += spd + spd;
        }
        int32_t half_cfg = r_div2_trunc(cfg_dist);
        if (dist >= half_cfg) {
            dist = half_cfg;
        }

        int reversing = (spd > 16 && (dcx * vx + dcy * vy + dcz * vz) > 0);
        if (eff_mode == 3 || reversing) {
            dist = r_div4096_trunc(((spd << 6) + 0x1000) * dist);
        }

        int32_t cur_dist = *VIEW(int32_t, cc + 0x24u);
        int32_t new_dist = r_div2_trunc(dist - cur_dist) + cur_dist;
        *EDIT(int32_t, cc + 0x24u) = new_dist;
        if (spd > max_spd) {
            *EDIT(int32_t, cc + 0x24u) = new_dist - (spd - max_spd);
        }

        int32_t cfg_h = carcam_cfg_val(eff_mode, 0u, is_mp);
        int32_t cur_h = *VIEW(int32_t, cc + 0x20u);
        int32_t new_h = cur_h + r_div2_trunc(cfg_h - cur_h);
        *EDIT(int32_t, cc + 0x20u) = new_h;
        if (spd > max_spd) {
            *EDIT(int32_t, cc + 0x20u) = new_h + r_div2_trunc(spd - max_spd);
        }

        int32_t cfg_p = carcam_cfg_val(eff_mode, 8u, is_mp);
        int32_t cur_p = *VIEW(int32_t, cc + 0x28u);
        *EDIT(int32_t, cc + 0x28u) = cur_p + r_div2_trunc(cfg_p - cur_p);

        uint32_t norm_addr = IN_FRAME(0);
        uint32_t dir_addr = IN_FRAME(8);
        uint32_t delta_addr = IN_FRAME(16);

        if (!airborne || reversing) {
            uint32_t gt = *VIEW(uint32_t, RACER_GAMETRACKER_PTR);
            uint32_t terrain = *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x60u));
            b5_call3(c, 0x8C0BF000u,
                     (uint32_t)(int32_t)*VIEW(int16_t, tface + 8u),
                     *VIEW(uint32_t, terrain + 0x40u),
                     norm_addr);
            int16_t nz = *VIEW(int16_t, norm_addr + 4u);
            if (nz < *VIEW(int32_t, CARCAM_SLOPE_THRESH) &&
                (dcx * (int32_t)*VIEW(int16_t, norm_addr + 0u) +
                 dcy * (int32_t)*VIEW(int16_t, norm_addr + 2u)) < 0) {
                if (nz <= 2047) {
                    nz = 2048;
                    *EDIT(int16_t, norm_addr + 4u) = 2048;
                }
                *EDIT(int32_t, cc + 0x20u) = *VIEW(int32_t, cc + 0x20u) + r_div16_trunc(0x1000 - nz);
            }
        }

        int32_t h_use = *VIEW(int32_t, cc + 0x20u);
        int32_t d_use = *VIEW(int32_t, cc + 0x24u);
        int32_t inv_blend = 0x1000 - blend;
        *EDIT(int32_t, blend_slot) = inv_blend;

        int32_t bx = r_div4096_trunc((*VIEW(int32_t, cc + 0x14u) - *VIEW(int16_t, fwd_vec + 0u)) * inv_blend);
        int32_t by = r_div4096_trunc((*VIEW(int32_t, cc + 0x18u) - *VIEW(int16_t, fwd_vec + 2u)) * inv_blend);
        int32_t bz = r_div4096_trunc((*VIEW(int32_t, cc + 0x1Cu) - *VIEW(int16_t, fwd_vec + 4u)) * inv_blend);

        *EDIT(int16_t, dir_addr + 0u) = (int16_t)(*VIEW(int16_t, fwd_vec + 0u) + (int16_t)bx);
        *EDIT(int16_t, dir_addr + 2u) = (int16_t)(*VIEW(int16_t, fwd_vec + 2u) + (int16_t)by);
        *EDIT(int16_t, dir_addr + 4u) = (int16_t)(*VIEW(int16_t, fwd_vec + 4u) + (int16_t)bz);
        b5_call1(c, 0x8C0905C0u, dir_addr);

        int16_t ndx = *VIEW(int16_t, dir_addr + 0u);
        int16_t ndy = *VIEW(int16_t, dir_addr + 2u);
        int16_t ndz = *VIEW(int16_t, dir_addr + 4u);
        *EDIT(int32_t, cc + 0x14u) = (int32_t)ndx;
        *EDIT(int32_t, cc + 0x18u) = (int32_t)ndy;
        *EDIT(int32_t, cc + 0x1Cu) = (int32_t)ndz;

        int16_t ox = (int16_t)(((int32_t)ndx * d_use) >> 12);
        int16_t oy = (int16_t)(((int32_t)ndy * d_use) >> 12);
        int16_t oz = (int16_t)(((int32_t)ndz * d_use) >> 12);
        if (eff_mode == 3) {
            oz = (int16_t)((oz < 0) ? -oz : oz);
        }
        oz = (int16_t)(h_use + oz);

        if (*VIEW(int32_t, cc + 0x34u) != 0) {
            int32_t lx = *VIEW(int16_t, camera + 0u) - *VIEW(int16_t, inst + 0x58u);
            int32_t ly = *VIEW(int16_t, camera + 2u) - *VIEW(int16_t, inst + 0x5Au);
            if (((lx * lx + ly * ly) > 0x3FFFF || reversing) && (vx != 0 || vy != 0)) {
                *EDIT(int32_t, cc + 0x34u) = 0;
            }
        } else {
            *EDIT(int16_t, cc + 0x48u) = (int16_t)(ox + *VIEW(int16_t, inst + 0x58u));
            *EDIT(int16_t, cc + 0x4Au) = (int16_t)(oy + *VIEW(int16_t, inst + 0x5Au));
            *EDIT(int16_t, cc + 0x4Cu) = (int16_t)(oz + *VIEW(int16_t, inst + 0x5Cu));

            *EDIT(int16_t, delta_addr + 0u) =
                (int16_t)(*VIEW(int16_t, cc + 0x48u) - *VIEW(int16_t, camera + 0u));
            *EDIT(int16_t, delta_addr + 2u) =
                (int16_t)(*VIEW(int16_t, cc + 0x4Au) - *VIEW(int16_t, camera + 2u));
            *EDIT(int16_t, delta_addr + 4u) =
                (int16_t)(*VIEW(int16_t, cc + 0x4Cu) - *VIEW(int16_t, camera + 4u));
            int32_t dlen = (int32_t)b5_call1(c, 0x8C0905C0u, delta_addr);

            if (dlen <= 7) {
                SPEND(84);
            } else {
                int32_t target_s = r_div4_trunc(spd * 6);
                int32_t cspd = r_div2_trunc(*VIEW(int32_t, cc + 0x38u) + target_s);
                *EDIT(int32_t, cc + 0x38u) = cspd;
                if (*VIEW(int32_t, cc + 0x34u) == 0 && cspd <= 15) {
                    cspd = r_div2_trunc(cspd + 17);
                    *EDIT(int32_t, cc + 0x38u) = cspd;
                }
                int32_t half_d = r_div2_trunc(dlen);
                if (cspd > half_d) {
                    cspd = half_d;
                    *EDIT(int32_t, cc + 0x38u) = cspd;
                }

                int32_t cvx = cspd * (int32_t)*VIEW(int16_t, delta_addr + 0u);
                int32_t cvy = cspd * (int32_t)*VIEW(int16_t, delta_addr + 2u);
                int32_t cvz = cspd * (int32_t)*VIEW(int16_t, delta_addr + 4u);

                *EDIT(int32_t, cc + 0x3Cu) = r_div2_trunc(*VIEW(int32_t, cc + 0x3Cu) + cvx);
                *EDIT(int32_t, cc + 0x40u) = r_div2_trunc(*VIEW(int32_t, cc + 0x40u) + cvy);
                int32_t nzv = r_div2_trunc(*VIEW(int32_t, cc + 0x44u) + cvz);
                *EDIT(int32_t, cc + 0x44u) = nzv;

                if ((vz >= 0 || airborne) && nzv > (vz << 12)) {
                    int32_t diff = nzv - vz * 0x1000;
                    *EDIT(int32_t, cc + 0x44u) = nzv - r_div4_trunc(diff * 3);
                } else if (vx == 0 && vy == 0 && vz > 20) {
                    *EDIT(int32_t, cc + 0x44u) = vz * 0x1000;
                }

                *EDIT(int16_t, camera + 0u) =
                    (int16_t)(((*VIEW(int32_t, cc + 0x3Cu) + 2048) >> 12) + *VIEW(int16_t, camera + 0u));
                *EDIT(int16_t, camera + 2u) =
                    (int16_t)(((*VIEW(int32_t, cc + 0x40u) + 2048) >> 12) + *VIEW(int16_t, camera + 2u));
                *EDIT(int16_t, camera + 4u) =
                    (int16_t)(((*VIEW(int32_t, cc + 0x44u) + 2048) >> 12) + *VIEW(int16_t, camera + 4u));
            }
        }

        ON_STACK(8) {
            *EDIT(int32_t, IN_FRAME(0)) = spd;
            *EDIT(int32_t, IN_FRAME(4)) = rot_blend;
            b5_call4(c, 0x8C0A7180u, cam_idx, inst + 88u, right_vec, *VIEW(uint32_t, inst + 0xB4u));
        }
    }

    if (b5_call0(c, 0x8C08CE40u) != 0) {
        *EDIT(int32_t, cc + 0x30u) = 3;
    }
}

/* 8C0A7180: aim and smoothly blend camera pitch/roll/yaw toward a target point. */
PORT(8c0a7180) {
    ENTER(0x8C0A7180u);
    int32_t speed = *VIEW(int32_t, c->r[15] + 0u);
    int32_t rot_blend = *VIEW(int32_t, c->r[15] + 4u);
    FRAME(56);

    uint32_t cam_idx = c->r[4];
    uint32_t target = c->r[5];
    uint32_t right_vec = c->r[6];
    uint32_t tface = c->r[7];

    uint32_t camera = b5_call1(c, 0x8C06D260u, cam_idx);
    if (cam_idx > 3u) {
        b5_call0(c, B5_GAMEPAD_CLEAR);
    }

    int16_t dx = (int16_t)(*VIEW(int16_t, target + 0u) - *VIEW(int16_t, camera + 0u));
    int16_t dy = (int16_t)(*VIEW(int16_t, target + 2u) - *VIEW(int16_t, camera + 2u));
    int16_t dz = (int16_t)(*VIEW(int16_t, target + 4u) - *VIEW(int16_t, camera + 4u));

    uint32_t cc = carcam_ptr(cam_idx);
    int32_t hdist = fast_hypot2d(dx, dy);
    int32_t pitch = (int32_t)b5_call2(c, 0x8C08EB40u, (uint32_t)(int32_t)dz, (uint32_t)hdist);
    int32_t cur_p = (int32_t)*VIEW(int16_t, cc + 0x0Cu);
    int32_t dp = (pitch + *VIEW(int32_t, cc + 0x28u)) - cur_p;
    if (dp > 2048) {
        dp -= 4096;
    }
    if (dp < -2048) {
        dp += 4096;
    }
    if (r_abs32(dp) > 64) {
        dp = (dp <= 0) ? -64 : 64;
    }
    *EDIT(int16_t, cc + 0x0Cu) = (int16_t)(cur_p + r_div4096_trunc(dp * ((speed << 4) + 400)));

    int32_t rz = (int32_t)*VIEW(int16_t, right_vec + 4u);
    if (r_abs32(rz) > 64 && (tface == 0 || (*VIEW(int16_t, tface + 6u) & 15) != 2)) {
        int32_t target_roll = r_div4096_trunc(-(rz * 640));
        int32_t cur_r = (int32_t)*VIEW(int16_t, cc + 0x0Eu);
        *EDIT(int16_t, cc + 0x0Eu) = (int16_t)(cur_r + r_div16_trunc(target_roll - cur_r));
    } else {
        int32_t cur_r = (int32_t)*VIEW(int16_t, cc + 0x0Eu);
        int16_t nr = (int16_t)(cur_r - r_div8_trunc(cur_r));
        *EDIT(int16_t, cc + 0x0Eu) = (r_abs32((int32_t)nr) <= 7) ? 0 : nr;
    }

    int32_t yaw = (int32_t)b5_call2(c, 0x8C08EB40u, (uint32_t)(-(int32_t)dx), (uint32_t)(int32_t)dy);
    int32_t cur_y = (int32_t)*VIEW(int16_t, cc + 0x10u);
    int32_t dyaw = yaw - cur_y;
    if (dyaw > 2048) {
        dyaw -= 4096;
    }
    if (dyaw < -2048) {
        dyaw += 4096;
    }
    if (r_abs32(dyaw) > 64) {
        dyaw = (dyaw <= 0) ? -64 : 64;
    }
    int16_t new_y = (int16_t)(cur_y + dyaw);
    *EDIT(int16_t, cc + 0x10u) = new_y;

    int16_t cam_y = *VIEW(int16_t, camera + 0x0Cu);
    int32_t wrap_d = (int32_t)new_y - (int32_t)cam_y;
    if (wrap_d > 2048) {
        *EDIT(int16_t, camera + 0x0Cu) = (int16_t)(cam_y + 4096);
    } else if (wrap_d < -2048) {
        *EDIT(int16_t, cc + 0x10u) = (int16_t)(new_y + 4096);
    }

    int32_t inv_rb = 0x1000 - rot_blend;
    *EDIT(int16_t, camera + 0x08u) = (int16_t)r_div4096_trunc(
        rot_blend * (int32_t)*VIEW(int16_t, camera + 0x08u) +
        inv_rb * (int32_t)*VIEW(int16_t, cc + 0x0Cu));
    *EDIT(int16_t, camera + 0x0Au) = (int16_t)r_div4096_trunc(
        rot_blend * (int32_t)*VIEW(int16_t, camera + 0x0Au) +
        inv_rb * (int32_t)*VIEW(int16_t, cc + 0x0Eu));
    *EDIT(int16_t, camera + 0x0Cu) = (int16_t)(r_div4096_trunc(
        rot_blend * (int32_t)*VIEW(int16_t, camera + 0x0Cu) +
        inv_rb * (int32_t)*VIEW(int16_t, cc + 0x10u)) & 4095);
    *EDIT(int16_t, cc + 0x10u) = (int16_t)(*VIEW(int16_t, cc + 0x10u) & 4095);
}

/* 8C0A7460: position a carcam at the start of a spline flythrough and orient it down the spline. */
PORT(8c0a7460) {
    ENTER(0x8C0A7460u);
    int32_t z_off = *VIEW(int32_t, c->r[15] + 0u);
    FRAME(152);

    uint32_t cam_idx = c->r[4];
    uint32_t sp = c->r[5];
    uint32_t start_key = c->r[6];
    int32_t lookahead = (int32_t)c->r[7];

    uint32_t camera = b5_call1(c, 0x8C06D260u, cam_idx);
    if (cam_idx > 3u) {
        return;
    }

    uint32_t cc = carcam_ptr(cam_idx);
    *EDIT(int16_t, cc + 0x50u) = *VIEW(int16_t, start_key + 0u);
    *EDIT(int16_t, cc + 0x52u) = *VIEW(int16_t, start_key + 2u);
    *EDIT(uint32_t, cc + 0x50u) = *VIEW(uint32_t, cc + 0x50u) & 0xFFFEFFFFu;
    *EDIT(uint32_t, CARCAM_INTRO_SPLINE) = sp;

    uint32_t pos_addr = IN_FRAME(0);     /* 8 bytes */
    uint32_t key2_addr = IN_FRAME(8);    /* 4 bytes */
    uint32_t tan_addr = IN_FRAME(12);    /* 8 bytes */
    uint32_t mat_addr = IN_FRAME(20);    /* 32 bytes */

    b5_call3(c, 0x8C09EE60u, sp, start_key, pos_addr);
    int16_t px = *VIEW(int16_t, pos_addr + 0u);
    int16_t py = *VIEW(int16_t, pos_addr + 2u);
    int16_t pz = *VIEW(int16_t, pos_addr + 4u);

    *EDIT(int16_t, camera + 0u) = px;
    *EDIT(int16_t, camera + 2u) = py;
    *EDIT(int16_t, camera + 4u) = (int16_t)(z_off + pz);
    *EDIT(int16_t, cc + 0x54u) = px;
    *EDIT(int16_t, cc + 0x56u) = py;
    *EDIT(int16_t, cc + 0x58u) = pz;

    uint32_t sp2;
    ON_STACK(8) {
        *EDIT(uint32_t, IN_FRAME(0)) = 0;
        *EDIT(uint32_t, IN_FRAME(4)) = 0;
        sp2 = b5_call4(c, 0x8C0A4A00u, sp, start_key, (uint32_t)lookahead, key2_addr);
    }
    b5_call3(c, 0x8C09EE60u, sp2, key2_addr, cc + 0x6Cu);
    b5_call3(c, 0x8C09DE40u, tan_addr, *VIEW(uint32_t, CARCAM_INTRO_SPLINE), key2_addr);

    int16_t tx = *VIEW(int16_t, tan_addr + 0u);
    int16_t ty = *VIEW(int16_t, tan_addr + 2u);
    int16_t tz = *VIEW(int16_t, tan_addr + 4u);
    int16_t ux = 0, uy = 0, uz = 0x1000;
    *EDIT(int16_t, cc + 0x74u) = (int16_t)(((int32_t)ty * uz - (int32_t)tz * uy) >> 12);
    *EDIT(int16_t, cc + 0x76u) = (int16_t)(-(((int32_t)tx * uz - (int32_t)tz * ux) >> 12));
    *EDIT(int16_t, cc + 0x78u) = (int16_t)(((int32_t)tx * uy - (int32_t)ty * ux) >> 12);

    *EDIT(int16_t, pos_addr + 0u) =
        (int16_t)(*VIEW(int16_t, cc + 0x6Cu) - *VIEW(int16_t, camera + 0u));
    *EDIT(int16_t, pos_addr + 2u) =
        (int16_t)(*VIEW(int16_t, cc + 0x6Eu) - *VIEW(int16_t, camera + 2u));
    *EDIT(int16_t, pos_addr + 4u) =
        (int16_t)(*VIEW(int16_t, cc + 0x70u) - *VIEW(int16_t, camera + 4u));
    b5_call1(c, 0x8C0905C0u, pos_addr);

    int16_t fx = *VIEW(int16_t, pos_addr + 0u);
    int16_t fy = *VIEW(int16_t, pos_addr + 2u);
    int16_t fz = *VIEW(int16_t, pos_addr + 4u);
    int16_t sx = (int16_t)(((int32_t)fy * uz - (int32_t)fz * uy) >> 12);
    int16_t sy = (int16_t)(-(((int32_t)fx * uz - (int32_t)fz * ux) >> 12));
    int16_t sz = (int16_t)(((int32_t)fx * uy - (int32_t)fy * ux) >> 12);

    *EDIT(int16_t, mat_addr + 0x00u) = sx;
    *EDIT(int16_t, mat_addr + 0x02u) = fx;
    *EDIT(int16_t, mat_addr + 0x04u) = ux;
    *EDIT(int16_t, mat_addr + 0x06u) = sy;
    *EDIT(int16_t, mat_addr + 0x08u) = fy;
    *EDIT(int16_t, mat_addr + 0x0Au) = uy;
    *EDIT(int16_t, mat_addr + 0x0Cu) = sz;
    *EDIT(int16_t, mat_addr + 0x0Eu) = fz;
    *EDIT(int16_t, mat_addr + 0x10u) = uz;
    *EDIT(int32_t, mat_addr + 0x14u) = (int32_t)*VIEW(int16_t, camera + 0u);
    *EDIT(int32_t, mat_addr + 0x18u) = (int32_t)*VIEW(int16_t, camera + 2u);
    *EDIT(int32_t, mat_addr + 0x1Cu) = (int32_t)*VIEW(int16_t, camera + 4u);

    b5_call2(c, 0x8C0A7AE0u, cam_idx, mat_addr);
}

/* 8C0A7760: toggle chase camera mode between 0 (near) and 1 (far). */
PORT(8c0a7760) {
    ENTER(0x8C0A7760u);
    uint32_t cam_idx = c->r[4];
    if (cam_idx > 3u) {
        return;
    }
    uint32_t cc = carcam_ptr(cam_idx);
    int32_t mode = *VIEW(int32_t, cc + 0x2Cu);
    if (mode <= 1) {
        int32_t next = mode + 1;
        *EDIT(int32_t, cc + 0x2Cu) = next - (r_div2_trunc(next) * 2);
    }
}

/* 8C0A77C0: return base camera mode for cam_idx, or -1 if out of range. */
PORT(8c0a77c0) {
    ENTER(0x8C0A77C0u);
    uint32_t cam_idx = c->r[4];
    c->r[0] = (cam_idx > 3u) ? 0xFFFFFFFFu : *VIEW(uint32_t, carcam_ptr(cam_idx) + 0x2Cu);
}

/* 8C0A7800: return effective camera mode (override if set, else base mode), or -1. */
PORT(8c0a7800) {
    ENTER(0x8C0A7800u);
    uint32_t cam_idx = c->r[4];
    if (cam_idx > 3u) {
        c->r[0] = 0xFFFFFFFFu;
        return;
    }
    uint32_t cc = carcam_ptr(cam_idx);
    int32_t ov = *VIEW(int32_t, cc + 0x30u);
    c->r[0] = (ov == -1) ? *VIEW(uint32_t, cc + 0x2Cu) : (uint32_t)ov;
}

/* 8C0A7840: set or override camera mode and snap camera to racer matrix when needed. */
PORT(8c0a7840) {
    ENTER(0x8C0A7840u);
    FRAME(28);
    uint32_t cam_idx = c->r[4];
    int32_t req = (int32_t)c->r[5];
    uint32_t inst = c->r[6];
    uint32_t cc = carcam_ptr(cam_idx);

    if (*VIEW(int32_t, cc + 0x2Cu) == 2 || b5_call0(c, 0x8C08CE40u) != 0) {
        c->r[0] = 2u;
        return;
    }

    switch (req) {
    case -1:
        *EDIT(int32_t, cc + 0x30u) = -1;
        b5_call2(c, 0x8C0A7AE0u, cam_idx, *VIEW(uint32_t, inst + 0x30u));
        break;
    case 0:
    case 1:
        *EDIT(int32_t, cc + 0x2Cu) = req;
        break;
    case 2:
        *EDIT(int32_t, cc + 0x2Cu) = 2;
        b5_call2(c, 0x8C0A7AE0u, cam_idx, *VIEW(uint32_t, inst + 0x30u));
        break;
    case 3:
        if (*VIEW(int32_t, cc + 0x30u) == -1) {
            *EDIT(int32_t, cc + 0x30u) = 3;
            b5_call2(c, 0x8C0A7AE0u, cam_idx, *VIEW(uint32_t, inst + 0x30u));
        }
        break;
    case 4:
        if (*VIEW(int32_t, cc + 0x30u) != 4) {
            *EDIT(int32_t, cc + 0x30u) = 4;
            b5_call2(c, 0x8C0A7AE0u, cam_idx, *VIEW(uint32_t, inst + 0x30u));
        }
        break;
    default:
        break;
    }

    int32_t ov = *VIEW(int32_t, cc + 0x30u);
    c->r[0] = (ov == -1) ? *VIEW(uint32_t, cc + 0x2Cu) : (uint32_t)ov;
}

/* 8C0A7940: compute min and max squared distances from a point to all active player cameras. */
PORT(8c0a7940) {
    ENTER(0x8C0A7940u);
    FRAME(56);
    uint32_t pos = c->r[4];
    uint32_t out_min = c->r[5];
    uint32_t out_max = c->r[6];

    int32_t count = (int32_t)b5_call0(c, 0x8C089640u);
    *EDIT(int32_t, out_min) = 0x7FFFFFFF;
    *EDIT(int32_t, out_max) = (int32_t)0x80000001u;
    if (count <= 0) {
        return;
    }

    int32_t i = 0;
    for (;;) {
        uint32_t cam = b5_call1(c, 0x8C06D260u, (uint32_t)i);
        int16_t dx = (int16_t)(*VIEW(int16_t, pos + 0u) - *VIEW(int16_t, cam + 0u));
        int16_t dy = (int16_t)(*VIEW(int16_t, pos + 2u) - *VIEW(int16_t, cam + 2u));
        int16_t dz = (int16_t)(*VIEW(int16_t, pos + 4u) - *VIEW(int16_t, cam + 4u));
        int32_t d2 = (int32_t)dx * dx + (int32_t)dy * dy + (int32_t)dz * dz;
        if (d2 < *VIEW(int32_t, out_min)) {
            *EDIT(int32_t, out_min) = d2;
        }
        if (d2 > *VIEW(int32_t, out_max)) {
            *EDIT(int32_t, out_max) = d2;
        }
        i++;
        if (i >= count) {
            break;
        }
        SPEND(42);
    }
}

/* 8C0A7A20: detach cam_idx from its previous racer, attach to racer, and snap behind it. */
PORT(8c0a7a20) {
    ENTER(0x8C0A7A20u);
    FRAME(56);
    uint32_t cam_idx = c->r[4];
    uint32_t racer = c->r[5];
    if (cam_idx > 3u) {
        return;
    }

    uint32_t cc = carcam_ptr(cam_idx);
    uint32_t prev = b5_call1(c, 0x8C0ADCC0u, *VIEW(uint32_t, cc + 4u));
    if (prev != 0) {
        if (*VIEW(uint32_t, prev + 0x0Cu) == cam_idx) {
            *EDIT(int32_t, prev + 0x0Cu) = -1;
        }
        if (*VIEW(uint32_t, prev + 0x10u) == cam_idx) {
            *EDIT(int32_t, prev + 0x10u) = -1;
        }
    }

    if (*VIEW(int32_t, racer + 0x0Cu) < 0) {
        *EDIT(uint32_t, racer + 0x0Cu) = cam_idx;
    } else {
        *EDIT(uint32_t, racer + 0x10u) = cam_idx;
    }
    if (*VIEW(int32_t, racer + 0x0Cu) == *VIEW(int32_t, racer + 0x10u)) {
        b5_call0(c, B5_GAMEPAD_CLEAR);
    }

    *EDIT(uint32_t, cc + 4u) = *VIEW(uint32_t, racer);
    uint32_t mat_addr = IN_FRAME(0);
    uint32_t rinst = *VIEW(uint32_t, racer + 8u);
    b5_call2(c, 0x8C062800u, rinst + 96u, mat_addr);
    *EDIT(int32_t, mat_addr + 0x14u) = (int32_t)*VIEW(int16_t, rinst + 0x58u);
    *EDIT(int32_t, mat_addr + 0x18u) = (int32_t)*VIEW(int16_t, rinst + 0x5Au);
    *EDIT(int32_t, mat_addr + 0x1Cu) = (int32_t)*VIEW(int16_t, rinst + 0x5Cu);
    b5_call2(c, 0x8C0A7AE0u, cam_idx, mat_addr);
}

/* 8C0A7AE0: snap camera position and orientation directly behind a 3x3+t matrix. */
PORT(8c0a7ae0) {
    ENTER(0x8C0A7AE0u);
    FRAME(88);
    uint32_t cam_idx = c->r[4];
    uint32_t mat = c->r[5];

    uint32_t camera = b5_call1(c, 0x8C06D260u, cam_idx);
    int is_mp = ((int32_t)b5_call0(c, 0x8C089640u) > 1);
    if (mat == 0) {
        return;
    }

    uint32_t cc = carcam_ptr(cam_idx);
    int32_t eff_mode = *VIEW(int32_t, cc + 0x30u);
    if (eff_mode == -1) {
        eff_mode = *VIEW(int32_t, cc + 0x2Cu);
    }

    int32_t h = carcam_cfg_val(eff_mode, 0u, is_mp);
    int32_t d = carcam_cfg_val(eff_mode, 4u, is_mp);
    int32_t p = carcam_cfg_val(eff_mode, 8u, is_mp);
    *EDIT(int32_t, cc + 0x20u) = h;
    *EDIT(int32_t, cc + 0x24u) = d;
    *EDIT(int32_t, cc + 0x28u) = p;
    *EDIT(int32_t, cc + 0x3Cu) = 0;
    *EDIT(int32_t, cc + 0x40u) = 0;
    *EDIT(int32_t, cc + 0x44u) = 0;

    int16_t fx = *VIEW(int16_t, mat + 0x02u);
    int16_t fy = *VIEW(int16_t, mat + 0x08u);
    int16_t fz = *VIEW(int16_t, mat + 0x0Eu);
    int16_t ux = *VIEW(int16_t, mat + 0x04u);
    int16_t uy = *VIEW(int16_t, mat + 0x0Au);
    int16_t uz = *VIEW(int16_t, mat + 0x10u);
    int16_t tx = *VIEW(int16_t, mat + 0x14u);
    int16_t ty = *VIEW(int16_t, mat + 0x18u);
    int16_t tz = *VIEW(int16_t, mat + 0x1Cu);

    int16_t cx = (int16_t)((((int32_t)d * fx) >> 12) + (((int32_t)ux * h) >> 12) + tx);
    int16_t cy = (int16_t)((((int32_t)d * fy) >> 12) + (((int32_t)uy * h) >> 12) + ty);
    int16_t cz = (int16_t)((((int32_t)d * fz) >> 12) + (((int32_t)uz * h) >> 12) + tz);
    *EDIT(int16_t, camera + 0u) = cx;
    *EDIT(int16_t, camera + 2u) = cy;
    *EDIT(int16_t, camera + 4u) = cz;

    int16_t vx = (int16_t)(tx - cx);
    int16_t vy = (int16_t)(ty - cy);
    int16_t vz = (int16_t)(tz - cz);
    *EDIT(int32_t, cc + 0x14u) = (int32_t)vx;
    *EDIT(int32_t, cc + 0x18u) = (int32_t)vy;
    *EDIT(int32_t, cc + 0x1Cu) = (int32_t)vz;

    int16_t a = (int16_t)((vx < 0) ? -vx : vx);
    int16_t b = (int16_t)((vy < 0) ? -vy : vy);
    int16_t e = (int16_t)((vz < 0) ? -vz : vz);
    if (a > b) { int16_t t = a; a = b; b = t; }
    if (b > e) { int16_t t = b; b = e; e = t; }
    if (a > b) { int16_t t = a; a = b; b = t; }
    int32_t approx = r_div8_trunc((int32_t)e * 30 + (int32_t)b * 12 + (int32_t)a * 9);
    if (approx != 0) {
        int32_t nx = (int16_t)b5_sdiv(c, *VIEW(int32_t, cc + 0x14u) << 14, approx);
        int32_t ny = (int16_t)b5_sdiv(c, *VIEW(int32_t, cc + 0x18u) << 14, approx);
        int32_t nz = (int16_t)b5_sdiv(c, *VIEW(int32_t, cc + 0x1Cu) << 14, approx);
        *EDIT(int32_t, cc + 0x14u) = nx;
        *EDIT(int32_t, cc + 0x18u) = ny;
        *EDIT(int32_t, cc + 0x1Cu) = nz;
    }

    int32_t hdist = fast_hypot2d(vx, vy);
    int16_t pitch = (int16_t)b5_call2(c, 0x8C08EB40u, (uint32_t)(int32_t)vz, (uint32_t)hdist);
    *EDIT(int16_t, camera + 0x08u) = (int16_t)(pitch + *VIEW(int16_t, cc + 0x28u));
    *EDIT(int16_t, camera + 0x0Au) = 0;
    *EDIT(int16_t, camera + 0x0Cu) =
        (int16_t)b5_call2(c, 0x8C08EB40u, (uint32_t)(-(int32_t)vx), (uint32_t)(int32_t)vy);

    *EDIT(int16_t, cc + 0x0Cu) = *VIEW(int16_t, camera + 0x08u);
    *EDIT(int16_t, cc + 0x0Eu) = *VIEW(int16_t, camera + 0x0Au);
    *EDIT(int16_t, cc + 0x10u) = *VIEW(int16_t, camera + 0x0Cu);
    *EDIT(int16_t, cc + 0x12u) = *VIEW(int16_t, camera + 0x0Eu);
}

/* 8C0A7EC0: set the active intro flythrough spline pointer. */
PORT(8c0a7ec0) {
    ENTER(0x8C0A7EC0u);
    *EDIT(uint32_t, CARCAM_INTRO_SPLINE) = c->r[4];
}

/* 8C0A7EE0: trigger a chase-camera jolt/damping pulse on cam_idx. */
PORT(8c0a7ee0) {
    ENTER(0x8C0A7EE0u);
    uint32_t cam_idx = c->r[4];
    int32_t val = (int32_t)c->r[5];
    if (cam_idx > 3u) {
        return;
    }
    uint32_t cc = carcam_ptr(cam_idx);
    *EDIT(int32_t, cc + 0x38u) = 0;
    *EDIT(int32_t, cc + 0x34u) = val;
    *EDIT(int32_t, cc + 0x3Cu) = *VIEW(int32_t, cc + 0x3Cu) >> 1;
    *EDIT(int32_t, cc + 0x40u) = *VIEW(int32_t, cc + 0x40u) >> 1;
    *EDIT(int32_t, cc + 0x44u) = *VIEW(int32_t, cc + 0x44u) >> 1;
}

/* 8C0A7F20: set min and max dynamic FOV limits (with 190/200 defaults). */
PORT(8c0a7f20) {
    ENTER(0x8C0A7F20u);
    int32_t min_fov = (int32_t)c->r[4];
    int32_t max_fov = (int32_t)c->r[5];
    if (min_fov <= 0) {
        min_fov = 190;
    }
    if (max_fov <= 0) {
        max_fov = 200;
    }
    *EDIT(int32_t, CARCAM_FOV_MIN) = min_fov;
    *EDIT(int32_t, CARCAM_FOV_MAX) = max_fov;
}

/* ============================================================================================== */
/* Racer Per-Frame Update, Physics, Audio, Animation, Collision, & Render (0x8C0A7F60..0x8C0AD4B0)*/
/* ============================================================================================== */

/* 8C0A7F60: top-level per-frame racer update. */
PORT(8c0a7f60) {
    ENTER(0x8C0A7F60u);
    FRAME(16);
    uint32_t racer = c->r[4];
    uint32_t inst = c->r[5];
    if (racer == 0) {
        b5_call0(c, B5_GAMEPAD_CLEAR);
    }
    if (inst == 0) {
        b5_call0(c, B5_GAMEPAD_CLEAR);
    }

    b5_call1(c, 0x8C0A4640u, racer);
    b5_call1(c, 0x8C0A9D00u, racer);
    if (b5_call2(c, 0x8C0A80A0u, racer, inst) != 0) {
        b5_call2(c, 0x8C0A8560u, racer, inst);
        b5_call2(c, 0x8C0A89A0u, racer, inst);
        b5_call2(c, 0x8C0A8E60u, racer, inst);
        b5_call2(c, 0x8C0AA020u, racer, inst);
        b5_call2(c, 0x8C0AA720u, racer, inst);
        b5_call1(c, 0x8C0A9C00u, racer);
        *EDIT(int16_t, inst + 0x58u) =
            (int16_t)(((*VIEW(int32_t, racer + 0x14u) + 2048) >> 12) + *VIEW(int16_t, inst + 0x58u));
        *EDIT(int16_t, inst + 0x5Au) =
            (int16_t)(((*VIEW(int32_t, racer + 0x18u) + 2048) >> 12) + *VIEW(int16_t, inst + 0x5Au));
        *EDIT(int16_t, inst + 0x5Cu) =
            (int16_t)(((*VIEW(int32_t, racer + 0x1Cu) + 2048) >> 12) + *VIEW(int16_t, inst + 0x5Cu));
    } else {
        b5_call2(c, 0x8C0A8E60u, racer, inst);
    }
    b5_call2(c, 0x8C0A8FE0u, racer, inst);
    b5_call1(c, 0x8C089C20u, racer);
}

/* 8C0A80A0: read player/AI pad input and update steering, throttle, powerslide, and items. */
PORT(8c0a80a0) {
    ENTER(0x8C0A80A0u);
    FRAME(32);
    uint32_t racer = c->r[4];
    uint32_t inst = c->r[5];

    uint32_t gt = *VIEW(uint32_t, RACER_GAMETRACKER_PTR);
    if (*VIEW(int16_t, gt + 0x18104u) == 4) {
        c->r[0] = 0;
        return;
    }
    uint32_t pad = b5_call2(c, 0x8C0A0240u, racer, inst);
    if (pad == 0) {
        c->r[0] = 0;
        return;
    }

    uint32_t held = *VIEW(uint32_t, pad + 0u);
    uint32_t pressed = *VIEW(uint32_t, pad + 4u);
    int32_t stick_x = *VIEW(int32_t, pad + 12u);
    int32_t stick_y = *VIEW(int32_t, pad + 16u);

    if ((pressed & *VIEW(uint32_t, RACER_BTN_HOP)) != 0) {
        *EDIT(int32_t, racer + 0xA0u) = 20;
        *EDIT(int32_t, racer + 0x78u) = 0;
    }

    if (r_abs32(stick_x) <= 15) {
        *EDIT(int32_t, racer + 0x78u) = r_div8_trunc(*VIEW(int32_t, racer + 0x78u));
    }
    if (r_abs32(*VIEW(int32_t, racer + 0x78u)) <= 7) {
        *EDIT(int32_t, racer + 0x78u) = 0;
    }
    *EDIT(int32_t, racer + 0x78u) =
        r_div8_trunc(*VIEW(int32_t, racer + 0x78u) * 5 + stick_x * 3);
    *EDIT(int16_t, racer + 0x7Cu) = (int16_t)r_div2_trunc((int32_t)*VIEW(int16_t, racer + 0x7Cu) + stick_y);

    int32_t accel = *VIEW(int32_t, racer + 0x70u);
    if ((held & *VIEW(uint32_t, RACER_BTN_ACCEL)) != 0) {
        accel += 0x6000;
    }
    *EDIT(int32_t, racer + 0x70u) = r_div2_trunc(accel);

    int32_t brake = 0;
    if ((held & *VIEW(uint32_t, RACER_BTN_BRAKE)) != 0) {
        brake = (*VIEW(int16_t, racer + 0x82u) <= 3) ? 512 : 0;
    }
    *EDIT(int32_t, racer + 0x74u) = brake;
    if ((held & *VIEW(uint32_t, RACER_BTN_BRAKE)) != 0) {
        *EDIT(int16_t, racer + 0x9Eu) = 0;
        *EDIT(int16_t, racer + 0x9Cu) = 0;
        *EDIT(int16_t, racer + 0x80u) = 0;
        *EDIT(int16_t, racer + 0xBAu) = 0;
        *EDIT(int16_t, racer + 0xB6u) = 0;
    }

    if (stick_y > 64 && (*VIEW(int32_t, racer + 0x64u) <= 7 || *VIEW(int16_t, racer + 0x84u) != 0)) {
        *EDIT(int16_t, racer + 0x84u) = 2;
        int32_t cur_a = *VIEW(int32_t, racer + 0x70u);
        *EDIT(int32_t, racer + 0x70u) = cur_a + r_div2_trunc(cur_a - 12288);
        *EDIT(int32_t, racer + 0x74u) = 0;
    } else if (*VIEW(int16_t, racer + 0x84u) == 2) {
        *EDIT(int16_t, racer + 0x84u) = 1;
    }

    int32_t clamped_a = *VIEW(int32_t, racer + 0x70u);
    if (clamped_a < -0x6000) {
        clamped_a = -0x6000;
    }
    if (clamped_a > 0x6000) {
        clamped_a = 0x6000;
    }
    *EDIT(int32_t, racer + 0x70u) = clamped_a;

    if ((held & *VIEW(uint32_t, RACER_BTN_HOP)) != 0) {
        if (*VIEW(int16_t, racer + 0x9Cu) == 0 &&
            r_abs32(stick_x) > 63 &&
            r_abs32(*VIEW(int32_t, racer + 0x78u)) > 31 &&
            *VIEW(int32_t, racer + 0x64u) > 32 &&
            *VIEW(int16_t, racer + 0x82u) <= 3 &&
            *VIEW(int16_t, racer + 0x84u) == 0 &&
            *VIEW(int32_t, racer + 0x1Cu) <= -0x5000) {
            int16_t dir = (*VIEW(int32_t, racer + 0x78u) < 0) ? -1 : 1;
            *EDIT(int16_t, racer + 0x9Cu) = dir;
            *EDIT(int16_t, racer + 0x9Eu) = 0;
        }
        if (*VIEW(int16_t, racer + 0x9Cu) != 0) {
            *EDIT(int32_t, racer + 0x70u) = 0x6000;
            int16_t charge = (int16_t)(*VIEW(int16_t, racer + 0x9Eu) + 1);
            *EDIT(int16_t, racer + 0x9Eu) = charge;
            if (charge > 83) {
                *EDIT(int16_t, racer + 0x9Cu) = 0;
                *EDIT(int16_t, racer + 0x9Eu) = 0;
                b5_call3(c, 0x8C0A0F80u, racer, inst, 8u);
                b5_call4(c, 0x8C0D5F80u, 2048u, 93u, 64u, 0u);
            }
        }
    } else if (*VIEW(int16_t, racer + 0x9Cu) != 0) {
        *EDIT(int16_t, racer + 0x9Cu) = 0;
        if (*VIEW(int16_t, racer + 0x82u) > 3) {
            *EDIT(int16_t, racer + 0x9Eu) = 0;
        } else {
            int16_t charge = *VIEW(int16_t, racer + 0x9Eu);
            int16_t dur;
            if ((uint16_t)(charge - 16) <= 19u || (uint16_t)(charge - 46) <= 37u) {
                dur = 32;
            } else if ((uint16_t)(charge - 36) <= 9u) {
                dur = 78;
            } else {
                dur = 6;
            }
            *EDIT(int16_t, racer + 0x9Eu) = dur;
            *EDIT(int16_t, racer + 0xBAu) = 48;
            *EDIT(int32_t, racer + 0x78u) = 0;
            gt = *VIEW(uint32_t, RACER_GAMETRACKER_PTR);
            if (b5_call1(c, 0x8C08CE00u, (uint16_t)*VIEW(int16_t, gt + 0x18100u)) == 3u) {
                *EDIT(int16_t, racer + 0xBAu) = (int16_t)(*VIEW(int16_t, racer + 0xBAu) + 8);
            }
            int16_t cur_d = *VIEW(int16_t, racer + 0x9Eu);
            if ((uint16_t)(cur_d - 16) <= 19u || (uint16_t)(cur_d - 46) <= 37u) {
                *EDIT(int16_t, racer + 0xBAu) = (int16_t)r_div2_trunc((int32_t)*VIEW(int16_t, racer + 0xBAu));
            } else if (cur_d <= 6) {
                *EDIT(int16_t, racer + 0xBAu) = 0;
            }
        }
    }

    if ((pressed & *VIEW(uint32_t, RACER_BTN_FIRE)) != 0) {
        if (b5_call1(c, 0x8C089AC0u, *VIEW(uint32_t, racer)) == 0) {
            uint32_t inv = *VIEW(uint32_t, racer + 0x100u);
            if (*VIEW(uint32_t, inv + 8u) != 0) {
                b5_call2(c, 0x8C06EBA0u, inv, 0u);
                uint32_t item = *VIEW(uint32_t, inv + 8u);
                if (*VIEW(int16_t, item + 0x1Au) <= 0) {
                    b5_call2(c, 0x8C06EE60u, inv, item);
                    b5_call2(c, 0x8C0899E0u, *VIEW(uint32_t, racer), (uint32_t)-1);
                    b5_call1(c, 0x8C089BA0u, *VIEW(uint32_t, racer));
                }
                b5_call2(c, 0x8C08D140u, *VIEW(uint32_t, racer), *VIEW(uint32_t, racer + 8u));
            }
        }
    }

    if ((pressed & *VIEW(uint32_t, RACER_BTN_CAM)) != 0) {
        b5_call1(c, 0x8C0A7760u, *VIEW(uint32_t, racer + 0x0Cu));
        b5_call1(c, 0x8C0A7760u, *VIEW(uint32_t, racer + 0x10u));
    }

    if ((pressed & *VIEW(uint32_t, RACER_BTN_HONK)) != 0 && *VIEW(int16_t, racer + 0x86u) == 0) {
        *EDIT(int16_t, racer + 0x86u) = 1;
    }

    if (*VIEW(int32_t, racer + 0x0Cu) >= 0 && b5_call0(c, 0x8C08CE40u) == 0) {
        int32_t cur_cam = (int32_t)b5_call1(c, 0x8C0A7800u, *VIEW(uint32_t, racer + 0x0Cu));
        uint32_t lb = *VIEW(uint32_t, pad + 0u) & *VIEW(uint32_t, RACER_BTN_LOOKBACK);
        if (lb != 0 && cur_cam != 3) {
            b5_call3(c, 0x8C0A7840u, *VIEW(uint32_t, racer + 0x0Cu), 3u, inst);
        } else if (lb == 0 && cur_cam == 3) {
            b5_call3(c, 0x8C0A7840u, *VIEW(uint32_t, racer + 0x0Cu), (uint32_t)-1, inst);
        }
    }

    uint32_t p2 = *VIEW(uint32_t, pad + 4u);
    if (*VIEW(uint32_t, RACER_DBG_WEAPON_CYCLE) != 0 &&
        (p2 & *VIEW(uint32_t, RACER_BTN_DBG_WPN)) != 0) {
        uint32_t cur_item = *VIEW(uint32_t, *VIEW(uint32_t, racer + 0x100u) + 8u);
        int32_t prev_id = (cur_item != 0) ? (int32_t)b5_call1(c, 0x8C0CFDC0u, cur_item + 8u) : -1;
        for (;;) {
            int32_t next_id = (int32_t)b5_call2(c, 0x8C0CF7A0u, inst, (uint32_t)-1);
            if (prev_id != next_id) {
                break;
            }
            SPEND(6);
        }
        p2 = *VIEW(uint32_t, pad + 4u);
    }

    if ((p2 & 1024u) != 0 && *VIEW(int32_t, racer + 4u) >= 0) {
        b5_call1(c, 0x8C08C340u, *VIEW(uint32_t, racer + 4u));
    }
    c->r[0] = 1u;
}

/* 8C0A8560: update racer basis vectors, surface pitch/roll, steering yaw, and body slide angle. */
PORT(8c0a8560) {
    ENTER(0x8C0A8560u);
    FRAME(80);
    uint32_t racer = c->r[4];
    uint32_t inst = c->r[5];

    uint32_t mat_addr = IN_FRAME(0);    /* 32 bytes */
    uint32_t vel_addr = IN_FRAME(32);   /* 8 bytes */
    b5_call2(c, 0x8C062800u, inst + 96u, mat_addr);

    *EDIT(int16_t, racer + 0x54u) = *VIEW(int16_t, mat_addr + 0x00u);
    *EDIT(int16_t, racer + 0x56u) = *VIEW(int16_t, mat_addr + 0x06u);
    *EDIT(int16_t, racer + 0x58u) = *VIEW(int16_t, mat_addr + 0x0Cu);
    *EDIT(int16_t, racer + 0x4Cu) = *VIEW(int16_t, mat_addr + 0x02u);
    *EDIT(int16_t, racer + 0x4Eu) = *VIEW(int16_t, mat_addr + 0x08u);
    *EDIT(int16_t, racer + 0x50u) = *VIEW(int16_t, mat_addr + 0x0Eu);
    *EDIT(int16_t, racer + 0x5Cu) = *VIEW(int16_t, mat_addr + 0x04u);
    *EDIT(int16_t, racer + 0x5Eu) = *VIEW(int16_t, mat_addr + 0x0Au);
    *EDIT(int16_t, racer + 0x60u) = *VIEW(int16_t, mat_addr + 0x10u);

    if (*VIEW(int32_t, racer + 0x64u) > 16) {
        if (*VIEW(int16_t, racer + 0x82u) > 3) {
            *EDIT(int32_t, racer + 0x90u) = 0;
            *EDIT(int32_t, racer + 0x94u) = 0;
            *EDIT(int32_t, racer + 0x98u) = 0x1000;
        }
        int32_t pitch = (int32_t)b5_call2(c, 0x8C08EB40u,
                                          (uint32_t)(-*VIEW(int32_t, racer + 0x94u)),
                                          *VIEW(uint32_t, racer + 0x98u));
        int32_t roll = (int32_t)b5_call2(c, 0x8C08EB40u,
                                         *VIEW(uint32_t, racer + 0x90u),
                                         *VIEW(uint32_t, racer + 0x98u));
        if (pitch > 2048) pitch -= 4096;
        if (pitch < -2048) pitch += 4096;
        if (roll > 2048) roll -= 4096;
        if (roll < -2048) roll += 4096;

        if (*VIEW(int16_t, racer + 0x82u) > 3) {
            *EDIT(int16_t, inst + 0x60u) =
                (int16_t)r_div16_trunc((int32_t)*VIEW(int16_t, inst + 0x60u) * 15 + pitch);
            *EDIT(int16_t, inst + 0x62u) =
                (int16_t)r_div16_trunc((int32_t)*VIEW(int16_t, inst + 0x62u) * 15 + roll);
        } else {
            *EDIT(int16_t, inst + 0x60u) =
                (int16_t)((uint32_t)((int32_t)*VIEW(int16_t, inst + 0x60u) * 3 + pitch) >> 2);
            *EDIT(int16_t, inst + 0x62u) =
                (int16_t)((uint32_t)((int32_t)*VIEW(int16_t, inst + 0x62u) * 3 + roll) >> 2);
        }
    }

    *EDIT(int16_t, vel_addr + 0u) = (int16_t)(*VIEW(int32_t, racer + 0x14u) >> 12);
    *EDIT(int16_t, vel_addr + 2u) = (int16_t)(*VIEW(int32_t, racer + 0x18u) >> 12);
    *EDIT(int16_t, vel_addr + 4u) = (int16_t)(*VIEW(int32_t, racer + 0x1Cu) >> 12);
    b5_call1(c, 0x8C0905C0u, vel_addr);

    int32_t abs_steer = r_abs32(*VIEW(int32_t, racer + 0x78u));
    int32_t slip = (int32_t)b5_call2(c, 0x8C08EF80u, vel_addr, racer + 0x4Cu);
    if (slip > 2048) slip -= 4096;
    if (slip < -2048) slip += 4096;
    int16_t rev = *VIEW(int16_t, racer + 0x84u);
    if (rev != 0) {
        slip -= 2048;
    }

    uint32_t ai = racer_ai_ptr(*VIEW(int32_t, racer));
    int16_t slide = *VIEW(int16_t, racer + 0x9Cu);
    if (slide != 0) {
        int32_t steer = *VIEW(int32_t, racer + 0x78u);
        int32_t mult = ((int32_t)slide * steer <= 0) ? 3 : 2;
        int32_t target = ((slide < 0) ? (-mult * steer) : (mult * steer)) + 800;
        if (target != slip) {
            int32_t diff = (slide < 0) ? (target - slip) : (slip - target);
            *EDIT(int16_t, inst + 0x64u) =
                (int16_t)((r_div8_trunc(diff) + (int32_t)*VIEW(int16_t, inst + 0x64u)) & 4095);
        }
        int32_t ai_st = *VIEW(int32_t, ai);
        if (ai_st != 8 && ai_st != 6 && *VIEW(int32_t, ai + 0x12Cu) == 0) {
            int16_t byaw = (int16_t)((-(int32_t)*VIEW(int16_t, racer + 0x9Eu) * (int32_t)slide) << 4);
            *EDIT(int16_t, racer + 0x30u) = byaw;
            int32_t max_y = *VIEW(int32_t, racer + 0xB0u);
            if (r_abs32((int32_t)byaw) > max_y) {
                *EDIT(int16_t, racer + 0x30u) = (int16_t)(-max_y * (int32_t)slide);
            }
        }
        return;
    }

    int32_t steer = *VIEW(int32_t, racer + 0x78u);
    if (steer != 0 && *VIEW(int32_t, racer + 0x64u) > 5) {
        if (slip < abs_steer + 240) {
            int32_t d = (rev != 0) ? steer : -steer;
            *EDIT(int16_t, inst + 0x64u) =
                (int16_t)(r_div4_trunc(d) + (int32_t)*VIEW(int16_t, inst + 0x64u));
        }
        *EDIT(int16_t, inst + 0x64u) = (int16_t)(*VIEW(int16_t, inst + 0x64u) & 4095);
        int32_t ai_st = *VIEW(int32_t, ai);
        if (ai_st != 8 && ai_st != 6 && *VIEW(int32_t, ai + 0x12Cu) == 0) {
            *EDIT(int16_t, racer + 0x30u) =
                (int16_t)r_div2_trunc((int32_t)*VIEW(int16_t, racer + 0x30u) - steer);
        }
        return;
    }

    if (*VIEW(int16_t, racer + 0x82u) > 3) {
        return;
    }
    if (*VIEW(int32_t, racer + 0x14u) + *VIEW(int32_t, racer + 0x18u) > 0x1FFFF) {
        int32_t d = r_div4_trunc(slip);
        int32_t cross = (int32_t)*VIEW(int16_t, vel_addr + 0u) * (int32_t)*VIEW(int16_t, racer + 0x4Eu) -
                        (int32_t)*VIEW(int16_t, vel_addr + 2u) * (int32_t)*VIEW(int16_t, racer + 0x4Cu);
        if (cross > 0) {
            d = -d;
        }
        if (d > 32) d = 32;
        if (d < -32) d = -32;
        *EDIT(int16_t, inst + 0x64u) = (int16_t)(d + (int32_t)*VIEW(int16_t, inst + 0x64u));
    }

    int32_t ai_st = *VIEW(int32_t, ai);
    if (ai_st != 8 && ai_st != 6 && *VIEW(int32_t, ai + 0x12Cu) == 0) {
        int32_t v = (int32_t)*VIEW(int16_t, racer + 0x30u) * 11;
        if (v < 0) {
            v += 15;
        }
        *EDIT(int16_t, racer + 0x30u) = (int16_t)((uint32_t)v >> 4);
    }
}

/* 8C0A89A0: apply gravity, drive thrust, boost, hop, drag, and lateral grip to racer velocity. */
PORT(8c0a89a0) {
    ENTER(0x8C0A89A0u);
    FRAME(76);
    uint32_t racer = c->r[4];
    uint32_t inst = c->r[5];
    if (*VIEW(uint32_t, inst + 0x30u) == 0) {
        return;
    }

    *EDIT(uint32_t, inst + 0x18u) = *VIEW(uint32_t, inst + 0x18u) | 256u;
    int32_t fx = 0;
    int32_t fy = 0;
    int32_t fz = -0x5000;

    if (*VIEW(int16_t, racer + 0x82u) == 0 &&
        *VIEW(uint32_t, inst + 0xB4u) != 0 &&
        (*VIEW(uint32_t, inst + 0x10u) & 2048u) == 0 &&
        *VIEW(int16_t, inst + 0xECu) > *VIEW(int16_t, inst + 0x5Cu) - 50) {
        int32_t n_dot = -((*VIEW(int32_t, racer + 0x98u) * -5) >> 12);
        if (n_dot > 0) {
            fx += *VIEW(int32_t, racer + 0x90u) * n_dot;
            fy += *VIEW(int32_t, racer + 0x94u) * n_dot;
            fz += *VIEW(int32_t, racer + 0x98u) * n_dot;
        }
    }

    int32_t thrust = *VIEW(int32_t, racer + 0x70u);
    if (thrust != 0 && *VIEW(int16_t, racer + 0x82u) <= 3) {
        fx += (thrust * (int32_t)*VIEW(int16_t, racer + 0x4Cu)) >> 12;
        fy += (thrust * (int32_t)*VIEW(int16_t, racer + 0x4Eu)) >> 12;
        fz += (thrust * (int32_t)*VIEW(int16_t, racer + 0x50u)) >> 12;
    }

    if ((*VIEW(int16_t, racer + 0x9Cu) == 0 && *VIEW(int16_t, racer + 0x9Eu) != 0) ||
        *VIEW(int16_t, racer + 0x80u) != 0) {
        fx += (int32_t)*VIEW(int16_t, racer + 0x4Cu) * 8;
        fy += (int32_t)*VIEW(int16_t, racer + 0x4Eu) * 8;
    }

    int32_t hop = *VIEW(int32_t, racer + 0xA0u);
    if (hop != 0 && *VIEW(int16_t, racer + 0x82u) <= 3) {
        fx += hop * (int32_t)*VIEW(int16_t, racer + 0x5Cu);
        fy += hop * (int32_t)*VIEW(int16_t, racer + 0x5Eu);
        fz = hop * (int32_t)*VIEW(int16_t, racer + 0x60u);
        if (*VIEW(int32_t, racer + 0x1Cu) < -0x14000) {
            *EDIT(int32_t, racer + 0x1Cu) = -0x14000;
        }
        *EDIT(int16_t, racer + 0x82u) = 5;
    }
    *EDIT(int32_t, racer + 0xA0u) = 0;

    int32_t vx = *VIEW(int32_t, racer + 0x14u);
    int32_t vy = *VIEW(int32_t, racer + 0x18u);
    int32_t vz = *VIEW(int32_t, racer + 0x1Cu);
    int32_t vx12 = (vx + 2048) >> 12;
    int32_t vy12 = (vy + 2048) >> 12;
    int32_t vz12 = (vz + 2048) >> 12;

    int32_t fwd_dot;
    if (*VIEW(int32_t, racer + 0x64u) <= 63) {
        fwd_dot = (vx * (int32_t)*VIEW(int16_t, racer + 0x4Cu) +
                   vy * (int32_t)*VIEW(int16_t, racer + 0x4Eu) +
                   vz * (int32_t)*VIEW(int16_t, racer + 0x50u)) >> 12;
    } else {
        fwd_dot = vx12 * (int32_t)*VIEW(int16_t, racer + 0x4Cu) +
                  vy12 * (int32_t)*VIEW(int16_t, racer + 0x4Eu) +
                  vz12 * (int32_t)*VIEW(int16_t, racer + 0x50u);
    }

    *EDIT(int16_t, racer + 0x84u) =
        (fwd_dot < 0 || *VIEW(int16_t, racer + 0x84u) == 2) ? 1 : 0;

    if (fwd_dot != 0 && *VIEW(int16_t, racer + 0x82u) <= 3) {
        int32_t drag_a = *VIEW(int32_t, racer + 0xA4u);
        int32_t drag_b = *VIEW(int32_t, racer + 0x74u);
        if (drag_a != 0 || drag_b != 0) {
            int32_t drag = (drag_b >= drag_a) ? drag_b : drag_a;
            int32_t prod = drag * fwd_dot;
            int32_t d = prod >> 12;
            if (*VIEW(int32_t, racer + 0x70u) != 0) {
                d = (d + (prod < 0 ? 1 : 0)) >> 1;
            }
            fx -= (d * (int32_t)*VIEW(int16_t, racer + 0x4Cu) + 2048) >> 12;
            fy -= (d * (int32_t)*VIEW(int16_t, racer + 0x4Eu) + 2048) >> 12;
            fz -= (d * (int32_t)*VIEW(int16_t, racer + 0x50u) + 2048) >> 12;
        }
    }

    int32_t grip_scale;
    if (*VIEW(int16_t, racer + 0x84u) != 0) {
        grip_scale = 3900;
    } else if (*VIEW(int16_t, racer + 0x9Cu) != 0) {
        grip_scale = (int32_t)*VIEW(int16_t, racer + 0x9Eu) * 8 + 60;
        if (grip_scale > 520) {
            grip_scale = 520;
        }
    } else if (*VIEW(int16_t, racer + 0x9Eu) == 0 &&
               *VIEW(int32_t, racer + 0x78u) != 0 &&
               *VIEW(int32_t, racer + 0x64u) > 5) {
        grip_scale = (*VIEW(int32_t, racer + 0x64u) > 32)
                         ? (r_abs32(*VIEW(int32_t, racer + 0x78u)) * 8 + 2048)
                         : 0;
        if (*VIEW(int32_t, racer + 0x70u) == 0 || *VIEW(int32_t, racer + 0x74u) != 0) {
            grip_scale = r_div4096_trunc(grip_scale * 0x15E0);
        }
    } else {
        grip_scale = (*VIEW(int16_t, racer + 0x9Cu) == 0 && *VIEW(int16_t, racer + 0x9Eu) != 0)
                         ? 2048
                         : 0x1000;
    }

    int32_t grip = (int32_t)b5_call1(c, 0x8C0ABF40u, racer);
    if (grip_scale != 0) {
        grip = (grip_scale * grip) >> 12;
    }

    int32_t side_dot;
    if (*VIEW(int32_t, racer + 0x64u) <= 63) {
        side_dot = (*VIEW(int32_t, racer + 0x14u) * (int32_t)*VIEW(int16_t, racer + 0x54u) +
                    *VIEW(int32_t, racer + 0x18u) * (int32_t)*VIEW(int16_t, racer + 0x56u) +
                    *VIEW(int32_t, racer + 0x1Cu) * (int32_t)*VIEW(int16_t, racer + 0x58u)) >> 12;
    } else {
        side_dot = vx12 * (int32_t)*VIEW(int16_t, racer + 0x54u) +
                   vy12 * (int32_t)*VIEW(int16_t, racer + 0x56u) +
                   vz12 * (int32_t)*VIEW(int16_t, racer + 0x58u);
    }

    int32_t lat = (grip * side_dot) >> 12;
    if (lat != 0) {
        fx -= (lat * (int32_t)*VIEW(int16_t, racer + 0x54u) + 2048) >> 12;
        fy -= (lat * (int32_t)*VIEW(int16_t, racer + 0x56u) + 2048) >> 12;
        fz -= (lat * (int32_t)*VIEW(int16_t, racer + 0x58u) + 2048) >> 12;
    }

    int32_t nvx = *VIEW(int32_t, racer + 0x14u) + fx;
    int32_t nvy = *VIEW(int32_t, racer + 0x18u) + fy;
    int32_t nvz = *VIEW(int32_t, racer + 0x1Cu) + fz;
    *EDIT(int32_t, racer + 0x14u) = nvx;
    *EDIT(int32_t, racer + 0x18u) = nvy;
    *EDIT(int32_t, racer + 0x1Cu) = nvz;

    if (*VIEW(int32_t, racer + 0x64u) <= 10) {
        int32_t dot2 = nvx * (int32_t)*VIEW(int16_t, racer + 0x4Cu) +
                       nvy * (int32_t)*VIEW(int16_t, racer + 0x4Eu) +
                       nvz * (int32_t)*VIEW(int16_t, racer + 0x50u);
        *EDIT(int16_t, racer + 0x84u) =
            (dot2 < 0 || *VIEW(int16_t, racer + 0x84u) == 2) ? 1 : 0;
    }

    if (*VIEW(int32_t, racer + 0x14u) != 0 ||
        *VIEW(int32_t, racer + 0x18u) != 0 ||
        *VIEW(int32_t, racer + 0x1Cu) != 0) {
        *EDIT(int16_t, racer + 0x82u) = (int16_t)(*VIEW(int16_t, racer + 0x82u) + 1);
    }
}

/* 8C0A8E60: clamp speed, decay temporary speed bonuses, and apply coin cap bonus. */
PORT(8c0a8e60) {
    ENTER(0x8C0A8E60u);
    FRAME(20);
    uint32_t racer = c->r[4];
    uint32_t inst = c->r[5];
    uint32_t coins = *VIEW(uint32_t, racer + 0x104u);

    b5_call2(c, 0x8C0ABDA0u, racer, inst);

    int32_t b4 = (int32_t)*VIEW(int16_t, racer + 0xB4u) * 3;
    if (b4 < 0) b4 += 3;
    *EDIT(int16_t, racer + 0xB4u) = (int16_t)((uint32_t)b4 >> 2);

    *EDIT(int16_t, racer + 0xB6u) =
        (int16_t)r_div4096_trunc((int32_t)*VIEW(int16_t, racer + 0xB6u) * 4000);
    *EDIT(int16_t, racer + 0xBCu) = (int16_t)r_div2_trunc((int32_t)*VIEW(int16_t, racer + 0xBCu));

    if (*VIEW(int16_t, racer + 0x9Cu) == 0 && *VIEW(int16_t, racer + 0x9Eu) != 0) {
        int16_t rem = (int16_t)(*VIEW(int16_t, racer + 0x9Eu) - 1);
        *EDIT(int16_t, racer + 0x9Eu) = rem;
        if (rem == 0) {
            *EDIT(int16_t, racer + 0xBAu) = 0;
        }
    }

    uint32_t gt = *VIEW(uint32_t, RACER_GAMETRACKER_PTR);
    if (coins != 0 && (uint16_t)(*VIEW(int16_t, gt + 0x18100u) - 10) > 2u &&
        *VIEW(int16_t, coins + 0x1Au) > 9) {
        *EDIT(int16_t, coins + 0x1Au) = 10;
        *EDIT(int16_t, racer + 0xBCu) = 16;
    }
}

/* 8C0A8F40: stop all active sound handles on a racer and clear audio tracking fields. */
PORT(8c0a8f40) {
    ENTER(0x8C0A8F40u);
    FRAME(16);
    uint32_t racer = c->r[4];
    uint32_t h;

    h = *VIEW(uint32_t, racer + 0x110u);
    if (h != 0) {
        b5_call1(c, 0x8C0D6400u, h);
        *EDIT(uint32_t, racer + 0x110u) = 0;
    }
    h = *VIEW(uint32_t, racer + 0x10Cu);
    if (h != 0) {
        b5_call1(c, 0x8C0D6400u, h);
        *EDIT(uint32_t, racer + 0x10Cu) = 0;
    }
    h = *VIEW(uint32_t, racer + 0x108u);
    if (h != 0) {
        b5_call1(c, 0x8C0D6400u, h);
        *EDIT(uint32_t, racer + 0x108u) = 0;
    }
    h = *VIEW(uint32_t, racer + 0x118u);
    if (h != 0) {
        b5_call1(c, 0x8C0D6400u, h);
        *EDIT(uint32_t, racer + 0x118u) = 0;
    }

    *EDIT(uint32_t, racer + 0x114u) = 0;
    *EDIT(uint32_t, racer + 0x124u) = 0;
    *EDIT(uint32_t, racer + 0x128u) = 0;
    *EDIT(uint32_t, racer + 0x12Cu) = 0;
    *EDIT(uint32_t, racer + 0x11Cu) = 0;
    *EDIT(uint32_t, racer + 0x13Cu) = 0;
    *EDIT(uint32_t, racer + 0x140u) = 0;
    *EDIT(uint32_t, racer + 0x144u) = 0;
    *EDIT(uint32_t, racer + 0x148u) = 0;
    *EDIT(uint32_t, racer + 0x14Cu) = 0;
    *EDIT(uint32_t, racer + 0x158u) = 0;
    b5_call0(c, 0x8C0D5BE0u);
}

/* 8C0A8FE0: update racer 3D looping/one-shot SFX, ambient zones, and controller rumble. */
PORT(8c0a8fe0) {
    ENTER(0x8C0A8FE0u);
    FRAME(80);
    uint32_t racer = c->r[4];
    uint32_t inst = c->r[5];

    uint32_t gt = *VIEW(uint32_t, RACER_GAMETRACKER_PTR);
    if (*VIEW(int16_t, gt + 0x18104u) == 4) {
        return;
    }

    uint32_t kart_data = *VIEW(uint32_t, inst + 0x24u);
    uint32_t ai = racer_ai_ptr(*VIEW(int32_t, racer));
    uint32_t pad_addr = gt + 0x17DE0u + (uint32_t)(*VIEW(int32_t, racer + 4u) * 20);

    uint32_t surf = 0;
    uint32_t tface = *VIEW(uint32_t, inst + 0x100u);
    if (tface == 0) {
        tface = *VIEW(uint32_t, inst + 0xB4u);
    }
    if (tface != 0) {
        int32_t surf_idx = (*VIEW(int16_t, tface + 6u) & 480) >> 5;
        if (surf_idx >= 0) {
            uint32_t lvl = *VIEW(uint32_t, gt + 0x60u);
            surf = *VIEW(uint32_t, lvl + 0xF0u) + (uint32_t)(surf_idx * 40);
        }
    }

    /* 1. Skid loop */
    if (*VIEW(uint32_t, kart_data + 0x80u) != 0) {
        int braking_fwd = 0;
        if (b5_call0(c, 0x8C08CE40u) == 0) {
            if ((*VIEW(uint32_t, pad_addr) & *VIEW(uint32_t, RACER_BTN_BRAKE)) != 0 &&
                *VIEW(int32_t, racer + 0x64u) > 16 &&
                *VIEW(int16_t, racer + 0x84u) == 0) {
                braking_fwd = 1;
            }
        }
        int want_skid = (*VIEW(int32_t, ai) == 8 || braking_fwd ||
                         *VIEW(int16_t, racer + 0x9Cu) != 0 ||
                         (*VIEW(int16_t, racer + 0x9Cu) == 0 && *VIEW(int16_t, racer + 0x9Eu) != 0));
        if (want_skid &&
            *VIEW(int16_t, racer + 0x82u) <= 3 &&
            *VIEW(uint32_t, ai + 0x10u) == 0 &&
            *VIEW(int32_t, ai + 0x12Cu) == 0 &&
            *VIEW(int32_t, racer + 4u) >= 0) {
            int32_t sfx_id = *VIEW(int32_t, kart_data + 0x80u);
            int32_t vol_min = *VIEW(int32_t, kart_data + 0x88u);
            int32_t vol_max = *VIEW(int32_t, kart_data + 0x8Cu);
            int32_t pitch_base = *VIEW(int32_t, kart_data + 0x90u);
            int32_t pitch_span = *VIEW(int32_t, kart_data + 0x94u);
            if (surf != 0) {
                if (*VIEW(int16_t, surf + 0x0Eu) != 0) sfx_id = *VIEW(int16_t, surf + 0x18u);
                if (*VIEW(int16_t, surf + 0x1Cu) != 0) vol_max = *VIEW(int16_t, surf + 0x1Cu);
                if (*VIEW(int16_t, surf + 0x1Au) != 0) vol_min = *VIEW(int16_t, surf + 0x1Au);
                if (*VIEW(int16_t, surf + 0x20u) != 0) pitch_span = *VIEW(int16_t, surf + 0x20u);
                if (*VIEW(int16_t, surf + 0x1Eu) != 0) pitch_base = *VIEW(int16_t, surf + 0x1Eu);
            }

            if (sfx_id != *VIEW(int32_t, racer + 0x140u)) {
                uint32_t h = *VIEW(uint32_t, racer + 0x110u);
                if (h != 0) {
                    b5_call1(c, 0x8C0D6400u, h);
                    *EDIT(uint32_t, racer + 0x110u) = 0;
                    *EDIT(int32_t, racer + 0x140u) = sfx_id;
                }
            }

            uint32_t vel_addr = IN_FRAME(0);
            *EDIT(int16_t, vel_addr + 0u) = (int16_t)(*VIEW(int32_t, racer + 0x14u) >> 12);
            *EDIT(int16_t, vel_addr + 2u) = (int16_t)(*VIEW(int32_t, racer + 0x18u) >> 12);
            *EDIT(int16_t, vel_addr + 4u) = (int16_t)(*VIEW(int32_t, racer + 0x1Cu) >> 12);
            b5_call1(c, 0x8C0905C0u, vel_addr);

            int32_t slip = (int32_t)b5_call2(c, 0x8C08EF80u, vel_addr, racer + 0x4Cu);
            if (slip > 2048) slip -= 4096;
            if (slip < -2048) slip += 4096;
            if (*VIEW(int16_t, racer + 0x84u) != 0) slip -= 2048;
            if (slip > 512) slip = 512;

            int32_t vol = vol_max;
            if (*VIEW(int16_t, racer + 0x9Cu) != 0) {
                vol = r_div512_trunc(slip * vol_max);
                if (vol < vol_min) vol = vol_min;
            }
            int32_t pitch = r_div512_trunc(slip * pitch_span) + pitch_base;

            uint32_t h = *VIEW(uint32_t, racer + 0x110u);
            if (h != 0 && b5_call1(c, 0x8C0D6440u, h) != 0) {
                if (b5_call1(c, 0x8C0D63C0u, *VIEW(uint32_t, racer + 0x110u)) != 0) {
                    uint32_t ok = r_sound_update3d(c, inst + 88u, *VIEW(uint32_t, racer + 0x110u),
                                                   pitch, vol, *VIEW(uint32_t, kart_data + 0x84u));
                    if (ok == 0) {
                        b5_call1(c, 0x8C0D6400u, *VIEW(uint32_t, racer + 0x110u));
                        *EDIT(uint32_t, racer + 0x110u) = 0;
                    }
                }
            } else {
                *EDIT(uint32_t, racer + 0x110u) =
                    r_sound_play3d(c, inst + 88u, (uint32_t)sfx_id, pitch, vol,
                                   *VIEW(uint32_t, kart_data + 0x84u));
            }
        } else {
            uint32_t h = *VIEW(uint32_t, racer + 0x110u);
            if (h != 0) {
                b5_call1(c, 0x8C0D6400u, h);
                *EDIT(uint32_t, racer + 0x110u) = 0;
            }
        }
    }

    /* 2. Engine loop */
    if (*VIEW(uint32_t, kart_data + 0x4Cu) != 0) {
        if (*VIEW(uint32_t, ai + 0x10u) == 0 && *VIEW(int32_t, ai + 0x12Cu) == 0) {
            int32_t base_max = *VIEW(int32_t, racer + 0xA8u);
            int32_t cur_spd = *VIEW(int32_t, racer + 0x64u);
            int32_t vol = b5_sdiv(c, cur_spd * *VIEW(int32_t, kart_data + 0x58u), base_max);
            int32_t min_v = *VIEW(int32_t, kart_data + 0x54u);
            if (vol < min_v) vol = min_v;
            int32_t pitch = b5_sdiv(c, cur_spd * *VIEW(int32_t, kart_data + 0x60u), base_max) +
                            *VIEW(int32_t, kart_data + 0x5Cu) +
                            *VIEW(int32_t, RACER_ENGINE_PITCH_OFF + (*VIEW(uint32_t, racer) << 2));
            if (*VIEW(int16_t, racer + 0x82u) > 3) {
                int32_t rev_off = *VIEW(int32_t, racer + 0x120u);
                pitch += rev_off;
                if (rev_off > 3) {
                    *EDIT(int32_t, racer + 0x120u) = rev_off - 4;
                }
            } else {
                *EDIT(int32_t, racer + 0x120u) = *VIEW(int32_t, kart_data + 0x64u);
            }
            int32_t max_p = *VIEW(int32_t, kart_data + 0x60u);
            if (pitch > max_p) pitch = max_p;

            uint32_t h = *VIEW(uint32_t, racer + 0x10Cu);
            if (h != 0 && b5_call1(c, 0x8C0D6440u, h) != 0) {
                if (b5_call1(c, 0x8C0D63C0u, *VIEW(uint32_t, racer + 0x10Cu)) != 0) {
                    uint32_t ok = r_sound_update3d(c, inst + 88u, *VIEW(uint32_t, racer + 0x10Cu),
                                                   pitch, vol, *VIEW(uint32_t, kart_data + 0x50u));
                    if (ok == 0) {
                        b5_call1(c, 0x8C0D6400u, *VIEW(uint32_t, racer + 0x10Cu));
                        *EDIT(uint32_t, racer + 0x10Cu) = 0;
                    }
                }
            } else {
                *EDIT(uint32_t, racer + 0x10Cu) =
                    r_sound_play3d(c, inst + 88u, *VIEW(uint32_t, kart_data + 0x4Cu), pitch, vol,
                                   *VIEW(uint32_t, kart_data + 0x50u));
            }
        } else {
            uint32_t h = *VIEW(uint32_t, racer + 0x10Cu);
            if (h != 0) {
                b5_call1(c, 0x8C0D6400u, h);
                *EDIT(uint32_t, racer + 0x10Cu) = 0;
            }
        }
    }

    /* 3. Road surface loop */
    int32_t road_sfx = *VIEW(int32_t, kart_data + 0x68u);
    if (road_sfx != 0) {
        if (*VIEW(uint32_t, ai + 0x10u) == 0 && *VIEW(int32_t, ai + 0x12Cu) == 0) {
            int32_t vol_min = *VIEW(int32_t, kart_data + 0x70u);
            int32_t vol_max = *VIEW(int32_t, kart_data + 0x74u);
            int32_t pitch_base = *VIEW(int32_t, kart_data + 0x78u);
            int32_t pitch_max = *VIEW(int32_t, kart_data + 0x7Cu);
            if (surf != 0) {
                if (*VIEW(int16_t, surf + 0x0Eu) != 0) road_sfx = *VIEW(int16_t, surf + 0x0Eu);
                if (*VIEW(int16_t, surf + 0x12u) != 0) vol_max = *VIEW(int16_t, surf + 0x12u);
                if (*VIEW(int16_t, surf + 0x10u) != 0) vol_min = *VIEW(int16_t, surf + 0x10u);
                if (*VIEW(int16_t, surf + 0x16u) != 0) pitch_max = *VIEW(int16_t, surf + 0x16u);
                if (*VIEW(int16_t, surf + 0x14u) != 0) pitch_base = *VIEW(int16_t, surf + 0x14u);
            }
            int32_t base_max = *VIEW(int32_t, racer + 0xA8u);
            int32_t cur_spd = *VIEW(int32_t, racer + 0x64u);
            int32_t vol = b5_sdiv(c, cur_spd * vol_max, base_max);
            if (vol < vol_min) vol = vol_min;
            int32_t pitch = b5_sdiv(c, cur_spd * pitch_max, base_max) + pitch_base;
            if (*VIEW(int16_t, racer + 0x82u) > 3) vol = vol_min;
            if (pitch > pitch_max) pitch = pitch_max;

            if (road_sfx != *VIEW(int32_t, racer + 0x13Cu)) {
                uint32_t h = *VIEW(uint32_t, racer + 0x108u);
                if (h != 0) {
                    b5_call1(c, 0x8C0D6400u, h);
                    *EDIT(uint32_t, racer + 0x108u) = 0;
                    *EDIT(int32_t, racer + 0x13Cu) = road_sfx;
                }
            }

            uint32_t h = *VIEW(uint32_t, racer + 0x108u);
            if (h != 0 && b5_call1(c, 0x8C0D6440u, h) != 0) {
                if (b5_call1(c, 0x8C0D63C0u, *VIEW(uint32_t, racer + 0x108u)) != 0) {
                    uint32_t ok = r_sound_update3d(c, inst + 88u, *VIEW(uint32_t, racer + 0x108u),
                                                   pitch, vol, *VIEW(uint32_t, kart_data + 0x6Cu));
                    if (ok == 0) {
                        b5_call1(c, 0x8C0D6400u, *VIEW(uint32_t, racer + 0x108u));
                        *EDIT(uint32_t, racer + 0x108u) = 0;
                    }
                }
            } else {
                *EDIT(uint32_t, racer + 0x108u) =
                    r_sound_play3d(c, inst + 88u, (uint32_t)road_sfx, pitch, vol,
                                   *VIEW(uint32_t, kart_data + 0x6Cu));
            }
        } else {
            uint32_t h = *VIEW(uint32_t, racer + 0x108u);
            if (h != 0) {
                b5_call1(c, 0x8C0D6400u, h);
                *EDIT(uint32_t, racer + 0x108u) = 0;
            }
        }
    }

    /* 4. Landing thud SFX & rumble */
    if (*VIEW(uint32_t, kart_data + 0x98u) != 0) {
        uint32_t h = *VIEW(uint32_t, racer + 0x124u);
        if (h != 0) {
            if (b5_call1(c, 0x8C0D6440u, h) == 0) {
                *EDIT(uint32_t, racer + 0x124u) = 0;
            } else if (b5_call1(c, 0x8C0D63C0u, *VIEW(uint32_t, racer + 0x124u)) != 0) {
                if (r_sound_update3d(c, inst + 88u, *VIEW(uint32_t, racer + 0x124u),
                                     *VIEW(int32_t, racer + 0x138u), *VIEW(int32_t, racer + 0x134u),
                                     *VIEW(uint32_t, kart_data + 0x9Cu)) == 0) {
                    *EDIT(uint32_t, racer + 0x124u) = 0;
                }
            }
        } else if (*VIEW(uint32_t, ai + 0x10u) != 0 || *VIEW(int32_t, ai + 0x12Cu) != 0) {
            *EDIT(int32_t, racer + 0x144u) = 0;
        } else {
            int32_t air_cnt = *VIEW(int32_t, racer + 0x144u);
            if (air_cnt != 0) {
                if (air_cnt <= 31) {
                    *EDIT(int32_t, racer + 0x144u) = air_cnt + 1;
                }
                if (*VIEW(int16_t, racer + 0x82u) > 3) {
                    SPEND(39);
                } else {
                    *EDIT(int32_t, racer + 0x130u) = *VIEW(int32_t, kart_data + 0x98u);
                    *EDIT(int32_t, racer + 0x134u) = *VIEW(int32_t, kart_data + 0xA0u);
                    *EDIT(int32_t, racer + 0x138u) = *VIEW(int32_t, kart_data + 0xA4u);
                    if (surf != 0) {
                        if (*VIEW(int16_t, surf + 0x22u) != 0) *EDIT(int32_t, racer + 0x130u) = *VIEW(int16_t, surf + 0x22u);
                        if (*VIEW(int16_t, surf + 0x24u) != 0) *EDIT(int32_t, racer + 0x134u) = *VIEW(int16_t, surf + 0x24u);
                        if (*VIEW(int16_t, surf + 0x26u) != 0) *EDIT(int32_t, racer + 0x138u) = *VIEW(int16_t, surf + 0x26u);
                    }
                    *EDIT(uint32_t, racer + 0x124u) =
                        r_sound_play3d(c, inst + 88u, *VIEW(uint32_t, racer + 0x130u),
                                       *VIEW(int32_t, racer + 0x138u), *VIEW(int32_t, racer + 0x134u),
                                       *VIEW(uint32_t, kart_data + 0x9Cu));
                    if (*VIEW(int32_t, racer + 4u) >= 0) {
                        int32_t ac = *VIEW(int32_t, racer + 0x144u);
                        int16_t strength = (int16_t)(((ac * 3) << 12) / 100);
                        int16_t dur = (int16_t)((ac >> 2) + 1);
                        r_rumble(c, *VIEW(int16_t, racer + 4u), 1, -1, strength, dur, 0);
                    }
                    *EDIT(int32_t, racer + 0x144u) = 0;
                }
            } else if (*VIEW(int16_t, racer + 0x82u) > 3 && *VIEW(int32_t, racer + 0x64u) > 16) {
                *EDIT(int32_t, racer + 0x144u) = 1;
            }
        }
    }

    /* 5. Wall crash SFX & rumble */
    int32_t crash_spd = *VIEW(int32_t, racer + 0x148u);
    if (crash_spd != 0 && *VIEW(int32_t, racer + 0x14Cu) == 0 && *VIEW(uint32_t, ai + 0x10u) == 0) {
        int32_t vol = (crash_spd <= 31) ? 80 : ((crash_spd <= 63) ? 90 : ((crash_spd <= 127) ? 100 : 110));
        *EDIT(int32_t, racer + 0x150u) = vol;
        *EDIT(uint32_t, racer + 0x128u) = r_sound_play3d(c, inst + 88u, 2125u, 0, vol, 3000u);
        *EDIT(int32_t, racer + 0x14Cu) = 30;
        if (*VIEW(int32_t, racer + 4u) >= 0) {
            r_rumble(c, *VIEW(int16_t, racer + 4u), 2, -1, 0x1000, 4, 0);
        }
    } else if (*VIEW(int32_t, racer + 0x14Cu) != 0) {
        *EDIT(int32_t, racer + 0x14Cu) = *VIEW(int32_t, racer + 0x14Cu) - 1;
        *EDIT(int32_t, racer + 0x148u) = 0;
    }

    uint32_t h_crash = *VIEW(uint32_t, racer + 0x128u);
    if (h_crash != 0) {
        if (b5_call1(c, 0x8C0D6440u, h_crash) == 0) {
            *EDIT(uint32_t, racer + 0x128u) = 0;
        } else if (b5_call1(c, 0x8C0D63C0u, *VIEW(uint32_t, racer + 0x128u)) != 0) {
            if (r_sound_update3d(c, inst + 88u, *VIEW(uint32_t, racer + 0x128u),
                                 0, *VIEW(int32_t, racer + 0x150u), 3000u) == 0) {
                b5_call1(c, 0x8C0D6400u, *VIEW(uint32_t, racer + 0x128u));
                *EDIT(uint32_t, racer + 0x128u) = 0;
            }
        }
    }

    /* 6. Hit/spin SFX */
    uint32_t h_hit = *VIEW(uint32_t, racer + 0x12Cu);
    if (h_hit != 0) {
        if (b5_call1(c, 0x8C0D6440u, h_hit) == 0) {
            *EDIT(uint32_t, racer + 0x12Cu) = 0;
        } else if (b5_call1(c, 0x8C0D63C0u, *VIEW(uint32_t, racer + 0x12Cu)) != 0) {
            if (r_sound_update3d(c, inst + 88u, *VIEW(uint32_t, racer + 0x12Cu),
                                 0, 120, 15000u) == 0) {
                b5_call1(c, 0x8C0D6400u, *VIEW(uint32_t, racer + 0x12Cu));
                *EDIT(uint32_t, racer + 0x12Cu) = 0;
            }
        }
    }

    /* 7. Boost loop */
    if (((*VIEW(int16_t, racer + 0x9Cu) == 0 && *VIEW(int16_t, racer + 0x9Eu) != 0) ||
         *VIEW(int16_t, racer + 0xB4u) != 0) &&
        *VIEW(uint32_t, ai + 0x10u) == 0 &&
        *VIEW(int32_t, ai + 0x12Cu) == 0) {
        uint32_t h = *VIEW(uint32_t, racer + 0x118u);
        if (h != 0 && b5_call1(c, 0x8C0D6440u, h) != 0) {
            if (b5_call1(c, 0x8C0D63C0u, *VIEW(uint32_t, racer + 0x118u)) != 0) {
                if (r_sound_update3d(c, inst + 88u, *VIEW(uint32_t, racer + 0x118u),
                                     0, 110, 3000u) == 0) {
                    b5_call1(c, 0x8C0D6400u, *VIEW(uint32_t, racer + 0x118u));
                    *EDIT(uint32_t, racer + 0x118u) = 0;
                }
            }
        } else {
            *EDIT(uint32_t, racer + 0x118u) = r_sound_play3d(c, inst + 88u, 2081u, 0, 110, 3000u);
        }
    } else {
        uint32_t h = *VIEW(uint32_t, racer + 0x118u);
        if (h != 0) {
            b5_call1(c, 0x8C0D6400u, h);
            *EDIT(uint32_t, racer + 0x118u) = 0;
        }
    }

    /* 8. 1P spline ambient sound zone */
    if (b5_call0(c, 0x8C089640u) == 1u) {
        if (*VIEW(int32_t, racer + 4u) == 0 && *VIEW(int32_t, racer + 0xC0u) >= 0) {
            uint32_t sp = b5_call1(c, 0x8C0A52E0u, *VIEW(uint32_t, racer + 0xC0u));
            if (sp != 0) {
                uint32_t key = b5_call1(c, 0x8C0A5080u, racer);
                int32_t zone = (int32_t)b5_call3(c, 0x8C09F5C0u, sp, key, 0u);
                if (zone != *VIEW(int32_t, racer + 0x11Cu)) {
                    b5_call0(c, 0x8C0D5BE0u);
                    *EDIT(int32_t, racer + 0x11Cu) = zone;
                }
            }
        }
    } else {
        b5_call0(c, 0x8C0D5BE0u);
    }

    /* 9. Surface rumble & velocity jolt rumble */
    if (*VIEW(int32_t, racer + 4u) >= 0) {
        if (surf == 0 || *VIEW(int16_t, surf + 0x0Eu) != *VIEW(int32_t, racer + 0x158u) ||
            *VIEW(int32_t, racer + 0x64u) <= 15 || *VIEW(int16_t, racer + 0x82u) > 3) {
            if (*VIEW(int16_t, racer + 0x154u) != 0) {
                b5_call1(c, 0x8C0978E0u, (uint32_t)(int32_t)*VIEW(int16_t, racer + 4u));
                *EDIT(int16_t, racer + 0x154u) = 0;
                if (surf != 0) {
                    *EDIT(int32_t, racer + 0x158u) = (int32_t)*VIEW(int16_t, surf + 0x0Eu);
                }
            }
        }
        if (*VIEW(uint32_t, ai + 0x10u) == 0 && *VIEW(int32_t, ai + 0x12Cu) == 0) {
            if (surf != 0 && *VIEW(int16_t, surf + 0x0Eu) != 0 &&
                *VIEW(int16_t, racer + 0x82u) <= 3 && *VIEW(int32_t, racer + 0x64u) > 15 &&
                *VIEW(int16_t, racer + 0x154u) == 0) {
                int16_t ch = (int16_t)b5_call0(c, 0x8C097B80u);
                *EDIT(int16_t, racer + 0x154u) = ch;
                r_rumble(c, *VIEW(int16_t, racer + 4u), 3, (int32_t)ch, 1638, 10000, 1);
            }
            if (*VIEW(int16_t, racer + 0x82u) <= 3) {
                int32_t dvx = r_abs32(*VIEW(int32_t, racer + 0x14u) - *VIEW(int32_t, racer + 0x20u));
                int32_t dvy = r_abs32(*VIEW(int32_t, racer + 0x18u) - *VIEW(int32_t, racer + 0x24u));
                int32_t dvz = r_abs32(*VIEW(int32_t, racer + 0x1Cu) - *VIEW(int32_t, racer + 0x28u));
                if (dvx + dvy + dvz > 0x19000) {
                    r_rumble(c, *VIEW(int16_t, racer + 4u), 1, -1, 1638, 1, 1);
                }
            }
        }
    }

    *EDIT(int32_t, racer + 0x20u) = *VIEW(int32_t, racer + 0x14u);
    *EDIT(int32_t, racer + 0x24u) = *VIEW(int32_t, racer + 0x18u);
    *EDIT(int32_t, racer + 0x28u) = *VIEW(int32_t, racer + 0x1Cu);
}

/* 8C0A9C00: update the racer's attached chase/flythrough camera. */
PORT(8c0a9c00) {
    ENTER(0x8C0A9C00u);
    FRAME(32);
    uint32_t racer = c->r[4];
    if (*VIEW(int32_t, racer + 0x0Cu) < 0 && *VIEW(int32_t, racer + 0x10u) < 0) {
        return;
    }

    uint32_t dir_addr = IN_FRAME(0);
    int32_t spd = *VIEW(int32_t, racer + 0x64u);
    if (*VIEW(int16_t, racer + 0x9Cu) != 0 ||
        *VIEW(int16_t, racer + 0x9Eu) != 0 ||
        spd * spd <= 99 ||
        (*VIEW(int32_t, racer + 0x14u) == 0 && *VIEW(int32_t, racer + 0x18u) == 0) ||
        *VIEW(int16_t, racer + 0x84u) != 0) {
        *EDIT(int16_t, dir_addr + 0u) = *VIEW(int16_t, racer + 0x4Cu);
        *EDIT(int16_t, dir_addr + 2u) = *VIEW(int16_t, racer + 0x4Eu);
        *EDIT(int16_t, dir_addr + 4u) = *VIEW(int16_t, racer + 0x50u);
    } else {
        *EDIT(int16_t, dir_addr + 0u) = (int16_t)(*VIEW(int32_t, racer + 0x14u) >> 12);
        *EDIT(int16_t, dir_addr + 2u) = (int16_t)(*VIEW(int32_t, racer + 0x18u) >> 12);
        *EDIT(int16_t, dir_addr + 4u) = (int16_t)(*VIEW(int32_t, racer + 0x1Cu) >> 12);
        b5_call1(c, 0x8C0905C0u, dir_addr);
    }

    int32_t blend = ((int32_t)*VIEW(int16_t, racer + 0x9Eu) << 5) + 2048;
    if (blend > 5000) {
        blend = 5000;
    }
    ON_STACK(16) {
        *EDIT(int32_t, IN_FRAME(0)) = *VIEW(int32_t, racer + 0x64u);
        *EDIT(int32_t, IN_FRAME(4)) = *VIEW(int32_t, racer + 0xA8u);
        *EDIT(int32_t, IN_FRAME(8)) = blend;
        *EDIT(int32_t, IN_FRAME(12)) = 1800;
        b5_call4(c, 0x8C0A5F60u, *VIEW(uint32_t, racer + 0x0Cu),
                 *VIEW(uint32_t, racer + 8u), dir_addr, racer + 0x54u);
    }
}

/* 8C0A9D00: maintain sorted doubly-linked standings list and update racer rank fields. */
PORT(8c0a9d00) {
    ENTER(0x8C0A9D00u);
    FRAME(36);
    uint32_t racer = c->r[4];
    int changed = 0;

    if (b5_call0(c, 0x8C08CE40u) != 0 ||
        b5_call1(c, 0x8C089740u, *VIEW(uint32_t, racer)) != 0) {
        return;
    }

    if (*VIEW(uint32_t, RACER_LEADER_PTR) == 0) {
        *EDIT(uint32_t, RACER_LEADER_PTR) = racer;
        *EDIT(int32_t, racer + 0xDCu) = 1;
        *EDIT(uint32_t, racer + 0xE4u) = 0;
        *EDIT(uint32_t, racer + 0xE0u) = 0;
        return;
    }

    int32_t my_score = r_rank_score(c, racer);

    if (*VIEW(uint32_t, racer + 0xE0u) == 0 &&
        *VIEW(uint32_t, racer + 0xE4u) == 0 &&
        *VIEW(uint32_t, RACER_LEADER_PTR) != racer) {
        uint32_t head = *VIEW(uint32_t, RACER_LEADER_PTR);
        *EDIT(uint32_t, racer + 0xE4u) = head;
        *EDIT(uint32_t, head + 0xE0u) = racer;
        *EDIT(uint32_t, RACER_LEADER_PTR) = racer;
        changed = 1;
    }

    /* Bubble up toward leader */
    uint32_t other = *VIEW(uint32_t, racer + 0xE0u);
    if (other != 0) {
        for (;;) {
            int32_t oscore = r_rank_score(c, other);
            if (oscore < my_score) {
                uint32_t prev = *VIEW(uint32_t, other + 0xE0u);
                uint32_t next = *VIEW(uint32_t, racer + 0xE4u);
                *EDIT(uint32_t, racer + 0xE0u) = prev;
                *EDIT(uint32_t, other + 0xE4u) = next;
                *EDIT(uint32_t, racer + 0xE4u) = other;
                *EDIT(uint32_t, other + 0xE0u) = racer;
                if (prev != 0) *EDIT(uint32_t, prev + 0xE4u) = racer;
                if (next != 0) *EDIT(uint32_t, next + 0xE0u) = other;
                if (*VIEW(uint32_t, RACER_LEADER_PTR) == other) {
                    *EDIT(uint32_t, RACER_LEADER_PTR) = racer;
                }
                changed = 1;
                other = *VIEW(uint32_t, racer + 0xE0u);
            } else {
                other = 0;
            }
            if (other == 0) {
                break;
            }
            SPEND(84);
        }
    }

    /* Bubble down toward tail */
    other = *VIEW(uint32_t, racer + 0xE4u);
    if (other != 0) {
        for (;;) {
            int32_t oscore = r_rank_score(c, other);
            if (oscore > my_score) {
                uint32_t next = *VIEW(uint32_t, other + 0xE4u);
                uint32_t prev = *VIEW(uint32_t, racer + 0xE0u);
                *EDIT(uint32_t, racer + 0xE4u) = next;
                *EDIT(uint32_t, other + 0xE0u) = prev;
                *EDIT(uint32_t, racer + 0xE0u) = other;
                *EDIT(uint32_t, other + 0xE4u) = racer;
                if (next != 0) *EDIT(uint32_t, next + 0xE0u) = racer;
                if (prev != 0) *EDIT(uint32_t, prev + 0xE4u) = other;
                if (*VIEW(uint32_t, RACER_LEADER_PTR) == racer) {
                    *EDIT(uint32_t, RACER_LEADER_PTR) = other;
                }
                changed = 1;
                other = *VIEW(uint32_t, racer + 0xE4u);
            } else {
                other = 0;
            }
            if (other == 0) {
                break;
            }
            SPEND(88);
        }
    }

    if (changed) {
        uint32_t cur = *VIEW(uint32_t, RACER_LEADER_PTR);
        int32_t rank = 1;
        if (cur != 0) {
            for (;;) {
                int32_t cscore = r_rank_score(c, cur);
                if (*VIEW(int32_t, cur + 0xDCu) != rank) {
                    *EDIT(int32_t, cur + 0xDCu) = rank;
                }
                uint32_t prev = *VIEW(uint32_t, cur + 0xE0u);
                uint32_t next = *VIEW(uint32_t, cur + 0xE4u);
                rank++;
                if (prev != 0 && my_score == cscore) {
                    *EDIT(int32_t, cur + 0xDCu) = *VIEW(int32_t, prev + 0xDCu);
                }
                cur = next;
                if (cur == 0) {
                    break;
                }
                SPEND(63);
            }
        }
    }
}

/* 8C0A9FE0: return 1-based position of racer in the sorted standings list. */
PORT(8c0a9fe0) {
    ENTER(0x8C0A9FE0u);
    uint32_t target = c->r[4];
    int32_t rank = 1;
    uint32_t cur = *VIEW(uint32_t, RACER_LEADER_PTR);
    if (cur != 0 && cur != target) {
        for (;;) {
            cur = *VIEW(uint32_t, cur + 0xE4u);
            rank++;
            if (cur == 0 || cur == target) {
                break;
            }
            SPEND(9);
        }
    }
    c->r[0] = (uint32_t)rank;
}

/* 8C0AA020: update rider character animations, kart lean/pitch/wheel animations. */
PORT(8c0aa020) {
    ENTER(0x8C0AA020u);
    FRAME(36);
    uint32_t racer = c->r[4];
    uint32_t inst = c->r[5];

    int32_t pad_idx = *VIEW(int32_t, racer + 4u);
    int32_t steer = *VIEW(int32_t, racer + 0x78u);
    if (pad_idx < 0) {
        steer += steer;
    }

    uint32_t rider = *VIEW(uint32_t, racer + 0x15Cu);
    if (rider == 0) {
        return;
    }

    if (pad_idx >= 0) {
        uint32_t rinst = *VIEW(uint32_t, racer + 8u);
        *EDIT(uint32_t, rinst + 0x18u) = *VIEW(uint32_t, rinst + 0x18u) | 0x00080000u;
        *EDIT(uint32_t, rider + 0x18u) = *VIEW(uint32_t, rider + 0x18u) | 0x00080000u;
    }

    if (*VIEW(int16_t, racer + 0x80u) != 0 ||
        (*VIEW(int16_t, racer + 0x9Cu) == 0 && *VIEW(int16_t, racer + 0x9Eu) != 0)) {
        if (*VIEW(int16_t, rider + 0x6Eu) != 5) {
            *EDIT(int16_t, rider + 0x6Eu) = 5;
            *EDIT(int16_t, rider + 0x5Eu) = 0;
            uint32_t anim_tbl = *VIEW(uint32_t, *VIEW(uint32_t, rider + 0x1Cu) + 0x14u);
            uint32_t anim = *VIEW(uint32_t, anim_tbl + (5u << 2));
            *EDIT(int32_t, rider + 0x118u) = (int32_t)*VIEW(int16_t, anim + 2u) - 1;
            *EDIT(int32_t, rider + 0x10Cu) = 1;
        } else if (*VIEW(int32_t, rider + 0x118u) == 0) {
            SPEND(7);
        } else if (*VIEW(int32_t, rider + 0x10Cu) == 1) {
            uint32_t gt = *VIEW(uint32_t, RACER_GAMETRACKER_PTR);
            if ((*VIEW(uint32_t, gt + 0x17DC4u) & 1u) == 0) {
                SPEND(19);
            } else {
                int16_t old_f = *VIEW(int16_t, rider + 0x5Eu);
                *EDIT(int16_t, rider + 0x5Eu) = (int16_t)(old_f + 1);
                if ((int32_t)old_f != *VIEW(int32_t, rider + 0x118u)) {
                    SPEND(28);
                } else {
                    *EDIT(int16_t, rider + 0x5Eu) = *VIEW(int16_t, rider + 0x118u);
                    *EDIT(int32_t, rider + 0x10Cu) = -1;
                }
            }
        } else {
            int16_t nf = (int16_t)(*VIEW(int16_t, rider + 0x5Eu) - 1);
            *EDIT(int16_t, rider + 0x5Eu) = nf;
            if (nf != 0) {
                SPEND(10);
            } else {
                *EDIT(int32_t, rider + 0x118u) = 0;
            }
        }
    } else if (*VIEW(int16_t, racer + 0x86u) != 0) {
        if (*VIEW(int16_t, rider + 0x6Eu) != 4) {
            *EDIT(int16_t, rider + 0x6Eu) = 4;
            *EDIT(int16_t, rider + 0x5Eu) = 0;
        } else {
            int16_t nf = (int16_t)(*VIEW(int16_t, rider + 0x5Eu) + 2);
            *EDIT(int16_t, rider + 0x5Eu) = nf;
            uint32_t anim_tbl = *VIEW(uint32_t, *VIEW(uint32_t, rider + 0x1Cu) + 0x14u);
            uint32_t anim = *VIEW(uint32_t, anim_tbl + ((uint32_t)(uint16_t)*VIEW(int16_t, rider + 0x6Eu) << 2));
            if (nf >= *VIEW(int16_t, anim + 2u)) {
                *EDIT(int16_t, rider + 0x6Eu) = 0;
                *EDIT(int16_t, rider + 0x5Eu) = 0;
                *EDIT(int16_t, racer + 0x86u) = 0;
            } else if (nf != 12) {
                SPEND(37);
            } else {
                uint32_t kdata = *VIEW(uint32_t, inst + 0x24u);
                uint32_t sfx = *VIEW(uint32_t, kdata + 0xA8u);
                uint32_t vol = (sfx != 0) ? *VIEW(uint32_t, kdata + 0xB0u) : 93u;
                if (sfx == 0) sfx = 2053u;
                *EDIT(uint32_t, racer + 0x114u) = b5_call4(c, 0x8C0D5F80u, sfx, vol, 64u, 0u);
            }
        }
    } else if (*VIEW(int16_t, racer + 0x84u) > 3) {
        if (*VIEW(int16_t, rider + 0x6Eu) != 3) {
            *EDIT(int16_t, rider + 0x6Eu) = 3;
            *EDIT(int16_t, rider + 0x5Eu) = 0;
        } else {
            int16_t cur_f = *VIEW(int16_t, rider + 0x5Eu);
            uint32_t anim_tbl = *VIEW(uint32_t, *VIEW(uint32_t, rider + 0x1Cu) + 0x14u);
            uint32_t anim3 = *VIEW(uint32_t, anim_tbl + 12u);
            if (cur_f >= *VIEW(int16_t, anim3 + 2u)) {
                SPEND(14);
            } else {
                *EDIT(int16_t, rider + 0x5Eu) = (int16_t)(cur_f + 1);
            }
        }
    } else {
        uint16_t cur_anim = (uint16_t)*VIEW(int16_t, rider + 0x6Eu);
        if (*VIEW(int32_t, racer + 0x78u) != 0 || cur_anim == 1u || cur_anim == 2u) {
            if (steer > 127) steer = 127;
            if (steer < -127) steer = -127;
            uint32_t want = (steer < 0) ? 1u : ((steer > 0) ? 2u : 0u);
            if (cur_anim != want) {
                int16_t old_f = *VIEW(int16_t, rider + 0x5Eu);
                *EDIT(int16_t, rider + 0x5Eu) = (int16_t)(old_f - 1);
                if (old_f > 0 && cur_anim != 0u) {
                    SPEND(65);
                } else {
                    *EDIT(int16_t, rider + 0x6Eu) = (int16_t)want;
                    *EDIT(int16_t, rider + 0x5Eu) = 0;
                    *EDIT(int32_t, rider + 0x11Cu) = 0;
                    *EDIT(int32_t, rider + 0x118u) = 0;
                }
            } else {
                int32_t scaled = steer * 15;
                int32_t target_f = r_abs32(r_div128_trunc(scaled));
                if ((*VIEW(int32_t, rider + 0x118u) == target_f && target_f == 14) ||
                    (*VIEW(int32_t, rider + 0x10Cu) != 0 && target_f > 9 &&
                     target_f != (int32_t)*VIEW(int16_t, rider + 0x5Eu))) {
                    if (*VIEW(int32_t, rider + 0x114u) == 0) {
                        int16_t cf = *VIEW(int16_t, rider + 0x5Eu);
                        *EDIT(int32_t, rider + 0x114u) = (cf == target_f) ? 1 : 0;
                        if (cf == target_f) {
                            *EDIT(int32_t, rider + 0x10Cu) = -1;
                        } else {
                            *EDIT(int16_t, rider + 0x5Eu) = (int16_t)(cf + 1);
                        }
                    } else {
                        int32_t osc = *VIEW(int32_t, rider + 0x110u) + *VIEW(int32_t, rider + 0x10Cu);
                        *EDIT(int32_t, rider + 0x110u) = osc;
                        if (osc < -16) {
                            *EDIT(int32_t, rider + 0x10Cu) = 1;
                        } else if (osc == 0) {
                            *EDIT(int32_t, rider + 0x110u) = 0;
                            *EDIT(int32_t, rider + 0x10Cu) = -1;
                        }
                        *EDIT(int16_t, rider + 0x5Eu) =
                            (int16_t)(r_div4_trunc(*VIEW(int32_t, rider + 0x110u)) +
                                      *VIEW(int16_t, rider + 0x118u));
                    }
                } else {
                    *EDIT(int32_t, rider + 0x118u) = target_f;
                    *EDIT(int32_t, rider + 0x110u) = 0;
                    *EDIT(int32_t, rider + 0x10Cu) = 0;
                    *EDIT(int32_t, rider + 0x114u) = 0;
                    int16_t cf = *VIEW(int16_t, rider + 0x5Eu);
                    if (cf > target_f) {
                        *EDIT(int16_t, rider + 0x5Eu) = (int16_t)(cf - 1);
                    } else if (cf < target_f) {
                        *EDIT(int16_t, rider + 0x5Eu) = (int16_t)(cf + 1);
                    }
                }
            }
        } else if (cur_anim != 0u) {
            if (cur_anim == 6u) {
                int16_t nf = (int16_t)(*VIEW(int16_t, rider + 0x5Eu) + 1);
                *EDIT(int16_t, rider + 0x5Eu) = nf;
                uint32_t anim_tbl = *VIEW(uint32_t, *VIEW(uint32_t, rider + 0x1Cu) + 0x14u);
                uint32_t anim = *VIEW(uint32_t, anim_tbl + ((uint32_t)cur_anim << 2));
                if (nf == *VIEW(int16_t, anim + 2u)) {
                    *EDIT(int16_t, rider + 0x6Eu) = 0;
                    *EDIT(int16_t, rider + 0x5Eu) = 0;
                }
            } else {
                int16_t old_f = *VIEW(int16_t, rider + 0x5Eu);
                *EDIT(int16_t, rider + 0x5Eu) = (int16_t)(old_f - 1);
                if (old_f <= 0) {
                    *EDIT(int16_t, rider + 0x6Eu) = 0;
                    *EDIT(int16_t, rider + 0x5Eu) = 0;
                }
            }
        } else {
            int32_t idle_t = *VIEW(int32_t, rider + 0x11Cu);
            *EDIT(int16_t, rider + 0x5Eu) = (int16_t)r_div2_trunc(idle_t);
            uint32_t anim_tbl = *VIEW(uint32_t, *VIEW(uint32_t, rider + 0x1Cu) + 0x14u);
            uint32_t anim0 = *VIEW(uint32_t, anim_tbl);
            int32_t max2 = (int32_t)*VIEW(int16_t, anim0 + 2u) * 2;
            *EDIT(int32_t, rider + 0x11Cu) = idle_t + 1;
            if (idle_t == max2) {
                *EDIT(int32_t, rider + 0x11Cu) = 0;
                *EDIT(int16_t, rider + 0x5Eu) = 0;
                uint32_t gt = *VIEW(uint32_t, RACER_GAMETRACKER_PTR);
                if (*VIEW(uint32_t, gt + 0x17DCCu) > 900u &&
                    (b5_call0(c, 0x8C084FA0u) & 3u) == 0 &&
                    *VIEW(int32_t, racer + 0x64u) == 0 &&
                    *VIEW(int16_t, *VIEW(uint32_t, rider + 0x1Cu) + 0x0Eu) > 6) {
                    *EDIT(int16_t, rider + 0x5Eu) = 0;
                    *EDIT(int16_t, rider + 0x6Eu) = 6;
                }
            }
        }
    }

    uint32_t ai = racer_ai_ptr(*VIEW(int32_t, racer));
    int32_t ai_st = *VIEW(int32_t, ai);
    if (ai_st != 8 && ai_st != 6 && *VIEW(int32_t, ai + 0x12Cu) == 0) {
        int32_t lean = *VIEW(int32_t, racer + 0xACu);
        if (lean != 0) {
            int32_t target = r_div128_trunc(lean * *VIEW(int32_t, racer + 0x78u));
            int16_t avg = (int16_t)r_div2_trunc(target + (int32_t)*VIEW(int16_t, racer + 0x2Eu));
            *EDIT(int16_t, racer + 0x2Eu) = avg;
            int32_t q = b5_sdiv(c, *VIEW(int32_t, racer + 0x64u) * (int32_t)avg,
                                *VIEW(int32_t, racer + 0x68u) + 1);
            *EDIT(int16_t, racer + 0x2Eu) = (int16_t)q;
        }
    }

    ai_st = *VIEW(int32_t, ai);
    if (ai_st != 8 && ai_st != 6 && *VIEW(int32_t, ai + 0x12Cu) == 0 &&
        *VIEW(int16_t, racer + 0x82u) > 3 &&
        *VIEW(int32_t, racer + 0x1Cu) < -0xA000 &&
        *VIEW(int16_t, racer + 0x80u) == 0 &&
        *VIEW(int16_t, racer + 0x9Cu) == 0) {
        int16_t pitch = *VIEW(int16_t, racer + 0x2Cu);
        int32_t goal = (*VIEW(int16_t, racer + 0x84u) == 0) ? -512 : 512;
        if (pitch < goal - 24) {
            pitch = (int16_t)(pitch + 24);
        } else if (pitch > goal + 24) {
            pitch = (int16_t)(pitch - 24);
        }
        *EDIT(int16_t, racer + 0x2Cu) = pitch;
    }

    int16_t wheel_yaw = (int16_t)(*VIEW(int32_t, racer + 0x78u) * -3);
    *EDIT(int16_t, racer + 0x38u) = wheel_yaw;
    *EDIT(int16_t, racer + 0x40u) = wheel_yaw;

    if (*VIEW(int32_t, racer + 0x64u) > 7) {
        int16_t wf = *VIEW(int16_t, inst + 0x9Eu);
        wf = (int16_t)((*VIEW(int16_t, racer + 0x84u) != 0) ? (wf - 1) : (wf + 1));
        *EDIT(int16_t, inst + 0x9Eu) = wf;
        if (wf < 0) {
            *EDIT(int16_t, inst + 0x9Eu) = 4;
        }
    }

    uint32_t rrot = *VIEW(uint32_t, *VIEW(uint32_t, racer + 0x15Cu) + 0xA4u);
    uint32_t irot = *VIEW(uint32_t, inst + 0xA4u);
    *EDIT(int16_t, rrot + 0u) = *VIEW(int16_t, irot + 0u);
    *EDIT(int16_t, rrot + 2u) = *VIEW(int16_t, irot + 2u);
    *EDIT(int16_t, rrot + 4u) = *VIEW(int16_t, irot + 4u);

    b5_call2(c, 0x8C087A80u, inst, (uint32_t)-1);

    int16_t kf = *VIEW(int16_t, inst + 0x5Eu);
    if (kf == 0) {
        if ((uint16_t)(*VIEW(int16_t, inst + 0x6Eu) - 2) <= 3u) {
            uint32_t rdata = *VIEW(uint32_t, *VIEW(uint32_t, racer + 0x15Cu) + 0x24u);
            uint32_t rinst = *VIEW(uint32_t, racer + 8u);
            int16_t idle_anim = 0;
            if (*VIEW(int16_t, *VIEW(uint32_t, rinst + 0x1Cu) + 0x0Eu) > 1) {
                idle_anim = (*VIEW(uint32_t, rdata + 0x0Cu) != 0) ? 1 : 0;
            }
            *EDIT(int16_t, inst + 0x6Eu) = idle_anim;
            *EDIT(int16_t, inst + 0x5Eu) = 0;
        }
    } else {
        int16_t kanim = *VIEW(int16_t, inst + 0x6Eu);
        if ((uint16_t)(kanim - 2) <= 1u) {
            *EDIT(int16_t, inst + 0x5Eu) = (int16_t)(kf + 1);
        } else if ((uint16_t)(kanim - 4) <= 1u) {
            if ((*VIEW(int16_t, racer + 0x9Cu) == 0 && *VIEW(int16_t, racer + 0x9Eu) != 0) ||
                *VIEW(int16_t, racer + 0x80u) != 0) {
                if (*VIEW(int16_t, inst + 0x5Eu) > 4) {
                    *EDIT(int16_t, inst + 0x5Eu) = 4;
                }
            }
        }
    }
}

/* 8C0AA720: update vehicle color tint and skidmark spawn flags. */
PORT(8c0aa720) {
    ENTER(0x8C0AA720u);
    FRAME(20);
    uint32_t racer = c->r[4];
    uint32_t inst = c->r[5];

    *EDIT(uint8_t, inst + 0xDBu) = (uint8_t)b5_call1(c, 0x8C0899A0u, *VIEW(uint32_t, racer));
    if (b5_call0(c, 0x8C08CE40u) != 0) {
        return;
    }

    if (*VIEW(int32_t, racer_ai_ptr(*VIEW(int32_t, racer))) == 8 &&
        *VIEW(int16_t, racer + 0x82u) <= 3) {
        *EDIT(uint32_t, racer + 0x164u) = 1u;
        *EDIT(uint32_t, racer + 0x168u) = 1u;
    }

    uint32_t gt = *VIEW(uint32_t, RACER_GAMETRACKER_PTR);
    uint32_t pad_held = *VIEW(uint32_t, gt + 0x17DE0u + (uint32_t)(*VIEW(int32_t, racer + 4u) * 20));
    if ((pad_held & *VIEW(uint32_t, RACER_BTN_BRAKE)) != 0 &&
        *VIEW(int32_t, racer + 0x64u) > 16 &&
        *VIEW(int16_t, racer + 0x84u) == 0 &&
        *VIEW(int16_t, racer + 0x82u) <= 3) {
        *EDIT(uint32_t, racer + 0x164u) = 1u;
    }

    if ((*VIEW(int16_t, racer + 0x9Cu) != 0 ||
         (*VIEW(int16_t, racer + 0x9Cu) == 0 && *VIEW(int16_t, racer + 0x9Eu) != 0)) &&
        *VIEW(int16_t, racer + 0x82u) <= 3) {
        *EDIT(uint32_t, racer + 0x164u) = 1u;
        *EDIT(uint32_t, racer + 0x168u) = 1u;
    }
}

/* 8C0AAAC0: resolve racer collision against terrain floor or wall face. */
PORT(8c0aaac0) {
    ENTER(0x8C0AAAC0u);
    FRAME(124);
    uint32_t racer = c->r[4];
    uint32_t inst = c->r[5];
    uint32_t hit = c->r[6];

    uint32_t rdata = *VIEW(uint32_t, *VIEW(uint32_t, racer + 0x15Cu) + 0x24u);
    int32_t nx = (int32_t)*VIEW(int16_t, hit + 0x4Cu);
    int32_t ny = (int32_t)*VIEW(int16_t, hit + 0x4Eu);
    int32_t nz = (int32_t)*VIEW(int16_t, hit + 0x50u);
    uint32_t tface = *VIEW(uint32_t, hit + 0x20u);

    int32_t pen = *VIEW(int32_t, hit + 0x44u);
    *EDIT(int16_t, hit + 0x54u) = (int16_t)((nx * pen + 2048) >> 12);
    *EDIT(int16_t, hit + 0x56u) = (int16_t)((ny * pen + 2048) >> 12);
    *EDIT(int16_t, hit + 0x58u) = (int16_t)((nz * pen + 2048) >> 12);

    int32_t vx12 = (*VIEW(int32_t, racer + 0x14u) + 2048) >> 12;
    int32_t vy12 = (*VIEW(int32_t, racer + 0x18u) + 2048) >> 12;
    int32_t vz12 = (*VIEW(int32_t, racer + 0x1Cu) + 2048) >> 12;
    int32_t vn = vx12 * nx + vy12 * ny + vz12 * nz;

    if (vn < 0) {
        int32_t neg_vn = -vn;
        int32_t sh = (neg_vn + (neg_vn < 0 ? 0x7FFFF : 0)) >> 19;
        int32_t vn_s = (sh != 0) ? r_shad(vn, -sh) : vn;
        *EDIT(int32_t, racer + 0x14u) = *VIEW(int32_t, racer + 0x14u) - r_shad(nx * vn_s, sh - 12);
        *EDIT(int32_t, racer + 0x18u) = *VIEW(int32_t, racer + 0x18u) - r_shad(ny * vn_s, sh - 12);
        *EDIT(int32_t, racer + 0x1Cu) = *VIEW(int32_t, racer + 0x1Cu) - r_shad(nz * vn_s, sh - 12);

        if ((uint16_t)*VIEW(int16_t, inst + 0x6Eu) <= 1u && vn < -0x40000) {
            int32_t abs_sh = (neg_vn < 0) ? (-sh) : sh; /* matches (-(r7 < 0) ^ r10) - -(r7 < 0) */
            if ((nz <= 2999 && abs_sh <= 1499) ||
                (nz > 2999 && *VIEW(int16_t, racer + 0x82u) > 19)) {
                int16_t hit_anim = 2;
                uint32_t rinst = *VIEW(uint32_t, racer + 8u);
                if (rdata != 0 && *VIEW(int16_t, *VIEW(uint32_t, rinst + 0x1Cu) + 0x0Eu) > 0) {
                    hit_anim = (*VIEW(uint32_t, rdata + 0x0Cu) != 0) ? 3 : 2;
                }
                *EDIT(int16_t, inst + 0x6Eu) = hit_anim;
                *EDIT(int16_t, inst + 0x5Eu) = 0;
            }
        }

        if (nz > 2999 && (*VIEW(int16_t, tface + 6u) & 15) != 2) {
            if (tface != 0 && (*VIEW(int16_t, tface + 6u) & 14) == 6 && vz12 <= -10) {
                b5_call4(c, 0x8C0AD5C0u, racer, inst, 8u, 8u);
            }
            *EDIT(int16_t, racer + 0x82u) = 0;
            *EDIT(int32_t, racer + 0x90u) = nx;
            *EDIT(int32_t, racer + 0x94u) = ny;
            *EDIT(int32_t, racer + 0x98u) = nz;

            uint32_t ai = racer_ai_ptr(*VIEW(int32_t, racer));
            int32_t ai_st = *VIEW(int32_t, ai);
            if (ai_st != 8 && ai_st != 6 && *VIEW(int32_t, ai + 0x12Cu) == 0 &&
                *VIEW(int16_t, racer + 0x80u) == 0) {
                int16_t p = (int16_t)r_div2_trunc((int32_t)*VIEW(int16_t, racer + 0x2Cu));
                *EDIT(int16_t, racer + 0x2Cu) = p;
                if (vn <= 0x3FFFF) {
                    if (r_abs32((int32_t)p) > 96) {
                        p = (p >= 0) ? 96 : -96;
                        *EDIT(int16_t, racer + 0x2Cu) = p;
                    }
                    if (r_abs32((int32_t)p) <= 15) {
                        *EDIT(int16_t, racer + 0x2Cu) = 0;
                    }
                }
            }
        } else {
            /* Wall / steep slope collision */
            if (((*VIEW(uint32_t, inst + 0x10u) >> 9) & 1u) != 0 && vn <= 0x2FFFF) {
                uint32_t gt = *VIEW(uint32_t, RACER_GAMETRACKER_PTR);
                int do_sparks = 1;
                if (*VIEW(int16_t, gt + 0x18100u) == 1 &&
                    b5_call0(c, 0x8C089640u) != 1u &&
                    (*VIEW(uint32_t, gt + 0x17DC4u) & 2u) == 0) {
                    do_sparks = 0;
                }
                if (do_sparks) {
                    int16_t ox = *VIEW(int16_t, inst + 0x58u);
                    int16_t oy = *VIEW(int16_t, inst + 0x5Au);
                    int16_t oz = *VIEW(int16_t, inst + 0x5Cu);
                    *EDIT(int16_t, inst + 0x58u) = *VIEW(int16_t, hit + 0x88u);
                    *EDIT(int16_t, inst + 0x5Au) = *VIEW(int16_t, hit + 0x8Au);
                    *EDIT(int16_t, inst + 0x5Cu) = *VIEW(int16_t, hit + 0x8Cu);
                    ON_STACK(8) {
                        *EDIT(uint32_t, IN_FRAME(0)) = 1024u;
                        *EDIT(uint32_t, IN_FRAME(4)) = 0u;
                        b5_call4(c, 0x8C0D0D80u, inst, 2u, 0u, 8u);
                    }
                    ON_STACK(8) {
                        *EDIT(uint32_t, IN_FRAME(0)) = 1024u;
                        *EDIT(uint32_t, IN_FRAME(4)) = 0u;
                        b5_call4(c, 0x8C0D0D80u, inst, 2u, *VIEW(uint32_t, RACER_OBJ_SPARK), 4u);
                    }
                    *EDIT(int16_t, inst + 0x58u) = ox;
                    *EDIT(int16_t, inst + 0x5Au) = oy;
                    *EDIT(int16_t, inst + 0x5Cu) = oz;
                }
            }

            if (*VIEW(int32_t, racer + 0x1Cu) > 0) {
                *EDIT(int32_t, racer + 0x1Cu) = *VIEW(int32_t, racer + 0x1Cu) >> 5;
            }

            int32_t side_raw = nx * (int32_t)*VIEW(int16_t, racer + 0x54u) +
                               ny * (int32_t)*VIEW(int16_t, racer + 0x56u) +
                               nz * (int32_t)*VIEW(int16_t, racer + 0x58u);
            int32_t side12 = side_raw >> 12;
            int32_t abs_side = (side_raw < 0) ? -side12 : side12;

            if (*VIEW(int32_t, racer + 0x0Cu) >= 0) {
                if ((uint16_t)(*VIEW(int16_t, inst + 0x6Eu) - 2) <= 1u ||
                    *VIEW(int16_t, racer + 0x84u) != 0 ||
                    (vn < -0x40000 && abs_side <= 1199)) {
                    uint32_t min_d_addr = IN_FRAME(0);
                    uint32_t max_d_addr = IN_FRAME(4);
                    b5_call3(c, 0x8C0A7940u, inst + 88u, min_d_addr, max_d_addr);
                    if (*VIEW(int32_t, min_d_addr) <= 0x22550F) {
                        b5_call2(c, 0x8C0A7EE0u, *VIEW(uint32_t, racer + 0x0Cu), 69u);
                    }
                }
            }

            if ((*VIEW(int16_t, tface + 6u) & 15) == 2) {
                if (vx12 * nx + vy12 * ny < 0) {
                    int16_t px = (int16_t)nx;
                    int16_t py = (int16_t)ny;
                    int16_t pz = 0;
                    r_fast_norm_vec3(c, &px, &py, &pz);
                    *EDIT(int32_t, racer + 0x14u) = *VIEW(int32_t, racer + 0x14u) + (int32_t)px * 12;
                    *EDIT(int32_t, racer + 0x18u) = *VIEW(int32_t, racer + 0x18u) + (int32_t)py * 12;
                }
            } else {
                *EDIT(int32_t, racer + 0x14u) = r_div16_trunc(*VIEW(int32_t, racer + 0x14u) * 14);
                *EDIT(int32_t, racer + 0x18u) = r_div16_trunc(*VIEW(int32_t, racer + 0x18u) * 14);
            }

            *EDIT(int32_t, racer + 0x70u) = 0;
            if (vn < -0x30000 || (*VIEW(int16_t, tface + 6u) & 15) == 2) {
                *EDIT(int16_t, racer + 0x9Eu) = 0;
                *EDIT(int16_t, racer + 0x9Cu) = 0;
                *EDIT(int16_t, racer + 0x80u) = 0;
                *EDIT(int16_t, racer + 0xBAu) = 0;
                *EDIT(int16_t, racer + 0xB6u) = 0;
            }
            if (*VIEW(int16_t, racer + 0x84u) == 0) {
                int16_t yaw = *VIEW(int16_t, inst + 0x64u);
                yaw = (int16_t)(((side12 < 0) ? (yaw + 128) : (yaw - 128)) & 4095);
                *EDIT(int16_t, inst + 0x64u) = yaw;
            }
            b5_call3(c, 0x8C0A0F80u, racer, inst, 9u);
        }
    }

    *EDIT(int16_t, inst + 0x58u) = (int16_t)(*VIEW(int16_t, inst + 0x58u) + *VIEW(int16_t, hit + 0x54u));
    *EDIT(int16_t, inst + 0x5Au) = (int16_t)(*VIEW(int16_t, inst + 0x5Au) + *VIEW(int16_t, hit + 0x56u));
    *EDIT(int16_t, inst + 0x5Cu) = (int16_t)(*VIEW(int16_t, inst + 0x5Cu) + *VIEW(int16_t, hit + 0x58u));
    b5_call3(c, 0x8C0BF080u, inst, hit + 0x54u, *VIEW(uint32_t, RACER_GAMETRACKER_PTR));
}

/* 8C0AB1C0: resolve racer collision against another racer, obstacle, or pickup instance. */
PORT(8c0ab1c0) {
    ENTER(0x8C0AB1C0u);
    FRAME(76);
    uint32_t racer = c->r[4];
    uint32_t inst = c->r[5];
    uint32_t col = c->r[6];

    uint32_t other_inst = *VIEW(uint32_t, col + 0x10u);
    if (other_inst == inst) {
        other_inst = *VIEW(uint32_t, col + 0x14u);
    }
    if (other_inst == 0) {
        b5_call0(c, B5_GAMEPAD_CLEAR);
    }

    int32_t vx12 = *VIEW(int32_t, racer + 0x14u) >> 12;
    int32_t vy12 = *VIEW(int32_t, racer + 0x18u) >> 12;
    int32_t vz12 = *VIEW(int32_t, racer + 0x1Cu) >> 12;

    uint32_t other_racer = b5_call1(c, 0x8C0ADB60u, other_inst);
    uint32_t other_obj = *VIEW(uint32_t, other_inst + 0x1Cu);

    if (((*VIEW(uint32_t, other_obj + 4u) & 16u) != 0) && other_racer == 0) {
        uint32_t fn = *VIEW(uint32_t, other_inst + 0xF8u);
        if (fn != 0) {
            b5_call4(c, fn, other_inst, *VIEW(uint32_t, RACER_GAMETRACKER_PTR), 2003u, inst);
        }
        if (*VIEW(int32_t, racer + 4u) >= 0 && *VIEW(int32_t, racer + 0x64u) > 59) {
            r_rumble(c, *VIEW(int16_t, racer + 4u), 1, -1, 1638, 1, 1);
        }
        return;
    }

    if ((*VIEW(uint32_t, other_obj + 0u) & 0x2000u) != 0) {
        *EDIT(int16_t, inst + 0x58u) = (int16_t)(*VIEW(int16_t, inst + 0x58u) + *VIEW(int16_t, col + 0x20u));
        *EDIT(int16_t, inst + 0x5Au) = (int16_t)(*VIEW(int16_t, inst + 0x5Au) + *VIEW(int16_t, col + 0x22u));
        *EDIT(int16_t, inst + 0x5Cu) = (int16_t)(*VIEW(int16_t, inst + 0x5Cu) + *VIEW(int16_t, col + 0x24u));
        b5_call3(c, 0x8C0BF080u, inst, col + 0x20u, *VIEW(uint32_t, RACER_GAMETRACKER_PTR));
        *EDIT(int32_t, racer + 0x1Cu) = 0;
        *EDIT(int16_t, racer + 0x82u) = 0;
        *EDIT(int32_t, racer + 0x90u) = (int32_t)*VIEW(int16_t, col + 0x18u);
        *EDIT(int32_t, racer + 0x94u) = (int32_t)*VIEW(int16_t, col + 0x1Au);
        *EDIT(int32_t, racer + 0x98u) = (int32_t)*VIEW(int16_t, col + 0x1Cu);
        *EDIT(int16_t, racer + 0x2Cu) = 0;
        return;
    }

    int push_out = 1;
    if (other_racer != 0) {
        if (*VIEW(uint32_t, other_racer + 0x8Cu) != 0 && *VIEW(uint32_t, racer + 0x8Cu) == 0) {
            push_out = 0;
            uint32_t fn = *VIEW(uint32_t, other_inst + 0xF8u);
            if (fn != 0) {
                b5_call4(c, fn, other_inst, *VIEW(uint32_t, RACER_GAMETRACKER_PTR), 2007u, inst);
            }
        } else if (*VIEW(uint32_t, racer + 0x8Cu) == 0) {
            int32_t dx = *VIEW(int16_t, other_inst + 0x58u) - *VIEW(int16_t, inst + 0x58u);
            int32_t dy = *VIEW(int16_t, other_inst + 0x5Au) - *VIEW(int16_t, inst + 0x5Au);
            int32_t dz = *VIEW(int16_t, other_inst + 0x5Cu) - *VIEW(int16_t, inst + 0x5Cu);
            if (vx12 * dx + vy12 * dy + vz12 * dz >= 0) {
                int32_t tmp_x = *VIEW(int32_t, racer + 0x14u);
                int32_t tmp_y = *VIEW(int32_t, racer + 0x18u);
                *EDIT(int32_t, racer + 0x14u) = *VIEW(int32_t, other_racer + 0x14u);
                *EDIT(int32_t, racer + 0x18u) = *VIEW(int32_t, other_racer + 0x18u);
                *EDIT(int32_t, other_racer + 0x14u) = tmp_x;
                *EDIT(int32_t, other_racer + 0x18u) = tmp_y;
            }
            if (*VIEW(uint32_t, other_racer + 0x88u) == 0 && *VIEW(uint32_t, racer + 0x88u) != 0) {
                int32_t oai = *VIEW(int32_t, racer_ai_ptr(*VIEW(int32_t, other_racer)));
                if (oai != 8 && oai != 6) {
                    b5_call3(c, 0x8C0A0F80u, other_racer, *VIEW(uint32_t, other_racer + 8u), 8u);
                    uint32_t star = *VIEW(uint32_t, RACER_OBJ_STAR);
                    if (star != 0 && *VIEW(int16_t, racer + 0x8Au) != 0) {
                        uint32_t fn = *VIEW(uint32_t, star + 0x34u);
                        b5_call4(c, fn, inst, *VIEW(uint32_t, RACER_GAMETRACKER_PTR), 2012u, racer);
                    }
                }
            }
        }
    } else {
        int32_t dot = vx12 * (int32_t)*VIEW(int16_t, col + 0x20u) +
                      vy12 * (int32_t)*VIEW(int16_t, col + 0x22u) +
                      vz12 * (int32_t)*VIEW(int16_t, col + 0x24u);
        if (dot >= 0) {
            SPEND(41);
        } else {
            *EDIT(int32_t, racer + 0x14u) = r_div16_trunc(-(*VIEW(int32_t, racer + 0x14u) * 6));
            *EDIT(int32_t, racer + 0x18u) = r_div16_trunc(-(*VIEW(int32_t, racer + 0x18u) * 6));
            *EDIT(int32_t, racer + 0x1Cu) = r_div16_trunc(-(*VIEW(int32_t, racer + 0x1Cu) * 6));
            *EDIT(int32_t, racer + 0x70u) = 0;
            if (*VIEW(int16_t, racer + 0x9Cu) != 0 || *VIEW(int16_t, racer + 0x9Eu) == 0) {
                *EDIT(int16_t, racer + 0x9Eu) = 0;
                *EDIT(int16_t, racer + 0x9Cu) = 0;
            }
            int16_t dx = (int16_t)(*VIEW(int16_t, inst + 0x58u) - *VIEW(int16_t, other_inst + 0x58u));
            int16_t dy = (int16_t)(*VIEW(int16_t, inst + 0x5Au) - *VIEW(int16_t, other_inst + 0x5Au));
            int16_t dz = (int16_t)(*VIEW(int16_t, inst + 0x5Cu) - *VIEW(int16_t, other_inst + 0x5Cu));
            r_fast_norm_vec3(c, &dx, &dy, &dz);
            int32_t sdot = ((int32_t)*VIEW(int16_t, racer + 0x54u) * dx +
                            (int32_t)*VIEW(int16_t, racer + 0x56u) * dy +
                            (int32_t)*VIEW(int16_t, racer + 0x58u) * dz) >> 12;
            int16_t turn = (sdot >= 0) ? -256 : 256;
            *EDIT(int16_t, inst + 0x64u) = (int16_t)((turn + *VIEW(int16_t, inst + 0x64u)) & 4095);
            int32_t spd = *VIEW(int32_t, racer + 0x64u);
            if (spd > 20) {
                *EDIT(int32_t, racer + 0x148u) = spd;
            }
        }
    }

    if (push_out) {
        *EDIT(int16_t, inst + 0x58u) =
            (int16_t)((((int32_t)*VIEW(int16_t, col + 0x20u) * 0x1068) >> 12) + *VIEW(int16_t, inst + 0x58u));
        *EDIT(int16_t, inst + 0x5Au) =
            (int16_t)((((int32_t)*VIEW(int16_t, col + 0x22u) * 0x1068) >> 12) + *VIEW(int16_t, inst + 0x5Au));
        *EDIT(int16_t, inst + 0x5Cu) =
            (int16_t)((((int32_t)*VIEW(int16_t, col + 0x24u) * 0x1068) >> 12) + *VIEW(int16_t, inst + 0x5Cu));
        b5_call3(c, 0x8C0BF080u, inst, col + 0x20u, *VIEW(uint32_t, RACER_GAMETRACKER_PTR));
    }
}

/* 8C0AB6E0: handle incoming weapon-hit message (2007) on a racer. */
PORT(8c0ab6e0) {
    ENTER(0x8C0AB6E0u);
    FRAME(16);
    uint32_t racer = c->r[4];
    uint32_t inst = c->r[5];
    uint32_t msg = c->r[6];
    if (msg != 2007u) {
        return;
    }

    if (*VIEW(uint32_t, racer + 0x88u) == 0) {
        b5_call3(c, 0x8C0A0F80u, racer, inst, 6u);
        *EDIT(uint32_t, racer + 0x12Cu) = r_sound_play3d(c, inst + 88u, 2129u, 0, 120, 15000u);
        b5_call2(c, 0x8C08D180u, *VIEW(uint32_t, racer), inst);
    } else if (*VIEW(int16_t, racer + 0x8Au) != 0) {
        uint32_t star = *VIEW(uint32_t, RACER_OBJ_STAR);
        if (star != 0) {
            b5_call4(c, *VIEW(uint32_t, star + 0x34u), inst,
                     *VIEW(uint32_t, RACER_GAMETRACKER_PTR), 2012u, racer);
        }
    }
}

/* 8C0ABDA0: compute effective max speed and clamp racer velocity magnitude. */
PORT(8c0abda0) {
    ENTER(0x8C0ABDA0u);
    FRAME(28);
    uint32_t racer = c->r[4];
    uint32_t inst = c->r[5];

    int32_t max_spd = *VIEW(int32_t, racer + 0xA8u) +
                      *VIEW(int16_t, racer + 0xB4u) +
                      *VIEW(int16_t, racer + 0xB6u) +
                      *VIEW(int16_t, racer + 0xB8u) +
                      *VIEW(int16_t, racer + 0xBAu) +
                      *VIEW(int16_t, racer + 0xBCu);
    *EDIT(int32_t, racer + 0x68u) = max_spd;

    if (*VIEW(int16_t, racer + 0x84u) != 0) {
        max_spd = r_div2_trunc(max_spd);
        *EDIT(int32_t, racer + 0x68u) = max_spd;
    }
    if (*VIEW(int16_t, racer + 0x9Cu) != 0) {
        max_spd += 10;
        *EDIT(int32_t, racer + 0x68u) = max_spd;
    }
    if (*VIEW(int16_t, racer + 0x82u) > 3) {
        max_spd += 12;
        *EDIT(int32_t, racer + 0x68u) = max_spd;
    }

    int32_t cap = *VIEW(int32_t, racer + 0x6Cu);
    if (cap < 0) {
        if (max_spd < 10) max_spd = 10;
        if (max_spd > 256) max_spd = 256;
    } else {
        int32_t lim = (max_spd < 0) ? 0 : max_spd;
        max_spd = (cap > lim) ? lim : cap;
    }
    *EDIT(int32_t, racer + 0x68u) = max_spd;

    int32_t cur_spd = (int32_t)b5_call3(c, 0x8C0ADBA0u, *VIEW(uint32_t, racer + 0x14u),
                                        *VIEW(uint32_t, racer + 0x18u),
                                        *VIEW(uint32_t, racer + 0x1Cu)) >> 12;
    *EDIT(int32_t, racer + 0x64u) = cur_spd;

    if (max_spd != 0 && cur_spd > max_spd) {
        int32_t qx = b5_sdiv(c, *VIEW(int32_t, racer + 0x14u), cur_spd);
        *EDIT(int32_t, racer + 0x14u) = qx;
        int32_t qy = b5_sdiv(c, *VIEW(int32_t, racer + 0x18u), *VIEW(int32_t, racer + 0x64u));
        *EDIT(int32_t, racer + 0x18u) = qy;
        int32_t qz = b5_sdiv(c, *VIEW(int32_t, racer + 0x1Cu), *VIEW(int32_t, racer + 0x64u));
        *EDIT(int32_t, racer + 0x1Cu) = qz;

        int32_t ms = *VIEW(int32_t, racer + 0x68u);
        *EDIT(int32_t, racer + 0x14u) = qx * ms;
        *EDIT(int32_t, racer + 0x18u) = qy * ms;
        *EDIT(int32_t, racer + 0x1Cu) = qz * ms;
        *EDIT(int32_t, racer + 0x64u) = ms;
        return;
    }

    uint32_t tface = *VIEW(uint32_t, inst + 0xB4u);
    if (tface != 0 && (*VIEW(int16_t, tface + 6u) & 15) == 2) {
        return;
    }
    if (max_spd == 0 ||
        (cur_spd <= 10 && *VIEW(int16_t, racer + 0x82u) <= 3 && *VIEW(int32_t, racer + 0x70u) == 0)) {
        if (*VIEW(int16_t, inst + 0xECu) > *VIEW(int16_t, inst + 0x5Cu) - 50) {
            *EDIT(int16_t, racer + 0x82u) = 0;
            *EDIT(int32_t, racer + 0x64u) = 0;
            *EDIT(int32_t, racer + 0x14u) = 0;
            *EDIT(int32_t, racer + 0x18u) = 0;
            *EDIT(int32_t, racer + 0x1Cu) = 0;
        }
    }
}

/* 8C0ABF40: return base lateral grip factor (0x1000 on track type 2 or reverse, else 2867). */
PORT(8c0abf40) {
    ENTER(0x8C0ABF40u);
    FRAME(12);
    uint32_t racer = c->r[4];
    uint32_t gt = *VIEW(uint32_t, RACER_GAMETRACKER_PTR);
    if (b5_call1(c, 0x8C08CE00u, (uint16_t)*VIEW(int16_t, gt + 0x18100u)) == 2u) {
        c->r[0] = 0x1000u;
        return;
    }
    c->r[0] = (*VIEW(int16_t, racer + 0x84u) != 0) ? 0x1000u : 2867u;
}

/* 8C0ABFA0: award one coin to a racer, spawning the coin inventory item if needed. */
PORT(8c0abfa0) {
    ENTER(0x8C0ABFA0u);
    FRAME(28);
    uint32_t racer = c->r[4];
    uint32_t inv = *VIEW(uint32_t, racer + 0x100u);
    uint32_t coins = *VIEW(uint32_t, racer + 0x104u);
    if (inv == 0) {
        b5_call0(c, B5_GAMEPAD_CLEAR);
    }

    if (coins != 0) {
        *EDIT(int16_t, coins + 0x1Au) = (int16_t)(*VIEW(int16_t, coins + 0x1Au) + 1);
    } else {
        coins = b5_call2(c, 0x8C06F0C0u, 48u, 0u);
        if (coins == 0) {
            b5_call0(c, B5_GAMEPAD_CLEAR);
        }
        uint32_t coin_obj = *VIEW(uint32_t, RACER_OBJ_COIN);
        uint32_t name_ptr = *VIEW(uint32_t, coin_obj + 0x28u);
        *EDIT(uint32_t, coins + 0x10u) = coin_obj;
        *EDIT(uint32_t, coins + 0x08u) = *VIEW(uint32_t, name_ptr + 0u);
        *EDIT(uint32_t, coins + 0x0Cu) = *VIEW(uint32_t, name_ptr + 4u);
        *EDIT(int16_t, coins + 0x1Au) = 1;
        b5_call3(c, 0x8C06EF20u, inv, coins, 3u);
        *EDIT(uint32_t, racer + 0x104u) = coins;
    }

    uint32_t gt = *VIEW(uint32_t, RACER_GAMETRACKER_PTR);
    if ((uint16_t)(*VIEW(int16_t, gt + 0x18100u) - 10) > 2u &&
        *VIEW(int16_t, coins + 0x1Au) > 10) {
        *EDIT(int16_t, coins + 0x1Au) = 10;
    }
    b5_call2(c, 0x8C08BC40u, *VIEW(uint32_t, racer), (uint32_t)(int32_t)*VIEW(int16_t, coins + 0x1Au));
    c->r[0] = (uint32_t)(int32_t)*VIEW(int16_t, coins + 0x1Au);
}

/* 8C0AC080: transform two skidmark edge offsets into world space using GTE matrix math. */
PORT(8c0ac080) {
    ENTER(0x8C0AC080u);
    uint32_t out0 = *VIEW(uint32_t, c->r[15] + 0u);
    uint32_t out1 = *VIEW(uint32_t, c->r[15] + 4u);
    uint32_t wheel_off = *VIEW(uint32_t, c->r[15] + 8u);
    FRAME(44);

    uint32_t base_mat = c->r[4];
    uint32_t rot_mat = c->r[5];
    uint32_t edge0 = c->r[6];
    uint32_t edge1 = c->r[7];

    for (uint32_t i = 0; i < 9u; i++) {
        *EDIT(int16_t, RACER_GTE_MAT + i * 2u) = *VIEW(int16_t, base_mat + i * 2u);
    }
    *EDIT(int16_t, RACER_GTE_VEC + 0u) = *VIEW(int16_t, wheel_off + 0u);
    *EDIT(int16_t, RACER_GTE_VEC + 2u) = *VIEW(int16_t, wheel_off + 2u);
    *EDIT(int16_t, RACER_GTE_VEC + 4u) = *VIEW(int16_t, wheel_off + 4u);
    b5_call0(c, 0x8C05FFC0u);
    int16_t cx = (int16_t)(*VIEW(int16_t, RACER_GTE_OUT + 0u) + *VIEW(int16_t, base_mat + 0x14u));
    int16_t cy = (int16_t)(*VIEW(int16_t, RACER_GTE_OUT + 4u) + *VIEW(int16_t, base_mat + 0x18u));
    int16_t cz = (int16_t)(*VIEW(int16_t, RACER_GTE_OUT + 8u) + *VIEW(int16_t, base_mat + 0x1Cu));

    for (uint32_t i = 0; i < 9u; i++) {
        *EDIT(int16_t, RACER_GTE_MAT + i * 2u) = *VIEW(int16_t, rot_mat + i * 2u);
    }
    *EDIT(int16_t, RACER_GTE_VEC + 0u) = *VIEW(int16_t, edge0 + 0u);
    *EDIT(int16_t, RACER_GTE_VEC + 2u) = *VIEW(int16_t, edge0 + 2u);
    *EDIT(int16_t, RACER_GTE_VEC + 4u) = *VIEW(int16_t, edge0 + 4u);
    b5_call0(c, 0x8C05FFC0u);
    *EDIT(int16_t, out0 + 0u) = (int16_t)(*VIEW(int16_t, RACER_GTE_OUT + 0u) + cx);
    *EDIT(int16_t, out0 + 2u) = (int16_t)(*VIEW(int16_t, RACER_GTE_OUT + 4u) + cy);
    *EDIT(int16_t, out0 + 4u) = (int16_t)(*VIEW(int16_t, RACER_GTE_OUT + 8u) + cz);

    for (uint32_t i = 0; i < 9u; i++) {
        *EDIT(int16_t, RACER_GTE_MAT + i * 2u) = *VIEW(int16_t, rot_mat + i * 2u);
    }
    *EDIT(int16_t, RACER_GTE_VEC + 0u) = *VIEW(int16_t, edge1 + 0u);
    *EDIT(int16_t, RACER_GTE_VEC + 2u) = *VIEW(int16_t, edge1 + 2u);
    *EDIT(int16_t, RACER_GTE_VEC + 4u) = *VIEW(int16_t, edge1 + 4u);
    b5_call0(c, 0x8C05FFC0u);
    *EDIT(int16_t, out1 + 0u) = (int16_t)(*VIEW(int16_t, RACER_GTE_OUT + 0u) + cx);
    *EDIT(int16_t, out1 + 2u) = (int16_t)(*VIEW(int16_t, RACER_GTE_OUT + 4u) + cy);
    *EDIT(int16_t, out1 + 4u) = (int16_t)(*VIEW(int16_t, RACER_GTE_OUT + 8u) + cz);
}

/* 8C0AC2A0: emit a pair of textured skidmark quads behind two wheels. */
PORT(8c0ac2a0) {
    ENTER(0x8C0AC2A0u);
    uint32_t wheel1 = *VIEW(uint32_t, c->r[15] + 0u);
    int32_t scale = *VIEW(int32_t, c->r[15] + 4u);
    int16_t yaw_vel = (int16_t)*VIEW(int32_t, c->r[15] + 8u);
    int16_t yaw_car = (int16_t)*VIEW(int32_t, c->r[15] + 12u);
    FRAME(228);

    uint32_t racer = c->r[4];
    uint32_t inst = c->r[5];
    uint32_t skid_obj = c->r[6];
    uint32_t wheel0 = c->r[7];

    uint32_t zero_vec = IN_FRAME(0);    /* 8 bytes */
    uint32_t rot_addr = IN_FRAME(8);    /* 8 bytes */
    uint32_t m_cur_car = IN_FRAME(16);  /* 32 bytes (s_D4) */
    uint32_t m_prev_car = IN_FRAME(48); /* 32 bytes (s_B4) */
    uint32_t m_cur_vel = IN_FRAME(80);  /* 32 bytes (s_94) */
    uint32_t m_prev_vel = IN_FRAME(112);/* 32 bytes (s_74) */

    *EDIT(int16_t, zero_vec + 0u) = 0;
    *EDIT(int16_t, zero_vec + 2u) = 0;
    *EDIT(int16_t, zero_vec + 4u) = 0;

    uint32_t fx_pool = *VIEW(uint32_t, RACER_FX_POOL_PTR);
    if (b5_call1(c, 0x8C07E6A0u, fx_pool) == 0) {
        return;
    }
    uint32_t fx0 = b5_call1(c, 0x8C07E6C0u, fx_pool);
    uint32_t fx1 = b5_call1(c, 0x8C07E6C0u, fx_pool);
    if (fx0 == 0 || fx1 == 0) {
        return;
    }

    uint32_t poly = b5_call1(c, 0x8C07E640u, fx_pool);
    uint32_t model0 = *VIEW(uint32_t, *VIEW(uint32_t, skid_obj + 0x10u));
    ON_STACK(28) {
        *EDIT(uint32_t, IN_FRAME(0)) = *VIEW(uint32_t, model0 + 0x14u);
        *EDIT(uint32_t, IN_FRAME(4)) = *VIEW(uint32_t, model0 + 0x08u);
        *EDIT(uint32_t, IN_FRAME(8)) = zero_vec;
        *EDIT(uint32_t, IN_FRAME(12)) = 0;
        *EDIT(uint32_t, IN_FRAME(16)) = 0;
        *EDIT(uint32_t, IN_FRAME(20)) = *VIEW(uint32_t, RACER_FX_POOL_PTR);
        *EDIT(uint32_t, IN_FRAME(24)) = 4u;
        b5_call4(c, 0x8C0817E0u, fx0, 0x8C0AD800u, poly, inst);
    }

    uint32_t verts = *VIEW(uint32_t, model0 + 0x08u);
    *EDIT(int16_t, fx0 + 0x24u) = *VIEW(int16_t, verts + 0x18u);
    *EDIT(int16_t, fx0 + 0x26u) = *VIEW(int16_t, verts + 0x1Au);
    *EDIT(int16_t, fx0 + 0x28u) = *VIEW(int16_t, verts + 0x1Cu);

    *EDIT(int16_t, fx0 + 0x2Cu) = *VIEW(int16_t, verts + 0x08u);
    *EDIT(int16_t, fx0 + 0x2Eu) = *VIEW(int16_t, verts + 0x0Au);
    *EDIT(int16_t, fx0 + 0x30u) = *VIEW(int16_t, verts + 0x0Cu);

    *EDIT(int16_t, fx0 + 0x34u) = *VIEW(int16_t, verts + 0x00u);
    *EDIT(int16_t, fx0 + 0x36u) = *VIEW(int16_t, verts + 0x02u);
    *EDIT(int16_t, fx0 + 0x38u) = *VIEW(int16_t, verts + 0x04u);

    *EDIT(int16_t, fx0 + 0x3Cu) = *VIEW(int16_t, verts + 0x10u);
    *EDIT(int16_t, fx0 + 0x3Eu) = *VIEW(int16_t, verts + 0x12u);
    *EDIT(int16_t, fx0 + 0x40u) = *VIEW(int16_t, verts + 0x14u);

    uint32_t desc = *VIEW(uint32_t, fx0 + 0x14u);
    *EDIT(uint32_t, desc + 0x20u) = 0;
    *EDIT(uint32_t, desc + 0x24u) = 0;
    *EDIT(uint32_t, desc + 0x28u) = 0;

    for (uint32_t off = 0x24u; off <= 0x3Cu; off += 8u) {
        *EDIT(int16_t, fx0 + off + 0u) = (int16_t)(((int32_t)*VIEW(int16_t, fx0 + off + 0u) * scale) >> 12);
        *EDIT(int16_t, fx0 + off + 2u) = (int16_t)(((int32_t)*VIEW(int16_t, fx0 + off + 2u) * scale) >> 12);
    }
    *EDIT(uint32_t, fx0 + 0x0Cu) = *VIEW(uint32_t, fx0 + 0x0Cu) | 0x8000u;

    b5_call3(c, RACER_MOVSTRSI, fx1, fx0, 14u);

    uint32_t im0 = *VIEW(uint32_t, inst + 0x30u);
    *EDIT(uint32_t, m_cur_car + 0x14u) = *VIEW(uint32_t, im0 + 0x14u);
    *EDIT(uint32_t, m_cur_vel + 0x14u) = *VIEW(uint32_t, im0 + 0x14u);
    *EDIT(uint32_t, m_cur_car + 0x18u) = *VIEW(uint32_t, im0 + 0x18u);
    *EDIT(uint32_t, m_cur_vel + 0x18u) = *VIEW(uint32_t, im0 + 0x18u);
    *EDIT(uint32_t, m_cur_car + 0x1Cu) = *VIEW(uint32_t, im0 + 0x1Cu);
    *EDIT(uint32_t, m_cur_vel + 0x1Cu) = *VIEW(uint32_t, im0 + 0x1Cu);

    *EDIT(int16_t, rot_addr + 0u) = *VIEW(int16_t, inst + 0x60u);
    *EDIT(int16_t, rot_addr + 2u) = *VIEW(int16_t, inst + 0x62u);
    *EDIT(int16_t, rot_addr + 4u) = yaw_car;
    b5_call2(c, 0x8C062800u, rot_addr, m_cur_car);
    *EDIT(int16_t, rot_addr + 4u) = yaw_vel;
    b5_call2(c, 0x8C062800u, rot_addr, m_cur_vel);

    uint32_t im1 = *VIEW(uint32_t, inst + 0x34u);
    *EDIT(uint32_t, m_prev_car + 0x14u) = *VIEW(uint32_t, im1 + 0x14u);
    *EDIT(uint32_t, m_prev_vel + 0x14u) = *VIEW(uint32_t, im1 + 0x14u);
    *EDIT(uint32_t, m_prev_car + 0x18u) = *VIEW(uint32_t, im1 + 0x18u);
    *EDIT(uint32_t, m_prev_vel + 0x18u) = *VIEW(uint32_t, im1 + 0x18u);
    *EDIT(uint32_t, m_prev_car + 0x1Cu) = *VIEW(uint32_t, im1 + 0x1Cu);
    *EDIT(uint32_t, m_prev_vel + 0x1Cu) = *VIEW(uint32_t, im1 + 0x1Cu);

    *EDIT(int16_t, rot_addr + 0u) = *VIEW(int16_t, inst + 0x78u);
    *EDIT(int16_t, rot_addr + 2u) = *VIEW(int16_t, inst + 0x7Au);
    *EDIT(int16_t, rot_addr + 4u) = *VIEW(int16_t, racer + 0x16Cu);
    b5_call2(c, 0x8C062800u, rot_addr, m_prev_car);
    *EDIT(int16_t, rot_addr + 4u) = *VIEW(int16_t, racer + 0x16Eu);
    b5_call2(c, 0x8C062800u, rot_addr, m_prev_vel);

    ON_STACK(12) {
        *EDIT(uint32_t, IN_FRAME(0)) = fx0 + 0x2Cu;
        *EDIT(uint32_t, IN_FRAME(4)) = fx0 + 0x3Cu;
        *EDIT(uint32_t, IN_FRAME(8)) = wheel0;
        b5_call4(c, 0x8C0AC080u, m_prev_car, m_prev_vel, fx0 + 0x24u, fx0 + 0x34u);
    }
    ON_STACK(12) {
        *EDIT(uint32_t, IN_FRAME(0)) = fx0 + 0x24u;
        *EDIT(uint32_t, IN_FRAME(4)) = fx0 + 0x34u;
        *EDIT(uint32_t, IN_FRAME(8)) = wheel0;
        b5_call4(c, 0x8C0AC080u, m_cur_car, m_cur_vel, fx0 + 0x24u, fx0 + 0x34u);
    }
    b5_call2(c, 0x8C0B4F40u, *VIEW(uint32_t, RACER_FX_POOL_PTR) + 0x15010u, fx0);

    ON_STACK(12) {
        *EDIT(uint32_t, IN_FRAME(0)) = fx1 + 0x2Cu;
        *EDIT(uint32_t, IN_FRAME(4)) = fx1 + 0x3Cu;
        *EDIT(uint32_t, IN_FRAME(8)) = wheel1;
        b5_call4(c, 0x8C0AC080u, m_prev_car, m_prev_vel, fx1 + 0x24u, fx1 + 0x34u);
    }
    ON_STACK(12) {
        *EDIT(uint32_t, IN_FRAME(0)) = fx1 + 0x24u;
        *EDIT(uint32_t, IN_FRAME(4)) = fx1 + 0x34u;
        *EDIT(uint32_t, IN_FRAME(8)) = wheel1;
        b5_call4(c, 0x8C0AC080u, m_cur_car, m_cur_vel, fx1 + 0x24u, fx1 + 0x34u);
    }
    b5_call2(c, 0x8C0B4F40u, *VIEW(uint32_t, RACER_FX_POOL_PTR) + 0x15010u, fx1);
}

/* 8C0AC680: attach a child instance (rider or flame) to a parent bone and draw it (preserves XMTRX). */
PORT(8c0ac680) {
    ENTER(0x8C0AC680u);
    uint32_t a0 = *VIEW(uint32_t, c->r[15] + 0u);
    uint32_t a1 = *VIEW(uint32_t, c->r[15] + 4u);
    uint32_t a2 = *VIEW(uint32_t, c->r[15] + 8u);
    int16_t z_off = (int16_t)*VIEW(int32_t, c->r[15] + 12u);
    FRAME(80);

    uint32_t parent = c->r[4];
    uint32_t child = c->r[5];
    int32_t bone = (int32_t)c->r[6];
    uint32_t draw_arg = c->r[7];

    if (child == 0 || bone < 0) {
        return;
    }
    uint32_t models = *VIEW(uint32_t, *VIEW(uint32_t, parent + 0x1Cu) + 0x10u);
    uint32_t cur_model = *VIEW(uint32_t, models + ((uint32_t)(int32_t)*VIEW(int16_t, parent + 0xB0u) << 2));
    if (bone >= *VIEW(int16_t, cur_model + 6u) || *VIEW(uint32_t, child + 0x30u) == 0) {
        return;
    }

    b5_call2(c, 0x8C096520u, *VIEW(uint32_t, *VIEW(uint32_t, child + 0xA8u) + 0x1Cu),
             (uint32_t)(int32_t)*VIEW(int16_t, child + 0x9Eu));

    uint32_t delta_addr = IN_FRAME(0);
    int16_t ox = *VIEW(int16_t, child + 0x58u);
    int16_t oy = *VIEW(int16_t, child + 0x5Au);
    int16_t oz = *VIEW(int16_t, child + 0x5Cu);

    uint32_t bmat = *VIEW(uint32_t, parent + 0x30u) + ((uint32_t)bone << 5);
    int16_t nx = *VIEW(int16_t, bmat + 0x14u);
    int16_t ny = *VIEW(int16_t, bmat + 0x18u);
    int16_t nz = (int16_t)(*VIEW(int16_t, bmat + 0x1Cu) + z_off);
    *EDIT(int16_t, child + 0x58u) = nx;
    *EDIT(int16_t, child + 0x5Au) = ny;
    *EDIT(int16_t, child + 0x5Cu) = nz;

    *EDIT(int16_t, delta_addr + 0u) = (int16_t)(nx - ox);
    *EDIT(int16_t, delta_addr + 2u) = (int16_t)(ny - oy);
    *EDIT(int16_t, delta_addr + 4u) = (int16_t)(nz - oz);

    *EDIT(int16_t, child + 0x60u) = *VIEW(int16_t, parent + 0x60u);
    *EDIT(int16_t, child + 0x62u) = *VIEW(int16_t, parent + 0x62u);
    *EDIT(int16_t, child + 0x64u) = *VIEW(int16_t, parent + 0x64u);
    *EDIT(int16_t, child + 0x66u) = *VIEW(int16_t, parent + 0x66u);

    uint32_t gt = *VIEW(uint32_t, RACER_GAMETRACKER_PTR);
    uint32_t cam = *VIEW(uint32_t, gt + 0x64u);
    for (uint32_t i = 0; i < 9u; i++) {
        *EDIT(int16_t, RACER_GTE_MAT + i * 2u) = *VIEW(int16_t, cam + 0x10u + i * 2u);
    }
    *EDIT(int16_t, RACER_GTE_VEC + 0u) = *VIEW(int16_t, child + 0x58u);
    *EDIT(int16_t, RACER_GTE_VEC + 2u) = *VIEW(int16_t, child + 0x5Au);
    *EDIT(int16_t, RACER_GTE_VEC + 4u) = *VIEW(int16_t, child + 0x5Cu);
    b5_call0(c, 0x8C05FFC0u);

    gt = *VIEW(uint32_t, RACER_GAMETRACKER_PTR);
    int32_t z_cam = *VIEW(int32_t, RACER_GTE_OUT + 0u) - *VIEW(int32_t, *VIEW(uint32_t, gt + 0x64u) + 0x50u);
    b5_call3(c, 0x8C0BF080u, child, delta_addr, gt);
    b5_call1(c, 0x8C08D1C0u, child);

    ON_STACK(12) {
        *EDIT(uint32_t, IN_FRAME(0)) = a2;
        *EDIT(uint32_t, IN_FRAME(4)) = 0u;
        *EDIT(int32_t, IN_FRAME(8)) = z_cam;
        b5_call4(c, 0x8C065F80u, child, draw_arg, a0, a1);
    }
}

/* 8C0AC880: racer post-draw callback — draws rider, spray, boost flame, exhaust, and skidmarks (void, preserves XMTRX). */
PORT(8c0ac880) {
    ENTER(0x8C0AC880u);
    uint32_t a0 = *VIEW(uint32_t, c->r[15] + 0u);
    FRAME(120);

    uint32_t draw_arg = c->r[4];
    uint32_t inst = c->r[5];
    uint32_t draw_a0 = c->r[6];
    uint32_t draw_a1 = c->r[7];

    int32_t cur_vp = (int32_t)b5_call0(c, 0x8C085400u);
    if (inst == 0) {
        return;
    }

    uint32_t racer = *VIEW(uint32_t, inst + 0x130u);
    uint32_t models = *VIEW(uint32_t, *VIEW(uint32_t, inst + 0x1Cu) + 0x10u);
    uint32_t cur_model = *VIEW(uint32_t, models + ((uint32_t)(int32_t)*VIEW(int16_t, inst + 0xB0u) << 2));
    int32_t num_bones = (int32_t)*VIEW(int16_t, cur_model + 6u);

    uint32_t kdata = *VIEW(uint32_t, inst + 0x24u);
    uint32_t rider_bone = *VIEW(uint32_t, kdata + 8u);
    uint32_t rider_zoff = 0u;
    if (*VIEW(int16_t, inst + 0xB0u) != 0) {
        rider_bone = 0u;
        rider_zoff = *VIEW(uint32_t, kdata + 0x48u);
    }

    ON_STACK(16) {
        *EDIT(uint32_t, IN_FRAME(0)) = draw_a0;
        *EDIT(uint32_t, IN_FRAME(4)) = draw_a1;
        *EDIT(uint32_t, IN_FRAME(8)) = a0;
        *EDIT(uint32_t, IN_FRAME(12)) = rider_zoff;
        b5_call4(c, 0x8C0AC680u, inst, *VIEW(uint32_t, racer + 0x15Cu), rider_bone, draw_arg);
    }

    if (*VIEW(int16_t, inst + 0xB0u) != 0) {
        *EDIT(uint32_t, racer + 0x164u) = 0;
        *EDIT(uint32_t, racer + 0x168u) = 0;
        return;
    }

    uint32_t gt = *VIEW(uint32_t, RACER_GAMETRACKER_PTR);
    if (*VIEW(int16_t, gt + 0x18104u) == 6) {
        SPEND(15);
        return;
    }

    int32_t pad_idx = *VIEW(int32_t, racer + 4u);
    int emit_fx = ((pad_idx >= 0 && pad_idx == cur_vp) || (pad_idx < 0 && cur_vp == 0));

    uint32_t pos_addr = IN_FRAME(0);    /* 8 bytes (s_78) */
    uint32_t vel_addr = IN_FRAME(8);    /* 8 bytes (s_70) */
    uint32_t dir_addr = IN_FRAME(16);   /* 8 bytes (s_68) */

    /* 1. Water spray particles */
    if (emit_fx) {
        uint32_t tface = *VIEW(uint32_t, inst + 0xB4u);
        if (tface != 0 && (*VIEW(int16_t, tface + 6u) & 14) == 6 &&
            *VIEW(int16_t, racer + 0x82u) <= 3) {
            int32_t ex_bone = *VIEW(int32_t, kdata + 0x18u);
            if (ex_bone >= 0 && ex_bone < num_bones) {
                uint32_t bmat = *VIEW(uint32_t, inst + 0x30u) + ((uint32_t)ex_bone << 5);
                *EDIT(int16_t, vel_addr + 0u) = *VIEW(int16_t, bmat + 0x14u);
                *EDIT(int16_t, vel_addr + 2u) = *VIEW(int16_t, bmat + 0x18u);
                *EDIT(int16_t, vel_addr + 4u) = (int16_t)(*VIEW(int16_t, bmat + 0x1Cu) + 8);
                *EDIT(int16_t, pos_addr + 0u) = (int16_t)(*VIEW(int32_t, racer + 0x14u) >> 12);
                *EDIT(int16_t, pos_addr + 2u) = (int16_t)(*VIEW(int32_t, racer + 0x18u) >> 12);
                *EDIT(int16_t, pos_addr + 4u) = (int16_t)(*VIEW(int32_t, racer + 0x1Cu) >> 12);
                *EDIT(int16_t, pos_addr + 6u) = 0;

                if (*VIEW(int32_t, racer + 0x64u) <= 32) {
                    ON_STACK(4) {
                        *EDIT(uint32_t, IN_FRAME(0)) = 0u;
                        b5_call4(c, 0x8C0823E0u, vel_addr, pos_addr, 2u, 6u);
                    }
                } else {
                    int do_spray = 1;
                    gt = *VIEW(uint32_t, RACER_GAMETRACKER_PTR);
                    if (*VIEW(int16_t, gt + 0x18100u) == 1 &&
                        b5_call0(c, 0x8C089640u) != 1u &&
                        (*VIEW(uint32_t, gt + 0x17DC4u) & 2u) == 0) {
                        do_spray = 0;
                    }
                    if (do_spray) {
                        uint32_t m0 = *VIEW(uint32_t, inst + 0x30u);
                        uint32_t m1 = *VIEW(uint32_t, inst + 0x34u);
                        int32_t rx, ry, m30x, m34x, m30y, m34y, m30z, m34z;

                        /* 3/8..5/8 */
                        rx = (int32_t)b5_call0(c, 0x8C084FA0u);
                        m30x = *VIEW(int32_t, m0 + 0x14u); m34x = *VIEW(int32_t, m1 + 0x14u);
                        *EDIT(int16_t, vel_addr + 0u) = (int16_t)((rx - ((rx < 0 ? rx + 31 : rx) & ~31)) + r_div8_trunc(m30x * 3 + m34x * 5) - 16);
                        ry = (int32_t)b5_call0(c, 0x8C084FA0u);
                        m30y = *VIEW(int32_t, m0 + 0x18u); m34y = *VIEW(int32_t, m1 + 0x18u);
                        m30z = *VIEW(int32_t, m0 + 0x1Cu); m34z = *VIEW(int32_t, m1 + 0x1Cu);
                        *EDIT(int16_t, vel_addr + 2u) = (int16_t)((ry - ((ry < 0 ? ry + 31 : ry) & ~31)) + r_div8_trunc(m30y * 3 + m34y * 5) - 16);
                        *EDIT(int16_t, vel_addr + 4u) = (int16_t)r_div8_trunc(m30z * 3 + m34z * 5);
                        b5_call1(c, 0x8C082720u, vel_addr);

                        /* 1/8..7/8 */
                        rx = (int32_t)b5_call0(c, 0x8C084FA0u);
                        m0 = *VIEW(uint32_t, inst + 0x30u); m1 = *VIEW(uint32_t, inst + 0x34u);
                        m30x = *VIEW(int32_t, m0 + 0x14u); m34x = *VIEW(int32_t, m1 + 0x14u);
                        *EDIT(int16_t, vel_addr + 0u) = (int16_t)((rx - ((rx < 0 ? rx + 31 : rx) & ~31)) + r_div8_trunc(m30x + m34x * 7) - 16);
                        ry = (int32_t)b5_call0(c, 0x8C084FA0u);
                        m0 = *VIEW(uint32_t, inst + 0x30u); m1 = *VIEW(uint32_t, inst + 0x34u);
                        m30y = *VIEW(int32_t, m0 + 0x18u); m34y = *VIEW(int32_t, m1 + 0x18u);
                        m30z = *VIEW(int32_t, m0 + 0x1Cu); m34z = *VIEW(int32_t, m1 + 0x1Cu);
                        *EDIT(int16_t, vel_addr + 2u) = (int16_t)((ry - ((ry < 0 ? ry + 31 : ry) & ~31)) + r_div8_trunc(m30y + m34y * 7) - 16);
                        *EDIT(int16_t, vel_addr + 4u) = (int16_t)r_div8_trunc(m30z + m34z * 7);
                        b5_call1(c, 0x8C082720u, vel_addr);

                        if (*VIEW(int32_t, racer + 4u) >= 0) {
                            /* 1/2..1/2 */
                            rx = (int32_t)b5_call0(c, 0x8C084FA0u);
                            m0 = *VIEW(uint32_t, inst + 0x30u); m1 = *VIEW(uint32_t, inst + 0x34u);
                            m30x = *VIEW(int32_t, m0 + 0x14u); m34x = *VIEW(int32_t, m1 + 0x14u);
                            *EDIT(int16_t, vel_addr + 0u) = (int16_t)(r_div2_trunc(m30x + m34x) + (rx - ((rx < 0 ? rx + 31 : rx) & ~31)) - 16);
                            ry = (int32_t)b5_call0(c, 0x8C084FA0u);
                            m0 = *VIEW(uint32_t, inst + 0x30u); m1 = *VIEW(uint32_t, inst + 0x34u);
                            m30y = *VIEW(int32_t, m0 + 0x18u); m34y = *VIEW(int32_t, m1 + 0x18u);
                            m30z = *VIEW(int32_t, m0 + 0x1Cu); m34z = *VIEW(int32_t, m1 + 0x1Cu);
                            *EDIT(int16_t, vel_addr + 2u) = (int16_t)(r_div2_trunc(m30y + m34y) + (ry - ((ry < 0 ? ry + 31 : ry) & ~31)) - 16);
                            *EDIT(int16_t, vel_addr + 4u) = (int16_t)r_div2_trunc(m30z + m34z);
                            b5_call1(c, 0x8C082720u, vel_addr);

                            /* 2/8..6/8 */
                            rx = (int32_t)b5_call0(c, 0x8C084FA0u);
                            m0 = *VIEW(uint32_t, inst + 0x30u); m1 = *VIEW(uint32_t, inst + 0x34u);
                            m30x = *VIEW(int32_t, m0 + 0x14u); m34x = *VIEW(int32_t, m1 + 0x14u);
                            *EDIT(int16_t, vel_addr + 0u) = (int16_t)((rx - ((rx < 0 ? rx + 31 : rx) & ~31)) + r_div8_trunc(m30x * 2 + m34x * 6) - 16);
                            ry = (int32_t)b5_call0(c, 0x8C084FA0u);
                            m0 = *VIEW(uint32_t, inst + 0x30u); m1 = *VIEW(uint32_t, inst + 0x34u);
                            m30y = *VIEW(int32_t, m0 + 0x18u); m34y = *VIEW(int32_t, m1 + 0x18u);
                            m30z = *VIEW(int32_t, m0 + 0x1Cu); m34z = *VIEW(int32_t, m1 + 0x1Cu);
                            *EDIT(int16_t, vel_addr + 2u) = (int16_t)((ry - ((ry < 0 ? ry + 31 : ry) & ~31)) + r_div8_trunc(m30y * 2 + m34y * 6) - 16);
                            *EDIT(int16_t, vel_addr + 4u) = (int16_t)r_div8_trunc(m30z * 2 + m34z * 6);
                            b5_call1(c, 0x8C082720u, vel_addr);
                        }
                    }
                }
            }
        }
    }

    /* 2. Boost flame child instance */
    if (*VIEW(int16_t, racer + 0x80u) == 0 &&
        (*VIEW(int16_t, racer + 0x9Cu) != 0 || *VIEW(int16_t, racer + 0x9Eu) == 0)) {
        uint32_t flame = *VIEW(uint32_t, racer + 0x160u);
        if (flame != 0) {
            b5_call1(c, 0x8C088340u, flame);
            *EDIT(uint32_t, racer + 0x160u) = 0;
        }
    }

    if (*VIEW(int16_t, racer + 0x80u) != 0 ||
        (*VIEW(int16_t, racer + 0x9Cu) == 0 && *VIEW(int16_t, racer + 0x9Eu) != 0)) {
        if (*VIEW(uint32_t, racer + 0x160u) == 0) {
            uint32_t flame = b5_call2(c, 0x8C087E00u, inst, *VIEW(uint32_t, RACER_OBJ_FLAME));
            *EDIT(uint32_t, racer + 0x160u) = flame;
            if (flame != 0) {
                *EDIT(int16_t, flame + 0x68u) = 256;
                *EDIT(int16_t, flame + 0x6Au) = 256;
                *EDIT(int16_t, flame + 0x6Cu) = 256;
                *EDIT(uint32_t, flame + 0x10u) = *VIEW(uint32_t, flame + 0x10u) | 2048u;
                *EDIT(uint32_t, flame + 0x10u) = *VIEW(uint32_t, flame + 0x10u) | 1024u;
            }
            if (*VIEW(uint32_t, racer + 0x160u) == 0) {
                b5_call0(c, B5_GAMEPAD_CLEAR);
            }
        }
        uint32_t flame = *VIEW(uint32_t, racer + 0x160u);
        if (flame != 0) {
            if (*VIEW(uint32_t, RACER_OBJ_FLAME) != *VIEW(uint32_t, flame + 0x1Cu)) {
                b5_call0(c, B5_GAMEPAD_CLEAR);
            }
            ON_STACK(16) {
                *EDIT(uint32_t, IN_FRAME(0)) = draw_a0;
                *EDIT(uint32_t, IN_FRAME(4)) = draw_a1;
                *EDIT(uint32_t, IN_FRAME(8)) = a0;
                *EDIT(uint32_t, IN_FRAME(12)) = 0u;
                b5_call4(c, 0x8C0AC680u, inst, *VIEW(uint32_t, racer + 0x160u),
                         *VIEW(uint32_t, kdata + 0x18u), draw_arg);
            }
            ON_STACK(16) {
                *EDIT(uint32_t, IN_FRAME(0)) = draw_a0;
                *EDIT(uint32_t, IN_FRAME(4)) = draw_a1;
                *EDIT(uint32_t, IN_FRAME(8)) = a0;
                *EDIT(uint32_t, IN_FRAME(12)) = 0u;
                b5_call4(c, 0x8C0AC680u, inst, *VIEW(uint32_t, racer + 0x160u),
                         *VIEW(uint32_t, kdata + 0x1Cu), draw_arg);
            }
            flame = *VIEW(uint32_t, racer + 0x160u);
            int16_t fscale = *VIEW(int16_t, flame + 0x68u);
            if (fscale < (*VIEW(int32_t, racer + 0x68u) << 4)) {
                *EDIT(int16_t, flame + 0x68u) = (int16_t)(fscale + 512);
                *EDIT(int16_t, flame + 0x6Au) = (int16_t)(*VIEW(int16_t, flame + 0x6Au) + 512);
                *EDIT(int16_t, flame + 0x6Cu) = (int16_t)(*VIEW(int16_t, flame + 0x6Cu) + 512);
            }
        }
    }

    /* 3. Exhaust smoke particles */
    if (emit_fx && *VIEW(int32_t, racer_ai_ptr(*VIEW(int32_t, racer))) != 3 &&
        *VIEW(uint32_t, inst + 0x30u) != 0) {
        uint32_t fx0 = 0;
        uint32_t ex_obj = *VIEW(uint32_t, RACER_OBJ_EXHAUST);
        gt = *VIEW(uint32_t, RACER_GAMETRACKER_PTR);
        *EDIT(uint32_t, RACER_EXHAUST_TIME_TBL + (*VIEW(uint32_t, racer) << 2)) =
            *VIEW(uint32_t, gt + 0x17DCCu);

        int32_t spd = *VIEW(int32_t, racer + 0x64u);
        int32_t es = (spd > 8) ? (spd - 4) : 4;
        if (spd <= 9 || *VIEW(int16_t, racer + 0x84u) != 0) {
            *EDIT(int16_t, dir_addr + 0u) = *VIEW(int16_t, racer + 0x4Cu);
            *EDIT(int16_t, dir_addr + 2u) = *VIEW(int16_t, racer + 0x4Eu);
            *EDIT(int16_t, dir_addr + 4u) = *VIEW(int16_t, racer + 0x50u);
        } else {
            *EDIT(int16_t, dir_addr + 0u) = (int16_t)b5_sdiv(c, *VIEW(int32_t, racer + 0x14u), spd);
            *EDIT(int16_t, dir_addr + 2u) = (int16_t)b5_sdiv(c, *VIEW(int32_t, racer + 0x18u), *VIEW(int32_t, racer + 0x64u));
            *EDIT(int16_t, dir_addr + 4u) = (int16_t)b5_sdiv(c, *VIEW(int32_t, racer + 0x1Cu), *VIEW(int32_t, racer + 0x64u));
        }
        if (*VIEW(int16_t, racer + 0x84u) != 0) {
            es = -*VIEW(int32_t, racer + 0x64u);
        }

        uint32_t kind;
        if (*VIEW(int32_t, racer_ai_ptr(*VIEW(int32_t, racer))) == 6) {
            kind = 4u;
        } else {
            int16_t ch = *VIEW(int16_t, racer + 0x9Eu);
            if ((uint16_t)(ch - 36) <= 9u) {
                kind = 3u;
            } else if ((uint16_t)(ch - 16) <= 19u || (uint16_t)(ch - 46) <= 37u) {
                kind = 2u;
            } else {
                kind = 0u;
            }
        }

        int32_t ex_scale = *VIEW(int32_t, RACER_EXHAUST_SCALE_TBL + (kind << 2));
        gt = *VIEW(uint32_t, RACER_GAMETRACKER_PTR);
        int32_t jitter = (int32_t)(*VIEW(uint32_t, gt + 0x17DCCu) & 3u);
        *EDIT(int16_t, vel_addr + 0u) = (int16_t)(jitter + (((int32_t)*VIEW(int16_t, dir_addr + 0u) * es) >> 12) - 1);
        *EDIT(int16_t, vel_addr + 2u) = (int16_t)(jitter + (((int32_t)*VIEW(int16_t, dir_addr + 2u) * es) >> 12) - 1);
        *EDIT(int16_t, vel_addr + 4u) = (int16_t)((((int32_t)*VIEW(int16_t, dir_addr + 4u) * es) >> 12) + 4);

        int allow_ex = 1;
        if (*VIEW(int16_t, racer + 0x80u) != 0 ||
            (*VIEW(int16_t, racer + 0x9Cu) == 0 && *VIEW(int16_t, racer + 0x9Eu) != 0)) {
            if (*VIEW(int16_t, racer + 0x9Cu) == 0) {
                allow_ex = 0;
            }
        }
        if (allow_ex) {
            int32_t b0 = *VIEW(int32_t, kdata + 0x18u);
            if (b0 >= 0 && b0 < num_bones) {
                uint32_t bmat = *VIEW(uint32_t, inst + 0x30u) + ((uint32_t)b0 << 5);
                *EDIT(int16_t, pos_addr + 0u) = *VIEW(int16_t, bmat + 0x14u);
                *EDIT(int16_t, pos_addr + 2u) = *VIEW(int16_t, bmat + 0x18u);
                *EDIT(int16_t, pos_addr + 4u) = *VIEW(int16_t, bmat + 0x1Cu);
                uint32_t fx_pool = *VIEW(uint32_t, RACER_FX_POOL_PTR);
                if (b5_call1(c, 0x8C07E6A0u, fx_pool) != 0) {
                    fx0 = b5_call1(c, 0x8C07E6C0u, fx_pool);
                    if (fx0 != 0) {
                        uint32_t poly = b5_call1(c, 0x8C07E640u, fx_pool);
                        uint32_t m_ex = *VIEW(uint32_t, *VIEW(uint32_t, ex_obj + 0x10u) + (kind << 2));
                        int32_t life_raw = *VIEW(int32_t, RACER_EXHAUST_LIFE_TBL + (kind << 2));
                        int16_t life = (*VIEW(int32_t, racer + 0x64u) > 10)
                                           ? (int16_t)life_raw
                                           : (int16_t)r_div2_trunc(life_raw);
                        ON_STACK(28) {
                            *EDIT(uint32_t, IN_FRAME(0)) = *VIEW(uint32_t, m_ex + 0x14u);
                            *EDIT(uint32_t, IN_FRAME(4)) = *VIEW(uint32_t, m_ex + 0x08u);
                            *EDIT(uint32_t, IN_FRAME(8)) = pos_addr;
                            *EDIT(uint32_t, IN_FRAME(12)) = vel_addr;
                            *EDIT(uint32_t, IN_FRAME(16)) = 0;
                            *EDIT(uint32_t, IN_FRAME(20)) = *VIEW(uint32_t, RACER_FX_POOL_PTR);
                            *EDIT(int32_t, IN_FRAME(24)) = (int32_t)life;
                            b5_call4(c, 0x8C0817E0u, fx0, 0x8C0AD4C0u, poly, inst);
                        }
                        uint32_t sub = *VIEW(uint32_t, fx0 + 0x70u);
                        if (sub != 0) {
                            *EDIT(int32_t, sub + 8u) =
                                r_div4_trunc(*VIEW(int32_t, RACER_EXHAUST_LIFE_TBL + (kind << 2)));
                        }
                        gt = *VIEW(uint32_t, RACER_GAMETRACKER_PTR);
                        uint32_t cam = *VIEW(uint32_t, gt + 0x64u);
                        *EDIT(uint32_t, fx0 + 0x78u) = cam;
                        b5_call4(c, 0x8C07ED00u, *VIEW(uint32_t, fx0 + 0x14u) + 12u, cam, fx0 + 28u, 0u);
                        for (uint32_t off = 0x24u; off <= 0x38u; off += 4u) {
                            *EDIT(int16_t, fx0 + off) =
                                (int16_t)(((int32_t)*VIEW(int16_t, fx0 + off) * ex_scale) >> 12);
                        }
                        *EDIT(uint32_t, fx0 + 0x0Cu) = *VIEW(uint32_t, fx0 + 0x0Cu) | 0x8000u;
                        b5_call2(c, 0x8C0B4F40u, *VIEW(uint32_t, RACER_FX_POOL_PTR) + 0x15010u, fx0);
                    }
                }
            }
        }

        if (fx0 != 0) {
            int32_t b1 = *VIEW(int32_t, kdata + 0x1Cu);
            if (b1 >= 0 && b1 < num_bones) {
                uint32_t fx1 = b5_call1(c, 0x8C07E6C0u, *VIEW(uint32_t, RACER_FX_POOL_PTR));
                if (fx1 != 0) {
                    b5_call3(c, RACER_MOVSTRSI, fx1, fx0, 14u);
                    uint32_t bmat = *VIEW(uint32_t, inst + 0x30u) + ((uint32_t)b1 << 5);
                    *EDIT(int16_t, fx1 + 0x1Cu) = *VIEW(int16_t, bmat + 0x14u);
                    *EDIT(int16_t, fx1 + 0x1Eu) = *VIEW(int16_t, bmat + 0x18u);
                    *EDIT(int16_t, fx1 + 0x20u) = *VIEW(int16_t, bmat + 0x1Cu);
                    b5_call2(c, 0x8C0B4F40u, *VIEW(uint32_t, RACER_FX_POOL_PTR) + 0x15010u, fx1);
                }
            }
            int32_t b2 = *VIEW(int32_t, kdata + 0x14u);
            if (b2 >= 0 && b2 < num_bones) {
                uint32_t fx2 = b5_call1(c, 0x8C07E6C0u, *VIEW(uint32_t, RACER_FX_POOL_PTR));
                if (fx2 != 0) {
                    b5_call3(c, RACER_MOVSTRSI, fx2, fx0, 14u);
                    uint32_t bmat = *VIEW(uint32_t, inst + 0x30u) + ((uint32_t)b2 << 5);
                    *EDIT(int16_t, fx2 + 0x1Cu) = *VIEW(int16_t, bmat + 0x14u);
                    *EDIT(int16_t, fx2 + 0x1Eu) = *VIEW(int16_t, bmat + 0x18u);
                    *EDIT(int16_t, fx2 + 0x20u) = *VIEW(int16_t, bmat + 0x1Cu);
                    b5_call2(c, 0x8C0B4F40u, *VIEW(uint32_t, RACER_FX_POOL_PTR) + 0x15010u, fx2);
                }
            }
        }
    }

    /* 4. Skidmark ribbons */
    if (!emit_fx || *VIEW(int32_t, racer_ai_ptr(*VIEW(int32_t, racer))) == 3 ||
        *VIEW(uint32_t, inst + 0x30u) == 0 || *VIEW(uint32_t, inst + 0x34u) == 0) {
        return;
    }

    uint32_t skid_obj = *VIEW(uint32_t, RACER_OBJ_SKID);
    if (skid_obj == 0 ||
        (*VIEW(uint32_t, racer + 0x164u) == 0 && *VIEW(uint32_t, racer + 0x168u) == 0)) {
        *EDIT(int16_t, racer + 0x16Eu) = 0;
        *EDIT(int16_t, racer + 0x16Cu) = 0;
        return;
    }

    int16_t yaw_vel = (int16_t)(b5_call2(c, 0x8C08E9A0u, *VIEW(uint32_t, racer + 0x18u),
                                         *VIEW(uint32_t, racer + 0x14u)) - 1024);
    if (*VIEW(int16_t, racer + 0x16Eu) == 0) {
        *EDIT(int16_t, racer + 0x16Eu) = yaw_vel;
    }
    int16_t yaw_car = (int16_t)(*VIEW(int16_t, inst + 0x64u) + *VIEW(int16_t, racer + 0x30u));
    if (*VIEW(int16_t, racer + 0x16Cu) == 0) {
        *EDIT(int16_t, racer + 0x16Cu) = yaw_car;
    }

    if (*VIEW(uint32_t, racer + 0x164u) != 0 && *VIEW(uint32_t, kdata + 0x40u) != 0) {
        ON_STACK(16) {
            *EDIT(uint32_t, IN_FRAME(0)) = kdata + 0x28u;
            *EDIT(uint32_t, IN_FRAME(4)) = *VIEW(uint32_t, kdata + 0x40u);
            *EDIT(int32_t, IN_FRAME(8)) = (int32_t)yaw_vel;
            *EDIT(int32_t, IN_FRAME(12)) = (int32_t)yaw_car;
            b5_call4(c, 0x8C0AC2A0u, racer, inst, skid_obj, kdata + 0x20u);
        }
        *EDIT(uint32_t, racer + 0x164u) = 0;
    }

    if (*VIEW(uint32_t, racer + 0x168u) != 0 && *VIEW(uint32_t, kdata + 0x44u) != 0) {
        ON_STACK(16) {
            *EDIT(uint32_t, IN_FRAME(0)) = kdata + 0x38u;
            *EDIT(uint32_t, IN_FRAME(4)) = *VIEW(uint32_t, kdata + 0x44u);
            *EDIT(int32_t, IN_FRAME(8)) = (int32_t)yaw_vel;
            *EDIT(int32_t, IN_FRAME(12)) = (int32_t)yaw_car;
            b5_call4(c, 0x8C0AC2A0u, racer, inst, skid_obj, kdata + 0x30u);
        }
        *EDIT(uint32_t, racer + 0x168u) = 0;
    }

    *EDIT(int16_t, racer + 0x16Eu) = (int16_t)(yaw_vel + 0x2000);
    *EDIT(int16_t, racer + 0x16Cu) = (int16_t)(yaw_car + 0x2000);
}

/* ============================================================================================== */
/* Racer Particle FX Callbacks, Init, & Table Accessors (0x8C0AD4C0 .. 0x8C0ADD00)                */
/* ============================================================================================== */

/* 8C0AD4C0: exhaust smoke particle FX per-frame update callback (void). */
PORT(8c0ad4c0) {
    ENTER(0x8C0AD4C0u);
    FRAME(16);
    uint32_t fx = c->r[4];
    uint32_t pool = c->r[5];

    int16_t life = *VIEW(int16_t, fx + 0x22u);
    if (life > 0) {
        life = (int16_t)(life - 1);
        *EDIT(int16_t, fx + 0x22u) = life;
    }
    if (*VIEW(int16_t, fx + 0x22u) == 0) {
        b5_call2(c, 0x8C07E5E0u, fx, pool);
        return;
    }

    *EDIT(int16_t, fx + 0x1Cu) = (int16_t)(*VIEW(int16_t, fx + 0x1Cu) + *VIEW(int16_t, fx + 0x4Cu));
    *EDIT(int16_t, fx + 0x1Eu) = (int16_t)(*VIEW(int16_t, fx + 0x1Eu) + *VIEW(int16_t, fx + 0x4Eu));
    *EDIT(int16_t, fx + 0x20u) = (int16_t)(*VIEW(int16_t, fx + 0x20u) + *VIEW(int16_t, fx + 0x50u));

    uint32_t desc = *VIEW(uint32_t, fx + 0x14u);
    uint32_t flags = *VIEW(uint32_t, desc + 8u);
    if ((flags & 2u) == 0) {
        *EDIT(uint32_t, desc + 8u) = flags | 2u;
        b5_call4(c, 0x8C07ED00u, desc + 12u, *VIEW(uint32_t, fx + 0x78u), fx + 28u, 0u);
    }

    for (uint32_t off = 0x24u; off <= 0x38u; off += 4u) {
        int16_t v = *VIEW(int16_t, fx + off);
        *EDIT(int16_t, fx + off) = (int16_t)(((int32_t)v * 0x118C) >> 12);
    }
}

/* 8C0AD5C0: spawn left/right wheel splash particles when landing on water/mud. */
PORT(8c0ad5c0) {
    ENTER(0x8C0AD5C0u);
    FRAME(76);
    uint32_t racer = c->r[4];
    uint32_t inst = c->r[5];
    uint32_t left_cnt = c->r[6];
    uint32_t right_cnt = c->r[7];

    uint32_t vel_addr = IN_FRAME(0);
    uint32_t pos_addr = IN_FRAME(8);
    *EDIT(int16_t, vel_addr + 0u) = (int16_t)(*VIEW(int32_t, racer + 0x14u) >> 12);
    *EDIT(int16_t, vel_addr + 2u) = (int16_t)(*VIEW(int32_t, racer + 0x18u) >> 12);
    *EDIT(int16_t, vel_addr + 4u) = 4;

    if (left_cnt != 0) {
        int32_t r0 = (int32_t)b5_call0(c, 0x8C084FA0u);
        *EDIT(int16_t, pos_addr + 0u) = (int16_t)(
            (((int32_t)*VIEW(int16_t, racer + 0x54u) * -64) >> 12) +
            *VIEW(int16_t, inst + 0x58u) +
            (((r0 % 96 - 48) * (int32_t)*VIEW(int16_t, racer + 0x4Cu)) >> 12));
        int32_t r1 = (int32_t)b5_call0(c, 0x8C084FA0u);
        *EDIT(int16_t, pos_addr + 2u) = (int16_t)(
            (((int32_t)*VIEW(int16_t, racer + 0x56u) * -64) >> 12) +
            *VIEW(int16_t, inst + 0x5Au) +
            (((r1 % 96 - 48) * (int32_t)*VIEW(int16_t, racer + 0x4Eu)) >> 12));
        int32_t r2 = (int32_t)b5_call0(c, 0x8C084FA0u);
        *EDIT(int16_t, pos_addr + 4u) = (int16_t)(
            (((int32_t)*VIEW(int16_t, racer + 0x58u) * -64) >> 12) +
            *VIEW(int16_t, inst + 0x5Cu) +
            (((r2 % 96 - 48) * (int32_t)*VIEW(int16_t, racer + 0x50u)) >> 12));
        ON_STACK(4) {
            *EDIT(uint32_t, IN_FRAME(0)) = 0;
            b5_call4(c, 0x8C0823E0u, pos_addr, vel_addr, left_cnt, 15u);
        }
    }

    if (right_cnt != 0) {
        int32_t r0 = (int32_t)b5_call0(c, 0x8C084FA0u);
        *EDIT(int16_t, pos_addr + 0u) = (int16_t)(
            (((int32_t)*VIEW(int16_t, racer + 0x54u) << 6) >> 12) +
            *VIEW(int16_t, inst + 0x58u) +
            (((r0 % 96 - 48) * (int32_t)*VIEW(int16_t, racer + 0x4Cu)) >> 12));
        int32_t r1 = (int32_t)b5_call0(c, 0x8C084FA0u);
        *EDIT(int16_t, pos_addr + 2u) = (int16_t)(
            (((int32_t)*VIEW(int16_t, racer + 0x56u) << 6) >> 12) +
            *VIEW(int16_t, inst + 0x5Au) +
            (((r1 % 96 - 48) * (int32_t)*VIEW(int16_t, racer + 0x4Eu)) >> 12));
        int32_t r2 = (int32_t)b5_call0(c, 0x8C084FA0u);
        *EDIT(int16_t, pos_addr + 4u) = (int16_t)(
            (((int32_t)*VIEW(int16_t, racer + 0x58u) << 6) >> 12) +
            *VIEW(int16_t, inst + 0x5Cu) +
            (((r2 % 96 - 48) * (int32_t)*VIEW(int16_t, racer + 0x50u)) >> 12));
        ON_STACK(4) {
            *EDIT(uint32_t, IN_FRAME(0)) = 0;
            b5_call4(c, 0x8C0823E0u, pos_addr, vel_addr, right_cnt, 15u);
        }
    }
}

/* 8C0AD800: skidmark ribbon FX per-frame fade callback (void). */
PORT(8c0ad800) {
    ENTER(0x8C0AD800u);
    FRAME(8);
    uint32_t fx = c->r[4];
    uint32_t pool = c->r[5];

    int16_t life = *VIEW(int16_t, fx + 0x22u);
    if (life > 0) {
        life = (int16_t)(life - 1);
        *EDIT(int16_t, fx + 0x22u) = life;
    }
    if (*VIEW(int16_t, fx + 0x22u) == 0) {
        b5_call2(c, 0x8C07E5E0u, fx, pool);
        return;
    }

    uint32_t desc = *VIEW(uint32_t, fx + 0x14u);
    uint32_t flags = *VIEW(uint32_t, desc + 8u);
    if ((flags & 2u) == 0) {
        *EDIT(uint32_t, desc + 8u) = flags | 2u;
    }

    int32_t fade = r_div4_trunc((4 - (int32_t)*VIEW(int16_t, fx + 0x22u)) << 7);
    uint32_t ch = (uint32_t)(111 - fade);
    uint32_t rgb = ch | (ch << 8) | (ch << 16);
    *EDIT(uint32_t, fx + 0x18u) = (*VIEW(uint32_t, fx + 0x18u) & 0xFE000000u) | rgb;
}

/* 8C0AD8A0: initialize a racer struct, vehicle instance, rider instance, AI, and camera. */
PORT(8c0ad8a0) {
    ENTER(0x8C0AD8A0u);
    FRAME(32);
    uint32_t racer = c->r[4];
    uint32_t inst = c->r[5];
    uint32_t slot = c->r[6];

    if (racer == 0) {
        b5_call0(c, B5_GAMEPAD_CLEAR);
    }
    if (inst == 0) {
        b5_call0(c, B5_GAMEPAD_CLEAR);
    }

    b5_memset(c, racer, 0u, 432u);
    *EDIT(uint32_t, racer + 8u) = inst;
    *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) | 0x00020000u;
    *EDIT(uint32_t, RACER_DYN_FLAG) = 0;

    uint32_t obj = *VIEW(uint32_t, inst + 0x1Cu);
    uint32_t kart_data = *VIEW(uint32_t, obj + 0x20u);
    *EDIT(uint32_t, inst + 0x24u) = kart_data;
    b5_call2(c, 0x8C0ADBE0u, racer, kart_data);

    obj = *VIEW(uint32_t, inst + 0x1Cu);
    *EDIT(uint32_t, inst + 0x10u) = ((*VIEW(uint32_t, inst + 0x10u) | 1024u) & ~256u) | 128u;
    *EDIT(uint32_t, obj + 4u) = *VIEW(uint32_t, obj + 4u) | 16u;
    *EDIT(uint32_t, inst + 0x20u) = 0;
    *EDIT(uint32_t, inst + 0x30u) = 0;
    *EDIT(int16_t, inst + 0x62u) = 0;
    *EDIT(int16_t, inst + 0x60u) = 0;
    *EDIT(int16_t, inst + 0x8Eu) = 0;
    *EDIT(uint32_t, inst + 0xFCu) = 0x8C0AC880u;
    *EDIT(uint32_t, inst + 0xA4u) = racer + 44u;
    *EDIT(int16_t, racer + 0x32u) = 0;
    *EDIT(int16_t, racer + 0x3Au) = *VIEW(int16_t, kart_data + 0x0Cu);
    *EDIT(int16_t, racer + 0x42u) = *VIEW(int16_t, kart_data + 0x10u);
    *EDIT(int16_t, racer + 0x4Au) = -1;

    b5_call2(c, 0x8C0ADC40u, racer, slot);
    uint32_t rider_obj = b5_call1(c, 0x8C089900u, slot);
    uint32_t rider = b5_call2(c, 0x8C087E00u, inst, rider_obj);
    *EDIT(uint32_t, racer + 0x15Cu) = rider;
    if (rider != 0) {
        *EDIT(uint32_t, rider + 0x10u) = *VIEW(uint32_t, rider + 0x10u) | 1024u;
        *EDIT(uint32_t, rider + 0x10u) = *VIEW(uint32_t, rider + 0x10u) | 2048u;
        *EDIT(int8_t, rider + 0xDBu) = *VIEW(int8_t, inst + 0xDBu);
        uint32_t rrot = rider + 288u;
        uint32_t rdata = *VIEW(uint32_t, rider + 0x24u);
        *EDIT(uint32_t, rider + 0xA4u) = rrot;
        *EDIT(int16_t, rrot + 6u) = 0;
        *EDIT(int16_t, rrot + 14u) = -1;
        int16_t anim = 0;
        uint32_t rinst = *VIEW(uint32_t, racer + 8u);
        if (rdata != 0 && *VIEW(int16_t, *VIEW(uint32_t, rinst + 0x1Cu) + 0x0Eu) > 1) {
            anim = (*VIEW(uint32_t, rdata + 0x0Cu) != 0) ? 1 : 0;
        }
        *EDIT(int16_t, inst + 0x6Eu) = anim;
        *EDIT(int16_t, inst + 0x5Eu) = 0;
    }
    if (*VIEW(uint32_t, racer + 0x15Cu) == 0) {
        b5_call0(c, B5_GAMEPAD_CLEAR);
    }

    b5_call2(c, 0x8C0A0160u, racer, inst);
    b5_call2(c, 0x8C0A5D40u, *VIEW(uint32_t, racer + 4u), racer);
    *EDIT(uint32_t, racer + 0xE0u) = 0;
    *EDIT(uint32_t, racer + 0xE4u) = 0;
    b5_call1(c, 0x8C0A9D00u, racer);
    *EDIT(uint32_t, racer + 0x14u) = 0;
    *EDIT(uint32_t, racer + 0x18u) = 0;
    *EDIT(uint32_t, racer + 0x1Cu) = 0;
    *EDIT(uint32_t, racer + 0x20u) = 0;
    *EDIT(uint32_t, racer + 0x24u) = 0;
    *EDIT(uint32_t, racer + 0x28u) = 0;

    uint32_t gt = *VIEW(uint32_t, RACER_GAMETRACKER_PTR);
    *EDIT(uint32_t, racer + 0xE8u) = *VIEW(uint32_t, gt + 0x17DCCu);
    *EDIT(int32_t, racer + 0xECu) = 0x7FFFFFFF;
    *EDIT(uint32_t, racer + 0x100u) = b5_call1(c, 0x8C06E9E0u, inst);
    *EDIT(uint32_t, racer + 0x68u) = *VIEW(uint32_t, racer + 0xA8u);
    *EDIT(int32_t, racer + 0x6Cu) = -1;
    *EDIT(int32_t, racer + 0x11Cu) = 9999;

    int32_t pad_idx = *VIEW(int32_t, racer + 4u);
    if (pad_idx >= 0) {
        *EDIT(uint32_t, inst + 0x18u) = *VIEW(uint32_t, inst + 0x18u) | 0x00080000u;
        uint32_t r2 = *VIEW(uint32_t, racer + 0x15Cu);
        if (r2 != 0) {
            *EDIT(uint32_t, r2 + 0x18u) = *VIEW(uint32_t, r2 + 0x18u) | 0x00080000u;
        }
        uint32_t f = *VIEW(uint32_t, inst + 0x18u) | 0x00002000u;
        *EDIT(uint32_t, inst + 0x18u) = f | (0x00004000u << (uint32_t)(pad_idx & 31));
    }
}

/* 8C0ADB00: clear the 8-slot racer table and leader list, and reset AI globals. */
PORT(8c0adb00) {
    ENTER(0x8C0ADB00u);
    FRAME(8);
    for (uint32_t i = 0; i < 8u; i++) {
        *EDIT(uint32_t, RACER_TABLE_BASE + i * 4u) = 0;
    }
    *EDIT(uint32_t, RACER_LEADER_PTR) = 0;
    b5_call0(c, 0x8C09FE60u);
}

/* 8C0ADB60: find the racer owning a given vehicle Instance pointer. */
PORT(8c0adb60) {
    ENTER(0x8C0ADB60u);
    uint32_t inst = c->r[4];
    int32_t i = 0;
    for (;;) {
        uint32_t r = *VIEW(uint32_t, RACER_TABLE_BASE + (uint32_t)(i * 4));
        if (r != 0 && *VIEW(uint32_t, r + 8u) == inst) {
            c->r[0] = r;
            return;
        }
        i++;
        if (i > 7) {
            break;
        }
        SPEND(14);
    }
    c->r[0] = 0;
}

/* 8C0ADBA0: compute fixed-point 3D vector length (scaled by 64). */
PORT(8c0adba0) {
    ENTER(0x8C0ADBA0u);
    FRAME(12);
    int32_t x = (int32_t)c->r[4] >> 12;
    int32_t y = (int32_t)c->r[5] >> 12;
    int32_t z = (int32_t)c->r[6] >> 12;
    int32_t sq = (int32_t)b5_call1(c, 0x8C08EDE0u, (uint32_t)(x * x + y * y + z * z));
    c->r[0] = (uint32_t)(sq * 64);
}

/* 8C0ADBE0: apply vehicle base stats from kart_data to a racer struct. */
PORT(8c0adbe0) {
    ENTER(0x8C0ADBE0u);
    FRAME(16);
    uint32_t racer = c->r[4];
    uint32_t stats = c->r[5];
    if (racer == 0 || stats == 0) {
        b5_call0(c, B5_GAMEPAD_CLEAR);
    }
    *EDIT(int32_t, racer + 0xA8u) = 125;
    *EDIT(int32_t, racer + 0xA4u) = 256;
    *EDIT(uint32_t, racer + 0xACu) = *VIEW(uint32_t, stats + 0u);
    *EDIT(uint32_t, racer + 0xB0u) = *VIEW(uint32_t, stats + 4u);
}

/* 8C0ADC40: register a racer in slot 0..7 and assign controller port / character tint. */
PORT(8c0adc40) {
    ENTER(0x8C0ADC40u);
    FRAME(16);
    uint32_t racer = c->r[4];
    uint32_t slot = c->r[5];
    if (racer == 0) {
        b5_call0(c, B5_GAMEPAD_CLEAR);
    }
    *EDIT(uint32_t, RACER_TABLE_BASE + (slot << 2)) = racer;
    b5_call0(c, 0x8C0896A0u);
    *EDIT(uint32_t, racer + 0x04u) = b5_call1(c, 0x8C0896C0u, slot);
    *EDIT(int32_t, racer + 0x10u) = -1;
    *EDIT(int32_t, racer + 0x0Cu) = -1;
    *EDIT(uint32_t, racer + 0x00u) = slot;
    uint8_t tint = (uint8_t)b5_call1(c, 0x8C0899A0u, slot);
    *EDIT(uint8_t, *VIEW(uint32_t, racer + 8u) + 0xDBu) = tint;
}

/* 8C0ADCC0: return the racer pointer for slot 0..7, or NULL if out of range. */
PORT(8c0adcc0) {
    ENTER(0x8C0ADCC0u);
    uint32_t slot = c->r[4];
    c->r[0] = (slot > 7u) ? 0u : *VIEW(uint32_t, RACER_TABLE_BASE + (slot << 2));
}

/* 8C0ADD00: return the address of the 8-entry racer pointer table. */
PORT(8c0add00) {
    ENTER(0x8C0ADD00u);
    c->r[0] = RACER_TABLE_BASE;
}
