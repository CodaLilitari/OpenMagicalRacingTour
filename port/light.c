/* OpenMagicalRacingTour's port: lighting, drop shadows, fog/depth-cue tables (0x8C08D7E0..0x8C08E700).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "mrt_port.h"

#define GTE_MUL_MAT_VEC         0x8C05FF20u
#define GTE_TRANS_VEC           0x8C0600C0u
#define ROT_MATRIX_FN           0x8C062800u
#define SCALE_MATRIX_FN         0x8C062900u
#define BBOX_VISIBLE_FN         0x8C0703E0u
#define MATH3D_ATAN2_APPROX     0x8C08E9A0u
#define MATH3D_SQRT_FN          0x8C08EDE0u
#define PIPE3D_XFORM_VERTS      0x8C094EC0u
#define LIST_INSERT_FN          0x8C0B4F40u
#define LIST_REMOVE_FN          0x8C0B4F60u
#define LIST_APPEND_FN          0x8C0B5060u
#define COLLIDE_RAYCAST_FN      0x8C0C0D80u

#define AMB_FLT_R               0x8C0100D0u
#define AMB_FLT_G               0x8C0100D4u
#define AMB_FLT_B               0x8C0100D8u
#define SHADOW_OBJ_A            0x8C13D2A8u
#define SHADOW_OBJ_B            0x8C13D2B0u
#define SHADOW_OBJ_C            0x8C13D2B8u
#define SHADOW_OBJ_D            0x8C13D368u
#define FOG_LAST_NEAR           0x8C13D270u
#define FOG_LAST_FAR            0x8C13D274u
#define SCRATCH_MAT_ADDR        0x8C1A819Cu
#define SCRATCH_VERTS_ADDR      0x8C1A81BCu
#define AMB_INT_G               0x8C1A8940u
#define LIGHT_DIR_MAT           0x8C1A8948u
#define GTE_ROT_MAT             0x8C1A89A0u
#define GTE_VEC_IN              0x8C1A89C0u
#define FOG_OFFSET_ADDR         0x8C1A89DCu
#define AMB_INT_R               0x8C1A89F4u
#define AMB_INT_B               0x8C1A8CCCu
#define GTE_TRANS_IN            0x8C1A8D40u
#define FOG_SCALE_ADDR          0x8C1A8D4Cu
#define LIGHT_COL_MAT           0x8C1A9554u
#define GTE_TRANS_OUT           0x8C1A957Cu
#define GTE_VEC4_IN             0x8C1A95C8u
#define AMB_RGBA_CACHE          0x8C1CF734u

static uint32_t gt_ptr(kr_ctx *c) {
    (void)c;
    return *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
}

static int32_t light_octant_div8(int16_t x, int16_t y, int16_t z) {
    int16_t a = (int16_t)(x < 0 ? -x : x);
    int16_t b = (int16_t)(y < 0 ? -y : y);
    int16_t c = (int16_t)(z < 0 ? -z : z);
    int16_t lo = a, mid = b, hi = c;
    if (lo > mid) { int16_t t = lo; lo = mid; mid = t; }
    if (mid > hi) { int16_t t = mid; mid = hi; hi = t; }
    if (lo > mid) { int16_t t = lo; lo = mid; mid = t; }
    int32_t sum = (int32_t)hi * 30 + (int32_t)mid * 12 + (int32_t)lo * 9;
    return (sum < 0 ? (sum + 7) : sum) >> 3;
}

/* 0x8C08D1C0: LIGHT_InstanceMatrix — compute instance-space light direction & color matrices */
PORT(8c08d1c0) {
    ENTER(0x8c08d1c0u);
    uint32_t inst = c->r[4];
    uint32_t imat = *VIEW(uint32_t, inst + 0x30u);
    if (imat == 0u) return;
    if ((*VIEW(uint32_t, *VIEW(uint32_t, inst + 0x1Cu)) & 0x40000040u) != 0u) return;

    FRAME(64);
    uint32_t sp = c->r[15];
    uint32_t scale_vec = sp;
    uint32_t col_mat = sp + 16u;
    uint32_t gt = gt_ptr(c);
    uint32_t shadow_scale = *VIEW(uint32_t, gt + 0x180CCu);
    *EDIT(uint32_t, scale_vec + 0u) = shadow_scale;
    *EDIT(uint32_t, scale_vec + 4u) = shadow_scale;
    *EDIT(uint32_t, scale_vec + 8u) = shadow_scale;

    uint32_t grp = *VIEW(uint32_t, *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x60u) + 4u) + 8u) +
                   ((uint32_t)(int32_t)*VIEW(int16_t, inst + 0x8Eu) << 6);
    uint32_t dlight = *VIEW(uint32_t, inst + 0xDCu);

    if (dlight != 0u) {
        int16_t inten = *VIEW(int16_t, inst + 0xE6u);
        *EDIT(int16_t, GTE_ROT_MAT + 0u)  = *VIEW(int16_t, grp + 0u);
        *EDIT(int16_t, GTE_ROT_MAT + 2u)  = *VIEW(int16_t, grp + 2u);
        *EDIT(int16_t, GTE_ROT_MAT + 4u)  = *VIEW(int16_t, grp + 4u);
        *EDIT(int16_t, GTE_ROT_MAT + 6u)  = *VIEW(int16_t, grp + 6u);
        *EDIT(int16_t, GTE_ROT_MAT + 8u)  = *VIEW(int16_t, grp + 8u);
        *EDIT(int16_t, GTE_ROT_MAT + 10u) = *VIEW(int16_t, grp + 10u);
        *EDIT(int16_t, GTE_ROT_MAT + 12u) = (int16_t)(((int32_t)*VIEW(int16_t, inst + 0xE0u) * inten) >> 12);
        *EDIT(int16_t, GTE_ROT_MAT + 14u) = (int16_t)(((int32_t)*VIEW(int16_t, inst + 0xE2u) * inten) >> 12);
        *EDIT(int16_t, GTE_ROT_MAT + 16u) = (int16_t)(((int32_t)*VIEW(int16_t, inst + 0xE4u) * inten) >> 12);
    } else {
        for (uint32_t i = 0; i < 9u; i++) {
            *EDIT(int16_t, GTE_ROT_MAT + (i << 1)) = *VIEW(int16_t, grp + (i << 1));
        }
    }

    int16_t out[9];
    for (uint32_t col = 0; col < 3u; col++) {
        *EDIT(int16_t, GTE_VEC_IN + 0u) = *VIEW(int16_t, imat + (col << 1));
        *EDIT(int16_t, GTE_VEC_IN + 2u) = *VIEW(int16_t, imat + 6u + (col << 1));
        *EDIT(int16_t, GTE_VEC_IN + 4u) = *VIEW(int16_t, imat + 12u + (col << 1));
        CALL(GTE_MUL_MAT_VEC);
        out[col]      = *VIEW(int16_t, GTE_VEC_IN + 0u);
        out[3u + col] = *VIEW(int16_t, GTE_VEC_IN + 2u);
        out[6u + col] = *VIEW(int16_t, GTE_VEC_IN + 4u);
    }
    for (uint32_t i = 0; i < 9u; i++) {
        *EDIT(int16_t, LIGHT_DIR_MAT + (i << 1)) = out[i];
    }

    if (dlight != 0u) {
        *EDIT(int16_t, col_mat + 0u)  = *VIEW(int16_t, grp + 0x20u);
        *EDIT(int16_t, col_mat + 2u)  = *VIEW(int16_t, grp + 0x22u);
        *EDIT(int16_t, col_mat + 4u)  = (int16_t)((uint32_t)*VIEW(uint8_t, dlight + 8u) << 4);
        *EDIT(int16_t, col_mat + 6u)  = *VIEW(int16_t, grp + 0x26u);
        *EDIT(int16_t, col_mat + 8u)  = *VIEW(int16_t, grp + 0x28u);
        *EDIT(int16_t, col_mat + 10u) = (int16_t)((uint32_t)*VIEW(uint8_t, dlight + 9u) << 4);
        *EDIT(int16_t, col_mat + 12u) = *VIEW(int16_t, grp + 0x2Cu);
        *EDIT(int16_t, col_mat + 14u) = *VIEW(int16_t, grp + 0x2Eu);
        *EDIT(int16_t, col_mat + 16u) = (int16_t)((uint32_t)*VIEW(uint8_t, dlight + 10u) << 4);
        if ((*VIEW(uint32_t, inst + 0x10u) & 0x00200000u) != 0u) {
            c->r[4] = col_mat;
            c->r[5] = scale_vec;
            CALL(SCALE_MATRIX_FN);
        }
        for (uint32_t i = 0; i < 9u; i++) {
            *EDIT(int16_t, LIGHT_COL_MAT + (i << 1)) = *VIEW(int16_t, col_mat + (i << 1));
        }
    } else if ((*VIEW(uint32_t, inst + 0x10u) & 0x00200000u) != 0u) {
        for (uint32_t i = 0; i < 9u; i++) {
            *EDIT(int16_t, col_mat + (i << 1)) = *VIEW(int16_t, grp + 0x20u + (i << 1));
        }
        c->r[4] = col_mat;
        c->r[5] = scale_vec;
        CALL(SCALE_MATRIX_FN);
        for (uint32_t i = 0; i < 9u; i++) {
            *EDIT(int16_t, LIGHT_COL_MAT + (i << 1)) = *VIEW(int16_t, col_mat + (i << 1));
        }
    } else {
        for (uint32_t i = 0; i < 9u; i++) {
            *EDIT(int16_t, LIGHT_COL_MAT + (i << 1)) = *VIEW(int16_t, grp + 0x20u + (i << 1));
        }
    }
}

