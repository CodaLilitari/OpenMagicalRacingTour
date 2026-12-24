/* OpenMagicalRacingTour's port: particle & billboard FX pools, updates, and rendering.
 *
 * Covers all 15 reached routines in 0x8C07E4E0..0x8C07FFFF.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "b2_common.h"

/* ---- External routine addresses ------------------------------------------------------------- */

#define FX_DEBUG_STAT_ADD_ADDR      0x8C06C980u
#define FX_DEBUG_STAT_RESET_ADDR    0x8C06C9C0u
#define FX_LIST_ADD_ADDR            0x8C0B4F40u
#define FX_LIST_REMOVE_ADDR         0x8C0B4F60u
#define FX_LIST_POP_ADDR            0x8C0B4FC0u
#define FX_INTEGRATE_VEL_ADDR       0x8C081780u
#define FX_ROT_X_ADDR               0x8C061840u
#define FX_ROT_Y_ADDR               0x8C061D80u
#define FX_ROT_Z_ADDR               0x8C0622C0u
#define FX_ATAN2_ADDR               0x8C08E9A0u
#define FX_SQRT_ADDR                0x8C08EDE0u
#define FX_SET_IDENTITY_ADDR        0x8C08F4E0u
#define FX_FAST_LEN_VEC_ADDR        0x8C090340u
#define FX_SPLINE_EVAL_ADDR         0x8C09D540u

#define FX_DEFAULT_PROC_ADDR        0x8C07EDE0u

/* ---- Forward declarations ------------------------------------------------------------------- */

static void fx_free_particle(kr_ctx *c, uint32_t fx, uint32_t tracker);
static uint32_t fx_alloc_matrix(kr_ctx *c, uint32_t tracker);
static uint32_t fx_alloc_particle(kr_ctx *c, uint32_t tracker);
static void fx_advance_anim_tex(kr_ctx *c, uint32_t fx, uint32_t tracker);
static void fx_build_billboard_matrix(kr_ctx *c, uint32_t mat_addr, uint32_t target_addr,
                                      uint32_t origin_addr, int16_t roll);
static void fx_update_particle(kr_ctx *c, uint32_t fx, uint32_t tracker);
static void fx_init_poly(kr_ctx *c, uint32_t fx, uint32_t proc_fn, uint32_t mat_node,
                         uint32_t face, uint32_t verts, uint32_t pos,
                         uint32_t vel, uint32_t acc, int16_t lifetime);
static uint32_t fx_spawn_poly_ex(kr_ctx *c, uint32_t model, uint32_t face, uint32_t pos,
                                 uint32_t vel, uint32_t acc, uint32_t tracker,
                                 uint32_t init_fn, uint32_t proc_fn, uint32_t mat_node,
                                 int16_t lifetime);

/* 0x8C07E4E0: FX_Init(fxTracker) */
static void fx_init(kr_ctx *c, uint32_t tracker) {
    ENTER(0x8c07e4e0u);
    FRAME(32);
    *EDIT(uint32_t, tracker + 0x5804u) = 0u;
    *EDIT(uint32_t, tracker + 0x5800u) = 0u;
    *EDIT(uint32_t, tracker + 0x580Cu) = 0u;
    *EDIT(uint32_t, tracker + 0x5808u) = 0u;
    *EDIT(uint32_t, tracker + 0x15014u) = 0u;
    *EDIT(uint32_t, tracker + 0x15010u) = 0u;
    *EDIT(uint32_t, tracker + 0x1501Cu) = 0u;
    *EDIT(uint32_t, tracker + 0x15018u) = 0u;

    uint32_t end_mat = tracker + 0x5800u;
    uint32_t p = tracker;
    if (p < end_mat) {
        for (;;) {
            c->r[4] = tracker + 0x5808u;
            c->r[5] = p;
            CALL(FX_LIST_ADD_ADDR);
            p += 44u;
            if (p >= end_mat) break;
            SPEND(8);
        }
    }

    uint32_t end_fx = tracker + 0x15010u;
    p = tracker + 0x5810u;
    if (p < end_fx) {
        for (;;) {
            c->r[4] = tracker + 0x15018u;
            c->r[5] = p;
            CALL(FX_LIST_ADD_ADDR);
            p += 124u;
            if (p >= end_fx) break;
            SPEND(8);
        }
    }

    c->r[4] = 2u;
    CALL(FX_DEBUG_STAT_RESET_ADDR);
    c->r[4] = 3u;
    CALL(FX_DEBUG_STAT_RESET_ADDR);
}
PORT(8c07e4e0) { fx_init(c, c->r[4]); }

/* 0x8C07E5E0: FX_FreeParticle(fx, tracker) */
static void fx_free_particle(kr_ctx *c, uint32_t fx, uint32_t tracker) {
    ENTER(0x8c07e5e0u);
    FRAME(16);
    *EDIT(uint32_t, fx + 0x0Cu) |= 16u;
    c->r[4] = fx;
    CALL(FX_LIST_REMOVE_ADDR);
    c->r[4] = tracker + 0x15018u;
    c->r[5] = fx;
    CALL(FX_LIST_ADD_ADDR);
    c->r[4] = 2u;
    c->r[5] = (uint32_t)-1;
    CALL(FX_DEBUG_STAT_ADD_ADDR);
}
PORT(8c07e5e0) { fx_free_particle(c, c->r[4], c->r[5]); }

/* 0x8C07E640: FX_AllocMatrix(tracker) -> matrix node or 0 */
static uint32_t fx_alloc_matrix(kr_ctx *c, uint32_t tracker) {
    ENTER(0x8c07e640u);
    FRAME(20);
    c->r[4] = tracker + 0x5808u;
    CALL(FX_LIST_POP_ADDR);
    uint32_t node = c->r[0];
    if (node != 0u) {
        *EDIT(uint32_t, node + 8u) = 1u;
        c->r[4] = tracker + 0x5800u;
        c->r[5] = node;
        CALL(FX_LIST_ADD_ADDR);
        c->r[4] = 3u;
        c->r[5] = 1u;
        CALL(FX_DEBUG_STAT_ADD_ADDR);
    }
    return node;
}
PORT(8c07e640) { c->r[0] = fx_alloc_matrix(c, c->r[4]); }

/* 0x8C07E6A0: FX_HasFreeMatrices(tracker) -> 1 if available, 0 if empty */
static uint32_t fx_has_free_matrices(kr_ctx *c, uint32_t tracker) {
    ENTER(0x8c07e6a0u);
    return (*VIEW(uint32_t, tracker + 0x580Cu) != 0u) ? 1u : 0u;
}
PORT(8c07e6a0) { c->r[0] = fx_has_free_matrices(c, c->r[4]); }

