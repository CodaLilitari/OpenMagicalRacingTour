/* OpenMagicalRacingTour's port: software GTE fixed-point emulation and Dreamcast matrix/vertex helpers.
 *
 * Covers 0x8C05FF20 through 0x8C0633E0 (27 routines): PlayStation-style GTE vector/matrix
 * rotation, perspective projection, normal lighting, depth cueing, quarter-wave sine table
 * lookup, and Dreamcast SH-4 float matrix / 32-byte vertex pool management.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include <math.h>
#include "mrt_port.h"

/* Software GTE register state in Dreamcast RAM */
#define GTE_FAR_R_ADDR      0x8C1A8934u
#define GTE_V1_ADDR         0x8C1A8938u
#define GTE_BK_G_ADDR       0x8C1A8940u
#define GTE_FAR_B_ADDR      0x8C1A8944u
#define GTE_LLM_ADDR        0x8C1A8948u
#define GTE_MAC0_ADDR       0x8C1A8968u
#define GTE_RGB0_ADDR       0x8C1A896Cu
#define GTE_SZ_AVG_ADDR     0x8C1A8970u
#define GTE_SXY0_ADDR       0x8C1A8974u
#define GTE_ROTX_MAT_ADDR   0x8C1A8980u
#define GTE_ROT_MAT_ADDR    0x8C1A89A0u
#define GTE_IR_ADDR         0x8C1A89C0u
#define GTE_H_CLIP_ADDR     0x8C1A89C8u
#define GTE_XY2_ADDR        0x8C1A89CCu
#define GTE_DQB_ADDR        0x8C1A89DCu
#define GTE_IR0_ADDR        0x8C1A89F0u
#define GTE_BK_R_ADDR       0x8C1A89F4u
#define GTE_V0_ADDR         0x8C1A89F8u
#define GTE_SZ0_ADDR        0x8C1A8A00u
#define GTE_SXY1_ADDR       0x8C1A8A04u
#define GTE_FLAG_ADDR       0x8C1A8C88u
#define GTE_SZ2_ADDR        0x8C1A8C8Cu
#define GTE_V0_OUT_ADDR     0x8C1A8C90u
#define GTE_RGB1_ADDR       0x8C1A8CA4u
#define GTE_ROTZ_MAT_ADDR   0x8C1A8CACu
#define GTE_BK_B_ADDR       0x8C1A8CCCu
#define GTE_SXY2_ADDR       0x8C1A8CD0u
#define GTE_XY1_ADDR        0x8C1A8CE0u
#define GTE_OFY_ADDR        0x8C1A8CF0u
#define GTE_FAR_G_ADDR      0x8C1A8CF4u
#define GTE_SZ1_ADDR        0x8C1A8CF8u
#define GTE_TMP_MAT_ADDR    0x8C1A8D04u
#define GTE_SXY0_X_ADDR     0x8C1A8D24u
#define GTE_RGB2_ADDR       0x8C1A8D28u
#define GTE_TRANS_BASE_ADDR 0x8C1A8D2Cu /* +20/+24/+28 = TRX/TRY/TRZ */
#define GTE_DQA_ADDR        0x8C1A8D4Cu
#define GTE_SIN_TABLE_ADDR  0x8C1A8D50u /* 1025 x int16_t quarter-wave table */
#define GTE_LCM_ADDR        0x8C1A9554u
#define GTE_OFX_ADDR        0x8C1A9574u
#define GTE_H_PROJ_ADDR     0x8C1A9578u
#define GTE_LV0_OUT_ADDR    0x8C1A957Cu
#define GTE_V2_ADDR         0x8C1A9590u
#define GTE_ROTY_MAT_ADDR   0x8C1A9598u
#define GTE_LV0_ADDR        0x8C1A95C8u
#define GTE_SXY0_Y_ADDR     0x8C1A95D8u
#define GTE_MAC_ADDR        0x8C1A95ECu
#define GTE_OTZ_ADDR        0x8C1A95FCu

/* Dreamcast matrix / vertex pool globals */
#define DC_MTX_POOL_0_ADDR  0x8C1A9600u
#define DC_VERT_CUR_ADDR    0x8C1A9604u
#define DC_MTX_ACTIVE_ADDR  0x8C1A960Cu
#define DC_DRAW_BUF_ADDR    0x8C1A9610u
#define DC_MTX_POOL_1_ADDR  0x8C1A9614u
#define DC_MTX_POOL_2_ADDR  0x8C1A9618u
#define DC_MTX_ZERO_ADDR    0x8C1A961Cu
#define DC_MTX_POOL_3_ADDR  0x8C1A9620u
#define DC_VEC_POOL_ADDR    0x8C1A9624u
#define DC_MTX_POOL_4_ADDR  0x8C1A9628u
#define DC_NORM_TABLE_ADDR  0x8C1A962Cu
#define DC_VERT_END_ADDR    0x8C1A9630u
#define DC_VERT_BASE_ADDR   0x8C1A9634u
#define DC_MTX_BASE_ADDR    0x8C1A9638u
#define DC_NORM_SRC_ADDR    0x8C13DDC0u

#define GTE_INV_4096_BITS   0x39800000u /* 1.0f / 4096.0f */
#define GTE_INV_2048_BITS   0x3A000000u /* 1.0f / 2048.0f */
#define GTE_PI_BITS         0x40490FDBu /* 3.1415927f */

static int32_t sh4_sdiv(kr_ctx *c, int32_t num, int32_t den) {
    c->r[4] = (uint32_t)num;
    c->r[5] = (uint32_t)den;
    CALL(0x8c0e840eu);
    return (int32_t)c->fpul;
}

static int32_t mat3_dot_s16(const int16_t *row, int16_t vx, int16_t vy, int16_t vz) {
    uint32_t sum = (uint32_t)((int32_t)row[0] * (int32_t)vx);
    sum += (uint32_t)((int32_t)row[1] * (int32_t)vy);
    sum += (uint32_t)((int32_t)row[2] * (int32_t)vz);
    return (int32_t)sum >> 12;
}

static int32_t mat3_dot_s32(const int16_t *row, int32_t vx, int32_t vy, int32_t vz) {
    uint32_t sum = (uint32_t)(int32_t)row[0] * (uint32_t)vx;
    sum += (uint32_t)(int32_t)row[1] * (uint32_t)vy;
    sum += (uint32_t)(int32_t)row[2] * (uint32_t)vz;
    return (int32_t)sum >> 12;
}

static uint32_t gte_check_xyz_flags(int32_t x, int32_t y, int32_t z, int32_t h_clip) {
    uint32_t flag = 0u;
    if ((uint32_t)(x + 0x8000) > 0xFFFFu) flag |= 0x01000000u;
    if ((uint32_t)(y + 0x8000) > 0xFFFFu) flag |= 0x00800000u;
    if ((uint32_t)(z + 0x8000) > 0xFFFFu) flag |= 0x00400000u;
    if ((uint32_t)z > 0xFFFFu) flag |= 0x00040000u;
    if (z < h_clip) flag |= 0x00020000u;
    return flag;
}