/* 0x8C08D7E0: upload level directional light direction & color 3x3 matrices to GTE shadow state */
PORT(8c08d7e0) {
    ENTER(0x8c08d7e0u);
    uint32_t gt = c->r[4];
    uint32_t src = *VIEW(uint32_t, *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x60u) + 4u) + 8u);
    for (uint32_t i = 0; i < 9u; i++) {
        *EDIT(int16_t, LIGHT_DIR_MAT + (i << 1)) = *VIEW(int16_t, src + (i << 1));
    }
    for (uint32_t i = 0; i < 9u; i++) {
        *EDIT(int16_t, LIGHT_COL_MAT + (i << 1)) = *VIEW(int16_t, src + 0x20u + (i << 1));
    }
}

/* 0x8C08D880: LIGHT_SetLevelAmbientLight(level) */
PORT(8c08d880) {
    ENTER(0x8c08d880u);
    uint32_t src = *VIEW(uint32_t, c->r[4] + 4u);
    uint8_t r = *VIEW(uint8_t, src + 0u);
    uint8_t g = *VIEW(uint8_t, src + 1u);
    uint8_t b = *VIEW(uint8_t, src + 2u);
    uint8_t a = *VIEW(uint8_t, src + 3u);
    *EDIT(uint32_t, AMB_INT_R) = ((uint32_t)(r >> 1)) << 4;
    *EDIT(uint32_t, AMB_INT_G) = ((uint32_t)(g >> 1)) << 4;
    *EDIT(uint32_t, AMB_INT_B) = ((uint32_t)(b >> 1)) << 4;
    const float inv256 = 1.0f / 256.0f;
    *EDIT(float, AMB_FLT_R) = (float)(int32_t)(r >> 1) * inv256;
    *EDIT(float, AMB_FLT_G) = (float)(int32_t)(g >> 1) * inv256;
    *EDIT(float, AMB_FLT_B) = (float)(int32_t)(b >> 1) * inv256;
    *EDIT(uint8_t, AMB_RGBA_CACHE + 0u) = r;
    *EDIT(uint8_t, AMB_RGBA_CACHE + 1u) = g;
    *EDIT(uint8_t, AMB_RGBA_CACHE + 2u) = b;
    *EDIT(uint8_t, AMB_RGBA_CACHE + 3u) = a;
}

