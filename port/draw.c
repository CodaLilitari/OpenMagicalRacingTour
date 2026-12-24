/* OpenMagicalRacingTour's port: polygon clipping, adaptive subdivision,
 * sky/2D helpers, quaternion/Euler math, and 3D model/terrain draw routines.
 *
 * All 50 reached draw/clip/BSP/model/sky/quaternion routines in Band 2.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "b2_common.h"

/* ---- Globals in 1ST_READ.BIN (Dreamcast US V1.001) ------------------------------------------ */

#define ADDR_GAME_TRACKER_PTR   0x8C12380Cu
#define ADDR_CLIP_DISPATCH_TBL  0x8C13CC10u /* 8 ptrs: 8c073e20..8c073f80 */
#define ADDR_SUBDIV_DISPATCH    0x8C13CC30u /* 8 ptrs: 8c074520..8c074640 */
#define ADDR_CLIP_ENVMAP_FORCE  0x8C13CC54u /* uint32_t envmap override in 75ce0/75440 */
#define ADDR_NUM_PLAYERS        0x8C13D094u /* int32_t active player/viewport count */
#define ADDR_NORMAL_TABLE       0x8C13DDC0u /* int16_t[N][4] 8-byte-stride normal table */

#define ADDR_SUBDIV_THRESHOLDS  0x8C1A8180u /* int32_t[] depth Z thresholds */
#define ADDR_SUBDIV_VERT_PTR    0x8C1A818Cu /* next 20-byte clip/subdiv vertex */
#define ADDR_SUBDIV_TPAGE_WORD  0x8C1A8190u /* high 16 bits = tpage */
#define ADDR_SUBDIV_CLUT_WORD   0x8C1A8194u /* high 16 bits = clut */
#define ADDR_SUBDIV_CODE_WORD   0x8C1A8198u /* bits 24..25 = semi-trans flags */
#define ADDR_SUBDIV_FLAGS       0x8C1A81A4u /* bit 10 = invert NCLIP winding */
#define ADDR_SUBDIV_PRIM_PTR    0x8C1A81A8u /* current prim output pointer */
#define ADDR_SUBDIV_OT_PTR      0x8C1A81ACu /* OT base pointer */
#define ADDR_SUBDIV_OTZ_BIAS    0x8C1A81B0u /* OTZ additive offset */
#define ADDR_BSP_SCRATCH_BASE   0x8C1A812Cu /* scratchpad RAM used by BSP/terrain cull */
#define ADDR_GTE_RGB0_ADDR      0x8C1A896Cu /* uint32_t GTE RGB0 / color input & out */
#define ADDR_GTE_RGB1_ADDR      0x8C1A8CA4u /* uint32_t GTE RGB1 output */
#define ADDR_GTE_RGB2_ADDR      0x8C1A8D28u /* uint32_t GTE RGB2 output */
#define ADDR_GTE_IR0_ADDR       0x8C1A89F0u /* int32_t GTE IR0 (fog/depth cueing) */
#define ADDR_TERRAIN_FAR_FLAG   0x8C1CE0ECu /* uint32_t terrain Z-buffer mode flag */
#define ADDR_BSP_LIGHT_CTX      0x8C1CE0F0u /* uint32_t active light context ptr */
#define ADDR_BSP_FRUSTUM_PTR    0x8C1CE0F4u /* uint32_t active frustum ptr */
#define ADDR_NEAR_CLIP_Z        0x8C1CE0F8u /* int32_t near-plane clip Z */
#define ADDR_ENVMAP_NORM_PTR    0x8C1CFBF4u /* uint32_t rotated vertex normals (12B stride) */

#define ADDR_SCREEN_OFF_X       0x8C1A9574u /* int16_t screen X origin */
#define ADDR_SCREEN_OFF_Y       0x8C1A8CF0u /* int16_t screen Y origin */
#define ADDR_DC_VIEW_OFF_X      0x8C0100A4u /* float Dreamcast viewport X origin */
#define ADDR_DC_VIEW_OFF_Y      0x8C0100A8u /* float Dreamcast viewport Y origin */

/* ---- External routine addresses ------------------------------------------------------------- */

#define FN_GTE_NCDS             0x8C060B40u
#define FN_GTE_NCDT             0x8C060D20u
#define FN_GTE_DPCS             0x8C061560u
#define FN_DRAW_TERRAIN_DEFAULT 0x8C064CC0u
#define FN_DRAW_SKY_QUAD_FLAT   0x8C066520u
#define FN_CAMERA_GET           0x8C06D260u
#define FN_DRAW_INSTANCE_ADD    0x8C0883A0u
#define FN_MATH_ATAN2           0x8C08EB40u
#define FN_MATH_ACOS            0x8C08EBC0u
#define FN_MATH_SQRT            0x8C08EDE0u
#define FN_LIGHT_ADD_ACTIVE     0x8C0B4F40u

/* ---- Local helpers -------------------------------------------------------------------------- */

static inline uint32_t draw_shld(uint32_t v, int32_t s) {
    if (s >= 0) return v << (s & 31);
    if ((s & 31) == 0) return 0u;
    return v >> ((-s) & 31);
}

static inline int32_t draw_shad(int32_t v, int32_t s) {
    if (s >= 0) return (int32_t)((uint32_t)v << (s & 31));
    if ((s & 31) == 0) return v < 0 ? -1 : 0;
    return v >> ((-s) & 31);
}

static inline int32_t draw_div3(int32_t sum) {
    return (int32_t)(((int64_t)sum * 0x55555556LL) >> 32) + (sum < 0 ? 1 : 0);
}

static inline int32_t draw_div4096_trunc(int32_t v) {
    if (v < 0) v += 4095;
    return v >> 12;
}

static inline uint32_t draw_f32_bits(float f) {
    union { float f; uint32_t u; } u;
    u.f = f;
    return u.u;
}

static inline void draw_load_normal_v(uint32_t dst_addr, uint32_t norm_tbl, uint32_t idx) {
    uint32_t src = norm_tbl + (idx << 3);
    b2_gte_set_v(dst_addr, *VIEW(int16_t, src + 0u),
                 *VIEW(int16_t, src + 2u), *VIEW(int16_t, src + 4u));
}

static inline void draw_write_wireframe(kr_ctx *c, uint32_t prim, uint32_t sxy0,
                                        uint32_t sxy1, uint32_t sxy2, uint32_t ot_slot) {
    *EDIT(uint32_t, prim + 0x08u) = 0x4C00FF00u;
    *EDIT(uint32_t, prim + 0x0Cu) = sxy0;
    *EDIT(uint32_t, prim + 0x10u) = sxy1;
    *EDIT(uint32_t, prim + 0x14u) = sxy2;
    *EDIT(uint32_t, prim + 0x18u) = sxy0;
    *EDIT(uint32_t, prim + 0x1Cu) = 0x55555555u;
    b2_dc_submit_prim(c, prim);
    b2_ot_link(ot_slot, prim, 32u);
}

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

/* ---- Terrain, BSP culling, model draw, iris wipe, and sky (Batch 4b: 16 routines) ----------- */

/* 0x8C06F1A0: DRAW_TerrainChunkZSorted(mat, chunk, primpool, ot) */
static void draw_terrain_chunk_zsorted(kr_ctx *c, uint32_t mat, uint32_t chunk,
                                       uint32_t primpool, uint32_t ot) {
    ENTER(0x8C06F1A0u);
    FRAME(88);

    uint32_t verts = *VIEW(uint32_t, chunk + 0x04u);
    uint32_t num_verts = *VIEW(uint32_t, chunk + 0x14u);
    uint32_t color_base = verts + (num_verts << 3);
    int32_t num_faces = *VIEW(int16_t, chunk + 0x02u);
    uint32_t prim = *VIEW(uint32_t, primpool + 0x04u);
    uint32_t prim_end = *VIEW(uint32_t, primpool + 0x08u);
    if (prim > prim_end - (uint32_t)(num_faces * 52)) return;

    b2_gte_load_rt(mat);
    int32_t tx = *VIEW(int32_t, mat + 0x14u) >> 4;
    int32_t ty = *VIEW(int32_t, mat + 0x18u) >> 4;
    int32_t tz = *VIEW(int32_t, mat + 0x1Cu) >> 4;
    *EDIT(int32_t, B2_GTE_SCRATCH_T + 0u) = tx;
    *EDIT(int32_t, B2_GTE_SCRATCH_T + 4u) = ty;
    *EDIT(int32_t, B2_GTE_SCRATCH_T + 8u) = tz;
    *EDIT(int32_t, B2_GTE_TR_ADDR + 0u) = tx;
    *EDIT(int32_t, B2_GTE_TR_ADDR + 4u) = ty;
    *EDIT(int32_t, B2_GTE_TR_ADDR + 8u) = tz;

    uint32_t face = *VIEW(uint32_t, chunk + 0x08u);
    uint32_t face_end = face + (uint32_t)(num_faces * 12);
    while (face < face_end) {
        verts = *VIEW(uint32_t, chunk + 0x04u);
        int32_t i0 = *VIEW(int16_t, face + 0u);
        int32_t i1 = *VIEW(int16_t, face + 2u);
        int32_t i2 = *VIEW(int16_t, face + 4u);
        uint32_t v0 = verts + (uint32_t)(i0 << 3);
        uint32_t v1 = verts + (uint32_t)(i1 << 3);
        uint32_t v2 = verts + (uint32_t)(i2 << 3);
        b2_gte_set_v(B2_GTE_V0_ADDR, *VIEW(int16_t, v0 + 0u), *VIEW(int16_t, v0 + 2u), *VIEW(int16_t, v0 + 4u));
        b2_gte_set_v(B2_GTE_V1_ADDR, *VIEW(int16_t, v1 + 0u), *VIEW(int16_t, v1 + 2u), *VIEW(int16_t, v1 + 4u));
        b2_gte_set_v(B2_GTE_V2_ADDR, *VIEW(int16_t, v2 + 0u), *VIEW(int16_t, v2 + 2u), *VIEW(int16_t, v2 + 4u));
        CALL(B2_GTE_RTPT);

        uint32_t sxy0 = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
        uint32_t sxy1 = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);
        uint32_t sxy2 = *VIEW(uint32_t, B2_GTE_SXY2_ADDR);
        if (!draw_tri_offscreen(sxy0, sxy1, sxy2)) {
            uint32_t gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
            int32_t sz_sum = *VIEW(int32_t, B2_GTE_SZ1_ADDR) +
                             *VIEW(int32_t, B2_GTE_SZ2_ADDR) +
                             *VIEW(int32_t, B2_GTE_SZ3_ADDR);
            int32_t otz = draw_shad(draw_div3(sz_sum), -*VIEW(int32_t, gt + 0x2Cu)) << 4;
            if ((*VIEW(uint32_t, B2_GTE_FLAG_ADDR) & 0x7E05E000u) == 0u &&
                otz >= 0 && otz < *VIEW(int32_t, gt + 0x28u)) {
                CALL(B2_GTE_NCLIP);
                if (*VIEW(int32_t, B2_GTE_MAC0_ADDR) < 0) {
                    gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
                    if ((*VIEW(uint32_t, gt + 0x18034u) & 1u) != 0u) {
                        uint32_t back_slot = ot + (uint32_t)(*VIEW(int32_t, gt + 0x28u) - 1) * 8u;
                        draw_write_wireframe(c, prim, sxy0, sxy1, sxy2, back_slot);
                        *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
                        prim += 32u;
                    }
                    uint32_t tpage = *VIEW(uint32_t, face + 0x08u);
                    if (tpage != 0u) {
                        uint32_t c0 = *VIEW(uint32_t, color_base + (uint32_t)(i0 << 2));
                        uint32_t c1 = *VIEW(uint32_t, color_base + (uint32_t)(i1 << 2));
                        uint32_t c2 = *VIEW(uint32_t, color_base + (uint32_t)(i2 << 2));
                        if (*VIEW(int32_t, ADDR_NUM_PLAYERS) > 1 ||
                            *VIEW(uint32_t, ADDR_TERRAIN_FAR_FLAG) != 0u) {
                            *EDIT(uint32_t, prim + 0x08u) = c0;
                            *EDIT(uint32_t, prim + 0x14u) = c1;
                            *EDIT(uint32_t, prim + 0x20u) = c2;
                            *EDIT(uint32_t, prim + 0x0Cu) = sxy0;
                            *EDIT(uint32_t, prim + 0x18u) = sxy1;
                            *EDIT(uint32_t, prim + 0x24u) = sxy2;
                            *EDIT(uint32_t, prim + 0x10u) = *VIEW(uint32_t, tpage + 0x00u);
                            *EDIT(uint32_t, prim + 0x1Cu) = *VIEW(uint32_t, tpage + 0x04u);
                            *EDIT(uint32_t, prim + 0x28u) = *VIEW(uint32_t, tpage + 0x08u);
                            *EDIT(uint8_t, prim + 0x0Bu) = 0xB4u;
                            *EDIT(int16_t, prim + 0x30u) = 0x7FFF;
                            *EDIT(int16_t, prim + 0x2Eu) = 0x7FFF;
                            *EDIT(int16_t, prim + 0x2Cu) = 0x7FFF;
                            b2_dc_submit_prim(c, prim);
                            gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
                            uint32_t back_slot = ot + (uint32_t)(*VIEW(int32_t, gt + 0x28u) - 1) * 8u;
                            b2_ot_link(back_slot, prim, 52u);
                            *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
                            prim += 52u;
                        } else {
                            *EDIT(uint32_t, prim + 0x0Cu) = sxy0;
                            *EDIT(uint32_t, prim + 0x18u) = sxy1;
                            *EDIT(uint32_t, prim + 0x24u) = sxy2;
                            *EDIT(uint32_t, prim + 0x10u) = *VIEW(uint32_t, tpage + 0x00u);
                            *EDIT(uint32_t, prim + 0x1Cu) = *VIEW(uint32_t, tpage + 0x04u);
                            *EDIT(uint32_t, prim + 0x28u) = *VIEW(uint32_t, tpage + 0x08u);
                            *EDIT(uint32_t, prim + 0x08u) = c0;
                            *EDIT(uint32_t, prim + 0x14u) = c1;
                            *EDIT(uint32_t, prim + 0x20u) = c2;
                            b2_dc_submit_prim(c, prim);
                            b2_ot_link(ot + (uint32_t)(otz << 3), prim, 44u);
                            *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
                            prim += 44u;
                        }
                    }
                }
            }
        }
        face += 12u;
        if (face < face_end) SPEND(350);
    }
    *EDIT(uint32_t, primpool + 0x04u) = prim;
}
PORT(8c06f1a0) { draw_terrain_chunk_zsorted(c, c->r[4], c->r[5], c->r[6], c->r[7]); }

/* 0x8C06F5E0: DRAW_TerrainChunkBack(mat, chunk, primpool, ot) */
static void draw_terrain_chunk_back(kr_ctx *c, uint32_t mat, uint32_t chunk,
                                    uint32_t primpool, uint32_t ot) {
    ENTER(0x8C06F5E0u);
    FRAME(80);

    uint32_t verts = *VIEW(uint32_t, chunk + 0x04u);
    uint32_t num_verts = *VIEW(uint32_t, chunk + 0x14u);
    uint32_t color_base = verts + (num_verts << 3);
    int32_t num_faces = *VIEW(int16_t, chunk + 0x02u);
    uint32_t prim = *VIEW(uint32_t, primpool + 0x04u);
    uint32_t prim_end = *VIEW(uint32_t, primpool + 0x08u);
    if (prim > prim_end - (uint32_t)(num_faces * 52)) return;

    b2_gte_load_rt(mat);
    int32_t tx = *VIEW(int32_t, mat + 0x14u) >> 4;
    int32_t ty = *VIEW(int32_t, mat + 0x18u) >> 4;
    int32_t tz = *VIEW(int32_t, mat + 0x1Cu) >> 4;
    *EDIT(int32_t, B2_GTE_SCRATCH_T + 0u) = tx;
    *EDIT(int32_t, B2_GTE_SCRATCH_T + 4u) = ty;
    *EDIT(int32_t, B2_GTE_SCRATCH_T + 8u) = tz;
    *EDIT(int32_t, B2_GTE_TR_ADDR + 0u) = tx;
    *EDIT(int32_t, B2_GTE_TR_ADDR + 4u) = ty;
    *EDIT(int32_t, B2_GTE_TR_ADDR + 8u) = tz;

    uint32_t face = *VIEW(uint32_t, chunk + 0x08u);
    uint32_t face_end = face + (uint32_t)(num_faces * 12);
    while (face < face_end) {
        verts = *VIEW(uint32_t, chunk + 0x04u);
        int32_t i0 = *VIEW(int16_t, face + 0u);
        int32_t i1 = *VIEW(int16_t, face + 2u);
        int32_t i2 = *VIEW(int16_t, face + 4u);
        uint32_t v0 = verts + (uint32_t)(i0 << 3);
        uint32_t v1 = verts + (uint32_t)(i1 << 3);
        uint32_t v2 = verts + (uint32_t)(i2 << 3);
        b2_gte_set_v(B2_GTE_V0_ADDR, *VIEW(int16_t, v0 + 0u), *VIEW(int16_t, v0 + 2u), *VIEW(int16_t, v0 + 4u));
        b2_gte_set_v(B2_GTE_V1_ADDR, *VIEW(int16_t, v1 + 0u), *VIEW(int16_t, v1 + 2u), *VIEW(int16_t, v1 + 4u));
        b2_gte_set_v(B2_GTE_V2_ADDR, *VIEW(int16_t, v2 + 0u), *VIEW(int16_t, v2 + 2u), *VIEW(int16_t, v2 + 4u));
        CALL(B2_GTE_RTPT);

        uint32_t sxy0 = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
        uint32_t sxy1 = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);
        uint32_t sxy2 = *VIEW(uint32_t, B2_GTE_SXY2_ADDR);
        if (!draw_tri_offscreen(sxy0, sxy1, sxy2) &&
            (*VIEW(uint32_t, B2_GTE_FLAG_ADDR) & 0x7E05E000u) == 0u) {
            uint32_t gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
            if ((*VIEW(uint32_t, gt + 0x18034u) & 1u) != 0u) {
                uint32_t back_slot = ot + (uint32_t)(*VIEW(int32_t, gt + 0x28u) - 1) * 8u;
                draw_write_wireframe(c, prim, sxy0, sxy1, sxy2, back_slot);
                *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
                prim += 32u;
            }
            uint32_t tpage = *VIEW(uint32_t, face + 0x08u);
            if (tpage != 0u) {
                uint32_t c0 = *VIEW(uint32_t, color_base + (uint32_t)(i0 << 2));
                uint32_t c1 = *VIEW(uint32_t, color_base + (uint32_t)(i1 << 2));
                uint32_t c2 = *VIEW(uint32_t, color_base + (uint32_t)(i2 << 2));
                if (*VIEW(int32_t, ADDR_NUM_PLAYERS) > 1) {
                    *EDIT(uint32_t, prim + 0x08u) = c0;
                    *EDIT(uint32_t, prim + 0x14u) = c1;
                    *EDIT(uint32_t, prim + 0x20u) = c2;
                    *EDIT(uint32_t, prim + 0x0Cu) = sxy0;
                    *EDIT(uint32_t, prim + 0x18u) = sxy1;
                    *EDIT(uint32_t, prim + 0x24u) = sxy2;
                    *EDIT(uint32_t, prim + 0x10u) = *VIEW(uint32_t, tpage + 0x00u);
                    *EDIT(uint32_t, prim + 0x1Cu) = *VIEW(uint32_t, tpage + 0x04u);
                    *EDIT(uint32_t, prim + 0x28u) = *VIEW(uint32_t, tpage + 0x08u);
                    *EDIT(uint8_t, prim + 0x0Bu) = 0xB4u;
                    *EDIT(int16_t, prim + 0x30u) = 0x7FFF;
                    *EDIT(int16_t, prim + 0x2Eu) = 0x7FFF;
                    *EDIT(int16_t, prim + 0x2Cu) = 0x7FFF;
                    b2_dc_submit_prim(c, prim);
                    gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
                    uint32_t back_slot = ot + (uint32_t)(*VIEW(int32_t, gt + 0x28u) - 1) * 8u;
                    b2_ot_link(back_slot, prim, 52u);
                    *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
                    prim += 52u;
                } else {
                    *EDIT(uint32_t, prim + 0x0Cu) = sxy0;
                    *EDIT(uint32_t, prim + 0x18u) = sxy1;
                    *EDIT(uint32_t, prim + 0x24u) = sxy2;
                    *EDIT(uint32_t, prim + 0x10u) = *VIEW(uint32_t, tpage + 0x00u);
                    *EDIT(uint32_t, prim + 0x1Cu) = *VIEW(uint32_t, tpage + 0x04u);
                    *EDIT(uint32_t, prim + 0x28u) = *VIEW(uint32_t, tpage + 0x08u);
                    *EDIT(uint32_t, prim + 0x08u) = c0;
                    *EDIT(uint32_t, prim + 0x14u) = c1;
                    *EDIT(uint32_t, prim + 0x20u) = c2;
                    b2_dc_submit_prim(c, prim);
                    gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
                    uint32_t back_slot = ot + (uint32_t)(*VIEW(int32_t, gt + 0x28u) - 1) * 8u;
                    b2_ot_link(back_slot, prim, 44u);
                    *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
                    prim += 44u;
                }
            }
        }
        face += 12u;
        if (face < face_end) SPEND(313);
    }
    *EDIT(uint32_t, primpool + 0x04u) = prim;
}
PORT(8c06f5e0) { draw_terrain_chunk_back(c, c->r[4], c->r[5], c->r[6], c->r[7]); }

