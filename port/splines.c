/* OpenMagicalRacingTour's port: cubic Hermite and quaternion spline evaluation (0x8C09CBE0..0x8C09FE60).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "mrt_port.h"

#define G2QUAT_SLERP_FN         0x8C07CDE0u
#define G2QUAT_TO_EULER_FN      0x8C07CA40u
#define GAMEPAD_CLEAR_FN        0x8C085B40u
#define MATH3D_SQRT_FN          0x8C08EDE0u
#define MATH3D_SQRT_SHIFT_FN    0x8C08EEA0u
#define MATH3D_LEN_VEC_FN       0x8C090220u
#define BBOX_VISIBLE_FN         0x8C0703E0u
#define AI_CALC_SPLINE_LEN_FN   0x8C0A5440u
#define AI_LINK_ALT_SPLINES_FN  0x8C0A5600u
#define AI_SETUP_INTRO_FN       0x8C0A7EC0u
#define AI_INIT_RACING_FN       0x8C0A3C00u
#define IS_DEMO_OR_MODE_FN      0x8C08CDE0u
#define GET_NUM_PLAYERS_FN      0x8C089640u
#define GET_GAMEDATA_FN         0x8C0889E0u
#define MEMSET_FN               0x8C0E4870u
#define MEMCPY_FN               0x8C0E47B0u

#define SPLINE_NEXT_OUT_ADDR    0x8C196A80u
#define SPLINE_PREV_OUT_ADDR    0x8C196A88u
#define SPLINE_CLOSEST_OUT_ADDR 0x8C196AA8u
#define AI_SPLINES_BASE_ADDR    0x8C196AE4u
#define AI_SPLINE_COUNT_ADDR    0x8C13E5FCu
#define AI_SPLINE_FLAG_ADDR     0x8C13E6C0u
#define AI_SPLINE_DATA_ADDR     0x8C13E630u

static uint32_t gt_ptr(kr_ctx *c) {
    (void)c;
    return *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
}

/* 0x8C09CBE0: SPLINE_EvalCubicHermite(out, t_q15, key0, key1) */
PORT(8c09cbe0) {
    ENTER(0x8c09cbe0u);
    uint32_t out = c->r[4];
    int32_t t = (int32_t)c->r[5];
    uint32_t k0 = c->r[6];
    uint32_t k1 = c->r[7];
    if (t == 0) {
        *EDIT(int16_t, out + 0u) = *VIEW(int16_t, k0 + 2u);
        *EDIT(int16_t, out + 2u) = *VIEW(int16_t, k0 + 4u);
        *EDIT(int16_t, out + 4u) = *VIEW(int16_t, k0 + 6u);
        return;
    }
    int32_t t2 = (t * t) >> 15;
    int32_t t3 = (t2 * t) >> 15;
    int32_t h00 = (t3 + t3) - (t2 + t2 + t2) + 0x8000;
    int32_t h01 = (t2 + t2) - (t3 + t3) + t2;
    int32_t h10 = (t3 - (t2 + t2)) + t;
    int32_t h11 = t3 - t2;

    int32_t x = ((int32_t)*VIEW(int16_t, k0 + 2u) * h00 +
                 (int32_t)*VIEW(int16_t, k1 + 2u) * h01 +
                 *VIEW(int32_t, k0 + 0x08u) * h10 +
                 *VIEW(int32_t, k1 + 0x14u) * h11) >> 15;
    int32_t y = ((int32_t)*VIEW(int16_t, k0 + 4u) * h00 +
                 (int32_t)*VIEW(int16_t, k1 + 4u) * h01 +
                 *VIEW(int32_t, k0 + 0x0Cu) * h10 +
                 *VIEW(int32_t, k1 + 0x18u) * h11) >> 15;
    int32_t z = ((int32_t)*VIEW(int16_t, k0 + 6u) * h00 +
                 (int32_t)*VIEW(int16_t, k1 + 6u) * h01 +
                 *VIEW(int32_t, k0 + 0x10u) * h10 +
                 *VIEW(int32_t, k1 + 0x1Cu) * h11) >> 15;
    *EDIT(int16_t, out + 0u) = (int16_t)x;
    *EDIT(int16_t, out + 2u) = (int16_t)y;
    *EDIT(int16_t, out + 4u) = (int16_t)z;
}

/* 0x8C09CD00: sum keyframe counts across first min(numkeys, max_keys) keys */
PORT(8c09cd00) {
    ENTER(0x8c09cd00u);
    uint32_t spline = c->r[4];
    int16_t limit = (int16_t)c->r[5];
    int16_t total = 0;
    if (spline != 0u) {
        int32_t num = *VIEW(int16_t, spline + 4u);
        int is_quat = (*VIEW(int8_t, spline + 6u) == 1);
        uint32_t stride = is_quat ? 10u : 40u;
        uint32_t key = *VIEW(uint32_t, spline);
        int16_t i = 0;
        while (num > i && limit > i) {
            if (i > 0) SPEND(24);
            total = (int16_t)(total + *VIEW(int16_t, key));
            key += stride;
            i++;
        }
    }
    c->r[0] = (uint32_t)(int32_t)total;
}