/* 0x8C08D940: restore ambient light registers from cached level ambient RGBA */
PORT(8c08d940) {
    ENTER(0x8c08d940u);
    uint8_t r = *VIEW(uint8_t, AMB_RGBA_CACHE + 0u);
    uint8_t g = *VIEW(uint8_t, AMB_RGBA_CACHE + 1u);
    uint8_t b = *VIEW(uint8_t, AMB_RGBA_CACHE + 2u);
    *EDIT(uint32_t, AMB_INT_R) = ((uint32_t)(r >> 1)) << 4;
    *EDIT(uint32_t, AMB_INT_G) = ((uint32_t)(g >> 1)) << 4;
    *EDIT(uint32_t, AMB_INT_B) = ((uint32_t)(b >> 1)) << 4;
    const float inv256 = 1.0f / 256.0f;
    *EDIT(float, AMB_FLT_R) = (float)(int32_t)(r >> 1) * inv256;
    *EDIT(float, AMB_FLT_G) = (float)(int32_t)(g >> 1) * inv256;
    *EDIT(float, AMB_FLT_B) = (float)(int32_t)(b >> 1) * inv256;
}

/* 0x8C08D9E0: project and draw instance drop shadow aligned to ground normal */
PORT(8c08d9e0) {
    ENTER(0x8c08d9e0u);
    uint32_t cam_mat = c->r[4], inst = c->r[5], prim = c->r[6], ot = c->r[7];
    uint32_t obj = *VIEW(uint32_t, inst + 0x1Cu);
    uint32_t oflags2 = *VIEW(uint32_t, obj + 4u);
    uint32_t shadow_obj;
    if ((oflags2 & 0x2000u) != 0u)      shadow_obj = *VIEW(uint32_t, SHADOW_OBJ_A);
    else if ((oflags2 & 0x4000u) != 0u) shadow_obj = *VIEW(uint32_t, SHADOW_OBJ_D);
    else if ((*VIEW(uint32_t, obj) & 512u) != 0u) shadow_obj = *VIEW(uint32_t, SHADOW_OBJ_C);
    else                                shadow_obj = *VIEW(uint32_t, SHADOW_OBJ_B);
    if (*VIEW(int16_t, inst + 0xB0u) != 0) shadow_obj = *VIEW(uint32_t, SHADOW_OBJ_B);
    if (shadow_obj == 0u) return;
    if (*VIEW(uint32_t, inst + 0xE8u) == 0u && *VIEW(int16_t, inst + 0xECu) == 0) return;
    uint32_t smodel = *VIEW(uint32_t, *VIEW(uint32_t, shadow_obj + 0x10u));
    if (*VIEW(int16_t, inst + 0xECu) <= *VIEW(int16_t, inst + 0x5Cu) - 1280) return;

    FRAME(112);
    uint32_t sp = c->r[15];
    uint32_t rot_vec = sp + 12u;
    uint32_t local_mat = sp + 20u;
    uint32_t world_mat = sp + 52u;
    uint32_t scale_vec = sp + 84u;

    c->r[4] = (uint32_t)(int32_t)*VIEW(int16_t, inst + 0xC2u);
    c->r[5] = (uint32_t)(int32_t)*VIEW(int16_t, inst + 0xC4u);
    CALL(MATH3D_ATAN2_APPROX);
    *EDIT(int16_t, rot_vec + 0u) = (int16_t)-(int32_t)c->r[0];

    int32_t nx = *VIEW(int16_t, inst + 0xC0u);
    c->r[4] = (uint32_t)((0x1000000 - nx * nx) >> 12);
    CALL(MATH3D_SQRT_FN);
    c->r[4] = (uint32_t)nx;
    c->r[5] = c->r[0];
    CALL(MATH3D_ATAN2_APPROX);
    *EDIT(int16_t, rot_vec + 2u) = (int16_t)c->r[0];
    *EDIT(int16_t, rot_vec + 4u) = *VIEW(int16_t, inst + 0x64u);

    c->r[4] = rot_vec;
    c->r[5] = local_mat;
    CALL(ROT_MATRIX_FN);

    for (uint32_t i = 0; i < 9u; i++) {
        *EDIT(int16_t, GTE_ROT_MAT + (i << 1)) = *VIEW(int16_t, cam_mat + (i << 1));
    }
    for (uint32_t col = 0; col < 3u; col++) {
        *EDIT(int16_t, GTE_VEC_IN + 0u) = *VIEW(int16_t, local_mat + (col << 1));
        *EDIT(int16_t, GTE_VEC_IN + 2u) = *VIEW(int16_t, local_mat + 6u + (col << 1));
        *EDIT(int16_t, GTE_VEC_IN + 4u) = *VIEW(int16_t, local_mat + 12u + (col << 1));
        CALL(GTE_MUL_MAT_VEC);
        *EDIT(int16_t, world_mat + (col << 1)) = *VIEW(int16_t, GTE_VEC_IN + 0u);
        *EDIT(int16_t, world_mat + 6u + (col << 1)) = *VIEW(int16_t, GTE_VEC_IN + 2u);
        *EDIT(int16_t, world_mat + 12u + (col << 1)) = *VIEW(int16_t, GTE_VEC_IN + 4u);
    }

    *EDIT(uint32_t, GTE_TRANS_IN + 0u) = *VIEW(uint32_t, cam_mat + 0x14u);
    *EDIT(uint32_t, GTE_TRANS_IN + 4u) = *VIEW(uint32_t, cam_mat + 0x18u);
    *EDIT(uint32_t, GTE_TRANS_IN + 8u) = *VIEW(uint32_t, cam_mat + 0x1Cu);
    *EDIT(int32_t,  GTE_VEC4_IN + 0u)  = *VIEW(int16_t, inst + 0xE8u);
    *EDIT(int32_t,  GTE_VEC4_IN + 4u)  = *VIEW(int16_t, inst + 0xEAu);
    *EDIT(int32_t,  GTE_VEC4_IN + 8u)  = *VIEW(int16_t, inst + 0xECu);
    *EDIT(uint32_t, GTE_VEC4_IN + 12u) = *VIEW(uint32_t, world_mat);
    CALL(GTE_TRANS_VEC);
    *EDIT(uint32_t, world_mat + 0x14u) = *VIEW(uint32_t, GTE_TRANS_OUT + 0u);
    *EDIT(uint32_t, world_mat + 0x18u) = *VIEW(uint32_t, GTE_TRANS_OUT + 4u);
    *EDIT(uint32_t, world_mat + 0x1Cu) = *VIEW(uint32_t, GTE_TRANS_OUT + 8u);

    uint32_t inst_obj = *VIEW(uint32_t, inst + 0x1Cu);
    uint32_t imodel = *VIEW(uint32_t, *VIEW(uint32_t, inst_obj + 0x10u) + ((uint32_t)(int32_t)*VIEW(int16_t, inst + 0xA2u) << 2));
    uint32_t rad12 = (uint32_t)((int32_t)*VIEW(int16_t, imodel + 0x26u) << 12);
    uint32_t rad_scaled = (uint32_t)(((uint64_t)rad12 * 0x88888889ULL) >> 32) >> 7;
    int32_t dz12 = (*VIEW(int16_t, inst + 0x5Cu) - *VIEW(int16_t, inst + 0xECu)) << 12;
    int32_t hi = (int32_t)(((int64_t)dz12 * (int64_t)0x66666667) >> 32);
    int32_t fade = 0x1000 - ((hi >> 9) - (dz12 < 0 ? -1 : 0));
    uint32_t sc = (rad_scaled * (uint32_t)fade) >> 12;
    if ((*VIEW(uint32_t, inst_obj + 4u) & 256u) != 0u) sc = (uint32_t)((int32_t)sc >> 1);
    *EDIT(uint32_t, scale_vec + 0u) = sc;
    *EDIT(uint32_t, scale_vec + 4u) = sc;
    *EDIT(uint32_t, scale_vec + 8u) = sc;
    c->r[4] = world_mat;
    c->r[5] = scale_vec;
    CALL(SCALE_MATRIX_FN);

    *EDIT(int16_t, SCRATCH_MAT_ADDR + 0u)  = 0x1000;
    *EDIT(int16_t, SCRATCH_MAT_ADDR + 2u)  = 0;
    *EDIT(int16_t, SCRATCH_MAT_ADDR + 4u)  = 0;
    *EDIT(int16_t, SCRATCH_MAT_ADDR + 6u)  = 0;
    *EDIT(int16_t, SCRATCH_MAT_ADDR + 8u)  = 0x1000;
    *EDIT(int16_t, SCRATCH_MAT_ADDR + 10u) = 0;
    *EDIT(int16_t, SCRATCH_MAT_ADDR + 12u) = 0;
    *EDIT(int16_t, SCRATCH_MAT_ADDR + 14u) = 0;
    *EDIT(int16_t, SCRATCH_MAT_ADDR + 16u) = 0x1000;
    *EDIT(uint32_t, SCRATCH_MAT_ADDR + 0x14u) = 0u;
    *EDIT(uint32_t, SCRATCH_MAT_ADDR + 0x18u) = 0u;
    *EDIT(uint32_t, SCRATCH_MAT_ADDR + 0x1Cu) = 0u;

    *EDIT(uint32_t, sp + 0u) = world_mat;
    *EDIT(uint32_t, sp + 4u) = 0u;
    *EDIT(uint32_t, sp + 8u) = 0u;
    c->r[4] = *VIEW(uint32_t, smodel + 8u);
    c->r[5] = SCRATCH_VERTS_ADDR;
    c->r[6] = smodel;
    c->r[7] = SCRATCH_MAT_ADDR;
    CALL(PIPE3D_XFORM_VERTS);

    uint32_t draw_fn = *VIEW(uint32_t, gt_ptr(c) + 0x17E90u);
    c->r[4] = smodel;
    c->r[5] = SCRATCH_VERTS_ADDR;
    c->r[6] = prim;
    c->r[7] = ot;
    CALL(draw_fn);
    *EDIT(uint32_t, prim + 4u) = c->r[0];
}