/* 0x8C06F9C0: DRAW_TerrainChunkGouraud(mat, chunk, primpool, ot) */
static void draw_terrain_chunk_gouraud(kr_ctx *c, uint32_t mat, uint32_t chunk,
                                       uint32_t primpool, uint32_t ot) {
    ENTER(0x8C06F9C0u);
    FRAME(80);

    uint32_t verts = *VIEW(uint32_t, chunk + 0x04u);
    uint32_t num_verts = *VIEW(uint32_t, chunk + 0x14u);
    uint32_t color_base = verts + (num_verts << 3);
    int32_t num_faces = *VIEW(int16_t, chunk + 0x02u);
    uint32_t prim = *VIEW(uint32_t, primpool + 0x04u);
    uint32_t prim_end = *VIEW(uint32_t, primpool + 0x08u);
    if (prim > prim_end - (uint32_t)(num_faces * 52)) return;

    b2_gte_load_rt(mat);
    int32_t tx = *VIEW(int32_t, mat + 0x14u) >> 4;
    int32_t ty = *VIEW(int32_t, mat + 0x18u) >> 4;
    int32_t tz = *VIEW(int32_t, mat + 0x1Cu) >> 4;
    *EDIT(int32_t, B2_GTE_SCRATCH_T + 0u) = tx;
    *EDIT(int32_t, B2_GTE_SCRATCH_T + 4u) = ty;
    *EDIT(int32_t, B2_GTE_SCRATCH_T + 8u) = tz;
    *EDIT(int32_t, B2_GTE_TR_ADDR + 0u) = tx;
    *EDIT(int32_t, B2_GTE_TR_ADDR + 4u) = ty;
    *EDIT(int32_t, B2_GTE_TR_ADDR + 8u) = tz;

    uint32_t face = *VIEW(uint32_t, chunk + 0x08u);
    uint32_t face_end = face + (uint32_t)(num_faces * 12);
    while (face < face_end) {
        verts = *VIEW(uint32_t, chunk + 0x04u);
        int32_t i0 = *VIEW(int16_t, face + 0u);
        int32_t i1 = *VIEW(int16_t, face + 2u);
        int32_t i2 = *VIEW(int16_t, face + 4u);
        uint32_t v0 = verts + (uint32_t)(i0 << 3);
        uint32_t v1 = verts + (uint32_t)(i1 << 3);
        uint32_t v2 = verts + (uint32_t)(i2 << 3);
        b2_gte_set_v(B2_GTE_V0_ADDR, *VIEW(int16_t, v0 + 0u), *VIEW(int16_t, v0 + 2u), *VIEW(int16_t, v0 + 4u));
        b2_gte_set_v(B2_GTE_V1_ADDR, *VIEW(int16_t, v1 + 0u), *VIEW(int16_t, v1 + 2u), *VIEW(int16_t, v1 + 4u));
        b2_gte_set_v(B2_GTE_V2_ADDR, *VIEW(int16_t, v2 + 0u), *VIEW(int16_t, v2 + 2u), *VIEW(int16_t, v2 + 4u));
        CALL(B2_GTE_RTPT);

        uint32_t sxy0 = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
        uint32_t sxy1 = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);
        uint32_t sxy2 = *VIEW(uint32_t, B2_GTE_SXY2_ADDR);
        if (!draw_tri_offscreen(sxy0, sxy1, sxy2) &&
            (*VIEW(uint32_t, B2_GTE_FLAG_ADDR) & 0x7E05E000u) == 0u) {
            uint32_t gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
            if ((*VIEW(uint32_t, gt + 0x18034u) & 1u) != 0u) {
                uint32_t back_slot = ot + (uint32_t)(*VIEW(int32_t, gt + 0x28u) - 1) * 8u;
                draw_write_wireframe(c, prim, sxy0, sxy1, sxy2, back_slot);
                *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
                prim += 32u;
            }
            *EDIT(uint32_t, prim + 0x0Cu) = sxy0;
            *EDIT(uint32_t, prim + 0x14u) = sxy1;
            *EDIT(uint32_t, prim + 0x1Cu) = sxy2;
            *EDIT(uint32_t, prim + 0x08u) = *VIEW(uint32_t, color_base + (uint32_t)(i0 << 2));
            *EDIT(uint32_t, prim + 0x10u) = *VIEW(uint32_t, color_base + (uint32_t)(i1 << 2));
            *EDIT(uint32_t, prim + 0x18u) = *VIEW(uint32_t, color_base + (uint32_t)(i2 << 2));
            *EDIT(uint8_t, prim + 0x0Bu) = 0x30u;
            b2_dc_submit_prim(c, prim);
            gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
            uint32_t back_slot = ot + (uint32_t)(*VIEW(int32_t, gt + 0x28u) - 1) * 8u;
            b2_ot_link(back_slot, prim, 32u);
            *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
            prim += 32u;
        }
        face += 12u;
        if (face < face_end) SPEND(217);
    }
    *EDIT(uint32_t, primpool + 0x04u) = prim;
}
PORT(8c06f9c0) { draw_terrain_chunk_gouraud(c, c->r[4], c->r[5], c->r[6], c->r[7]); }

/* 0x8C06FCC0: DRAW_TerrainChunks(terrain, frustum, primpool, ot) */
static void draw_terrain_chunks(kr_ctx *c, uint32_t terrain, uint32_t frustum,
                                uint32_t primpool, uint32_t ot) {
    ENTER(0x8C06FCC0u);
    FRAME(76);

    int16_t cam_x = (int16_t)(*VIEW(int16_t, frustum + 0u) >> 4);
    int16_t cam_y = (int16_t)(*VIEW(int16_t, frustum + 2u) >> 4);
    int16_t cam_z = (int16_t)(*VIEW(int16_t, frustum + 4u) >> 4);
    *EDIT(int16_t, 0x8C1A81C4u) = cam_x;
    *EDIT(int16_t, 0x8C1A81C6u) = cam_y;
    *EDIT(int16_t, 0x8C1A81C8u) = cam_z;

    b2_gte_load_rt(frustum + 0x10u);
    b2_gte_set_v(B2_GTE_V0_ADDR, cam_x, cam_y, cam_z);
    CALL(B2_GTE_MVMVA_V0);
    int32_t p0_x = *VIEW(int32_t, B2_GTE_MAC_ADDR + 0u);
    int32_t p0_y = *VIEW(int32_t, B2_GTE_MAC_ADDR + 4u);
    int32_t p0_z = *VIEW(int32_t, B2_GTE_MAC_ADDR + 8u);
    *EDIT(int32_t, 0x8C1A81CCu) = p0_x;
    *EDIT(int32_t, 0x8C1A81D0u) = p0_y;
    *EDIT(int32_t, 0x8C1A81D4u) = p0_z;

    b2_gte_load_rt(frustum + 0x30u);
    b2_gte_set_v(B2_GTE_V0_ADDR, cam_x, cam_y, cam_z);
    CALL(B2_GTE_MVMVA_V0);
    int32_t p1_x = *VIEW(int32_t, B2_GTE_MAC_ADDR + 0u);
    int32_t p1_y = *VIEW(int32_t, B2_GTE_MAC_ADDR + 4u);
    int32_t p1_z = *VIEW(int32_t, B2_GTE_MAC_ADDR + 8u);
    *EDIT(int32_t, 0x8C1A81D8u) = p1_x;
    *EDIT(int32_t, 0x8C1A81DCu) = p1_y;
    *EDIT(int32_t, 0x8C1A81E0u) = p1_z;

    uint32_t chunk = *VIEW(uint32_t, terrain + 0x24u);
    uint32_t chunk_end = chunk + *VIEW(uint32_t, terrain + 0x20u) * 24u;
    while (chunk < chunk_end) {
        uint32_t vis_mask = draw_shld(8u, *VIEW(int32_t, frustum + 0x7Cu));
        if (((uint32_t)(int32_t)(*VIEW(int16_t, chunk + 0u)) & vis_mask) == 0u) {
            b2_gte_load_rt(frustum + 0x10u);
            b2_gte_set_v(B2_GTE_V0_ADDR, *VIEW(int16_t, chunk + 0x0Cu),
                         *VIEW(int16_t, chunk + 0x0Eu), *VIEW(int16_t, chunk + 0x10u));
            CALL(B2_GTE_MVMVA_V0);
            int32_t m0_x = *VIEW(int32_t, B2_GTE_MAC_ADDR + 0u);
            int32_t m0_y = *VIEW(int32_t, B2_GTE_MAC_ADDR + 4u);
            int32_t m0_z = *VIEW(int32_t, B2_GTE_MAC_ADDR + 8u);
            *EDIT(int32_t, 0x8C1A8194u) = m0_x;
            *EDIT(int32_t, 0x8C1A8198u) = m0_y;
            *EDIT(int32_t, 0x8C1A819Cu) = m0_z;

            int32_t rad = *VIEW(int16_t, chunk + 0x12u);
            if (m0_x - *VIEW(int32_t, 0x8C1A81CCu) > -rad) {
                b2_gte_load_rt(frustum + 0x30u);
                b2_gte_set_v(B2_GTE_V0_ADDR, *VIEW(int16_t, chunk + 0x0Cu),
                             *VIEW(int16_t, chunk + 0x0Eu), *VIEW(int16_t, chunk + 0x10u));
                CALL(B2_GTE_MVMVA_V0);
                int32_t m1_x = *VIEW(int32_t, B2_GTE_MAC_ADDR + 0u);
                int32_t m1_y = *VIEW(int32_t, B2_GTE_MAC_ADDR + 4u);
                int32_t m1_z = *VIEW(int32_t, B2_GTE_MAC_ADDR + 8u);
                *EDIT(int32_t, 0x8C1A81A4u) = m1_x;
                *EDIT(int32_t, 0x8C1A81A8u) = m1_y;
                *EDIT(int32_t, 0x8C1A81ACu) = m1_z;

                rad = *VIEW(int16_t, chunk + 0x12u);
                if (*VIEW(int32_t, 0x8C1A8198u) - *VIEW(int32_t, 0x8C1A81D0u) > -rad &&
                    *VIEW(int32_t, 0x8C1A819Cu) - *VIEW(int32_t, 0x8C1A81D4u) > -rad &&
                    m1_x - *VIEW(int32_t, 0x8C1A81D8u) > -rad &&
                    m1_y - *VIEW(int32_t, 0x8C1A81DCu) > -rad) {
                    int16_t flags = *VIEW(int16_t, chunk + 0u);
                    uint32_t fn = 0u;
                    if ((flags & 2) != 0) {
                        int32_t far_cut = (int32_t)((uint32_t)(uint16_t)(*VIEW(int16_t, terrain + 0x4Eu)) >> 4) - rad;
                        if (*VIEW(int32_t, 0x8C1A8194u) - *VIEW(int32_t, 0x8C1A81CCu) > far_cut) {
                            fn = 0x8C06F1A0u;
                        }
                    } else if ((flags & 4) != 0) {
                        fn = 0x8C06F5E0u;
                    } else if ((flags & 1) != 0) {
                        fn = 0x8C06F9C0u;
                    } else {
                        fn = FN_DRAW_TERRAIN_DEFAULT;
                    }
                    if (fn != 0u) {
                        c->r[4] = *VIEW(uint32_t, frustum + 0x68u);
                        c->r[5] = chunk;
                        c->r[6] = primpool;
                        c->r[7] = ot;
                        CALL(fn);
                    }
                }
            }
        }
        chunk += 24u;
        if (chunk < chunk_end) SPEND(225);
    }
}
PORT(8c06fcc0) { draw_terrain_chunks(c, c->r[4], c->r[5], c->r[6], c->r[7]); }

