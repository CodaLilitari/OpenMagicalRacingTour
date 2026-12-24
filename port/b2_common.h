/* Private shared helpers for Band 2 (0x8C068000..0x8C080000) C port files.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef MRT_B2_COMMON_H
#define MRT_B2_COMMON_H

#include "mrt_port.h"

/* Library routine addresses in 1ST_READ.BIN (Dreamcast US V1.001) */
#define B2_LIB_MEMCPY   0x8C0E47B0u
#define B2_LIB_MEMSET   0x8C0E4870u
#define B2_LIB_PRINTF   0x8C0E48D8u
#define B2_LIB_SPRINTF  0x8C0E49D0u
#define B2_LIB_STRCMP   0x8C0E4A88u
#define B2_LIB_STRCPY   0x8C0E4A9Cu
#define B2_LIB_STRLEN   0x8C0E4AB0u
#define B2_LIB_VSPRINTF 0x8C0E4B4Cu
#define B2_LIB_SDIVSI3  0x8C0E840Eu
#define B2_LIB_UDIVSI3  0x8C0E8448u

/* Dreamcast software GTE emulation globals & routines */
#define B2_GTE_RT_ADDR      0x8C1A89A0u /* int16_t[9] rotation matrix */
#define B2_GTE_TR_ADDR      0x8C1A8D40u /* int32_t[3] translation vector */
#define B2_GTE_V0_ADDR      0x8C1A89F8u /* int16_t[3] vertex 0 */
#define B2_GTE_V1_ADDR      0x8C1A8938u /* int16_t[3] vertex 1 */
#define B2_GTE_V2_ADDR      0x8C1A9590u /* int16_t[3] vertex 2 */
#define B2_GTE_IR_ADDR      0x8C1A89C0u /* int16_t[3] IR1..IR3 */
#define B2_GTE_MAC_ADDR     0x8C1A8C90u /* int32_t[3] MAC1..MAC3 */
#define B2_GTE_SXY0_ADDR    0x8C1A8974u /* uint32_t packed (x | y<<16) */
#define B2_GTE_SXY1_ADDR    0x8C1A8A04u
#define B2_GTE_SXY2_ADDR    0x8C1A8CD0u
#define B2_GTE_SZ1_ADDR     0x8C1A8A00u /* int32_t */
#define B2_GTE_SZ2_ADDR     0x8C1A8CF8u
#define B2_GTE_SZ3_ADDR     0x8C1A8C8Cu
#define B2_GTE_FLAG_ADDR    0x8C1A8C88u /* uint32_t GTE flag / MAC0 overflow */
#define B2_GTE_MAC0_ADDR    0x8C1A8968u /* int32_t NCLIP / MAC0 result */
#define B2_GTE_SCRATCH_M    0x8C1A812Cu /* int16_t[9] temp matrix */
#define B2_GTE_SCRATCH_T    0x8C1A8140u /* int32_t[3] temp translation */
#define B2_GTE_IN_T_ADDR    0x8C1A95C8u /* int32_t[4] trans input for 0x8C0600C0 */
#define B2_GTE_OUT_T_ADDR   0x8C1A957Cu /* int32_t[3] trans output from 0x8C0600C0 */

#define B2_GTE_MVMVA_IR     0x8C05FF20u
#define B2_GTE_MVMVA_V0     0x8C05FFC0u
#define B2_GTE_TRANS_MUL    0x8C0600C0u
#define B2_GTE_RTPS         0x8C060300u
#define B2_GTE_RTPT         0x8C060540u
#define B2_GTE_NCLIP        0x8C0614E0u

#define B2_DC_DRAW_FLAG     0x8C1789D0u
#define B2_DC_SUBMIT_PRIM   0x8C0C2740u
#define B2_SIN_TABLE_ADDR   0x8C1A8D50u /* int16_t[1025] quarter-wave sine (0..4096) */

/* SH-4 GCC -m4 FPU-backed integer division helpers return quotient in fpul. */
static inline int32_t b2_sdiv(kr_ctx *c, int32_t num, int32_t den) {
    c->r[4] = (uint32_t)num;
    c->r[5] = (uint32_t)den;
    CALL(B2_LIB_SDIVSI3);
    return (int32_t)c->fpul;
}

static inline uint32_t b2_udiv(kr_ctx *c, uint32_t num, uint32_t den) {
    c->r[4] = num;
    c->r[5] = den;
    CALL(B2_LIB_UDIVSI3);
    return c->fpul;
}

static inline uint32_t b2_memset(kr_ctx *c, uint32_t dst, int32_t val, uint32_t len) {
    c->r[4] = dst;
    c->r[5] = (uint32_t)val;
    c->r[6] = len;
    CALL(B2_LIB_MEMSET);
    return c->r[0];
}

static inline int32_t b2_strcmp(kr_ctx *c, uint32_t a, uint32_t b) {
    c->r[4] = a;
    c->r[5] = b;
    CALL(B2_LIB_STRCMP);
    return (int32_t)c->r[0];
}

static inline void b2_gte_load_rt(uint32_t mat_addr) {
    int16_t *dst = (int16_t *)kr_port_edit(B2_GTE_RT_ADDR, 18u);
    const int16_t *src = (const int16_t *)kr_port_view(mat_addr, 18u);
    for (int i = 0; i < 9; i++) dst[i] = src[i];
}

static inline void b2_gte_load_tr(uint32_t vec_addr) {
    int32_t *dst = (int32_t *)kr_port_edit(B2_GTE_TR_ADDR, 12u);
    const int32_t *src = (const int32_t *)kr_port_view(vec_addr, 12u);
    dst[0] = src[0];
    dst[1] = src[1];
    dst[2] = src[2];
}