/* 0x8C08DDA0: raycast downward from shadow-casting instances to update shadow point & normal */
PORT(8c08dda0) {
    ENTER(0x8c08dda0u);
    uint32_t gt = c->r[4];
    uint32_t inst = *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x68u) + 4u);
    if (inst == 0u) return;

    FRAME(104);
    uint32_t info = c->r[15];
    uint32_t pt_end = info + 0x2Cu;
    uint32_t pt_start = info + 0x34u;
    int first = 1;
    while (inst != 0u) {
        if (!first) SPEND(153);
        first = 0;
        if ((*VIEW(uint32_t, inst + 0x14u) & 64u) != 0u &&
            (*VIEW(uint32_t, inst + 0x10u) & 512u) != 0u) {
            int16_t px = *VIEW(int16_t, inst + 0x58u);
            int16_t py = *VIEW(int16_t, inst + 0x5Au);
            int16_t pz = *VIEW(int16_t, inst + 0x5Cu);
            *EDIT(int16_t, pt_end + 0u)   = px;
            *EDIT(int16_t, pt_end + 2u)   = py;
            *EDIT(int16_t, pt_end + 4u)   = (int16_t)(pz - 1280);
            *EDIT(int16_t, pt_start + 0u) = px;
            *EDIT(int16_t, pt_start + 2u) = py;
            *EDIT(int16_t, pt_start + 4u) = (int16_t)(pz + 256);
            *EDIT(uint32_t, info + 0x28u) = inst;
            *EDIT(uint32_t, info + 0x14u) = pt_end;
            *EDIT(uint32_t, info + 0x18u) = pt_start;
            *EDIT(uint32_t, info + 0x24u) = 31u;
            *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) | 64u;
            c->r[4] = info;
            c->r[5] = gt_ptr(c);
            CALL(COLLIDE_RAYCAST_FN);
            uint32_t flg = *VIEW(uint32_t, inst + 0x10u) & ~64u;
            *EDIT(uint32_t, inst + 0x10u) = flg;
            uint32_t hit = *VIEW(uint32_t, info);
            if (hit != 0u) {
                if (hit == 1u) {
                    *EDIT(int16_t, inst + 0xC0u) = 0;
                    *EDIT(int16_t, inst + 0xC2u) = 0;
                    *EDIT(int16_t, inst + 0xC4u) = 0x1000;
                } else {
                    if (hit == 3u && (*VIEW(int16_t, *VIEW(uint32_t, info + 4u) + 6u) & 2049) == 2048) {
                        *EDIT(uint32_t, inst + 0x10u) = flg | 0x00200000u;
                    } else {
                        *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) & ~0x00200000u;
                    }
                    if (hit - 2u <= 1u) {
                        *EDIT(uint32_t, inst + 0xB4u) = *VIEW(uint32_t, info + 4u);
                    }
                    *EDIT(int16_t, inst + 0xC0u) = *VIEW(int16_t, info + 0x0Cu);
                    *EDIT(int16_t, inst + 0xC2u) = *VIEW(int16_t, info + 0x0Eu);
                    *EDIT(int16_t, inst + 0xC4u) = *VIEW(int16_t, info + 0x10u);
                }
            }
            *EDIT(int16_t, inst + 0xE8u) = *VIEW(int16_t, pt_end + 0u);
            *EDIT(int16_t, inst + 0xEAu) = *VIEW(int16_t, pt_end + 2u);
            *EDIT(int16_t, inst + 0xECu) = *VIEW(int16_t, pt_end + 4u);
        }
        inst = *VIEW(uint32_t, inst + 8u);
    }
}