/* 0x8C070040: DRAW_BSPFrustumCull(bsp_tree, frustum, out_leaves) */
static void draw_bsp_frustum_cull(kr_ctx *c, uint32_t bsp_tree, uint32_t frustum,
                                  uint32_t out_leaves) {
    ENTER(0x8C070040u);
    FRAME(80);

    uint32_t vis_mask = draw_shld(4u, *VIEW(int32_t, frustum + 0x7Cu));
    uint32_t root = *VIEW(uint32_t, bsp_tree + 0u);
    *EDIT(uint32_t, out_leaves + 0u) = 0u;

    for (uint32_t off = 0u; off < 0x40u; off += 4u) {
        *EDIT(uint32_t, 0x8C1A8164u + off) = *VIEW(uint32_t, frustum + 0x10u + off);
    }

    b2_gte_load_rt(0x8C1A8164u);
    b2_gte_set_v(B2_GTE_V0_ADDR, *VIEW(int16_t, frustum + 0u),
                 *VIEW(int16_t, frustum + 2u), *VIEW(int16_t, frustum + 4u));
    CALL(B2_GTE_MVMVA_V0);
    *EDIT(int32_t, ADDR_BSP_SCRATCH_BASE + 0x20u) = *VIEW(int32_t, B2_GTE_MAC_ADDR + 0u);
    *EDIT(int32_t, ADDR_BSP_SCRATCH_BASE + 0x24u) = *VIEW(int32_t, B2_GTE_MAC_ADDR + 4u);
    *EDIT(int32_t, ADDR_BSP_SCRATCH_BASE + 0x28u) = *VIEW(int32_t, B2_GTE_MAC_ADDR + 8u);

    b2_gte_load_rt(0x8C1A8184u);
    b2_gte_set_v(B2_GTE_V0_ADDR, *VIEW(int16_t, frustum + 0u),
                 *VIEW(int16_t, frustum + 2u), *VIEW(int16_t, frustum + 4u));
    CALL(B2_GTE_MVMVA_V0);
    *EDIT(int32_t, ADDR_BSP_SCRATCH_BASE + 0x2Cu) = *VIEW(int32_t, B2_GTE_MAC_ADDR + 0u);
    *EDIT(int32_t, ADDR_BSP_SCRATCH_BASE + 0x30u) = *VIEW(int32_t, B2_GTE_MAC_ADDR + 4u);
    *EDIT(int32_t, ADDR_BSP_SCRATCH_BASE + 0x34u) = *VIEW(int32_t, B2_GTE_MAC_ADDR + 8u);

    *EDIT(uint32_t, ADDR_BSP_SCRATCH_BASE + 0x78u) = ADDR_BSP_SCRATCH_BASE + 0x78u;
    *EDIT(uint32_t, ADDR_BSP_SCRATCH_BASE + 0x7Cu) = root;
    uint32_t sp_ptr = ADDR_BSP_SCRATCH_BASE + 0x7Cu;
    if (root == sp_ptr) return;

    for (;;) {
        uint32_t node = *VIEW(uint32_t, sp_ptr);
        sp_ptr -= 4u;
        uint8_t flags = *VIEW(uint8_t, node + 0x0Cu);
        if (((uint32_t)flags & vis_mask) == 0u) {
            int16_t mx = (int16_t)((*VIEW(int16_t, node + 0x00u) + *VIEW(int16_t, node + 0x06u)) >> 1);
            int16_t my = (int16_t)((*VIEW(int16_t, node + 0x02u) + *VIEW(int16_t, node + 0x08u)) >> 1);
            int16_t mz = (int16_t)((*VIEW(int16_t, node + 0x04u) + *VIEW(int16_t, node + 0x0Au)) >> 1);

            b2_gte_load_rt(ADDR_BSP_SCRATCH_BASE + 0x38u);
            b2_gte_set_v(B2_GTE_V0_ADDR, mx, my, mz);
            CALL(B2_GTE_MVMVA_V0);
            int32_t m0_x = *VIEW(int32_t, B2_GTE_MAC_ADDR + 0u);
            int32_t m0_y = *VIEW(int32_t, B2_GTE_MAC_ADDR + 4u);
            int32_t m0_z = *VIEW(int32_t, B2_GTE_MAC_ADDR + 8u);
            *EDIT(int32_t, ADDR_BSP_SCRATCH_BASE + 0x00u) = m0_x;
            *EDIT(int32_t, ADDR_BSP_SCRATCH_BASE + 0x04u) = m0_y;
            *EDIT(int32_t, ADDR_BSP_SCRATCH_BASE + 0x08u) = m0_z;

            int32_t dx = m0_x - *VIEW(int32_t, ADDR_BSP_SCRATCH_BASE + 0x20u);
            *EDIT(int32_t, ADDR_BSP_SCRATCH_BASE + 0x00u) = dx;
            int32_t rad = (int32_t)(uint16_t)(*VIEW(int16_t, node + 0x0Eu));
            if (dx > -rad &&
                dx < *VIEW(int32_t, frustum + 0x74u) + rad &&
                m0_y - *VIEW(int32_t, ADDR_BSP_SCRATCH_BASE + 0x24u) > -rad &&
                m0_z - *VIEW(int32_t, ADDR_BSP_SCRATCH_BASE + 0x28u) > -rad) {
                b2_gte_load_rt(ADDR_BSP_SCRATCH_BASE + 0x58u);
                b2_gte_set_v(B2_GTE_V0_ADDR, mx, my, mz);
                CALL(B2_GTE_MVMVA_V0);
                int32_t m1_x = *VIEW(int32_t, B2_GTE_MAC_ADDR + 0u);
                int32_t m1_y = *VIEW(int32_t, B2_GTE_MAC_ADDR + 4u);
                int32_t m1_z = *VIEW(int32_t, B2_GTE_MAC_ADDR + 8u);
                *EDIT(int32_t, ADDR_BSP_SCRATCH_BASE + 0x10u) = m1_x;
                *EDIT(int32_t, ADDR_BSP_SCRATCH_BASE + 0x14u) = m1_y;
                *EDIT(int32_t, ADDR_BSP_SCRATCH_BASE + 0x18u) = m1_z;

                if (m1_x - *VIEW(int32_t, ADDR_BSP_SCRATCH_BASE + 0x2Cu) > -rad &&
                    m1_y - *VIEW(int32_t, ADDR_BSP_SCRATCH_BASE + 0x30u) > -rad) {
                    if ((*VIEW(uint8_t, node + 0x0Cu) & 2u) != 0u) {
                        int32_t cnt = *VIEW(int32_t, out_leaves + 0u);
                        if (cnt <= 1023) {
                            *EDIT(uint32_t, out_leaves + 4u + (uint32_t)(cnt << 2)) = node;
                            *EDIT(int32_t, out_leaves + 0u) = cnt + 1;
                        }
                    } else {
                        *EDIT(uint32_t, sp_ptr + 4u) = *VIEW(uint32_t, node + 0x14u);
                        *EDIT(uint32_t, sp_ptr + 8u) = *VIEW(uint32_t, node + 0x10u);
                        sp_ptr += 8u;
                    }
                }
            }
        }
        if (*VIEW(uint32_t, sp_ptr) == sp_ptr) break;
        SPEND(209);
    }
}
PORT(8c070040) { draw_bsp_frustum_cull(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0703E0: DRAW_SphereInFrustum(sphere, frustum) -> 0|1 */
static uint32_t draw_sphere_in_frustum(kr_ctx *c, uint32_t sphere, uint32_t frustum) {
    ENTER(0x8C0703E0u);
    FRAME(76);

    int16_t sx = *VIEW(int16_t, sphere + 0u);
    int16_t sy = *VIEW(int16_t, sphere + 2u);
    int16_t sz = *VIEW(int16_t, sphere + 4u);
    b2_gte_load_rt(frustum + 0x10u);
    b2_gte_set_v(B2_GTE_V0_ADDR, sx, sy, sz);
    CALL(B2_GTE_MVMVA_V0);

    int32_t dx = *VIEW(int32_t, B2_GTE_MAC_ADDR + 0u) - *VIEW(int32_t, frustum + 0x50u);
    int32_t m0_y = *VIEW(int32_t, B2_GTE_MAC_ADDR + 4u);
    int32_t m0_z = *VIEW(int32_t, B2_GTE_MAC_ADDR + 8u);
    int32_t rad = (int32_t)(uint16_t)(*VIEW(int16_t, sphere + 6u));

    if (dx <= -rad ||
        dx >= *VIEW(int32_t, frustum + 0x74u) + rad ||
        m0_y - *VIEW(int32_t, frustum + 0x54u) <= -rad ||
        m0_z - *VIEW(int32_t, frustum + 0x58u) <= -rad) {
        return 0u;
    }

    b2_gte_load_rt(frustum + 0x30u);
    b2_gte_set_v(B2_GTE_V0_ADDR, *VIEW(int16_t, sphere + 0u),
                 *VIEW(int16_t, sphere + 2u), *VIEW(int16_t, sphere + 4u));
    CALL(B2_GTE_MVMVA_V0);

    rad = (int32_t)(uint16_t)(*VIEW(int16_t, sphere + 6u));
    if (*VIEW(int32_t, B2_GTE_MAC_ADDR + 0u) - *VIEW(int32_t, frustum + 0x5Cu) <= -rad ||
        *VIEW(int32_t, B2_GTE_MAC_ADDR + 4u) - *VIEW(int32_t, frustum + 0x60u) <= -rad) {
        return 0u;
    }
    return 1u;
}
PORT(8c0703e0) { c->r[0] = draw_sphere_in_frustum(c, c->r[4], c->r[5]); }

/* 0x8C070580: DRAW_BSPLeafCollectObjects(leaf) */
static void draw_bsp_leaf_collect_objects(kr_ctx *c, uint32_t leaf) {
    ENTER(0x8C070580u);
    FRAME(44);

    uint32_t inst_p = *VIEW(uint32_t, leaf + 0x08u);
    uint32_t inst_end = inst_p + (uint32_t)((int32_t)(*VIEW(int16_t, leaf + 0x0Cu)) << 2);
    while (inst_p < inst_end) {
        uint32_t inst = *VIEW(uint32_t, inst_p);
        uint32_t flags = *VIEW(uint32_t, inst + 0x18u);
        if ((flags & 24u) == 0u) {
            uint32_t frustum = *VIEW(uint32_t, ADDR_BSP_FRUSTUM_PTR);
            uint32_t mask = draw_shld(0x8000u, *VIEW(int32_t, frustum + 0x7Cu));
            if ((flags & mask) == 0u) {
                uint32_t obj = *VIEW(uint32_t, inst + 0u);
                if (obj != 0u) {
                    uint32_t model_list = *VIEW(uint32_t, obj + 0x10u);
                    uint32_t model = *VIEW(uint32_t, model_list + 0u);
                    int16_t rad = *VIEW(int16_t, model + 0x26u);
                    int16_t px = *VIEW(int16_t, inst + 0x10u);
                    int16_t py = *VIEW(int16_t, inst + 0x12u);
                    int16_t pz = *VIEW(int16_t, inst + 0x14u);
                    uint32_t vis = 0u;
                    ON_STACK(8) {
                        uint32_t sp = c->r[15];
                        *EDIT(int16_t, sp + 0u) = px;
                        *EDIT(int16_t, sp + 2u) = py;
                        *EDIT(int16_t, sp + 4u) = pz;
                        *EDIT(int16_t, sp + 6u) = rad;
                        c->r[4] = sp;
                        c->r[5] = frustum;
                        CALL(0x8C0703E0u);
                        vis = c->r[0];
                    }
                    if (vis != 0u) {
                        c->r[4] = *VIEW(uint32_t, inst_p);
                        c->r[5] = *VIEW(uint32_t, ADDR_BSP_FRUSTUM_PTR);
                        CALL(FN_DRAW_INSTANCE_ADD);
                    }
                }
            }
        }
        inst_p += 4u;
        if (inst_p < inst_end) SPEND(48);
    }

    uint32_t light_p = *VIEW(uint32_t, leaf + 0x10u);
    uint32_t light_end = light_p + (uint32_t)((int32_t)(*VIEW(int16_t, leaf + 0x14u)) << 2);
    while (light_p < light_end) {
        uint32_t light = *VIEW(uint32_t, light_p);
        uint8_t lflags = *VIEW(uint8_t, light + 0x0Bu);
        if ((lflags & 16u) == 0u) {
            uint32_t off = 0u;
            if ((lflags & 64u) != 0u) off = 660u;
            else if ((lflags & 128u) != 0u) off = 976u;
            if (off != 0u) {
                c->r[4] = *VIEW(uint32_t, ADDR_BSP_LIGHT_CTX) + off;
                c->r[5] = light;
                CALL(FN_LIGHT_ADD_ACTIVE);
                uint32_t light2 = *VIEW(uint32_t, light_p);
                *EDIT(uint8_t, light2 + 0x0Bu) = *VIEW(uint8_t, light2 + 0x0Bu) | 16u;
            }
        }
        light_p += 4u;
        if (light_p < light_end) SPEND(31);
    }
}
PORT(8c070580) { draw_bsp_leaf_collect_objects(c, c->r[4]); }

/* 0x8C0706A0: DRAW_BSPTraverseObjects(root, frustum) */
static void draw_bsp_traverse_objects(kr_ctx *c, uint32_t root, uint32_t frustum) {
    ENTER(0x8C0706A0u);
    FRAME(1104);

    uint32_t stack[256];
    int sp = 1;
    stack[0] = 0u;
    stack[1] = root;

    while (sp > 0) {
        uint32_t node = stack[sp--];
        b2_gte_load_rt(frustum + 0x10u);
        b2_gte_set_v(B2_GTE_V0_ADDR, *VIEW(int16_t, node + 0u),
                     *VIEW(int16_t, node + 2u), *VIEW(int16_t, node + 4u));
        CALL(B2_GTE_MVMVA_V0);
        int32_t m0_x = *VIEW(int32_t, B2_GTE_MAC_ADDR + 0u);
        int32_t m0_y = *VIEW(int32_t, B2_GTE_MAC_ADDR + 4u);
        int32_t m0_z = *VIEW(int32_t, B2_GTE_MAC_ADDR + 8u);
        *EDIT(int32_t, 0x8C1A812Cu) = m0_x;
        *EDIT(int32_t, 0x8C1A8130u) = m0_y;
        *EDIT(int32_t, 0x8C1A8134u) = m0_z;
        int32_t dx = m0_x - *VIEW(int32_t, frustum + 0x50u);
        *EDIT(int32_t, 0x8C1A812Cu) = dx;

        int32_t rad = (int32_t)(uint16_t)(*VIEW(int16_t, node + 6u));
        if (dx > -rad &&
            dx < *VIEW(int32_t, frustum + 0x74u) + rad &&
            m0_y - *VIEW(int32_t, frustum + 0x54u) > -rad &&
            m0_z - *VIEW(int32_t, frustum + 0x58u) > -rad) {
            b2_gte_load_rt(frustum + 0x30u);
            b2_gte_set_v(B2_GTE_V0_ADDR, *VIEW(int16_t, node + 0u),
                         *VIEW(int16_t, node + 2u), *VIEW(int16_t, node + 4u));
            CALL(B2_GTE_MVMVA_V0);
            int32_t m1_x = *VIEW(int32_t, B2_GTE_MAC_ADDR + 0u);
            int32_t m1_y = *VIEW(int32_t, B2_GTE_MAC_ADDR + 4u);
            int32_t m1_z = *VIEW(int32_t, B2_GTE_MAC_ADDR + 8u);
            *EDIT(int32_t, 0x8C1A8138u) = m1_x;
            *EDIT(int32_t, 0x8C1A813Cu) = m1_y;
            *EDIT(int32_t, 0x8C1A8140u) = m1_z;

            rad = (int32_t)(uint16_t)(*VIEW(int16_t, node + 6u));
            if (m1_x - *VIEW(int32_t, frustum + 0x5Cu) > -rad &&
                m1_y - *VIEW(int32_t, frustum + 0x60u) > -rad) {
                if ((*VIEW(int16_t, node + 0x0Eu) & 1) != 0) {
                    stack[++sp] = *VIEW(uint32_t, node + 0x18u);
                    stack[++sp] = *VIEW(uint32_t, node + 0x14u);
                } else {
                    c->r[4] = node;
                    CALL(0x8C070580u);
                }
            }
        }
        if (sp > 0) SPEND(237);
    }
}
PORT(8c0706a0) { draw_bsp_traverse_objects(c, c->r[4], c->r[5]); }

/* 0x8C070900: DRAW_CollectVisibleObjects(level, frustum, light_ctx) */
static void draw_collect_visible_objects(kr_ctx *c, uint32_t level, uint32_t frustum,
                                         uint32_t light_ctx) {
    ENTER(0x8C070900u);
    FRAME(8);

    uint32_t root = *VIEW(uint32_t, level + 0x4Cu);
    if (root != 0u) {
        *EDIT(uint32_t, ADDR_BSP_LIGHT_CTX) = light_ctx;
        *EDIT(uint32_t, ADDR_BSP_FRUSTUM_PTR) = frustum;
        c->r[4] = root;
        c->r[5] = frustum;
        CALL(0x8C0706A0u);
    }
}
PORT(8c070900) { draw_collect_visible_objects(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0711E0: DRAW_AnimatedModel(model, xform_verts, primpool, ot) -> next_prim */
static uint32_t draw_animated_model(kr_ctx *c, uint32_t model, uint32_t xform_verts,
                                    uint32_t primpool, uint32_t ot) {
    ENTER(0x8C0711E0u);
    FRAME(132);

    uint32_t m_verts = *VIEW(uint32_t, model + 0x08u);
    uint32_t m_colors = *VIEW(uint32_t, model + 0x0Cu);
    uint32_t face = *VIEW(uint32_t, model + 0x14u);
    uint32_t face_end = face + (uint32_t)((int32_t)(*VIEW(int16_t, model + 0x04u)) * 12);

    int32_t env_u0 = *VIEW(int32_t, 0x8C1A8170u);
    int32_t env_v0 = *VIEW(int32_t, 0x8C1A8174u);
    int32_t env_su = *VIEW(int32_t, 0x8C1A8178u);
    int32_t env_sv = *VIEW(int32_t, 0x8C1A817Cu);
    int16_t env_clut = *VIEW(int16_t, 0x8C1A8182u);
    int16_t env_tpage = *VIEW(int16_t, 0x8C1A8186u);
    int32_t clut_bias = *VIEW(int32_t, 0x8C1A8188u);

    uint32_t prim = *VIEW(uint32_t, primpool + 0x04u);
    while (face < face_end) {
        uint32_t i0 = (uint32_t)(uint16_t)(*VIEW(int16_t, face + 0u));
        uint32_t i1 = (uint32_t)(uint16_t)(*VIEW(int16_t, face + 2u));
        uint32_t i2 = (uint32_t)(uint16_t)(*VIEW(int16_t, face + 4u));
        uint32_t xv0 = xform_verts + (i0 << 4);
        uint32_t xv1 = xform_verts + (i1 << 4);
        uint32_t xv2 = xform_verts + (i2 << 4);

        uint32_t flags_or = (*VIEW(uint32_t, xv0 + 8u) | *VIEW(uint32_t, xv1 + 8u) |
                             *VIEW(uint32_t, xv2 + 8u)) & 0xFFFFEFFFu;
        if (flags_or == 0u) {
            uint32_t sxy0 = *VIEW(uint32_t, xv0 + 0u);
            uint32_t sxy1 = *VIEW(uint32_t, xv1 + 0u);
            uint32_t sxy2 = *VIEW(uint32_t, xv2 + 0u);
            *EDIT(uint32_t, B2_GTE_SXY0_ADDR) = sxy0;
            *EDIT(uint32_t, B2_GTE_SXY1_ADDR) = sxy1;
            *EDIT(uint32_t, B2_GTE_SXY2_ADDR) = sxy2;
            CALL(B2_GTE_NCLIP);

            int32_t area = *VIEW(int32_t, B2_GTE_MAC0_ADDR);
            uint32_t gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
            uint32_t flip = *VIEW(uint32_t, gt + 0u);
            int front_ok = (flip == 0u) ? (area < 0) : (area > 0);
            if (!draw_tri_offscreen(sxy0, sxy1, sxy2) && front_ok) {
                uint8_t fflags = *VIEW(uint8_t, face + 7u);
                int32_t z0 = *VIEW(int32_t, xv0 + 4u);
                int32_t z1 = *VIEW(int32_t, xv1 + 4u);
                int32_t z2 = *VIEW(int32_t, xv2 + 4u);
                int32_t z_val;
                if ((fflags & 4u) != 0u) {
                    z_val = draw_div3(z0 + z1 + z2);
                } else {
                    int32_t zm = (z0 > z1) ? z0 : z1;
                    z_val = (z2 >= zm) ? z2 : zm;
                }
                int32_t otz = draw_shad(z_val, -*VIEW(int32_t, gt + 0x2Cu));

                uint32_t tpage = 0u;
                if ((fflags & 2u) != 0u) {
                    tpage = *VIEW(uint32_t, face + 8u);
                    uint32_t fnorm = *VIEW(uint8_t, face + 6u);
                    if (fnorm > 244u) {
                        uint32_t anim_base = *VIEW(uint32_t, gt + 0x50u);
                        int32_t frame = *VIEW(int16_t, anim_base + (fnorm << 5) - 0x1E8Eu);
                        tpage += (uint32_t)(frame << 4);
                    }
                    otz += (int32_t)(*VIEW(int8_t, tpage + 0x0Bu)) * 2;
                }

                if (otz >= 0 && otz < *VIEW(int32_t, gt + 0x28u)) {
                    if (prim > *VIEW(uint32_t, primpool + 0x08u) - 52u) return prim;
                    uint32_t ot_slot = ot + (uint32_t)(otz << 3);
                    if ((fflags & 1u) == 0u) {
                        if ((fflags & 2u) != 0u) {
                            *EDIT(uint32_t, prim + 0x00u) = 8u;
                            *EDIT(uint8_t, prim + 0x0Bu) = 0x24u;
                            *EDIT(uint32_t, prim + 0x0Cu) = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
                            *EDIT(uint32_t, prim + 0x14u) = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);
                            *EDIT(uint32_t, prim + 0x1Cu) = *VIEW(uint32_t, B2_GTE_SXY2_ADDR);
                            uint32_t rgb;
                            if ((fflags & 8u) != 0u) {
                                rgb = *VIEW(uint32_t, tpage + 0x0Cu);
                            } else {
                                draw_load_normal_v(B2_GTE_V0_ADDR, ADDR_NORMAL_TABLE, *VIEW(uint8_t, face + 6u));
                                *EDIT(uint32_t, ADDR_GTE_RGB0_ADDR) = *VIEW(uint32_t, tpage + 0x0Cu);
                                *EDIT(int32_t, ADDR_GTE_IR0_ADDR) = *VIEW(int32_t, *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR) + 0x18u);
                                CALL(FN_GTE_NCDS);
                                rgb = *VIEW(uint32_t, ADDR_GTE_RGB0_ADDR);
                            }
                            *EDIT(uint32_t, prim + 0x08u) = rgb;
                            *EDIT(uint32_t, prim + 0x10u) = *VIEW(uint32_t, tpage + 0x00u);
                            *EDIT(uint32_t, prim + 0x18u) = *VIEW(uint32_t, tpage + 0x04u);
                            *EDIT(uint32_t, prim + 0x20u) = *VIEW(uint32_t, tpage + 0x08u);
                            if ((fflags & 32u) != 0u) {
                                *EDIT(int16_t, prim + 0x12u) = (int16_t)(*VIEW(int16_t, prim + 0x12u) + clut_bias);
                            }
                            b2_dc_submit_prim(c, prim);
                            b2_ot_link(ot_slot, prim, 36u);
                            *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
                            prim += 36u;
                        } else {
                            *EDIT(uint32_t, prim + 0x00u) = 5u;
                            *EDIT(uint8_t, prim + 0x0Bu) = 0x20u;
                            *EDIT(uint32_t, prim + 0x0Cu) = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
                            *EDIT(uint32_t, prim + 0x10u) = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);
                            *EDIT(uint32_t, prim + 0x14u) = *VIEW(uint32_t, B2_GTE_SXY2_ADDR);
                            uint32_t rgb;
                            if ((fflags & 8u) != 0u) {
                                rgb = *VIEW(uint32_t, face + 0x08u);
                            } else {
                                draw_load_normal_v(B2_GTE_V0_ADDR, ADDR_NORMAL_TABLE, *VIEW(uint8_t, face + 6u));
                                *EDIT(uint32_t, ADDR_GTE_RGB0_ADDR) = *VIEW(uint32_t, face + 0x08u);
                                *EDIT(int32_t, ADDR_GTE_IR0_ADDR) = *VIEW(int32_t, *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR) + 0x18u);
                                CALL(FN_GTE_NCDS);
                                rgb = *VIEW(uint32_t, ADDR_GTE_RGB0_ADDR);
                            }
                            *EDIT(uint32_t, prim + 0x08u) = rgb;
                            b2_dc_submit_prim(c, prim);
                            b2_ot_link(ot_slot, prim, 24u);
                            *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
                            prim += 24u;
                        }
                    } else if ((fflags & 2u) != 0u) {
                        *EDIT(uint32_t, prim + 0x00u) = 10u;
                        *EDIT(uint8_t, prim + 0x0Bu) = 0x34u;
                        *EDIT(uint32_t, prim + 0x0Cu) = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
                        *EDIT(uint32_t, prim + 0x18u) = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);
                        *EDIT(uint32_t, prim + 0x24u) = *VIEW(uint32_t, B2_GTE_SXY2_ADDR);
                        gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
                        if (*VIEW(uint32_t, gt + 0x14u) != 0u) {
                            *EDIT(uint32_t, ADDR_GTE_RGB0_ADDR) = *VIEW(uint32_t, m_colors + (i0 << 2));
                            *EDIT(int32_t, ADDR_GTE_IR0_ADDR) = *VIEW(int32_t, gt + 0x18u);
                            CALL(FN_GTE_DPCS);
                            *EDIT(uint32_t, prim + 0x08u) = *VIEW(uint32_t, ADDR_GTE_RGB0_ADDR);

                            *EDIT(uint32_t, ADDR_GTE_RGB0_ADDR) = *VIEW(uint32_t, m_colors + (i1 << 2));
                            *EDIT(int32_t, ADDR_GTE_IR0_ADDR) = *VIEW(int32_t, *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR) + 0x18u);
                            CALL(FN_GTE_DPCS);
                            *EDIT(uint32_t, prim + 0x14u) = *VIEW(uint32_t, ADDR_GTE_RGB0_ADDR);

                            *EDIT(uint32_t, ADDR_GTE_RGB0_ADDR) = *VIEW(uint32_t, m_colors + (i2 << 2));
                            *EDIT(int32_t, ADDR_GTE_IR0_ADDR) = *VIEW(int32_t, *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR) + 0x18u);
                            CALL(FN_GTE_DPCS);
                            *EDIT(uint32_t, prim + 0x20u) = *VIEW(uint32_t, ADDR_GTE_RGB0_ADDR);
                            *EDIT(uint8_t, prim + 0x0Bu) = (uint8_t)(*VIEW(uint32_t, tpage + 0x0Cu) >> 24);
                        } else if ((fflags & 8u) != 0u) {
                            uint32_t rgb = *VIEW(uint32_t, tpage + 0x0Cu);
                            *EDIT(uint32_t, prim + 0x08u) = rgb;
                            *EDIT(uint32_t, prim + 0x14u) = rgb;
                            *EDIT(uint32_t, prim + 0x20u) = rgb;
                        } else {
                            draw_load_normal_v(B2_GTE_V0_ADDR, ADDR_NORMAL_TABLE,
                                               (uint32_t)(uint16_t)(*VIEW(int16_t, m_verts + (i0 << 3) + 6u)));
                            draw_load_normal_v(B2_GTE_V1_ADDR, ADDR_NORMAL_TABLE,
                                               (uint32_t)(uint16_t)(*VIEW(int16_t, m_verts + (i1 << 3) + 6u)));
                            draw_load_normal_v(B2_GTE_V2_ADDR, ADDR_NORMAL_TABLE,
                                               (uint32_t)(uint16_t)(*VIEW(int16_t, m_verts + (i2 << 3) + 6u)));
                            *EDIT(uint32_t, ADDR_GTE_RGB0_ADDR) = *VIEW(uint32_t, tpage + 0x0Cu);
                            *EDIT(int32_t, ADDR_GTE_IR0_ADDR) = *VIEW(int32_t, gt + 0x18u);
                            CALL(FN_GTE_NCDT);
                            *EDIT(uint32_t, prim + 0x08u) = *VIEW(uint32_t, ADDR_GTE_RGB0_ADDR);
                            *EDIT(uint32_t, prim + 0x14u) = *VIEW(uint32_t, ADDR_GTE_RGB1_ADDR);
                            *EDIT(uint32_t, prim + 0x20u) = *VIEW(uint32_t, ADDR_GTE_RGB2_ADDR);
                        }

                        if ((fflags & 16u) == 0u) {
                            *EDIT(uint32_t, prim + 0x10u) = *VIEW(uint32_t, tpage + 0x00u);
                            *EDIT(uint32_t, prim + 0x1Cu) = *VIEW(uint32_t, tpage + 0x04u);
                            *EDIT(uint32_t, prim + 0x28u) = *VIEW(uint32_t, tpage + 0x08u);
                            if ((fflags & 32u) != 0u) {
                                *EDIT(int16_t, prim + 0x12u) = (int16_t)(*VIEW(int16_t, prim + 0x12u) + clut_bias);
                            }
                            b2_dc_submit_prim(c, prim);
                            b2_ot_link(ot_slot, prim, 44u);
                            *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
                            prim += 44u;
                        } else {
                            uint32_t base_prim = prim;
                            if ((fflags & 32u) != 0u) {
                                *EDIT(uint32_t, prim + 0x10u) = *VIEW(uint32_t, tpage + 0x00u);
                                *EDIT(uint32_t, prim + 0x1Cu) = *VIEW(uint32_t, tpage + 0x04u);
                                *EDIT(uint32_t, prim + 0x28u) = *VIEW(uint32_t, tpage + 0x08u);
                                *EDIT(uint32_t, prim + 0x38u) = *VIEW(uint32_t, base_prim + 0x0Cu);
                                *EDIT(uint32_t, prim + 0x44u) = *VIEW(uint32_t, base_prim + 0x18u);
                                *EDIT(uint32_t, prim + 0x50u) = *VIEW(uint32_t, base_prim + 0x24u);
                                *EDIT(uint32_t, prim + 0x34u) = *VIEW(uint32_t, base_prim + 0x08u);
                                *EDIT(uint32_t, prim + 0x40u) = *VIEW(uint32_t, base_prim + 0x14u);
                                *EDIT(uint32_t, prim + 0x4Cu) = *VIEW(uint32_t, base_prim + 0x20u);
                                *EDIT(uint32_t, base_prim + 0x2Cu) = 10u;
                                *EDIT(uint8_t, base_prim + 0x37u) = 0x34u;
                                prim += 44u;
                            }
                            uint32_t env_norms = *VIEW(uint32_t, ADDR_ENVMAP_NORM_PTR);
                            *EDIT(uint8_t, prim + 0x10u) = (uint8_t)(((*VIEW(int32_t, env_norms + i0 * 12u + 0u) * env_su) >> 13) + env_u0);
                            *EDIT(uint8_t, prim + 0x11u) = (uint8_t)(((*VIEW(int32_t, env_norms + i0 * 12u + 4u) * env_sv) >> 13) + env_v0);
                            *EDIT(uint8_t, prim + 0x1Cu) = (uint8_t)(((*VIEW(int32_t, env_norms + i1 * 12u + 0u) * env_su) >> 13) + env_u0);
                            *EDIT(uint8_t, prim + 0x1Du) = (uint8_t)(((*VIEW(int32_t, env_norms + i1 * 12u + 4u) * env_sv) >> 13) + env_v0);
                            *EDIT(uint8_t, prim + 0x28u) = (uint8_t)(((*VIEW(int32_t, env_norms + i2 * 12u + 0u) * env_su) >> 13) + env_u0);
                            *EDIT(uint8_t, prim + 0x29u) = (uint8_t)(((*VIEW(int32_t, env_norms + i2 * 12u + 4u) * env_sv) >> 13) + env_v0);
                            *EDIT(int16_t, prim + 0x12u) = env_clut;
                            *EDIT(int16_t, prim + 0x1Eu) = env_tpage;
                            uint32_t abr = (fflags >> 6) & 3u;
                            if (abr != 0u) {
                                *EDIT(int16_t, prim + 0x1Eu) = (int16_t)((int32_t)((abr << 5) - 32u) | (int32_t)env_tpage);
                                *EDIT(uint8_t, prim + 0x0Bu) = *VIEW(uint8_t, prim + 0x0Bu) | 2u;
                            }
                            if ((fflags & 32u) != 0u) {
                                b2_dc_submit_prim(c, base_prim);
                                b2_ot_link(ot_slot, base_prim, 44u);
                                *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
                            }
                            b2_dc_submit_prim(c, prim);
                            b2_ot_link(ot_slot, prim, 44u);
                            *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
                            prim += 44u;
                        }
                    } else {
                        *EDIT(uint32_t, prim + 0x00u) = 7u;
                        *EDIT(uint8_t, prim + 0x0Bu) = 0x30u;
                        *EDIT(uint32_t, prim + 0x0Cu) = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
                        *EDIT(uint32_t, prim + 0x14u) = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);
                        *EDIT(uint32_t, prim + 0x1Cu) = *VIEW(uint32_t, B2_GTE_SXY2_ADDR);
                        if ((fflags & 8u) != 0u) {
                            uint32_t rgb = *VIEW(uint32_t, face + 0x08u);
                            *EDIT(uint32_t, prim + 0x08u) = rgb;
                            *EDIT(uint32_t, prim + 0x10u) = rgb;
                            *EDIT(uint32_t, prim + 0x18u) = rgb;
                        } else {
                            draw_load_normal_v(B2_GTE_V0_ADDR, ADDR_NORMAL_TABLE,
                                               (uint32_t)(uint16_t)(*VIEW(int16_t, m_verts + (i0 << 3) + 6u)));
                            draw_load_normal_v(B2_GTE_V1_ADDR, ADDR_NORMAL_TABLE,
                                               (uint32_t)(uint16_t)(*VIEW(int16_t, m_verts + (i1 << 3) + 6u)));
                            draw_load_normal_v(B2_GTE_V2_ADDR, ADDR_NORMAL_TABLE,
                                               (uint32_t)(uint16_t)(*VIEW(int16_t, m_verts + (i2 << 3) + 6u)));
                            *EDIT(uint32_t, ADDR_GTE_RGB0_ADDR) = *VIEW(uint32_t, face + 0x08u);
                            *EDIT(int32_t, ADDR_GTE_IR0_ADDR) = *VIEW(int32_t, *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR) + 0x18u);
                            CALL(FN_GTE_NCDT);
                            *EDIT(uint32_t, prim + 0x08u) = *VIEW(uint32_t, ADDR_GTE_RGB0_ADDR);
                            *EDIT(uint32_t, prim + 0x10u) = *VIEW(uint32_t, ADDR_GTE_RGB1_ADDR);
                            *EDIT(uint32_t, prim + 0x18u) = *VIEW(uint32_t, ADDR_GTE_RGB2_ADDR);
                        }
                        b2_dc_submit_prim(c, prim);
                        b2_ot_link(ot_slot, prim, 32u);
                        *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
                        prim += 32u;
                    }
                }
            }
        }
        face += 12u;
        if (face < face_end) SPEND(1395);
    }
    return prim;
}
PORT(8c0711e0) { c->r[0] = draw_animated_model(c, c->r[4], c->r[5], c->r[6], c->r[7]); }