/* 0x8C09CD80: convert spline cursor frac between frame-count units (r6==0) and Q15 fraction (r6!=0) */
PORT(8c09cd80) {
    ENTER(0x8c09cd80u);
    uint32_t spline = c->r[4];
    uint32_t pos = c->r[5];
    uint32_t to_frac = c->r[6];
    if (spline == 0u) CALL(GAMEPAD_CLEAR_FN);
    if (pos == 0u) CALL(GAMEPAD_CLEAR_FN);
    int16_t raw = *VIEW(int16_t, pos + 2u);
    uint32_t is_frac = (uint32_t)(raw & 1);
    uint32_t want_frac = (to_frac != 0u) ? 1u : 0u;
    if (is_frac != want_frac) {
        if ((raw & ~1) != 0) {
            uint32_t stride = (*VIEW(int8_t, spline + 6u) == 1) ? 10u : 40u;
            int32_t key_idx = *VIEW(int16_t, pos);
            uint32_t key_ptr = *VIEW(uint32_t, spline) + (uint32_t)(key_idx * (int32_t)stride);
            int32_t count = *VIEW(int16_t, key_ptr);
            uint32_t val = (uint32_t)(uint16_t)raw >> 1;
            if (to_frac != 0u) {
                if (count != 0) {
                    uint32_t q = mrt_udiv(c, val << 15, (uint32_t)count);
                    *EDIT(int16_t, pos + 2u) = (int16_t)((raw & 1) | (int32_t)(q << 1));
                }
            } else {
                uint32_t f = (val * (uint32_t)count) >> 15;
                *EDIT(int16_t, pos + 2u) = (int16_t)((raw & 1) | (int32_t)(f << 1));
            }
        }
        int16_t cur = *VIEW(int16_t, pos + 2u);
        *EDIT(int16_t, pos + 2u) = to_frac ? (int16_t)(cur | 1) : (int16_t)(cur & ~1);
    }
}

/* 0x8C09D180: seek spline cursor to absolute frame index u16(r6) */
PORT(8c09d180) {
    ENTER(0x8c09d180u);
    uint32_t spline = c->r[4];
    uint32_t pos = c->r[5];
    uint32_t target = (uint32_t)(uint16_t)c->r[6];
    *EDIT(int16_t, pos) = 0;
    *EDIT(int16_t, pos + 2u) = (int16_t)(*VIEW(int16_t, pos + 2u) & 1);
    if (spline == 0u || pos == 0u) return;

    int is_quat = (*VIEW(int8_t, spline + 6u) == 1);
    uint32_t stride = is_quat ? 10u : 40u;
    uint32_t base = *VIEW(uint32_t, spline);
    uint32_t key = base;
    uint32_t accum = 0u;
    int16_t numkeys = *VIEW(int16_t, spline + 4u);

    int first = 1;
    while (accum < target) {
        if (!first) SPEND(74);
        first = 0;
        int16_t idx = *VIEW(int16_t, pos);
        if (idx >= numkeys) break;
        int16_t rem = (int16_t)(target - accum);
        int16_t kcount = *VIEW(int16_t, key);
        if (rem < kcount) {
            int16_t cur = *VIEW(int16_t, pos + 2u);
            *EDIT(int16_t, pos + 2u) = (int16_t)((cur & 1) | (rem << 1));
            break;
        }
        int32_t next_idx = (int32_t)idx + 1;
        int32_t q = mrt_sdiv(c, next_idx, (int32_t)numkeys);
        int16_t wrapped = (int16_t)(next_idx - q * (int32_t)numkeys);
        *EDIT(int16_t, pos) = wrapped;
        accum = (uint32_t)(uint16_t)((int32_t)kcount + (int32_t)accum);
        key = (wrapped == 0) ? base : (key + stride);
    }
    if (*VIEW(int16_t, pos) >= *VIEW(int16_t, spline + 4u)) {
        CALL(GAMEPAD_CLEAR_FN);
    }
    *EDIT(int16_t, pos + 2u) = (int16_t)(*VIEW(int16_t, pos + 2u) & ~1);
}

/* 0x8C09D2E0: test whether spline cursor is at start (-1), end (+1), or middle (0) */
PORT(8c09d2e0) {
    ENTER(0x8c09d2e0u);
    uint32_t spline = c->r[4];
    uint32_t pos = c->r[5];
    int16_t idx = *VIEW(int16_t, pos);
    int16_t raw = *VIEW(int16_t, pos + 2u);
    if ((raw & ~1) == 0 && idx == 0) {
        c->r[0] = (uint32_t)-1;
        return;
    }
    if (((uint32_t)(uint16_t)raw >> 1) == (uint32_t)(*VIEW(int16_t, spline + 4u) - 1) && idx == 0) {
        c->r[0] = 1u;
        return;
    }
    c->r[0] = 0u;
}

/* 0x8C09D340: check start/end status across 3-channel multi-spline (pos, rot, scale) */
PORT(8c09d340) {
    ENTER(0x8c09d340u);
    uint32_t cursors = c->r[4];
    uint32_t multi = c->r[5];
    uint32_t res = 0u;
    for (uint32_t i = 0; i < 3u; i++) {
        uint32_t sp = *VIEW(uint32_t, multi + (i << 2));
        if (sp != 0u && (i == 0u || res == 0u)) {
            c->r[4] = sp;
            c->r[5] = cursors + (i << 2);
            CALL(0x8c09d2e0u);
            res = c->r[0];
        }
    }
    c->r[0] = res;
}

/* 0x8C09D400 / 0x8C09D440: reset spline cursor to first key and return &keys[0].point */
static uint32_t spline_reset_first(kr_ctx *c, uint32_t spline, uint32_t pos) {
    (void)c;
    if (spline == 0u) return 0u;
    *EDIT(int16_t, pos + 2u) = (int16_t)(*VIEW(int16_t, pos + 2u) & 1);
    *EDIT(int16_t, pos) = 0;
    *EDIT(int16_t, pos + 2u) = (int16_t)(*VIEW(int16_t, pos + 2u) & ~1);
    return *VIEW(uint32_t, spline) + 2u;
}
PORT(8c09d400) { ENTER(0x8c09d400u); c->r[0] = spline_reset_first(c, c->r[4], c->r[5]); }
PORT(8c09d440) { ENTER(0x8c09d440u); c->r[0] = spline_reset_first(c, c->r[4], c->r[5]); }

