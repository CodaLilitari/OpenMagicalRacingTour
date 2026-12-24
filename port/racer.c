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
#define RACER_BTN_ACCEL         0x8C13E77Cu
#define RACER_LEADER_PTR        0x8C1982E8u
#define RACER_DYN_FLAG          0x8C1D0660u

static inline uint32_t carcam_ptr(uint32_t idx) {
    return CARCAM_STATE_BASE + idx * CARCAM_STATE_STRIDE;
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

static inline int32_t r_div4096_trunc(int32_t v) {
    return (v + (v < 0 ? 4095 : 0)) >> 12;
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
    int32_t max_spd = *VIEW(int32_t, c->r[15] + 4u);
    int32_t blend = *VIEW(int32_t, c->r[15] + 8u);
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