/* 0x8C08DF60: LIGHT_InitSources — initialize point-light and spot-light free lists */
PORT(8c08df60) {
    ENTER(0x8c08df60u);
    uint32_t li = c->r[4];
    *EDIT(uint32_t, li + 0x288u) = 0u;
    *EDIT(uint32_t, li + 0x284u) = 0u;
    *EDIT(uint32_t, li + 0x290u) = 0u;
    *EDIT(uint32_t, li + 0x28Cu) = 0u;
    *EDIT(uint32_t, li + 0x298u) = 0u;
    *EDIT(uint32_t, li + 0x294u) = 0u;
    for (uint32_t p = li + 4u; p < li + 644u; p += 20u) {
        if (p > li + 4u) SPEND(8);
        c->r[4] = li + 652u;
        c->r[5] = p;
        CALL(LIST_INSERT_FN);
    }
    *EDIT(uint32_t, li + 0x3C4u) = 0u;
    *EDIT(uint32_t, li + 0x3C0u) = 0u;
    *EDIT(uint32_t, li + 0x3CCu) = 0u;
    *EDIT(uint32_t, li + 0x3C8u) = 0u;
    *EDIT(uint32_t, li + 0x3D4u) = 0u;
    *EDIT(uint32_t, li + 0x3D0u) = 0u;
    for (uint32_t p = li + 672u; p < li + 960u; p += 36u) {
        if (p > li + 672u) SPEND(8);
        c->r[4] = li + 968u;
        c->r[5] = p;
        CALL(LIST_INSERT_FN);
    }
    *EDIT(uint32_t, li + 0x3D8u) = 0u;
}