/* 0x8C09D540: advance spline by 1 frame and evaluate into 0x8C196A80 */
PORT(8c09d540) {
    ENTER(0x8c09d540u);
    uint32_t spline = c->r[4], pos = c->r[5];
    c->r[4] = spline; c->r[5] = pos;
    CALL(0x8c09f200u);
    if (c->r[0] != 0u) {
        c->r[4] = spline; c->r[5] = pos; c->r[6] = SPLINE_NEXT_OUT_ADDR;
        CALL(0x8c09ee60u);
        if (c->r[0] != 0u) {
            c->r[0] = SPLINE_NEXT_OUT_ADDR;
            return;
        }
    }
    c->r[0] = 0u;
}

/* 0x8C09D5A0: step spline back by 1 frame and evaluate into 0x8C196A88 */
PORT(8c09d5a0) {
    ENTER(0x8c09d5a0u);
    uint32_t spline = c->r[4], pos = c->r[5];
    c->r[4] = spline; c->r[5] = pos;
    CALL(0x8c09f320u);
    if (c->r[0] != 0u) {
        c->r[4] = spline; c->r[5] = pos; c->r[6] = SPLINE_PREV_OUT_ADDR;
        CALL(0x8c09ee60u);
        if (c->r[0] != 0u) {
            c->r[0] = SPLINE_PREV_OUT_ADDR;
            return;
        }
    }
    c->r[0] = 0u;
}

/* 0x8C09DC20: squared 3D distance between int16 vectors r4 and r6 */
PORT(8c09dc20) {
    ENTER(0x8c09dc20u);
    uint32_t a = c->r[4], b = c->r[6];
    int16_t dx = (int16_t)(*VIEW(int16_t, b + 0u) - *VIEW(int16_t, a + 0u));
    int16_t dy = (int16_t)(*VIEW(int16_t, b + 2u) - *VIEW(int16_t, a + 2u));
    int16_t dz = (int16_t)(*VIEW(int16_t, b + 4u) - *VIEW(int16_t, a + 4u));
    c->r[0] = (uint32_t)((int32_t)dx * dx + (int32_t)dy * dy + (int32_t)dz * dz);
}

/* 0x8C09DE40: compute normalized 4.12 tangent vector along spline at cursor */
PORT(8c09de40) {
    ENTER(0x8c09de40u);
    uint32_t out = c->r[4], spline = c->r[5], pos = c->r[6];
    if (pos == 0u || spline == 0u || out == 0u) return;

    FRAME(16);
    uint32_t tmp_pos = c->r[15];
    uint32_t tmp_pt = c->r[15] + 4u;
    *EDIT(int16_t, tmp_pos + 0u) = *VIEW(int16_t, pos + 0u);
    *EDIT(int16_t, tmp_pos + 2u) = *VIEW(int16_t, pos + 2u);
    c->r[4] = spline; c->r[5] = tmp_pos; c->r[6] = 0u;
    CALL(0x8c09cd80u);

    int16_t p0x, p0y, p0z, p1x, p1y, p1z;
    int16_t cur_idx = *VIEW(int16_t, tmp_pos + 0u);
    int16_t cur_raw = *VIEW(int16_t, tmp_pos + 2u);
    int16_t numkeys = *VIEW(int16_t, spline + 4u);
    if (cur_idx == 0 && (cur_raw & ~1) == 0) {
        uint32_t k0 = *VIEW(uint32_t, spline);
        p0x = *VIEW(int16_t, k0 + 2u);
        p0y = *VIEW(int16_t, k0 + 4u);
        p0z = *VIEW(int16_t, k0 + 6u);
        c->r[4] = spline; c->r[5] = tmp_pos;
        CALL(0x8c09d540u);
        uint32_t nxt = c->r[0];
        p1x = *VIEW(int16_t, nxt + 0u);
        p1y = *VIEW(int16_t, nxt + 2u);
        p1z = *VIEW(int16_t, nxt + 4u);
    } else if (cur_idx == numkeys - 1) {
        uint32_t last = *VIEW(uint32_t, spline) + (uint32_t)((int32_t)numkeys * 40);
        p1x = *VIEW(int16_t, last - 38u);
        p1y = *VIEW(int16_t, last - 36u);
        p1z = *VIEW(int16_t, last - 34u);
        c->r[4] = spline; c->r[5] = tmp_pos;
        CALL(0x8c09d5a0u);
        uint32_t prv = c->r[0];
        p0x = *VIEW(int16_t, prv + 0u);
        p0y = *VIEW(int16_t, prv + 2u);
        p0z = *VIEW(int16_t, prv + 4u);
    } else {
        c->r[4] = spline; c->r[5] = tmp_pos; c->r[6] = tmp_pt;
        CALL(0x8c09ee60u);
        p0x = *VIEW(int16_t, tmp_pt + 0u);
        p0y = *VIEW(int16_t, tmp_pt + 2u);
        p0z = *VIEW(int16_t, tmp_pt + 4u);
        c->r[4] = spline; c->r[5] = tmp_pos;
        CALL(0x8c09d540u);
        uint32_t nxt = c->r[0];
        p1x = *VIEW(int16_t, nxt + 0u);
        p1y = *VIEW(int16_t, nxt + 2u);
        p1z = *VIEW(int16_t, nxt + 4u);
    }

    int16_t dx = (int16_t)(p1x - p0x);
    int16_t dy = (int16_t)(p1y - p0y);
    int16_t dz = (int16_t)(p1z - p0z);
    int32_t len2 = (int32_t)dx * dx + (int32_t)dy * dy + (int32_t)dz * dz;
    int32_t len;
    if (len2 > 0x8000000) {
        c->r[4] = (uint32_t)len2;
        CALL(MATH3D_SQRT_FN);
        int32_t s = (int32_t)c->r[0];
        if (s < 0) s += 63;
        len = s >> 6;
    } else if (len2 > 0x80000) {
        c->r[4] = (uint32_t)(len2 << 4);
        c->r[5] = 4u;
        CALL(MATH3D_SQRT_SHIFT_FN);
        len = ((int32_t)c->r[0] + 8) >> 4;
    } else {
        c->r[4] = (uint32_t)(len2 << 12);
        CALL(MATH3D_SQRT_FN);
        len = (int32_t)c->r[0] >> 12;
    }
    if (len != 0) {
        *EDIT(int16_t, out + 0u) = (int16_t)mrt_sdiv(c, (int32_t)dx << 12, len);
        *EDIT(int16_t, out + 2u) = (int16_t)mrt_sdiv(c, (int32_t)dy << 12, len);
        *EDIT(int16_t, out + 4u) = (int16_t)mrt_sdiv(c, (int32_t)dz << 12, len);
    }
}