static int32_t clamp_sxy(int32_t v) {
    if (v < -1024) return -1024;
    if (v > 1023) return 1023;
    return v;
}

static int16_t gte_sin_fixed(kr_ctx *c, int32_t angle) {
    (void)c;
    int32_t neg = (angle < 0);
    int32_t a = neg ? -angle : angle;
    if (a > 0xFFF) {
        int32_t mask_base = (a < 0) ? (a + 0xFFF) : a;
        a -= (mask_base & ~0xFFF);
    }
    int32_t val;
    if (a <= 0x7FF) {
        int32_t idx = (a <= 0x3FF) ? a : (0x800 - a);
        val = *VIEW(int16_t, GTE_SIN_TABLE_ADDR + (uint32_t)idx * 2u);
        if (neg) val = -val;
    } else {
        int32_t off = a - 0x800;
        int32_t idx = (off <= 0x3FF) ? off : (0x1000 - a);
        val = *VIEW(int16_t, GTE_SIN_TABLE_ADDR + (uint32_t)idx * 2u);
        if (!neg) val = -val;
    }
    return (int16_t)val;
}

static int16_t gte_cos_fixed(kr_ctx *c, int32_t angle) {
    (void)c;
    int32_t a = (angle < 0) ? -angle : angle;
    if (a > 0xFFF) {
        int32_t mask_base = (a < 0) ? (a + 0xFFF) : a;
        a -= (mask_base & ~0xFFF);
    }
    int32_t val;
    if (a <= 0x7FF) {
        if (a <= 0x3FF) {
            val = *VIEW(int16_t, GTE_SIN_TABLE_ADDR + (uint32_t)(0x400 - a) * 2u);
        } else {
            val = -(*VIEW(int16_t, GTE_SIN_TABLE_ADDR + (uint32_t)(a - 0x400) * 2u));
        }
    } else {
        if ((0x1000 - a) <= 0x3FF) {
            val = *VIEW(int16_t, GTE_SIN_TABLE_ADDR + (uint32_t)(a - 0xC00) * 2u);
        } else {
            val = -(*VIEW(int16_t, GTE_SIN_TABLE_ADDR + (uint32_t)(0xC00 - a) * 2u));
        }
    }
    return (int16_t)val;
}

static void gte_mul_rot_mat(kr_ctx *c, uint32_t mat_addr) {
    for (uint32_t col = 0u; col < 3u; col++) {
        *EDIT(int16_t, GTE_IR_ADDR + 0u) = *VIEW(int16_t, mat_addr + (col + 0u) * 2u);
        *EDIT(int16_t, GTE_IR_ADDR + 2u) = *VIEW(int16_t, mat_addr + (col + 3u) * 2u);
        *EDIT(int16_t, GTE_IR_ADDR + 4u) = *VIEW(int16_t, mat_addr + (col + 6u) * 2u);
        CALL(0x8c05ff20u);
        *EDIT(int16_t, GTE_TMP_MAT_ADDR + (col + 0u) * 2u) = *VIEW(int16_t, GTE_IR_ADDR + 0u);
        *EDIT(int16_t, GTE_TMP_MAT_ADDR + (col + 3u) * 2u) = *VIEW(int16_t, GTE_IR_ADDR + 2u);
        *EDIT(int16_t, GTE_TMP_MAT_ADDR + (col + 6u) * 2u) = *VIEW(int16_t, GTE_IR_ADDR + 4u);
    }
    for (uint32_t i = 0u; i < 9u; i++) {
        *EDIT(int16_t, mat_addr + i * 2u) = *VIEW(int16_t, GTE_TMP_MAT_ADDR + i * 2u);
    }
}

static void gte_write_mat3(kr_ctx *c, uint32_t dst_addr, const int16_t m[9]) {
    (void)c;
    for (uint32_t i = 0u; i < 9u; i++) {
        *EDIT(int16_t, dst_addr + i * 2u) = m[i];
    }
}

/* 0x8C05FF20: GTE_MvmvaRotIR — rotate IR1..3 by GTE rotation matrix into MAC1..3 and IR1..3 */
static void gte_mvmva_rot_ir(kr_ctx *c) {
    ENTER(0x8c05ff20u);
    int16_t r[9];
    for (uint32_t i = 0u; i < 9u; i++) r[i] = *VIEW(int16_t, GTE_ROT_MAT_ADDR + i * 2u);
    int16_t ir0 = *VIEW(int16_t, GTE_IR_ADDR + 0u);
    int16_t ir1 = *VIEW(int16_t, GTE_IR_ADDR + 2u);
    int16_t ir2 = *VIEW(int16_t, GTE_IR_ADDR + 4u);

    int32_t m0 = mat3_dot_s16(&r[0], ir0, ir1, ir2);
    int32_t m1 = mat3_dot_s16(&r[3], ir0, ir1, ir2);
    int32_t m2 = mat3_dot_s16(&r[6], ir0, ir1, ir2);

    *EDIT(int32_t, GTE_MAC_ADDR + 0u) = m0;
    *EDIT(int32_t, GTE_MAC_ADDR + 4u) = m1;
    *EDIT(int32_t, GTE_MAC_ADDR + 8u) = m2;
    *EDIT(int16_t, GTE_IR_ADDR + 0u) = (int16_t)m0;
    *EDIT(int16_t, GTE_IR_ADDR + 2u) = (int16_t)m1;
    *EDIT(int16_t, GTE_IR_ADDR + 4u) = (int16_t)m2;
}
PORT(8c05ff20) {
    gte_mvmva_rot_ir(c);
}

/* 0x8C05FFC0: GTE_Rtv0 — rotate short V0 and long LV0 by GTE rotation matrix */
static void gte_rtv0(kr_ctx *c) {
    ENTER(0x8c05ffc0u);
    int16_t r[9];
    for (uint32_t i = 0u; i < 9u; i++) r[i] = *VIEW(int16_t, GTE_ROT_MAT_ADDR + i * 2u);

    int16_t vx = *VIEW(int16_t, GTE_V0_ADDR + 0u);
    int16_t vy = *VIEW(int16_t, GTE_V0_ADDR + 2u);
    int16_t vz = *VIEW(int16_t, GTE_V0_ADDR + 4u);
    *EDIT(int32_t, GTE_V0_OUT_ADDR + 0u) = mat3_dot_s16(&r[0], vx, vy, vz);
    *EDIT(int32_t, GTE_V0_OUT_ADDR + 4u) = mat3_dot_s16(&r[3], vx, vy, vz);
    *EDIT(int32_t, GTE_V0_OUT_ADDR + 8u) = mat3_dot_s16(&r[6], vx, vy, vz);

    int32_t lx = *VIEW(int32_t, GTE_LV0_ADDR + 0u);
    int32_t ly = *VIEW(int32_t, GTE_LV0_ADDR + 4u);
    int32_t lz = *VIEW(int32_t, GTE_LV0_ADDR + 8u);
    *EDIT(int32_t, GTE_LV0_OUT_ADDR + 0u) = mat3_dot_s32(&r[0], lx, ly, lz);
    *EDIT(int32_t, GTE_LV0_OUT_ADDR + 4u) = mat3_dot_s32(&r[3], lx, ly, lz);
    *EDIT(int32_t, GTE_LV0_OUT_ADDR + 8u) = mat3_dot_s32(&r[6], lx, ly, lz);
}
PORT(8c05ffc0) {
    gte_rtv0(c);
}

