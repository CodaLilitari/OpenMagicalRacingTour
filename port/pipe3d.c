/* OpenMagicalRacingTour's port: 3D transformation pipeline, billboards, animation matrices,
 * frustum culling, vertex/normal transforms, and animated textures (0x8C091020..0x8C096600).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "mrt_port.h"

/* External routines called by PIPE3D */
#define GTE_MUL_MAT_VEC         0x8C05FF20u
#define GTE_ROT_VEC             0x8C05FFC0u
#define GTE_ROT_TRANS_VEC       0x8C0600C0u
#define GTE_ROT_TRANS_PERS      0x8C060300u
#define ROT_TRANS_PERS_FN       0x8C0616C0u
#define ROT_MATRIX_X_FN         0x8C061840u
#define ROT_MATRIX_Y_FN         0x8C061D80u
#define ROT_MATRIX_Z_FN         0x8C0622C0u
#define ROT_MATRIX_FN           0x8C062800u
#define ROT_MATRIX_YXZ_FN       0x8C062880u
#define SCALE_MATRIX_FN         0x8C062900u
#define DRAW_INSTANCE_FN        0x8C065F80u
#define ANIM_SWITCH_FN          0x8C06DEC0u
#define ANIM_REWIND_FN          0x8C06DFA0u
#define ANIM_READ_CHANNEL_FN    0x8C06E4A0u
#define FONT_PRINT_FN           0x8C07D640u
#define CAMERA_GET_FN           0x8C06D260u
#define CAMERA_GET_INDEX_FN     0x8C085400u
#define LIGHT_INSTANCE_MAT_FN   0x8C08D1C0u
#define LIGHT_DRAW_SHADOW_FN    0x8C08D9E0u
#define MATH3D_ATAN2_APPROX     0x8C08E9A0u
#define MATH3D_ATAN2_EXACT      0x8C08EB40u
#define MATH3D_SQRT_FN          0x8C08EDE0u
#define MATH3D_SET_UNITY_FN     0x8C08F4E0u
#define MATH3D_LEN_XY_FN        0x8C090460u
#define MATH3D_NORMALIZE_FN     0x8C0905C0u
#define MATH3D_BUILD_BASIS_FN   0x8C0906A0u
#define TEX_IS_PALETTED_FN      0x8C0AECA0u
#define TERRAIN_DECODE_NORM_FN  0x8C0BF000u

/* Global state and GTE scratch addresses */
#define FMT_MATPOOL_OVERFLOW    0x8C1183B0u
#define FACADE_LIST_HEAD        0x8C13D38Cu
#define FACADE_DST_OVERRIDE     0x8C13D390u
#define PIPE3D_LIGHT_ENABLED    0x8C13D394u
#define NORMAL_TABLE_ADDR       0x8C13DDC0u
#define SCRATCH_BASE            0x8C1A812Cu
#define SCRATCH_SCALE_VEC       0x8C1A8154u
#define SCRATCH_MAT_A           0x8C1A81BCu
#define SCRATCH_MAT_B           0x8C1A81C4u
#define SCRATCH_ANIM_STREAM     0x8C1A81E4u
#define SCRATCH_FACADE_MAT      0x8C1A81FCu
#define SCRATCH_NUM_CAMS        0x8C1A821Cu
#define SCRATCH_MAT_POOL        0x8C1A8220u
#define GTE_SXY_OUT             0x8C1A8974u
#define GTE_ROT_MAT             0x8C1A89A0u
#define GTE_VEC_IN              0x8C1A89C0u
#define GTE_OTZ_FLAG            0x8C1A89F0u
#define GTE_SVEC_IN             0x8C1A89F8u
#define GTE_SZ_OUT              0x8C1A8A00u
#define GTE_FLAG_OUT            0x8C1A8C88u
#define GTE_IR_OUT              0x8C1A8C90u
#define SCRATCH_MUL_TMP         0x8C1A8D04u
#define GTE_TRANS_IN            0x8C1A8D40u
#define GTE_TRANS_OUT           0x8C1A957Cu
#define GTE_VEC4_IN             0x8C1A95C8u
#define MATPOOL_CUR_ADDR        0x8C1CF738u
#define NORMPOOL_CUR_ADDR       0x8C1CFBF4u

static uint32_t gt_ptr(kr_ctx *c) {
    (void)c;
    return *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
}

static void gte_load_rot(kr_ctx *c, uint32_t mat) {
    (void)c;
    for (uint32_t i = 0; i < 9u; i++) {
        *EDIT(int16_t, GTE_ROT_MAT + (i << 1)) = *VIEW(int16_t, mat + (i << 1));
    }
}

static void gte_load_trans(kr_ctx *c, uint32_t mat) {
    (void)c;
    *EDIT(uint32_t, GTE_TRANS_IN + 0u) = *VIEW(uint32_t, mat + 0x14u);
    *EDIT(uint32_t, GTE_TRANS_IN + 4u) = *VIEW(uint32_t, mat + 0x18u);
    *EDIT(uint32_t, GTE_TRANS_IN + 8u) = *VIEW(uint32_t, mat + 0x1Cu);
}

static void gte_mul_rot_col(kr_ctx *c, uint32_t dst, uint32_t src, uint32_t col_off) {
    *EDIT(int16_t, GTE_VEC_IN + 0u) = *VIEW(int16_t, src + col_off);
    *EDIT(int16_t, GTE_VEC_IN + 2u) = *VIEW(int16_t, src + col_off + 6u);
    *EDIT(int16_t, GTE_VEC_IN + 4u) = *VIEW(int16_t, src + col_off + 12u);
    CALL(GTE_MUL_MAT_VEC);
    *EDIT(int16_t, dst + col_off)       = *VIEW(int16_t, GTE_VEC_IN + 0u);
    *EDIT(int16_t, dst + col_off + 6u)  = *VIEW(int16_t, GTE_VEC_IN + 2u);
    *EDIT(int16_t, dst + col_off + 12u) = *VIEW(int16_t, GTE_VEC_IN + 4u);
}

static void gte_mul_mat3(kr_ctx *c, uint32_t dst, uint32_t lhs, uint32_t rhs) {
    gte_load_rot(c, lhs);
    gte_mul_rot_col(c, dst, rhs, 0u);
    gte_mul_rot_col(c, dst, rhs, 2u);
    gte_mul_rot_col(c, dst, rhs, 4u);
}

static void gte_mul_mat_full(kr_ctx *c, uint32_t dst, uint32_t lhs, uint32_t rhs) {
    gte_mul_mat3(c, dst, lhs, rhs);
    gte_load_trans(c, lhs);
    *EDIT(uint32_t, GTE_VEC4_IN + 0u)  = *VIEW(uint32_t, rhs + 0x14u);
    *EDIT(uint32_t, GTE_VEC4_IN + 4u)  = *VIEW(uint32_t, rhs + 0x18u);
    *EDIT(uint32_t, GTE_VEC4_IN + 8u)  = *VIEW(uint32_t, rhs + 0x1Cu);
    *EDIT(uint32_t, GTE_VEC4_IN + 12u) = *VIEW(uint32_t, rhs + 0x20u);
    CALL(GTE_ROT_TRANS_VEC);
    *EDIT(uint32_t, dst + 0x14u) = *VIEW(uint32_t, GTE_TRANS_OUT + 0u);
    *EDIT(uint32_t, dst + 0x18u) = *VIEW(uint32_t, GTE_TRANS_OUT + 4u);
    *EDIT(uint32_t, dst + 0x1Cu) = *VIEW(uint32_t, GTE_TRANS_OUT + 8u);
}

static void mat_set_identity3(kr_ctx *c, uint32_t mat) {
    (void)c;
    *EDIT(int16_t, mat + 0u)  = 0x1000;
    *EDIT(int16_t, mat + 2u)  = 0;
    *EDIT(int16_t, mat + 4u)  = 0;
    *EDIT(int16_t, mat + 6u)  = 0;
    *EDIT(int16_t, mat + 8u)  = 0x1000;
    *EDIT(int16_t, mat + 10u) = 0;
    *EDIT(int16_t, mat + 12u) = 0;
    *EDIT(int16_t, mat + 14u) = 0;
    *EDIT(int16_t, mat + 16u) = 0x1000;
}

static void mat_copy8(kr_ctx *c, uint32_t dst, uint32_t src) {
    (void)c;
    for (uint32_t i = 0; i < 8u; i++) {
        *EDIT(uint32_t, dst + (i << 2)) = *VIEW(uint32_t, src + (i << 2));
    }
}

static void mat_transpose3(kr_ctx *c, uint32_t dst, uint32_t src) {
    (void)c;
    *EDIT(int16_t, dst + 0u)  = *VIEW(int16_t, src + 0u);
    *EDIT(int16_t, dst + 6u)  = *VIEW(int16_t, src + 2u);
    *EDIT(int16_t, dst + 12u) = *VIEW(int16_t, src + 4u);
    *EDIT(int16_t, dst + 2u)  = *VIEW(int16_t, src + 6u);
    *EDIT(int16_t, dst + 8u)  = *VIEW(int16_t, src + 8u);
    *EDIT(int16_t, dst + 14u) = *VIEW(int16_t, src + 10u);
    *EDIT(int16_t, dst + 4u)  = *VIEW(int16_t, src + 12u);
    *EDIT(int16_t, dst + 10u) = *VIEW(int16_t, src + 14u);
    *EDIT(int16_t, dst + 16u) = *VIEW(int16_t, src + 16u);
}

static uint32_t call_camera_get(kr_ctx *c, int32_t idx) {
    c->r[4] = (uint32_t)idx;
    CALL(CAMERA_GET_FN);
    return c->r[0];
}

static int32_t call_atan2(kr_ctx *c, int32_t y, int32_t x) {
    c->r[4] = (uint32_t)y;
    c->r[5] = (uint32_t)x;
    CALL(MATH3D_ATAN2_APPROX);
    return (int32_t)c->r[0];
}

/* 0x8C091020: PIPE3D_CalculateWCTransform — build scaled & unscaled world-to-camera matrices */
PORT(8c091020) {
    ENTER(0x8c091020u);
    uint32_t cam = c->r[4];
    uint32_t wc1 = *VIEW(uint32_t, cam + 0x68u);
    FRAME(64);
    uint32_t mat = IN_FRAME(0);

    int16_t nx, ny, nz;
    if ((*VIEW(uint32_t, gt_ptr(c) + 0x18034u) & 8u) == 0u) {
        c->r[4] = mat;
        CALL(MATH3D_SET_UNITY_FN);
        c->r[4] = (uint32_t)(-(int32_t)*VIEW(int16_t, cam + 0x0Cu));
        c->r[5] = mat;
        CALL(ROT_MATRIX_Z_FN);
        c->r[4] = (uint32_t)(-(int32_t)*VIEW(int16_t, cam + 0x0Au));
        c->r[5] = mat;
        CALL(ROT_MATRIX_Y_FN);
        c->r[4] = (uint32_t)(-(int32_t)*VIEW(int16_t, cam + 0x08u));
        c->r[5] = mat;
        CALL(ROT_MATRIX_X_FN);
        nx = (int16_t)(-(int32_t)*VIEW(int16_t, cam + 0x00u));
        ny = (int16_t)(-(int32_t)*VIEW(int16_t, cam + 0x02u));
        nz = (int16_t)(-(int32_t)*VIEW(int16_t, cam + 0x04u));
    } else {
        int16_t px = *VIEW(int16_t, cam + 0xA8u);
        int16_t py = *VIEW(int16_t, cam + 0xAAu);
        int16_t pz = *VIEW(int16_t, cam + 0xACu);
        int16_t rx = *VIEW(int16_t, cam + 0xB0u);
        int16_t ry = *VIEW(int16_t, cam + 0xB2u);
        int16_t rz = *VIEW(int16_t, cam + 0xB4u);
        c->r[4] = mat;
        CALL(MATH3D_SET_UNITY_FN);
        c->r[4] = (uint32_t)(-(int32_t)rz); c->r[5] = mat; CALL(ROT_MATRIX_Z_FN);
        c->r[4] = (uint32_t)(-(int32_t)ry); c->r[5] = mat; CALL(ROT_MATRIX_Y_FN);
        c->r[4] = (uint32_t)(-(int32_t)rx); c->r[5] = mat; CALL(ROT_MATRIX_X_FN);
        nx = (int16_t)(-(int32_t)px);
        ny = (int16_t)(-(int32_t)py);
        nz = (int16_t)(-(int32_t)pz);
        *EDIT(int16_t, cam + 0xB8u) = *VIEW(int16_t, cam + 0x00u);
        *EDIT(int16_t, cam + 0xBAu) = *VIEW(int16_t, cam + 0x02u);
        *EDIT(int16_t, cam + 0xBCu) = *VIEW(int16_t, cam + 0x04u);
        *EDIT(int16_t, cam + 0x00u) = px;
        *EDIT(int16_t, cam + 0x02u) = py;
        *EDIT(int16_t, cam + 0x04u) = pz;
    }

    uint32_t swap = IN_FRAME(32);
    *EDIT(int16_t, swap + 0u)  = 0x1000;
    *EDIT(int16_t, swap + 2u)  = 0;
    *EDIT(int16_t, swap + 4u)  = 0;
    *EDIT(int16_t, swap + 6u)  = 0;
    *EDIT(int16_t, swap + 8u)  = 0;
    *EDIT(int16_t, swap + 10u) = (int16_t)-0x1000;
    *EDIT(int16_t, swap + 12u) = 0;
    *EDIT(int16_t, swap + 14u) = 0x1000;
    *EDIT(int16_t, swap + 16u) = 0;

    gte_mul_mat3(c, wc1, swap, mat);
    uint32_t wc2 = *VIEW(uint32_t, cam + 0x6Cu);
    gte_mul_mat3(c, wc2, swap, mat);

    for (uint32_t i = 0; i < 6u; i++) {
        int16_t v = *VIEW(int16_t, wc1 + (i << 1));
        *EDIT(int16_t, wc1 + (i << 1)) = (int16_t)(v + v);
    }

    int16_t sx = *VIEW(int16_t, cam + 0xD4u);
    int16_t sy = *VIEW(int16_t, cam + 0xD6u);
    int16_t sz = *VIEW(int16_t, cam + 0xD8u);
    for (uint32_t col = 0; col < 3u; col++) {
        *EDIT(int16_t, wc1 + (col << 1))       = (int16_t)(((int32_t)*VIEW(int16_t, wc1 + (col << 1)) * sx) >> 12);
        *EDIT(int16_t, wc1 + 6u + (col << 1))  = (int16_t)(((int32_t)*VIEW(int16_t, wc1 + 6u + (col << 1)) * sy) >> 12);
        *EDIT(int16_t, wc1 + 12u + (col << 1)) = (int16_t)(((int32_t)*VIEW(int16_t, wc1 + 12u + (col << 1)) * sz) >> 12);
    }

    gte_load_rot(c, wc1);
    *EDIT(int16_t, GTE_SVEC_IN + 0u) = nx;
    *EDIT(int16_t, GTE_SVEC_IN + 2u) = ny;
    *EDIT(int16_t, GTE_SVEC_IN + 4u) = nz;
    CALL(GTE_ROT_VEC);
    *EDIT(uint32_t, wc1 + 0x14u) = *VIEW(uint32_t, GTE_IR_OUT + 0u);
    *EDIT(uint32_t, wc1 + 0x18u) = *VIEW(uint32_t, GTE_IR_OUT + 4u);
    *EDIT(uint32_t, wc1 + 0x1Cu) = *VIEW(uint32_t, GTE_IR_OUT + 8u);

    wc2 = *VIEW(uint32_t, cam + 0x6Cu);
    gte_load_rot(c, wc2);
    *EDIT(int16_t, GTE_SVEC_IN + 0u) = nx;
    *EDIT(int16_t, GTE_SVEC_IN + 2u) = ny;
    *EDIT(int16_t, GTE_SVEC_IN + 4u) = nz;
    CALL(GTE_ROT_VEC);
    *EDIT(uint32_t, wc2 + 0x14u) = *VIEW(uint32_t, GTE_IR_OUT + 0u);
    *EDIT(uint32_t, wc2 + 0x18u) = *VIEW(uint32_t, GTE_IR_OUT + 4u);
    *EDIT(uint32_t, wc2 + 0x1Cu) = *VIEW(uint32_t, GTE_IR_OUT + 8u);
}