/* 0x8C09E0C0: find closest point on spline to 3D point r5, writing cursor to r6 and returning &g_196AA8 */
PORT(8c09e0c0) {
    ENTER(0x8c09e0c0u);
    uint32_t spline = c->r[4], pt = c->r[5], out_pos = c->r[6];
    uint32_t keys = *VIEW(uint32_t, spline);
    int16_t numkeys = *VIEW(int16_t, spline + 4u);
    int16_t px = *VIEW(int16_t, pt + 0u);
    int16_t py = *VIEW(int16_t, pt + 2u);
    int16_t pz = *VIEW(int16_t, pt + 4u);

    uint32_t best_d2 = 0xFFFFFFFFu;
    int32_t best_idx = 0;
    for (int32_t i = 0; i < numkeys; i++) {
        if (i > 0) SPEND(40);
        uint32_t kp = keys + (uint32_t)(i * 40);
        int32_t dx = px - *VIEW(int16_t, kp + 2u);
        int32_t dy = py - *VIEW(int16_t, kp + 4u);
        int32_t dz = pz - *VIEW(int16_t, kp + 6u);
        uint32_t d2 = (uint32_t)(dx * dx + dy * dy + dz * dz);
        if (d2 < best_d2) {
            best_d2 = d2;
            best_idx = i;
        }
    }

    uint32_t key_d2 = best_d2;
    int32_t neighbor;
    if (best_idx == 0) {
        neighbor = 1;
    } else if (best_idx == numkeys - 1) {
        neighbor = best_idx - 1;
    } else {
        uint32_t kp = keys + (uint32_t)(best_idx * 40);
        int32_t dxp = px - *VIEW(int16_t, kp - 38u);
        int32_t dyp = py - *VIEW(int16_t, kp - 36u);
        int32_t dzp = pz - *VIEW(int16_t, kp - 34u);
        uint32_t dp = (uint32_t)(dxp * dxp + dyp * dyp + dzp * dzp);

        int32_t dxn = px - *VIEW(int16_t, kp + 42u);
        int32_t dyn = py - *VIEW(int16_t, kp + 44u);
        int32_t dzn = pz - *VIEW(int16_t, kp + 46u);
        uint32_t dn = (uint32_t)(dxn * dxn + dyn * dyn + dzn * dzn);
        neighbor = (dn < dp) ? (best_idx + 1) : (best_idx - 1);
    }

    FRAME(8);
    uint32_t tmp_pos = c->r[15];
    int prev_seg = (neighbor < best_idx);
    int16_t seg_idx = (int16_t)(prev_seg ? neighbor : best_idx);
    *EDIT(int16_t, tmp_pos + 0u) = seg_idx;
    *EDIT(int16_t, tmp_pos + 2u) = 0;

    int32_t seg_count = *VIEW(int16_t, keys + (uint32_t)((int32_t)seg_idx * 40));
    int32_t best_step = 0;
    for (int32_t step = 0; step < seg_count; step++) {
        if (step > 0) SPEND(78);
        c->r[4] = spline;
        c->r[5] = tmp_pos;
        c->r[6] = SPLINE_CLOSEST_OUT_ADDR;
        CALL(0x8c09ee60u);
        uint32_t word = *VIEW(uint32_t, tmp_pos);
        word = (word & 0x1FFFFu) | (((word >> 17) << 17) + 0x20000u);
        *EDIT(uint32_t, tmp_pos) = word;

        int32_t dx = px - *VIEW(int16_t, SPLINE_CLOSEST_OUT_ADDR + 0u);
        int32_t dy = py - *VIEW(int16_t, SPLINE_CLOSEST_OUT_ADDR + 2u);
        int32_t dz = pz - *VIEW(int16_t, SPLINE_CLOSEST_OUT_ADDR + 4u);
        uint32_t d2 = (uint32_t)(dx * dx + dy * dy + dz * dz);
        if (d2 < best_d2) {
            best_d2 = d2;
            best_step = step;
        }
    }

    int16_t raw = *VIEW(int16_t, out_pos + 2u);
    if (prev_seg) {
        if (key_d2 > best_d2) {
            *EDIT(int16_t, out_pos + 0u) = (int16_t)neighbor;
            *EDIT(int16_t, out_pos + 2u) = (int16_t)((raw & 1) | ((int16_t)best_step << 1));
        } else {
            *EDIT(int16_t, out_pos + 0u) = (int16_t)best_idx;
            *EDIT(int16_t, out_pos + 2u) = (int16_t)(raw & 1);
        }
    } else {
        *EDIT(int16_t, out_pos + 0u) = (int16_t)best_idx;
        *EDIT(int16_t, out_pos + 2u) = (int16_t)((raw & 1) | ((int16_t)best_step << 1));
    }
    *EDIT(int16_t, out_pos + 2u) = (int16_t)(*VIEW(int16_t, out_pos + 2u) & ~1);
    c->r[4] = spline;
    c->r[5] = out_pos;
    c->r[6] = SPLINE_CLOSEST_OUT_ADDR;
    CALL(0x8c09ee60u);
    c->r[0] = SPLINE_CLOSEST_OUT_ADDR;
}