PORT(8c08e020) { ENTER(0x8c08e020u); }
PORT(8c08e040) { ENTER(0x8c08e040u); }

/* 0x8C08E0C0: partition light list between visible (r6) and offscreen (r7) lists */
PORT(8c08e0c0) {
    ENTER(0x8c08e0c0u);
    uint32_t cam = c->r[4], vis = c->r[6], off = c->r[7];
    FRAME(8);
    uint32_t moved = c->r[15];
    *EDIT(uint32_t, moved + 0u) = 0u;
    *EDIT(uint32_t, moved + 4u) = 0u;

    uint32_t node = *VIEW(uint32_t, vis + 4u);
    int first = 1;
    while (node != 0u) {
        if (!first) SPEND(28);
        first = 0;
        uint32_t next = *VIEW(uint32_t, node + 4u);
        c->r[4] = node + 12u;
        c->r[5] = cam;
        CALL(BBOX_VISIBLE_FN);
        if (c->r[0] == 0u) {
            c->r[4] = node;
            CALL(LIST_REMOVE_FN);
            uint8_t flg = *VIEW(uint8_t, node + 11u);
            *EDIT(uint8_t, node + 11u) = (uint8_t)(flg & ~16u);
            if ((flg & 32u) != 0u) {
                c->r[4] = moved;
                c->r[5] = node;
                CALL(LIST_INSERT_FN);
            }
        }
        node = next;
    }

    node = *VIEW(uint32_t, off + 4u);
    first = 1;
    while (node != 0u) {
        if (!first) SPEND(29);
        first = 0;
        uint32_t next = *VIEW(uint32_t, node + 4u);
        if ((*VIEW(uint8_t, node + 11u) & 32u) != 0u) {
            c->r[4] = node + 12u;
            c->r[5] = cam;
            CALL(BBOX_VISIBLE_FN);
            if (c->r[0] != 0u) {
                c->r[4] = node;
                CALL(LIST_REMOVE_FN);
                c->r[4] = vis;
                c->r[5] = node;
                CALL(LIST_INSERT_FN);
                *EDIT(uint8_t, node + 11u) = (uint8_t)(*VIEW(uint8_t, node + 11u) | 16u);
            }
        }
        node = next;
    }

    c->r[4] = off;
    c->r[5] = moved;
    CALL(LIST_APPEND_FN);
}

/* 0x8C08E1A0: cull both spot-light and point-light lists against camera r4 */
PORT(8c08e1a0) {
    ENTER(0x8c08e1a0u);
    uint32_t cam = c->r[4], li = c->r[6];
    c->r[4] = cam; c->r[6] = li + 976u; c->r[7] = li + 960u;
    CALL(0x8c08e0c0u);
    c->r[4] = cam; c->r[6] = li + 660u; c->r[7] = li + 644u;
    CALL(0x8c08e0c0u);
}