/* 0x8C091820: PIPE3D_InvertTransform — invert rigid-body 3x3 + translation transform */
PORT(8c091820) {
    ENTER(0x8c091820u);
    uint32_t out = c->r[4];
    uint32_t in = c->r[5];
    FRAME(28);
    /* The original leaves word +12 of its 16-byte stack VECTOR uninitialized before copying it to 0x8C1A95D4. */
    UNSET_ROOM(IN_FRAME(0), 28);

    mat_transpose3(c, out, in);
    int32_t tx = -*VIEW(int32_t, in + 0x14u);
    int32_t ty = -*VIEW(int32_t, in + 0x18u);
    int32_t tz = -*VIEW(int32_t, in + 0x1Cu);
    uint32_t pad = *VIEW(uint32_t, IN_FRAME(12));

    gte_load_rot(c, out);
    *EDIT(int32_t,  GTE_VEC4_IN + 0u)  = tx;
    *EDIT(int32_t,  GTE_VEC4_IN + 4u)  = ty;
    *EDIT(int32_t,  GTE_VEC4_IN + 8u)  = tz;
    *EDIT(uint32_t, GTE_VEC4_IN + 12u) = pad;
    CALL(GTE_ROT_VEC);

    *EDIT(uint32_t, out + 0x14u) = *VIEW(uint32_t, GTE_TRANS_OUT + 0u);
    *EDIT(uint32_t, out + 0x18u) = *VIEW(uint32_t, GTE_TRANS_OUT + 4u);
    *EDIT(uint32_t, out + 0x1Cu) = *VIEW(uint32_t, GTE_TRANS_OUT + 8u);
}

/* 0x8C091A40: PIPE3D_BuildNoAnimMatrices — compute segment world matrices for non-animated model */
PORT(8c091a40) {
    ENTER(0x8c091a40u);
    uint32_t inst = c->r[4];
    uint32_t mat_out = c->r[6];
    uint32_t model = c->r[7];
    uint32_t seg = *VIEW(uint32_t, model + 0x18u);
    *EDIT(uint32_t, inst + 0x34u) = *VIEW(uint32_t, inst + 0x30u);
    *EDIT(uint32_t, inst + 0x30u) = mat_out;

    uint32_t scaled = 0u;
    if (*VIEW(int16_t, inst + 0x64u) != 0 || *VIEW(uint32_t, inst + 0x60u) != 0u) {
        c->r[4] = inst + 0x60u;
        c->r[5] = SCRATCH_MAT_A;
        CALL(ROT_MATRIX_FN);
    } else {
        mat_set_identity3(c, SCRATCH_MAT_A);
    }

    if (*VIEW(uint32_t, inst + 0x68u) != 0x10001000u || *VIEW(int16_t, inst + 0x6Cu) != 0x1000) {
        *EDIT(int32_t, SCRATCH_SCALE_VEC + 0u) = (int32_t)*VIEW(int16_t, inst + 0x68u);
        *EDIT(int32_t, SCRATCH_SCALE_VEC + 4u) = (int32_t)*VIEW(int16_t, inst + 0x6Au);
        *EDIT(int32_t, SCRATCH_SCALE_VEC + 8u) = (int32_t)*VIEW(int16_t, inst + 0x6Cu);
        scaled = 1u;
        c->r[4] = SCRATCH_MAT_A;
        c->r[5] = SCRATCH_SCALE_VEC;
        CALL(SCALE_MATRIX_FN);
    }

    *EDIT(int32_t, SCRATCH_MAT_A + 0x14u) = (int32_t)*VIEW(int16_t, inst + 0x58u);
    *EDIT(int32_t, SCRATCH_MAT_A + 0x18u) = (int32_t)*VIEW(int16_t, inst + 0x5Au);
    *EDIT(int32_t, SCRATCH_MAT_A + 0x1Cu) = (int32_t)*VIEW(int16_t, inst + 0x5Cu);

    int32_t nsegs = (int32_t)*VIEW(int16_t, model + 0x06u);
    if (nsegs <= 0) return;

    FRAME(8);
    for (int32_t i = 0; i < nsegs; i++, mat_out += 32u, seg += 24u) {
        if (i > 0) SPEND(67);
        if (*VIEW(int16_t, seg + 0x06u) == -1 && *VIEW(uint32_t, seg + 0x14u) == 0u) continue;
        if ((*VIEW(uint32_t, seg + 0x00u) & 27u) != 0u) {
            *EDIT(uint32_t, c->r[15]) = scaled;
            c->r[4] = seg;
            c->r[5] = mat_out;
            c->r[6] = SCRATCH_MAT_A;
            c->r[7] = inst;
            CALL(0x8c091dc0u);
        } else {
            mat_copy8(c, mat_out, SCRATCH_MAT_A);
        }
    }
}

/* 0x8C091BE0: PIPE3D_BuildNoAnimMatricesCached — reuse previous frame's matrices, updating facades */
PORT(8c091be0) {
    ENTER(0x8c091be0u);
    uint32_t inst = c->r[4];
    uint32_t dst = c->r[6];
    uint32_t model = c->r[7];
    uint32_t prev = *VIEW(uint32_t, inst + 0x30u);
    uint32_t seg = *VIEW(uint32_t, model + 0x18u);
    *EDIT(uint32_t, inst + 0x34u) = prev;
    *EDIT(uint32_t, inst + 0x30u) = dst;

    int32_t nsegs = (int32_t)*VIEW(int16_t, model + 0x06u);
    if (nsegs <= 0) return;

    FRAME(8);
    uint32_t scaled = 0u;
    int built = 0;
    for (int32_t i = 0; i < nsegs; i++, dst += 32u, prev += 32u, seg += 24u) {
        if (i > 0) SPEND(166);
        if (*VIEW(int16_t, seg + 0x06u) == -1 && *VIEW(uint32_t, seg + 0x14u) == 0u) continue;
        if ((*VIEW(uint32_t, seg + 0x00u) & 27u) != 0u) {
            if (!built) {
                if (*VIEW(int16_t, inst + 0x64u) != 0 || *VIEW(uint32_t, inst + 0x60u) != 0u) {
                    c->r[4] = inst + 0x60u;
                    c->r[5] = SCRATCH_MAT_B;
                    CALL(ROT_MATRIX_FN);
                } else {
                    mat_set_identity3(c, SCRATCH_MAT_B);
                }
                if (*VIEW(uint32_t, inst + 0x68u) != 0x10001000u || *VIEW(int16_t, inst + 0x6Cu) != 0x1000) {
                    *EDIT(int32_t, SCRATCH_SCALE_VEC + 0u) = (int32_t)*VIEW(int16_t, inst + 0x68u);
                    *EDIT(int32_t, SCRATCH_SCALE_VEC + 4u) = (int32_t)*VIEW(int16_t, inst + 0x6Au);
                    *EDIT(int32_t, SCRATCH_SCALE_VEC + 8u) = (int32_t)*VIEW(int16_t, inst + 0x6Cu);
                    scaled = 1u;
                    c->r[4] = SCRATCH_MAT_B;
                    c->r[5] = SCRATCH_SCALE_VEC;
                    CALL(SCALE_MATRIX_FN);
                }
                *EDIT(int32_t, SCRATCH_MAT_B + 0x14u) = (int32_t)*VIEW(int16_t, inst + 0x58u);
                *EDIT(int32_t, SCRATCH_MAT_B + 0x18u) = (int32_t)*VIEW(int16_t, inst + 0x5Au);
                *EDIT(int32_t, SCRATCH_MAT_B + 0x1Cu) = (int32_t)*VIEW(int16_t, inst + 0x5Cu);
                built = 1;
            }
            *EDIT(uint32_t, c->r[15]) = scaled;
            c->r[4] = seg;
            c->r[5] = dst;
            c->r[6] = SCRATCH_MAT_B;
            c->r[7] = inst;
            CALL(0x8c091dc0u);
        } else {
            mat_copy8(c, dst, prev);
        }
    }
}