/* Helper for 0x8C071DC0 envmap normal blend + GTE rotate + UV projection */
static void draw_1dc0_envmap_uvs(kr_ctx *c, uint32_t m_verts, uint32_t i0, uint32_t i1, uint32_t i2,
                                 uint32_t fnorm_idx, int32_t w_vert, int32_t w_face,
                                 int32_t scale, int32_t du, int32_t dv, int32_t cu, int32_t cv,
                                 uint8_t out_uv[6]) {
    uint32_t v_idx[3] = {
        (uint32_t)(uint16_t)(*VIEW(int16_t, m_verts + (i0 << 3) + 6u)),
        (uint32_t)(uint16_t)(*VIEW(int16_t, m_verts + (i1 << 3) + 6u)),
        (uint32_t)(uint16_t)(*VIEW(int16_t, m_verts + (i2 << 3) + 6u)),
    };
    int16_t bn[3][3];
    uint32_t fn_addr = ADDR_NORMAL_TABLE + (fnorm_idx << 3);
    int32_t fnx = *VIEW(int16_t, fn_addr + 0u);
    int32_t fny = *VIEW(int16_t, fn_addr + 2u);
    int32_t fnz = *VIEW(int16_t, fn_addr + 4u);
    for (int k = 0; k < 3; k++) {
        uint32_t vn_addr = ADDR_NORMAL_TABLE + (v_idx[k] << 3);
        bn[k][0] = (int16_t)draw_div4096_trunc(w_vert * (*VIEW(int16_t, vn_addr + 0u)) + w_face * fnx);
        bn[k][1] = (int16_t)draw_div4096_trunc(w_vert * (*VIEW(int16_t, vn_addr + 2u)) + w_face * fny);
        bn[k][2] = (int16_t)draw_div4096_trunc(w_vert * (*VIEW(int16_t, vn_addr + 4u)) + w_face * fnz);
    }
    int32_t rx[3], ry[3];
    for (int k = 0; k < 3; k++) {
        b2_gte_set_v(B2_GTE_V0_ADDR, bn[k][0], bn[k][1], bn[k][2]);
        CALL(B2_GTE_MVMVA_V0);
        rx[k] = *VIEW(int32_t, B2_GTE_MAC_ADDR + 0u);
        ry[k] = *VIEW(int32_t, B2_GTE_MAC_ADDR + 4u);
    }
    int32_t half_u = du / 2;
    int32_t half_v = dv / 2;
    for (int k = 0; k < 3; k++) {
        int32_t sx = draw_div4096_trunc(scale * rx[k]);
        int32_t sy = draw_div4096_trunc(scale * ry[k]);
        out_uv[k * 2 + 0] = (uint8_t)(draw_div4096_trunc(sx * half_u) + cu);
        out_uv[k * 2 + 1] = (uint8_t)(draw_div4096_trunc(sy * half_v) + cv);
    }
}