/* 0x8C09EE60: evaluate position or quaternion spline at cursor into out (returns 1 on success) */
PORT(8c09ee60) {
    ENTER(0x8c09ee60u);
    uint32_t spline = c->r[4], pos = c->r[5], out = c->r[6];
    if (spline == 0u || pos == 0u) {
        c->r[0] = 0u;
        return;
    }
    int16_t idx = *VIEW(int16_t, pos);
    int16_t numkeys = *VIEW(int16_t, spline + 4u);
    if (idx < 0 || idx >= numkeys) {
        c->r[0] = 0u;
        return;
    }
    int is_quat = (*VIEW(int8_t, spline + 6u) == 1);
    if (idx >= numkeys - 1 && (*VIEW(uint32_t, spline + 4u) & 0x06000000u) != 0u) {
        CALL(GAMEPAD_CLEAR_FN);
    }

    uint32_t keys = *VIEW(uint32_t, spline);
    int16_t raw = *VIEW(int16_t, pos + 2u);
    int32_t denom = 0x8000;
    if ((raw & 1) == 0) {
        uint32_t stride = is_quat ? 10u : 40u;
        denom = *VIEW(int16_t, keys + (uint32_t)((int32_t)idx * (int32_t)stride));
    }

    FRAME(32);
    uint32_t q_buf = c->r[15] + 8u;
    uint32_t euler_buf = c->r[15] + 16u;

    if (denom != 0 && (raw & ~1) != 0) {
        uint32_t frac = (uint32_t)(uint16_t)raw >> 1;
        if (is_quat) {
            int32_t alpha = mrt_sdiv(c, (int32_t)(frac << 12), denom);
            uint32_t k0 = keys + (uint32_t)((int32_t)idx * 10);
            *EDIT(uint32_t, c->r[15]) = 0u;
            c->r[4] = (uint32_t)alpha;
            c->r[5] = k0 + 2u;
            c->r[6] = k0 + 12u;
            c->r[7] = q_buf;
            CALL(G2QUAT_SLERP_FN);
        } else {
            int32_t t = mrt_sdiv(c, (int32_t)(((frac << 16) >> 1)), denom);
            uint32_t k0 = keys + (uint32_t)((int32_t)idx * 40);
            uint32_t k1 = (idx == numkeys - 1) ? keys : (k0 + 40u);
            c->r[4] = out;
            c->r[5] = (uint32_t)t;
            c->r[6] = k0;
            c->r[7] = k1;
            CALL(0x8c09cbe0u);
        }
    } else {
        if (is_quat) {
            uint32_t k0 = keys + (uint32_t)((int32_t)idx * 10);
            *EDIT(int16_t, q_buf + 0u) = *VIEW(int16_t, k0 + 2u);
            *EDIT(int16_t, q_buf + 2u) = *VIEW(int16_t, k0 + 4u);
            *EDIT(int16_t, q_buf + 4u) = *VIEW(int16_t, k0 + 6u);
            *EDIT(int16_t, q_buf + 6u) = *VIEW(int16_t, k0 + 8u);
        } else {
            uint32_t k0 = keys + (uint32_t)((int32_t)idx * 40);
            *EDIT(int16_t, out + 0u) = *VIEW(int16_t, k0 + 2u);
            *EDIT(int16_t, out + 2u) = *VIEW(int16_t, k0 + 4u);
            *EDIT(int16_t, out + 4u) = *VIEW(int16_t, k0 + 6u);
        }
    }

    if (is_quat) {
        c->r[4] = q_buf;
        c->r[5] = euler_buf;
        c->r[6] = 21u;
        CALL(G2QUAT_TO_EULER_FN);
        *EDIT(int16_t, out + 0u) = *VIEW(int16_t, euler_buf + 0u);
        *EDIT(int16_t, out + 2u) = *VIEW(int16_t, euler_buf + 2u);
        *EDIT(int16_t, out + 4u) = *VIEW(int16_t, euler_buf + 4u);
        *EDIT(int16_t, out + 6u) = *VIEW(int16_t, euler_buf + 6u);
    }
    c->r[0] = 1u;
}

/* 0x8C09F200: step spline cursor forward by 1 frame */
PORT(8c09f200) {
    ENTER(0x8c09f200u);
    uint32_t spline = c->r[4], pos = c->r[5];
    uint32_t ok = 0u;
    if (spline != 0u && pos != 0u) {
        int16_t numkeys = *VIEW(int16_t, spline + 4u);
        int16_t idx = *VIEW(int16_t, pos);
        if (idx < numkeys) {
            uint32_t stride = (*VIEW(int8_t, spline + 6u) == 1) ? 10u : 40u;
            int16_t kcount = *VIEW(int16_t, *VIEW(uint32_t, spline) + (uint32_t)((int32_t)idx * (int32_t)stride));
            c->r[4] = spline; c->r[5] = pos; c->r[6] = 0u;
            CALL(0x8c09cd80u);
            int16_t raw = *VIEW(int16_t, pos + 2u);
            uint32_t next_frac = ((uint32_t)(uint16_t)raw >> 1) + 1u;
            int16_t new_raw = (int16_t)((raw & 1) | (int32_t)(next_frac << 1));
            *EDIT(int16_t, pos + 2u) = new_raw;
            uint32_t actual = (uint32_t)(uint16_t)new_raw >> 1;
            ok = 1u;
            if ((int32_t)actual >= (int32_t)kcount) {
                int16_t nidx = (int16_t)(*VIEW(int16_t, pos) + 1);
                *EDIT(int16_t, pos) = nidx;
                *EDIT(int16_t, pos + 2u) = (int16_t)(*VIEW(int16_t, pos + 2u) & 1);
                if (nidx >= numkeys - 1) {
                    ok = (numkeys - 1 > nidx) ? 1u : 0u;
                    if ((*VIEW(uint32_t, spline + 4u) & 0x06000000u) != 0u) {
                        *EDIT(int16_t, pos) = 0;
                    } else {
                        *EDIT(int16_t, pos) = (int16_t)(numkeys - 1);
                    }
                }
            }
        }
        int16_t cur_idx = *VIEW(int16_t, pos);
        if (cur_idx < 0) CALL(GAMEPAD_CLEAR_FN);
        if (*VIEW(int16_t, pos) >= *VIEW(int16_t, spline + 4u)) CALL(GAMEPAD_CLEAR_FN);
        if (*VIEW(int16_t, pos) >= *VIEW(int16_t, spline + 4u) - 1 &&
            (*VIEW(uint32_t, spline + 4u) & 0x06000000u) != 0u) {
            CALL(GAMEPAD_CLEAR_FN);
        }
    }
    c->r[0] = ok;
}