/* 0x8C091DC0: PIPE3D_BuildFacadeSegmentMatrix — compute billboard / sprite / impostor matrices */
PORT(8c091dc0) {
    ENTER(0x8c091dc0u);
    uint32_t seg = c->r[4];
    uint32_t mat_out = c->r[5];
    uint32_t parent_mat = c->r[6];
    uint32_t inst = c->r[7];
    uint32_t scaled = *VIEW(uint32_t, c->r[15]);
    int32_t num_cams = (int32_t)*VIEW(int16_t, SCRATCH_NUM_CAMS);

    if (*VIEW(int16_t, seg + 0x10u) != 0 || *VIEW(uint32_t, seg + 0x0Cu) != 0u) {
        gte_load_rot(c, parent_mat);
        *EDIT(int16_t, GTE_SVEC_IN + 0u) = *VIEW(int16_t, seg + 0x0Cu);
        *EDIT(int16_t, GTE_SVEC_IN + 2u) = *VIEW(int16_t, seg + 0x0Eu);
        *EDIT(int16_t, GTE_SVEC_IN + 4u) = *VIEW(int16_t, seg + 0x10u);
        CALL(GTE_ROT_VEC);
        *EDIT(int16_t, SCRATCH_BASE + 0x08u) = (int16_t)(*VIEW(int16_t, GTE_IR_OUT + 0u) + *VIEW(int16_t, inst + 0x58u));
        *EDIT(int16_t, SCRATCH_BASE + 0x0Au) = (int16_t)(*VIEW(int16_t, GTE_IR_OUT + 4u) + *VIEW(int16_t, inst + 0x5Au));
        *EDIT(int16_t, SCRATCH_BASE + 0x0Cu) = (int16_t)(*VIEW(int16_t, GTE_IR_OUT + 8u) + *VIEW(int16_t, inst + 0x5Cu));
    } else {
        *EDIT(int16_t, SCRATCH_BASE + 0x08u) = *VIEW(int16_t, inst + 0x58u);
        *EDIT(int16_t, SCRATCH_BASE + 0x0Au) = *VIEW(int16_t, inst + 0x5Au);
        *EDIT(int16_t, SCRATCH_BASE + 0x0Cu) = *VIEW(int16_t, inst + 0x5Cu);
    }

    *EDIT(int32_t, SCRATCH_FACADE_MAT + 0x14u) = (int32_t)*VIEW(int16_t, SCRATCH_BASE + 0x08u);
    *EDIT(int32_t, SCRATCH_FACADE_MAT + 0x18u) = (int32_t)*VIEW(int16_t, SCRATCH_BASE + 0x0Au);
    *EDIT(int32_t, SCRATCH_FACADE_MAT + 0x1Cu) = (int32_t)*VIEW(int16_t, SCRATCH_BASE + 0x0Cu);

    uint32_t flags = *VIEW(uint32_t, seg + 0x00u);
    if ((flags & 1u) != 0u) {
        /* Axial billboard around parent Z axis */
        *EDIT(int16_t, SCRATCH_BASE + 0x58u) = *VIEW(int16_t, parent_mat + 0x04u);
        *EDIT(int16_t, SCRATCH_BASE + 0x5Au) = *VIEW(int16_t, parent_mat + 0x0Au);
        *EDIT(int16_t, SCRATCH_BASE + 0x5Cu) = *VIEW(int16_t, parent_mat + 0x10u);
        for (int32_t cam = 0; cam < num_cams; cam++) {
            if (cam > 0) SPEND(531);
            int32_t ax = (int32_t)*VIEW(int16_t, SCRATCH_BASE + 0x58u);
            int32_t ay = (int32_t)*VIEW(int16_t, SCRATCH_BASE + 0x5Au);
            int32_t az = (int32_t)*VIEW(int16_t, SCRATCH_BASE + 0x5Cu);
            *EDIT(int16_t, SCRATCH_BASE + 0x10u) = (int16_t)(-call_atan2(c, ay, az));
            c->r[4] = (uint32_t)((0x1000000 - ax * ax) >> 12);
            CALL(MATH3D_SQRT_FN);
            *EDIT(int16_t, SCRATCH_BASE + 0x12u) = (int16_t)call_atan2(c, ax, (int32_t)c->r[0]);
            *EDIT(int16_t, SCRATCH_BASE + 0x14u) = 0;

            c->r[4] = SCRATCH_BASE + 0x10u;
            c->r[5] = SCRATCH_BASE + 0x70u;
            CALL(ROT_MATRIX_FN);
            mat_transpose3(c, SCRATCH_BASE + 0x38u, SCRATCH_BASE + 0x70u);

            uint32_t cpos = (cam == 0) ? SCRATCH_BASE : call_camera_get(c, cam);
            *EDIT(int16_t, SCRATCH_BASE + 0x60u) = (int16_t)(*VIEW(int16_t, cpos + 0u) - *VIEW(int16_t, SCRATCH_BASE + 0x08u));
            *EDIT(int16_t, SCRATCH_BASE + 0x62u) = (int16_t)(*VIEW(int16_t, cpos + 2u) - *VIEW(int16_t, SCRATCH_BASE + 0x0Au));
            *EDIT(int16_t, SCRATCH_BASE + 0x64u) = (int16_t)(*VIEW(int16_t, cpos + 4u) - *VIEW(int16_t, SCRATCH_BASE + 0x0Cu));

            gte_load_rot(c, SCRATCH_BASE + 0x38u);
            *EDIT(int16_t, GTE_SVEC_IN + 0u) = *VIEW(int16_t, SCRATCH_BASE + 0x60u);
            *EDIT(int16_t, GTE_SVEC_IN + 2u) = *VIEW(int16_t, SCRATCH_BASE + 0x62u);
            *EDIT(int16_t, GTE_SVEC_IN + 4u) = *VIEW(int16_t, SCRATCH_BASE + 0x64u);
            CALL(GTE_ROT_VEC);
            *EDIT(int16_t, SCRATCH_BASE + 0x68u) = *VIEW(int16_t, GTE_IR_OUT + 0u);
            *EDIT(int16_t, SCRATCH_BASE + 0x6Au) = *VIEW(int16_t, GTE_IR_OUT + 4u);
            *EDIT(int16_t, SCRATCH_BASE + 0x6Cu) = *VIEW(int16_t, GTE_IR_OUT + 8u);

            *EDIT(int16_t, SCRATCH_BASE + 0x14u) = (int16_t)(call_atan2(c, *VIEW(int16_t, SCRATCH_BASE + 0x6Au), *VIEW(int16_t, SCRATCH_BASE + 0x68u)) + 1024);
            mat_set_identity3(c, SCRATCH_FACADE_MAT);
            if (scaled != 0u) {
                c->r[4] = SCRATCH_FACADE_MAT;
                c->r[5] = SCRATCH_SCALE_VEC;
                CALL(SCALE_MATRIX_FN);
            }
            if (*VIEW(int16_t, SCRATCH_BASE + 0x14u) != 0) {
                c->r[4] = (uint32_t)(int32_t)*VIEW(int16_t, SCRATCH_BASE + 0x14u);
                c->r[5] = SCRATCH_FACADE_MAT;
                CALL(ROT_MATRIX_Z_FN);
            }
            if (*VIEW(int16_t, SCRATCH_BASE + 0x12u) != 0) {
                c->r[4] = (uint32_t)(int32_t)*VIEW(int16_t, SCRATCH_BASE + 0x12u);
                c->r[5] = SCRATCH_FACADE_MAT;
                CALL(ROT_MATRIX_Y_FN);
            }
            if (*VIEW(int16_t, SCRATCH_BASE + 0x10u) != 0) {
                c->r[4] = (uint32_t)(int32_t)*VIEW(int16_t, SCRATCH_BASE + 0x10u);
                c->r[5] = SCRATCH_FACADE_MAT;
                CALL(ROT_MATRIX_X_FN);
            }
            uint32_t dst = (cam == 0) ? mat_out : (*VIEW(uint32_t, MATPOOL_CUR_ADDR) + (uint32_t)((cam - 1) << 5) + 8u);
            mat_copy8(c, dst, SCRATCH_FACADE_MAT);
        }
    } else if ((flags & 2u) != 0u) {
        /* Spherical billboard facing each camera */
        if (num_cams <= 0) {
            SPEND(20);
        } else {
            for (int32_t cam = 0; cam < num_cams; cam++) {
                if (cam > 0) SPEND(256);
                uint32_t cpos = (cam == 0) ? SCRATCH_BASE : call_camera_get(c, cam);
                *EDIT(int32_t, SCRATCH_BASE + 0x18u) = (int32_t)*VIEW(int16_t, cpos + 0u) - (int32_t)*VIEW(int16_t, SCRATCH_BASE + 0x08u);
                *EDIT(int32_t, SCRATCH_BASE + 0x1Cu) = (int32_t)*VIEW(int16_t, cpos + 2u) - (int32_t)*VIEW(int16_t, SCRATCH_BASE + 0x0Au);
                *EDIT(int32_t, SCRATCH_BASE + 0x20u) = (int32_t)*VIEW(int16_t, cpos + 4u) - (int32_t)*VIEW(int16_t, SCRATCH_BASE + 0x0Cu);

                c->r[4] = SCRATCH_BASE + 0x18u;
                CALL(MATH3D_LEN_XY_FN);
                int32_t len = (int32_t)c->r[0];
                *EDIT(int16_t, SCRATCH_BASE + 0x14u) = (int16_t)(call_atan2(c, *VIEW(int32_t, SCRATCH_BASE + 0x1Cu), *VIEW(int32_t, SCRATCH_BASE + 0x18u)) + 1024);
                *EDIT(int16_t, SCRATCH_BASE + 0x10u) = (int16_t)(call_atan2(c, len, *VIEW(int32_t, SCRATCH_BASE + 0x20u)) + 3072);

                mat_set_identity3(c, SCRATCH_FACADE_MAT);
                if (scaled != 0u) {
                    c->r[4] = SCRATCH_FACADE_MAT;
                    c->r[5] = SCRATCH_SCALE_VEC;
                    CALL(SCALE_MATRIX_FN);
                }
                if (*VIEW(int16_t, inst + 0x62u) != 0) {
                    c->r[4] = (uint32_t)(int32_t)*VIEW(int16_t, inst + 0x62u);
                    c->r[5] = SCRATCH_FACADE_MAT;
                    CALL(ROT_MATRIX_Y_FN);
                }
                if (*VIEW(int16_t, SCRATCH_BASE + 0x10u) != 0) {
                    c->r[4] = (uint32_t)(int32_t)*VIEW(int16_t, SCRATCH_BASE + 0x10u);
                    c->r[5] = SCRATCH_FACADE_MAT;
                    CALL(ROT_MATRIX_X_FN);
                }
                if (*VIEW(int16_t, SCRATCH_BASE + 0x14u) != 0) {
                    c->r[4] = (uint32_t)(int32_t)*VIEW(int16_t, SCRATCH_BASE + 0x14u);
                    c->r[5] = SCRATCH_FACADE_MAT;
                    CALL(ROT_MATRIX_Z_FN);
                }
                uint32_t dst = (cam == 0) ? mat_out : (*VIEW(uint32_t, MATPOOL_CUR_ADDR) + (uint32_t)((cam - 1) << 5) + 8u);
                mat_copy8(c, dst, SCRATCH_FACADE_MAT);
            }
        }
    } else if ((flags & 8u) != 0u) {
        /* Multi-angle impostor billboard (e.g. rotating kart wheels) */
        if (num_cams <= 0) {
            SPEND(52);
        } else {
            FRAME(128);
            uint32_t mv = IN_FRAME(0);          /* 32 bytes */
            uint32_t saved_parent = IN_FRAME(32); /* 32 bytes */
            uint32_t saved_out = IN_FRAME(64);    /* 32 bytes */
            uint32_t v0 = IN_FRAME(96);         /* 8 bytes SVECTOR */
            uint32_t sxy0 = IN_FRAME(104);      /* 4 bytes */
            uint32_t sxy1 = IN_FRAME(108);      /* 4 bytes */
            uint32_t p_out = IN_FRAME(112);     /* 4 bytes */
            uint32_t fl_out = IN_FRAME(116);    /* 4 bytes */

            for (int32_t cam = 0; cam < num_cams; cam++) {
                if (cam > 0) SPEND(1213);
                uint32_t cam_ptr = call_camera_get(c, cam);
                uint32_t cpos;
                if (cam == 0) {
                    mat_copy8(c, saved_parent, parent_mat);
                    cpos = SCRATCH_BASE;
                } else {
                    mat_copy8(c, saved_out, mat_out);
                    mat_copy8(c, parent_mat, saved_parent);
                    cpos = cam_ptr;
                }
                *EDIT(int16_t, SCRATCH_BASE + 0x60u) = (int16_t)(*VIEW(int16_t, cpos + 0u) - *VIEW(int16_t, inst + 0x58u));
                *EDIT(int16_t, SCRATCH_BASE + 0x62u) = (int16_t)(*VIEW(int16_t, cpos + 2u) - *VIEW(int16_t, inst + 0x5Au));
                *EDIT(int16_t, SCRATCH_BASE + 0x64u) = (int16_t)(*VIEW(int16_t, cpos + 4u) - *VIEW(int16_t, inst + 0x5Cu));

                c->r[4] = SCRATCH_BASE + 0x60u;
                CALL(MATH3D_NORMALIZE_FN);
                mat_transpose3(c, SCRATCH_BASE + 0x38u, parent_mat);

                gte_load_rot(c, SCRATCH_BASE + 0x38u);
                *EDIT(int16_t, GTE_SVEC_IN + 0u) = *VIEW(int16_t, SCRATCH_BASE + 0x60u);
                *EDIT(int16_t, GTE_SVEC_IN + 2u) = *VIEW(int16_t, SCRATCH_BASE + 0x62u);
                *EDIT(int16_t, GTE_SVEC_IN + 4u) = *VIEW(int16_t, SCRATCH_BASE + 0x64u);
                CALL(GTE_ROT_VEC);

                int16_t lx = *VIEW(int16_t, GTE_IR_OUT + 0u);
                *EDIT(int16_t, SCRATCH_BASE + 0x68u) = lx;
                *EDIT(int16_t, SCRATCH_BASE + 0x6Au) = *VIEW(int16_t, GTE_IR_OUT + 4u);
                *EDIT(int16_t, SCRATCH_BASE + 0x6Cu) = *VIEW(int16_t, GTE_IR_OUT + 8u);

                int32_t clamped = (int32_t)lx;
                if (clamped > 4095) clamped = 4095;
                if (clamped <= -4096) clamped = -4095;
                c->r[4] = (uint32_t)((0x1000000 - clamped * clamped) >> 12);
                CALL(MATH3D_SQRT_FN);
                c->r[4] = (uint32_t)clamped;
                c->r[5] = c->r[0];
                CALL(MATH3D_ATAN2_EXACT);
                int32_t ang = (int32_t)c->r[0] & 2047;
                if (ang > 1024) ang = 2048 - ang;
                int32_t a73 = ang + 73;
                int32_t bucket = (int32_t)(((int64_t)a73 * (int64_t)0x6f74ae27) >> 38) - (a73 < 0 ? -1 : 0);

                *EDIT(int32_t, parent_mat + 0x14u) = (int32_t)*VIEW(int16_t, SCRATCH_BASE + 0x08u);
                *EDIT(int32_t, parent_mat + 0x18u) = (int32_t)*VIEW(int16_t, SCRATCH_BASE + 0x0Au);
                *EDIT(int32_t, parent_mat + 0x1Cu) = (int32_t)*VIEW(int16_t, SCRATCH_BASE + 0x0Cu);

                uint32_t wc = *VIEW(uint32_t, cam_ptr + 0x68u);
                gte_mul_mat_full(c, mv, wc, parent_mat);
                gte_load_rot(c, mv);
                gte_load_trans(c, mv);

                *EDIT(int16_t, v0 + 0u) = 0;
                *EDIT(int16_t, v0 + 2u) = 0;
                *EDIT(int16_t, v0 + 4u) = 0;
                *EDIT(int16_t, v0 + 6u) = 0;
                c->r[4] = v0; c->r[5] = sxy0; c->r[6] = p_out; c->r[7] = fl_out;
                CALL(ROT_TRANS_PERS_FN);
                *EDIT(int16_t, v0 + 0u) = (int16_t)(*VIEW(int16_t, v0 + 0u) + 256);
                c->r[4] = v0; c->r[5] = sxy1; c->r[6] = p_out; c->r[7] = fl_out;
                CALL(ROT_TRANS_PERS_FN);

                int16_t dx = (int16_t)(*VIEW(int16_t, sxy1 + 0u) - *VIEW(int16_t, sxy0 + 0u));
                int16_t dy = (int16_t)(*VIEW(int16_t, sxy1 + 2u) - *VIEW(int16_t, sxy0 + 2u));
                int32_t screen_ang = call_atan2(c, (int32_t)dy, (int32_t)dx);

                int32_t frame = (int32_t)*VIEW(int16_t, inst + 0x9Eu);
                int16_t sprite_idx;
                if (*VIEW(int16_t, SCRATCH_BASE + 0x68u) < 0) {
                    screen_ang += 2048;
                    sprite_idx = (int16_t)(bucket * 5 + ((frame + 4) % 5) + 1);
                } else {
                    sprite_idx = (int16_t)(bucket * 5 - (int16_t)((frame % 5) - 5));
                }

                mat_set_identity3(c, SCRATCH_FACADE_MAT);
                c->r[4] = (uint32_t)(1024 - screen_ang);
                c->r[5] = SCRATCH_FACADE_MAT;
                CALL(ROT_MATRIX_X_FN);
                c->r[4] = 1024u;
                c->r[5] = SCRATCH_FACADE_MAT;
                CALL(ROT_MATRIX_Y_FN);

                uint32_t inv_wc = *VIEW(uint32_t, cam_ptr + 0x70u);
                gte_mul_mat3(c, SCRATCH_FACADE_MAT, inv_wc, SCRATCH_FACADE_MAT);
                *EDIT(int16_t, SCRATCH_FACADE_MAT + 0x12u) = sprite_idx;

                if (cam == 0) {
                    mat_copy8(c, mat_out, SCRATCH_FACADE_MAT);
                } else {
                    mat_copy8(c, *VIEW(uint32_t, MATPOOL_CUR_ADDR) + (uint32_t)((cam - 1) << 5) + 8u, SCRATCH_FACADE_MAT);
                    mat_copy8(c, mat_out, saved_out);
                }
            }
        }
    } else if ((flags & 16u) != 0u) {
        /* Screen-aligned billboard (single viewport camera) */
        mat_set_identity3(c, SCRATCH_FACADE_MAT);
        if (scaled != 0u) {
            c->r[4] = SCRATCH_FACADE_MAT;
            c->r[5] = SCRATCH_SCALE_VEC;
            CALL(SCALE_MATRIX_FN);
        }
        if (*VIEW(int16_t, inst + 0x62u) != 0) {
            c->r[4] = (uint32_t)(int32_t)*VIEW(int16_t, inst + 0x62u);
            c->r[5] = SCRATCH_FACADE_MAT;
            CALL(ROT_MATRIX_Y_FN);
        }
        uint32_t cam0 = *VIEW(uint32_t, gt_ptr(c) + 0x64u);
        c->r[4] = (uint32_t)((int32_t)*VIEW(int16_t, cam0 + 0u) + (int32_t)*VIEW(int16_t, cam0 + 2u));
        c->r[5] = SCRATCH_FACADE_MAT;
        CALL(ROT_MATRIX_Y_FN);
        c->r[4] = 1024u;
        c->r[5] = SCRATCH_FACADE_MAT;
        CALL(ROT_MATRIX_X_FN);

        uint32_t inv_wc = *VIEW(uint32_t, *VIEW(uint32_t, gt_ptr(c) + 0x64u) + 0x70u);
        gte_mul_mat3(c, SCRATCH_FACADE_MAT, inv_wc, SCRATCH_FACADE_MAT);
        mat_copy8(c, mat_out, SCRATCH_FACADE_MAT);
        return;
    } else {
        SPEND(28);
        return;
    }

    if (num_cams != 0) {
        uint32_t dst_override = *VIEW(uint32_t, FACADE_DST_OVERRIDE);
        uint32_t node = *VIEW(uint32_t, MATPOOL_CUR_ADDR);
        *EDIT(uint32_t, node + 4u) = (dst_override != 0u) ? dst_override : mat_out;
        *EDIT(uint32_t, node + 0u) = *VIEW(uint32_t, FACADE_LIST_HEAD);
        *EDIT(uint32_t, FACADE_LIST_HEAD) = node;
        *EDIT(uint32_t, MATPOOL_CUR_ADDR) = node + 104u;
    }
}