/* 0x8C071DC0: DRAW_ModelFaceRange(range, primpool, model, ot) -> next_prim */
static uint32_t draw_model_face_range(kr_ctx *c, uint32_t range, uint32_t primpool,
                                      uint32_t model, uint32_t ot) {
    ENTER(0x8C071DC0u);
    FRAME(264);

    uint32_t faces_base = *VIEW(uint32_t, model + 0x14u);
    uint32_t face = faces_base + (uint32_t)((int32_t)(*VIEW(int16_t, range + 4u)) * 12);
    uint32_t face_last = faces_base + (uint32_t)((int32_t)(*VIEW(int16_t, range + 6u)) * 12);
    uint32_t m_colors = *VIEW(uint32_t, model + 0x0Cu);
    uint32_t m_verts = *VIEW(uint32_t, model + 0x08u);

    uint32_t gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
    uint32_t fade_active = *VIEW(uint8_t, gt + 0x180CBu);
    uint32_t env_info = *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x60u) + 0xF4u);
    int32_t du = (int32_t)(*VIEW(uint8_t, env_info + 4u)) - (int32_t)(*VIEW(uint8_t, env_info + 0u)) + 1;
    int32_t dv = (int32_t)(*VIEW(uint8_t, env_info + 5u)) - (int32_t)(*VIEW(uint8_t, env_info + 1u)) + 1;
    int32_t cu = (du / 2) + (int32_t)(*VIEW(uint8_t, env_info + 0u));
    int32_t cv = (dv / 2) + (int32_t)(*VIEW(uint8_t, env_info + 1u));
    int32_t env_scale = *VIEW(int16_t, env_info + 0x12u);
    int32_t w_vert = *VIEW(int16_t, env_info + 0x10u);
    int32_t w_face = 0x1000 - w_vert;

    uint32_t prim = *VIEW(uint32_t, primpool + 0x04u);
    if (face > face_last) return prim;

    for (;;) {
        uint32_t i0 = (uint32_t)(uint16_t)(*VIEW(int16_t, face + 0u));
        uint32_t i1 = (uint32_t)(uint16_t)(*VIEW(int16_t, face + 2u));
        uint32_t i2 = (uint32_t)(uint16_t)(*VIEW(int16_t, face + 4u));
        uint32_t v0 = m_verts + (i0 << 3);
        uint32_t v1 = m_verts + (i1 << 3);
        uint32_t v2 = m_verts + (i2 << 3);
        b2_gte_set_v(B2_GTE_V0_ADDR, *VIEW(int16_t, v0 + 0u), *VIEW(int16_t, v0 + 2u), *VIEW(int16_t, v0 + 4u));
        b2_gte_set_v(B2_GTE_V1_ADDR, *VIEW(int16_t, v1 + 0u), *VIEW(int16_t, v1 + 2u), *VIEW(int16_t, v1 + 4u));
        b2_gte_set_v(B2_GTE_V2_ADDR, *VIEW(int16_t, v2 + 0u), *VIEW(int16_t, v2 + 2u), *VIEW(int16_t, v2 + 4u));
        CALL(B2_GTE_RTPT);

        uint32_t tpage = *VIEW(uint32_t, face + 0x08u);
        if ((*VIEW(uint32_t, B2_GTE_FLAG_ADDR) & 0x60000u) == 0u) {
            CALL(B2_GTE_NCLIP);
            uint32_t sxy0 = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
            uint32_t sxy1 = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);
            uint32_t sxy2 = *VIEW(uint32_t, B2_GTE_SXY2_ADDR);
            int32_t area = *VIEW(int32_t, B2_GTE_MAC0_ADDR);
            gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
            uint32_t flip = *VIEW(uint32_t, gt + 0u);
            int front_ok = (flip == 0u) ? (area < 0) : (area > 0);
            if (!draw_tri_offscreen(sxy0, sxy1, sxy2) && front_ok) {
                int32_t saved_ir0 = *VIEW(int32_t, ADDR_GTE_IR0_ADDR);
                uint8_t fflags = *VIEW(uint8_t, face + 7u);
                int32_t sz1 = *VIEW(int32_t, B2_GTE_SZ1_ADDR);
                int32_t sz2 = *VIEW(int32_t, B2_GTE_SZ2_ADDR);
                int32_t sz3 = *VIEW(int32_t, B2_GTE_SZ3_ADDR);
                int32_t z_val;
                if ((fflags & 4u) != 0u) {
                    z_val = draw_div3(sz1 + sz2 + sz3);
                } else {
                    int32_t zm = (sz1 > sz2) ? sz1 : sz2;
                    z_val = (sz3 >= zm) ? sz3 : zm;
                }
                int32_t otz = draw_shad(z_val, -*VIEW(int32_t, gt + 0x2Cu));
                if ((fflags & 2u) != 0u) {
                    otz += (int32_t)(*VIEW(int8_t, tpage + 0x0Bu)) * 2;
                }
                if (otz >= 0 && otz < *VIEW(int32_t, gt + 0x28u)) {
                    uint32_t ot_slot = ot + (uint32_t)(otz << 3);
                    if ((fflags & 1u) == 0u) {
                        if ((fflags & 2u) != 0u) {
                            *EDIT(uint32_t, prim + 0x00u) = 8u;
                            *EDIT(uint8_t, prim + 0x0Bu) = 0x24u;
                            *EDIT(uint32_t, prim + 0x0Cu) = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
                            *EDIT(uint32_t, prim + 0x14u) = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);
                            *EDIT(uint32_t, prim + 0x1Cu) = *VIEW(uint32_t, B2_GTE_SXY2_ADDR);
                            uint32_t rgb;
                            if ((fflags & 8u) != 0u) {
                                rgb = *VIEW(uint32_t, tpage + 0x0Cu);
                            } else {
                                draw_load_normal_v(B2_GTE_V0_ADDR, ADDR_NORMAL_TABLE, *VIEW(uint8_t, face + 6u));
                                *EDIT(uint32_t, ADDR_GTE_RGB0_ADDR) = *VIEW(uint32_t, tpage + 0x0Cu);
                                *EDIT(int32_t, ADDR_GTE_IR0_ADDR) = saved_ir0;
                                CALL(FN_GTE_NCDS);
                                rgb = *VIEW(uint32_t, ADDR_GTE_RGB0_ADDR);
                            }
                            *EDIT(uint32_t, prim + 0x08u) = rgb;

                            if (fade_active == 0u && (fflags & 16u) != 0u) {
                                uint32_t base_prim = prim;
                                if ((fflags & 32u) != 0u) {
                                    *EDIT(uint32_t, base_prim + 0x10u) = *VIEW(uint32_t, tpage + 0x00u);
                                    *EDIT(uint32_t, base_prim + 0x18u) = *VIEW(uint32_t, tpage + 0x04u);
                                    *EDIT(uint32_t, base_prim + 0x20u) = *VIEW(uint32_t, tpage + 0x08u);
                                    *EDIT(uint32_t, prim + 0x30u) = *VIEW(uint32_t, base_prim + 0x0Cu);
                                    *EDIT(uint32_t, prim + 0x38u) = *VIEW(uint32_t, base_prim + 0x14u);
                                    *EDIT(uint32_t, prim + 0x40u) = *VIEW(uint32_t, base_prim + 0x1Cu);
                                    *EDIT(uint32_t, prim + 0x2Cu) = *VIEW(uint32_t, base_prim + 0x08u);
                                    *EDIT(uint32_t, base_prim + 0x24u) = 8u;
                                    *EDIT(uint8_t, base_prim + 0x2Fu) = 0x24u;
                                    prim += 36u;
                                }
                                uint8_t euv[6];
                                draw_1dc0_envmap_uvs(c, m_verts, i0, i1, i2, *VIEW(uint8_t, face + 6u),
                                                     w_vert, w_face, env_scale, du, dv, cu, cv, euv);
                                *EDIT(uint8_t, prim + 0x10u) = euv[0];
                                *EDIT(uint8_t, prim + 0x11u) = euv[1];
                                *EDIT(uint8_t, prim + 0x18u) = euv[2];
                                *EDIT(uint8_t, prim + 0x19u) = euv[3];
                                *EDIT(uint8_t, prim + 0x20u) = euv[4];
                                *EDIT(uint8_t, prim + 0x21u) = euv[5];
                                *EDIT(int16_t, prim + 0x12u) = *VIEW(int16_t, env_info + 2u);
                                int16_t etp = *VIEW(int16_t, env_info + 6u);
                                *EDIT(int16_t, prim + 0x1Au) = etp;
                                uint32_t abr = (fflags >> 6) & 3u;
                                if (abr != 0u) {
                                    *EDIT(int16_t, prim + 0x1Au) = (int16_t)((int32_t)((abr << 5) - 32u) | (int32_t)etp);
                                    *EDIT(uint8_t, prim + 0x0Bu) = *VIEW(uint8_t, prim + 0x0Bu) | 2u;
                                }
                                if ((fflags & 32u) != 0u) {
                                    b2_dc_submit_prim(c, base_prim);
                                    b2_ot_link(ot_slot, base_prim, 36u);
                                    *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
                                }
                                b2_dc_submit_prim(c, prim);
                                b2_ot_link(ot_slot, prim, 36u);
                                *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
                                prim += 36u;
                            } else {
                                *EDIT(uint32_t, prim + 0x10u) = *VIEW(uint32_t, tpage + 0x00u);
                                *EDIT(uint32_t, prim + 0x18u) = *VIEW(uint32_t, tpage + 0x04u);
                                *EDIT(uint32_t, prim + 0x20u) = *VIEW(uint32_t, tpage + 0x08u);
                                if (fade_active != 0u) {
                                    gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
                                    *EDIT(uint8_t, prim + 0x08u) = (uint8_t)(((uint32_t)(*VIEW(uint8_t, prim + 0x08u)) * *VIEW(uint8_t, gt + 0x180C8u)) >> 8);
                                    *EDIT(uint8_t, prim + 0x09u) = (uint8_t)(((uint32_t)(*VIEW(uint8_t, prim + 0x09u)) * *VIEW(uint8_t, gt + 0x180C9u)) >> 8);
                                    *EDIT(uint8_t, prim + 0x0Au) = (uint8_t)(((uint32_t)(*VIEW(uint8_t, prim + 0x0Au)) * *VIEW(uint8_t, gt + 0x180CAu)) >> 8);
                                    *EDIT(int16_t, prim + 0x1Au) = (int16_t)((*VIEW(int16_t, prim + 0x1Au) & -97) | 32);
                                    *EDIT(uint8_t, prim + 0x0Bu) = *VIEW(uint8_t, prim + 0x0Bu) | 2u;
                                }
                                b2_dc_submit_prim(c, prim);
                                b2_ot_link(ot_slot, prim, 36u);
                                *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
                                prim += 36u;
                            }
                        } else {
                            *EDIT(uint32_t, prim + 0x00u) = 5u;
                            *EDIT(uint8_t, prim + 0x0Bu) = 0x20u;
                            *EDIT(uint32_t, prim + 0x0Cu) = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
                            *EDIT(uint32_t, prim + 0x10u) = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);
                            *EDIT(uint32_t, prim + 0x14u) = *VIEW(uint32_t, B2_GTE_SXY2_ADDR);
                            draw_load_normal_v(B2_GTE_V0_ADDR, ADDR_NORMAL_TABLE, *VIEW(uint8_t, face + 6u));
                            *EDIT(uint32_t, ADDR_GTE_RGB0_ADDR) = tpage;
                            *EDIT(int32_t, ADDR_GTE_IR0_ADDR) = saved_ir0;
                            CALL(FN_GTE_NCDS);
                            *EDIT(uint32_t, prim + 0x08u) = *VIEW(uint32_t, ADDR_GTE_RGB0_ADDR);
                            if (fade_active != 0u) {
                                gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
                                *EDIT(uint8_t, prim + 0x08u) = (uint8_t)(((uint32_t)(*VIEW(uint8_t, prim + 0x08u)) * *VIEW(uint8_t, gt + 0x180C8u)) >> 8);
                                *EDIT(uint8_t, prim + 0x09u) = (uint8_t)(((uint32_t)(*VIEW(uint8_t, prim + 0x09u)) * *VIEW(uint8_t, gt + 0x180C9u)) >> 8);
                                *EDIT(uint8_t, prim + 0x0Au) = (uint8_t)(((uint32_t)(*VIEW(uint8_t, prim + 0x0Au)) * *VIEW(uint8_t, gt + 0x180CAu)) >> 8);
                                *EDIT(uint8_t, prim + 0x0Bu) = *VIEW(uint8_t, prim + 0x0Bu) | 2u;
                            }
                            b2_dc_submit_prim(c, prim);
                            b2_ot_link(ot_slot, prim, 24u);
                            *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
                            prim += 24u;
                        }
                    } else if ((fflags & 2u) == 0u) {
                        *EDIT(uint32_t, prim + 0x00u) = 7u;
                        *EDIT(uint8_t, prim + 0x0Bu) = 0x30u;
                        *EDIT(uint32_t, prim + 0x0Cu) = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
                        *EDIT(uint32_t, prim + 0x14u) = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);
                        *EDIT(uint32_t, prim + 0x1Cu) = *VIEW(uint32_t, B2_GTE_SXY2_ADDR);
                        if ((fflags & 8u) != 0u) {
                            *EDIT(uint32_t, prim + 0x08u) = tpage;
                            *EDIT(uint32_t, prim + 0x10u) = tpage;
                            *EDIT(uint32_t, prim + 0x18u) = tpage;
                        } else {
                            draw_load_normal_v(B2_GTE_V0_ADDR, ADDR_NORMAL_TABLE,
                                               (uint32_t)(uint16_t)(*VIEW(int16_t, m_verts + (i0 << 3) + 6u)));
                            draw_load_normal_v(B2_GTE_V1_ADDR, ADDR_NORMAL_TABLE,
                                               (uint32_t)(uint16_t)(*VIEW(int16_t, m_verts + (i1 << 3) + 6u)));
                            draw_load_normal_v(B2_GTE_V2_ADDR, ADDR_NORMAL_TABLE,
                                               (uint32_t)(uint16_t)(*VIEW(int16_t, m_verts + (i2 << 3) + 6u)));
                            *EDIT(uint32_t, ADDR_GTE_RGB0_ADDR) = tpage;
                            *EDIT(int32_t, ADDR_GTE_IR0_ADDR) = saved_ir0;
                            CALL(FN_GTE_NCDT);
                            *EDIT(uint32_t, prim + 0x08u) = *VIEW(uint32_t, ADDR_GTE_RGB0_ADDR);
                            *EDIT(uint32_t, prim + 0x10u) = *VIEW(uint32_t, ADDR_GTE_RGB1_ADDR);
                            *EDIT(uint32_t, prim + 0x18u) = *VIEW(uint32_t, ADDR_GTE_RGB2_ADDR);
                        }
                        if (fade_active != 0u) {
                            gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
                            *EDIT(uint8_t, prim + 0x08u) = (uint8_t)(((uint32_t)(*VIEW(uint8_t, prim + 0x08u)) * *VIEW(uint8_t, gt + 0x180C8u)) >> 8);
                            *EDIT(uint8_t, prim + 0x09u) = (uint8_t)(((uint32_t)(*VIEW(uint8_t, prim + 0x09u)) * *VIEW(uint8_t, gt + 0x180C9u)) >> 8);
                            *EDIT(uint8_t, prim + 0x0Au) = (uint8_t)(((uint32_t)(*VIEW(uint8_t, prim + 0x0Au)) * *VIEW(uint8_t, gt + 0x180CAu)) >> 8);
                            *EDIT(uint8_t, prim + 0x0Bu) = *VIEW(uint8_t, prim + 0x0Bu) | 2u;
                        }
                        b2_dc_submit_prim(c, prim);
                        b2_ot_link(ot_slot, prim, 32u);
                        *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
                        prim += 32u;
                    } else {
                        *EDIT(uint32_t, prim + 0x00u) = 10u;
                        *EDIT(uint8_t, prim + 0x0Bu) = 0x34u;
                        *EDIT(uint32_t, prim + 0x0Cu) = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
                        *EDIT(uint32_t, prim + 0x18u) = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);
                        *EDIT(uint32_t, prim + 0x24u) = *VIEW(uint32_t, B2_GTE_SXY2_ADDR);
                        gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
                        if (*VIEW(uint32_t, gt + 0x14u) != 0u) {
                            *EDIT(uint32_t, ADDR_GTE_RGB0_ADDR) = *VIEW(uint32_t, m_colors + (i0 << 2));
                            *EDIT(int32_t, ADDR_GTE_IR0_ADDR) = saved_ir0;
                            CALL(FN_GTE_DPCS);
                            *EDIT(uint32_t, prim + 0x08u) = *VIEW(uint32_t, ADDR_GTE_RGB0_ADDR);

                            *EDIT(uint32_t, ADDR_GTE_RGB0_ADDR) = *VIEW(uint32_t, m_colors + (i1 << 2));
                            *EDIT(int32_t, ADDR_GTE_IR0_ADDR) = saved_ir0;
                            CALL(FN_GTE_DPCS);
                            *EDIT(uint32_t, prim + 0x14u) = *VIEW(uint32_t, ADDR_GTE_RGB0_ADDR);

                            *EDIT(uint32_t, ADDR_GTE_RGB0_ADDR) = *VIEW(uint32_t, m_colors + (i2 << 2));
                            *EDIT(int32_t, ADDR_GTE_IR0_ADDR) = saved_ir0;
                            CALL(FN_GTE_DPCS);
                            *EDIT(uint32_t, prim + 0x20u) = *VIEW(uint32_t, ADDR_GTE_RGB0_ADDR);
                            *EDIT(uint8_t, prim + 0x0Bu) = (uint8_t)(*VIEW(uint32_t, tpage + 0x0Cu) >> 24);
                        } else if ((fflags & 8u) != 0u) {
                            uint32_t rgb = *VIEW(uint32_t, tpage + 0x0Cu);
                            *EDIT(uint32_t, prim + 0x08u) = rgb;
                            *EDIT(uint32_t, prim + 0x14u) = rgb;
                            *EDIT(uint32_t, prim + 0x20u) = rgb;
                        } else {
                            draw_load_normal_v(B2_GTE_V0_ADDR, ADDR_NORMAL_TABLE,
                                               (uint32_t)(uint16_t)(*VIEW(int16_t, m_verts + (i0 << 3) + 6u)));
                            draw_load_normal_v(B2_GTE_V1_ADDR, ADDR_NORMAL_TABLE,
                                               (uint32_t)(uint16_t)(*VIEW(int16_t, m_verts + (i1 << 3) + 6u)));
                            draw_load_normal_v(B2_GTE_V2_ADDR, ADDR_NORMAL_TABLE,
                                               (uint32_t)(uint16_t)(*VIEW(int16_t, m_verts + (i2 << 3) + 6u)));
                            *EDIT(uint32_t, ADDR_GTE_RGB0_ADDR) = *VIEW(uint32_t, tpage + 0x0Cu);
                            *EDIT(int32_t, ADDR_GTE_IR0_ADDR) = saved_ir0;
                            CALL(FN_GTE_NCDT);
                            *EDIT(uint32_t, prim + 0x08u) = *VIEW(uint32_t, ADDR_GTE_RGB0_ADDR);
                            *EDIT(uint32_t, prim + 0x14u) = *VIEW(uint32_t, ADDR_GTE_RGB1_ADDR);
                            *EDIT(uint32_t, prim + 0x20u) = *VIEW(uint32_t, ADDR_GTE_RGB2_ADDR);
                        }

                        if (fade_active == 0u && (fflags & 16u) != 0u) {
                            uint32_t base_prim = prim;
                            if ((fflags & 32u) != 0u) {
                                *EDIT(uint32_t, base_prim + 0x10u) = *VIEW(uint32_t, tpage + 0x00u);
                                *EDIT(uint32_t, base_prim + 0x1Cu) = *VIEW(uint32_t, tpage + 0x04u);
                                *EDIT(uint32_t, base_prim + 0x28u) = *VIEW(uint32_t, tpage + 0x08u);
                                *EDIT(uint32_t, prim + 0x38u) = *VIEW(uint32_t, base_prim + 0x0Cu);
                                *EDIT(uint32_t, prim + 0x44u) = *VIEW(uint32_t, base_prim + 0x18u);
                                *EDIT(uint32_t, prim + 0x50u) = *VIEW(uint32_t, base_prim + 0x24u);
                                *EDIT(uint32_t, prim + 0x34u) = *VIEW(uint32_t, base_prim + 0x08u);
                                *EDIT(uint32_t, prim + 0x40u) = *VIEW(uint32_t, base_prim + 0x14u);
                                *EDIT(uint32_t, prim + 0x4Cu) = *VIEW(uint32_t, base_prim + 0x20u);
                                *EDIT(uint32_t, base_prim + 0x2Cu) = 10u;
                                *EDIT(uint8_t, base_prim + 0x37u) = 0x34u;
                                prim += 44u;
                            }
                            uint8_t euv[6];
                            draw_1dc0_envmap_uvs(c, m_verts, i0, i1, i2, *VIEW(uint8_t, face + 6u),
                                                 w_vert, w_face, env_scale, du, dv, cu, cv, euv);
                            *EDIT(uint8_t, prim + 0x10u) = euv[0];
                            *EDIT(uint8_t, prim + 0x11u) = euv[1];
                            *EDIT(uint8_t, prim + 0x1Cu) = euv[2];
                            *EDIT(uint8_t, prim + 0x1Du) = euv[3];
                            *EDIT(uint8_t, prim + 0x28u) = euv[4];
                            *EDIT(uint8_t, prim + 0x29u) = euv[5];
                            *EDIT(int16_t, prim + 0x12u) = *VIEW(int16_t, env_info + 2u);
                            int16_t etp = *VIEW(int16_t, env_info + 6u);
                            *EDIT(int16_t, prim + 0x1Eu) = etp;
                            uint32_t abr = (fflags >> 6) & 3u;
                            if (abr != 0u) {
                                *EDIT(int16_t, prim + 0x1Eu) = (int16_t)((int32_t)((abr << 5) - 32u) | (int32_t)etp);
                                *EDIT(uint8_t, prim + 0x0Bu) = *VIEW(uint8_t, prim + 0x0Bu) | 2u;
                            }
                            if ((fflags & 32u) != 0u) {
                                b2_dc_submit_prim(c, base_prim);
                                b2_ot_link(ot_slot, base_prim, 44u);
                                *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
                            }
                            b2_dc_submit_prim(c, prim);
                            b2_ot_link(ot_slot, prim, 44u);
                            *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
                            prim += 44u;
                        } else {
                            *EDIT(uint32_t, prim + 0x10u) = *VIEW(uint32_t, tpage + 0x00u);
                            *EDIT(uint32_t, prim + 0x1Cu) = *VIEW(uint32_t, tpage + 0x04u);
                            *EDIT(uint32_t, prim + 0x28u) = *VIEW(uint32_t, tpage + 0x08u);
                            if (fade_active != 0u) {
                                gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
                                *EDIT(uint8_t, prim + 0x08u) = (uint8_t)(((uint32_t)(*VIEW(uint8_t, prim + 0x08u)) * *VIEW(uint8_t, gt + 0x180C8u)) >> 8);
                                *EDIT(uint8_t, prim + 0x09u) = (uint8_t)(((uint32_t)(*VIEW(uint8_t, prim + 0x09u)) * *VIEW(uint8_t, gt + 0x180C9u)) >> 8);
                                *EDIT(uint8_t, prim + 0x0Au) = (uint8_t)(((uint32_t)(*VIEW(uint8_t, prim + 0x0Au)) * *VIEW(uint8_t, gt + 0x180CAu)) >> 8);
                                *EDIT(int16_t, prim + 0x1Eu) = (int16_t)((*VIEW(int16_t, prim + 0x1Eu) & -97) | 32);
                                *EDIT(uint8_t, prim + 0x0Bu) = *VIEW(uint8_t, prim + 0x0Bu) | 2u;
                            }
                            b2_dc_submit_prim(c, prim);
                            b2_ot_link(ot_slot, prim, 44u);
                            *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
                            prim += 44u;
                        }
                    }

                    if (fade_active != 0u) {
                        gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
                        if ((fflags & 2u) == 0u) {
                            *EDIT(uint32_t, prim + 0x08u) = 0xE1000248u;
                            *EDIT(uint32_t, prim + 0x10u) = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
                            *EDIT(uint32_t, prim + 0x14u) = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);
                            *EDIT(uint32_t, prim + 0x18u) = *VIEW(uint32_t, B2_GTE_SXY2_ADDR);
                            *EDIT(uint8_t, prim + 0x0Cu) = *VIEW(uint8_t, gt + 0x180C8u);
                            *EDIT(uint8_t, prim + 0x0Du) = *VIEW(uint8_t, gt + 0x180C9u);
                            *EDIT(uint8_t, prim + 0x0Eu) = *VIEW(uint8_t, gt + 0x180CAu);
                            *EDIT(uint8_t, prim + 0x0Fu) = 0x22u;
                            b2_dc_submit_prim(c, prim);
                            b2_ot_link(ot_slot, prim, 28u);
                            *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
                            prim += 28u;
                        } else {
                            *EDIT(uint32_t, prim + 0x00u) = 8u;
                            *EDIT(uint8_t, prim + 0x0Bu) = 0x24u;
                            *EDIT(uint32_t, prim + 0x0Cu) = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
                            *EDIT(uint32_t, prim + 0x14u) = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);
                            *EDIT(uint32_t, prim + 0x1Cu) = *VIEW(uint32_t, B2_GTE_SXY2_ADDR);
                            *EDIT(int16_t, prim + 0x22u) = (int16_t)(*VIEW(int8_t, tpage + 0x0Au));
                            *EDIT(uint32_t, prim + 0x10u) = *VIEW(uint32_t, tpage + 0x00u);
                            *EDIT(uint32_t, prim + 0x18u) = *VIEW(uint32_t, tpage + 0x04u);
                            *EDIT(uint32_t, prim + 0x20u) = *VIEW(uint32_t, tpage + 0x08u);
                            uint32_t e_info = *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x60u) + 0xF4u);
                            *EDIT(int16_t, prim + 0x12u) = *VIEW(int16_t, e_info + 0x16u);
                            *EDIT(uint8_t, prim + 0x08u) = *VIEW(uint8_t, gt + 0x180C8u);
                            *EDIT(uint8_t, prim + 0x09u) = *VIEW(uint8_t, gt + 0x180C9u);
                            *EDIT(uint8_t, prim + 0x0Au) = *VIEW(uint8_t, gt + 0x180CAu);
                            *EDIT(int16_t, prim + 0x1Au) = (int16_t)((*VIEW(int16_t, prim + 0x1Au) & -97) | 64);
                            *EDIT(uint8_t, prim + 0x0Bu) = *VIEW(uint8_t, prim + 0x0Bu) | 2u;
                            b2_dc_submit_prim(c, prim);
                            b2_ot_link(ot_slot, prim, 36u);
                            *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
                            prim += 36u;
                        }
                    }
                }
            }
        }
        face += 12u;
        if (face > face_last) break;
        SPEND(3371);
    }
    return prim;
}
PORT(8c071dc0) { c->r[0] = draw_model_face_range(c, c->r[4], c->r[5], c->r[6], c->r[7]); }