/* 0x8C0600C0: GTE_Rtv0Tr — rotate and translate short V0 and long LV0 with GTE flag checks */
static void gte_rtv0_tr(kr_ctx *c) {
    ENTER(0x8c0600c0u);
    int16_t r[9];
    for (uint32_t i = 0u; i < 9u; i++) r[i] = *VIEW(int16_t, GTE_ROT_MAT_ADDR + i * 2u);
    int32_t tx = *VIEW(int32_t, GTE_TRANS_BASE_ADDR + 20u);
    int32_t ty = *VIEW(int32_t, GTE_TRANS_BASE_ADDR + 24u);
    int32_t tz = *VIEW(int32_t, GTE_TRANS_BASE_ADDR + 28u);
    int32_t h_clip = *VIEW(int32_t, GTE_H_CLIP_ADDR);

    int16_t vx = *VIEW(int16_t, GTE_V0_ADDR + 0u);
    int16_t vy = *VIEW(int16_t, GTE_V0_ADDR + 2u);
    int16_t vz = *VIEW(int16_t, GTE_V0_ADDR + 4u);
    int32_t ox = mat3_dot_s16(&r[0], vx, vy, vz) + tx;
    int32_t oy = mat3_dot_s16(&r[3], vx, vy, vz) + ty;
    int32_t oz = mat3_dot_s16(&r[6], vx, vy, vz) + tz;
    *EDIT(int32_t, GTE_V0_OUT_ADDR + 0u) = ox;
    *EDIT(int32_t, GTE_V0_OUT_ADDR + 4u) = oy;
    *EDIT(int32_t, GTE_V0_OUT_ADDR + 8u) = oz;

    uint32_t flag = gte_check_xyz_flags(ox, oy, oz, h_clip);

    int32_t lx = *VIEW(int32_t, GTE_LV0_ADDR + 0u);
    int32_t ly = *VIEW(int32_t, GTE_LV0_ADDR + 4u);
    int32_t lz = *VIEW(int32_t, GTE_LV0_ADDR + 8u);
    int32_t lox = mat3_dot_s32(&r[0], lx, ly, lz) + tx;
    int32_t loy = mat3_dot_s32(&r[3], lx, ly, lz) + ty;
    int32_t loz = mat3_dot_s32(&r[6], lx, ly, lz) + tz;
    *EDIT(int32_t, GTE_LV0_OUT_ADDR + 0u) = lox;
    *EDIT(int32_t, GTE_LV0_OUT_ADDR + 4u) = loy;
    *EDIT(int32_t, GTE_LV0_OUT_ADDR + 8u) = loz;

    flag |= gte_check_xyz_flags(lox, loy, loz, h_clip);
    if (flag != 0u) flag |= 0x80000000u;
    *EDIT(uint32_t, GTE_FLAG_ADDR) = flag;
}
PORT(8c0600c0) {
    gte_rtv0_tr(c);
}

/* 0x8C060300: GTE_Rtps — single-vertex rotate, translate, and perspective projection */
static void gte_rtps(kr_ctx *c) {
    ENTER(0x8c060300u);
    int16_t r[9];
    for (uint32_t i = 0u; i < 9u; i++) r[i] = *VIEW(int16_t, GTE_ROT_MAT_ADDR + i * 2u);
    int16_t vx = *VIEW(int16_t, GTE_V0_ADDR + 0u);
    int16_t vy = *VIEW(int16_t, GTE_V0_ADDR + 2u);
    int16_t vz = *VIEW(int16_t, GTE_V0_ADDR + 4u);
    int32_t x = mat3_dot_s16(&r[0], vx, vy, vz) + *VIEW(int32_t, GTE_TRANS_BASE_ADDR + 20u);
    int32_t y = mat3_dot_s16(&r[3], vx, vy, vz) + *VIEW(int32_t, GTE_TRANS_BASE_ADDR + 24u);
    int32_t z = mat3_dot_s16(&r[6], vx, vy, vz) + *VIEW(int32_t, GTE_TRANS_BASE_ADDR + 28u);

    *EDIT(int32_t, GTE_MAC_ADDR + 0u) = x;
    *EDIT(int32_t, GTE_MAC_ADDR + 4u) = y;
    *EDIT(int32_t, GTE_MAC_ADDR + 8u) = z;

    uint32_t flag = gte_check_xyz_flags(x, y, z, *VIEW(int32_t, GTE_H_CLIP_ADDR));
    *EDIT(uint32_t, GTE_FLAG_ADDR) = flag;

    if (z != 0) {
        int32_t h = *VIEW(int32_t, GTE_H_PROJ_ADDR);
        x = *VIEW(int32_t, GTE_OFX_ADDR) + sh4_sdiv(c, (int32_t)((uint32_t)h * (uint32_t)x), z);
        *EDIT(int32_t, GTE_MAC_ADDR + 0u) = x;
        y = *VIEW(int32_t, GTE_OFY_ADDR) + sh4_sdiv(c, (int32_t)((uint32_t)h * (uint32_t)y), z);
        *EDIT(int32_t, GTE_MAC_ADDR + 4u) = y;
    }

    if (x < -1024) {
        x = -1024;
        flag |= 0x4000u;
    } else if (x > 1023) {
        x = 1023;
        flag |= 0x4000u;
    }
    *EDIT(int32_t, GTE_MAC_ADDR + 0u) = x;

    if (y < -1024) {
        y = -1024;
        flag |= 0x2000u;
    } else if (y > 1023) {
        y = 1023;
        flag |= 0x2000u;
    }
    *EDIT(int32_t, GTE_MAC_ADDR + 4u) = y;

    if (flag != 0u) flag |= 0x80000000u;
    *EDIT(uint32_t, GTE_FLAG_ADDR) = flag;
    *EDIT(uint32_t, GTE_SXY0_ADDR) = ((uint32_t)y << 16) | ((uint32_t)x & 0xFFFFu);
    *EDIT(int32_t, GTE_SZ0_ADDR) = z;

    if (z != 0) {
        int32_t p = sh4_sdiv(c, *VIEW(int32_t, GTE_DQA_ADDR), z) + *VIEW(int32_t, GTE_DQB_ADDR);
        if (p > 0x1000) p = 0x1000;
        else if (p < 0) p = 0;
        if (z < 0) p = 0;
        *EDIT(int32_t, GTE_IR0_ADDR) = p;
    }

    *EDIT(int32_t, GTE_SZ_AVG_ADDR) = z;
    *EDIT(int32_t, GTE_OTZ_ADDR) = (z < 0 ? (z + 3) : z) >> 2;
}
PORT(8c060300) {
    gte_rtps(c);
}