/* 0x8C09F320: step spline cursor backward by 1 frame */
PORT(8c09f320) {
    ENTER(0x8c09f320u);
    uint32_t spline = c->r[4], pos = c->r[5];
    if (spline == 0u || pos == 0u) {
        c->r[0] = 0u;
        return;
    }
    c->r[4] = spline; c->r[5] = pos; c->r[6] = 0u;
    CALL(0x8c09cd80u);
    int is_quat = (*VIEW(int8_t, spline + 6u) == 1);
    uint32_t stride = is_quat ? 10u : 40u;
    int16_t numkeys = *VIEW(int16_t, spline + 4u);
    uint32_t ok = 0u;
    if (*VIEW(int16_t, pos) < numkeys) {
        int16_t raw = *VIEW(int16_t, pos + 2u);
        if ((raw & ~1) != 0) {
            uint32_t prev_frac = ((uint32_t)(uint16_t)raw >> 1) - 1u;
            *EDIT(int16_t, pos + 2u) = (int16_t)((raw & 1) | (int32_t)(prev_frac << 1));
            ok = 1u;
        } else {
            int16_t idx = *VIEW(int16_t, pos);
            if (idx > 0) {
                idx--;
                *EDIT(int16_t, pos) = idx;
                int16_t kcount = *VIEW(int16_t, *VIEW(uint32_t, spline) + (uint32_t)((int32_t)idx * (int32_t)stride));
                *EDIT(int16_t, pos + 2u) = (int16_t)((raw & 1) | ((kcount - 1) << 1));
                ok = 1u;
            } else if ((*VIEW(uint32_t, spline + 4u) & 0x06000000u) != 0u) {
                int16_t nidx = (int16_t)(numkeys - 2);
                *EDIT(int16_t, pos) = nidx;
                int16_t kcount = *VIEW(int16_t, *VIEW(uint32_t, spline) + (uint32_t)((int32_t)nidx * (int32_t)stride));
                *EDIT(int16_t, pos + 2u) = (int16_t)((raw & 1) | ((kcount - 1) << 1));
                ok = 0u;
            } else {
                *EDIT(int16_t, pos) = 0;
                *EDIT(int16_t, pos + 2u) = (int16_t)(raw & 1);
                ok = 0u;
            }
        }
    }
    if (*VIEW(int16_t, pos) < 0) CALL(GAMEPAD_CLEAR_FN);
    if (*VIEW(int16_t, pos) >= *VIEW(int16_t, spline + 4u)) CALL(GAMEPAD_CLEAR_FN);
    if (*VIEW(int16_t, pos) >= *VIEW(int16_t, spline + 4u) - 1 &&
        (*VIEW(uint32_t, spline + 4u) & 0x06000000u) != 0u) {
        CALL(GAMEPAD_CLEAR_FN);
    }
    c->r[0] = ok;
}

/* 0x8C09F4A0: normalize spline keyframe counts by segment length / divisor r5 */
PORT(8c09f4a0) {
    ENTER(0x8c09f4a0u);
    uint32_t spline = c->r[4];
    uint32_t div = c->r[5];
    int32_t total = 0;
    if ((*VIEW(int8_t, spline + 7u) & 8) == 0) {
        FRAME(16);
        uint32_t vec = c->r[15];
        uint32_t base = *VIEW(uint32_t, spline);
        int16_t numkeys = *VIEW(int16_t, spline + 4u);
        uint32_t k = base;
        for (int32_t i = 0; i < numkeys - 1; i++, k += 40u) {
            if (i > 0) SPEND(46);
            *EDIT(int32_t, vec + 0u) = *VIEW(int16_t, k + 2u) - *VIEW(int16_t, k + 42u);
            *EDIT(int32_t, vec + 4u) = *VIEW(int16_t, k + 4u) - *VIEW(int16_t, k + 44u);
            *EDIT(int32_t, vec + 8u) = *VIEW(int16_t, k + 6u) - *VIEW(int16_t, k + 46u);
            c->r[4] = vec;
            CALL(MATH3D_LEN_VEC_FN);
            uint32_t q = mrt_udiv(c, c->r[0], div);
            int16_t cnt = (int16_t)(q + 1u);
            if (cnt <= 7) cnt = 1;
            *EDIT(int16_t, k) = cnt;
            total += cnt;
        }
        uint32_t last = base + (uint32_t)((int32_t)numkeys * 40) - 40u;
        *EDIT(int32_t, vec + 0u) = *VIEW(int16_t, last + 2u) - *VIEW(int16_t, base + 2u);
        *EDIT(int32_t, vec + 4u) = *VIEW(int16_t, last + 4u) - *VIEW(int16_t, base + 4u);
        *EDIT(int32_t, vec + 8u) = *VIEW(int16_t, last + 6u) - *VIEW(int16_t, base + 6u);
        c->r[4] = vec;
        CALL(MATH3D_LEN_VEC_FN);
        uint32_t q = mrt_udiv(c, c->r[0], div);
        int16_t cnt = (int16_t)q;
        if (cnt <= 7) cnt = 1;
        *EDIT(int16_t, last) = cnt;
        total += cnt;
        *EDIT(uint8_t, spline + 7u) = (uint8_t)(*VIEW(uint8_t, spline + 7u) | 8u);
    }
    c->r[0] = (uint32_t)total;
}