/* 0x8C0934E0: PIPE3D_CheckInstanceDirty — update matrix-dirty flags (bits 6..8 of flags2) */
PORT(8c0934e0) {
    ENTER(0x8c0934e0u);
    uint32_t inst = c->r[4];
    uint32_t flags = *VIEW(uint32_t, inst + 0x18u);
    uint32_t out = (flags & 64u) ? 128u : 0u;
    if (*VIEW(uint32_t, inst + 0x58u) != *VIEW(uint32_t, inst + 0x70u) ||
        *VIEW(uint32_t, inst + 0x5Cu) != *VIEW(uint32_t, inst + 0x74u) ||
        *VIEW(uint32_t, inst + 0x60u) != *VIEW(uint32_t, inst + 0x78u) ||
        *VIEW(uint32_t, inst + 0x64u) != *VIEW(uint32_t, inst + 0x7Cu) ||
        *VIEW(uint32_t, inst + 0x68u) != *VIEW(uint32_t, inst + 0x80u) ||
        *VIEW(uint32_t, inst + 0x6Cu) != *VIEW(uint32_t, inst + 0x84u) ||
        *VIEW(uint32_t, inst + 0x30u) == 0u ||
        (flags & 256u) != 0u) {
        out |= 64u;
    }
    *EDIT(uint32_t, inst + 0x18u) = (flags & ~448u) | out;
}

/* 0x8C093560: PIPE3D_CalcBounds — compute world-space AABB half-extents for an instance */
PORT(8c093560) {
    ENTER(0x8c093560u);
    uint32_t inst = c->r[4];
    uint32_t obj = *VIEW(uint32_t, inst + 0x1Cu);
    uint32_t model = *VIEW(uint32_t, *VIEW(uint32_t, obj + 0x10u) + ((uint32_t)(int32_t)*VIEW(int16_t, inst + 0xA2u) << 2));

    if (*VIEW(int16_t, model + 0x06u) == 1) {
        uint32_t seg = *VIEW(uint32_t, model + 0x18u);
        if (*VIEW(uint32_t, seg + 0x1Cu) == 1u &&
            *VIEW(uint32_t, seg + 0x24u) == 0u &&
            *VIEW(uint32_t, seg + 0x14u) == 0u) {
            *EDIT(uint32_t, inst + 0xD4u) = *VIEW(uint32_t, model + 0x28u);
            *EDIT(int16_t,  inst + 0xD8u) = *VIEW(int16_t,  model + 0x2Cu);
            return;
        }
    }

    int16_t bx = *VIEW(int16_t, model + 0x28u);
    int16_t by = *VIEW(int16_t, model + 0x2Au);
    int16_t bz = *VIEW(int16_t, model + 0x2Cu);
    if ((bx | by | bz) == 0 ||
        (*VIEW(uint32_t, inst + 0x60u) == 0u && *VIEW(int16_t, inst + 0x64u) == 0)) {
        *EDIT(int16_t, inst + 0xD4u) = bx;
        *EDIT(int16_t, inst + 0xD6u) = by;
        *EDIT(int16_t, inst + 0xD8u) = bz;
        return;
    }

    gte_load_rot(c, *VIEW(uint32_t, inst + 0x30u));
    const int16_t corners[4][3] = {
        { bx, by, bz },
        { bx, by, (int16_t)-bz },
        { bx, (int16_t)-by, bz },
        { bx, (int16_t)-by, (int16_t)-bz },
    };

    int32_t mx = 0, my = 0, mz = 0;
    for (int k = 0; k < 4; k++) {
        *EDIT(int16_t, SCRATCH_BASE + 0x10u) = corners[k][0];
        *EDIT(int16_t, SCRATCH_BASE + 0x12u) = corners[k][1];
        *EDIT(int16_t, SCRATCH_BASE + 0x14u) = corners[k][2];
        *EDIT(int16_t, GTE_SVEC_IN + 0u) = corners[k][0];
        *EDIT(int16_t, GTE_SVEC_IN + 2u) = corners[k][1];
        *EDIT(int16_t, GTE_SVEC_IN + 4u) = corners[k][2];
        CALL(GTE_ROT_VEC);
        int32_t rx = *VIEW(int32_t, GTE_IR_OUT + 0u);
        int32_t ry = *VIEW(int32_t, GTE_IR_OUT + 4u);
        int32_t rz = *VIEW(int32_t, GTE_IR_OUT + 8u);
        *EDIT(int32_t, SCRATCH_BASE + 0x18u) = rx;
        *EDIT(int32_t, SCRATCH_BASE + 0x1Cu) = ry;
        *EDIT(int32_t, SCRATCH_BASE + 0x20u) = rz;
        int32_t ax = rx < 0 ? -rx : rx;
        int32_t ay = ry < 0 ? -ry : ry;
        int32_t az = rz < 0 ? -rz : rz;
        if (ax > mx) mx = ax;
        if (ay > my) my = ay;
        if (az > mz) mz = az;
    }

    *EDIT(int16_t, inst + 0xD4u) = (int16_t)mx;
    *EDIT(int16_t, inst + 0xD6u) = (int16_t)my;
    *EDIT(int16_t, inst + 0xD8u) = (int16_t)mz;
}

/* 0x8C0938C0: PIPE3D_SetUpFacadeMatrices2 — swap facade rotation matrices for split-screen camera 1..3 */
PORT(8c0938c0) {
    ENTER(0x8c0938c0u);
    uint32_t idx = c->r[4] - 1u;
    uint32_t node = *VIEW(uint32_t, FACADE_LIST_HEAD);
    if (idx > 2u || node == 0u) return;

    uint32_t off = idx << 5;
    for (;;) {
        uint32_t dst = *VIEW(uint32_t, node + 4u);
        uint32_t src = node + off + 8u;
        for (uint32_t i = 0; i < 5u; i++) {
            *EDIT(uint32_t, dst + (i << 2)) = *VIEW(uint32_t, src + (i << 2));
        }
        node = *VIEW(uint32_t, node + 0u);
        if (node == 0u) break;
        SPEND(18);
    }
}