/* 0x8C07E6C0: FX_AllocParticle(tracker) -> zeroed 124-byte particle or 0 */
static uint32_t fx_alloc_particle(kr_ctx *c, uint32_t tracker) {
    ENTER(0x8c07e6c0u);
    FRAME(12);
    c->r[4] = tracker + 0x15018u;
    CALL(FX_LIST_POP_ADDR);
    uint32_t fx = c->r[0];
    if (fx != 0u) {
        b2_memset(c, fx, 0, 124u);
        c->r[4] = 2u;
        c->r[5] = 1u;
        CALL(FX_DEBUG_STAT_ADD_ADDR);
    }
    return fx;
}
PORT(8c07e6c0) { c->r[0] = fx_alloc_particle(c, c->r[4]); }

/* 0x8C07E720: FX_SetFaceTexture(fx, face, model) */
static void fx_set_face_texture(kr_ctx *c, uint32_t fx, uint32_t face, uint32_t model) {
    ENTER(0x8c07e720u);
    uint32_t color;
    if ((*VIEW(int8_t, face + 7u) & 2) != 0) {
        *EDIT(uint32_t, fx + 0x0Cu) |= 1u;
        uint32_t tex = *VIEW(uint32_t, face + 8u);
        *EDIT(uint32_t, fx + 8u) = tex;
        uint32_t anim_table = *VIEW(uint32_t, model + 0x1Cu);
        if (anim_table != 0u) {
            int32_t count = *VIEW(int32_t, anim_table);
            if (count > 0) {
                uint32_t entry = anim_table + 4u;
                for (int32_t i = 0; ; ) {
                    if (*VIEW(uint32_t, entry) == tex) {
                        *EDIT(uint32_t, fx + 0x0Cu) |= 4u;
                        *EDIT(uint32_t, fx + 0x60u) = *VIEW(uint32_t, tex + 0u);
                        *EDIT(uint32_t, fx + 0x64u) = *VIEW(uint32_t, tex + 4u);
                        *EDIT(uint32_t, fx + 0x68u) = *VIEW(uint32_t, tex + 8u);
                        *EDIT(uint32_t, fx + 0x6Cu) = *VIEW(uint32_t, tex + 0x0Cu);
                        *EDIT(uint32_t, fx + 0x70u) = entry;
                        *EDIT(int16_t, fx + 0x74u) = 0;
                        SPEND(42);
                        break;
                    }
                    i++;
                    entry += 12u;
                    if (i >= count) break;
                    SPEND(7);
                }
            }
        }
        color = (*VIEW(uint32_t, *VIEW(uint32_t, fx + 8u) + 0x0Cu) & 0x03FFFFFFu) | 0x24000000u;
    } else {
        *EDIT(uint32_t, fx + 0x0Cu) &= ~5u;
        color = (*VIEW(uint32_t, face + 8u) & 0x03FFFFFFu) | 0x20000000u;
    }
    *EDIT(uint32_t, fx + 0x18u) = color;
}
PORT(8c07e720) { fx_set_face_texture(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C07E900: FX_AdvanceAnimTex(fx, tracker) */
static void fx_advance_anim_tex(kr_ctx *c, uint32_t fx, uint32_t tracker) {
    ENTER(0x8c07e900u);
    FRAME(36);
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    if (*VIEW(int16_t, gt + 0x18104u) == 6) return;
    uint32_t anim = *VIEW(uint32_t, fx + 0x70u);
    if (anim == 0u) return;

    int32_t tick = (int32_t)(*VIEW(int16_t, fx + 0x74u));
    uint32_t speed = *VIEW(uint32_t, anim + 8u);
    uint32_t frame_num = b2_udiv(c, (uint32_t)tick, speed);
    uint32_t num_frames = *VIEW(uint32_t, anim + 4u);
    uint32_t cycles = b2_udiv(c, frame_num, num_frames);
    uint32_t frame_idx = frame_num - cycles * num_frames;
    uint32_t total_ticks = speed * num_frames;

    if (frame_idx == 0u && (uint32_t)tick >= total_ticks && *VIEW(int16_t, fx + 0x22u) == -1) {
        fx_free_particle(c, fx, tracker);
        return;
    }

    uint32_t src = *VIEW(uint32_t, fx + 8u) + 16u + (frame_idx << 4);
    *EDIT(uint32_t, fx + 0x60u) = *VIEW(uint32_t, src + 0u);
    *EDIT(uint32_t, fx + 0x64u) = *VIEW(uint32_t, src + 4u);
    *EDIT(uint32_t, fx + 0x68u) = *VIEW(uint32_t, src + 8u);
    *EDIT(uint32_t, fx + 0x6Cu) = *VIEW(uint32_t, src + 12u);
    *EDIT(int16_t, fx + 0x74u) = (int16_t)(*VIEW(int16_t, fx + 0x74u) + 1);
}
PORT(8c07e900) { fx_advance_anim_tex(c, c->r[4], c->r[5]); }

/* 0x8C07EA00: FX_SimpleProcess(fx, tracker) */
static void fx_simple_process(kr_ctx *c, uint32_t fx, uint32_t tracker) {
    ENTER(0x8c07ea00u);
    FRAME(16);
    int16_t life = *VIEW(int16_t, fx + 0x22u);
    if (life > 0) {
        life = (int16_t)(life - 1);
        *EDIT(int16_t, fx + 0x22u) = life;
    }
    if (*VIEW(int16_t, fx + 0x22u) == 0) {
        fx_free_particle(c, fx, tracker);
        return;
    }
    if ((*VIEW(uint32_t, fx + 0x0Cu) & 2u) == 0u) {
        c->r[4] = fx;
        CALL(FX_INTEGRATE_VEL_ADDR);
    }
    if ((*VIEW(uint32_t, fx + 0x0Cu) & 4u) != 0u) {
        fx_advance_anim_tex(c, fx, tracker);
    }
}
PORT(8c07ea00) { fx_simple_process(c, c->r[4], c->r[5]); }

/* 0x8C07ED00: FX_BuildBillboardMatrix(mat, target_pos, origin_pos, roll) */
static void fx_build_billboard_matrix(kr_ctx *c, uint32_t mat_addr, uint32_t target_addr,
                                      uint32_t origin_addr, int16_t roll) {
    ENTER(0x8c07ed00u);
    FRAME(52);
    uint32_t vec_addr = IN_FRAME(0);
    int32_t dx = (int32_t)(*VIEW(int16_t, target_addr + 0u)) - (int32_t)(*VIEW(int16_t, origin_addr + 0u));
    int32_t dy = (int32_t)(*VIEW(int16_t, target_addr + 2u)) - (int32_t)(*VIEW(int16_t, origin_addr + 2u));
    *EDIT(int32_t, vec_addr + 0u) = dx;
    *EDIT(int32_t, vec_addr + 4u) = dy;
    *EDIT(int32_t, vec_addr + 8u) = 0;

    c->r[4] = (uint32_t)dy;
    c->r[5] = (uint32_t)dx;
    CALL(FX_ATAN2_ADDR);
    int32_t yaw = (int32_t)c->r[0];

    int32_t dz = (int32_t)(*VIEW(int16_t, target_addr + 4u)) - (int32_t)(*VIEW(int16_t, origin_addr + 4u));
    c->r[4] = vec_addr;
    CALL(FX_FAST_LEN_VEC_ADDR);
    int32_t horiz = (int32_t)c->r[0];

    c->r[4] = (uint32_t)horiz;
    c->r[5] = (uint32_t)dz;
    CALL(FX_ATAN2_ADDR);
    int32_t pitch = (int32_t)c->r[0];

    c->r[4] = mat_addr;
    CALL(FX_SET_IDENTITY_ADDR);

    int32_t rx = (int16_t)(pitch + 3072) & 4095;
    int32_t rz = (int16_t)(yaw + 1024) & 4095;
    if (roll != 0) {
        c->r[4] = (uint32_t)((int32_t)roll & 4095);
        c->r[5] = mat_addr;
        CALL(FX_ROT_Y_ADDR);
    }
    c->r[4] = (uint32_t)rx;
    c->r[5] = mat_addr;
    CALL(FX_ROT_X_ADDR);

    c->r[4] = (uint32_t)rz;
    c->r[5] = mat_addr;
    CALL(FX_ROT_Z_ADDR);

    *EDIT(int32_t, mat_addr + 0x14u) = (int32_t)(*VIEW(int16_t, origin_addr + 0u));
    *EDIT(int32_t, mat_addr + 0x18u) = (int32_t)(*VIEW(int16_t, origin_addr + 2u));
    *EDIT(int32_t, mat_addr + 0x1Cu) = (int32_t)(*VIEW(int16_t, origin_addr + 4u));
}
PORT(8c07ed00) { fx_build_billboard_matrix(c, c->r[4], c->r[5], c->r[6], (int16_t)c->r[7]); }

/* 0x8C07EDE0: FX_UpdateParticle(fx, tracker) */
static void fx_update_particle(kr_ctx *c, uint32_t fx, uint32_t tracker) {
    ENTER(0x8c07ede0u);
    FRAME(72);
    int16_t life = *VIEW(int16_t, fx + 0x22u);
    if (life > 0) {
        life = (int16_t)(life - 1);
        *EDIT(int16_t, fx + 0x22u) = life;
    }
    if (*VIEW(int16_t, fx + 0x22u) == 0) {
        fx_free_particle(c, fx, tracker);
        return;
    }

    uint32_t flags = *VIEW(uint32_t, fx + 0x0Cu);
    if (flags & 32u) {
        uint32_t inst = *VIEW(uint32_t, fx + 0x4Cu);
        uint32_t seg = *VIEW(uint32_t, fx + 0x50u);
        uint32_t mat = *VIEW(uint32_t, inst + 0x30u) + (seg << 5);
        *EDIT(int16_t, fx + 0x1Cu) = *VIEW(int16_t, mat + 0x14u);
        *EDIT(int16_t, fx + 0x1Eu) = *VIEW(int16_t, mat + 0x18u);
        *EDIT(int16_t, fx + 0x20u) = *VIEW(int16_t, mat + 0x1Cu);
    } else if (flags & 512u) {
        uint32_t spline_pair = *VIEW(uint32_t, fx + 0x4Cu);
        int done = 1;
        uint32_t pos_spline = *VIEW(uint32_t, spline_pair + 0u);
        if (pos_spline != 0u) {
            c->r[4] = pos_spline;
            c->r[5] = fx + 0x50u;
            CALL(FX_SPLINE_EVAL_ADDR);
            uint32_t pt = c->r[0];
            if (pt != 0u) {
                if (*VIEW(uint32_t, fx + 0x0Cu) & 1024u) {
                    uint32_t key0 = *VIEW(uint32_t, *VIEW(uint32_t, *VIEW(uint32_t, fx + 0x4Cu)));
                    *EDIT(int16_t, fx + 0x1Cu) = (int16_t)((*VIEW(int16_t, pt + 0u) - *VIEW(int16_t, key0 + 2u)) + *VIEW(int16_t, fx + 0x44u));
                    *EDIT(int16_t, fx + 0x1Eu) = (int16_t)((*VIEW(int16_t, pt + 2u) - *VIEW(int16_t, key0 + 4u)) + *VIEW(int16_t, fx + 0x46u));
                    *EDIT(int16_t, fx + 0x20u) = (int16_t)((*VIEW(int16_t, pt + 4u) - *VIEW(int16_t, key0 + 6u)) + *VIEW(int16_t, fx + 0x48u));
                } else {
                    *EDIT(int16_t, fx + 0x1Cu) = *VIEW(int16_t, pt + 0u);
                    *EDIT(int16_t, fx + 0x1Eu) = *VIEW(int16_t, pt + 2u);
                    *EDIT(int16_t, fx + 0x20u) = *VIEW(int16_t, pt + 4u);
                }
                done = 0;
            }
        }
        uint32_t scale_spline = *VIEW(uint32_t, *VIEW(uint32_t, fx + 0x4Cu) + 8u);
        if (scale_spline != 0u) {
            c->r[4] = scale_spline;
            c->r[5] = fx + 0x54u;
            CALL(FX_SPLINE_EVAL_ADDR);
            uint32_t sc = c->r[0];
            if (sc != 0u) {
                *EDIT(uint32_t, fx + 0x0Cu) |= 0x2000u;
                *EDIT(int16_t, fx + 0x26u) = *VIEW(int16_t, sc + 0u);
                *EDIT(int16_t, fx + 0x36u) = *VIEW(int16_t, sc + 2u);
                done = 0;
            }
        }
        if (done) {
            fx_free_particle(c, fx, tracker);
            return;
        }
    } else if ((flags & 2u) == 0u) {
        c->r[4] = fx;
        CALL(FX_INTEGRATE_VEL_ADDR);
        if (*VIEW(uint32_t, fx + 0x0Cu) & 256u) {
            int16_t floor_z = *VIEW(int16_t, fx + 0x44u);
            if (*VIEW(int16_t, fx + 0x20u) <= floor_z) {
                *EDIT(int16_t, fx + 0x20u) = floor_z;
                *EDIT(uint32_t, fx + 0x0Cu) |= 2u;
            }
        }
    }

    if (*VIEW(uint32_t, fx + 0x0Cu) & 4u) {
        fx_advance_anim_tex(c, fx, tracker);
    }

    uint32_t mat_node = *VIEW(uint32_t, fx + 0x14u);
    uint32_t mflags = *VIEW(uint32_t, mat_node + 8u);
    if (mflags & 2u) {
        SPEND(62);
        return;
    }
    *EDIT(uint32_t, mat_node + 8u) = mflags | 2u;

    uint32_t f2 = *VIEW(uint32_t, fx + 0x0Cu);
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    if ((f2 & 96u) == 96u) {
        uint32_t inst = *VIEW(uint32_t, fx + 0x4Cu);
        int16_t x0 = *VIEW(int16_t, inst + 0x58u);
        int16_t x1 = *VIEW(int16_t, inst + 0x70u);
        if ((int16_t)(x1 - x0) == 0) {
            fx_build_billboard_matrix(c, mat_node + 12u, *VIEW(uint32_t, gt + 0x64u), fx + 0x1Cu, 0);
            return;
        }
        uint32_t cam = *VIEW(uint32_t, gt + 0x64u);
        int16_t ax = (int16_t)(x0 - *VIEW(int16_t, cam + 0u));
        int16_t ay = (int16_t)(*VIEW(int16_t, inst + 0x5Au) - *VIEW(int16_t, cam + 2u));
        int16_t bx = (int16_t)(x1 - *VIEW(int16_t, cam + 0u));
        int16_t by = (int16_t)(*VIEW(int16_t, inst + 0x72u) - *VIEW(int16_t, cam + 2u));

        c->r[4] = (uint32_t)(int32_t)ay;
        c->r[5] = (uint32_t)(int32_t)ax;
        CALL(FX_ATAN2_ADDR);
        int32_t ang_a = (int32_t)c->r[0];

        c->r[4] = (uint32_t)(int32_t)by;
        c->r[5] = (uint32_t)(int32_t)bx;
        CALL(FX_ATAN2_ADDR);
        int32_t ang_b = (int32_t)c->r[0];

        int16_t ddx = (int16_t)(*VIEW(int16_t, inst + 0x58u) - *VIEW(int16_t, inst + 0x70u));
        int16_t ddy = (int16_t)(*VIEW(int16_t, inst + 0x5Au) - *VIEW(int16_t, inst + 0x72u));
        c->r[4] = (uint32_t)(((int32_t)ddx * (int32_t)ddx + (int32_t)ddy * (int32_t)ddy) << 12);
        CALL(FX_SQRT_ADDR);
        int32_t dist = (int32_t)c->r[0];

        int16_t roll = (int16_t)(-((dist * (ang_b - ang_a)) >> 12) >> 1);
        uint32_t gt2 = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        fx_build_billboard_matrix(c, *VIEW(uint32_t, fx + 0x14u) + 12u, *VIEW(uint32_t, gt2 + 0x64u), fx + 0x1Cu, roll);
        return;
    }

    if (f2 & 128u) {
        int16_t rx = (int16_t)((int32_t)(*VIEW(int8_t, fx + 0x49u)) << 2);
        int16_t ry = (int16_t)((int32_t)(*VIEW(int8_t, fx + 0x4Au)) << 2);
        int16_t rz = (int16_t)((int32_t)(*VIEW(int8_t, fx + 0x4Bu)) << 2);
        uint32_t m = mat_node + 12u;
        c->r[4] = (uint32_t)(int32_t)rx; c->r[5] = m; CALL(FX_ROT_X_ADDR);
        c->r[4] = (uint32_t)(int32_t)ry; c->r[5] = m; CALL(FX_ROT_Y_ADDR);
        c->r[4] = (uint32_t)(int32_t)rz; c->r[5] = m; CALL(FX_ROT_Z_ADDR);
        return;
    }

    fx_build_billboard_matrix(c, mat_node + 12u, *VIEW(uint32_t, gt + 0x64u), fx + 0x1Cu, 0);
}
PORT(8c07ede0) { fx_update_particle(c, c->r[4], c->r[5]); }

/* 0x8C07F180: FX_InitPoly(fx, proc_fn, mat_node, unused, face, verts, pos, vel, acc, tracker, lifetime) */
static void fx_init_poly(kr_ctx *c, uint32_t fx, uint32_t proc_fn, uint32_t mat_node,
                         uint32_t face, uint32_t verts, uint32_t pos,
                         uint32_t vel, uint32_t acc, int16_t lifetime) {
    ENTER(0x8c07f180u);
    FRAME(52);
    uint32_t v0 = (uint32_t)(*VIEW(uint16_t, face + 0u)) * 8u;
    uint32_t v1 = (uint32_t)(*VIEW(uint16_t, face + 2u)) * 8u;
    uint32_t v2 = (uint32_t)(*VIEW(uint16_t, face + 4u)) * 8u;

    *EDIT(int16_t, fx + 0x1Cu) = *VIEW(int16_t, pos + 0u);
    *EDIT(int16_t, fx + 0x1Eu) = *VIEW(int16_t, pos + 2u);
    *EDIT(int16_t, fx + 0x20u) = *VIEW(int16_t, pos + 4u);

    *EDIT(int16_t, fx + 0x24u) = *VIEW(int16_t, verts + v0 + 0u);
    *EDIT(int16_t, fx + 0x26u) = *VIEW(int16_t, verts + v0 + 2u);
    *EDIT(int16_t, fx + 0x28u) = *VIEW(int16_t, verts + v0 + 4u);

    *EDIT(int16_t, fx + 0x2Cu) = *VIEW(int16_t, verts + v1 + 0u);
    *EDIT(int16_t, fx + 0x2Eu) = *VIEW(int16_t, verts + v1 + 2u);
    *EDIT(int16_t, fx + 0x30u) = *VIEW(int16_t, verts + v1 + 4u);

    *EDIT(int16_t, fx + 0x34u) = *VIEW(int16_t, verts + v2 + 0u);
    *EDIT(int16_t, fx + 0x36u) = *VIEW(int16_t, verts + v2 + 2u);
    *EDIT(int16_t, fx + 0x38u) = *VIEW(int16_t, verts + v2 + 4u);

    uint32_t color;
    if ((*VIEW(int8_t, face + 7u) & 2) != 0) {
        *EDIT(uint32_t, fx + 0x0Cu) |= 1u;
        uint32_t tex = *VIEW(uint32_t, face + 8u);
        *EDIT(uint32_t, fx + 8u) = tex;
        color = (*VIEW(uint32_t, tex + 0x0Cu) & 0x03FFFFFFu) | 0x24000000u;
    } else {
        *EDIT(uint32_t, fx + 0x0Cu) &= ~1u;
        color = (*VIEW(uint32_t, face + 8u) & 0x03FFFFFFu) | 0x20000000u;
    }
    *EDIT(uint32_t, fx + 0x18u) = color;
    *EDIT(uint32_t, fx + 0x10u) = (proc_fn != 0u) ? proc_fn : FX_DEFAULT_PROC_ADDR;
    *EDIT(uint32_t, fx + 0x14u) = mat_node;

    if (vel != 0u) {
        *EDIT(int16_t, fx + 0x4Cu) = *VIEW(int16_t, vel + 0u);
        *EDIT(int16_t, fx + 0x4Eu) = *VIEW(int16_t, vel + 2u);
        *EDIT(int16_t, fx + 0x50u) = *VIEW(int16_t, vel + 4u);
    } else {
        *EDIT(int16_t, fx + 0x4Cu) = 0;
        *EDIT(int16_t, fx + 0x4Eu) = 0;
        *EDIT(int16_t, fx + 0x50u) = 0;
    }

    if (acc != 0u) {
        *EDIT(int16_t, fx + 0x52u) = *VIEW(int16_t, acc + 0u);
        *EDIT(int16_t, fx + 0x54u) = *VIEW(int16_t, acc + 2u);
        *EDIT(int16_t, fx + 0x56u) = *VIEW(int16_t, acc + 4u);
    } else {
        *EDIT(int16_t, fx + 0x52u) = 0;
        *EDIT(int16_t, fx + 0x54u) = 0;
        *EDIT(int16_t, fx + 0x56u) = 0;
    }

    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    fx_build_billboard_matrix(c, mat_node + 12u, *VIEW(uint32_t, gt + 0x64u), fx + 0x1Cu, 0);
    *EDIT(int16_t, fx + 0x22u) = lifetime;
}
PORT(8c07f180) {
    uint32_t sp = c->r[15];
    fx_init_poly(c, c->r[4], c->r[5], c->r[6],
                 *VIEW(uint32_t, sp + 0u),
                 *VIEW(uint32_t, sp + 4u),
                 *VIEW(uint32_t, sp + 8u),
                 *VIEW(uint32_t, sp + 12u),
                 *VIEW(uint32_t, sp + 16u),
                 (int16_t)*VIEW(uint32_t, sp + 24u));
}

/* 0x8C07F340: FX_SpawnPolyEx(...) -> spawned particle or 0 */
static uint32_t fx_spawn_poly_ex(kr_ctx *c, uint32_t model, uint32_t face, uint32_t pos,
                                 uint32_t vel, uint32_t acc, uint32_t tracker,
                                 uint32_t init_fn, uint32_t proc_fn, uint32_t mat_node,
                                 int16_t lifetime) {
    ENTER(0x8c07f340u);
    FRAME(44);
    uint32_t verts = *VIEW(uint32_t, model + 8u);
    if (mat_node == 0u) {
        mat_node = fx_alloc_matrix(c, tracker);
    }
    if (mat_node == 0u) return 0u;
    uint32_t fx = fx_alloc_particle(c, tracker);
    if (fx == 0u) return 0u;

    if (init_fn != 0u) {
        ON_STACK(28) {
            *EDIT(uint32_t, c->r[15] + 0u) = face;
            *EDIT(uint32_t, c->r[15] + 4u) = verts;
            *EDIT(uint32_t, c->r[15] + 8u) = pos;
            *EDIT(uint32_t, c->r[15] + 12u) = vel;
            *EDIT(uint32_t, c->r[15] + 16u) = acc;
            *EDIT(uint32_t, c->r[15] + 20u) = tracker;
            *EDIT(uint32_t, c->r[15] + 24u) = (uint32_t)(int32_t)lifetime;
            c->r[4] = fx;
            c->r[5] = proc_fn;
            c->r[6] = mat_node;
            c->r[7] = 0u;
            CALL(init_fn);
        }
    } else {
        ON_STACK(28) {
            *EDIT(uint32_t, c->r[15] + 0u) = face;
            *EDIT(uint32_t, c->r[15] + 4u) = verts;
            *EDIT(uint32_t, c->r[15] + 8u) = pos;
            *EDIT(uint32_t, c->r[15] + 12u) = vel;
            *EDIT(uint32_t, c->r[15] + 16u) = acc;
            *EDIT(uint32_t, c->r[15] + 20u) = tracker;
            *EDIT(uint32_t, c->r[15] + 24u) = (uint32_t)(int32_t)lifetime;
            fx_init_poly(c, fx, proc_fn, mat_node, face, verts, pos, vel, acc, lifetime);
        }
    }

    c->r[4] = tracker + 0x15010u;
    c->r[5] = fx;
    CALL(FX_LIST_ADD_ADDR);
    return fx;
}
PORT(8c07f340) {
    uint32_t sp = c->r[15];
    c->r[0] = fx_spawn_poly_ex(c, c->r[4], c->r[5], c->r[6], c->r[7],
                               *VIEW(uint32_t, sp + 0u),
                               *VIEW(uint32_t, sp + 4u),
                               *VIEW(uint32_t, sp + 8u),
                               *VIEW(uint32_t, sp + 12u),
                               *VIEW(uint32_t, sp + 16u),
                               (int16_t)*VIEW(uint32_t, sp + 20u));
}

/* 0x8C07F440: FX_SpawnPoly(...) -> spawned particle or 0 */
static uint32_t fx_spawn_poly(kr_ctx *c, uint32_t model, uint32_t face, uint32_t pos,
                              uint32_t vel, uint32_t acc, uint32_t tracker,
                              uint32_t init_fn, uint32_t proc_fn, int16_t lifetime) {
    ENTER(0x8c07f440u);
    FRAME(12);
    uint32_t res;
    ON_STACK(24) {
        *EDIT(uint32_t, c->r[15] + 0u) = acc;
        *EDIT(uint32_t, c->r[15] + 4u) = tracker;
        *EDIT(uint32_t, c->r[15] + 8u) = init_fn;
        *EDIT(uint32_t, c->r[15] + 12u) = proc_fn;
        *EDIT(uint32_t, c->r[15] + 16u) = 0u;
        *EDIT(uint32_t, c->r[15] + 20u) = (uint32_t)(int32_t)lifetime;
        res = fx_spawn_poly_ex(c, model, face, pos, vel, acc, tracker, init_fn, proc_fn, 0u, lifetime);
    }
    return res;
}
PORT(8c07f440) {
    uint32_t sp = c->r[15];
    c->r[0] = fx_spawn_poly(c, c->r[4], c->r[5], c->r[6], c->r[7],
                            *VIEW(uint32_t, sp + 0u),
                            *VIEW(uint32_t, sp + 4u),
                            *VIEW(uint32_t, sp + 8u),
                            *VIEW(uint32_t, sp + 12u),
                            (int16_t)*VIEW(uint32_t, sp + 16u));
}

/* 0x8C07F840: FX_Process(fxTracker) */
static void fx_process(kr_ctx *c, uint32_t tracker) {
    ENTER(0x8c07f840u);
    FRAME(32);
    uint32_t m = *VIEW(uint32_t, tracker + 0x5804u);
    if (m != 0u) {
        for (;;) {
            uint32_t fl = *VIEW(uint32_t, m + 8u);
            fl = (fl & 4u) ? (fl | 1u) : (fl & ~1u);
            *EDIT(uint32_t, m + 8u) = fl & ~2u;
            m = *VIEW(uint32_t, m + 4u);
            if (m == 0u) break;
            SPEND(16);
        }
    }

    uint32_t fx = *VIEW(uint32_t, tracker + 0x15014u);
    if (fx != 0u) {
        for (;;) {
            uint32_t next = *VIEW(uint32_t, fx + 4u);
            uint32_t mat = *VIEW(uint32_t, fx + 0x14u);
            *EDIT(uint32_t, mat + 8u) |= 1u;
            uint32_t proc = *VIEW(uint32_t, fx + 0x10u);
            if (proc != 0u) {
                c->r[4] = fx;
                c->r[5] = tracker;
                CALL(proc);
            }
            fx = next;
            if (fx == 0u) break;
            SPEND(14);
        }
    }

    m = *VIEW(uint32_t, tracker + 0x5804u);
    if (m != 0u) {
        for (;;) {
            uint32_t next = *VIEW(uint32_t, m + 4u);
            if ((*VIEW(uint32_t, m + 8u) & 1u) == 0u) {
                c->r[4] = m;
                CALL(FX_LIST_REMOVE_ADDR);
                c->r[4] = tracker + 0x5808u;
                c->r[5] = m;
                CALL(FX_LIST_ADD_ADDR);
                c->r[4] = 3u;
                c->r[5] = (uint32_t)-1;
                CALL(FX_DEBUG_STAT_ADD_ADDR);
            }
            m = next;
            if (m == 0u) break;
            SPEND(21);
        }
    }
}
PORT(8c07f840) { fx_process(c, c->r[4]); }

/* 0x8C07F920: FX_Draw(fxTracker, gameTracker, ot) */
static void fx_draw(kr_ctx *c, uint32_t tracker, uint32_t gt, uint32_t ot) {
    ENTER(0x8c07f920u);
    FRAME(132);
    uint32_t cam_mat = *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x64u) + 0x68u);
    uint32_t pool = *VIEW(uint32_t, gt + 0x74u);
    uint32_t prim = *VIEW(uint32_t, pool + 4u);
    uint32_t fx = *VIEW(uint32_t, tracker + 0x15014u);
    if (fx == 0u) {
        *EDIT(uint32_t, pool + 4u) = prim;
        return;
    }

    for (;;) {
        if (prim + 44u >= *VIEW(uint32_t, pool + 8u)) break;

        uint32_t next_fx = *VIEW(uint32_t, fx + 4u);
        uint32_t flags = *VIEW(uint32_t, fx + 0x0Cu);
        if ((flags & 16u) == 0u) {
            if (flags & 32u) {
                fx_update_particle(c, fx, tracker);
                if (*VIEW(uint32_t, fx + 0x0Cu) & 16u) goto next_item;
            }

            uint32_t mat_node = *VIEW(uint32_t, fx + 0x14u);
            *EDIT(int32_t, mat_node + 0x20u) = (int32_t)(*VIEW(int16_t, fx + 0x1Cu));
            *EDIT(int32_t, mat_node + 0x24u) = (int32_t)(*VIEW(int16_t, fx + 0x1Eu));
            *EDIT(int32_t, mat_node + 0x28u) = (int32_t)(*VIEW(int16_t, fx + 0x20u));

            /* Compose camera matrix * particle matrix in GTE scratchpad */
            b2_gte_load_rt(cam_mat);

            b2_gte_set_v(B2_GTE_IR_ADDR,
                         *VIEW(int16_t, mat_node + 0x0Cu),
                         *VIEW(int16_t, mat_node + 0x12u),
                         *VIEW(int16_t, mat_node + 0x18u));
            CALL(B2_GTE_MVMVA_IR);
            *EDIT(int16_t, B2_GTE_SCRATCH_M + 0x00u) = *VIEW(int16_t, B2_GTE_IR_ADDR + 0u);
            *EDIT(int16_t, B2_GTE_SCRATCH_M + 0x06u) = *VIEW(int16_t, B2_GTE_IR_ADDR + 2u);
            *EDIT(int16_t, B2_GTE_SCRATCH_M + 0x0Cu) = *VIEW(int16_t, B2_GTE_IR_ADDR + 4u);

            b2_gte_set_v(B2_GTE_IR_ADDR,
                         *VIEW(int16_t, mat_node + 0x0Eu),
                         *VIEW(int16_t, mat_node + 0x14u),
                         *VIEW(int16_t, mat_node + 0x1Au));
            CALL(B2_GTE_MVMVA_IR);
            *EDIT(int16_t, B2_GTE_SCRATCH_M + 0x02u) = *VIEW(int16_t, B2_GTE_IR_ADDR + 0u);
            *EDIT(int16_t, B2_GTE_SCRATCH_M + 0x08u) = *VIEW(int16_t, B2_GTE_IR_ADDR + 2u);
            *EDIT(int16_t, B2_GTE_SCRATCH_M + 0x0Eu) = *VIEW(int16_t, B2_GTE_IR_ADDR + 4u);

            b2_gte_set_v(B2_GTE_IR_ADDR,
                         *VIEW(int16_t, mat_node + 0x10u),
                         *VIEW(int16_t, mat_node + 0x16u),
                         *VIEW(int16_t, mat_node + 0x1Cu));
            CALL(B2_GTE_MVMVA_IR);
            *EDIT(int16_t, B2_GTE_SCRATCH_M + 0x04u) = *VIEW(int16_t, B2_GTE_IR_ADDR + 0u);
            *EDIT(int16_t, B2_GTE_SCRATCH_M + 0x0Au) = *VIEW(int16_t, B2_GTE_IR_ADDR + 2u);
            *EDIT(int16_t, B2_GTE_SCRATCH_M + 0x10u) = *VIEW(int16_t, B2_GTE_IR_ADDR + 4u);

            b2_gte_load_tr(cam_mat + 0x14u);
            *EDIT(int32_t, B2_GTE_IN_T_ADDR + 0x00u) = *VIEW(int32_t, mat_node + 0x20u);
            *EDIT(int32_t, B2_GTE_IN_T_ADDR + 0x04u) = *VIEW(int32_t, mat_node + 0x24u);
            *EDIT(int32_t, B2_GTE_IN_T_ADDR + 0x08u) = *VIEW(int32_t, mat_node + 0x28u);
            *EDIT(int32_t, B2_GTE_IN_T_ADDR + 0x0Cu) = *VIEW(int32_t, mat_node + 0x2Cu);
            CALL(B2_GTE_TRANS_MUL);

            *EDIT(int32_t, B2_GTE_SCRATCH_T + 0x00u) = *VIEW(int32_t, B2_GTE_OUT_T_ADDR + 0x00u);
            *EDIT(int32_t, B2_GTE_SCRATCH_T + 0x04u) = *VIEW(int32_t, B2_GTE_OUT_T_ADDR + 0x04u);
            *EDIT(int32_t, B2_GTE_SCRATCH_T + 0x08u) = *VIEW(int32_t, B2_GTE_OUT_T_ADDR + 0x08u);

            b2_gte_load_rt(B2_GTE_SCRATCH_M);
            b2_gte_load_tr(B2_GTE_SCRATCH_T);

            uint32_t f_cur = *VIEW(uint32_t, fx + 0x0Cu);
            if ((f_cur & 0x12000u) == 0u) {
                b2_gte_set_v(B2_GTE_V0_ADDR, *VIEW(int16_t, fx + 0x24u), *VIEW(int16_t, fx + 0x26u), *VIEW(int16_t, fx + 0x28u));
                b2_gte_set_v(B2_GTE_V1_ADDR, *VIEW(int16_t, fx + 0x2Cu), *VIEW(int16_t, fx + 0x2Eu), *VIEW(int16_t, fx + 0x30u));
                b2_gte_set_v(B2_GTE_V2_ADDR, *VIEW(int16_t, fx + 0x34u), *VIEW(int16_t, fx + 0x36u), *VIEW(int16_t, fx + 0x38u));
            } else if (f_cur & 0x2000u) {
                int16_t sx = *VIEW(int16_t, fx + 0x26u);
                int16_t sz = *VIEW(int16_t, fx + 0x36u);
                b2_gte_set_v(B2_GTE_V0_ADDR, (int16_t)((*VIEW(int16_t, fx + 0x24u) * sx) >> 12), 0, (int16_t)((*VIEW(int16_t, fx + 0x28u) * sz) >> 12));
                b2_gte_set_v(B2_GTE_V1_ADDR, (int16_t)((*VIEW(int16_t, fx + 0x2Cu) * sx) >> 12), 0, (int16_t)((*VIEW(int16_t, fx + 0x30u) * sz) >> 12));
                b2_gte_set_v(B2_GTE_V2_ADDR, (int16_t)((*VIEW(int16_t, fx + 0x34u) * sx) >> 12), 0, (int16_t)((*VIEW(int16_t, fx + 0x38u) * sz) >> 12));
            } else {
                int16_t sx = *VIEW(int16_t, fx + 0x28u);
                int16_t sy = *VIEW(int16_t, fx + 0x38u);
                b2_gte_set_v(B2_GTE_V0_ADDR, (int16_t)((*VIEW(int16_t, fx + 0x24u) * sx) >> 12), (int16_t)((*VIEW(int16_t, fx + 0x26u) * sy) >> 12), 0);
                b2_gte_set_v(B2_GTE_V1_ADDR, (int16_t)((*VIEW(int16_t, fx + 0x2Cu) * sx) >> 12), (int16_t)((*VIEW(int16_t, fx + 0x2Eu) * sy) >> 12), 0);
                b2_gte_set_v(B2_GTE_V2_ADDR, (int16_t)((*VIEW(int16_t, fx + 0x34u) * sx) >> 12), (int16_t)((*VIEW(int16_t, fx + 0x36u) * sy) >> 12), 0);
            }

            CALL(B2_GTE_RTPT);

            uint32_t sxy0 = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
            uint32_t sxy1 = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);
            uint32_t sxy2 = *VIEW(uint32_t, B2_GTE_SXY2_ADDR);
            if (((sxy1 & 0x80008000u) & sxy0 & sxy2) != 0u) goto next_item;
            if (*VIEW(uint32_t, B2_GTE_FLAG_ADDR) != 0u) goto next_item;
            if ((((0x01E00280u - sxy0) & ((0x01E00280u - sxy1) & 0x80008000u)) & (0x01E00280u - sxy2)) != 0u) goto next_item;

            uint32_t ff = *VIEW(uint32_t, fx + 0x0Cu);
            if (ff & 1u) {
                uint32_t tex = (ff & 2052u) ? (fx + 0x60u) : *VIEW(uint32_t, fx + 8u);
                uint32_t gt_now = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
                int32_t shift = *VIEW(int32_t, gt_now + 0x2Cu);
                int32_t otz;
                if (ff & 0x4000u) {
                    int32_t z1 = *VIEW(int32_t, B2_GTE_SZ1_ADDR);
                    int32_t z2 = *VIEW(int32_t, B2_GTE_SZ2_ADDR);
                    int32_t z3 = *VIEW(int32_t, B2_GTE_SZ3_ADDR);
                    int32_t zm = (z1 > z2) ? z1 : z2;
                    otz = (z3 >= zm) ? z3 : zm;
                } else {
                    otz = *VIEW(int32_t, B2_GTE_SZ1_ADDR);
                }
                otz = (int32_t)kr_shad((uint32_t)otz, (uint32_t)(-shift));
                if (ff & 0x8000u) otz -= 20;
                if (otz <= 0 || otz >= *VIEW(int32_t, gt_now + 0x28u)) goto next_item;

                if (ff & 8u) {
                    /* Textured quad */
                    *EDIT(uint32_t, prim + 0x0Cu) = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
                    *EDIT(uint32_t, prim + 0x14u) = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);
                    *EDIT(uint32_t, prim + 0x1Cu) = *VIEW(uint32_t, B2_GTE_SXY2_ADDR);

                    uint32_t fq = *VIEW(uint32_t, fx + 0x0Cu);
                    if ((fq & 0x12000u) == 0u) {
                        b2_gte_set_v(B2_GTE_V0_ADDR, *VIEW(int16_t, fx + 0x3Cu), *VIEW(int16_t, fx + 0x3Eu), *VIEW(int16_t, fx + 0x40u));
                    } else if (fq & 0x2000u) {
                        int16_t sx = *VIEW(int16_t, fx + 0x26u);
                        int16_t sz = *VIEW(int16_t, fx + 0x36u);
                        b2_gte_set_v(B2_GTE_V0_ADDR, (int16_t)((*VIEW(int16_t, fx + 0x3Cu) * sx) >> 12), 0, (int16_t)((*VIEW(int16_t, fx + 0x40u) * sz) >> 12));
                    } else {
                        int16_t sx = *VIEW(int16_t, fx + 0x28u);
                        int16_t sy = *VIEW(int16_t, fx + 0x38u);
                        b2_gte_set_v(B2_GTE_V0_ADDR, (int16_t)((*VIEW(int16_t, fx + 0x3Cu) * sx) >> 12), (int16_t)((*VIEW(int16_t, fx + 0x3Eu) * sy) >> 12), 0);
                    }
                    CALL(B2_GTE_RTPS);

                    uint8_t u0 = *VIEW(uint8_t, tex + 0u), u1 = *VIEW(uint8_t, tex + 4u), u2 = *VIEW(uint8_t, tex + 8u);
                    uint8_t v0 = *VIEW(uint8_t, tex + 1u), v1 = *VIEW(uint8_t, tex + 5u), v2 = *VIEW(uint8_t, tex + 9u);
                    uint8_t umin = (u0 < u1) ? ((u2 > u0) ? u0 : u2) : ((u2 > u1) ? u1 : u2);
                    uint8_t umax = (u0 > u1) ? ((u2 >= u0) ? u2 : u0) : ((u2 >= u1) ? u2 : u1);
                    uint8_t vmin = (v0 < v1) ? ((v2 > v0) ? v0 : v2) : ((v2 > v1) ? v1 : v2);
                    uint8_t vmax = (v0 > v1) ? ((v2 >= v0) ? v2 : v0) : ((v2 >= v1) ? v2 : v1);

                    uint8_t *p = (uint8_t *)kr_port_edit(prim, 44u);
                    p[0x10u] = umin;
                    p[0x11u] = vmin;
                    p[0x18u] = umax;
                    p[0x19u] = vmin;
                    p[0x20u] = umin;
                    p[0x21u] = vmax;
                    p[0x28u] = umax;
                    p[0x29u] = vmax;
                    *EDIT(int16_t, prim + 0x12u) = *VIEW(int16_t, tex + 2u);
                    *EDIT(int16_t, prim + 0x1Au) = *VIEW(int16_t, tex + 6u);
                    *EDIT(uint32_t, prim + 0x24u) = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
                    if (*VIEW(uint32_t, fx + 0x0Cu) & 0x1000u) {
                        uint8_t tmp = p[0x10u]; p[0x10u] = p[0x18u]; p[0x18u] = tmp;
                        tmp = p[0x20u]; p[0x20u] = p[0x28u]; p[0x28u] = tmp;
                    }
                    *EDIT(uint32_t, prim + 8u) = *VIEW(uint32_t, fx + 0x18u);
                    b2_dc_submit_prim(c, prim);
                    b2_ot_link(ot + ((uint32_t)otz << 3), prim, 44u);
                    *EDIT(uint32_t, pool + 0u) += 1u;
                    prim += 44u;
                } else {
                    /* Textured triangle */
                    *EDIT(uint32_t, prim + 0x0Cu) = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
                    *EDIT(uint32_t, prim + 0x14u) = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);
                    *EDIT(uint32_t, prim + 0x1Cu) = *VIEW(uint32_t, B2_GTE_SXY2_ADDR);
                    *EDIT(uint32_t, prim + 0x10u) = *VIEW(uint32_t, tex + 0u);
                    *EDIT(uint32_t, prim + 0x18u) = *VIEW(uint32_t, tex + 4u);
                    *EDIT(uint32_t, prim + 0x20u) = *VIEW(uint32_t, tex + 8u);
                    if (*VIEW(uint32_t, fx + 0x0Cu) & 0x1000u) {
                        uint8_t u0 = *VIEW(uint8_t, tex + 0u);
                        uint8_t u1 = *VIEW(uint8_t, tex + 4u);
                        uint8_t u2 = *VIEW(uint8_t, tex + 8u);
                        uint8_t umin = (u0 < u1) ? ((u0 < u2) ? u0 : u2) : ((u1 < u2) ? u1 : u2);
                        uint8_t umax = (u0 > u1) ? ((u0 > u2) ? u0 : u2) : ((u1 > u2) ? u1 : u2);
                        *EDIT(uint8_t, prim + 0x10u) = (u0 == umin) ? umax : umin;
                        *EDIT(uint8_t, prim + 0x18u) = (u1 == umin) ? umax : umin;
                        *EDIT(uint8_t, prim + 0x20u) = (u2 == umin) ? umax : umin;
                    }
                    *EDIT(uint32_t, prim + 8u) = *VIEW(uint32_t, fx + 0x18u);
                    b2_dc_submit_prim(c, prim);
                    b2_ot_link(ot + ((uint32_t)otz << 3), prim, 36u);
                    *EDIT(uint32_t, pool + 0u) += 1u;
                    prim += 36u;
                }
            } else {
                /* Untextured triangle / ribbon / gouraud */
                uint32_t gt_now = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
                int32_t otz = (int32_t)kr_shad(*VIEW(uint32_t, B2_GTE_SZ1_ADDR),
                                               (uint32_t)(-*VIEW(int32_t, gt_now + 0x2Cu)));
                if (otz <= 0) {
                    SPEND(33);
                    goto next_item;
                }
                if (otz >= *VIEW(int32_t, gt_now + 0x28u)) {
                    SPEND(37);
                    goto next_item;
                }
                if (ff & 0x20000u) {
                    *EDIT(uint32_t, prim + 0x0Cu) = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
                    *EDIT(uint32_t, prim + 0x10u) = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);
                    *EDIT(uint32_t, prim + 0x14u) = *VIEW(uint32_t, B2_GTE_SXY2_ADDR);
                    *EDIT(uint32_t, prim + 8u) = *VIEW(uint32_t, fx + 0x18u);
                    *EDIT(uint8_t, prim + 0x0Bu) = 72u;
                    *EDIT(uint32_t, prim + 0x18u) = 0x55555555u;
                    b2_dc_submit_prim(c, prim);
                    b2_ot_link(ot + ((uint32_t)otz << 3), prim, 28u);
                    *EDIT(uint32_t, pool + 0u) += 1u;
                    prim += 28u;
                } else {
                    *EDIT(uint32_t, prim + 8u) = *VIEW(uint32_t, fx + 0x18u);
                    if ((*VIEW(int8_t, prim + 0x0Bu) & 48) == 48) {
                        *EDIT(uint32_t, prim + 0x0Cu) = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
                        *EDIT(uint32_t, prim + 0x14u) = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);
                        *EDIT(uint32_t, prim + 0x1Cu) = *VIEW(uint32_t, B2_GTE_SXY2_ADDR);
                        b2_dc_submit_prim(c, prim);
                        b2_ot_link(ot + ((uint32_t)otz << 3), prim, 32u);
                        *EDIT(uint32_t, pool + 0u) += 1u;
                        prim += 32u;
                    } else {
                        *EDIT(uint32_t, prim + 0x0Cu) = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
                        *EDIT(uint32_t, prim + 0x10u) = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);
                        *EDIT(uint32_t, prim + 0x14u) = *VIEW(uint32_t, B2_GTE_SXY2_ADDR);
                        b2_dc_submit_prim(c, prim);
                        b2_ot_link(ot + ((uint32_t)otz << 3), prim, 24u);
                        *EDIT(uint32_t, pool + 0u) += 1u;
                        prim += 24u;
                    }
                }
            }
        }

    next_item:
        fx = next_fx;
        if (fx == 0u) break;
        SPEND(1419);
    }

    *EDIT(uint32_t, pool + 4u) = prim;
}
PORT(8c07f920) { fx_draw(c, c->r[4], c->r[5], c->r[6]); }