/* 0x8C075440: DRAW_EmitClippedTri(face, norm_tbl, primpool, ot, semi, uv0..2, n0..2, euv0..2) */
static void draw_emit_clipped_tri(kr_ctx *c, uint32_t face, uint32_t norm_tbl,
                                  uint32_t primpool, uint32_t ot, uint32_t args_sp) {
    ENTER(0x8C075440u);
    FRAME(84);

    uint8_t semi = *VIEW(uint8_t, args_sp + 0x00u);
    uint32_t n0 = *VIEW(uint32_t, args_sp + 0x10u);
    uint32_t n1 = *VIEW(uint32_t, args_sp + 0x14u);
    uint32_t n2 = *VIEW(uint32_t, args_sp + 0x18u);

    uint32_t gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
    uint32_t env_info = *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x60u) + 0xF4u);
    uint32_t prim = *VIEW(uint32_t, primpool + 0x04u);
    if (prim > *VIEW(uint32_t, primpool + 0x08u) - 52u) return;

    if ((*VIEW(uint32_t, B2_GTE_FLAG_ADDR) & 0x60000u) != 0u) {
        *EDIT(uint32_t, primpool + 0x04u) = prim;
        return;
    }
    CALL(B2_GTE_NCLIP);
    if (*VIEW(int32_t, B2_GTE_MAC0_ADDR) >= 0) {
        *EDIT(uint32_t, primpool + 0x04u) = prim;
        return;
    }

    uint8_t fflags = *VIEW(uint8_t, face + 7u);
    int32_t sz1 = *VIEW(int32_t, B2_GTE_SZ1_ADDR);
    int32_t sz2 = *VIEW(int32_t, B2_GTE_SZ2_ADDR);
    int32_t sz3 = *VIEW(int32_t, B2_GTE_SZ3_ADDR);
    int32_t z_val;
    if ((fflags & 4u) != 0u) {
        z_val = draw_div3(sz1 + sz2 + sz3);
    } else {
        int32_t zm = (sz1 > sz2) ? sz1 : sz2;
        z_val = (sz3 >= zm) ? sz3 : zm;
    }
    gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
    int32_t otz = draw_shad(z_val, -*VIEW(int32_t, gt + 0x2Cu));
    uint32_t tpage = 0u;
    if ((fflags & 2u) != 0u) {
        tpage = *VIEW(uint32_t, face + 8u);
        otz += (int32_t)(*VIEW(int8_t, tpage + 0x0Bu)) * 2;
    }

    uint32_t sxy0 = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
    uint32_t sxy1 = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);
    uint32_t sxy2 = *VIEW(uint32_t, B2_GTE_SXY2_ADDR);
    if (draw_tri_offscreen(sxy0, sxy1, sxy2) ||
        otz < 0 || otz >= *VIEW(int32_t, gt + 0x28u)) {
        *EDIT(uint32_t, primpool + 0x04u) = prim;
        return;
    }

    int32_t saved_ir0 = *VIEW(int32_t, ADDR_GTE_IR0_ADDR);
    uint32_t ot_slot = ot + (uint32_t)(otz << 3);

    if ((*VIEW(uint32_t, gt + 0x18034u) & 2049u) == 2049u) {
        draw_write_wireframe(c, prim, sxy0, sxy1, sxy2, ot_slot);
        prim += 32u;
    }

    if (*VIEW(uint32_t, ADDR_CLIP_ENVMAP_FORCE) != 0u) {
        *EDIT(uint32_t, prim + 0x08u) = 0x80808080u;
        *EDIT(uint32_t, prim + 0x00u) = 8u;
        *EDIT(uint8_t, prim + 0x0Bu) = 0x24u;
        *EDIT(uint32_t, prim + 0x0Cu) = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
        *EDIT(uint32_t, prim + 0x14u) = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);
        *EDIT(uint32_t, prim + 0x1Cu) = *VIEW(uint32_t, B2_GTE_SXY2_ADDR);
        *EDIT(int16_t, args_sp + 0x1Eu) = *VIEW(int16_t, env_info + 2u);
        *EDIT(int16_t, args_sp + 0x22u) = *VIEW(int16_t, env_info + 6u);
        *EDIT(uint32_t, prim + 0x10u) = *VIEW(uint32_t, args_sp + 0x1Cu);
        *EDIT(uint32_t, prim + 0x18u) = *VIEW(uint32_t, args_sp + 0x20u);
        *EDIT(uint32_t, prim + 0x20u) = *VIEW(uint32_t, args_sp + 0x24u);
        b2_dc_submit_prim(c, prim);
        b2_ot_link(ot_slot, prim, 36u);
        *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
        prim += 36u;
        *EDIT(uint32_t, primpool + 0x04u) = prim;
        return;
    }

    if ((fflags & 1u) == 0u) {
        if ((fflags & 2u) != 0u) {
            *EDIT(uint32_t, prim + 0x00u) = 8u;
            *EDIT(uint8_t, prim + 0x0Bu) = 0x24u;
            *EDIT(uint32_t, prim + 0x0Cu) = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
            *EDIT(uint32_t, prim + 0x14u) = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);
            *EDIT(uint32_t, prim + 0x1Cu) = *VIEW(uint32_t, B2_GTE_SXY2_ADDR);
            uint32_t rgb;
            if ((fflags & 8u) != 0u) {
                rgb = *VIEW(uint32_t, tpage + 0x0Cu);
            } else {
                draw_load_normal_v(B2_GTE_V0_ADDR, norm_tbl, *VIEW(uint8_t, face + 6u));
                *EDIT(uint32_t, ADDR_GTE_RGB0_ADDR) = *VIEW(uint32_t, tpage + 0x0Cu);
                *EDIT(int32_t, ADDR_GTE_IR0_ADDR) = saved_ir0;
                CALL(FN_GTE_NCDS);
                rgb = *VIEW(uint32_t, ADDR_GTE_RGB0_ADDR);
            }
            *EDIT(uint32_t, prim + 0x08u) = rgb;
            *EDIT(int16_t, args_sp + 0x06u) = *VIEW(int16_t, tpage + 2u);
            *EDIT(int16_t, args_sp + 0x0Au) = *VIEW(int16_t, tpage + 6u);
            if ((fflags & 16u) == 0u) {
                *EDIT(uint32_t, prim + 0x10u) = *VIEW(uint32_t, args_sp + 0x04u);
                *EDIT(uint32_t, prim + 0x18u) = *VIEW(uint32_t, args_sp + 0x08u);
                *EDIT(uint32_t, prim + 0x20u) = *VIEW(uint32_t, args_sp + 0x0Cu);
                *EDIT(uint8_t, prim + 0x0Bu) = *VIEW(uint8_t, prim + 0x0Bu) | semi;
                b2_dc_submit_prim(c, prim);
                b2_ot_link(ot_slot, prim, 36u);
                *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
                prim += 36u;
            } else {
                uint32_t base_prim = prim;
                if ((fflags & 32u) != 0u) {
                    *EDIT(uint32_t, prim + 0x10u) = *VIEW(uint32_t, args_sp + 0x04u);
                    *EDIT(uint32_t, prim + 0x18u) = *VIEW(uint32_t, args_sp + 0x08u);
                    *EDIT(uint32_t, prim + 0x20u) = *VIEW(uint32_t, args_sp + 0x0Cu);
                    *EDIT(uint32_t, prim + 0x30u) = *VIEW(uint32_t, prim + 0x0Cu);
                    *EDIT(uint32_t, prim + 0x38u) = *VIEW(uint32_t, prim + 0x14u);
                    *EDIT(uint32_t, prim + 0x40u) = *VIEW(uint32_t, prim + 0x1Cu);
                    *EDIT(uint32_t, prim + 0x2Cu) = *VIEW(uint32_t, prim + 0x08u);
                    *EDIT(uint32_t, prim + 0x24u) = 8u;
                    *EDIT(uint8_t, prim + 0x2Fu) = 0x24u;
                    prim += 36u;
                }
                *EDIT(int16_t, args_sp + 0x1Eu) = *VIEW(int16_t, env_info + 2u);
                *EDIT(int16_t, args_sp + 0x22u) = *VIEW(int16_t, env_info + 6u);
                *EDIT(uint32_t, prim + 0x10u) = *VIEW(uint32_t, args_sp + 0x1Cu);
                *EDIT(uint32_t, prim + 0x18u) = *VIEW(uint32_t, args_sp + 0x20u);
                *EDIT(uint32_t, prim + 0x20u) = *VIEW(uint32_t, args_sp + 0x24u);
                uint32_t abr = (fflags >> 6) & 3u;
                if (abr != 0u) {
                    *EDIT(int16_t, prim + 0x1Au) = (int16_t)((int32_t)(*VIEW(int16_t, prim + 0x1Au)) | (int32_t)((abr << 5) - 32u));
                    *EDIT(uint8_t, prim + 0x0Bu) = *VIEW(uint8_t, prim + 0x0Bu) | 2u;
                }
                if ((fflags & 32u) != 0u) {
                    b2_dc_submit_prim(c, base_prim);
                    b2_ot_link(ot_slot, base_prim, 36u);
                    *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
                }
                b2_dc_submit_prim(c, prim);
                b2_ot_link(ot_slot, prim, 36u);
                *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
                prim += 36u;
            }
        } else {
            *EDIT(uint32_t, prim + 0x00u) = 5u;
            *EDIT(uint8_t, prim + 0x0Bu) = 0x20u;
            *EDIT(uint32_t, prim + 0x0Cu) = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
            *EDIT(uint32_t, prim + 0x10u) = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);
            *EDIT(uint32_t, prim + 0x14u) = *VIEW(uint32_t, B2_GTE_SXY2_ADDR);
            uint32_t rgb;
            if ((fflags & 8u) != 0u) {
                rgb = *VIEW(uint32_t, face + 0x08u);
            } else {
                draw_load_normal_v(B2_GTE_V0_ADDR, norm_tbl, *VIEW(uint8_t, face + 6u));
                *EDIT(uint32_t, ADDR_GTE_RGB0_ADDR) = *VIEW(uint32_t, face + 0x08u);
                *EDIT(int32_t, ADDR_GTE_IR0_ADDR) = saved_ir0;
                CALL(FN_GTE_NCDS);
                rgb = *VIEW(uint32_t, ADDR_GTE_RGB0_ADDR);
            }
            *EDIT(uint32_t, prim + 0x08u) = rgb;
            *EDIT(uint8_t, prim + 0x0Bu) = *VIEW(uint8_t, prim + 0x0Bu) | semi;
            b2_dc_submit_prim(c, prim);
            b2_ot_link(ot_slot, prim, 24u);
            *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
            prim += 24u;
        }
    } else if ((fflags & 2u) != 0u) {
        *EDIT(uint32_t, prim + 0x00u) = 10u;
        *EDIT(uint8_t, prim + 0x0Bu) = 0x34u;
        *EDIT(uint32_t, prim + 0x0Cu) = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
        *EDIT(uint32_t, prim + 0x18u) = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);
        *EDIT(uint32_t, prim + 0x24u) = *VIEW(uint32_t, B2_GTE_SXY2_ADDR);
        b2_gte_set_v(B2_GTE_V0_ADDR, *VIEW(int16_t, n0 + 0u), *VIEW(int16_t, n0 + 2u), *VIEW(int16_t, n0 + 4u));
        b2_gte_set_v(B2_GTE_V1_ADDR, *VIEW(int16_t, n1 + 0u), *VIEW(int16_t, n1 + 2u), *VIEW(int16_t, n1 + 4u));
        b2_gte_set_v(B2_GTE_V2_ADDR, *VIEW(int16_t, n2 + 0u), *VIEW(int16_t, n2 + 2u), *VIEW(int16_t, n2 + 4u));
        *EDIT(uint32_t, ADDR_GTE_RGB0_ADDR) = *VIEW(uint32_t, tpage + 0x0Cu);
        *EDIT(int32_t, ADDR_GTE_IR0_ADDR) = saved_ir0;
        CALL(FN_GTE_NCDT);
        *EDIT(uint32_t, prim + 0x08u) = *VIEW(uint32_t, ADDR_GTE_RGB0_ADDR);
        *EDIT(uint32_t, prim + 0x14u) = *VIEW(uint32_t, ADDR_GTE_RGB1_ADDR);
        *EDIT(uint32_t, prim + 0x20u) = *VIEW(uint32_t, ADDR_GTE_RGB2_ADDR);

        *EDIT(int16_t, args_sp + 0x06u) = *VIEW(int16_t, tpage + 2u);
        *EDIT(int16_t, args_sp + 0x0Au) = *VIEW(int16_t, tpage + 6u);
        if ((fflags & 16u) == 0u) {
            *EDIT(uint32_t, prim + 0x10u) = *VIEW(uint32_t, args_sp + 0x04u);
            *EDIT(uint32_t, prim + 0x1Cu) = *VIEW(uint32_t, args_sp + 0x08u);
            *EDIT(uint32_t, prim + 0x28u) = *VIEW(uint32_t, args_sp + 0x0Cu);
            *EDIT(uint8_t, prim + 0x0Bu) = *VIEW(uint8_t, prim + 0x0Bu) | semi;
            b2_dc_submit_prim(c, prim);
            b2_ot_link(ot_slot, prim, 44u);
            *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
            prim += 44u;
        } else {
            uint32_t base_prim = prim;
            if ((fflags & 32u) != 0u) {
                *EDIT(uint32_t, prim + 0x10u) = *VIEW(uint32_t, args_sp + 0x04u);
                *EDIT(uint32_t, prim + 0x1Cu) = *VIEW(uint32_t, args_sp + 0x08u);
                *EDIT(uint32_t, prim + 0x28u) = *VIEW(uint32_t, args_sp + 0x0Cu);
                *EDIT(uint32_t, prim + 0x38u) = *VIEW(uint32_t, prim + 0x0Cu);
                *EDIT(uint32_t, prim + 0x44u) = *VIEW(uint32_t, prim + 0x18u);
                *EDIT(uint32_t, prim + 0x50u) = *VIEW(uint32_t, prim + 0x24u);
                *EDIT(uint32_t, prim + 0x34u) = *VIEW(uint32_t, prim + 0x08u);
                *EDIT(uint32_t, prim + 0x40u) = *VIEW(uint32_t, prim + 0x14u);
                *EDIT(uint32_t, prim + 0x4Cu) = *VIEW(uint32_t, prim + 0x20u);
                *EDIT(uint32_t, prim + 0x2Cu) = 10u;
                *EDIT(uint8_t, prim + 0x37u) = 0x34u;
                prim += 44u;
            }
            *EDIT(int16_t, args_sp + 0x1Eu) = *VIEW(int16_t, env_info + 2u);
            *EDIT(int16_t, args_sp + 0x22u) = *VIEW(int16_t, env_info + 6u);
            *EDIT(uint32_t, prim + 0x10u) = *VIEW(uint32_t, args_sp + 0x1Cu);
            *EDIT(uint32_t, prim + 0x1Cu) = *VIEW(uint32_t, args_sp + 0x20u);
            *EDIT(uint32_t, prim + 0x28u) = *VIEW(uint32_t, args_sp + 0x24u);
            uint32_t abr = (fflags >> 6) & 3u;
            if (abr != 0u) {
                *EDIT(int16_t, prim + 0x1Eu) = (int16_t)((int32_t)(*VIEW(int16_t, prim + 0x1Eu)) | (int32_t)((abr << 5) - 32u));
                *EDIT(uint8_t, prim + 0x0Bu) = *VIEW(uint8_t, prim + 0x0Bu) | 2u;
            }
            if ((fflags & 32u) != 0u) {
                b2_dc_submit_prim(c, base_prim);
                b2_ot_link(ot_slot, base_prim, 44u);
                *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
            }
            b2_dc_submit_prim(c, prim);
            b2_ot_link(ot_slot, prim, 44u);
            *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
            prim += 44u;
        }
    } else {
        *EDIT(uint32_t, prim + 0x00u) = 7u;
        *EDIT(uint8_t, prim + 0x0Bu) = 0x30u;
        *EDIT(uint32_t, prim + 0x0Cu) = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
        *EDIT(uint32_t, prim + 0x14u) = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);
        *EDIT(uint32_t, prim + 0x1Cu) = *VIEW(uint32_t, B2_GTE_SXY2_ADDR);
        b2_gte_set_v(B2_GTE_V0_ADDR, *VIEW(int16_t, n0 + 0u), *VIEW(int16_t, n0 + 2u), *VIEW(int16_t, n0 + 4u));
        b2_gte_set_v(B2_GTE_V1_ADDR, *VIEW(int16_t, n1 + 0u), *VIEW(int16_t, n1 + 2u), *VIEW(int16_t, n1 + 4u));
        b2_gte_set_v(B2_GTE_V2_ADDR, *VIEW(int16_t, n2 + 0u), *VIEW(int16_t, n2 + 2u), *VIEW(int16_t, n2 + 4u));
        *EDIT(uint32_t, ADDR_GTE_RGB0_ADDR) = *VIEW(uint32_t, face + 0x08u);
        *EDIT(int32_t, ADDR_GTE_IR0_ADDR) = saved_ir0;
        CALL(FN_GTE_NCDT);
        *EDIT(uint32_t, prim + 0x08u) = *VIEW(uint32_t, ADDR_GTE_RGB0_ADDR);
        *EDIT(uint32_t, prim + 0x10u) = *VIEW(uint32_t, ADDR_GTE_RGB1_ADDR);
        *EDIT(uint32_t, prim + 0x18u) = *VIEW(uint32_t, ADDR_GTE_RGB2_ADDR);
        *EDIT(uint8_t, prim + 0x0Bu) = *VIEW(uint8_t, prim + 0x0Bu) | semi;
        b2_dc_submit_prim(c, prim);
        b2_ot_link(ot_slot, prim, 32u);
        *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
        prim += 32u;
        if (semi != 0u) {
            *EDIT(uint32_t, prim + 0x00u) = 2u;
            *EDIT(uint32_t, prim + 0x08u) = 0xE1000468u;
            b2_dc_submit_prim(c, prim);
            b2_ot_link(ot_slot, prim, 12u);
            prim += 12u;
        }
    }

    *EDIT(uint32_t, primpool + 0x04u) = prim;
}
PORT(8c075440) {
    uint32_t args_sp = c->r[15];
    draw_emit_clipped_tri(c, c->r[4], c->r[5], c->r[6], c->r[7], args_sp);
}

/* Helper for 0x8C075CE0: clip point along edge A -> B at z = 0 */
static void draw_clip_edge_xyz(kr_ctx *c, const int16_t a[3], const int16_t b[3], int16_t out[3]) {
    int32_t za = a[2], zb = b[2];
    int32_t den = za - zb;
    out[0] = (int16_t)(a[0] + b2_sdiv(c, (b[0] - a[0]) * za, den));
    out[1] = (int16_t)(a[1] + b2_sdiv(c, (b[1] - a[1]) * za, den));
    out[2] = 0;
}

static uint32_t draw_clip_edge_uv(kr_ctx *c, uint32_t uv_a, uint32_t uv_b, int32_t za, int32_t zb,
                                  uint16_t hi16) {
    int32_t den = za - zb;
    int32_t ua = (int32_t)(uv_a & 0xFFu), va = (int32_t)((uv_a >> 8) & 0xFFu);
    int32_t ub = (int32_t)(uv_b & 0xFFu), vb = (int32_t)((uv_b >> 8) & 0xFFu);
    uint8_t uo = (uint8_t)(ua + b2_sdiv(c, (ub - ua) * za, den));
    uint8_t vo = (uint8_t)(va + b2_sdiv(c, (vb - va) * za, den));
    return (uint32_t)uo | ((uint32_t)vo << 8) | ((uint32_t)hi16 << 16);
}

static void draw_5ce0_call_emit(kr_ctx *c, uint32_t face, uint32_t primpool, uint32_t ot,
                                uint32_t semi, const int16_t p0[3], const int16_t p1[3],
                                const int16_t p2[3], uint32_t uv0, uint32_t uv1, uint32_t uv2,
                                uint32_t n0, uint32_t n1, uint32_t n2,
                                uint32_t euv0, uint32_t euv1, uint32_t euv2) {
    b2_gte_set_v(B2_GTE_V0_ADDR, p0[0], p0[1], p0[2]);
    b2_gte_set_v(B2_GTE_V1_ADDR, p1[0], p1[1], p1[2]);
    b2_gte_set_v(B2_GTE_V2_ADDR, p2[0], p2[1], p2[2]);
    CALL(B2_GTE_RTPT);
    ON_STACK(40) {
        uint32_t sp = c->r[15];
        *EDIT(uint32_t, sp + 0x00u) = semi;
        *EDIT(uint32_t, sp + 0x04u) = uv0;
        *EDIT(uint32_t, sp + 0x08u) = uv1;
        *EDIT(uint32_t, sp + 0x0Cu) = uv2;
        *EDIT(uint32_t, sp + 0x10u) = n0;
        *EDIT(uint32_t, sp + 0x14u) = n1;
        *EDIT(uint32_t, sp + 0x18u) = n2;
        *EDIT(uint32_t, sp + 0x1Cu) = euv0;
        *EDIT(uint32_t, sp + 0x20u) = euv1;
        *EDIT(uint32_t, sp + 0x24u) = euv2;
        c->r[4] = face;
        c->r[5] = ADDR_NORMAL_TABLE;
        c->r[6] = primpool;
        c->r[7] = ot;
        CALL(0x8C075440u);
    }
}