/* 0x8C060540: GTE_Rtpt — three-vertex rotate, translate, and perspective projection */
static void gte_rtpt(kr_ctx *c) {
    ENTER(0x8c060540u);
    static const uint32_t v_addrs[3] = { GTE_V0_ADDR, GTE_V1_ADDR, GTE_V2_ADDR };
    static const uint32_t sz_addrs[3] = { GTE_SZ0_ADDR, GTE_SZ1_ADDR, GTE_SZ2_ADDR };
    static const uint32_t xy_addrs[3] = { GTE_MAC_ADDR, GTE_XY1_ADDR, GTE_XY2_ADDR };
    static const uint32_t sxy_addrs[3] = { GTE_SXY0_ADDR, GTE_SXY1_ADDR, GTE_SXY2_ADDR };

    int16_t r[9];
    for (uint32_t i = 0u; i < 9u; i++) r[i] = *VIEW(int16_t, GTE_ROT_MAT_ADDR + i * 2u);
    int32_t tx = *VIEW(int32_t, GTE_TRANS_BASE_ADDR + 20u);
    int32_t ty = *VIEW(int32_t, GTE_TRANS_BASE_ADDR + 24u);
    int32_t tz = *VIEW(int32_t, GTE_TRANS_BASE_ADDR + 28u);
    int32_t h_clip = *VIEW(int32_t, GTE_H_CLIP_ADDR);

    int16_t v[3][3];
    int32_t z[3];
    uint32_t flag = 0u;
    for (uint32_t i = 0u; i < 3u; i++) {
        v[i][0] = *VIEW(int16_t, v_addrs[i] + 0u);
        v[i][1] = *VIEW(int16_t, v_addrs[i] + 2u);
        v[i][2] = *VIEW(int16_t, v_addrs[i] + 4u);
        z[i] = mat3_dot_s16(&r[6], v[i][0], v[i][1], v[i][2]) + tz;
        *EDIT(int32_t, sz_addrs[i]) = z[i];
        if (z[i] < h_clip || z[i] > 0xFFFF) flag |= 0x00040000u;
    }
    *EDIT(uint32_t, GTE_FLAG_ADDR) = flag;

    int32_t x[3], y[3];
    for (uint32_t i = 0u; i < 3u; i++) {
        x[i] = mat3_dot_s16(&r[0], v[i][0], v[i][1], v[i][2]) + tx;
        y[i] = mat3_dot_s16(&r[3], v[i][0], v[i][1], v[i][2]) + ty;
        *EDIT(int32_t, xy_addrs[i] + 0u) = x[i];
        *EDIT(int32_t, xy_addrs[i] + 4u) = y[i];
    }

    for (uint32_t i = 0u; i < 3u; i++) {
        if (z[i] != 0) {
            int32_t h = *VIEW(int32_t, GTE_H_PROJ_ADDR);
            x[i] = *VIEW(int32_t, GTE_OFX_ADDR) + sh4_sdiv(c, (int32_t)((uint32_t)h * (uint32_t)x[i]), z[i]);
            *EDIT(int32_t, xy_addrs[i] + 0u) = x[i];
            y[i] = *VIEW(int32_t, GTE_OFY_ADDR) + sh4_sdiv(c, (int32_t)((uint32_t)h * (uint32_t)y[i]), z[i]);
            *EDIT(int32_t, xy_addrs[i] + 4u) = y[i];
        }
    }

    for (uint32_t i = 0u; i < 3u; i++) {
        x[i] = clamp_sxy(x[i]);
        y[i] = clamp_sxy(y[i]);
        *EDIT(int32_t, xy_addrs[i] + 0u) = x[i];
        *EDIT(int32_t, xy_addrs[i] + 4u) = y[i];
        *EDIT(uint32_t, sxy_addrs[i]) = ((uint32_t)y[i] << 16) | ((uint32_t)x[i] & 0xFFFFu);
    }

    int32_t sum_z = (int32_t)((uint32_t)z[0] + (uint32_t)z[1] + (uint32_t)z[2]);
    int32_t avg_z = (int32_t)(((int64_t)sum_z * 0x55555556LL) >> 32) + (int32_t)((uint32_t)sum_z >> 31);
    *EDIT(int32_t, GTE_SZ_AVG_ADDR) = avg_z;
    *EDIT(int32_t, GTE_OTZ_ADDR) = avg_z >> 2;

    if (avg_z != 0) {
        int32_t p = sh4_sdiv(c, *VIEW(int32_t, GTE_DQA_ADDR), avg_z) + *VIEW(int32_t, GTE_DQB_ADDR);
        if (p > 0x1000) p = 0x1000;
        else if (p < 0) p = 0;
        *EDIT(int32_t, GTE_IR0_ADDR) = p;
    }
}
PORT(8c060540) {
    gte_rtpt(c);
}