/* 0x8C093920: PIPE3D_InstanceListTransform — build per-instance world matrices for all active instances */
PORT(8c093920) {
    ENTER(0x8c093920u);
    uint32_t gt = c->r[4];
    int32_t num_cams = (int32_t)c->r[5];
    uint32_t mat_cur = *VIEW(uint32_t, gt + 0x17D84u);
    uint32_t inst = *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x68u) + 4u);

    uint32_t cam0 = call_camera_get(c, 0);
    *EDIT(int16_t, SCRATCH_BASE + 0u) = *VIEW(int16_t, cam0 + 0u);
    *EDIT(int16_t, SCRATCH_BASE + 2u) = *VIEW(int16_t, cam0 + 2u);
    *EDIT(int16_t, SCRATCH_BASE + 4u) = *VIEW(int16_t, cam0 + 4u);
    *EDIT(uint32_t, FACADE_LIST_HEAD) = 0u;
    *EDIT(int16_t, SCRATCH_NUM_CAMS) = (int16_t)num_cams;

    if (inst == 0u) {
        *EDIT(uint32_t, gt + 0x17D84u) = mat_cur;
        return;
    }

    FRAME(16);
    for (int first = 1; inst != 0u; first = 0) {
        if (!first) SPEND(839);
        if ((*VIEW(uint32_t, inst + 0x10u) & 0x80000000u) == 0u) {
            c->r[4] = inst;
            CALL(0x8c0934e0u);
            uint32_t obj = *VIEW(uint32_t, inst + 0x1Cu);
            c->r[4] = inst;
            c->r[5] = obj;
            c->r[6] = *VIEW(uint32_t, inst + 0xACu);
            CALL(0x8c0954c0u);
            uint32_t model = c->r[0];

            if (model != *VIEW(uint32_t, inst + 0xA8u)) {
                *EDIT(uint32_t, inst + 0x18u) = *VIEW(uint32_t, inst + 0x18u) | 64u;
            }
            *EDIT(uint32_t, inst + 0xA8u) = model;

            uint32_t next_mat = mat_cur + ((uint32_t)(int32_t)*VIEW(int16_t, model + 0x06u) << 5) + 32u;
            if (next_mat > *VIEW(uint32_t, gt + 0x17D88u)) {
                *EDIT(uint32_t, c->r[15] + 0u) = FMT_MATPOOL_OVERFLOW;
                *EDIT(uint32_t, c->r[15] + 4u) = *VIEW(uint32_t, *VIEW(uint32_t, inst + 0x1Cu) + 0x28u);
                CALL(FONT_PRINT_FN);
                *EDIT(uint32_t, inst + 0x30u) = 0u;
            } else {
                *EDIT(uint32_t, MATPOOL_CUR_ADDR) = next_mat;
                if ((*VIEW(uint32_t, obj + 0x00u) & 64u) != 0u && *VIEW(int16_t, model + 0x06u) == 1) {
                    /* Single-segment billboard object */
                    *EDIT(int32_t, SCRATCH_BASE + 0x18u) = (int32_t)*VIEW(int16_t, SCRATCH_BASE + 0u) - (int32_t)*VIEW(int16_t, inst + 0x58u);
                    *EDIT(int32_t, SCRATCH_BASE + 0x1Cu) = (int32_t)*VIEW(int16_t, SCRATCH_BASE + 2u) - (int32_t)*VIEW(int16_t, inst + 0x5Au);
                    *EDIT(int32_t, SCRATCH_BASE + 0x20u) = (int32_t)*VIEW(int16_t, SCRATCH_BASE + 4u) - (int32_t)*VIEW(int16_t, inst + 0x5Cu);
                    c->r[4] = SCRATCH_BASE + 0x18u;
                    CALL(MATH3D_LEN_XY_FN);
                    *EDIT(int16_t, SCRATCH_BASE + 0x10u) = (int16_t)(call_atan2(c, (int32_t)c->r[0], *VIEW(int32_t, SCRATCH_BASE + 0x20u)) + 3072);
                    *EDIT(int16_t, SCRATCH_BASE + 0x14u) = (int16_t)(call_atan2(c, *VIEW(int32_t, SCRATCH_BASE + 0x1Cu), *VIEW(int32_t, SCRATCH_BASE + 0x18u)) + 1024);
                    *EDIT(int16_t, SCRATCH_BASE + 0x12u) = 0;

                    c->r[4] = SCRATCH_BASE + 0x10u;
                    c->r[5] = SCRATCH_MAT_POOL;
                    CALL(ROT_MATRIX_YXZ_FN);
                    *EDIT(int32_t, SCRATCH_MAT_POOL + 0x14u) = (int32_t)*VIEW(int16_t, inst + 0x58u);
                    *EDIT(int32_t, SCRATCH_MAT_POOL + 0x18u) = (int32_t)*VIEW(int16_t, inst + 0x5Au);
                    *EDIT(int32_t, SCRATCH_MAT_POOL + 0x1Cu) = (int32_t)*VIEW(int16_t, inst + 0x5Cu);

                    *EDIT(uint32_t, inst + 0x34u) = *VIEW(uint32_t, inst + 0x30u);
                    *EDIT(uint32_t, inst + 0x30u) = mat_cur;

                    if (*VIEW(uint32_t, model + 0x20u) != 0u || *VIEW(int16_t, model + 0x24u) != 0) {
                        gte_load_rot(c, SCRATCH_MAT_POOL);
                        *EDIT(int16_t, GTE_SVEC_IN + 0u) = *VIEW(int16_t, model + 0x20u);
                        *EDIT(int16_t, GTE_SVEC_IN + 2u) = *VIEW(int16_t, model + 0x22u);
                        *EDIT(int16_t, GTE_SVEC_IN + 4u) = *VIEW(int16_t, model + 0x24u);
                        CALL(GTE_ROT_VEC);
                        int32_t ox = *VIEW(int32_t, GTE_IR_OUT + 0u);
                        int32_t oy = *VIEW(int32_t, GTE_IR_OUT + 4u);
                        int32_t oz = *VIEW(int32_t, GTE_IR_OUT + 8u);
                        *EDIT(int32_t, SCRATCH_BASE + 0x18u) = ox;
                        *EDIT(int32_t, SCRATCH_BASE + 0x1Cu) = oy;
                        *EDIT(int32_t, SCRATCH_BASE + 0x20u) = oz;
                        *EDIT(int32_t, inst + 0xC8u) = ox + *VIEW(int32_t, SCRATCH_MAT_POOL + 0x14u);
                        *EDIT(int32_t, inst + 0xCCu) = oy + *VIEW(int32_t, SCRATCH_MAT_POOL + 0x18u);
                        *EDIT(int32_t, inst + 0xD0u) = oz + *VIEW(int32_t, SCRATCH_MAT_POOL + 0x1Cu);
                    } else {
                        *EDIT(int32_t, inst + 0xC8u) = *VIEW(int32_t, SCRATCH_MAT_POOL + 0x14u);
                        *EDIT(int32_t, inst + 0xCCu) = *VIEW(int32_t, SCRATCH_MAT_POOL + 0x18u);
                        *EDIT(int32_t, inst + 0xD0u) = *VIEW(int32_t, SCRATCH_MAT_POOL + 0x1Cu);
                    }

                    mat_copy8(c, mat_cur, SCRATCH_MAT_POOL);
                    if (num_cams > 1) {
                        for (int32_t cam = 1; cam < num_cams; cam++) {
                            if (cam > 1) SPEND(95);
                            uint32_t cptr = call_camera_get(c, cam);
                            *EDIT(int32_t, SCRATCH_BASE + 0x18u) = (int32_t)*VIEW(int16_t, cptr + 0u) - (int32_t)*VIEW(int16_t, inst + 0x58u);
                            *EDIT(int32_t, SCRATCH_BASE + 0x1Cu) = (int32_t)*VIEW(int16_t, cptr + 2u) - (int32_t)*VIEW(int16_t, inst + 0x5Au);
                            *EDIT(int32_t, SCRATCH_BASE + 0x20u) = (int32_t)*VIEW(int16_t, cptr + 4u) - (int32_t)*VIEW(int16_t, inst + 0x5Cu);
                            c->r[4] = SCRATCH_BASE + 0x18u;
                            CALL(MATH3D_LEN_XY_FN);
                            *EDIT(int16_t, SCRATCH_BASE + 0x10u) = (int16_t)(call_atan2(c, (int32_t)c->r[0], *VIEW(int32_t, SCRATCH_BASE + 0x20u)) + 3072);
                            *EDIT(int16_t, SCRATCH_BASE + 0x14u) = (int16_t)(call_atan2(c, *VIEW(int32_t, SCRATCH_BASE + 0x1Cu), *VIEW(int32_t, SCRATCH_BASE + 0x18u)) + 1024);
                            *EDIT(int16_t, SCRATCH_BASE + 0x12u) = 0;

                            c->r[4] = SCRATCH_BASE + 0x10u;
                            c->r[5] = SCRATCH_MAT_POOL;
                            CALL(ROT_MATRIX_YXZ_FN);
                            *EDIT(int32_t, SCRATCH_MAT_POOL + 0x14u) = (int32_t)*VIEW(int16_t, inst + 0x58u);
                            *EDIT(int32_t, SCRATCH_MAT_POOL + 0x18u) = (int32_t)*VIEW(int16_t, inst + 0x5Au);
                            *EDIT(int32_t, SCRATCH_MAT_POOL + 0x1Cu) = (int32_t)*VIEW(int16_t, inst + 0x5Cu);
                            mat_copy8(c, *VIEW(uint32_t, MATPOOL_CUR_ADDR) + (uint32_t)((cam - 1) << 5) + 8u, SCRATCH_MAT_POOL);
                        }
                        uint32_t node = *VIEW(uint32_t, MATPOOL_CUR_ADDR);
                        *EDIT(uint32_t, node + 4u) = mat_cur;
                        *EDIT(uint32_t, node + 0u) = *VIEW(uint32_t, FACADE_LIST_HEAD);
                        *EDIT(uint32_t, FACADE_LIST_HEAD) = node;
                        *EDIT(uint32_t, MATPOOL_CUR_ADDR) = node + 104u;
                    }
                } else {
                    int dirty = (*VIEW(uint32_t, inst + 0x18u) & 64u) != 0u;
                    if (*VIEW(int16_t, model + 0x2Eu) != 0) {
                        c->r[4] = inst; c->r[5] = obj; c->r[6] = mat_cur; c->r[7] = model;
                        CALL(dirty ? 0x8c094060u : 0x8c094b40u);
                    } else {
                        c->r[4] = inst; c->r[5] = obj; c->r[6] = mat_cur; c->r[7] = model;
                        CALL(dirty ? 0x8c091a40u : 0x8c091be0u);
                    }
                    if (dirty) {
                        if (*VIEW(uint32_t, model + 0x20u) != 0u || *VIEW(int16_t, model + 0x24u) != 0) {
                            gte_load_rot(c, mat_cur);
                            *EDIT(int16_t, GTE_SVEC_IN + 0u) = *VIEW(int16_t, model + 0x20u);
                            *EDIT(int16_t, GTE_SVEC_IN + 2u) = *VIEW(int16_t, model + 0x22u);
                            *EDIT(int16_t, GTE_SVEC_IN + 4u) = *VIEW(int16_t, model + 0x24u);
                            CALL(GTE_ROT_VEC);
                            *EDIT(int32_t, inst + 0xC8u) = *VIEW(int32_t, GTE_IR_OUT + 0u) + *VIEW(int32_t, mat_cur + 0x14u);
                            *EDIT(int32_t, inst + 0xCCu) = *VIEW(int32_t, GTE_IR_OUT + 4u) + *VIEW(int32_t, mat_cur + 0x18u);
                            *EDIT(int32_t, inst + 0xD0u) = *VIEW(int32_t, GTE_IR_OUT + 8u) + *VIEW(int32_t, mat_cur + 0x1Cu);
                        } else {
                            *EDIT(int32_t, inst + 0xC8u) = *VIEW(int32_t, mat_cur + 0x14u);
                            *EDIT(int32_t, inst + 0xCCu) = *VIEW(int32_t, mat_cur + 0x18u);
                            *EDIT(int32_t, inst + 0xD0u) = *VIEW(int32_t, mat_cur + 0x1Cu);
                        }
                    }
                }
                mat_cur = *VIEW(uint32_t, MATPOOL_CUR_ADDR);
            }

            uint32_t dstate = *VIEW(uint32_t, inst + 0x18u) & 192u;
            if (dstate == 64u) {
                uint32_t cur_m = *VIEW(uint32_t, *VIEW(uint32_t, *VIEW(uint32_t, inst + 0x1Cu) + 0x10u) + ((uint32_t)(int32_t)*VIEW(int16_t, inst + 0xA2u) << 2));
                int16_t mx = *VIEW(int16_t, cur_m + 0x2Cu);
                int16_t my = *VIEW(int16_t, cur_m + 0x2Au);
                int16_t mz = *VIEW(int16_t, cur_m + 0x28u);
                if (mx < my) mx = my;
                if (mx < mz) mx = mz;
                int16_t pad = (int16_t)(mx + (mx >> 1));
                *EDIT(int16_t, inst + 0xD8u) = pad;
                *EDIT(int16_t, inst + 0xD6u) = pad;
                *EDIT(int16_t, inst + 0xD4u) = pad;
            } else if (dstate == 128u) {
                c->r[4] = inst;
                CALL(0x8c093560u);
            }
        }
        inst = *VIEW(uint32_t, inst + 8u);
    }

    *EDIT(uint32_t, gt + 0x17D84u) = mat_cur;
}