/* 0x8C08E200: sphere overlap test between instance r4 and light sphere r5 */
PORT(8c08e200) {
    ENTER(0x8c08e200u);
    uint32_t inst = c->r[4], sph = c->r[5];
    int16_t dx = (int16_t)(*VIEW(int16_t, sph + 0u) - *VIEW(int16_t, inst + 0x58u));
    int16_t dy = (int16_t)(*VIEW(int16_t, sph + 2u) - *VIEW(int16_t, inst + 0x5Au));
    int16_t dz = (int16_t)(*VIEW(int16_t, sph + 4u) - *VIEW(int16_t, inst + 0x5Cu));
    int32_t d2 = (int32_t)dx * dx + (int32_t)dy * dy + (int32_t)dz * dz;
    uint32_t models = *VIEW(uint32_t, *VIEW(uint32_t, inst + 0x1Cu) + 0x10u);
    uint32_t model = *VIEW(uint32_t, models + ((uint32_t)(int32_t)*VIEW(int16_t, inst + 0xA2u) << 2));
    int32_t rsum = (int32_t)*VIEW(int16_t, model + 0x26u) + (int32_t)(uint16_t)*VIEW(int16_t, sph + 6u);
    c->r[0] = (d2 < rsum * rsum) ? 1u : 0u;
}

/* 0x8C08E2C0: assign dynamic spot/point light direction & intensity to each active instance */
PORT(8c08e2c0) {
    ENTER(0x8c08e2c0u);
    uint32_t li = c->r[4];
    uint32_t inst = *VIEW(uint32_t, c->r[5] + 4u);
    int first_inst = 1;
    while (inst != 0u) {
        if (!first_inst) SPEND(472);
        first_inst = 0;
        *EDIT(uint32_t, inst + 0xDCu) = 0u;

        uint32_t spot = *VIEW(uint32_t, li + 0x3D4u);
        int first_spot = 1;
        while (spot != 0u) {
            if (!first_spot) SPEND(237);
            first_spot = 0;
            c->r[4] = inst;
            c->r[5] = spot + 12u;
            CALL(0x8c08e200u);
            if (c->r[0] != 0u) {
                int16_t dx = (int16_t)(*VIEW(int16_t, inst + 0x58u) - *VIEW(int16_t, spot + 0x14u));
                int16_t dy = (int16_t)(*VIEW(int16_t, inst + 0x5Au) - *VIEW(int16_t, spot + 0x16u));
                int16_t dz = (int16_t)(*VIEW(int16_t, inst + 0x5Cu) - *VIEW(int16_t, spot + 0x18u));
                int32_t len = light_octant_div8(dx, dy, dz);
                if (len != 0) {
                    dx = (int16_t)mrt_sdiv(c, (int32_t)dx << 14, len);
                    dy = (int16_t)mrt_sdiv(c, (int32_t)dy << 14, len);
                    dz = (int16_t)mrt_sdiv(c, (int32_t)dz << 14, len);
                }
                int32_t dot = ((int32_t)dx * *VIEW(int16_t, spot + 0x1Au) +
                               (int32_t)dy * *VIEW(int16_t, spot + 0x1Cu) +
                               (int32_t)dz * *VIEW(int16_t, spot + 0x1Eu)) >> 12;
                int16_t cutoff = *VIEW(int16_t, spot + 0x20u);
                if (dot >= cutoff) {
                    *EDIT(uint32_t, inst + 0xDCu) = spot;
                    *EDIT(int16_t, inst + 0xE0u) = (int16_t)-dx;
                    *EDIT(int16_t, inst + 0xE2u) = (int16_t)-dy;
                    *EDIT(int16_t, inst + 0xE4u) = (int16_t)-dz;
                    int32_t inten = (dot - cutoff) * *VIEW(int16_t, spot + 0x22u);
                    if (inten > 0x1000) inten = 0x1000;
                    *EDIT(int16_t, inst + 0xE6u) = (int16_t)inten;
                }
            }
            spot = *VIEW(uint32_t, spot + 4u);
        }

        uint32_t pt = *VIEW(uint32_t, li + 0x298u);
        int first_pt = 1;
        while (pt != 0u) {
            if (!first_pt) SPEND(199);
            first_pt = 0;
            c->r[4] = inst;
            c->r[5] = pt + 12u;
            CALL(0x8c08e200u);
            if (c->r[0] != 0u) {
                int16_t dx = (int16_t)(*VIEW(int16_t, inst + 0x58u) - *VIEW(int16_t, pt + 0x0Cu));
                int16_t dy = (int16_t)(*VIEW(int16_t, inst + 0x5Au) - *VIEW(int16_t, pt + 0x0Eu));
                int16_t dz = (int16_t)(*VIEW(int16_t, inst + 0x5Cu) - *VIEW(int16_t, pt + 0x10u));
                int32_t len = light_octant_div8(dx, dy, dz);
                if (len != 0) {
                    dx = (int16_t)mrt_sdiv(c, (int32_t)dx << 14, len);
                    dy = (int16_t)mrt_sdiv(c, (int32_t)dy << 14, len);
                    dz = (int16_t)mrt_sdiv(c, (int32_t)dz << 14, len);
                }
                *EDIT(uint32_t, inst + 0xDCu) = pt;
                *EDIT(int16_t, inst + 0xE0u) = (int16_t)-dx;
                *EDIT(int16_t, inst + 0xE2u) = (int16_t)-dy;
                *EDIT(int16_t, inst + 0xE4u) = (int16_t)-dz;
                *EDIT(int16_t, inst + 0xE6u) = 0x1000;
            }
            pt = *VIEW(uint32_t, pt + 4u);
        }
        inst = *VIEW(uint32_t, inst + 8u);
    }
}