/* 0x8C060B40: GTE_Nccs — single-normal lighting and depth-cue color modulation */
static void gte_nccs(kr_ctx *c) {
    ENTER(0x8c060b40u);
    int16_t llm[9], lcm[9];
    for (uint32_t i = 0u; i < 9u; i++) {
        llm[i] = *VIEW(int16_t, GTE_LLM_ADDR + i * 2u);
        lcm[i] = *VIEW(int16_t, GTE_LCM_ADDR + i * 2u);
    }

    int16_t vx = *VIEW(int16_t, GTE_V0_ADDR + 0u);
    int16_t vy = *VIEW(int16_t, GTE_V0_ADDR + 2u);
    int16_t vz = *VIEW(int16_t, GTE_V0_ADDR + 4u);

    int16_t l0 = (int16_t)mat3_dot_s16(&llm[0], vx, vy, vz);
    int16_t l1 = (int16_t)mat3_dot_s16(&llm[3], vx, vy, vz);
    int16_t l2 = (int16_t)mat3_dot_s16(&llm[6], vx, vy, vz);
    if (l0 < 0) l0 = 0;
    if (l1 < 0) l1 = 0;
    if (l2 < 0) l2 = 0;

    int32_t cr = (int16_t)mat3_dot_s16(&lcm[0], l0, l1, l2) + *VIEW(int32_t, GTE_BK_R_ADDR);
    int32_t cg = (int16_t)mat3_dot_s16(&lcm[3], l0, l1, l2) + *VIEW(int32_t, GTE_BK_G_ADDR);
    int32_t cb = (int16_t)mat3_dot_s16(&lcm[6], l0, l1, l2) + *VIEW(int32_t, GTE_BK_B_ADDR);
    if (cr > 0x1000) cr = 0x1000;
    if (cg > 0x1000) cg = 0x1000;
    if (cb > 0x1000) cb = 0x1000;

    int32_t mr = (int32_t)((uint32_t)(*VIEW(uint8_t, GTE_RGB0_ADDR + 0u)) * (uint32_t)cr) >> 12;
    int32_t mg = (int32_t)((uint32_t)(*VIEW(uint8_t, GTE_RGB0_ADDR + 1u)) * (uint32_t)cg) >> 12;
    int32_t mb = (int32_t)((uint32_t)(*VIEW(uint8_t, GTE_RGB0_ADDR + 2u)) * (uint32_t)cb) >> 12;

    int32_t ir0 = *VIEW(int32_t, GTE_IR0_ADDR);
    int32_t fr = mr + ((int32_t)((uint32_t)(*VIEW(int32_t, GTE_FAR_R_ADDR) - (int32_t)(uint8_t)mr) * (uint32_t)ir0) >> 12);
    int32_t fg = mg + ((int32_t)((uint32_t)(*VIEW(int32_t, GTE_FAR_G_ADDR) - (int32_t)(uint8_t)mg) * (uint32_t)ir0) >> 12);
    int32_t fb = mb + ((int32_t)((uint32_t)(*VIEW(int32_t, GTE_FAR_B_ADDR) - (int32_t)(uint8_t)mb) * (uint32_t)ir0) >> 12);

    *EDIT(uint8_t, GTE_RGB0_ADDR + 0u) = (uint8_t)fr;
    *EDIT(uint8_t, GTE_RGB0_ADDR + 1u) = (uint8_t)fg;
    *EDIT(uint8_t, GTE_RGB0_ADDR + 2u) = (uint8_t)fb;
}
PORT(8c060b40) {
    gte_nccs(c);
}

/* 0x8C060D20: GTE_Ncct — three-normal lighting and clamped depth-cue color modulation */
static void gte_ncct(kr_ctx *c) {
    ENTER(0x8c060d20u);
    static const uint32_t v_addrs[3] = { GTE_V0_ADDR, GTE_V1_ADDR, GTE_V2_ADDR };
    static const uint32_t out_addrs[3] = { GTE_RGB0_ADDR, GTE_RGB1_ADDR, GTE_RGB2_ADDR };

    int16_t llm[9], lcm[9];
    for (uint32_t i = 0u; i < 9u; i++) {
        llm[i] = *VIEW(int16_t, GTE_LLM_ADDR + i * 2u);
        lcm[i] = *VIEW(int16_t, GTE_LCM_ADDR + i * 2u);
    }

    int32_t bk[3] = {
        *VIEW(int32_t, GTE_BK_R_ADDR),
        *VIEW(int32_t, GTE_BK_G_ADDR),
        *VIEW(int32_t, GTE_BK_B_ADDR),
    };
    uint32_t base_rgb[3] = {
        *VIEW(uint8_t, GTE_RGB0_ADDR + 0u),
        *VIEW(uint8_t, GTE_RGB0_ADDR + 1u),
        *VIEW(uint8_t, GTE_RGB0_ADDR + 2u),
    };
    int32_t fc[3] = {
        *VIEW(int32_t, GTE_FAR_R_ADDR),
        *VIEW(int32_t, GTE_FAR_G_ADDR),
        *VIEW(int32_t, GTE_FAR_B_ADDR),
    };
    int32_t ir0 = *VIEW(int32_t, GTE_IR0_ADDR);

    for (uint32_t vi = 0u; vi < 3u; vi++) {
        int16_t vx = *VIEW(int16_t, v_addrs[vi] + 0u);
        int16_t vy = *VIEW(int16_t, v_addrs[vi] + 2u);
        int16_t vz = *VIEW(int16_t, v_addrs[vi] + 4u);

        int16_t l0 = (int16_t)mat3_dot_s16(&llm[0], vx, vy, vz);
        int16_t l1 = (int16_t)mat3_dot_s16(&llm[3], vx, vy, vz);
        int16_t l2 = (int16_t)mat3_dot_s16(&llm[6], vx, vy, vz);
        if (l0 < 0) l0 = 0;
        if (l1 < 0) l1 = 0;
        if (l2 < 0) l2 = 0;

        for (uint32_t ch = 0u; ch < 3u; ch++) {
            int32_t col = (int16_t)mat3_dot_s16(&lcm[ch * 3u], l0, l1, l2) + bk[ch];
            if (col > 0x1000) col = 0x1000;
            int32_t m = (int32_t)(base_rgb[ch] * (uint32_t)col) >> 12;
            m += (int32_t)((uint32_t)(fc[ch] - m) * (uint32_t)ir0) >> 12;
            if (m < 0) m = 0;
            else if (m > 255) m = 255;
            *EDIT(uint8_t, out_addrs[vi] + ch) = (uint8_t)m;
        }
    }
}
PORT(8c060d20) {
    gte_ncct(c);
}

/* 0x8C0614E0: GTE_Nclip — 2D screen-space cross product of SXY0..SXY2 into MAC0 */
static void gte_nclip(kr_ctx *c) {
    ENTER(0x8c0614e0u);
    uint32_t sxy0 = *VIEW(uint32_t, GTE_SXY0_ADDR);
    uint32_t sxy1 = *VIEW(uint32_t, GTE_SXY1_ADDR);
    uint32_t sxy2 = *VIEW(uint32_t, GTE_SXY2_ADDR);

    int32_t x0 = (int16_t)(sxy0 & 0xFFFFu);
    int32_t y0 = (int16_t)(sxy0 >> 16);
    *EDIT(int32_t, GTE_SXY0_X_ADDR) = x0;
    *EDIT(int32_t, GTE_SXY0_Y_ADDR) = y0;

    int32_t x1 = (int16_t)(sxy1 & 0xFFFFu);
    int32_t y1 = (int16_t)(sxy1 >> 16);
    int32_t x2 = (int16_t)(sxy2 & 0xFFFFu);
    int32_t y2 = (int16_t)(sxy2 >> 16);

    uint32_t p0 = (uint32_t)(x1 - x0) * (uint32_t)(y2 - y0);
    uint32_t p1 = (uint32_t)(x2 - x0) * (uint32_t)(y1 - y0);
    *EDIT(int32_t, GTE_MAC0_ADDR) = (int32_t)(p0 - p1);
}
PORT(8c0614e0) {
    gte_nclip(c);
}

