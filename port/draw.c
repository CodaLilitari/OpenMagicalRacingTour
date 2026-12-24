/* OpenMagicalRacingTour's port: polygon clipping, adaptive subdivision,
 * sky/2D helpers, quaternion/Euler math, and 3D model/terrain draw routines.
 *
 * Batch 4a: 34 routines (clipping/subdivision, 2D/sky helpers, G2Quat/Euler).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "b2_common.h"

/* ---- Globals in 1ST_READ.BIN (Dreamcast US V1.001) ------------------------------------------ */

#define ADDR_GAME_TRACKER_PTR   0x8C12380Cu
#define ADDR_CLIP_DISPATCH_TBL  0x8C13CC10u /* 8 ptrs: 8c073e20..8c073f80 */
#define ADDR_SUBDIV_DISPATCH    0x8C13CC30u /* 8 ptrs: 8c074520..8c074640 */

#define ADDR_SUBDIV_THRESHOLDS  0x8C1A8180u /* int32_t[] depth Z thresholds */
#define ADDR_SUBDIV_VERT_PTR    0x8C1A818Cu /* next 20-byte clip/subdiv vertex */
#define ADDR_SUBDIV_TPAGE_WORD  0x8C1A8190u /* high 16 bits = tpage */
#define ADDR_SUBDIV_CLUT_WORD   0x8C1A8194u /* high 16 bits = clut */
#define ADDR_SUBDIV_CODE_WORD   0x8C1A8198u /* bits 24..25 = semi-trans flags */
#define ADDR_SUBDIV_FLAGS       0x8C1A81A4u /* bit 10 = invert NCLIP winding */
#define ADDR_SUBDIV_PRIM_PTR    0x8C1A81A8u /* current prim output pointer */
#define ADDR_SUBDIV_OT_PTR      0x8C1A81ACu /* OT base pointer */
#define ADDR_SUBDIV_OTZ_BIAS    0x8C1A81B0u /* OTZ additive offset */
#define ADDR_NEAR_CLIP_Z        0x8C1CE0F8u /* int32_t near-plane clip Z */

#define ADDR_SCREEN_OFF_X       0x8C1A9574u /* int16_t screen X origin */
#define ADDR_SCREEN_OFF_Y       0x8C1A8CF0u /* int16_t screen Y origin */

/* ---- External routine addresses ------------------------------------------------------------- */

#define FN_MATH_ATAN2           0x8C08EB40u
#define FN_MATH_ACOS            0x8C08EBC0u
#define FN_MATH_SQRT            0x8C08EDE0u

/* ---- Local helpers -------------------------------------------------------------------------- */

static inline int draw_tri_offscreen(uint32_t sxy0, uint32_t sxy1, uint32_t sxy2) {
    if (((sxy1 & 0x80008000u) & sxy0 & sxy2) != 0u) return 1;
    if ((((0x01E00280u - sxy0) & ((0x01E00280u - sxy1) & 0x80008000u)) &
         (0x01E00280u - sxy2)) != 0u) return 1;
    return 0;
}

static inline int32_t draw_nclip_sxy(kr_ctx *c, uint32_t sxy0, uint32_t sxy1, uint32_t sxy2) {
    *EDIT(uint32_t, B2_GTE_SXY0_ADDR) = sxy0;
    *EDIT(uint32_t, B2_GTE_SXY1_ADDR) = sxy1;
    *EDIT(uint32_t, B2_GTE_SXY2_ADDR) = sxy2;
    CALL(B2_GTE_NCLIP);
    int32_t area = *VIEW(int32_t, B2_GTE_MAC0_ADDR);
    if ((*VIEW(uint32_t, ADDR_SUBDIV_FLAGS) & 1024u) != 0u) area = -area;
    return area;
}

static inline int16_t draw_mul_hi16_round(int32_t diff, int32_t t) {
    return (int16_t)((uint32_t)(diff * t + 0x8000) >> 16);
}

static inline int16_t draw_mat3_get(uint32_t mat, int row, int col) {
    return *VIEW(int16_t, mat + (uint32_t)(row * 6 + col * 2));
}

/* ---- Near-plane triangle clipping & adaptive subdivision (0x8C073980..0x8C074660) ----------- */

/* 0x8C073980: DRAW_ClipCullAndSubmit(v0, v1, v2, wire_color) */
static void draw_clip_cull_and_submit(kr_ctx *c, uint32_t v0, uint32_t v1,
                                      uint32_t v2, uint32_t wire_color) {
    ENTER(0x8C073980u);
    FRAME(24);

    uint32_t sxy0 = *VIEW(uint32_t, v0 + 0x0Cu);
    uint32_t sxy1 = *VIEW(uint32_t, v1 + 0x0Cu);
    uint32_t sxy2 = *VIEW(uint32_t, v2 + 0x0Cu);
    if (draw_tri_offscreen(sxy0, sxy1, sxy2)) return;
    if (draw_nclip_sxy(c, sxy0, sxy1, sxy2) > 0) return;

    c->r[4] = v0;
    c->r[5] = v1;
    c->r[6] = v2;
    c->r[7] = wire_color;
    CALL(0x8C073FA0u);
}
PORT(8c073980) { draw_clip_cull_and_submit(c, c->r[4], c->r[5], c->r[6], c->r[7]); }

/* 0x8C073A40: DRAW_ClipLerpVertex(a, b, out, t_q16) */
static void draw_clip_lerp_vertex(kr_ctx *c, uint32_t a, uint32_t b, uint32_t out, int32_t t) {
    ENTER(0x8C073A40u);

    for (uint32_t off = 0u; off < 6u; off += 2u) {
        int16_t av = *VIEW(int16_t, a + off);
        int16_t bv = *VIEW(int16_t, b + off);
        *EDIT(int16_t, out + off) = (int16_t)(av + draw_mul_hi16_round((int32_t)bv - (int32_t)av, t));
    }
    for (uint32_t off = 6u; off < 11u; off++) {
        uint8_t av = *VIEW(uint8_t, a + off);
        uint8_t bv = *VIEW(uint8_t, b + off);
        *EDIT(uint8_t, out + off) = (uint8_t)(av + draw_mul_hi16_round((int32_t)bv - (int32_t)av, t));
    }
}
PORT(8c073a40) { draw_clip_lerp_vertex(c, c->r[4], c->r[5], c->r[6], (int32_t)c->r[7]); }