/* 0x8C094060: PIPE3D_BuildAnimMatrices — decode articulated G2Anim channels into segment matrices */
PORT(8c094060) {
    ENTER(0x8c094060u);
    uint32_t inst = c->r[4];
    uint32_t obj = c->r[5];
    uint32_t mat_out = c->r[6];
    uint32_t model = c->r[7];

    uint32_t extra_rot = *VIEW(uint32_t, inst + 0xA4u);
    int16_t num_anims = *VIEW(int16_t, obj + 0x0Eu);
    if ((int32_t)(uint16_t)*VIEW(int16_t, inst + 0x6Eu) >= (int32_t)num_anims) {
        *EDIT(int16_t, inst + 0x6Eu) = (int16_t)(num_anims - 1);
    }

    uint32_t anim_idx = (uint16_t)*VIEW(int16_t, inst + 0x6Eu);
    uint32_t anim = *VIEW(uint32_t, *VIEW(uint32_t, obj + 0x14u) + (anim_idx << 2));
    int16_t num_frames = *VIEW(int16_t, anim + 2u);
    if (*VIEW(int16_t, inst + 0x5Eu) >= num_frames) {
        *EDIT(int16_t, inst + 0x5Eu) = (int16_t)(num_frames - 1);
    }

    if (*VIEW(int16_t, inst + 0x6Eu) != *VIEW(int16_t, inst + 0x86u)) {
        c->r[4] = inst; c->r[5] = model; c->r[6] = anim;
        CALL(ANIM_SWITCH_FN);
    }
    if (*VIEW(int16_t, inst + 0x5Eu) < *VIEW(int16_t, inst + 0x76u)) {
        c->r[4] = inst; c->r[5] = model; c->r[6] = anim;
        CALL(ANIM_REWIND_FN);
    }

    *EDIT(uint32_t, SCRATCH_ANIM_STREAM + 0x08u) = anim;
    *EDIT(uint32_t, SCRATCH_ANIM_STREAM + 0x00u) = *VIEW(uint32_t, anim + 8u);
    *EDIT(int16_t,  SCRATCH_ANIM_STREAM + 0x04u) = *VIEW(int16_t, inst + 0x76u);
    *EDIT(int16_t,  SCRATCH_ANIM_STREAM + 0x06u) = *VIEW(int16_t, inst + 0x5Eu);
    uint32_t ch_blk = *VIEW(uint32_t, inst + 0x98u);
    *EDIT(uint32_t, SCRATCH_ANIM_STREAM + 0x0Cu) = ch_blk;
    *EDIT(uint32_t, SCRATCH_ANIM_STREAM + 0x14u) = 8u;
    *EDIT(uint32_t, SCRATCH_ANIM_STREAM + 0x10u) = ch_blk + 4u;
    *EDIT(int16_t,  inst + 0x76u) = *VIEW(int16_t, inst + 0x5Eu);

    int32_t flag_rem = 8;
    uint32_t flag_blk = *VIEW(uint32_t, inst + 0x94u);
    uint32_t flag_ptr = flag_blk + 4u;
    *EDIT(uint32_t, inst + 0x34u) = *VIEW(uint32_t, inst + 0x30u);

    uint32_t base_mat;
    if ((uint32_t)(int32_t)*VIEW(int16_t, model + 0x06u) <= 22u) {
        base_mat = SCRATCH_MAT_POOL;
        *EDIT(uint32_t, FACADE_DST_OVERRIDE) = mat_out + 32u;
    } else {
        base_mat = mat_out;
    }
    *EDIT(uint32_t, inst + 0x30u) = base_mat + 32u;

    uint32_t scaled = 0u;
    if (*VIEW(int16_t, inst + 0x64u) != 0 || *VIEW(uint32_t, inst + 0x60u) != 0u) {
        c->r[4] = inst + 0x60u;
        c->r[5] = base_mat;
        CALL(ROT_MATRIX_FN);
    } else {
        mat_set_identity3(c, base_mat);
    }

    if (*VIEW(int16_t, inst + 0x6Cu) != 0x1000 || *VIEW(uint32_t, inst + 0x68u) != 0x10001000u) {
        *EDIT(int32_t, SCRATCH_SCALE_VEC + 0u) = (int32_t)*VIEW(int16_t, inst + 0x68u);
        *EDIT(int32_t, SCRATCH_SCALE_VEC + 4u) = (int32_t)*VIEW(int16_t, inst + 0x6Au);
        *EDIT(int32_t, SCRATCH_SCALE_VEC + 8u) = (int32_t)*VIEW(int16_t, inst + 0x6Cu);
        c->r[4] = base_mat;
        c->r[5] = SCRATCH_SCALE_VEC;
        CALL(SCALE_MATRIX_FN);
        scaled = 1u;
    }

    *EDIT(int32_t, base_mat + 0x14u) = (int32_t)*VIEW(int16_t, inst + 0x58u);
    *EDIT(int32_t, base_mat + 0x18u) = (int32_t)*VIEW(int16_t, inst + 0x5Au);
    *EDIT(int32_t, base_mat + 0x1Cu) = (int32_t)*VIEW(int16_t, inst + 0x5Cu);

    int32_t nsegs = (int32_t)*VIEW(int16_t, model + 0x06u);
    if (nsegs > 0) {
        FRAME(8);
        uint32_t seg = *VIEW(uint32_t, model + 0x18u);
        uint32_t cur_mat = base_mat + 32u;
        for (int32_t i = 0; i < nsegs; i++, cur_mat += 32u, seg += 24u) {
            if (i > 0) SPEND(1016);
            int32_t sflags = (int32_t)*VIEW(int16_t, flag_ptr);
            flag_ptr += 2u;
            int32_t parent_idx = (int32_t)*VIEW(int16_t, seg + 0x12u);
            uint32_t parent_mat = base_mat + ((uint32_t)parent_idx << 5) + 32u;

            if ((sflags & 0x1C7) != 0 || extra_rot != 0u) {
                if ((sflags & 7) != 0) {
                    int16_t rx = 0, ry = 0, rz = 0;
                    if (sflags & 1) { c->r[4] = SCRATCH_ANIM_STREAM; CALL(ANIM_READ_CHANNEL_FN); rx = (int16_t)c->r[0]; }
                    *EDIT(int16_t, SCRATCH_BASE + 0x10u) = rx;
                    if (sflags & 2) { c->r[4] = SCRATCH_ANIM_STREAM; CALL(ANIM_READ_CHANNEL_FN); ry = (int16_t)c->r[0]; }
                    *EDIT(int16_t, SCRATCH_BASE + 0x12u) = ry;
                    if (sflags & 4) { c->r[4] = SCRATCH_ANIM_STREAM; CALL(ANIM_READ_CHANNEL_FN); rz = (int16_t)c->r[0]; }
                    *EDIT(int16_t, SCRATCH_BASE + 0x14u) = rz;
                    c->r[4] = SCRATCH_BASE + 0x10u;
                    c->r[5] = cur_mat;
                    CALL(ROT_MATRIX_YXZ_FN);
                } else {
                    mat_set_identity3(c, cur_mat);
                }

                if (extra_rot != 0u && (int32_t)*VIEW(int16_t, extra_rot + 6u) == i) {
                    if (*VIEW(int16_t, extra_rot + 0u) != 0) { c->r[4] = (uint32_t)(int32_t)*VIEW(int16_t, extra_rot + 0u); c->r[5] = cur_mat; CALL(ROT_MATRIX_X_FN); }
                    if (*VIEW(int16_t, extra_rot + 2u) != 0) { c->r[4] = (uint32_t)(int32_t)*VIEW(int16_t, extra_rot + 2u); c->r[5] = cur_mat; CALL(ROT_MATRIX_Y_FN); }
                    if (*VIEW(int16_t, extra_rot + 4u) != 0) { c->r[4] = (uint32_t)(int32_t)*VIEW(int16_t, extra_rot + 4u); c->r[5] = cur_mat; CALL(ROT_MATRIX_Z_FN); }
                    extra_rot = (*VIEW(int16_t, extra_rot + 14u) == -1) ? 0u : (extra_rot + 8u);
                }

                if ((sflags & 448) != 0) {
                    if (sflags & 64) {
                        c->r[4] = SCRATCH_ANIM_STREAM; CALL(ANIM_READ_CHANNEL_FN);
                        int32_t v = (int32_t)c->r[0] << 2;
                        *EDIT(int32_t, SCRATCH_SCALE_VEC + 0u) = v;
                        if (v != 0x1000) scaled = 1u;
                    } else {
                        *EDIT(int32_t, SCRATCH_SCALE_VEC + 0u) = 0x1000;
                    }
                    if (sflags & 128) {
                        c->r[4] = SCRATCH_ANIM_STREAM; CALL(ANIM_READ_CHANNEL_FN);
                        int32_t v = (int32_t)c->r[0] << 2;
                        *EDIT(int32_t, SCRATCH_SCALE_VEC + 4u) = v;
                        if (v != 0x1000) scaled = 1u;
                    } else {
                        *EDIT(int32_t, SCRATCH_SCALE_VEC + 4u) = 0x1000;
                    }
                    if (sflags & 256) {
                        c->r[4] = SCRATCH_ANIM_STREAM; CALL(ANIM_READ_CHANNEL_FN);
                        int32_t v = (int32_t)c->r[0] << 2;
                        *EDIT(int32_t, SCRATCH_SCALE_VEC + 8u) = v;
                        if (v != 0x1000) scaled = 1u;
                    } else {
                        *EDIT(int32_t, SCRATCH_SCALE_VEC + 8u) = 0x1000;
                    }
                    if (scaled != 0u) {
                        c->r[4] = cur_mat;
                        c->r[5] = SCRATCH_SCALE_VEC;
                        CALL(SCALE_MATRIX_FN);
                    }
                }

                gte_mul_mat3(c, SCRATCH_MUL_TMP, parent_mat, cur_mat);
                for (uint32_t j = 0; j < 9u; j++) {
                    *EDIT(int16_t, cur_mat + (j << 1)) = *VIEW(int16_t, SCRATCH_MUL_TMP + (j << 1));
                }

                if (extra_rot != 0u && (int32_t)*VIEW(int16_t, extra_rot + 6u) == i + 0x1000) {
                    if (*VIEW(int16_t, extra_rot + 0u) != 0) { c->r[4] = (uint32_t)(int32_t)*VIEW(int16_t, extra_rot + 0u); c->r[5] = cur_mat; CALL(ROT_MATRIX_X_FN); }
                    if (*VIEW(int16_t, extra_rot + 2u) != 0) { c->r[4] = (uint32_t)(int32_t)*VIEW(int16_t, extra_rot + 2u); c->r[5] = cur_mat; CALL(ROT_MATRIX_Y_FN); }
                    if (*VIEW(int16_t, extra_rot + 4u) != 0) { c->r[4] = (uint32_t)(int32_t)*VIEW(int16_t, extra_rot + 4u); c->r[5] = cur_mat; CALL(ROT_MATRIX_Z_FN); }
                    extra_rot = (*VIEW(int16_t, extra_rot + 14u) == -1) ? 0u : (extra_rot + 8u);
                }
            } else {
                mat_copy8(c, cur_mat, parent_mat);
            }

            if ((*VIEW(uint32_t, seg + 0x00u) & 27u) != 0u) {
                *EDIT(uint32_t, c->r[15]) = scaled;
                c->r[4] = seg;
                c->r[5] = cur_mat;
                c->r[6] = cur_mat;
                c->r[7] = inst;
                CALL(0x8c091dc0u);
            }

            if ((sflags & 56) != 0) {
                int16_t ox = (sflags & 8)  ? (c->r[4] = SCRATCH_ANIM_STREAM, CALL(ANIM_READ_CHANNEL_FN), (int16_t)c->r[0]) : *VIEW(int16_t, seg + 0x0Cu);
                *EDIT(int16_t, SCRATCH_MAT_A + 0u) = ox;
                int16_t oy = (sflags & 16) ? (c->r[4] = SCRATCH_ANIM_STREAM, CALL(ANIM_READ_CHANNEL_FN), (int16_t)c->r[0]) : *VIEW(int16_t, seg + 0x0Eu);
                *EDIT(int16_t, SCRATCH_MAT_A + 2u) = oy;
                int16_t oz = (sflags & 32) ? (c->r[4] = SCRATCH_ANIM_STREAM, CALL(ANIM_READ_CHANNEL_FN), (int16_t)c->r[0]) : *VIEW(int16_t, seg + 0x10u);
                *EDIT(int16_t, SCRATCH_MAT_A + 4u) = oz;
                gte_load_rot(c, parent_mat);
                *EDIT(int16_t, GTE_SVEC_IN + 0u) = ox;
                *EDIT(int16_t, GTE_SVEC_IN + 2u) = oy;
                *EDIT(int16_t, GTE_SVEC_IN + 4u) = oz;
            } else {
                gte_load_rot(c, parent_mat);
                *EDIT(int16_t, GTE_SVEC_IN + 0u) = *VIEW(int16_t, seg + 0x0Cu);
                *EDIT(int16_t, GTE_SVEC_IN + 2u) = *VIEW(int16_t, seg + 0x0Eu);
                *EDIT(int16_t, GTE_SVEC_IN + 4u) = *VIEW(int16_t, seg + 0x10u);
            }
            CALL(GTE_ROT_VEC);
            *EDIT(int32_t, cur_mat + 0x14u) = *VIEW(int32_t, GTE_IR_OUT + 0u) + *VIEW(int32_t, parent_mat + 0x14u);
            *EDIT(int32_t, cur_mat + 0x18u) = *VIEW(int32_t, GTE_IR_OUT + 4u) + *VIEW(int32_t, parent_mat + 0x18u);
            *EDIT(int32_t, cur_mat + 0x1Cu) = *VIEW(int32_t, GTE_IR_OUT + 8u) + *VIEW(int32_t, parent_mat + 0x1Cu);

            uint32_t fdst = *VIEW(uint32_t, FACADE_DST_OVERRIDE);
            if (fdst != 0u) *EDIT(uint32_t, FACADE_DST_OVERRIDE) = fdst + 32u;

            if (--flag_rem == 0) {
                flag_blk = *VIEW(uint32_t, flag_blk);
                if (flag_blk != 0u) {
                    flag_ptr = flag_blk + 4u;
                    flag_rem = 8;
                }
            }
        }
    }

    *EDIT(uint32_t, FACADE_DST_OVERRIDE) = 0u;
    int32_t final_nsegs = (int32_t)*VIEW(int16_t, model + 0x06u);
    if ((uint32_t)final_nsegs <= 22u) {
        *EDIT(uint32_t, inst + 0x30u) = mat_out + 32u;
        for (int32_t i = 0; i <= final_nsegs; i++) {
            if (i > 0) SPEND(36);
            mat_copy8(c, mat_out + ((uint32_t)i << 5), SCRATCH_MAT_POOL + ((uint32_t)i << 5));
        }
    }
}

/* 0x8C094B40: PIPE3D_BuildAnimMatricesCached — copy cached animated matrices, updating facade segments */
PORT(8c094b40) {
    ENTER(0x8c094b40u);
    uint32_t inst = c->r[4];
    uint32_t root_dst = c->r[6];
    uint32_t model = c->r[7];

    *EDIT(int32_t, SCRATCH_SCALE_VEC + 8u) = 0x1000;
    *EDIT(int32_t, SCRATCH_SCALE_VEC + 4u) = 0x1000;
    *EDIT(int32_t, SCRATCH_SCALE_VEC + 0u) = 0x1000;

    uint32_t prev = *VIEW(uint32_t, inst + 0x30u);
    *EDIT(uint32_t, inst + 0x34u) = prev;
    *EDIT(uint32_t, inst + 0x30u) = root_dst + 32u;
    mat_copy8(c, root_dst, prev - 32u);

    int32_t nsegs = (int32_t)*VIEW(int16_t, model + 0x06u);
    if (nsegs <= 0) return;

    FRAME(8);
    uint32_t seg = *VIEW(uint32_t, model + 0x18u);
    uint32_t dst = root_dst + 32u;
    for (int32_t i = 0; i < nsegs; i++, dst += 32u, prev += 32u, seg += 24u) {
        if (i > 0) SPEND(76);
        if ((*VIEW(uint32_t, seg + 0x00u) & 27u) != 0u) {
            *EDIT(uint32_t, c->r[15]) = 0u;
            c->r[4] = seg;
            c->r[5] = dst;
            c->r[6] = root_dst;
            c->r[7] = inst;
            CALL(0x8c091dc0u);
            *EDIT(uint32_t, dst + 0x14u) = *VIEW(uint32_t, prev + 0x14u);
            *EDIT(uint32_t, dst + 0x18u) = *VIEW(uint32_t, prev + 0x18u);
            *EDIT(uint32_t, dst + 0x1Cu) = *VIEW(uint32_t, prev + 0x1Cu);
        } else {
            mat_copy8(c, dst, prev);
        }
    }
}

/* 0x8C094C80: PIPE3D_ReflectMatrix — reflect a 3x4 transform matrix across a mirror plane */
PORT(8c094c80) {
    ENTER(0x8c094c80u);
    uint32_t out = c->r[4];
    uint32_t in = c->r[5];
    uint32_t plane = c->r[6];

    int16_t nx = *VIEW(int16_t, plane + 0u);
    int16_t ny = *VIEW(int16_t, plane + 2u);
    int16_t nz = *VIEW(int16_t, plane + 4u);
    int16_t dist = *VIEW(int16_t, plane + 6u);

    int16_t r00 = (int16_t)(0x1000 - (((int32_t)nx * nx) >> 12) - (((int32_t)nx * nx) >> 12));
    int16_t r01 = (int16_t)(-((((int32_t)nx * ny) >> 12) + (((int32_t)nx * ny) >> 12)));
    int16_t r02 = (int16_t)(-((((int32_t)nx * nz) >> 12) + (((int32_t)nx * nz) >> 12)));
    int16_t r11 = (int16_t)(0x1000 - (((int32_t)ny * ny) >> 12) - (((int32_t)ny * ny) >> 12));
    int16_t r12 = (int16_t)(-((((int32_t)ny * nz) >> 12) + (((int32_t)ny * nz) >> 12)));
    int16_t r22 = (int16_t)(0x1000 - (((int32_t)nz * nz) >> 12) - (((int32_t)nz * nz) >> 12));

    *EDIT(int16_t, GTE_ROT_MAT + 0u)  = r00;
    *EDIT(int16_t, GTE_ROT_MAT + 2u)  = r01;
    *EDIT(int16_t, GTE_ROT_MAT + 4u)  = r02;
    *EDIT(int16_t, GTE_ROT_MAT + 6u)  = r01;
    *EDIT(int16_t, GTE_ROT_MAT + 8u)  = r11;
    *EDIT(int16_t, GTE_ROT_MAT + 10u) = r12;
    *EDIT(int16_t, GTE_ROT_MAT + 12u) = r02;
    *EDIT(int16_t, GTE_ROT_MAT + 14u) = r12;
    *EDIT(int16_t, GTE_ROT_MAT + 16u) = r22;

    gte_mul_rot_col(c, out, in, 0u);
    gte_mul_rot_col(c, out, in, 2u);
    gte_mul_rot_col(c, out, in, 4u);

    int32_t tx = *VIEW(int32_t, in + 0x14u);
    int32_t ty = *VIEW(int32_t, in + 0x18u);
    int32_t tz = *VIEW(int32_t, in + 0x1Cu);
    int32_t k = (int32_t)(dist + dist) - ((tx * (int32_t)nx + ty * (int32_t)ny + tz * (int32_t)nz) >> 12);
    *EDIT(int32_t, out + 0x14u) = tx + ((k * (int32_t)nx) >> 11);
    *EDIT(int32_t, out + 0x18u) = ty + ((k * (int32_t)ny) >> 11);
    *EDIT(int32_t, out + 0x1Cu) = tz + ((k * (int32_t)nz) >> 11);
}