/* 0x8C08E6E0: invalidate cached fog near/far range */
PORT(8c08e6e0) {
    ENTER(0x8c08e6e0u);
    *EDIT(int32_t, FOG_LAST_NEAR) = -1;
    *EDIT(int32_t, FOG_LAST_FAR) = -1;
}

/* 0x8C08E700: rebuild depth-cue / fog LUT from level near/far distances */
PORT(8c08e700) {
    ENTER(0x8c08e700u);
    uint32_t level = c->r[4];
    uint32_t lut = *VIEW(uint32_t, level + 0x54u);
    uint32_t near_z = (uint16_t)*VIEW(int16_t, level + 0x4Cu);
    uint32_t far_z = (uint16_t)*VIEW(int16_t, level + 0x4Eu);
    if (*VIEW(uint32_t, FOG_LAST_NEAR) == near_z &&
        *VIEW(uint32_t, FOG_LAST_FAR) == far_z) {
        return;
    }
    if (near_z == far_z) {
        uint32_t gt = gt_ptr(c);
        *EDIT(uint32_t, gt + 0x0Cu) = 0xFFFFu;
        *EDIT(uint32_t, gt + 0x08u) = 0xFFFFu;
        *EDIT(uint32_t, FOG_SCALE_ADDR) = 0u;
        *EDIT(uint32_t, FOG_OFFSET_ADDR) = 0u;
        uint32_t lv = *VIEW(uint32_t, gt + 0x60u);
        *EDIT(uint8_t, lv + 0x4Au) = 0u;
        *EDIT(uint8_t, lv + 0x49u) = 0u;
        *EDIT(uint8_t, lv + 0x48u) = 0u;
        return;
    }

    int32_t dqa = -mrt_sdiv(c, (int32_t)(near_z * far_z), (int32_t)(near_z - far_z));
    int32_t limit = (*VIEW(int32_t, *VIEW(uint32_t, gt_ptr(c) + 0x64u) + 0x78u) * 0x7FFF) >> 8;
    if (dqa > limit || dqa < -limit) {
        int32_t clamped = (dqa < -limit) ? -limit : limit;
        int16_t new_far = (int16_t)mrt_sdiv(c, clamped * (int32_t)near_z, clamped - (int32_t)near_z);
        *EDIT(int16_t, level + 0x4Eu) = new_far;
        uint32_t n2 = (uint16_t)*VIEW(int16_t, level + 0x4Cu);
        uint32_t f2 = (uint16_t)new_far;
        dqa = -mrt_sdiv(c, (int32_t)(n2 * f2), (int32_t)(n2 - f2));
    }
    uint32_t cur_near = (uint16_t)*VIEW(int16_t, level + 0x4Cu);
    uint32_t cur_far = (uint16_t)*VIEW(int16_t, level + 0x4Eu);
    int32_t dqb = mrt_sdiv(c, (int32_t)(cur_near << 12), (int32_t)(cur_near - cur_far));
    uint32_t gt = gt_ptr(c);
    *EDIT(uint32_t, gt + 0x0Cu) = cur_far;
    uint32_t clip = (*VIEW(int16_t, level + 0x50u) == -1) ? *VIEW(uint32_t, level + 0x50u) : cur_far;
    *EDIT(uint32_t, gt + 0x08u) = clip;

    int32_t shift = *VIEW(int32_t, level + 0x104u);
    int32_t max_z = (int32_t)(mrt_shld(*VIEW(uint32_t, level + 0x100u), shift) + 1568u);
    *EDIT(int16_t, lut) = 0;
    int32_t dqa12 = dqa << 12;
    int32_t step = (int32_t)mrt_shld(1u, shift);
    for (int32_t z = 1; z < max_z; z += step) {
        if (z > 1) SPEND(29);
        int32_t val = mrt_sdiv(c, dqa12, z) + dqb;
        if (val > 0x1000) val = 0x1000;
        if (val < 0) val = 0;
        int32_t idx = mrt_shad(z, -shift);
        *EDIT(int16_t, lut + (uint32_t)(idx << 1)) = (int16_t)val;
    }
    *EDIT(int32_t, FOG_SCALE_ADDR) = dqa12;
    *EDIT(int32_t, FOG_OFFSET_ADDR) = dqb;
}