static inline void b2_gte_set_v(uint32_t dst_addr, int16_t x, int16_t y, int16_t z) {
    int16_t *dst = (int16_t *)kr_port_edit(dst_addr, 6u);
    dst[0] = x;
    dst[1] = y;
    dst[2] = z;
}

static inline void b2_dc_submit_prim(kr_ctx *c, uint32_t prim) {
    if (*VIEW(uint32_t, B2_DC_DRAW_FLAG) != 0u) {
        c->r[4] = prim;
        CALL(B2_DC_SUBMIT_PRIM);
    }
}

static inline void b2_ot_link(uint32_t ot_slot, uint32_t prim, uint32_t size) {
    *EDIT(uint32_t, prim + 4u) = *VIEW(uint32_t, ot_slot + 4u);
    *EDIT(uint32_t, prim + 0u) = size;
    *EDIT(uint32_t, ot_slot + 4u) = prim;
}

/* Quarter-wave fixed-point trig using the 1025-entry PS1 table at 0x8C1A8D50. */
static inline int32_t b2_sin4096(int32_t angle) {
    int32_t neg = (angle < 0);
    int32_t a = neg ? -angle : angle;
    if (a > 4095) a &= 4095;
    int32_t v;
    if (a <= 1023) {
        v = *VIEW(int16_t, B2_SIN_TABLE_ADDR + (uint32_t)(a << 1));
    } else if (a <= 2047) {
        v = *VIEW(int16_t, B2_SIN_TABLE_ADDR + (uint32_t)((2048 - a) << 1));
    } else if (a <= 3071) {
        v = -*VIEW(int16_t, B2_SIN_TABLE_ADDR + (uint32_t)((a - 2048) << 1));
    } else {
        v = -*VIEW(int16_t, B2_SIN_TABLE_ADDR + (uint32_t)((4096 - a) << 1));
    }
    return neg ? -v : v;
}

static inline int32_t b2_cos4096(int32_t angle) {
    int32_t a = (angle < 0) ? -angle : angle;
    if (a > 4095) a &= 4095;
    if (a <= 1023) {
        return *VIEW(int16_t, B2_SIN_TABLE_ADDR + (uint32_t)((1024 - a) << 1));
    } else if (a <= 2047) {
        return -*VIEW(int16_t, B2_SIN_TABLE_ADDR + (uint32_t)((a - 1024) << 1));
    } else if (a <= 3072) {
        return -*VIEW(int16_t, B2_SIN_TABLE_ADDR + (uint32_t)((3072 - a) << 1));
    } else {
        return *VIEW(int16_t, B2_SIN_TABLE_ADDR + (uint32_t)((a - 3072) << 1));
    }
}

/* Software GTE CompMatrix: out = mat_a * mat_b (matches inline PS1 GTE sequence). */
static inline void b2_gte_comp_matrix(kr_ctx *c, uint32_t mat_a, uint32_t mat_b,
                                      int16_t out_m[9], int32_t out_t[3]) {
    b2_gte_load_rt(mat_a);
    for (int col = 0; col < 3; col++) {
        *EDIT(int16_t, B2_GTE_IR_ADDR + 0u) = *VIEW(int16_t, mat_b + (uint32_t)(col * 2));
        *EDIT(int16_t, B2_GTE_IR_ADDR + 2u) = *VIEW(int16_t, mat_b + (uint32_t)(6 + col * 2));
        *EDIT(int16_t, B2_GTE_IR_ADDR + 4u) = *VIEW(int16_t, mat_b + (uint32_t)(12 + col * 2));
        CALL(B2_GTE_MVMVA_IR);
        out_m[0 + col] = *VIEW(int16_t, B2_GTE_IR_ADDR + 0u);
        out_m[3 + col] = *VIEW(int16_t, B2_GTE_IR_ADDR + 2u);
        out_m[6 + col] = *VIEW(int16_t, B2_GTE_IR_ADDR + 4u);
    }
    b2_gte_load_tr(mat_a + 0x14u);
    *EDIT(int32_t, B2_GTE_IN_T_ADDR + 0u) = *VIEW(int32_t, mat_b + 0x14u);
    *EDIT(int32_t, B2_GTE_IN_T_ADDR + 4u) = *VIEW(int32_t, mat_b + 0x18u);
    *EDIT(int32_t, B2_GTE_IN_T_ADDR + 8u) = *VIEW(int32_t, mat_b + 0x1Cu);
    *EDIT(int32_t, B2_GTE_IN_T_ADDR + 12u) = *VIEW(int32_t, mat_b + 0x20u);
    CALL(B2_GTE_TRANS_MUL);
    out_t[0] = *VIEW(int32_t, B2_GTE_OUT_T_ADDR + 0u);
    out_t[1] = *VIEW(int32_t, B2_GTE_OUT_T_ADDR + 4u);
    out_t[2] = *VIEW(int32_t, B2_GTE_OUT_T_ADDR + 8u);
}

static inline void b2_gte_load_rt_arr(const int16_t m[9]) {
    int16_t *dst = (int16_t *)kr_port_edit(B2_GTE_RT_ADDR, 18u);
    for (int i = 0; i < 9; i++) dst[i] = m[i];
}

static inline void b2_gte_load_tr_arr(const int32_t t[3]) {
    int32_t *dst = (int32_t *)kr_port_edit(B2_GTE_TR_ADDR, 12u);
    dst[0] = t[0];
    dst[1] = t[1];
    dst[2] = t[2];
}

#endif /* MRT_B2_COMMON_H */