/* 0x8C075CE0: DRAW_ClipAndDrawAnimatedModel(model, inst, view_verts, mat, primpool, ot) */
static uint32_t draw_clip_and_draw_animated_model(kr_ctx *c, uint32_t model, uint32_t inst,
                                                  uint32_t view_verts, uint32_t mat,
                                                  uint32_t primpool, uint32_t ot) {
    ENTER(0x8C075CE0u);
    FRAME(388);

    uint32_t m_verts = *VIEW(uint32_t, model + 0x08u);
    uint32_t face = *VIEW(uint32_t, model + 0x14u);
    uint32_t face_end = face + (uint32_t)((int32_t)(*VIEW(int16_t, model + 0x04u)) * 12);

    int32_t env_u0 = *VIEW(int32_t, 0x8C1A8170u);
    int32_t env_v0 = *VIEW(int32_t, 0x8C1A8174u);
    int32_t env_su = *VIEW(int32_t, 0x8C1A8178u);
    int32_t env_sv = *VIEW(int32_t, 0x8C1A817Cu);
    *EDIT(uint32_t, ADDR_CLIP_ENVMAP_FORCE) = *VIEW(uint32_t, inst + 0x18u) & 16u;

    b2_gte_load_rt(mat);
    b2_gte_load_tr(mat + 0x14u);

    uint32_t uv[3] = { 0u, 0u, 0u };
    uint32_t norm[3] = { 0u, 0u, 0u };
    uint32_t euv[3] = { 0u, 0u, 0u };

    while (face < face_end) {
        uint8_t fflags = *VIEW(uint8_t, face + 7u);
        int do_env = (*VIEW(uint32_t, ADDR_CLIP_ENVMAP_FORCE) != 0u || (fflags & 16u) != 0u);

        uint32_t i0 = (uint32_t)(uint16_t)(*VIEW(int16_t, face + 0u));
        uint32_t i1 = (uint32_t)(uint16_t)(*VIEW(int16_t, face + 2u));
        uint32_t i2 = (uint32_t)(uint16_t)(*VIEW(int16_t, face + 4u));
        uint32_t vp[3] = { view_verts + (i0 << 4), view_verts + (i1 << 4), view_verts + (i2 << 4) };
        int16_t v[3][3];
        for (int k = 0; k < 3; k++) {
            v[k][0] = *VIEW(int16_t, vp[k] + 0u);
            v[k][1] = *VIEW(int16_t, vp[k] + 2u);
            v[k][2] = *VIEW(int16_t, vp[k] + 4u);
        }
        uint32_t mask = (v[0][2] >= 0 ? 1u : 0u) |
                        (v[1][2] >= 0 ? 2u : 0u) |
                        (v[2][2] >= 0 ? 4u : 0u);

        if ((fflags & 2u) != 0u) {
            uint32_t tpage = *VIEW(uint32_t, face + 8u);
            uv[0] = *VIEW(uint32_t, tpage + 0x00u);
            uv[1] = *VIEW(uint32_t, tpage + 0x04u);
            uv[2] = *VIEW(uint32_t, tpage + 0x08u);
        }
        if ((fflags & 1u) != 0u) {
            norm[0] = ADDR_NORMAL_TABLE + ((uint32_t)(uint16_t)(*VIEW(int16_t, m_verts + (i0 << 3) + 6u)) << 3);
            norm[1] = ADDR_NORMAL_TABLE + ((uint32_t)(uint16_t)(*VIEW(int16_t, m_verts + (i1 << 3) + 6u)) << 3);
            norm[2] = ADDR_NORMAL_TABLE + ((uint32_t)(uint16_t)(*VIEW(int16_t, m_verts + (i2 << 3) + 6u)) << 3);
        }
        if (do_env) {
            uint32_t en = *VIEW(uint32_t, ADDR_ENVMAP_NORM_PTR);
            uint8_t eu0 = (uint8_t)(((*VIEW(int32_t, en + i0 * 12u + 0u) * env_su) >> 13) + env_u0);
            uint8_t ev0 = (uint8_t)(((*VIEW(int32_t, en + i0 * 12u + 4u) * env_sv) >> 13) + env_v0);
            uint8_t eu1 = (uint8_t)(((*VIEW(int32_t, en + i1 * 12u + 0u) * env_su) >> 13) + env_u0);
            uint8_t ev1 = (uint8_t)(((*VIEW(int32_t, en + i1 * 12u + 4u) * env_sv) >> 13) + env_v0);
            uint8_t eu2 = (uint8_t)(((*VIEW(int32_t, en + i2 * 12u + 0u) * env_su) >> 13) + env_u0);
            /* Original retail uses >> 12 (not >> 13) for vertex 2 envmap V. */
            uint8_t ev2 = (uint8_t)(((*VIEW(int32_t, en + i2 * 12u + 4u) * env_sv) >> 12) + env_v0);
            euv[0] = (euv[0] & 0xFFFF0000u) | (uint32_t)eu0 | ((uint32_t)ev0 << 8);
            euv[1] = (euv[1] & 0xFFFF0000u) | (uint32_t)eu1 | ((uint32_t)ev1 << 8);
            euv[2] = (euv[2] & 0xFFFF0000u) | (uint32_t)eu2 | ((uint32_t)ev2 << 8);
        }

        uint32_t gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
        if (mask == 7u || (mask == 0u && *VIEW(uint32_t, gt + 4u) != 0u)) {
            draw_5ce0_call_emit(c, face, primpool, ot, (mask == 7u) ? 0u : 2u,
                                v[0], v[1], v[2], uv[0], uv[1], uv[2],
                                norm[0], norm[1], norm[2], euv[0], euv[1], euv[2]);
        } else if (mask == 0u) {
            SPEND(16);
        } else if (mask == 1u || mask == 2u || mask == 4u) {
            int a = (mask == 1u) ? 0 : (mask == 2u) ? 1 : 2;
            int b = (a + 1) % 3;
            int d = (a + 2) % 3;
            int16_t p_ab[3], p_ad[3];
            uint32_t uv_ab = 0u, uv_ad = 0u, euv_ab = 0u, euv_ad = 0u;
            if (mask == 2u) {
                /* Case 2 computes clip(1,0) before clip(1,2). */
                draw_clip_edge_xyz(c, v[a], v[d], p_ad);
                draw_clip_edge_xyz(c, v[a], v[b], p_ab);
            } else {
                draw_clip_edge_xyz(c, v[a], v[b], p_ab);
                draw_clip_edge_xyz(c, v[a], v[d], p_ad);
            }
            /* Note: RTPT for Tri 1 runs BEFORE UV/EUV divisions in original, then DRAW 1. */
            b2_gte_set_v(B2_GTE_V0_ADDR, v[a][0], v[a][1], v[a][2]);
            b2_gte_set_v(B2_GTE_V1_ADDR, p_ab[0], p_ab[1], p_ab[2]);
            b2_gte_set_v(B2_GTE_V2_ADDR, p_ad[0], p_ad[1], p_ad[2]);
            CALL(B2_GTE_RTPT);
            if ((fflags & 2u) != 0u) {
                if (mask == 2u) {
                    uv_ad = draw_clip_edge_uv(c, uv[a], uv[d], v[a][2], v[d][2], 0u);
                    uv_ab = draw_clip_edge_uv(c, uv[a], uv[b], v[a][2], v[b][2], 0u);
                } else {
                    uv_ab = draw_clip_edge_uv(c, uv[a], uv[b], v[a][2], v[b][2], 0u);
                    uv_ad = draw_clip_edge_uv(c, uv[a], uv[d], v[a][2], v[d][2], 0u);
                }
            }
            if (do_env) {
                if (mask == 2u) {
                    euv_ad = draw_clip_edge_uv(c, euv[a], euv[d], v[a][2], v[d][2], 0u);
                    euv_ab = draw_clip_edge_uv(c, euv[a], euv[b], v[a][2], v[b][2], 0u);
                } else {
                    euv_ab = draw_clip_edge_uv(c, euv[a], euv[b], v[a][2], v[b][2], 0u);
                    euv_ad = draw_clip_edge_uv(c, euv[a], euv[d], v[a][2], v[d][2], 0u);
                }
            }
            ON_STACK(40) {
                uint32_t sp = c->r[15];
                *EDIT(uint32_t, sp + 0x00u) = 0u;
                *EDIT(uint32_t, sp + 0x04u) = uv[a];
                *EDIT(uint32_t, sp + 0x08u) = uv_ab;
                *EDIT(uint32_t, sp + 0x0Cu) = uv_ad;
                *EDIT(uint32_t, sp + 0x10u) = norm[a];
                *EDIT(uint32_t, sp + 0x14u) = norm[b];
                *EDIT(uint32_t, sp + 0x18u) = norm[d];
                *EDIT(uint32_t, sp + 0x1Cu) = euv[a];
                *EDIT(uint32_t, sp + 0x20u) = euv_ab;
                *EDIT(uint32_t, sp + 0x24u) = euv_ad;
                c->r[4] = face;
                c->r[5] = ADDR_NORMAL_TABLE;
                c->r[6] = primpool;
                c->r[7] = ot;
                CALL(0x8C075440u);
            }
            if (*VIEW(uint32_t, *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR) + 4u) != 0u) {
                draw_5ce0_call_emit(c, face, primpool, ot, 2u,
                                    p_ab, v[b], p_ad, uv_ab, uv[b], uv_ad,
                                    norm[b], norm[b], norm[d], euv_ab, euv[b], euv_ad);
                draw_5ce0_call_emit(c, face, primpool, ot, 2u,
                                    p_ad, v[b], v[d], uv_ad, uv[b], uv[d],
                                    norm[d], norm[b], norm[d], euv_ad, euv[b], euv[d]);
            }
        } else {
            /* Two vertices in front: mask 3 -> (0,1; 2), mask 5 -> (2,0; 1), mask 6 -> (1,2; 0). */
            int a = (mask == 3u) ? 0 : (mask == 5u) ? 2 : 1;
            int b = (a + 1) % 3;
            int d = (a + 2) % 3;
            int16_t q_bd[3], q_ad[3];
            uint32_t uv_bd = 0u, uv_ad = 0u, euv_bd = 0u, euv_ad = 0u;
            draw_clip_edge_xyz(c, v[b], v[d], q_bd);
            draw_clip_edge_xyz(c, v[a], v[d], q_ad);
            b2_gte_set_v(B2_GTE_V0_ADDR, v[a][0], v[a][1], v[a][2]);
            b2_gte_set_v(B2_GTE_V1_ADDR, v[b][0], v[b][1], v[b][2]);
            b2_gte_set_v(B2_GTE_V2_ADDR, q_bd[0], q_bd[1], q_bd[2]);
            CALL(B2_GTE_RTPT);
            if ((fflags & 2u) != 0u) {
                uv_bd = draw_clip_edge_uv(c, uv[b], uv[d], v[b][2], v[d][2], 0u);
                uv_ad = draw_clip_edge_uv(c, uv[a], uv[d], v[a][2], v[d][2], 0u);
            }
            if (do_env) {
                euv_bd = draw_clip_edge_uv(c, euv[b], euv[d], v[b][2], v[d][2], 0u);
                euv_ad = draw_clip_edge_uv(c, euv[a], euv[d], v[a][2], v[d][2], 0u);
            }
            ON_STACK(40) {
                uint32_t sp = c->r[15];
                *EDIT(uint32_t, sp + 0x00u) = 0u;
                *EDIT(uint32_t, sp + 0x04u) = uv[a];
                *EDIT(uint32_t, sp + 0x08u) = uv[b];
                *EDIT(uint32_t, sp + 0x0Cu) = uv_bd;
                *EDIT(uint32_t, sp + 0x10u) = norm[a];
                *EDIT(uint32_t, sp + 0x14u) = norm[b];
                *EDIT(uint32_t, sp + 0x18u) = norm[b];
                *EDIT(uint32_t, sp + 0x1Cu) = euv[a];
                *EDIT(uint32_t, sp + 0x20u) = euv[b];
                *EDIT(uint32_t, sp + 0x24u) = euv_bd;
                c->r[4] = face;
                c->r[5] = ADDR_NORMAL_TABLE;
                c->r[6] = primpool;
                c->r[7] = ot;
                CALL(0x8C075440u);
            }
            draw_5ce0_call_emit(c, face, primpool, ot, 0u,
                                v[a], q_bd, q_ad, uv[a], uv_bd, uv_ad,
                                norm[a], norm[b], norm[a], euv[a], euv_bd, euv_ad);
            if (*VIEW(uint32_t, *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR) + 4u) != 0u) {
                /* Retail passes uv[b] and euv[b] (not uv_bd/euv_bd) for vertex 1 of back tri. */
                draw_5ce0_call_emit(c, face, primpool, ot, 2u,
                                    q_ad, q_bd, v[d], uv_ad, uv[b], uv[d],
                                    norm[a], norm[b], norm[d], euv_ad, euv[b], euv[d]);
            }
        }

        face += 12u;
        if (face < face_end) SPEND(5214);
    }

    return *VIEW(uint32_t, primpool + 0x04u);
}
PORT(8c075ce0) {
    uint32_t primpool = *VIEW(uint32_t, c->r[15] + 0u);
    uint32_t ot = *VIEW(uint32_t, c->r[15] + 4u);
    c->r[0] = draw_clip_and_draw_animated_model(c, c->r[4], c->r[5], c->r[6], c->r[7], primpool, ot);
}

/* 0x8C078BA0: DRAW_GhostedModel(model, xform_verts, primpool, ot, r_s, g_s, b_s) -> next_prim */
static uint32_t draw_ghosted_model(kr_ctx *c, uint32_t model, uint32_t xform_verts,
                                   uint32_t primpool, uint32_t ot,
                                   uint32_t r_scale, uint32_t g_scale, uint32_t b_scale) {
    ENTER(0x8C078BA0u);
    FRAME(148);

    uint32_t face = *VIEW(uint32_t, model + 0x14u);
    uint32_t face_end = face + (uint32_t)((int32_t)(*VIEW(int16_t, model + 0x04u)) * 12);
    uint32_t prim = *VIEW(uint32_t, primpool + 0x04u);

    while (face < face_end) {
        if (prim > *VIEW(uint32_t, primpool + 0x08u) - 104u) break;

        uint32_t i0 = (uint32_t)(uint16_t)(*VIEW(int16_t, face + 0u));
        uint32_t i1 = (uint32_t)(uint16_t)(*VIEW(int16_t, face + 2u));
        uint32_t i2 = (uint32_t)(uint16_t)(*VIEW(int16_t, face + 4u));
        uint32_t xv0 = xform_verts + (i0 << 4);
        uint32_t xv1 = xform_verts + (i1 << 4);
        uint32_t xv2 = xform_verts + (i2 << 4);

        uint32_t gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
        int32_t z_sum = *VIEW(int32_t, xv0 + 4u) + *VIEW(int32_t, xv1 + 4u) + *VIEW(int32_t, xv2 + 4u);
        int32_t otz = draw_shad(draw_div3(z_sum), -*VIEW(int32_t, gt + 0x2Cu));
        uint8_t fflags = *VIEW(uint8_t, face + 7u);
        uint32_t tpage = 0u;
        if ((fflags & 2u) != 0u) {
            tpage = *VIEW(uint32_t, face + 8u);
            otz += (int32_t)(*VIEW(int8_t, tpage + 0x0Bu)) * 2;
        }

        if (otz >= 0 && otz < *VIEW(int32_t, gt + 0x28u)) {
            *EDIT(uint32_t, B2_GTE_SXY0_ADDR) = *VIEW(uint32_t, xv0 + 0u);
            *EDIT(uint32_t, B2_GTE_SXY1_ADDR) = *VIEW(uint32_t, xv1 + 0u);
            *EDIT(uint32_t, B2_GTE_SXY2_ADDR) = *VIEW(uint32_t, xv2 + 0u);
            CALL(B2_GTE_NCLIP);
            int32_t area = *VIEW(int32_t, B2_GTE_MAC0_ADDR);
            gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
            uint32_t flip = *VIEW(uint32_t, gt + 0u);
            int front_ok = (flip == 0u) ? (area < 0) : (area > 0);
            if (front_ok) {
                uint32_t ot_slot = ot + (uint32_t)(otz << 3);
                if ((fflags & 1u) == 0u) {
                    if ((fflags & 2u) != 0u) {
                        *EDIT(uint32_t, prim + 0x00u) = 8u;
                        *EDIT(uint8_t, prim + 0x0Bu) = 0x24u;
                        *EDIT(uint32_t, prim + 0x0Cu) = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
                        *EDIT(uint32_t, prim + 0x14u) = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);
                        *EDIT(uint32_t, prim + 0x1Cu) = *VIEW(uint32_t, B2_GTE_SXY2_ADDR);
                        if ((fflags & 8u) != 0u) {
                            *EDIT(uint32_t, prim + 0x08u) = *VIEW(uint32_t, tpage + 0x0Cu);
                        } else {
                            draw_load_normal_v(B2_GTE_V0_ADDR, ADDR_NORMAL_TABLE, *VIEW(uint8_t, face + 6u));
                            *EDIT(uint32_t, ADDR_GTE_RGB0_ADDR) = *VIEW(uint32_t, tpage + 0x0Cu);
                            *EDIT(int32_t, ADDR_GTE_IR0_ADDR) = *VIEW(int32_t, gt + 0x18u);
                            CALL(FN_GTE_NCDS);
                            *EDIT(uint32_t, prim + 0x08u) = *VIEW(uint32_t, ADDR_GTE_RGB0_ADDR);
                        }
                        *EDIT(uint8_t, prim + 0x08u) = (uint8_t)(((int32_t)(*VIEW(uint8_t, prim + 0x08u)) * (int32_t)r_scale) >> 8);
                        *EDIT(uint8_t, prim + 0x09u) = (uint8_t)(((int32_t)(*VIEW(uint8_t, prim + 0x09u)) * (int32_t)g_scale) >> 8);
                        *EDIT(uint8_t, prim + 0x0Au) = (uint8_t)(((int32_t)(*VIEW(uint8_t, prim + 0x0Au)) * (int32_t)b_scale) >> 8);
                        *EDIT(uint32_t, prim + 0x10u) = *VIEW(uint32_t, tpage + 0x00u);
                        *EDIT(uint32_t, prim + 0x18u) = *VIEW(uint32_t, tpage + 0x04u);
                        *EDIT(uint32_t, prim + 0x20u) = *VIEW(uint32_t, tpage + 0x08u);
                        *EDIT(uint8_t, prim + 0x0Bu) = *VIEW(uint8_t, prim + 0x0Bu) | 2u;
                        b2_dc_submit_prim(c, prim);
                        b2_ot_link(ot_slot, prim, 36u);
                        *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
                        prim += 36u;
                    } else {
                        *EDIT(uint32_t, prim + 0x00u) = 5u;
                        *EDIT(uint8_t, prim + 0x0Bu) = 0x20u;
                        *EDIT(uint32_t, prim + 0x0Cu) = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
                        *EDIT(uint32_t, prim + 0x10u) = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);
                        *EDIT(uint32_t, prim + 0x14u) = *VIEW(uint32_t, B2_GTE_SXY2_ADDR);
                        if ((fflags & 8u) != 0u) {
                            *EDIT(uint32_t, prim + 0x08u) = *VIEW(uint32_t, face + 0x08u);
                        } else {
                            draw_load_normal_v(B2_GTE_V0_ADDR, ADDR_NORMAL_TABLE, *VIEW(uint8_t, face + 6u));
                            *EDIT(uint32_t, ADDR_GTE_RGB0_ADDR) = *VIEW(uint32_t, face + 0x08u);
                            *EDIT(int32_t, ADDR_GTE_IR0_ADDR) = *VIEW(int32_t, gt + 0x18u);
                            CALL(FN_GTE_NCDS);
                            *EDIT(uint32_t, prim + 0x08u) = *VIEW(uint32_t, ADDR_GTE_RGB0_ADDR);
                        }
                        *EDIT(uint8_t, prim + 0x08u) = (uint8_t)(((int32_t)(*VIEW(uint8_t, prim + 0x08u)) * (int32_t)r_scale) >> 8);
                        *EDIT(uint8_t, prim + 0x09u) = (uint8_t)(((int32_t)(*VIEW(uint8_t, prim + 0x09u)) * (int32_t)g_scale) >> 8);
                        *EDIT(uint8_t, prim + 0x0Au) = (uint8_t)(((int32_t)(*VIEW(uint8_t, prim + 0x0Au)) * (int32_t)b_scale) >> 8);
                        b2_dc_submit_prim(c, prim);
                        b2_ot_link(ot_slot, prim, 24u);
                        *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
                        prim += 24u;
                    }
                } else if ((fflags & 2u) != 0u) {
                    *EDIT(uint32_t, prim + 0x00u) = 10u;
                    *EDIT(uint8_t, prim + 0x0Bu) = 0x34u;
                    *EDIT(uint32_t, prim + 0x0Cu) = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
                    *EDIT(uint32_t, prim + 0x18u) = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);
                    *EDIT(uint32_t, prim + 0x24u) = *VIEW(uint32_t, B2_GTE_SXY2_ADDR);
                    draw_load_normal_v(B2_GTE_V0_ADDR, ADDR_NORMAL_TABLE, *VIEW(uint8_t, face + 6u));
                    *EDIT(uint32_t, ADDR_GTE_RGB0_ADDR) = *VIEW(uint32_t, face + 0x08u);
                    *EDIT(int32_t, ADDR_GTE_IR0_ADDR) = *VIEW(int32_t, gt + 0x18u);
                    CALL(FN_GTE_NCDS);
                    *EDIT(uint32_t, prim + 0x08u) = *VIEW(uint32_t, ADDR_GTE_RGB0_ADDR);
                    *EDIT(uint32_t, prim + 0x10u) = *VIEW(uint32_t, tpage + 0x00u);
                    *EDIT(uint32_t, prim + 0x1Cu) = *VIEW(uint32_t, tpage + 0x04u);
                    *EDIT(uint32_t, prim + 0x28u) = *VIEW(uint32_t, tpage + 0x08u);
                    *EDIT(uint8_t, prim + 0x08u) = (uint8_t)(((int32_t)(*VIEW(uint8_t, prim + 0x08u)) * (int32_t)r_scale) >> 8);
                    *EDIT(uint8_t, prim + 0x09u) = (uint8_t)(((int32_t)(*VIEW(uint8_t, prim + 0x09u)) * (int32_t)g_scale) >> 8);
                    *EDIT(uint8_t, prim + 0x0Au) = (uint8_t)(((int32_t)(*VIEW(uint8_t, prim + 0x0Au)) * (int32_t)b_scale) >> 8);
                    *EDIT(uint8_t, prim + 0x14u) = (uint8_t)(((int32_t)(*VIEW(uint8_t, prim + 0x14u)) * (int32_t)r_scale) >> 8);
                    *EDIT(uint8_t, prim + 0x15u) = (uint8_t)(((int32_t)(*VIEW(uint8_t, prim + 0x15u)) * (int32_t)g_scale) >> 8);
                    *EDIT(uint8_t, prim + 0x16u) = (uint8_t)(((int32_t)(*VIEW(uint8_t, prim + 0x16u)) * (int32_t)b_scale) >> 8);
                    *EDIT(uint8_t, prim + 0x20u) = (uint8_t)(((int32_t)(*VIEW(uint8_t, prim + 0x20u)) * (int32_t)r_scale) >> 8);
                    *EDIT(uint8_t, prim + 0x21u) = (uint8_t)(((int32_t)(*VIEW(uint8_t, prim + 0x21u)) * (int32_t)g_scale) >> 8);
                    *EDIT(uint8_t, prim + 0x22u) = (uint8_t)(((int32_t)(*VIEW(uint8_t, prim + 0x22u)) * (int32_t)b_scale) >> 8);
                    *EDIT(uint8_t, prim + 0x0Bu) = *VIEW(uint8_t, prim + 0x0Bu) | 2u;
                    b2_dc_submit_prim(c, prim);
                    b2_ot_link(ot_slot, prim, 44u);
                    *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
                    prim += 44u;
                } else {
                    *EDIT(uint32_t, prim + 0x00u) = 7u;
                    *EDIT(uint8_t, prim + 0x0Bu) = 0x30u;
                    *EDIT(uint32_t, prim + 0x08u) = 0xE1000228u;
                    *EDIT(uint32_t, prim + 0x10u) = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
                    *EDIT(uint32_t, prim + 0x18u) = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);
                    *EDIT(uint32_t, prim + 0x20u) = *VIEW(uint32_t, B2_GTE_SXY2_ADDR);
                    *EDIT(uint8_t, prim + 0x0Fu) = *VIEW(uint8_t, prim + 0x0Fu) | 2u;
                    *EDIT(uint8_t, prim + 0x0Cu) = (uint8_t)(((int32_t)(*VIEW(uint8_t, prim + 0x0Cu)) * (int32_t)r_scale) >> 8);
                    *EDIT(uint8_t, prim + 0x0Du) = (uint8_t)(((int32_t)(*VIEW(uint8_t, prim + 0x0Du)) * (int32_t)g_scale) >> 8);
                    *EDIT(uint8_t, prim + 0x0Eu) = (uint8_t)(((int32_t)(*VIEW(uint8_t, prim + 0x0Eu)) * (int32_t)b_scale) >> 8);
                    *EDIT(uint8_t, prim + 0x14u) = (uint8_t)(((int32_t)(*VIEW(uint8_t, prim + 0x14u)) * (int32_t)r_scale) >> 8);
                    *EDIT(uint8_t, prim + 0x15u) = (uint8_t)(((int32_t)(*VIEW(uint8_t, prim + 0x15u)) * (int32_t)g_scale) >> 8);
                    *EDIT(uint8_t, prim + 0x16u) = (uint8_t)(((int32_t)(*VIEW(uint8_t, prim + 0x16u)) * (int32_t)b_scale) >> 8);
                    *EDIT(uint8_t, prim + 0x1Cu) = (uint8_t)(((int32_t)(*VIEW(uint8_t, prim + 0x1Cu)) * (int32_t)r_scale) >> 8);
                    *EDIT(uint8_t, prim + 0x1Du) = (uint8_t)(((int32_t)(*VIEW(uint8_t, prim + 0x1Du)) * (int32_t)g_scale) >> 8);
                    *EDIT(uint8_t, prim + 0x1Eu) = (uint8_t)(((int32_t)(*VIEW(uint8_t, prim + 0x1Eu)) * (int32_t)b_scale) >> 8);
                    b2_dc_submit_prim(c, prim);
                    b2_ot_link(ot_slot, prim, 36u);
                    *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
                    prim += 36u;
                }

                if ((fflags & 2u) == 0u) {
                    *EDIT(uint32_t, prim + 0x08u) = 0xE1000248u;
                    *EDIT(uint32_t, prim + 0x10u) = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
                    *EDIT(uint32_t, prim + 0x14u) = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);
                    *EDIT(uint32_t, prim + 0x18u) = *VIEW(uint32_t, B2_GTE_SXY2_ADDR);
                    *EDIT(uint8_t, prim + 0x0Cu) = (uint8_t)((r_scale & 0xFFu) >> 1);
                    *EDIT(uint8_t, prim + 0x0Du) = (uint8_t)((g_scale & 0xFFu) >> 1);
                    *EDIT(uint8_t, prim + 0x0Eu) = (uint8_t)((b_scale & 0xFFu) >> 1);
                    *EDIT(uint8_t, prim + 0x0Fu) = 0x22u;
                    b2_dc_submit_prim(c, prim);
                    b2_ot_link(ot_slot, prim, 28u);
                    *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
                    prim += 28u;
                } else {
                    *EDIT(uint32_t, prim + 0x00u) = 8u;
                    *EDIT(uint8_t, prim + 0x0Bu) = 0x24u;
                    *EDIT(uint32_t, prim + 0x0Cu) = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
                    *EDIT(uint32_t, prim + 0x14u) = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);
                    *EDIT(uint32_t, prim + 0x1Cu) = *VIEW(uint32_t, B2_GTE_SXY2_ADDR);
                    *EDIT(int16_t, prim + 0x22u) = (int16_t)(*VIEW(int8_t, tpage + 0x0Au));
                    *EDIT(uint32_t, prim + 0x10u) = *VIEW(uint32_t, tpage + 0x00u);
                    *EDIT(uint32_t, prim + 0x18u) = *VIEW(uint32_t, tpage + 0x04u);
                    *EDIT(uint32_t, prim + 0x20u) = *VIEW(uint32_t, tpage + 0x08u);
                    gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
                    uint32_t e_info = *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x60u) + 0xF4u);
                    *EDIT(int16_t, prim + 0x12u) = *VIEW(int16_t, e_info + 0x16u);
                    *EDIT(uint8_t, prim + 0x08u) = (uint8_t)((r_scale & 0xFFu) >> 1);
                    *EDIT(uint8_t, prim + 0x09u) = (uint8_t)((g_scale & 0xFFu) >> 1);
                    *EDIT(uint8_t, prim + 0x0Au) = (uint8_t)((b_scale & 0xFFu) >> 1);
                    *EDIT(uint8_t, prim + 0x0Bu) = *VIEW(uint8_t, prim + 0x0Bu) | 2u;
                    b2_dc_submit_prim(c, prim);
                    b2_ot_link(ot_slot, prim, 36u);
                    *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
                    prim += 36u;
                }
            }
        }
        face += 12u;
        if (face < face_end) SPEND(1240);
    }
    return prim;
}
PORT(8c078ba0) {
    uint32_t rs = *VIEW(uint32_t, c->r[15] + 0u);
    uint32_t gs = *VIEW(uint32_t, c->r[15] + 4u);
    uint32_t bs = *VIEW(uint32_t, c->r[15] + 8u);
    c->r[0] = draw_ghosted_model(c, c->r[4], c->r[5], c->r[6], c->r[7], rs, gs, bs);
}