/* 0x8C061560: GTE_Dpcs — depth-cue RGB0 toward far color by IR0 into MAC1..3 and RGB0 */
static void gte_dpcs(kr_ctx *c) {
    ENTER(0x8c061560u);
    static const uint32_t fc_addrs[3] = { GTE_FAR_R_ADDR, GTE_FAR_G_ADDR, GTE_FAR_B_ADDR };
    int32_t ir0 = *VIEW(int32_t, GTE_IR0_ADDR);

    for (uint32_t ch = 0u; ch < 3u; ch++) {
        int32_t base = (int32_t)(*VIEW(uint8_t, GTE_RGB0_ADDR + ch));
        int32_t fc = *VIEW(int32_t, fc_addrs[ch]);
        int32_t v = base + ((int32_t)((uint32_t)(fc - base) * (uint32_t)ir0) >> 12);
        if (v < 0) v = 0;
        else if (v > 255) v = 255;
        *EDIT(int32_t, GTE_MAC_ADDR + ch * 4u) = v;
        *EDIT(uint8_t, GTE_RGB0_ADDR + ch) = (uint8_t)v;
    }
}
PORT(8c061560) {
    gte_dpcs(c);
}

/* 0x8C061640: GTE_InitSinTable — populate 1025-entry 4.12 quarter-wave sine lookup table */
static void gte_init_sin_table(kr_ctx *c) {
    ENTER(0x8c061640u);
    float pi = kr_bits_f(GTE_PI_BITS);
    float inv2048 = kr_bits_f(GTE_INV_2048_BITS);
    for (int32_t i = 0; i <= 1024; i++) {
        float arg = ((float)i * pi) * inv2048;
        kr_setf(c, 4, arg);
        CALL(0x8c0e4980u);
        float scaled = kr_f(c, 0) * 4096.0f;
        *EDIT(int16_t, GTE_SIN_TABLE_ADDR + (uint32_t)i * 2u) = (int16_t)(int32_t)kr_ftrc_f(scaled);
        if (i < 1024) SPEND(18);
    }
}
PORT(8c061640) {
    gte_init_sin_table(c);
}

/* 0x8C0616C0: RotTransPers(v, sxy_out, p_out, flag_out) -> otz */
static int32_t rot_trans_pers(kr_ctx *c, uint32_t v_addr, uint32_t sxy_out, uint32_t p_out, uint32_t flag_out) {
    ENTER(0x8c0616c0u);
    *EDIT(int16_t, GTE_V0_ADDR + 0u) = *VIEW(int16_t, v_addr + 0u);
    *EDIT(int16_t, GTE_V0_ADDR + 2u) = *VIEW(int16_t, v_addr + 2u);
    *EDIT(int16_t, GTE_V0_ADDR + 4u) = *VIEW(int16_t, v_addr + 4u);
    CALL(0x8c060300u);
    *EDIT(uint32_t, sxy_out) = *VIEW(uint32_t, GTE_SXY0_ADDR);
    *EDIT(int32_t, p_out) = *VIEW(int32_t, GTE_IR0_ADDR);
    *EDIT(uint32_t, flag_out) = *VIEW(uint32_t, GTE_FLAG_ADDR);
    return *VIEW(int32_t, GTE_OTZ_ADDR);
}
PORT(8c0616c0) {
    c->r[0] = (uint32_t)rot_trans_pers(c, c->r[4], c->r[5], c->r[6], c->r[7]);
}

/* 0x8C061840: RotMatrixX(angle, mat) -> mat */
static uint32_t rot_matrix_x(kr_ctx *c, int32_t angle, uint32_t mat_addr) {
    ENTER(0x8c061840u);
    int16_t s = gte_sin_fixed(c, angle);
    int16_t cs = gte_cos_fixed(c, angle);
    int16_t m[9] = { 0x1000, 0, 0, 0, cs, (int16_t)(-s), 0, s, cs };
    gte_write_mat3(c, GTE_ROTX_MAT_ADDR, m);
    gte_write_mat3(c, GTE_ROT_MAT_ADDR, m);
    gte_mul_rot_mat(c, mat_addr);
    return mat_addr;
}
PORT(8c061840) {
    c->r[0] = rot_matrix_x(c, (int32_t)c->r[4], c->r[5]);
}

/* 0x8C061D80: RotMatrixY(angle, mat) -> mat */
static uint32_t rot_matrix_y(kr_ctx *c, int32_t angle, uint32_t mat_addr) {
    ENTER(0x8c061d80u);
    int16_t s = gte_sin_fixed(c, angle);
    int16_t cs = gte_cos_fixed(c, angle);
    int16_t m[9] = { cs, 0, s, 0, 0x1000, 0, (int16_t)(-s), 0, cs };
    gte_write_mat3(c, GTE_ROTY_MAT_ADDR, m);
    gte_write_mat3(c, GTE_ROT_MAT_ADDR, m);
    gte_mul_rot_mat(c, mat_addr);
    return mat_addr;
}
PORT(8c061d80) {
    c->r[0] = rot_matrix_y(c, (int32_t)c->r[4], c->r[5]);
}

/* 0x8C0622C0: RotMatrixZ(angle, mat) -> mat */
static uint32_t rot_matrix_z(kr_ctx *c, int32_t angle, uint32_t mat_addr) {
    ENTER(0x8c0622c0u);
    int16_t s = gte_sin_fixed(c, angle);
    int16_t cs = gte_cos_fixed(c, angle);
    int16_t m[9] = { cs, (int16_t)(-s), 0, s, cs, 0, 0, 0, 0x1000 };
    gte_write_mat3(c, GTE_ROTZ_MAT_ADDR, m);
    gte_write_mat3(c, GTE_ROT_MAT_ADDR, m);
    gte_mul_rot_mat(c, mat_addr);
    return mat_addr;
}
PORT(8c0622c0) {
    c->r[0] = rot_matrix_z(c, (int32_t)c->r[4], c->r[5]);
}

/* 0x8C062800: RotMatrixZYX(rot, mat) -> mat */
static uint32_t rot_matrix_zyx(kr_ctx *c, uint32_t rot_addr, uint32_t mat_addr) {
    ENTER(0x8c062800u);
    int16_t ident[9] = { 0x1000, 0, 0, 0, 0x1000, 0, 0, 0, 0x1000 };
    gte_write_mat3(c, mat_addr, ident);
    c->r[4] = (uint32_t)(int32_t)(*VIEW(int16_t, rot_addr + 4u));
    c->r[5] = mat_addr;
    CALL(0x8c0622c0u);
    c->r[4] = (uint32_t)(int32_t)(*VIEW(int16_t, rot_addr + 2u));
    c->r[5] = mat_addr;
    CALL(0x8c061d80u);
    c->r[4] = (uint32_t)(int32_t)(*VIEW(int16_t, rot_addr + 0u));
    c->r[5] = mat_addr;
    CALL(0x8c061840u);
    return mat_addr;
}
PORT(8c062800) {
    c->r[0] = rot_matrix_zyx(c, c->r[4], c->r[5]);
}