/* 0x8C09F5C0: linearly interpolate keyframe extra-data field (offset 0x20 + r6*4) */
PORT(8c09f5c0) {
    ENTER(0x8c09f5c0u);
    uint32_t spline = c->r[4], pos = c->r[5], field = c->r[6];
    int16_t idx = *VIEW(int16_t, pos);
    int16_t numkeys = *VIEW(int16_t, spline + 4u);
    uint32_t base = *VIEW(uint32_t, spline);
    uint32_t k0 = base + (uint32_t)((int32_t)idx * 40);
    uint32_t k1 = (idx == numkeys - 1) ? base : (k0 + 40u);
    int32_t v0 = *VIEW(int32_t, k0 + 0x20u + (field << 2));
    int32_t v1 = *VIEW(int32_t, k1 + 0x20u + (field << 2));
    uint32_t frac = (uint32_t)(uint16_t)*VIEW(int16_t, pos + 2u) >> 1;
    int32_t t = mrt_sdiv(c, (int32_t)(frac << 8), (int32_t)*VIEW(int16_t, k0));
    c->r[0] = (uint32_t)((v0 * (256 - t) + v1 * t) >> 8);
}

/* 0x8C09FC00: update animated vertex color and morph groups in terrain */
PORT(8c09fc00) {
    ENTER(0x8c09fc00u);
    uint32_t level = c->r[4];
    uint32_t cam = c->r[5];
    uint32_t terr = *VIEW(uint32_t, level);
    uint32_t count = *VIEW(uint32_t, terr + 0x50u);
    uint32_t grp = *VIEW(uint32_t, terr + 0x54u);
    uint32_t end = grp + count * 36u;

    uint32_t grp_start = grp;
    for (; grp < end; grp += 36u) {
        if (grp > grp_start) SPEND(257);
        uint32_t flags = *VIEW(uint32_t, grp);
        if ((flags & 2u) != 0u) {
            *EDIT(uint32_t, grp) = flags & ~1u;
            continue;
        }
        int32_t frame = *VIEW(int32_t, grp + 4u) + 1;
        *EDIT(int32_t, grp + 4u) = frame;
        c->r[4] = grp + 8u;
        c->r[5] = cam;
        CALL(BBOX_VISIBLE_FN);
        if (c->r[0] == 0u) continue;
        flags = *VIEW(uint32_t, grp) | 1u;
        *EDIT(uint32_t, grp) = flags;
        uint32_t item = *VIEW(uint32_t, grp + 0x20u);
        uint32_t item_end = item + *VIEW(uint32_t, grp + 0x1Cu) * 12u;
        if ((flags & 4u) != 0u) {
            uint32_t item_start = item;
            for (; item < item_end; item += 12u) {
                if (item > item_start) SPEND(115);
                int32_t period = *VIEW(int32_t, grp + 0x14u);
                int32_t t = (int32_t)*VIEW(int16_t, item + 10u) + *VIEW(int32_t, grp + 4u);
                int32_t q = mrt_sdiv(c, t, period);
                uint32_t wave = *VIEW(uint32_t, grp + 0x18u) + (uint32_t)((t - q * period) * 6);
                int16_t r = (int16_t)(*VIEW(int16_t, item + 4u) + *VIEW(int16_t, wave + 0u));
                int16_t g = (int16_t)(*VIEW(int16_t, item + 6u) + *VIEW(int16_t, wave + 2u));
                int16_t b = (int16_t)(*VIEW(int16_t, item + 8u) + *VIEW(int16_t, wave + 4u));
                uint8_t rb = (uint8_t)(r <= 0 ? 0 : (r > 254 ? 255 : r));
                uint8_t gb = (uint8_t)(g <= 0 ? 0 : (g > 254 ? 255 : g));
                uint8_t bb = (uint8_t)(b <= 0 ? 0 : (b > 254 ? 255 : b));
                uint32_t vtx = *VIEW(uint32_t, item);
                uint16_t cidx = (uint16_t)*VIEW(int16_t, vtx + 6u);
                uint32_t dst = *VIEW(uint32_t, *VIEW(uint32_t, level) + 0x34u) + ((uint32_t)cidx << 2);
                *EDIT(uint8_t, dst + 0u) = rb;
                *EDIT(uint8_t, dst + 1u) = gb;
                *EDIT(uint8_t, dst + 2u) = bb;
            }
        } else {
            int32_t whole = *VIEW(int32_t, MRT_TIMER_WHOLE_ADDR);
            uint32_t item_start = item;
            for (; item < item_end; item += 12u) {
                if (item > item_start) SPEND(52);
                int32_t period = *VIEW(int32_t, grp + 0x14u);
                int32_t t = (int32_t)*VIEW(int16_t, item + 10u) + whole;
                int32_t q = mrt_sdiv(c, t, period);
                uint32_t wave = *VIEW(uint32_t, grp + 0x18u) + (uint32_t)((t - q * period) * 6);
                uint32_t vtx = *VIEW(uint32_t, item);
                *EDIT(int16_t, vtx + 0u) = (int16_t)(*VIEW(int16_t, item + 4u) + *VIEW(int16_t, wave + 0u));
                *EDIT(int16_t, vtx + 2u) = (int16_t)(*VIEW(int16_t, item + 6u) + *VIEW(int16_t, wave + 2u));
                *EDIT(int16_t, vtx + 4u) = (int16_t)(*VIEW(int16_t, item + 8u) + *VIEW(int16_t, wave + 4u));
            }
        }
    }
}