/* 0x8C094EC0: PIPE3D_TransformVertices — perspective-transform model vertices and optional normals */
PORT(8c094ec0) {
    ENTER(0x8c094ec0u);
    uint32_t verts = c->r[4];
    uint32_t out_v = c->r[5];
    uint32_t model = c->r[6];
    uint32_t wc = c->r[7];
    uint32_t mats = *VIEW(uint32_t, c->r[15] + 0u);
    uint32_t mirror = *VIEW(uint32_t, c->r[15] + 4u);
    int32_t seg_idx = *VIEW(int32_t, c->r[15] + 8u);

    uint32_t seg = *VIEW(uint32_t, model + 0x18u) + (uint32_t)(seg_idx * 24);
    uint32_t norm_out = *VIEW(uint32_t, NORMPOOL_CUR_ADDR);
    int32_t nsegs = (int32_t)*VIEW(int16_t, model + 0x06u);

    if (seg_idx < nsegs) {
        for (int first = 1; seg_idx < nsegs; first = 0, seg_idx++, seg += 24u) {
            if (!first) SPEND(646);
            int16_t last_v = *VIEW(int16_t, *VIEW(uint32_t, model + 0x18u) + (uint32_t)(seg_idx * 24) + 0x0Au);
            if (last_v == -1) continue;

            uint32_t v_cur = verts + ((uint32_t)(int32_t)*VIEW(int16_t, seg + 0x08u) << 3);
            uint32_t v_end = verts + ((uint32_t)(int32_t)*VIEW(int16_t, seg + 0x0Au) << 3);
            uint32_t seg_mat = mats + ((uint32_t)seg_idx << 5);
            uint32_t mv = SCRATCH_BASE;
            uint32_t refl = SCRATCH_BASE + 0x20u;

            if (mirror != 0u) {
                c->r[4] = refl; c->r[5] = seg_mat; c->r[6] = mirror;
                CALL(0x8c094c80u);
                gte_mul_mat_full(c, mv, wc, refl);
            } else {
                gte_mul_mat_full(c, mv, wc, seg_mat);
            }

            gte_load_rot(c, mv);
            gte_load_trans(c, mv);

            if (v_cur <= v_end) {
                for (int vf = 1; v_cur <= v_end; vf = 0, v_cur += 8u, out_v += 16u) {
                    if (!vf) SPEND(100);
                    *EDIT(int16_t, GTE_SVEC_IN + 0u) = *VIEW(int16_t, v_cur + 0u);
                    *EDIT(int16_t, GTE_SVEC_IN + 2u) = *VIEW(int16_t, v_cur + 2u);
                    *EDIT(int16_t, GTE_SVEC_IN + 4u) = *VIEW(int16_t, v_cur + 4u);
                    CALL(GTE_ROT_TRANS_PERS);
                    *EDIT(uint32_t, out_v + 0u) = *VIEW(uint32_t, GTE_SXY_OUT);
                    *EDIT(uint32_t, out_v + 8u) = *VIEW(uint32_t, GTE_FLAG_OUT);
                    *EDIT(uint32_t, out_v + 4u) = *VIEW(uint32_t, GTE_SZ_OUT);

                    if (*VIEW(uint32_t, PIPE3D_LIGHT_ENABLED) != 0u) {
                        uint32_t naddr = NORMAL_TABLE_ADDR + ((uint32_t)(uint16_t)*VIEW(int16_t, v_cur + 6u) << 3);
                        *EDIT(int16_t, GTE_SVEC_IN + 0u) = *VIEW(int16_t, naddr + 0u);
                        *EDIT(int16_t, GTE_SVEC_IN + 2u) = *VIEW(int16_t, naddr + 2u);
                        *EDIT(int16_t, GTE_SVEC_IN + 4u) = *VIEW(int16_t, naddr + 4u);
                        CALL(GTE_ROT_VEC);
                        *EDIT(uint32_t, norm_out + 0u) = *VIEW(uint32_t, GTE_IR_OUT + 0u);
                        *EDIT(uint32_t, norm_out + 4u) = *VIEW(uint32_t, GTE_IR_OUT + 4u);
                        *EDIT(uint32_t, norm_out + 8u) = *VIEW(uint32_t, GTE_IR_OUT + 8u);
                        norm_out += 12u;
                    }
                }
            }
        }
    }

    *EDIT(uint32_t, gt_ptr(c) + 0x18u) = *VIEW(uint32_t, GTE_OTZ_FLAG);
}

/* 0x8C0954C0: PIPE3D_SelectLODModel — pick LOD model pointer by camera distance */
PORT(8c0954c0) {
    ENTER(0x8c0954c0u);
    uint32_t inst = c->r[4];
    uint32_t obj = c->r[5];
    int32_t dist = (int32_t)c->r[6];
    uint32_t lod_tbl = *VIEW(uint32_t, obj + 0x3Cu);
    int32_t midx = (int32_t)*VIEW(int16_t, inst + 0xA2u);

    if (lod_tbl != 0u) {
        if ((*VIEW(uint32_t, inst + 0x18u) & 0x80000u) != 0u) {
            midx = 0;
        } else {
            int16_t count = *VIEW(int16_t, lod_tbl);
            lod_tbl += 2u;
            if ((*VIEW(uint32_t, inst + 0x10u) & 512u) == 0u) {
                dist = 0x40000000;
            }
            int32_t step = (int32_t)*VIEW(int16_t, obj + 0x0Cu);
            for (int first = 1; count != 0; first = 0) {
                if (!first) SPEND(10);
                int16_t thresh = *VIEW(int16_t, lod_tbl);
                lod_tbl += 2u;
                if ((int32_t)thresh >= dist) break;
                count--;
                midx += step;
            }
        }
    }

    *EDIT(int16_t, inst + 0xB0u) = (int16_t)midx;
    c->r[0] = *VIEW(uint32_t, *VIEW(uint32_t, obj + 0x10u) + ((uint32_t)midx << 2));
}

/* 0x8C095640: PIPE3D_PostTransformHook — empty stub in retail DC build */
PORT(8c095640) {
    ENTER(0x8c095640u);
}

/* 0x8C0956E0: PIPE3D_CullAndDrawInstances — frustum-cull, light, and draw all scene instances */
PORT(8c0956e0) {
    ENTER(0x8c0956e0u);
    uint32_t gt = c->r[4];
    uint32_t ot = c->r[5];
    uint32_t vpool = *VIEW(uint32_t, gt + 0x70u);
    uint32_t prim_pool = *VIEW(uint32_t, gt + 0x74u);
    uint32_t cam = *VIEW(uint32_t, gt + 0x64u);
    uint32_t wc = *VIEW(uint32_t, cam + 0x68u);
    uint32_t inst = *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x68u) + 4u);

    CALL(CAMERA_GET_INDEX_FN);
    uint32_t cam_idx = c->r[0];
    *EDIT(uint32_t, gt + 0x180ACu) = 0u;
    if (inst == 0u) return;

    FRAME(16);
    for (int first = 1; inst != 0u; first = 0) {
        if (!first) SPEND(397);
        if ((*VIEW(uint32_t, gt + 0x1810Cu) & 8u) == 0u || (*VIEW(uint32_t, inst + 0x14u) & 0x2000000u) != 0u) {
            uint32_t cur_m = *VIEW(uint32_t, *VIEW(uint32_t, *VIEW(uint32_t, inst + 0x1Cu) + 0x10u) + ((uint32_t)(int32_t)*VIEW(int16_t, inst + 0xA2u) << 2));
            int32_t neg_rad = -(int32_t)*VIEW(int16_t, cur_m + 0x26u);

            gte_load_rot(c, cam + 0x10u);
            *EDIT(int16_t, GTE_SVEC_IN + 0u) = *VIEW(int16_t, inst + 0x58u);
            *EDIT(int16_t, GTE_SVEC_IN + 2u) = *VIEW(int16_t, inst + 0x5Au);
            *EDIT(int16_t, GTE_SVEC_IN + 4u) = *VIEW(int16_t, inst + 0x5Cu);
            CALL(GTE_ROT_VEC);

            int32_t d0 = *VIEW(int32_t, GTE_IR_OUT + 0u) - *VIEW(int32_t, cam + 0x50u);
            int32_t d1 = *VIEW(int32_t, GTE_IR_OUT + 4u) - *VIEW(int32_t, cam + 0x54u);
            int32_t d2 = *VIEW(int32_t, GTE_IR_OUT + 8u) - *VIEW(int32_t, cam + 0x58u);
            int visible = 0;
            if (d0 > neg_rad &&
                d0 < *VIEW(int32_t, cam + 0x74u) - neg_rad &&
                d1 > neg_rad &&
                d2 > neg_rad) {
                gte_load_rot(c, cam + 0x30u);
                *EDIT(int16_t, GTE_SVEC_IN + 0u) = *VIEW(int16_t, inst + 0x58u);
                *EDIT(int16_t, GTE_SVEC_IN + 2u) = *VIEW(int16_t, inst + 0x5Au);
                *EDIT(int16_t, GTE_SVEC_IN + 4u) = *VIEW(int16_t, inst + 0x5Cu);
                CALL(GTE_ROT_VEC);
                int32_t d3 = *VIEW(int32_t, GTE_IR_OUT + 0u) - *VIEW(int32_t, cam + 0x5Cu);
                int32_t d4 = *VIEW(int32_t, GTE_IR_OUT + 4u) - *VIEW(int32_t, cam + 0x60u);
                if (d3 > neg_rad && d4 > neg_rad) visible = 1;
            }

            if (visible) {
                *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) | 512u;
            } else if (cam_idx == 0u) {
                *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) & ~512u;
            }

            uint32_t fl = *VIEW(uint32_t, inst + 0x10u);
            if (visible || (fl & 0x20000000u) != 0u) {
                uint32_t hidden = fl & 2048u;
                if (hidden == 0u && *VIEW(uint32_t, inst + 0x30u) != 0u) {
                    c->r[4] = *VIEW(uint32_t, *VIEW(uint32_t, inst + 0xA8u) + 0x1Cu);
                    c->r[5] = (uint32_t)(int32_t)*VIEW(int16_t, inst + 0x9Eu);
                    CALL(0x8c096520u);

                    c->r[4] = inst;
                    CALL(LIGHT_INSTANCE_MAT_FN);

                    if ((*VIEW(uint32_t, inst + 0x10u) & 0x20000000u) == 0u ||
                        (*VIEW(uint32_t, inst + 0x14u) & 0x40000000u) == 0u) {
                        uint32_t clip = *VIEW(uint32_t, inst + 0x100u);
                        uint32_t noclip = *VIEW(uint32_t, inst + 0x14u) & 0x800000u;
                        *EDIT(uint32_t, c->r[15] + 0u) = ot;
                        *EDIT(uint32_t, c->r[15] + 4u) = (clip != 0u && noclip == 0u) ? noclip : hidden;
                        *EDIT(int32_t,  c->r[15] + 8u) = d0;
                        c->r[4] = inst;
                        c->r[5] = wc;
                        c->r[6] = vpool;
                        c->r[7] = prim_pool;
                        CALL((clip != 0u && noclip == 0u) ? 0x8c0961e0u : DRAW_INSTANCE_FN);
                    }

                    uint32_t mirror = *VIEW(uint32_t, gt_ptr(c) + 0x17D8Cu);
                    if (mirror != 0u) {
                        if ((*VIEW(uint32_t, inst + 0x10u) & 0x20000000u) != 0u ||
                            *VIEW(int32_t, *VIEW(uint32_t, inst + 0x1Cu)) < 0) {
                            *EDIT(uint32_t, c->r[15] + 0u) = ot;
                            *EDIT(uint32_t, c->r[15] + 4u) = mirror;
                            *EDIT(int32_t,  c->r[15] + 8u) = 0x2710;
                            c->r[4] = inst;
                            c->r[5] = wc;
                            c->r[6] = vpool;
                            c->r[7] = prim_pool;
                            CALL(DRAW_INSTANCE_FN);
                        }
                    }

                    if ((*VIEW(uint32_t, inst + 0x14u) & 64u) != 0u &&
                        (*VIEW(uint32_t, inst + 0x10u) & 0x40000000u) == 0u) {
                        c->r[4] = wc;
                        c->r[5] = inst;
                        c->r[6] = prim_pool;
                        c->r[7] = ot;
                        CALL(LIGHT_DRAW_SHADOW_FN);
                    }

                    uint32_t draw_cb = *VIEW(uint32_t, inst + 0xFCu);
                    if (draw_cb != 0u) {
                        *EDIT(uint32_t, c->r[15] + 0u) = ot;
                        c->r[4] = wc;
                        c->r[5] = inst;
                        c->r[6] = vpool;
                        c->r[7] = prim_pool;
                        CALL(draw_cb);
                    }
                    *EDIT(uint32_t, gt + 0x180ACu) = *VIEW(uint32_t, gt + 0x180ACu) + 1u;
                } else if ((*VIEW(uint32_t, inst + 0x18u) & 1024u) != 0u) {
                    uint32_t draw_cb = *VIEW(uint32_t, inst + 0xFCu);
                    if (draw_cb != 0u) {
                        *EDIT(uint32_t, c->r[15] + 0u) = ot;
                        c->r[4] = wc;
                        c->r[5] = inst;
                        c->r[6] = vpool;
                        c->r[7] = prim_pool;
                        CALL(draw_cb);
                        *EDIT(uint32_t, gt + 0x180ACu) = *VIEW(uint32_t, gt + 0x180ACu) + 1u;
                    }
                }
            }
        }
        inst = *VIEW(uint32_t, inst + 8u);
    }
}