/* 0x8C073B40: DRAW_ClipNear1Front(v_in, v_out1, v_out2) */
static void draw_clip_near_1front(kr_ctx *c, uint32_t v_in, uint32_t v_out1, uint32_t v_out2) {
    ENTER(0x8C073B40u);
    FRAME(36);

    int32_t near_z = *VIEW(int32_t, ADDR_NEAR_CLIP_Z);
    int32_t z_in = (int32_t)(*VIEW(uint16_t, v_in + 0x10u));
    int32_t z_o1 = (int32_t)(*VIEW(uint16_t, v_out1 + 0x10u));
    int32_t t1 = b2_sdiv(c, (z_in - near_z) << 16, z_in - z_o1);

    uint32_t e1 = *VIEW(uint32_t, ADDR_SUBDIV_VERT_PTR);
    *EDIT(uint32_t, ADDR_SUBDIV_VERT_PTR) = e1 + 20u;
    c->r[4] = v_in;
    c->r[5] = v_out1;
    c->r[6] = e1;
    c->r[7] = (uint32_t)t1;
    CALL(0x8C073A40u);

    near_z = *VIEW(int32_t, ADDR_NEAR_CLIP_Z);
    z_in = (int32_t)(*VIEW(uint16_t, v_in + 0x10u));
    int32_t z_o2 = (int32_t)(*VIEW(uint16_t, v_out2 + 0x10u));
    int32_t t2 = b2_sdiv(c, (z_in - near_z) << 16, z_in - z_o2);

    uint32_t e2 = *VIEW(uint32_t, ADDR_SUBDIV_VERT_PTR);
    *EDIT(uint32_t, ADDR_SUBDIV_VERT_PTR) = e2 + 20u;
    c->r[4] = v_in;
    c->r[5] = v_out2;
    c->r[6] = e2;
    c->r[7] = (uint32_t)t2;
    CALL(0x8C073A40u);

    b2_gte_set_v(B2_GTE_V0_ADDR, *VIEW(int16_t, e1 + 0u), *VIEW(int16_t, e1 + 2u), *VIEW(int16_t, e1 + 4u));
    b2_gte_set_v(B2_GTE_V1_ADDR, *VIEW(int16_t, e2 + 0u), *VIEW(int16_t, e2 + 2u), *VIEW(int16_t, e2 + 4u));
    b2_gte_set_v(B2_GTE_V2_ADDR, *VIEW(int16_t, e2 + 0u), *VIEW(int16_t, e2 + 2u), *VIEW(int16_t, e2 + 4u));
    CALL(B2_GTE_RTPT);

    int16_t near_h = *VIEW(int16_t, ADDR_NEAR_CLIP_Z);
    *EDIT(int16_t, e1 + 0x10u) = near_h;
    *EDIT(int16_t, e2 + 0x10u) = near_h;
    *EDIT(uint32_t, e1 + 0x0Cu) = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
    *EDIT(uint32_t, e2 + 0x0Cu) = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);

    c->r[4] = v_in;
    c->r[5] = e1;
    c->r[6] = e2;
    c->r[7] = 0x4C0000FFu;
    CALL(0x8C073980u);
}
PORT(8c073b40) { draw_clip_near_1front(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C073C80: DRAW_ClipNear2Front(v_out, v_in1, v_in2) */
static void draw_clip_near_2front(kr_ctx *c, uint32_t v_out, uint32_t v_in1, uint32_t v_in2) {
    ENTER(0x8C073C80u);
    FRAME(48);

    int32_t near_z = *VIEW(int32_t, ADDR_NEAR_CLIP_Z);
    int32_t z_i1 = (int32_t)(*VIEW(uint16_t, v_in1 + 0x10u));
    int32_t z_out = (int32_t)(*VIEW(uint16_t, v_out + 0x10u));
    int32_t t1 = b2_sdiv(c, (z_i1 - near_z) << 16, z_i1 - z_out);

    uint32_t e1 = *VIEW(uint32_t, ADDR_SUBDIV_VERT_PTR);
    *EDIT(uint32_t, ADDR_SUBDIV_VERT_PTR) = e1 + 20u;
    c->r[4] = v_in1;
    c->r[5] = v_out;
    c->r[6] = e1;
    c->r[7] = (uint32_t)t1;
    CALL(0x8C073A40u);

    near_z = *VIEW(int32_t, ADDR_NEAR_CLIP_Z);
    int32_t z_i2 = (int32_t)(*VIEW(uint16_t, v_in2 + 0x10u));
    z_out = (int32_t)(*VIEW(uint16_t, v_out + 0x10u));
    int32_t t2 = b2_sdiv(c, (z_i2 - near_z) << 16, z_i2 - z_out);

    uint32_t e2 = *VIEW(uint32_t, ADDR_SUBDIV_VERT_PTR);
    *EDIT(uint32_t, ADDR_SUBDIV_VERT_PTR) = e2 + 20u;
    c->r[4] = v_in2;
    c->r[5] = v_out;
    c->r[6] = e2;
    c->r[7] = (uint32_t)t2;
    CALL(0x8C073A40u);

    b2_gte_set_v(B2_GTE_V0_ADDR, *VIEW(int16_t, e1 + 0u), *VIEW(int16_t, e1 + 2u), *VIEW(int16_t, e1 + 4u));
    b2_gte_set_v(B2_GTE_V1_ADDR, *VIEW(int16_t, e2 + 0u), *VIEW(int16_t, e2 + 2u), *VIEW(int16_t, e2 + 4u));
    b2_gte_set_v(B2_GTE_V2_ADDR, *VIEW(int16_t, e2 + 0u), *VIEW(int16_t, e2 + 2u), *VIEW(int16_t, e2 + 4u));
    CALL(B2_GTE_RTPT);

    int16_t near_h = *VIEW(int16_t, ADDR_NEAR_CLIP_Z);
    *EDIT(int16_t, e1 + 0x10u) = near_h;
    *EDIT(int16_t, e2 + 0x10u) = near_h;
    *EDIT(uint32_t, e1 + 0x0Cu) = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
    *EDIT(uint32_t, e2 + 0x0Cu) = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);

    uint32_t sz1_se = (uint32_t)(int32_t)(*VIEW(int16_t, v_in1 + 0x10u));
    uint32_t sz2_se = (uint32_t)(int32_t)(*VIEW(int16_t, v_in2 + 0x10u));
    if (sz1_se < sz2_se) {
        c->r[4] = e1;
        c->r[5] = v_in1;
        c->r[6] = e2;
        c->r[7] = 0x4CFFFFFFu;
        CALL(0x8C073980u);

        c->r[4] = e2;
        c->r[5] = v_in1;
        c->r[6] = v_in2;
        c->r[7] = 0x4CFFFFFFu;
        CALL(0x8C073980u);
    } else {
        c->r[4] = e1;
        c->r[5] = v_in1;
        c->r[6] = v_in2;
        c->r[7] = 0x4CFFFFFFu;
        CALL(0x8C073980u);

        c->r[4] = e1;
        c->r[5] = v_in2;
        c->r[6] = e2;
        c->r[7] = 0x4CFFFFFFu;
        CALL(0x8C073980u);
    }
}
PORT(8c073c80) { draw_clip_near_2front(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C073E20..0x8C073F80: Near-plane clip dispatch table (g_13CC10[0..7]). */
PORT(8c073e20) { ENTER(0x8C073E20u); }

PORT(8c073e40) {
    ENTER(0x8C073E40u);
    FRAME(8);
    CALL(0x8C073B40u);
}

PORT(8c073e60) {
    ENTER(0x8C073E60u);
    FRAME(8);
    uint32_t v0 = c->r[4], v1 = c->r[5], v2 = c->r[6];
    c->r[4] = v1;
    c->r[5] = v2;
    c->r[6] = v0;
    CALL(0x8C073B40u);
}

PORT(8c073ea0) {
    ENTER(0x8C073EA0u);
    FRAME(8);
    uint32_t v0 = c->r[4], v1 = c->r[5], v2 = c->r[6];
    c->r[4] = v2;
    c->r[5] = v0;
    c->r[6] = v1;
    CALL(0x8C073C80u);
}

PORT(8c073ee0) {
    ENTER(0x8C073EE0u);
    FRAME(8);
    uint32_t v0 = c->r[4], v1 = c->r[5], v2 = c->r[6];
    c->r[4] = v2;
    c->r[5] = v0;
    c->r[6] = v1;
    CALL(0x8C073B40u);
}

PORT(8c073f20) {
    ENTER(0x8C073F20u);
    FRAME(8);
    uint32_t v0 = c->r[4], v1 = c->r[5], v2 = c->r[6];
    c->r[4] = v1;
    c->r[5] = v2;
    c->r[6] = v0;
    CALL(0x8C073C80u);
}

PORT(8c073f60) {
    ENTER(0x8C073F60u);
    FRAME(8);
    CALL(0x8C073C80u);
}

PORT(8c073f80) {
    ENTER(0x8C073F80u);
    FRAME(8);
    c->r[7] = 0x4C00FF00u;
    CALL(0x8C073FA0u);
}

/* 0x8C073FA0: DRAW_SubmitSubdivTri(v0, v1, v2, wire_color) */
static void draw_submit_subdiv_tri(kr_ctx *c, uint32_t v0, uint32_t v1,
                                   uint32_t v2, uint32_t wire_color) {
    ENTER(0x8C073FA0u);
    FRAME(52);

    uint32_t gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
    int32_t ot_shift = *VIEW(int32_t, gt + 0x2Cu);
    int32_t otz_bias = *VIEW(int32_t, ADDR_SUBDIV_OTZ_BIAS);

    uint32_t z0 = *VIEW(uint16_t, v0 + 0x10u);
    uint32_t z1 = *VIEW(uint16_t, v1 + 0x10u);
    uint32_t z2 = *VIEW(uint16_t, v2 + 0x10u);
    uint32_t max_z = (z0 > z1) ? z0 : z1;
    if (z2 > max_z) max_z = z2;

    int32_t otz = ((int32_t)max_z >> ot_shift) + otz_bias;
    if (otz <= 0 || otz >= *VIEW(int32_t, gt + 0x28u)) return;
    if (z0 == 0u || z1 == 0u || z2 == 0u) return;

    uint32_t prim = *VIEW(uint32_t, ADDR_SUBDIV_PRIM_PTR);
    if ((*VIEW(uint32_t, gt + 0x18034u) & 1u) != 0u) {
        uint32_t p0 = *VIEW(uint32_t, v0 + 0x0Cu);
        *EDIT(uint32_t, prim + 0x08u) = wire_color;
        *EDIT(uint32_t, prim + 0x1Cu) = 0x55555555u;
        *EDIT(uint32_t, prim + 0x0Cu) = p0;
        *EDIT(uint32_t, prim + 0x10u) = *VIEW(uint32_t, v1 + 0x0Cu);
        *EDIT(uint32_t, prim + 0x14u) = *VIEW(uint32_t, v2 + 0x0Cu);
        *EDIT(uint32_t, prim + 0x18u) = p0;
        b2_dc_submit_prim(c, prim);
        b2_ot_link(*VIEW(uint32_t, ADDR_SUBDIV_OT_PTR) + (uint32_t)(otz * 8), prim, 32u);
        prim += 32u;
    }

    *EDIT(uint32_t, prim + 0x0Cu) = *VIEW(uint32_t, v0 + 0x0Cu);
    *EDIT(uint32_t, prim + 0x18u) = *VIEW(uint32_t, v1 + 0x0Cu);
    *EDIT(uint32_t, prim + 0x24u) = *VIEW(uint32_t, v2 + 0x0Cu);

    *EDIT(int16_t, prim + 0x10u) = *VIEW(int16_t, v0 + 0x06u);
    *EDIT(int16_t, prim + 0x1Cu) = *VIEW(int16_t, v1 + 0x06u);
    *EDIT(int16_t, prim + 0x28u) = *VIEW(int16_t, v2 + 0x06u);

    *EDIT(int16_t, prim + 0x12u) = (int16_t)(*VIEW(uint32_t, ADDR_SUBDIV_CLUT_WORD) >> 16);
    *EDIT(int16_t, prim + 0x1Eu) = (int16_t)(*VIEW(uint32_t, ADDR_SUBDIV_TPAGE_WORD) >> 16);

    *EDIT(uint32_t, prim + 0x08u) = *VIEW(uint32_t, v0 + 0x08u);
    *EDIT(uint32_t, prim + 0x14u) = *VIEW(uint32_t, v1 + 0x08u);
    *EDIT(uint32_t, prim + 0x20u) = *VIEW(uint32_t, v2 + 0x08u);

    *EDIT(int16_t, prim + 0x2Cu) = *VIEW(int16_t, v0 + 0x10u);
    *EDIT(int16_t, prim + 0x2Eu) = *VIEW(int16_t, v1 + 0x10u);
    *EDIT(int16_t, prim + 0x30u) = *VIEW(int16_t, v2 + 0x10u);

    *EDIT(uint8_t, prim + 0x0Bu) = (uint8_t)(((*VIEW(uint32_t, ADDR_SUBDIV_CODE_WORD) >> 24) & 3u) | 0xB4u);

    b2_dc_submit_prim(c, prim);
    b2_ot_link(*VIEW(uint32_t, ADDR_SUBDIV_OT_PTR) + (uint32_t)(otz * 8), prim, 52u);
    *EDIT(uint32_t, ADDR_SUBDIV_PRIM_PTR) = prim + 52u;
}
PORT(8c073fa0) { draw_submit_subdiv_tri(c, c->r[4], c->r[5], c->r[6], c->r[7]); }

/* 0x8C074180: DRAW_SubdivMidXYZ(a, b, out) */
static void draw_subdiv_mid_xyz(kr_ctx *c, uint32_t a, uint32_t b, uint32_t out) {
    ENTER(0x8C074180u);
    for (uint32_t off = 0u; off < 6u; off += 2u) {
        int32_t av = *VIEW(int16_t, a + off);
        int32_t bv = *VIEW(int16_t, b + off);
        *EDIT(int16_t, out + off) = (int16_t)((av + bv + 1) >> 1);
    }
}
PORT(8c074180) { draw_subdiv_mid_xyz(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0741C0: DRAW_SubdivMidAttr(a, b, out) */
static void draw_subdiv_mid_attr(kr_ctx *c, uint32_t a, uint32_t b, uint32_t out) {
    ENTER(0x8C0741C0u);
    for (uint32_t off = 6u; off < 11u; off++) {
        uint32_t av = *VIEW(uint8_t, a + off);
        uint32_t bv = *VIEW(uint8_t, b + off);
        *EDIT(uint8_t, out + off) = (uint8_t)((av + bv) >> 1);
    }
}
PORT(8c0741c0) { draw_subdiv_mid_attr(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C074220: DRAW_Subdiv4(v0, v1, v2, depth) */
static void draw_subdiv4(kr_ctx *c, uint32_t v0, uint32_t v1, uint32_t v2, int32_t depth) {
    ENTER(0x8C074220u);
    FRAME(44);

    uint32_t m01 = *VIEW(uint32_t, ADDR_SUBDIV_VERT_PTR);
    *EDIT(uint32_t, ADDR_SUBDIV_VERT_PTR) = m01 + 20u;
    c->r[4] = v0; c->r[5] = v1; c->r[6] = m01;
    CALL(0x8C074180u);
    c->r[4] = v0; c->r[5] = v1; c->r[6] = m01;
    CALL(0x8C0741C0u);

    uint32_t m12 = *VIEW(uint32_t, ADDR_SUBDIV_VERT_PTR);
    *EDIT(uint32_t, ADDR_SUBDIV_VERT_PTR) = m12 + 20u;
    c->r[4] = v1; c->r[5] = v2; c->r[6] = m12;
    CALL(0x8C074180u);
    c->r[4] = v1; c->r[5] = v2; c->r[6] = m12;
    CALL(0x8C0741C0u);

    uint32_t m20 = *VIEW(uint32_t, ADDR_SUBDIV_VERT_PTR);
    *EDIT(uint32_t, ADDR_SUBDIV_VERT_PTR) = m20 + 20u;
    c->r[4] = v2; c->r[5] = v0; c->r[6] = m20;
    CALL(0x8C074180u);

    b2_gte_set_v(B2_GTE_V0_ADDR, *VIEW(int16_t, m01 + 0u), *VIEW(int16_t, m01 + 2u), *VIEW(int16_t, m01 + 4u));
    b2_gte_set_v(B2_GTE_V1_ADDR, *VIEW(int16_t, m12 + 0u), *VIEW(int16_t, m12 + 2u), *VIEW(int16_t, m12 + 4u));
    b2_gte_set_v(B2_GTE_V2_ADDR, *VIEW(int16_t, m20 + 0u), *VIEW(int16_t, m20 + 2u), *VIEW(int16_t, m20 + 4u));
    CALL(B2_GTE_RTPT);

    c->r[4] = v2; c->r[5] = v0; c->r[6] = m20;
    CALL(0x8C0741C0u);

    *EDIT(uint32_t, m01 + 0x0Cu) = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
    *EDIT(uint32_t, m12 + 0x0Cu) = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);
    *EDIT(uint32_t, m20 + 0x0Cu) = *VIEW(uint32_t, B2_GTE_SXY2_ADDR);
    *EDIT(int16_t, m01 + 0x10u) = *VIEW(int16_t, B2_GTE_SZ1_ADDR);
    *EDIT(int16_t, m12 + 0x10u) = *VIEW(int16_t, B2_GTE_SZ2_ADDR);
    *EDIT(int16_t, m20 + 0x10u) = *VIEW(int16_t, B2_GTE_SZ3_ADDR);

    int16_t flag_hi = (int16_t)((*VIEW(int32_t, B2_GTE_FLAG_ADDR)) >> 12);
    *EDIT(int16_t, m20 + 0x12u) = flag_hi;
    *EDIT(int16_t, m12 + 0x12u) = flag_hi;
    *EDIT(int16_t, m01 + 0x12u) = flag_hi;

    c->r[4] = v0;  c->r[5] = m01; c->r[6] = m20; c->r[7] = (uint32_t)depth;
    CALL(0x8C074660u);
    c->r[4] = m20; c->r[5] = m12; c->r[6] = v2;  c->r[7] = (uint32_t)depth;
    CALL(0x8C074660u);
    c->r[4] = m01; c->r[5] = m12; c->r[6] = m20; c->r[7] = (uint32_t)depth;
    CALL(0x8C074660u);
    c->r[4] = m01; c->r[5] = v1;  c->r[6] = m12; c->r[7] = (uint32_t)depth;
    CALL(0x8C074660u);
}
PORT(8c074220) { draw_subdiv4(c, c->r[4], c->r[5], c->r[6], (int32_t)c->r[7]); }

/* 0x8C0743C0: DRAW_Subdiv3(v0, v1, v2, depth) */
static void draw_subdiv3(kr_ctx *c, uint32_t v0, uint32_t v1, uint32_t v2, int32_t depth) {
    ENTER(0x8C0743C0u);
    FRAME(40);

    uint32_t m01 = *VIEW(uint32_t, ADDR_SUBDIV_VERT_PTR);
    *EDIT(uint32_t, ADDR_SUBDIV_VERT_PTR) = m01 + 20u;
    c->r[4] = v0; c->r[5] = v1; c->r[6] = m01;
    CALL(0x8C074180u);
    c->r[4] = v0; c->r[5] = v1; c->r[6] = m01;
    CALL(0x8C0741C0u);

    uint32_t m20 = *VIEW(uint32_t, ADDR_SUBDIV_VERT_PTR);
    *EDIT(uint32_t, ADDR_SUBDIV_VERT_PTR) = m20 + 20u;
    c->r[4] = v2; c->r[5] = v0; c->r[6] = m20;
    CALL(0x8C074180u);

    b2_gte_set_v(B2_GTE_V0_ADDR, *VIEW(int16_t, m01 + 0u), *VIEW(int16_t, m01 + 2u), *VIEW(int16_t, m01 + 4u));
    b2_gte_set_v(B2_GTE_V1_ADDR, *VIEW(int16_t, m20 + 0u), *VIEW(int16_t, m20 + 2u), *VIEW(int16_t, m20 + 4u));
    b2_gte_set_v(B2_GTE_V2_ADDR, *VIEW(int16_t, m20 + 0u), *VIEW(int16_t, m20 + 2u), *VIEW(int16_t, m20 + 4u));
    CALL(B2_GTE_RTPT);

    c->r[4] = v2; c->r[5] = v0; c->r[6] = m20;
    CALL(0x8C0741C0u);

    *EDIT(uint32_t, m01 + 0x0Cu) = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
    *EDIT(uint32_t, m20 + 0x0Cu) = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);
    *EDIT(int16_t, m01 + 0x10u) = *VIEW(int16_t, B2_GTE_SZ1_ADDR);
    *EDIT(int16_t, m20 + 0x10u) = *VIEW(int16_t, B2_GTE_SZ3_ADDR);

    int16_t flag_hi = (int16_t)((*VIEW(int32_t, B2_GTE_FLAG_ADDR)) >> 12);
    *EDIT(int16_t, m20 + 0x12u) = flag_hi;
    *EDIT(int16_t, m01 + 0x12u) = flag_hi;

    c->r[4] = v0;  c->r[5] = m01; c->r[6] = m20; c->r[7] = (uint32_t)depth;
    CALL(0x8C074660u);
    c->r[4] = m01; c->r[5] = v1;  c->r[6] = m20; c->r[7] = (uint32_t)depth;
    CALL(0x8C074660u);
    c->r[4] = m20; c->r[5] = v1;  c->r[6] = v2;  c->r[7] = (uint32_t)depth;
    CALL(0x8C074660u);
}
PORT(8c0743c0) { draw_subdiv3(c, c->r[4], c->r[5], c->r[6], (int32_t)c->r[7]); }

/* 0x8C074520..0x8C074640: Subdivision dispatch table (g_13CC30[0..7]). */
PORT(8c074520) {
    ENTER(0x8C074520u);
    FRAME(8);
    CALL(0x8C074220u);
}

PORT(8c074540) {
    ENTER(0x8C074540u);
    FRAME(8);
    CALL(0x8C074220u);
}

PORT(8c074560) {
    ENTER(0x8C074560u);
    FRAME(8);
    CALL(0x8C074220u);
}

PORT(8c074580) {
    ENTER(0x8C074580u);
    FRAME(8);
    uint32_t v0 = c->r[4], v1 = c->r[5], v2 = c->r[6];
    c->r[4] = v2;
    c->r[5] = v0;
    c->r[6] = v1;
    CALL(0x8C0743C0u);
}

PORT(8c0745c0) {
    ENTER(0x8C0745C0u);
    FRAME(8);
    CALL(0x8C074220u);
}

PORT(8c0745e0) {
    ENTER(0x8C0745E0u);
    FRAME(8);
    uint32_t v0 = c->r[4], v1 = c->r[5], v2 = c->r[6];
    c->r[4] = v1;
    c->r[5] = v2;
    c->r[6] = v0;
    CALL(0x8C0743C0u);
}

PORT(8c074620) {
    ENTER(0x8C074620u);
    FRAME(8);
    CALL(0x8C0743C0u);
}

PORT(8c074640) {
    ENTER(0x8C074640u);
    FRAME(8);
    c->r[7] = 0x4C00FF00u;
    CALL(0x8C073FA0u);
}

/* 0x8C074660: DRAW_SubdivDispatch(v0, v1, v2, depth) */
static void draw_subdiv_dispatch(kr_ctx *c, uint32_t v0, uint32_t v1, uint32_t v2, int32_t depth) {
    ENTER(0x8C074660u);
    FRAME(52);

    uint32_t sxy0 = *VIEW(uint32_t, v0 + 0x0Cu);
    uint32_t sxy1 = *VIEW(uint32_t, v1 + 0x0Cu);
    uint32_t sxy2 = *VIEW(uint32_t, v2 + 0x0Cu);
    if (draw_tri_offscreen(sxy0, sxy1, sxy2)) return;

    if (depth < 0) {
        c->r[4] = v0;
        c->r[5] = v1;
        c->r[6] = v2;
        c->r[7] = 0x4C00FF00u;
        CALL(0x8C073980u);
        return;
    }

    int16_t f0 = *VIEW(int16_t, v0 + 0x12u);
    int16_t f1 = *VIEW(int16_t, v1 + 0x12u);
    int16_t f2 = *VIEW(int16_t, v2 + 0x12u);
    if (((f0 | f1 | f2) & 102) == 0) {
        if (draw_nclip_sxy(c, sxy0, sxy1, sxy2) > 0) return;
    } else {
        b2_gte_set_v(B2_GTE_V0_ADDR, *VIEW(int16_t, v0 + 0u), *VIEW(int16_t, v0 + 2u), *VIEW(int16_t, v0 + 4u));
        CALL(B2_GTE_RTPS);
        f0 = (int16_t)((*VIEW(int32_t, B2_GTE_FLAG_ADDR)) >> 12);
        *EDIT(int16_t, v0 + 0x12u) = f0;

        b2_gte_set_v(B2_GTE_V0_ADDR, *VIEW(int16_t, v1 + 0u), *VIEW(int16_t, v1 + 2u), *VIEW(int16_t, v1 + 4u));
        CALL(B2_GTE_RTPS);
        f1 = (int16_t)((*VIEW(int32_t, B2_GTE_FLAG_ADDR)) >> 12);
        *EDIT(int16_t, v1 + 0x12u) = f1;

        b2_gte_set_v(B2_GTE_V0_ADDR, *VIEW(int16_t, v2 + 0u), *VIEW(int16_t, v2 + 2u), *VIEW(int16_t, v2 + 4u));
        CALL(B2_GTE_RTPS);
        f2 = (int16_t)((*VIEW(int32_t, B2_GTE_FLAG_ADDR)) >> 12);
        *EDIT(int16_t, v2 + 0x12u) = f2;

        if (((f0 | f1 | f2) & 102) == 0) {
            if (draw_nclip_sxy(c, *VIEW(uint32_t, v0 + 0x0Cu),
                               *VIEW(uint32_t, v1 + 0x0Cu),
                               *VIEW(uint32_t, v2 + 0x0Cu)) > 0) return;
        }
    }

    depth -= 1;
    int32_t thresh = *VIEW(int32_t, ADDR_SUBDIV_THRESHOLDS + (uint32_t)(depth << 2));
    uint32_t mask = 0u;
    if ((int32_t)(*VIEW(uint16_t, v0 + 0x10u)) > thresh) mask |= 1u;
    if ((int32_t)(*VIEW(uint16_t, v1 + 0x10u)) > thresh) mask |= 2u;
    if ((int32_t)(*VIEW(uint16_t, v2 + 0x10u)) > thresh) mask |= 4u;

    if (depth == -1) {
        uint32_t fn = *VIEW(uint32_t, ADDR_CLIP_DISPATCH_TBL + (mask << 2));
        c->r[4] = v0;
        c->r[5] = v1;
        c->r[6] = v2;
        CALL(fn);
    } else {
        uint32_t fn = *VIEW(uint32_t, ADDR_SUBDIV_DISPATCH + (mask << 2));
        c->r[4] = v0;
        c->r[5] = v1;
        c->r[6] = v2;
        c->r[7] = (uint32_t)depth;
        CALL(fn);
    }
}
PORT(8c074660) { draw_subdiv_dispatch(c, c->r[4], c->r[5], c->r[6], (int32_t)c->r[7]); }

/* ---- 2D quad & sky color helpers (0x8C079640, 9700, A500, A5C0) ----------------------------- */

/* 0x8C079640: DRAW_FlatQuad2D(color_ptr, x0, y0, x1, y1, x2, y2, x3, y3, prim_pool, ot_slot) */
static void draw_flat_quad_2d(kr_ctx *c, uint32_t color_ptr,
                              int16_t x0, int16_t y0, int16_t x1, int16_t y1,
                              int16_t x2, int16_t y2, int16_t x3, int16_t y3,
                              uint32_t prim_pool, uint32_t ot_slot) {
    ENTER(0x8C079640u);
    FRAME(32);

    uint32_t prim = *VIEW(uint32_t, prim_pool + 4u);
    if (prim >= *VIEW(uint32_t, prim_pool + 8u) - 52u) return;

    *EDIT(uint32_t, prim + 0x08u) = *VIEW(uint32_t, color_ptr);
    *EDIT(uint8_t, prim + 0x0Bu) = 0x28u;
    *EDIT(int16_t, prim + 0x0Cu) = x0;
    *EDIT(int16_t, prim + 0x0Eu) = y0;
    *EDIT(int16_t, prim + 0x10u) = x1;
    *EDIT(int16_t, prim + 0x12u) = y1;
    *EDIT(int16_t, prim + 0x14u) = x2;
    *EDIT(int16_t, prim + 0x16u) = y2;
    *EDIT(int16_t, prim + 0x18u) = x3;
    *EDIT(int16_t, prim + 0x1Au) = y3;

    b2_dc_submit_prim(c, prim);
    b2_ot_link(ot_slot, prim, 28u);
    *EDIT(uint32_t, prim_pool + 4u) = prim + 28u;
    *EDIT(uint32_t, prim_pool + 0u) = *VIEW(uint32_t, prim_pool + 0u) + 1u;
}
PORT(8c079640) {
    int16_t y1 = *VIEW(int16_t, c->r[15] + 0x00u);
    int16_t x2 = (int16_t)*VIEW(int32_t, c->r[15] + 0x04u);
    int16_t y2 = (int16_t)*VIEW(int32_t, c->r[15] + 0x08u);
    int16_t x3 = (int16_t)*VIEW(int32_t, c->r[15] + 0x0Cu);
    int16_t y3 = (int16_t)*VIEW(int32_t, c->r[15] + 0x10u);
    uint32_t prim_pool = *VIEW(uint32_t, c->r[15] + 0x14u);
    uint32_t ot_slot = *VIEW(uint32_t, c->r[15] + 0x18u);
    draw_flat_quad_2d(c, c->r[4], (int16_t)c->r[5], (int16_t)c->r[6], (int16_t)c->r[7],
                      y1, x2, y2, x3, y3, prim_pool, ot_slot);
}

/* 0x8C079700: DRAW_TranslucentQuad2D(x0,y0,x1,y1, x2,y2,x3,y3, r,g,b,abr, prim_pool, ot_slot) */
static void draw_translucent_quad_2d(kr_ctx *c,
                                     int16_t x0, int16_t y0, int16_t x1, int16_t y1,
                                     int16_t x2, int16_t y2, int16_t x3, int16_t y3,
                                     uint8_t r, uint8_t g, uint8_t b, int16_t abr,
                                     uint32_t prim_pool, uint32_t ot_slot) {
    ENTER(0x8C079700u);
    FRAME(48);

    uint32_t prim = *VIEW(uint32_t, prim_pool + 4u);
    if (prim >= *VIEW(uint32_t, prim_pool + 8u) - 52u) return;

    *EDIT(uint32_t, prim + 0x08u) = ((uint32_t)(int32_t)abr << 5) | 0xE1000208u;
    *EDIT(uint8_t, prim + 0x0Fu) = 0x2Au;
    *EDIT(uint8_t, prim + 0x0Cu) = r;
    *EDIT(uint8_t, prim + 0x0Du) = g;
    *EDIT(uint8_t, prim + 0x0Eu) = b;
    *EDIT(int16_t, prim + 0x10u) = x0;
    *EDIT(int16_t, prim + 0x12u) = y0;
    *EDIT(int16_t, prim + 0x14u) = x1;
    *EDIT(int16_t, prim + 0x16u) = y1;
    *EDIT(int16_t, prim + 0x18u) = x2;
    *EDIT(int16_t, prim + 0x1Au) = y2;
    *EDIT(int16_t, prim + 0x1Cu) = x3;
    *EDIT(int16_t, prim + 0x1Eu) = y3;

    b2_dc_submit_prim(c, prim);
    b2_ot_link(ot_slot, prim, 32u);
    *EDIT(uint32_t, prim_pool + 4u) = prim + 32u;
    *EDIT(uint32_t, prim_pool + 0u) = *VIEW(uint32_t, prim_pool + 0u) + 1u;
}
PORT(8c079700) {
    int16_t x2 = *VIEW(int16_t, c->r[15] + 0x00u);
    int16_t y2 = (int16_t)*VIEW(int32_t, c->r[15] + 0x04u);
    int16_t x3 = (int16_t)*VIEW(int32_t, c->r[15] + 0x08u);
    int16_t y3 = (int16_t)*VIEW(int32_t, c->r[15] + 0x0Cu);
    uint8_t r = (uint8_t)*VIEW(int32_t, c->r[15] + 0x10u);
    uint8_t g = (uint8_t)*VIEW(int32_t, c->r[15] + 0x14u);
    uint8_t b = (uint8_t)*VIEW(int32_t, c->r[15] + 0x18u);
    int16_t abr = (int16_t)*VIEW(int32_t, c->r[15] + 0x1Cu);
    uint32_t prim_pool = *VIEW(uint32_t, c->r[15] + 0x20u);
    uint32_t ot_slot = *VIEW(uint32_t, c->r[15] + 0x24u);
    draw_translucent_quad_2d(c, (int16_t)c->r[4], (int16_t)c->r[5],
                             (int16_t)c->r[6], (int16_t)c->r[7],
                             x2, y2, x3, y3, r, g, b, abr, prim_pool, ot_slot);
}

/* 0x8C07A500: DRAW_SkyGradQuad(c_top, c_bot, y_top, y_bot, width, ot_slot, prim, tilt) */
static uint32_t draw_sky_grad_quad(kr_ctx *c, uint32_t c_top, uint32_t c_bot,
                                   int32_t y_top, int32_t y_bot, int32_t width,
                                   uint32_t ot_slot, uint32_t prim, int32_t tilt) {
    ENTER(0x8C07A500u);
    FRAME(32);

    int16_t ox = *VIEW(int16_t, ADDR_SCREEN_OFF_X);
    int16_t oy = *VIEW(int16_t, ADDR_SCREEN_OFF_Y);

    *EDIT(int16_t, prim + 0x1Cu) = ox;
    *EDIT(int16_t, prim + 0x0Cu) = ox;
    *EDIT(int16_t, prim + 0x0Eu) = (int16_t)(y_top + tilt + oy);
    *EDIT(int16_t, prim + 0x16u) = (int16_t)(y_top - tilt + oy);
    *EDIT(int16_t, prim + 0x24u) = (int16_t)(width + ox);
    *EDIT(int16_t, prim + 0x14u) = (int16_t)(width + ox);
    *EDIT(int16_t, prim + 0x1Eu) = (int16_t)(y_bot + tilt + oy);
    *EDIT(int16_t, prim + 0x26u) = (int16_t)(y_bot - tilt + oy);

    *EDIT(uint32_t, prim + 0x08u) = c_top;
    *EDIT(uint32_t, prim + 0x10u) = c_top;
    *EDIT(uint32_t, prim + 0x18u) = c_bot;
    *EDIT(uint32_t, prim + 0x20u) = c_bot;
    *EDIT(uint8_t, prim + 0x0Bu) = 0x38u;

    b2_dc_submit_prim(c, prim);
    b2_ot_link(ot_slot, prim, 40u);
    return prim + 40u;
}
PORT(8c07a500) {
    int32_t width = *VIEW(int32_t, c->r[15] + 0x00u);
    uint32_t ot_slot = *VIEW(uint32_t, c->r[15] + 0x04u);
    uint32_t prim = *VIEW(uint32_t, c->r[15] + 0x08u);
    int32_t tilt = *VIEW(int32_t, c->r[15] + 0x0Cu);
    c->r[0] = draw_sky_grad_quad(c, c->r[4], c->r[5], (int32_t)c->r[6], (int32_t)c->r[7],
                                 width, ot_slot, prim, tilt);
}

/* 0x8C07A5C0: DRAW_GetSkyColor(angle) — reads uninitialized 4th stack byte via UNSET_ROOM. */
static uint32_t draw_get_sky_color(kr_ctx *c, uint32_t angle) {
    ENTER(0x8C07A5C0u);
    FRAME(24);
    uint32_t color_buf = IN_FRAME(0);
    UNSET_ROOM(color_buf, 24u);

    int32_t a = (int32_t)(angle & 4095u);
    if (a > 2048) a = 4096 - a;

    uint32_t gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
    uint32_t c_hi_addr, c_lo_addr;
    int32_t t;
    if (a <= 1023) {
        c_hi_addr = gt + 0x180E0u;
        c_lo_addr = gt + 0x180DCu;
        int32_t thresh = *VIEW(int32_t, gt + 0x180ECu);
        if (thresh == 0) {
            t = a;
        } else if (a < thresh) {
            return *VIEW(uint32_t, gt + 0x180DCu);
        } else {
            t = b2_sdiv(c, (a - thresh) << 10, 1024 - thresh);
        }
    } else {
        a -= 1024;
        c_hi_addr = gt + 0x180D4u;
        c_lo_addr = gt + 0x180D8u;
        int32_t thresh = *VIEW(int32_t, gt + 0x180E8u);
        if (thresh == 0) {
            t = a;
        } else {
            int32_t span = 1024 - thresh;
            if (a > span) {
                return *VIEW(uint32_t, gt + 0x180D4u);
            }
            t = b2_sdiv(c, a << 10, span);
        }
    }

    for (uint32_t i = 0u; i < 3u; i++) {
        int32_t hi = (int32_t)(*VIEW(uint8_t, c_hi_addr + i));
        int32_t lo = (int32_t)(*VIEW(uint8_t, c_lo_addr + i));
        int32_t val = (((hi - lo) * t) >> 10) + lo;
        *EDIT(uint8_t, color_buf + i) = (uint8_t)val;
    }
    return *VIEW(uint32_t, color_buf);
}
PORT(8c07a5c0) { c->r[0] = draw_get_sky_color(c, c->r[4]); }

/* ---- Quaternion & Euler angle math (0x8C07CA40..0x8C07CDE0) --------------------------------- */

/* 0x8C07CA40: G2Quat_ToEuler(quat, euler, order) */
static void g2_quat_to_euler(kr_ctx *c, uint32_t quat, uint32_t euler, uint32_t order) {
    ENTER(0x8C07CA40u);
    FRAME(48);

    uint32_t mat = IN_FRAME(0);
    c->r[4] = mat;
    c->r[5] = quat;
    CALL(0x8C07CD20u);

    c->r[4] = mat;
    c->r[5] = euler;
    c->r[6] = order;
    CALL(0x8C07CA80u);
}
PORT(8c07ca40) { g2_quat_to_euler(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C07CA80: G2EulerAngles_FromMatrix(mat, euler, order) */
static void g2_euler_angles_from_matrix(kr_ctx *c, uint32_t mat, uint32_t euler, uint32_t order) {
    ENTER(0x8C07CA80u);
    FRAME(68);

    static const int8_t eul_safe[4] = { 0, 1, 2, 0 };
    static const int8_t eul_next[4] = { 1, 2, 0, 1 };

    uint32_t frm = order & 1u;
    uint32_t rep = (order >> 1) & 1u;
    uint32_t par = (order >> 2) & 1u;
    int i = eul_safe[(order >> 3) & 3u];
    int j = eul_next[i + (int)par];
    int k = eul_next[i + 1 - (int)par];

    int16_t ex, ey, ez;
    if (rep == 1u) {
        int32_t mij = draw_mat3_get(mat, i, j);
        int32_t mik = draw_mat3_get(mat, i, k);
        c->r[4] = (uint32_t)((mij * mij + mik * mik) >> 12);
        CALL(FN_MATH_SQRT);
        int32_t sy = (int32_t)c->r[0];

        if (sy > 16) {
            c->r[4] = (uint32_t)(int32_t)draw_mat3_get(mat, i, j);
            c->r[5] = (uint32_t)(int32_t)draw_mat3_get(mat, i, k);
            CALL(FN_MATH_ATAN2);
            ex = (int16_t)c->r[0];

            c->r[4] = (uint32_t)sy;
            c->r[5] = (uint32_t)(int32_t)draw_mat3_get(mat, i, i);
            CALL(FN_MATH_ATAN2);
            ey = (int16_t)c->r[0];

            c->r[4] = (uint32_t)(int32_t)draw_mat3_get(mat, j, i);
            c->r[5] = (uint32_t)(int32_t)(-draw_mat3_get(mat, k, i));
            CALL(FN_MATH_ATAN2);
            ez = (int16_t)c->r[0];
        } else {
            c->r[4] = (uint32_t)(int32_t)(-draw_mat3_get(mat, j, k));
            c->r[5] = (uint32_t)(int32_t)draw_mat3_get(mat, j, j);
            CALL(FN_MATH_ATAN2);
            ex = (int16_t)c->r[0];

            c->r[4] = (uint32_t)sy;
            c->r[5] = (uint32_t)(int32_t)draw_mat3_get(mat, i, i);
            CALL(FN_MATH_ATAN2);
            ey = (int16_t)c->r[0];
            ez = 0;
        }
    } else {
        int32_t mii = draw_mat3_get(mat, i, i);
        int32_t mji = draw_mat3_get(mat, j, i);
        c->r[4] = (uint32_t)((mii * mii + mji * mji) >> 12);
        CALL(FN_MATH_SQRT);
        int32_t cy = (int32_t)c->r[0];

        if (cy > 16) {
            c->r[4] = (uint32_t)(int32_t)draw_mat3_get(mat, k, j);
            c->r[5] = (uint32_t)(int32_t)draw_mat3_get(mat, k, k);
            CALL(FN_MATH_ATAN2);
            ex = (int16_t)c->r[0];

            c->r[4] = (uint32_t)(int32_t)(-draw_mat3_get(mat, k, i));
            c->r[5] = (uint32_t)cy;
            CALL(FN_MATH_ATAN2);
            ey = (int16_t)c->r[0];

            c->r[4] = (uint32_t)(int32_t)draw_mat3_get(mat, j, i);
            c->r[5] = (uint32_t)(int32_t)draw_mat3_get(mat, i, i);
            CALL(FN_MATH_ATAN2);
            ez = (int16_t)c->r[0];
        } else {
            c->r[4] = (uint32_t)(int32_t)(-draw_mat3_get(mat, j, k));
            c->r[5] = (uint32_t)(int32_t)draw_mat3_get(mat, j, j);
            CALL(FN_MATH_ATAN2);
            ex = (int16_t)c->r[0];

            c->r[4] = (uint32_t)(int32_t)(-draw_mat3_get(mat, k, i));
            c->r[5] = (uint32_t)cy;
            CALL(FN_MATH_ATAN2);
            ey = (int16_t)c->r[0];
            ez = 0;
        }
    }

    if (par == 1u) {
        ex = (int16_t)(-ex);
        ey = (int16_t)(-ey);
        ez = (int16_t)(-ez);
    }
    if (frm == 1u) {
        int16_t tmp = ex;
        ex = ez;
        ez = tmp;
    }

    *EDIT(int16_t, euler + 0u) = ex;
    *EDIT(int16_t, euler + 2u) = ey;
    *EDIT(int16_t, euler + 4u) = ez;
    *EDIT(int16_t, euler + 6u) = (int16_t)order;
}
PORT(8c07ca80) { g2_euler_angles_from_matrix(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C07CD20: G2Quat_ToMatrix_S(mat, quat) */
static void g2_quat_to_matrix_s(kr_ctx *c, uint32_t mat, uint32_t quat) {
    ENTER(0x8C07CD20u);

    int32_t x = *VIEW(int16_t, quat + 0u);
    int32_t y = *VIEW(int16_t, quat + 2u);
    int32_t z = *VIEW(int16_t, quat + 4u);
    int32_t w = *VIEW(int16_t, quat + 6u);

    int32_t xx = (x * x) >> 11;
    int32_t xy = (x * y) >> 11;
    int32_t xz = (x * z) >> 11;
    int32_t yy = (y * y) >> 11;
    int32_t yz = (y * z) >> 11;
    int32_t zz = (z * z) >> 11;
    int32_t wx = (w * x) >> 11;
    int32_t wy = (w * y) >> 11;
    int32_t wz = (w * z) >> 11;

    *EDIT(int16_t, mat + 0x00u) = (int16_t)(0x1000 - (yy + zz));
    *EDIT(int16_t, mat + 0x02u) = (int16_t)(xy - wz);
    *EDIT(int16_t, mat + 0x04u) = (int16_t)(xz + wy);
    *EDIT(int16_t, mat + 0x06u) = (int16_t)(xy + wz);
    *EDIT(int16_t, mat + 0x08u) = (int16_t)(0x1000 - (xx + zz));
    *EDIT(int16_t, mat + 0x0Au) = (int16_t)(yz - wx);
    *EDIT(int16_t, mat + 0x0Cu) = (int16_t)(xz - wy);
    *EDIT(int16_t, mat + 0x0Eu) = (int16_t)(yz + wx);
    *EDIT(int16_t, mat + 0x10u) = (int16_t)(0x1000 - (xx + yy));
}
PORT(8c07cd20) { g2_quat_to_matrix_s(c, c->r[4], c->r[5]); }

/* 0x8C07CDE0: G2Quat_Slerp(ratio, q0, q1, dst, spin) */
static void g2_quat_slerp(kr_ctx *c, int32_t ratio, uint32_t q0, uint32_t q1,
                          uint32_t dst, int32_t spin) {
    ENTER(0x8C07CDE0u);
    FRAME(44);

    int32_t x0 = *VIEW(int16_t, q0 + 0u), y0 = *VIEW(int16_t, q0 + 2u);
    int32_t z0 = *VIEW(int16_t, q0 + 4u), w0 = *VIEW(int16_t, q0 + 6u);
    int32_t x1 = *VIEW(int16_t, q1 + 0u), y1 = *VIEW(int16_t, q1 + 2u);
    int32_t z1 = *VIEW(int16_t, q1 + 4u), w1 = *VIEW(int16_t, q1 + 6u);

    int32_t dot_raw = x0 * x1 + y0 * y1 + z0 * z1 + w0 * w1;
    int32_t cos_omega = (int16_t)((uint32_t)(dot_raw << 4) >> 16);
    int negate = 0;
    if (cos_omega < 0) {
        cos_omega = (int16_t)(-cos_omega);
        negate = 1;
    }

    int32_t scale0, scale1;
    if (0x1000 - cos_omega > 0) {
        c->r[4] = (uint32_t)cos_omega;
        CALL(FN_MATH_ACOS);
        int32_t omega = (int32_t)c->r[0];
        int32_t omega_spin = (int16_t)(spin * 0x1000 + omega);
        int32_t sin_omega = (int16_t)b2_sin4096(omega);
        int32_t t_omega = (ratio * omega_spin) >> 12;

        scale0 = b2_sdiv(c, b2_sin4096(omega - t_omega) << 12, sin_omega);
        scale1 = b2_sdiv(c, b2_sin4096(t_omega) << 12, sin_omega);
    } else {
        scale0 = 0x1000 - ratio;
        scale1 = ratio;
    }

    if (negate) scale1 = -scale1;

    int16_t rx = (int16_t)(((scale0 * x0) >> 12) + ((scale1 * x1) >> 12));
    int16_t ry = (int16_t)(((scale0 * y0) >> 12) + ((scale1 * y1) >> 12));
    int16_t rz = (int16_t)(((scale0 * z0) >> 12) + ((scale1 * z1) >> 12));
    int16_t rw = (int16_t)(((scale0 * w0) >> 12) + ((scale1 * w1) >> 12));

    *EDIT(int16_t, dst + 0u) = rx;
    *EDIT(int16_t, dst + 2u) = ry;
    *EDIT(int16_t, dst + 4u) = rz;
    *EDIT(int16_t, dst + 6u) = rw;

    int32_t norm_sq = ((int32_t)rw * rw + (int32_t)rx * rx +
                       (int32_t)ry * ry + (int32_t)rz * rz + 2048) >> 12;
    c->r[4] = (uint32_t)norm_sq;
    CALL(FN_MATH_SQRT);
    int32_t norm = (int32_t)c->r[0];

    *EDIT(int16_t, dst + 6u) = (int16_t)b2_sdiv(c, (int32_t)(*VIEW(int16_t, dst + 6u)) << 12, norm);
    *EDIT(int16_t, dst + 0u) = (int16_t)b2_sdiv(c, (int32_t)(*VIEW(int16_t, dst + 0u)) << 12, norm);
    *EDIT(int16_t, dst + 2u) = (int16_t)b2_sdiv(c, (int32_t)(*VIEW(int16_t, dst + 2u)) << 12, norm);
    *EDIT(int16_t, dst + 4u) = (int16_t)b2_sdiv(c, (int32_t)(*VIEW(int16_t, dst + 4u)) << 12, norm);
}
PORT(8c07cde0) {
    int32_t spin = *VIEW(int32_t, c->r[15] + 0u);
    g2_quat_slerp(c, (int32_t)c->r[4], c->r[5], c->r[6], c->r[7], spin);
}