/* 0x8C062880: RotMatrix(rot, mat) -> mat (XYZ order) */
static uint32_t rot_matrix_xyz(kr_ctx *c, uint32_t rot_addr, uint32_t mat_addr) {
    ENTER(0x8c062880u);
    int16_t ident[9] = { 0x1000, 0, 0, 0, 0x1000, 0, 0, 0, 0x1000 };
    gte_write_mat3(c, mat_addr, ident);
    c->r[4] = (uint32_t)(int32_t)(*VIEW(int16_t, rot_addr + 0u));
    c->r[5] = mat_addr;
    CALL(0x8c061840u);
    c->r[4] = (uint32_t)(int32_t)(*VIEW(int16_t, rot_addr + 2u));
    c->r[5] = mat_addr;
    CALL(0x8c061d80u);
    c->r[4] = (uint32_t)(int32_t)(*VIEW(int16_t, rot_addr + 4u));
    c->r[5] = mat_addr;
    CALL(0x8c0622c0u);
    return mat_addr;
}
PORT(8c062880) {
    c->r[0] = rot_matrix_xyz(c, c->r[4], c->r[5]);
}

/* 0x8C062900: ScaleMatrix(mat, scale) -> mat (column-wise floorf scaling) */
static uint32_t scale_matrix(kr_ctx *c, uint32_t mat_addr, uint32_t scale_addr) {
    ENTER(0x8c062900u);
    float inv4096 = kr_bits_f(GTE_INV_4096_BITS);
    for (uint32_t col = 0u; col < 3u; col++) {
        for (uint32_t row = 0u; row < 3u; row++) {
            uint32_t elem = mat_addr + (row * 3u + col) * 2u;
            float m = (float)(*VIEW(int16_t, elem));
            float s = (float)(*VIEW(int32_t, scale_addr + col * 4u));
            kr_setf(c, 4, (m * s) * inv4096);
            CALL(0x8c0e4618u);
            *EDIT(int16_t, elem) = (int16_t)(int32_t)kr_ftrc_f(kr_f(c, 0));
        }
    }
    return mat_addr;
}
PORT(8c062900) {
    c->r[0] = scale_matrix(c, c->r[4], c->r[5]);
}

/* 0x8C062A40: ScaleMatrixFast(mat, scale) -> mat (column-wise truncating scaling) */
static uint32_t scale_matrix_fast(kr_ctx *c, uint32_t mat_addr, uint32_t scale_addr) {
    ENTER(0x8c062a40u);
    float inv4096 = kr_bits_f(GTE_INV_4096_BITS);
    for (uint32_t col = 0u; col < 3u; col++) {
        for (uint32_t row = 0u; row < 3u; row++) {
            uint32_t elem = mat_addr + (row * 3u + col) * 2u;
            float m = (float)(*VIEW(int16_t, elem));
            float s = (float)(*VIEW(int32_t, scale_addr + col * 4u));
            *EDIT(int16_t, elem) = (int16_t)(int32_t)kr_ftrc_f((m * s) * inv4096);
        }
    }
    return mat_addr;
}
PORT(8c062a40) {
    c->r[0] = scale_matrix_fast(c, c->r[4], c->r[5]);
}

/* 0x8C062C20: DC_InitVertPool — allocate 1 MiB scratch vertex buffer */
static void dc_init_vert_pool(kr_ctx *c) {
    ENTER(0x8c062c20u);
    c->r[4] = 0x00100000u;
    CALL(0x8c0495eeu);
    uint32_t base = c->r[0];
    *EDIT(uint32_t, DC_VERT_BASE_ADDR) = base;
    *EDIT(uint32_t, DC_VERT_END_ADDR) = base + 0x00100000u;
    *EDIT(uint32_t, DC_VERT_CUR_ADDR) = base;
}
PORT(8c062c20) {
    dc_init_vert_pool(c);
}

/* 0x8C062C80: DC_ResetVertPool — rewind scratch vertex buffer to start of frame */
static void dc_reset_vert_pool(kr_ctx *c) {
    ENTER(0x8c062c80u);
    *EDIT(uint32_t, DC_VERT_CUR_ADDR) = *VIEW(uint32_t, DC_VERT_BASE_ADDR);
}
PORT(8c062c80) {
    dc_reset_vert_pool(c);
}

/* 0x8C062CE0: DC_AllocVerts(count) -> 32-byte-strided vertex pointer or 0 on overflow */
static uint32_t dc_alloc_verts(kr_ctx *c, uint32_t count) {
    ENTER(0x8c062ce0u);
    uint32_t cur = *VIEW(uint32_t, DC_VERT_CUR_ADDR);
    uint32_t end = *VIEW(uint32_t, DC_VERT_END_ADDR);
    uint32_t next = cur + (count << 5);
    if (next > end) return 0u;
    *EDIT(uint32_t, DC_VERT_CUR_ADDR) = next;
    return cur;
}
PORT(8c062ce0) {
    c->r[0] = dc_alloc_verts(c, c->r[4]);
}

/* 0x8C062D20: Mtx4x4_Zero(m) -> m */
static uint32_t mtx4x4_zero(kr_ctx *c, uint32_t m_addr) {
    ENTER(0x8c062d20u);
    for (uint32_t i = 0u; i < 16u; i++) {
        *EDIT(float, m_addr + i * 4u) = 0.0f;
    }
    return m_addr;
}
PORT(8c062d20) {
    c->r[0] = mtx4x4_zero(c, c->r[4]);
}

/* 0x8C062D60: Mtx4x4_Identity(m) -> m */
static uint32_t mtx4x4_identity(kr_ctx *c, uint32_t m_addr) {
    ENTER(0x8c062d60u);
    c->r[4] = m_addr;
    CALL(0x8c062d20u);
    *EDIT(float, m_addr + 0u) = 1.0f;
    *EDIT(float, m_addr + 20u) = 1.0f;
    *EDIT(float, m_addr + 40u) = 1.0f;
    *EDIT(float, m_addr + 60u) = 1.0f;
    return m_addr;
}
PORT(8c062d60) {
    c->r[0] = mtx4x4_identity(c, c->r[4]);
}

/* 0x8C062DA0: Vec4_InitUnitW(v) — initialize homogeneous vector to (0, 0, 0, 1) */
static void vec4_init_unit_w(kr_ctx *c, uint32_t v_addr) {
    ENTER(0x8c062da0u);
    *EDIT(float, v_addr + 0u) = 0.0f;
    *EDIT(float, v_addr + 4u) = 0.0f;
    *EDIT(float, v_addr + 8u) = 0.0f;
    *EDIT(float, v_addr + 12u) = 1.0f;
}
PORT(8c062da0) {
    vec4_init_unit_w(c, c->r[4]);
}