/* 0x8C095AC0: PIPE3D_BuildPlaneMatrix — build world-to-plane transform from normal and origin */
PORT(8c095ac0) {
    ENTER(0x8c095ac0u);
    uint32_t out = c->r[4];
    uint32_t norm = c->r[5];
    uint32_t orig = c->r[6];

    c->r[4] = out;
    c->r[5] = norm;
    CALL(MATH3D_BUILD_BASIS_FN);

    gte_load_rot(c, out);
    *EDIT(int16_t, GTE_SVEC_IN + 0u) = (int16_t)(-(int32_t)*VIEW(int16_t, orig + 0u));
    *EDIT(int16_t, GTE_SVEC_IN + 2u) = (int16_t)(-(int32_t)*VIEW(int16_t, orig + 2u));
    *EDIT(int16_t, GTE_SVEC_IN + 4u) = (int16_t)(-(int32_t)*VIEW(int16_t, orig + 4u));
    CALL(GTE_ROT_VEC);

    *EDIT(uint32_t, out + 0x14u) = *VIEW(uint32_t, GTE_IR_OUT + 0u);
    *EDIT(uint32_t, out + 0x18u) = *VIEW(uint32_t, GTE_IR_OUT + 4u);
    *EDIT(uint32_t, out + 0x1Cu) = *VIEW(uint32_t, GTE_IR_OUT + 8u);
}

/* 0x8C095BA0: PIPE3D_TransformVerticesToPlane — transform model vertices into plane space (no perspective) */
PORT(8c095ba0) {
    ENTER(0x8c095ba0u);
    uint32_t verts = c->r[4];
    uint32_t out_v = c->r[5];
    uint32_t model = c->r[6];
    uint32_t plane_mat = c->r[7];
    uint32_t mats = *VIEW(uint32_t, c->r[15]);

    int32_t nsegs = (int32_t)*VIEW(int16_t, model + 0x06u);
    uint32_t seg = *VIEW(uint32_t, model + 0x18u);
    for (int32_t i = 0; i < nsegs; i++, seg += 24u) {
        if (i > 0) SPEND(291);
        if (*VIEW(int16_t, *VIEW(uint32_t, model + 0x18u) + (uint32_t)(i * 24) + 0x0Au) == -1) continue;

        uint32_t v_cur = verts + ((uint32_t)(int32_t)*VIEW(int16_t, seg + 0x08u) << 3);
        uint32_t v_end = verts + ((uint32_t)(int32_t)*VIEW(int16_t, seg + 0x0Au) << 3);
        uint32_t seg_mat = mats + ((uint32_t)i << 5);
        gte_mul_mat_full(c, SCRATCH_BASE, plane_mat, seg_mat);
        gte_load_rot(c, SCRATCH_BASE);
        gte_load_trans(c, SCRATCH_BASE);

        if (v_cur <= v_end) {
            for (int vf = 1; v_cur <= v_end; vf = 0, v_cur += 8u, out_v += 16u) {
                if (!vf) SPEND(48);
                *EDIT(int16_t, GTE_SVEC_IN + 0u) = *VIEW(int16_t, v_cur + 0u);
                *EDIT(int16_t, GTE_SVEC_IN + 2u) = *VIEW(int16_t, v_cur + 2u);
                *EDIT(int16_t, GTE_SVEC_IN + 4u) = *VIEW(int16_t, v_cur + 4u);
                CALL(GTE_ROT_TRANS_VEC);
                int32_t vx = *VIEW(int32_t, GTE_IR_OUT + 0u);
                int32_t vy = *VIEW(int32_t, GTE_IR_OUT + 4u);
                int32_t vz = *VIEW(int32_t, GTE_IR_OUT + 8u);
                *EDIT(int32_t, SCRATCH_BASE + 0x20u) = vx;
                *EDIT(int32_t, SCRATCH_BASE + 0x24u) = vy;
                *EDIT(int32_t, SCRATCH_BASE + 0x28u) = vz;
                *EDIT(int16_t, out_v + 0u) = (int16_t)vx;
                *EDIT(int16_t, out_v + 2u) = (int16_t)vy;
                *EDIT(int16_t, out_v + 4u) = (int16_t)vz;
            }
        }
    }
}

/* 0x8C095EC0: PIPE3D_TransformNormals — transform model vertex normals into camera space */
PORT(8c095ec0) {
    ENTER(0x8c095ec0u);
    uint32_t verts = c->r[4];
    uint32_t model = c->r[5];
    uint32_t wc = c->r[6];
    uint32_t mats = c->r[7];
    uint32_t norm_out = *VIEW(uint32_t, NORMPOOL_CUR_ADDR);

    int32_t nsegs = (int32_t)*VIEW(int16_t, model + 0x06u);
    uint32_t seg = *VIEW(uint32_t, model + 0x18u);
    for (int32_t i = 0; i < nsegs; i++, seg += 24u) {
        if (i > 0) SPEND(284);
        if (*VIEW(int16_t, *VIEW(uint32_t, model + 0x18u) + (uint32_t)(i * 24) + 0x0Au) == -1) continue;

        uint32_t v_cur = verts + ((uint32_t)(int32_t)*VIEW(int16_t, seg + 0x08u) << 3);
        uint32_t v_end = verts + ((uint32_t)(int32_t)*VIEW(int16_t, seg + 0x0Au) << 3);
        uint32_t seg_mat = mats + ((uint32_t)i << 5);
        gte_mul_mat_full(c, SCRATCH_BASE, wc, seg_mat);
        gte_load_rot(c, SCRATCH_BASE);

        if (v_cur <= v_end) {
            for (int vf = 1; v_cur <= v_end; vf = 0, v_cur += 8u, norm_out += 12u) {
                if (!vf) SPEND(51);
                uint32_t naddr = NORMAL_TABLE_ADDR + ((uint32_t)(uint16_t)*VIEW(int16_t, v_cur + 6u) << 3);
                *EDIT(int16_t, GTE_SVEC_IN + 0u) = *VIEW(int16_t, naddr + 0u);
                *EDIT(int16_t, GTE_SVEC_IN + 2u) = *VIEW(int16_t, naddr + 2u);
                *EDIT(int16_t, GTE_SVEC_IN + 4u) = *VIEW(int16_t, naddr + 4u);
                CALL(GTE_ROT_VEC);
                *EDIT(uint32_t, norm_out + 0u) = *VIEW(uint32_t, GTE_IR_OUT + 0u);
                *EDIT(uint32_t, norm_out + 4u) = *VIEW(uint32_t, GTE_IR_OUT + 4u);
                *EDIT(uint32_t, norm_out + 8u) = *VIEW(uint32_t, GTE_IR_OUT + 8u);
            }
        }
    }
}

/* 0x8C0961E0: PIPE3D_DrawClippedInstance — clip an instance against its terrain/split plane and draw */
PORT(8c0961e0) {
    ENTER(0x8c0961e0u);
    uint32_t inst = c->r[4];
    uint32_t wc = c->r[5];
    uint32_t vpool = c->r[6];
    uint32_t prim_pool = c->r[7];
    uint32_t ot = *VIEW(uint32_t, c->r[15] + 0u);
    uint32_t mirror = *VIEW(uint32_t, c->r[15] + 4u);
    uint32_t dist = *VIEW(uint32_t, c->r[15] + 8u);

    uint32_t mats = *VIEW(uint32_t, inst + 0x30u);
    uint32_t model = *VIEW(uint32_t, inst + 0xA8u);
    uint32_t verts = *VIEW(uint32_t, model + 8u);
    *EDIT(uint32_t, inst + 0xACu) = dist;
    *EDIT(uint32_t, PIPE3D_LIGHT_ENABLED) = (*VIEW(int8_t, inst + 0xDAu) > 0) ? 1u : 0u;

    /* Keep inv_mat immediately before mv_mat (+32 bytes) so gte_mul_mat_full's +0x20 pad read matches original s_6C. */
    FRAME(128);
    uint32_t plane_mat = IN_FRAME(8);   /* 32 bytes */
    uint32_t inv_mat   = IN_FRAME(40);  /* 32 bytes */
    uint32_t mv_mat    = IN_FRAME(72);  /* 32 bytes */
    uint32_t norm_vec  = IN_FRAME(104); /* 8 bytes SVECTOR */

    uint32_t orig_ptr;
    uint32_t clip_src = *VIEW(uint32_t, inst + 0x100u);
    if ((*VIEW(uint32_t, inst + 0x18u) & 1u) != 0u) {
        *EDIT(int16_t, norm_vec + 0u) = *VIEW(int16_t, clip_src + 8u);
        *EDIT(int16_t, norm_vec + 2u) = *VIEW(int16_t, clip_src + 10u);
        *EDIT(int16_t, norm_vec + 4u) = *VIEW(int16_t, clip_src + 12u);
        orig_ptr = clip_src;
    } else {
        uint32_t terrain = *VIEW(uint32_t, *VIEW(uint32_t, gt_ptr(c) + 0x60u));
        orig_ptr = *VIEW(uint32_t, terrain + 0x30u) + ((uint32_t)(uint16_t)*VIEW(int16_t, clip_src + 0u) << 3);
        c->r[4] = (uint32_t)(int32_t)*VIEW(int16_t, clip_src + 8u);
        c->r[5] = *VIEW(uint32_t, terrain + 0x40u);
        c->r[6] = norm_vec;
        CALL(TERRAIN_DECODE_NORM_FN);
    }

    c->r[4] = plane_mat; c->r[5] = norm_vec; c->r[6] = orig_ptr;
    CALL(0x8c095ac0u);
    c->r[4] = inv_mat; c->r[5] = plane_mat;
    CALL(0x8c091820u);

    gte_mul_mat_full(c, mv_mat, wc, inv_mat);

    *EDIT(uint32_t, c->r[15] + 0u) = mats;
    *EDIT(uint32_t, c->r[15] + 4u) = mirror;
    c->r[4] = verts; c->r[5] = vpool; c->r[6] = model; c->r[7] = plane_mat;
    CALL(0x8c095ba0u);

    if (*VIEW(uint32_t, PIPE3D_LIGHT_ENABLED) != 0u) {
        *EDIT(uint32_t, c->r[15] + 4u) = mirror;
        c->r[4] = verts; c->r[5] = model; c->r[6] = wc; c->r[7] = mats;
        CALL(0x8c095ec0u);
    }

    CALL(0x8c095640u);

    uint32_t need = (uint32_t)((int32_t)*VIEW(int16_t, model + 4u) * 52);
    if (*VIEW(uint32_t, prim_pool + 4u) + need < *VIEW(uint32_t, prim_pool + 8u)) {
        uint32_t gt = gt_ptr(c);
        *EDIT(uint32_t, gt + 4u) = ((*VIEW(uint32_t, inst + 0x10u) >> 30) ^ 1u) & 1u;
        *EDIT(uint32_t, c->r[15] + 0u) = prim_pool;
        *EDIT(uint32_t, c->r[15] + 4u) = ot;
        c->r[4] = model;
        c->r[5] = inst;
        c->r[6] = vpool;
        c->r[7] = mv_mat;
        CALL(*VIEW(uint32_t, gt + 0x17E94u));
        *EDIT(uint32_t, prim_pool + 4u) = c->r[0];
    }
}

/* 0x8C096520: PIPE3D_UpdateAnimatedTextures — advance UV/frame cycling for animated model textures */
PORT(8c096520) {
    ENTER(0x8c096520u);
    uint32_t list = c->r[4];
    int32_t time = (int32_t)c->r[5];
    if (list == 0u || time == -1) return;

    int32_t count = *VIEW(int32_t, list + 0u);
    if (count <= 0) return;

    uint32_t entry = list + 4u;
    for (int32_t i = 0; i < count; i++, entry += 12u) {
        if (i > 0) SPEND(114);
        uint32_t tex = *VIEW(uint32_t, entry + 0u);
        uint32_t nframes = *VIEW(uint32_t, entry + 4u);
        uint32_t delay = *VIEW(uint32_t, entry + 8u);

        c->r[4] = (uint32_t)(int32_t)*VIEW(int16_t, tex + 6u);
        CALL(TEX_IS_PALETTED_FN);
        if (c->r[0] != 0u) {
            uint32_t tick = mrt_udiv(c, (uint32_t)time, delay);
            uint32_t rem = tick - mrt_udiv(c, tick, nframes) * nframes;
            int32_t off = mrt_sdiv(c, (int32_t)(rem * 127u), (int32_t)nframes);
            *EDIT(uint32_t, tex + 0u) = *VIEW(uint32_t, tex + 0x10u);
            *EDIT(uint32_t, tex + 4u) = *VIEW(uint32_t, tex + 0x14u);
            *EDIT(uint32_t, tex + 8u) = *VIEW(uint32_t, tex + 0x18u);
            *EDIT(uint8_t, tex + 1u) = (uint8_t)((*VIEW(uint8_t, tex + 0x11u) >> 1) + (uint32_t)off);
            *EDIT(uint8_t, tex + 5u) = (uint8_t)((*VIEW(uint8_t, tex + 0x15u) >> 1) + (uint32_t)off);
            *EDIT(uint8_t, tex + 9u) = (uint8_t)((*VIEW(uint8_t, tex + 0x19u) >> 1) + (uint32_t)off);
            *EDIT(uint32_t, tex + 0x0Cu) = *VIEW(uint32_t, tex + 0x1Cu);
        } else {
            uint32_t tick = mrt_udiv(c, (uint32_t)time, delay);
            uint32_t fidx = tick - mrt_udiv(c, tick, nframes) * nframes;
            uint32_t src = tex + (fidx << 4) + 0x10u;
            *EDIT(uint32_t, tex + 0u)    = *VIEW(uint32_t, src + 0u);
            *EDIT(uint32_t, tex + 4u)    = *VIEW(uint32_t, src + 4u);
            *EDIT(uint32_t, tex + 8u)    = *VIEW(uint32_t, src + 8u);
            *EDIT(uint32_t, tex + 0x0Cu) = *VIEW(uint32_t, src + 0x0Cu);
        }
    }
}