/* Helper for 0x8C079980: invoke DRAW_FlatQuad2D (0x8C079640) */
static void draw_iris_quad(kr_ctx *c, uint32_t color_ptr, int32_t x0, int32_t y0,
                           int32_t x1, int32_t y1, int32_t x2, int32_t y2,
                           int32_t x3, int32_t y3, uint32_t primpool, uint32_t ot) {
    ON_STACK(28) {
        uint32_t sp = c->r[15];
        *EDIT(int32_t, sp + 0x00u) = y1;
        *EDIT(int32_t, sp + 0x04u) = x2;
        *EDIT(int32_t, sp + 0x08u) = y2;
        *EDIT(int32_t, sp + 0x0Cu) = x3;
        *EDIT(int32_t, sp + 0x10u) = y3;
        *EDIT(uint32_t, sp + 0x14u) = primpool;
        *EDIT(uint32_t, sp + 0x18u) = ot;
        c->r[4] = color_ptr;
        c->r[5] = (uint32_t)x0;
        c->r[6] = (uint32_t)y0;
        c->r[7] = (uint32_t)x1;
        CALL(0x8C079640u);
    }
}

/* 0x8C079980: DRAW_IrisWipe(radius, primpool, ot) */
static void draw_iris_wipe(kr_ctx *c, int16_t radius, uint32_t primpool, uint32_t ot) {
    ENTER(0x8C079980u);
    FRAME(488);

    int16_t edge_x[33], edge_y[33];
    int16_t cx[65], cy[65];

    for (int i = 0; i <= 32; i++) {
        edge_x[i] = (int16_t)(i * 20);
        edge_y[i] = (int16_t)(i * 15);
        if (i < 32) SPEND(18);
    }

    for (int i = 0; i <= 64; i++) {
        int32_t cv = b2_cos4096(2048 - i * 32);
        int32_t sv = -b2_sin4096(i * 32 + 1024);
        cx[i] = (int16_t)(((cv * (int32_t)radius * 2) >> 12) + 320);
        cy[i] = (int16_t)(((sv * (int32_t)radius * 2) >> 12) + 240);
        if (i < 64) SPEND(984);
    }

    for (int i = 0; i <= 31; i++) {
        uint32_t col = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR) + 0x180F0u;
        int a = (16 - i >= 0) ? (16 - i) : (i - 16);
        int b = (15 - i >= 0) ? (15 - i) : (i - 15);
        draw_iris_quad(c, col, edge_x[i], 0, edge_x[i + 1], 0,
                       cx[i + 16], cy[a], cx[i + 17], cy[b], primpool, ot);
        if (i < 31) SPEND(77);
    }

    for (int i = 0; i <= 31; i++) {
        uint32_t col = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR) + 0x180F0u;
        int a = (i - 16 >= 0) ? (80 - i) : (i + 48);
        int b = (i - 15 >= 0) ? (79 - i) : (i + 49);
        draw_iris_quad(c, col, cx[i + 16], cy[a], cx[i + 17], cy[b],
                       edge_x[i], 480, edge_x[i + 1], 480, primpool, ot);
        if (i < 31) SPEND(92);
    }

    for (int i = 0; i <= 31; i++) {
        uint32_t col = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR) + 0x180F0u;
        int a = (16 - i >= 0) ? (16 - i) : (i - 16);
        int b = (15 - i >= 0) ? (15 - i) : (i - 15);
        draw_iris_quad(c, col, 0, edge_y[i], cx[a], cy[i + 16],
                       0, edge_y[i + 1], cx[b], cy[i + 17], primpool, ot);
        if (i < 31) SPEND(78);
    }

    for (int i = 0; i <= 31; i++) {
        uint32_t col = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR) + 0x180F0u;
        int a = (i - 16 >= 0) ? (80 - i) : (i + 48);
        int b = (i - 15 >= 0) ? (79 - i) : (i + 49);
        draw_iris_quad(c, col, cx[a], cy[i + 16], 640, edge_y[i],
                       cx[b], cy[i + 17], 640, edge_y[i + 1], primpool, ot);
        if (i < 31) SPEND(75);
    }
}
PORT(8c079980) { draw_iris_wipe(c, (int16_t)c->r[4], c->r[5], c->r[6]); }

/* Helper for 0x8C07A6E0: invoke 0x8C066520 or 0x8C07A500 with 4 stack args */
static uint32_t draw_sky_call_band(kr_ctx *c, uint32_t fn, uint32_t r4, uint32_t r5,
                                   int32_t r6, int32_t r7, int32_t a0, int32_t a4,
                                   uint32_t a8, uint32_t aC) {
    uint32_t res = 0u;
    ON_STACK(16) {
        uint32_t sp = c->r[15];
        *EDIT(int32_t, sp + 0x00u) = a0;
        *EDIT(int32_t, sp + 0x04u) = a4;
        *EDIT(uint32_t, sp + 0x08u) = a8;
        *EDIT(uint32_t, sp + 0x0Cu) = aC;
        c->r[4] = r4;
        c->r[5] = r5;
        c->r[6] = (uint32_t)r6;
        c->r[7] = (uint32_t)r7;
        CALL(fn);
        res = c->r[0];
    }
    return res;
}

/* 0x8C07A6E0: DRAW_Sky(primpool, ot_base, viewports, num_viewports) */
static void draw_sky(kr_ctx *c, uint32_t primpool, uint32_t ot_base,
                     uint32_t viewports, int32_t num_viewports) {
    ENTER(0x8C07A6E0u);
    FRAME(92);

    uint32_t prim = *VIEW(uint32_t, primpool + 0x04u);
    int32_t roll_off = 0;

    for (int32_t i = 0; i < num_viewports; i++) {
        uint32_t vp = viewports + (uint32_t)(i * 208);
        c->r[4] = (uint32_t)i;
        CALL(FN_CAMERA_GET);
        uint32_t cam = c->r[0];

        if (prim < *VIEW(uint32_t, primpool + 0x08u) - 104u) {
            uint32_t gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
            int32_t ot_stride = (*VIEW(int32_t, gt + 0x28u) + 128) * 8;
            int32_t p_idx = (*VIEW(int32_t, ADDR_NUM_PLAYERS) - i) - 1;
            uint32_t ot = ot_base - (uint32_t)(p_idx * ot_stride);

            int32_t pitch, roll;
            if (i == 0 && (*VIEW(uint32_t, gt + 0x18034u) & 8u) != 0u) {
                pitch = *VIEW(int16_t, cam + 0xB0u);
                roll = *VIEW(int16_t, cam + 0xB2u);
            } else {
                pitch = *VIEW(int16_t, cam + 0x08u);
                roll = *VIEW(int16_t, cam + 0x0Au);
            }

            pitch = (pitch + 1024) & 4095;
            if (pitch > 2048) pitch = 4096 - pitch;

            int32_t half_h = (int32_t)(*VIEW(int16_t, vp + 0xC6u)) >> 1;
            int32_t focal = *VIEW(int32_t, cam + 0x78u);
            c->r[4] = (uint32_t)half_h;
            c->r[5] = (uint32_t)focal;
            CALL(FN_MATH_ATAN2);
            int32_t half_fov = (int32_t)c->r[0];

            c->r[4] = (uint32_t)(half_h * half_h + focal * focal);
            CALL(FN_MATH_SQRT);
            int32_t radius = (int32_t)c->r[0] >> 6;

            if (pitch - half_fov <= 1023 && pitch + half_fov > 1024) {
                int32_t s_val = b2_sin4096(pitch - 1024);
                c->r[4] = (uint32_t)(pitch + half_fov);
                CALL(0x8C07A5C0u);
                uint32_t col_top = c->r[0];
                int32_t horizon_y = ((s_val * radius) >> 12) + half_h;

                gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
                int32_t vp_x = *VIEW(int16_t, vp + 0xC0u);
                int32_t vp_y = *VIEW(int16_t, vp + 0xC2u);
                int32_t vp_w = *VIEW(int16_t, vp + 0xC4u);
                int32_t vp_h = *VIEW(int16_t, vp + 0xC6u);

                if (*VIEW(uint32_t, gt + 0x180E4u) != 0u) {
                    if (roll > 300) roll = 300;
                    if (roll < -300) roll = -300;
                    int32_t tan_q12 = b2_sdiv(c, b2_sin4096(roll) << 12, b2_cos4096(roll));
                    roll_off = ((tan_q12 * (vp_w / 2)) >> 12) >> 1;
                }

                uint32_t gt_sky = gt + 0x180BCu;
                if (*VIEW(uint32_t, gt + 0x180E4u) == 0u) {
                    prim = draw_sky_call_band(c, FN_DRAW_SKY_QUAD_FLAT, col_top,
                                              *VIEW(uint32_t, gt_sky + 0x1Cu), vp_x, vp_y,
                                              vp_y + horizon_y, vp_w, ot, prim);
                } else {
                    *EDIT(int32_t, ADDR_SCREEN_OFF_X) = vp_x;
                    *EDIT(int32_t, ADDR_SCREEN_OFF_Y) = vp_y;
                    *EDIT(uint32_t, ADDR_DC_VIEW_OFF_X) = draw_f32_bits((float)vp_x);
                    *EDIT(uint32_t, ADDR_DC_VIEW_OFF_Y) = draw_f32_bits((float)vp_y);
                    int32_t abs_roll = roll_off < 0 ? -roll_off : roll_off;
                    prim = draw_sky_call_band(c, 0x8C07A500u, col_top,
                                              *VIEW(uint32_t, gt_sky + 0x1Cu), -abs_roll, horizon_y,
                                              vp_w, (int32_t)ot, prim, (uint32_t)roll_off);
                }

                c->r[4] = (uint32_t)(pitch - half_fov);
                CALL(0x8C07A5C0u);
                uint32_t col_bot = c->r[0];

                gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
                gt_sky = gt + 0x180BCu;
                if (*VIEW(uint32_t, gt + 0x180E4u) == 0u) {
                    prim = draw_sky_call_band(c, FN_DRAW_SKY_QUAD_FLAT,
                                              *VIEW(uint32_t, gt_sky + 0x24u), col_bot,
                                              vp_x, horizon_y + vp_y,
                                              vp_y + vp_h, vp_w, ot, prim);
                } else {
                    *EDIT(int32_t, ADDR_SCREEN_OFF_X) = vp_x;
                    *EDIT(int32_t, ADDR_SCREEN_OFF_Y) = vp_y;
                    *EDIT(uint32_t, ADDR_DC_VIEW_OFF_X) = draw_f32_bits((float)vp_x);
                    *EDIT(uint32_t, ADDR_DC_VIEW_OFF_Y) = draw_f32_bits((float)vp_y);
                    int32_t abs_roll = roll_off < 0 ? -roll_off : roll_off;
                    prim = draw_sky_call_band(c, 0x8C07A500u,
                                              *VIEW(uint32_t, gt_sky + 0x24u), col_bot,
                                              horizon_y, vp_h + abs_roll,
                                              vp_w, (int32_t)ot, prim, (uint32_t)roll_off);
                }
                *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 2u;
            } else {
                c->r[4] = (uint32_t)(pitch + half_fov);
                CALL(0x8C07A5C0u);
                uint32_t col_top = c->r[0];

                c->r[4] = (uint32_t)(pitch - half_fov);
                CALL(0x8C07A5C0u);
                uint32_t col_bot = c->r[0];

                int32_t vp_x = *VIEW(int16_t, vp + 0xC0u);
                int32_t vp_y = *VIEW(int16_t, vp + 0xC2u);
                int32_t vp_w = *VIEW(int16_t, vp + 0xC4u);
                int32_t vp_h = *VIEW(int16_t, vp + 0xC6u);
                prim = draw_sky_call_band(c, FN_DRAW_SKY_QUAD_FLAT, col_top, col_bot,
                                          vp_x, vp_y, vp_h + vp_y, vp_w, ot, prim);
                *EDIT(uint32_t, primpool + 0u) = *VIEW(uint32_t, primpool + 0u) + 1u;
            }
        }
        if (i + 1 < num_viewports) SPEND(1195);
    }
    *EDIT(uint32_t, primpool + 0x04u) = prim;
}
PORT(8c07a6e0) { draw_sky(c, c->r[4], c->r[5], c->r[6], (int32_t)c->r[7]); }