/* 0x8C062DE0: DC_InitTransformState — allocate matrix stack, vertex pool, and unit normal table */
static void dc_init_transform_state(kr_ctx *c) {
    ENTER(0x8c062de0u);
    c->r[4] = 0x0A00u;
    CALL(0x8c0495eeu);
    uint32_t base = c->r[0];
    *EDIT(uint32_t, DC_MTX_BASE_ADDR) = base;

    c->r[4] = 0x8000u;
    CALL(0x8c0495eeu);
    *EDIT(uint32_t, DC_DRAW_BUF_ADDR) = c->r[0];

    c->r[4] = base + 0x800u; CALL(0x8c062d20u); *EDIT(uint32_t, DC_MTX_ZERO_ADDR)   = c->r[0];
    c->r[4] = base + 0x840u; CALL(0x8c062d60u); *EDIT(uint32_t, DC_MTX_POOL_1_ADDR) = c->r[0];
    c->r[4] = base + 0x880u; CALL(0x8c062d60u); *EDIT(uint32_t, DC_MTX_POOL_4_ADDR) = c->r[0];
    c->r[4] = base + 0x8C0u; CALL(0x8c062d60u); *EDIT(uint32_t, DC_MTX_POOL_0_ADDR) = c->r[0];
    c->r[4] = base + 0x900u; CALL(0x8c062d60u); *EDIT(uint32_t, DC_MTX_ACTIVE_ADDR) = c->r[0];
    c->r[4] = base + 0x940u; CALL(0x8c062d60u); *EDIT(uint32_t, DC_MTX_POOL_3_ADDR) = c->r[0];
    c->r[4] = base + 0x980u; CALL(0x8c062d60u); *EDIT(uint32_t, DC_MTX_POOL_2_ADDR) = c->r[0];

    *EDIT(uint32_t, DC_VEC_POOL_ADDR) = base + 0x9C0u;
    for (uint32_t i = 0u; i < 4u; i++) {
        c->r[4] = *VIEW(uint32_t, DC_VEC_POOL_ADDR) + i * 16u;
        CALL(0x8c062da0u);
        if (i < 3u) SPEND(7);
    }

    c->r[4] = *VIEW(uint32_t, DC_MTX_ACTIVE_ADDR);
    CALL(0x8c010104u);
    CALL(0x8c062c20u);

    c->r[4] = 0x0F40u;
    CALL(0x8c0495eeu);
    uint32_t norms = c->r[0];
    *EDIT(uint32_t, DC_NORM_TABLE_ADDR) = norms;

    float inv4096 = kr_bits_f(GTE_INV_4096_BITS);
    for (uint32_t i = 0u; i < 244u; i++) {
        uint32_t src = DC_NORM_SRC_ADDR + i * 8u;
        uint32_t dst = norms + i * 16u;
        float x = (float)(*VIEW(int16_t, src + 0u)) * inv4096;
        float y = (float)(*VIEW(int16_t, src + 2u)) * inv4096;
        float z = (float)(*VIEW(int16_t, src + 4u)) * inv4096;
        *EDIT(float, dst + 0u) = x;
        *EDIT(float, dst + 4u) = y;
        *EDIT(float, dst + 8u) = z;
        *EDIT(float, dst + 12u) = 0.0f;

        float sum = y * y;
        sum = x * x + sum;
        sum = z * z + sum;
        float len = sqrtf(sum);
        if (len != len) {
            kr_setf(c, 4, sum);
            CALL(0x8c0e4a0cu);
            len = kr_f(c, 0);
        }
        *EDIT(float, dst + 0u) = x / len;
        *EDIT(float, dst + 4u) = y / len;
        *EDIT(float, dst + 8u) = z / len;
        if (i < 243u) SPEND(55);
    }
}
PORT(8c062de0) {
    dc_init_transform_state(c);
}

/* 0x8C063160: DC_LoadGteMatrix — convert fixed-point MATRIX into active 4x4 float matrix and load XMTRX */
static void dc_load_gte_matrix(kr_ctx *c, uint32_t src_addr) {
    ENTER(0x8c063160u);
    uint32_t dst = *VIEW(uint32_t, DC_MTX_ACTIVE_ADDR);
    float inv4096 = kr_bits_f(GTE_INV_4096_BITS);

    for (uint32_t row = 0u; row < 3u; row++) {
        *EDIT(float, dst + (row + 0u) * 4u)  = (float)(*VIEW(int16_t, src_addr + (row * 3u + 0u) * 2u)) * inv4096;
        *EDIT(float, dst + (row + 4u) * 4u)  = (float)(*VIEW(int16_t, src_addr + (row * 3u + 1u) * 2u)) * inv4096;
        *EDIT(float, dst + (row + 8u) * 4u)  = (float)(*VIEW(int16_t, src_addr + (row * 3u + 2u) * 2u)) * inv4096;
        *EDIT(float, dst + (row + 12u) * 4u) = (float)(*VIEW(int32_t, src_addr + 20u + row * 4u));
    }

    c->r[4] = dst;
    CALL(0x8c010104u);
}
PORT(8c063160) {
    dc_load_gte_matrix(c, c->r[4]);
}

/* 0x8C0633E0: DC_ConvertGteMatrix — convert fixed-point MATRIX into column-major 4x4 float matrix */
static void dc_convert_gte_matrix(kr_ctx *c, uint32_t src_addr, uint32_t dst_addr) {
    ENTER(0x8c0633e0u);
    float inv4096 = kr_bits_f(GTE_INV_4096_BITS);

    for (uint32_t row = 0u; row < 3u; row++) {
        *EDIT(float, dst_addr + (row + 0u) * 4u)  = (float)(*VIEW(int16_t, src_addr + (row * 3u + 0u) * 2u)) * inv4096;
        *EDIT(float, dst_addr + (row + 4u) * 4u)  = (float)(*VIEW(int16_t, src_addr + (row * 3u + 1u) * 2u)) * inv4096;
        *EDIT(float, dst_addr + (row + 8u) * 4u)  = (float)(*VIEW(int16_t, src_addr + (row * 3u + 2u) * 2u)) * inv4096;
        *EDIT(float, dst_addr + (row + 12u) * 4u) = (float)(*VIEW(int32_t, src_addr + 20u + row * 4u));
    }
    *EDIT(float, dst_addr + 12u) = 0.0f;
    *EDIT(float, dst_addr + 28u) = 0.0f;
    *EDIT(float, dst_addr + 44u) = 0.0f;
    *EDIT(float, dst_addr + 60u) = 1.0f;
}
PORT(8c0633e0) {
    dc_convert_gte_matrix(c, c->r[4], c->r[5]);
}