/* 0x8C09FE60: scan level intros for aimain__/aialt___/aiintro_ splines and initialize AI paths */
PORT(8c09fe60) {
    ENTER(0x8c09fe60u);
    c->r[4] = AI_SPLINES_BASE_ADDR;
    c->r[5] = 0u;
    c->r[6] = 0x1600u;
    CALL(MEMSET_FN);
    *EDIT(uint32_t, AI_SPLINE_FLAG_ADDR) = 0u;
    *EDIT(uint32_t, AI_SPLINE_COUNT_ADDR) = 1u;

    uint32_t level = *VIEW(uint32_t, gt_ptr(c) + 0x60u);
    uint32_t num_intros = *VIEW(uint32_t, level + 0x7Cu);
    uint32_t intro = *VIEW(uint32_t, *VIEW(uint32_t, level) + 0x14u);
    uint32_t end = intro + num_intros * 48u;

    uint32_t main0 = *VIEW(uint32_t, 0x8C118BBCu), main1 = *VIEW(uint32_t, 0x8C118BC0u);
    uint32_t alt0  = *VIEW(uint32_t, 0x8C118BD8u), alt1  = *VIEW(uint32_t, 0x8C118BDCu);
    uint32_t intr0 = *VIEW(uint32_t, 0x8C118BE4u), intr1 = *VIEW(uint32_t, 0x8C118BE8u);

    uint32_t intro_start = intro;
    for (; intro < end; intro += 48u) {
        if (intro > intro_start) SPEND(156);
        uint32_t multi = *VIEW(uint32_t, intro + 36u);
        if (multi == 0u || *VIEW(uint32_t, multi) == 0u) continue;
        uint32_t obj = *VIEW(uint32_t, intro);
        if (obj == 0u) continue;
        uint32_t oname = *VIEW(uint32_t, obj + 0x28u);
        uint32_t n0 = *VIEW(uint32_t, oname), n1 = *VIEW(uint32_t, oname + 4u);
        if (n0 == main0 && n1 == main1) {
            if (*VIEW(uint32_t, AI_SPLINES_BASE_ADDR) != 0u) CALL(GAMEPAD_CLEAR_FN);
            uint32_t sp = *VIEW(uint32_t, multi);
            *EDIT(uint32_t, AI_SPLINES_BASE_ADDR) = sp;
            c->r[4] = sp;
            CALL(AI_CALC_SPLINE_LEN_FN);
            *EDIT(uint32_t, AI_SPLINES_BASE_ADDR + 0x04u) = 0u;
            *EDIT(uint32_t, AI_SPLINES_BASE_ADDR + 0x0Cu) = 0u;
            *EDIT(uint32_t, AI_SPLINES_BASE_ADDR + 0x14u) = c->r[0];
            *EDIT(uint32_t, AI_SPLINES_BASE_ADDR + 0x08u) = c->r[0];
            *EDIT(int32_t,  AI_SPLINES_BASE_ADDR + 0x10u) = *VIEW(int16_t, *VIEW(uint32_t, AI_SPLINES_BASE_ADDR) + 4u);
        } else if (n0 == alt0 && n1 == alt1) {
            int32_t idx = *VIEW(int32_t, AI_SPLINE_COUNT_ADDR);
            if (idx <= 15) {
                uint32_t sp = *VIEW(uint32_t, multi);
                if (*VIEW(int16_t, sp + 4u) > 1) {
                    *EDIT(int32_t, AI_SPLINE_COUNT_ADDR) = idx + 1;
                    uint32_t entry = AI_SPLINES_BASE_ADDR + (uint32_t)(idx * 352);
                    *EDIT(uint32_t, entry) = sp;
                    c->r[4] = sp;
                    CALL(AI_CALC_SPLINE_LEN_FN);
                    *EDIT(uint32_t, entry + 0x14u) = c->r[0];
                    uint32_t data = *VIEW(uint32_t, intro + 28u);
                    if (data != 0u) {
                        *EDIT(uint32_t, entry + 0x18u) = *VIEW(uint32_t, data);
                        *EDIT(uint32_t, entry + 0x1Cu) = *VIEW(uint32_t, data + 4u);
                    } else {
                        *EDIT(uint32_t, entry + 0x18u) = 100u;
                        *EDIT(uint32_t, entry + 0x1Cu) = 0u;
                    }
                }
            }
        } else if (n0 == intr0 && n1 == intr1) {
            uint32_t sp = *VIEW(uint32_t, multi);
            c->r[4] = sp; c->r[5] = 128u;
            CALL(0x8c09f4a0u);
            c->r[4] = sp;
            CALL(AI_SETUP_INTRO_FN);
        }
    }

    if (*VIEW(uint32_t, AI_SPLINES_BASE_ADDR) != 0u && *VIEW(int32_t, AI_SPLINE_COUNT_ADDR) > 1) {
        CALL(AI_LINK_ALT_SPLINES_FN);
    }
    uint32_t extra = *VIEW(uint32_t, MRT_SCRIPT_TABLE_ADDR + 0x74u);
    if (extra != 0u) {
        c->r[4] = AI_SPLINE_DATA_ADDR;
        c->r[5] = *VIEW(uint32_t, *VIEW(uint32_t, extra + 0x20u));
        c->r[6] = 144u;
        CALL(MEMCPY_FN);
    }
    if ((uint32_t)(int32_t)*VIEW(int16_t, gt_ptr(c) + 0x18100u) <= 9u) {
        CALL(IS_DEMO_OR_MODE_FN);
        if (c->r[0] == 0u) {
            CALL(GET_NUM_PLAYERS_FN);
            if (c->r[0] == 1u) {
                CALL(GET_GAMEDATA_FN);
                if (*VIEW(uint32_t, c->r[0] + 0x288u) != 3u) {
                    CALL(AI_INIT_RACING_FN);
                }
            }
        }
    }
}
