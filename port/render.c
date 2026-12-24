/* OpenMagicalRacingTour's port: collision queries and Kamui2 rendering pipeline.
 *
 * Covers BSP/triangle/box/sphere collision helpers (0x8C0C0C60..0x8C0C1D40) and
 * Kamui2 strip head setup, ordering-table submission, clip rects, 2D fades/quads,
 * and animated texture updates (0x8C0C1D60..0x8C0C6E80).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "mrt_port.h"

/* ---- Guest globals --------------------------------------------------------------------------- */

#define MRT_VBLANK_COUNT_ADDR       0x8C1238C0u
#define MRT_VIEWPORT_COUNT_ADDR     0x8C13D094u
#define MRT_TEX_TABLE_PTR_ADDR      0x8C14B700u
#define MRT_TEX_TABLE_COUNT_ADDR    0x8C14B704u
#define MRT_KAMUI_CTX_ADDR          0x8C14B714u
#define MRT_KAMUI_VBUF_DESC_ADDR    0x8C14B970u
#define MRT_RT_SURFACE0_ADDR        0x8C1769C0u
#define MRT_RT_SURFACE1_ADDR        0x8C176C1Cu

#define MRT_COL_LIST_ORDER0_ADDR    0x8C17884Cu /* int32_t[16] */
#define MRT_COL_LIST_ORDER1_ADDR    0x8C17888Cu /* int32_t[16] */
#define MRT_COL_LIST_ORDER2_ADDR    0x8C1788CCu /* int32_t[16] */

#define MRT_REN_SKIP_SUBMIT_ADDR    0x8C1789D0u
#define MRT_REN_DEBUG_TEX_ADDR      0x8C1789D4u
#define MRT_REN_NO_TRANS_CFG_ADDR   0x8C1789D8u
#define MRT_REN_SIMPLE_OT_ADDR      0x8C1789DCu
#define MRT_REN_NEED_INIT_ADDR      0x8C1789E0u
#define MRT_REN_FRAME_FLAG_ADDR     0x8C1789E4u
#define MRT_REN_IN_DR_ENV_ADDR      0x8C1789E8u
#define MRT_REN_SUB_SRC_BLEND_ADDR  0x8C1789ECu
#define MRT_REN_SUB_DST_BLEND_ADDR  0x8C1789F0u
#define MRT_REN_DEPTH_CMP_ADDR      0x8C1789F4u
#define MRT_REN_FLIP_UV_ADDR        0x8C1789F8u
#define MRT_REN_OPAQUE_ZW_ADDR      0x8C1789FCu
#define MRT_REN_TRANS_ZW_ADDR       0x8C178A00u
#define MRT_REN_CLIP_MODE_ADDR      0x8C178A04u
#define MRT_REN_MIPMAP_ADJ_ADDR     0x8C178A08u
#define MRT_REN_COLOR_CLAMP_ADDR    0x8C178A0Cu
#define MRT_REN_STRIP_LIST_ADDR     0x8C178A10u /* NULL-terminated uint32_t[] */
#define MRT_REN_U_LUT_PTR_ADDR      0x8C178A4Cu
#define MRT_REN_UV_BASE_PTR_ADDR    0x8C178A50u
#define MRT_REN_Z_BASE_ADDR         0x8C178A54u
#define MRT_REN_Z_STEP_ADDR         0x8C178A58u
#define MRT_REN_ERR_TEX_INIT_ADDR   0x8C178A5Cu
#define MRT_REN_CLIP_X0_ADDR        0x8C178AF4u
#define MRT_REN_CLIP_Y0_ADDR        0x8C178AF8u
#define MRT_REN_CLIP_X1_ADDR        0x8C178AFCu
#define MRT_REN_CLIP_Y1_ADDR        0x8C178B00u
#define MRT_REN_TILE_CLIP_ADDR      0x8C178B04u /* int32_t[4] */
#define MRT_REN_OT_SPLIT_ADDR       0x8C178B14u
#define MRT_REN_UV_LUT_ADDR         0x8C178B18u /* float[768] */

#define MRT_REN_CUR_STRIP_ADDR      0x8C198334u
#define MRT_REN_ERR_SURF_ADDR       0x8C198338u
#define MRT_REN_CUR_TEX_ADDR        0x8C198358u
#define MRT_REN_BLEND_MODE_ADDR     0x8C19835Cu
#define MRT_REN_ALPHA_BYTE_ADDR     0x8C198360u

/* Pre-built Kamui2 strip heads (64 bytes each) */
#define STRIP_UNTEX_OPAQUE          0x8C198364u
#define STRIP_UNTEX_TRANS0          0x8C1983A4u
#define STRIP_UNTEX_TRANS0_ALWAYS   0x8C1983E4u
#define STRIP_UNTEX_ADD             0x8C198424u
#define STRIP_UNTEX_SUB             0x8C198464u
#define STRIP_UNTEX_NOCULL          0x8C1984A4u
#define STRIP_TEX_OPAQUE            0x8C1984E4u
#define STRIP_TEX_PUNCHTHRU         0x8C198524u
#define STRIP_TEX_TRANS0            0x8C198564u
#define STRIP_TEX_ADD               0x8C1985A4u
#define STRIP_TEX_SUB               0x8C1985E4u
#define STRIP_TEX_TRANS0_FLIP       0x8C198624u
#define STRIP_TEX_ADD_FLIP          0x8C198664u
#define STRIP_TEX_OPAQUE_FLIP       0x8C1986A4u

#define MRT_REN_VBUF_PTR_ADDR       0x8C1986E4u
#define MRT_REN_V00_BUF0_ADDR       0x8C1986E8u /* KMVERTEX_00 (32 bytes) */
#define MRT_REN_V00_BUF1_ADDR       0x8C198708u
#define MRT_REN_V00_BUF2_ADDR       0x8C198728u
#define MRT_REN_V00_BUF3_ADDR       0x8C198748u
#define MRT_REN_V03_BUF0_ADDR       0x8C198768u /* KMVERTEX_03 (32 bytes) */
#define MRT_REN_V03_BUF1_ADDR       0x8C198788u
#define MRT_REN_V03_BUF2_ADDR       0x8C1987A8u
#define MRT_REN_V03_BUF3_ADDR       0x8C1987C8u
#define MRT_REN_CUR_Z_ADDR          0x8C1987E8u
#define MRT_REN_LAST_TEX_ID_ADDR    0x8C1987F0u
#define MRT_REN_RT_USED_ADDR        0x8C1987F4u
#define MRT_REN_RT_NEXT_VBL_ADDR    0x8C1987F8u
#define MRT_REN_BAD_PRIM_OP_ADDR    0x8C1987FCu

/* Collision & GTE scratch globals */
#define MRT_COL_SPHERE_WORK_ADDR    0x8C1A812Cu
#define MRT_COL_TRI_SCRATCH_ADDR    0x8C1A816Cu
#define MRT_COL_NORM_SCRATCH_ADDR   0x8C1A818Cu
#define MRT_COL_DOT_SCRATCH_ADDR    0x8C1A8194u
#define MRT_COL_HIT_POS_ADDR        0x8C1A81A0u
#define MRT_COL_BSP_SENTINEL_ADDR   0x8C1A81CCu
#define MRT_COL_BSP_STACK0_ADDR     0x8C1A81D0u
#define MRT_GTE_MAT_ADDR            0x8C1A89A0u
#define MRT_GTE_VEC_ADDR            0x8C1A89F8u
#define MRT_GTE_OUT_ADDR            0x8C1A8C90u

/* Rodata strings */
#define STR_ERROR_PVR               0x8C11C764u
#define STR_TEX_FMT                 0x8C11C770u
#define STR_UNKNOWN_TEX             0x8C11C774u

/* ---- External Kamui2 / libc / game routine addresses ----------------------------------------- */

#define LIB_KM_CHANGE_STRIP_TEX     0x8C010DE0u
#define LIB_KM_CHANGE_STRIP_CLIP    0x8C010E60u
#define LIB_KM_GEN_STRIP_HEAD03     0x8C012DE0u
#define LIB_KM_GEN_STRIP_HEAD05     0x8C0130E0u
#define LIB_KM_SET_REGION_CLIP      0x8C016280u
#define LIB_KM_START_VERTEX_STRIP   0x8C016360u
#define LIB_KM_SET_VERTEX           0x8C016540u
#define LIB_KM_SET_VERTEX_QUAD      0x8C0165C0u

#define LIB_MEMSET                  0x8C0E4870u
#define LIB_SPRINTF                 0x8C0E49D0u
#define LIB_SDIVSI3                 0x8C0E840Eu
#define LIB_UDIVSI3                 0x8C0E8448u

#define FN_GTE_MVMVA                0x8C05FFC0u
#define FN_DC_CLEAR_OT_PREP         0x8C062C80u
#define FN_SIGNAL_HANDLE            0x8C09C6A0u
#define FN_LOAD_PVR_SURFACE         0x8C0AE960u
#define FN_KAMUI_BEGIN_FRAME        0x8C0AF1C0u
#define FN_KAMUI_FLUSH_FRAME        0x8C0AF3E0u
#define FN_KAMUI_END_FRAME          0x8C0AF780u
#define FN_KAMUI_DEBUG_TEX          0x8C0AF920u
#define FN_COL_POINT_IN_TRI         0x8C0BEE20u
#define FN_COL_SPHERE_IN_TRI        0x8C0BEF20u
#define FN_COL_UNPACK_NORMAL        0x8C0BF000u
#define FN_COL_INTERSECT_PLANE      0x8C0BF1A0u
#define FN_COL_SEGMENT_BOX          0x8C0BF5A0u
#define FN_COL_CHECK_INSTANCE_MESH  0x8C0BFEA0u

/* ---- Private helpers ------------------------------------------------------------------------- */

static inline float ren_bits_to_float(uint32_t bits) {
    union { uint32_t u; float f; } cvt;
    cvt.u = bits;
    return cvt.f;
}

static inline void ren_memset(kr_ctx *c, uint32_t dst, uint32_t val, uint32_t len) {
    c->r[4] = dst;
    c->r[5] = val;
    c->r[6] = len;
    CALL(LIB_MEMSET);
}

static inline int32_t ren_sdiv(kr_ctx *c, int32_t num, int32_t den) {
    c->r[4] = (uint32_t)num;
    c->r[5] = (uint32_t)den;
    CALL(LIB_SDIVSI3);
    return (int32_t)c->fpul;
}

static inline uint32_t ren_udiv(kr_ctx *c, uint32_t num, uint32_t den) {
    c->r[4] = num;
    c->r[5] = den;
    CALL(LIB_UDIVSI3);
    return c->fpul;
}

static inline void ren_km_set_vertex(kr_ctx *c, uint32_t vbuf, uint32_t vptr,
                                     uint32_t vtype, uint32_t vsize) {
    c->r[4] = vbuf;
    c->r[5] = vptr;
    c->r[6] = vtype;
    c->r[7] = vsize;
    CALL(LIB_KM_SET_VERTEX);
}

/* ---- Collision queries & BSP/triangle helpers (0x8C0C0C60..0x8C0C1D40) ----------------------- */

/* 0x8C0C0C60: test segment AABB against instance bounding box and recurse into instance mesh */
static void col_check_instance_aabb(kr_ctx *c, uint32_t query, uint32_t inst) {
    ENTER(0x8c0c0c60u);
    FRAME(28);
    if (*VIEW(uint32_t, inst + 0x30u) == 0u) return;
    if ((*VIEW(uint32_t, query + 0x24u) & 0x80u) == 0u &&
        (*VIEW(uint32_t, inst + 0x10u) & 0x40u) != 0u) {
        return;
    }

    uint32_t p0 = *VIEW(uint32_t, query + 0x14u);
    uint32_t p1 = *VIEW(uint32_t, query + 0x18u);

    int32_t x0 = *VIEW(int16_t, p0);
    int32_t x1 = *VIEW(int16_t, p1);
    int32_t max_x = (x0 >= x1) ? x0 : x1;
    int32_t min_x = (x0 > x1) ? x1 : x0;
    int32_t bx = *VIEW(int32_t, inst + 0xC8u);
    int32_t rx = *VIEW(int16_t, inst + 0xD4u);
    int32_t hi_x = ((bx + rx) > max_x) ? max_x : (bx + rx);
    int32_t lo_x = ((bx - rx) >= min_x) ? (bx - rx) : min_x;
    if (hi_x < lo_x) return;

    int32_t y0 = *VIEW(int16_t, p0 + 2u);
    int32_t y1 = *VIEW(int16_t, p1 + 2u);
    int32_t max_y = (y0 >= y1) ? y0 : y1;
    int32_t min_y = (y0 > y1) ? y1 : y0;
    int32_t by = *VIEW(int32_t, inst + 0xCCu);
    int32_t ry = *VIEW(int16_t, inst + 0xD6u);
    int32_t hi_y = ((by + ry) > max_y) ? max_y : (by + ry);
    int32_t lo_y = ((by - ry) >= min_y) ? (by - ry) : min_y;
    if (hi_y < lo_y) return;

    int32_t z0 = *VIEW(int16_t, p0 + 4u);
    int32_t z1 = *VIEW(int16_t, p1 + 4u);
    int32_t max_z = (z0 >= z1) ? z0 : z1;
    int32_t min_z = (z0 > z1) ? z1 : z0;
    int32_t bz = *VIEW(int32_t, inst + 0xD0u);
    int32_t rz = *VIEW(int16_t, inst + 0xD8u);
    int32_t hi_z = ((bz + rz) > max_z) ? max_z : (bz + rz);
    int32_t lo_z = ((bz - rz) >= min_z) ? (bz - rz) : min_z;
    if (hi_z < lo_z) return;

    c->r[4] = query;
    c->r[5] = inst;
    CALL(FN_COL_CHECK_INSTANCE_MESH);
}
PORT(8c0c0c60) { col_check_instance_aabb(c, c->r[4], c->r[5]); }

static uint32_t col_check_segment_bsp_default(kr_ctx *c, uint32_t bsp, uint32_t p0,
                                              uint32_t p1, uint32_t inst);

/* 0x8C0C0D80: test collision segment against level BSP and instance bucket lists */
static void col_check_segment_scene(kr_ctx *c, uint32_t query, uint32_t level) {
    ENTER(0x8c0c0d80u);
    FRAME(32);
    uint32_t bsp = *VIEW(uint32_t, *VIEW(uint32_t, level + 0x60u));
    uint32_t inst_lists = *VIEW(uint32_t, level + 0x68u);

    if ((*VIEW(uint32_t, query + 0x24u) & 1u) != 0u) {
        uint32_t hit = col_check_segment_bsp_default(
            c, bsp,
            *VIEW(uint32_t, query + 0x14u),
            *VIEW(uint32_t, query + 0x18u),
            *VIEW(uint32_t, query + 0x28u));
        if (hit != 0u) {
            *EDIT(uint32_t, query + 0x00u) = 3u;
            *EDIT(uint32_t, query + 0x04u) = hit;
            *EDIT(uint32_t, query + 0x08u) = 0u;
            c->r[4] = (uint32_t)(int32_t)*VIEW(int16_t, hit + 8u);
            c->r[5] = *VIEW(uint32_t, bsp + 0x40u);
            c->r[6] = query + 0x0Cu;
            CALL(FN_COL_UNPACK_NORMAL);
        } else {
            *EDIT(uint32_t, query + 0x00u) = 0u;
            *EDIT(uint32_t, query + 0x04u) = 0u;
            *EDIT(uint32_t, query + 0x08u) = 0u;
            *EDIT(int16_t, query + 0x0Cu) = 0;
            *EDIT(int16_t, query + 0x0Eu) = 0;
            *EDIT(int16_t, query + 0x10u) = 0;
        }
    }

    uint32_t qflags = *VIEW(uint32_t, query + 0x24u);
    if ((qflags & 16u) != 0u) {
        if ((qflags & 2u) != 0u) {
            for (int32_t i = 0; i < 16; i++) {
                uint32_t bucket = (uint32_t)*VIEW(int32_t, MRT_COL_LIST_ORDER1_ADDR + ((uint32_t)i << 2));
                uint32_t inst = *VIEW(uint32_t, inst_lists + (bucket << 3) + 0x10u);
                while (inst != 0u) {
                    if ((*VIEW(uint32_t, inst + 0x10u) & 0x4000u) == 0u) {
                        uint32_t obj = *VIEW(uint32_t, inst + 0x1Cu);
                        if ((*VIEW(uint32_t, obj + 4u) & 16u) == 0u ||
                            (*VIEW(uint32_t, query + 0x24u) & 8u) == 0u) {
                            col_check_instance_aabb(c, query, inst);
                        }
                    }
                    inst = *VIEW(uint32_t, inst + 4u);
                    if (inst != 0u) SPEND(19);
                }
                if (i + 1 < 16) SPEND(35);
            }
            qflags = *VIEW(uint32_t, query + 0x24u);
        }
        if ((qflags & 4u) != 0u) {
            for (int32_t i = 0; i < 16; i++) {
                uint32_t bucket = (uint32_t)*VIEW(int32_t, MRT_COL_LIST_ORDER0_ADDR + ((uint32_t)i << 2));
                uint32_t inst = *VIEW(uint32_t, inst_lists + (bucket << 3) + 0x10u);
                while (inst != 0u) {
                    if ((*VIEW(uint32_t, inst + 0x10u) & 0x4000u) == 0u) {
                        uint32_t obj = *VIEW(uint32_t, inst + 0x1Cu);
                        if ((*VIEW(uint32_t, obj + 4u) & 16u) == 0u ||
                            (*VIEW(uint32_t, query + 0x24u) & 8u) == 0u) {
                            col_check_instance_aabb(c, query, inst);
                        }
                    }
                    inst = *VIEW(uint32_t, inst + 4u);
                    if (inst != 0u) SPEND(19);
                }
                if (i + 1 < 16) SPEND(35);
            }
        }
    } else if ((qflags & 4u) != 0u) {
        for (int32_t i = 0; i < 16; i++) {
            uint32_t bucket = (uint32_t)*VIEW(int32_t, MRT_COL_LIST_ORDER2_ADDR + ((uint32_t)i << 2));
            uint32_t inst = *VIEW(uint32_t, inst_lists + (bucket << 3) + 0x10u);
            while (inst != 0u) {
                if ((*VIEW(uint32_t, inst + 0x10u) & 0x2000u) == 0u) {
                    uint32_t obj = *VIEW(uint32_t, inst + 0x1Cu);
                    if ((*VIEW(uint32_t, obj + 4u) & 16u) == 0u ||
                        (*VIEW(uint32_t, query + 0x24u) & 8u) == 0u) {
                        col_check_instance_aabb(c, query, inst);
                    }
                }
                inst = *VIEW(uint32_t, inst + 4u);
                if (inst != 0u) SPEND(19);
            }
            if (i + 1 < 16) SPEND(35);
        }
    }
}
PORT(8c0c0d80) { col_check_segment_scene(c, c->r[4], c->r[5]); }

/* 0x8C0C0F60: test segment against a flat triangle list */
static uint32_t col_check_segment_tris(kr_ctx *c, uint32_t new_pos, uint32_t old_pos,
                                       uint32_t list, uint32_t mesh, uint32_t out_norm) {
    ENTER(0x8c0c0f60u);
    FRAME(80);
    uint32_t tri = *VIEW(uint32_t, list + 4u);
    uint32_t end = tri + *VIEW(uint32_t, list) * 12u;
    uint32_t best_hit = 0u;

    while (tri < end) {
        c->r[4] = (uint32_t)(int32_t)*VIEW(int16_t, tri + 8u);
        c->r[5] = *VIEW(uint32_t, mesh + 0x10u);
        c->r[6] = MRT_COL_NORM_SCRATCH_ADDR;
        CALL(FN_COL_UNPACK_NORMAL);
        uint32_t dom_axis = c->r[0];

        uint32_t verts = *VIEW(uint32_t, mesh + 8u);
        uint32_t v0 = verts + (uint32_t)((int32_t)*VIEW(int16_t, tri) << 3);

        int16_t vx = *VIEW(int16_t, v0);
        int16_t vy = *VIEW(int16_t, v0 + 2u);
        int16_t vz = *VIEW(int16_t, v0 + 4u);

        int16_t d0x = (int16_t)(*VIEW(int16_t, new_pos) - vx);
        int16_t d0y = (int16_t)(*VIEW(int16_t, new_pos + 2u) - vy);
        int16_t d0z = (int16_t)(*VIEW(int16_t, new_pos + 4u) - vz);
        int16_t d1x = (int16_t)(*VIEW(int16_t, old_pos) - vx);
        int16_t d1y = (int16_t)(*VIEW(int16_t, old_pos + 2u) - vy);
        int16_t d1z = (int16_t)(*VIEW(int16_t, old_pos + 4u) - vz);

        *EDIT(int16_t, MRT_COL_TRI_SCRATCH_ADDR + 0u) = d0x;
        *EDIT(int16_t, MRT_COL_TRI_SCRATCH_ADDR + 2u) = d0y;
        *EDIT(int16_t, MRT_COL_TRI_SCRATCH_ADDR + 4u) = d0z;
        *EDIT(int16_t, MRT_COL_TRI_SCRATCH_ADDR + 6u) = d1x;
        *EDIT(int16_t, MRT_COL_TRI_SCRATCH_ADDR + 8u) = d1y;
        *EDIT(int16_t, MRT_COL_TRI_SCRATCH_ADDR + 10u) = d1z;
        *EDIT(int16_t, MRT_COL_TRI_SCRATCH_ADDR + 12u) = vx;
        *EDIT(int16_t, MRT_COL_TRI_SCRATCH_ADDR + 14u) = vy;
        *EDIT(int16_t, MRT_COL_TRI_SCRATCH_ADDR + 16u) = vz;

        *EDIT(int16_t, MRT_GTE_MAT_ADDR + 0u) = d0x;
        *EDIT(int16_t, MRT_GTE_MAT_ADDR + 2u) = d0y;
        *EDIT(int16_t, MRT_GTE_MAT_ADDR + 4u) = d0z;
        *EDIT(int16_t, MRT_GTE_MAT_ADDR + 6u) = d1x;
        *EDIT(int16_t, MRT_GTE_MAT_ADDR + 8u) = d1y;
        *EDIT(int16_t, MRT_GTE_MAT_ADDR + 10u) = d1z;
        *EDIT(int16_t, MRT_GTE_MAT_ADDR + 12u) = vx;
        *EDIT(int16_t, MRT_GTE_MAT_ADDR + 14u) = vy;
        *EDIT(int16_t, MRT_GTE_MAT_ADDR + 16u) = vz;
        *EDIT(int16_t, MRT_GTE_VEC_ADDR + 0u) = *VIEW(int16_t, MRT_COL_NORM_SCRATCH_ADDR + 0u);
        *EDIT(int16_t, MRT_GTE_VEC_ADDR + 2u) = *VIEW(int16_t, MRT_COL_NORM_SCRATCH_ADDR + 2u);
        *EDIT(int16_t, MRT_GTE_VEC_ADDR + 4u) = *VIEW(int16_t, MRT_COL_NORM_SCRATCH_ADDR + 4u);

        CALL(FN_GTE_MVMVA);

        int32_t dot_new = *VIEW(int32_t, MRT_GTE_OUT_ADDR + 0u);
        int32_t dot_old = *VIEW(int32_t, MRT_GTE_OUT_ADDR + 4u);
        int32_t plane_d = *VIEW(int32_t, MRT_GTE_OUT_ADDR + 8u);
        *EDIT(int32_t, MRT_COL_DOT_SCRATCH_ADDR + 0u) = dot_new;
        *EDIT(int32_t, MRT_COL_DOT_SCRATCH_ADDR + 4u) = dot_old;
        *EDIT(int32_t, MRT_COL_DOT_SCRATCH_ADDR + 8u) = plane_d;

        if (dot_new < 0 && dot_new < dot_old && dot_old >= 0) {
            ON_STACK(4) {
                *EDIT(int32_t, c->r[15]) = plane_d;
                c->r[4] = MRT_COL_HIT_POS_ADDR;
                c->r[5] = old_pos;
                c->r[6] = new_pos;
                c->r[7] = MRT_COL_NORM_SCRATCH_ADDR;
                CALL(FN_COL_INTERSECT_PLANE);

                uint32_t verts2 = *VIEW(uint32_t, mesh + 8u);
                uint32_t v1 = verts2 + (uint32_t)((int32_t)*VIEW(int16_t, tri + 2u) << 3);
                uint32_t v2 = verts2 + (uint32_t)((int32_t)*VIEW(int16_t, tri + 4u) << 3);
                *EDIT(uint32_t, c->r[15]) = dom_axis;
                c->r[4] = v0;
                c->r[5] = v1;
                c->r[6] = v2;
                c->r[7] = MRT_COL_HIT_POS_ADDR;
                CALL(FN_COL_POINT_IN_TRI);
            }
            if (c->r[0] != 0u && (*VIEW(int16_t, tri + 6u) & 15) != 8) {
                *EDIT(uint32_t, new_pos + 0u) = *VIEW(uint32_t, MRT_COL_HIT_POS_ADDR + 0u);
                *EDIT(uint32_t, new_pos + 4u) = *VIEW(uint32_t, MRT_COL_HIT_POS_ADDR + 4u);
                *EDIT(int16_t, out_norm + 0u) = *VIEW(int16_t, MRT_COL_NORM_SCRATCH_ADDR + 0u);
                *EDIT(int16_t, out_norm + 2u) = *VIEW(int16_t, MRT_COL_NORM_SCRATCH_ADDR + 2u);
                *EDIT(int16_t, out_norm + 4u) = *VIEW(int16_t, MRT_COL_NORM_SCRATCH_ADDR + 4u);
                best_hit = tri;
            }
        }
        tri += 12u;
        if (tri < end) SPEND(192);
    }
    return best_hit;
}
PORT(8c0c0f60) {
    uint32_t out_norm = *VIEW(uint32_t, c->r[15]);
    c->r[0] = col_check_segment_tris(c, c->r[4], c->r[5], c->r[6], c->r[7], out_norm);
}

/* 0x8C0C11C0: test segment against a list of collision boxes (28 bytes each) */
static uint32_t col_check_segment_boxes(kr_ctx *c, uint32_t new_pos, uint32_t old_pos,
                                        uint32_t list, uint32_t out_norm) {
    ENTER(0x8c0c11c0u);
    FRAME(96);
    uint32_t hit_pos_buf = IN_FRAME(0);
    uint32_t tmp1_buf = IN_FRAME(8);
    uint32_t hit_norm_buf = IN_FRAME(16);
    uint32_t tmp2_buf = IN_FRAME(24);

    uint32_t box = *VIEW(uint32_t, list + 0x14u);
    uint32_t end = box + *VIEW(uint32_t, list + 0x10u) * 28u;
    uint32_t best_hit = 0u;

    while (box < end) {
        if ((*VIEW(int16_t, box) & 0x2000) != 0) {
            uint8_t kind = *VIEW(uint8_t, box + 3u);
            if (kind <= 2u || (uint8_t)(kind - 3u) <= 2u || kind == 9u) {
                uint32_t hit;
                ON_STACK(12) {
                    uint32_t *sp = EDIT(uint32_t, c->r[15]);
                    sp[0] = new_pos;
                    sp[1] = old_pos;
                    sp[2] = box;
                    c->r[4] = hit_pos_buf;
                    c->r[5] = hit_norm_buf;
                    c->r[6] = tmp1_buf;
                    c->r[7] = tmp2_buf;
                    CALL(FN_COL_SEGMENT_BOX);
                    hit = c->r[0];
                }
                if (hit != 0u) {
                    *EDIT(int16_t, new_pos + 0u) = *VIEW(int16_t, hit_pos_buf + 0u);
                    *EDIT(int16_t, new_pos + 2u) = *VIEW(int16_t, hit_pos_buf + 2u);
                    *EDIT(int16_t, new_pos + 4u) = *VIEW(int16_t, hit_pos_buf + 4u);
                    *EDIT(int16_t, out_norm + 0u) = *VIEW(int16_t, hit_norm_buf + 0u);
                    *EDIT(int16_t, out_norm + 2u) = *VIEW(int16_t, hit_norm_buf + 2u);
                    *EDIT(int16_t, out_norm + 4u) = *VIEW(int16_t, hit_norm_buf + 4u);
                    best_hit = box;
                }
            }
        }
        box += 28u;
        if (box < end) SPEND(65);
    }
    return best_hit;
}
PORT(8c0c11c0) { c->r[0] = col_check_segment_boxes(c, c->r[4], c->r[5], c->r[6], c->r[7]); }

/* 0x8C0C1D00: return base collision polygon ignore bitmask for an instance */
static uint32_t col_get_ignore_mask(kr_ctx *c, uint32_t inst) {
    ENTER(0x8c0c1d00u);
    if (inst != 0u && (*VIEW(uint32_t, inst + 0x14u) & 32u) != 0u) {
        return 0xFFFFFFF7u;
    }
    return 0x01000308u;
}
PORT(8c0c1d00) { c->r[0] = col_get_ignore_mask(c, c->r[4]); }

/* 0x8C0C1D40: empty collision stub */
static void col_noop(kr_ctx *c) {
    ENTER(0x8c0c1d40u);
}
PORT(8c0c1d40) { col_noop(c); }

/* 0x8C0C12C0: return extended collision ignore bitmask (adds bits 0x2020) */
static uint32_t col_get_ignore_mask_ext(kr_ctx *c, uint32_t inst) {
    ENTER(0x8c0c12c0u);
    FRAME(8);
    return col_get_ignore_mask(c, inst) | 0x2020u;
}
PORT(8c0c12c0) { c->r[0] = col_get_ignore_mask_ext(c, c->r[4]); }

/* 0x8C0C13A0: traverse BSP tree and find closest segment-triangle collision */
static uint32_t col_check_segment_bsp(kr_ctx *c, uint32_t bsp, uint32_t new_pos, uint32_t old_pos,
                                      uint32_t front_face, uint32_t inst, uint32_t ignore_mask) {
    ENTER(0x8c0c13a0u);
    FRAME(76);
    uint32_t best_hit = 0u;
    *EDIT(uint32_t, MRT_COL_BSP_SENTINEL_ADDR) = MRT_COL_BSP_SENTINEL_ADDR;
    uint32_t sp_ptr = MRT_COL_BSP_STACK0_ADDR;
    uint32_t node = *VIEW(uint32_t, bsp);
    *EDIT(uint32_t, sp_ptr) = node;

    if (node == sp_ptr) return 0u;

    for (;;) {
        sp_ptr -= 4u;
        if ((*VIEW(int8_t, node + 0x0Cu) & 2) != 0) {
            /* Leaf node: test triangle list */
            int32_t count = (int32_t)*VIEW(uint8_t, node + 0x0Du);
            uint32_t tri = *VIEW(uint32_t, node + 0x10u);
            for (int32_t i = 0; i < count; i++) {
                uint32_t tflags = (uint32_t)(int32_t)*VIEW(int16_t, tri + 6u);
                if (((1u << (tflags & 31u)) & ignore_mask) == 0u) {
                    c->r[4] = (uint32_t)(int32_t)*VIEW(int16_t, tri + 8u);
                    c->r[5] = *VIEW(uint32_t, bsp + 0x40u);
                    c->r[6] = MRT_COL_NORM_SCRATCH_ADDR;
                    CALL(FN_COL_UNPACK_NORMAL);
                    uint32_t dom_axis = c->r[0];

                    uint32_t verts = *VIEW(uint32_t, bsp + 0x30u);
                    uint32_t v0 = verts + ((uint32_t)*VIEW(uint16_t, tri) << 3);

                    int16_t vx = *VIEW(int16_t, v0);
                    int16_t vy = *VIEW(int16_t, v0 + 2u);
                    int16_t vz = *VIEW(int16_t, v0 + 4u);

                    int16_t d0x = (int16_t)(*VIEW(int16_t, new_pos) - vx);
                    int16_t d0y = (int16_t)(*VIEW(int16_t, new_pos + 2u) - vy);
                    int16_t d0z = (int16_t)(*VIEW(int16_t, new_pos + 4u) - vz);
                    int16_t d1x = (int16_t)(*VIEW(int16_t, old_pos) - vx);
                    int16_t d1y = (int16_t)(*VIEW(int16_t, old_pos + 2u) - vy);
                    int16_t d1z = (int16_t)(*VIEW(int16_t, old_pos + 4u) - vz);

                    *EDIT(int16_t, MRT_COL_TRI_SCRATCH_ADDR + 0u) = d0x;
                    *EDIT(int16_t, MRT_COL_TRI_SCRATCH_ADDR + 2u) = d0y;
                    *EDIT(int16_t, MRT_COL_TRI_SCRATCH_ADDR + 4u) = d0z;
                    *EDIT(int16_t, MRT_COL_TRI_SCRATCH_ADDR + 6u) = d1x;
                    *EDIT(int16_t, MRT_COL_TRI_SCRATCH_ADDR + 8u) = d1y;
                    *EDIT(int16_t, MRT_COL_TRI_SCRATCH_ADDR + 10u) = d1z;
                    *EDIT(int16_t, MRT_COL_TRI_SCRATCH_ADDR + 12u) = vx;
                    *EDIT(int16_t, MRT_COL_TRI_SCRATCH_ADDR + 14u) = vy;
                    *EDIT(int16_t, MRT_COL_TRI_SCRATCH_ADDR + 16u) = vz;

                    *EDIT(int16_t, MRT_GTE_MAT_ADDR + 0u) = d0x;
                    *EDIT(int16_t, MRT_GTE_MAT_ADDR + 2u) = d0y;
                    *EDIT(int16_t, MRT_GTE_MAT_ADDR + 4u) = d0z;
                    *EDIT(int16_t, MRT_GTE_MAT_ADDR + 6u) = d1x;
                    *EDIT(int16_t, MRT_GTE_MAT_ADDR + 8u) = d1y;
                    *EDIT(int16_t, MRT_GTE_MAT_ADDR + 10u) = d1z;
                    *EDIT(int16_t, MRT_GTE_MAT_ADDR + 12u) = vx;
                    *EDIT(int16_t, MRT_GTE_MAT_ADDR + 14u) = vy;
                    *EDIT(int16_t, MRT_GTE_MAT_ADDR + 16u) = vz;
                    *EDIT(int16_t, MRT_GTE_VEC_ADDR + 0u) = *VIEW(int16_t, MRT_COL_NORM_SCRATCH_ADDR + 0u);
                    *EDIT(int16_t, MRT_GTE_VEC_ADDR + 2u) = *VIEW(int16_t, MRT_COL_NORM_SCRATCH_ADDR + 2u);
                    *EDIT(int16_t, MRT_GTE_VEC_ADDR + 4u) = *VIEW(int16_t, MRT_COL_NORM_SCRATCH_ADDR + 4u);

                    CALL(FN_GTE_MVMVA);

                    int32_t dot_new = *VIEW(int32_t, MRT_GTE_OUT_ADDR + 0u);
                    int32_t dot_old = *VIEW(int32_t, MRT_GTE_OUT_ADDR + 4u);
                    int32_t plane_d = *VIEW(int32_t, MRT_GTE_OUT_ADDR + 8u);
                    *EDIT(int32_t, MRT_COL_DOT_SCRATCH_ADDR + 0u) = dot_new;
                    *EDIT(int32_t, MRT_COL_DOT_SCRATCH_ADDR + 4u) = dot_old;
                    *EDIT(int32_t, MRT_COL_DOT_SCRATCH_ADDR + 8u) = plane_d;

                    int32_t crossed = (front_face != 0u)
                        ? (dot_new <= 0 && dot_old >= 0)
                        : (dot_new >= 0 && dot_old <= 0);
                    if (crossed) {
                        uint32_t plane_ok;
                        ON_STACK(4) {
                            *EDIT(int32_t, c->r[15]) = plane_d;
                            c->r[4] = MRT_COL_HIT_POS_ADDR;
                            c->r[5] = old_pos;
                            c->r[6] = new_pos;
                            c->r[7] = MRT_COL_NORM_SCRATCH_ADDR;
                            CALL(FN_COL_INTERSECT_PLANE);
                            plane_ok = c->r[0];
                        }
                        if (plane_ok != 0u) {
                            uint32_t in_tri;
                            ON_STACK(4) {
                                uint32_t verts2 = *VIEW(uint32_t, bsp + 0x30u);
                                uint32_t v1 = verts2 + ((uint32_t)*VIEW(uint16_t, tri + 2u) << 3);
                                uint32_t v2 = verts2 + ((uint32_t)*VIEW(uint16_t, tri + 4u) << 3);
                                *EDIT(uint32_t, c->r[15]) = dom_axis;
                                c->r[4] = v0;
                                c->r[5] = v1;
                                c->r[6] = v2;
                                c->r[7] = MRT_COL_HIT_POS_ADDR;
                                CALL(FN_COL_POINT_IN_TRI);
                                in_tri = c->r[0];
                            }
                            if (in_tri != 0u) {
                                int16_t f = *VIEW(int16_t, tri + 6u);
                                if ((f & 1) != 0 && inst != 0u && (f & 14) == 10 &&
                                    *VIEW(int16_t, tri + 10u) >= 0) {
                                    if (*VIEW(int16_t, inst + 0x5Cu) - 8 <
                                        *VIEW(int16_t, MRT_COL_HIT_POS_ADDR + 4u)) {
                                        int32_t sig_idx = *VIEW(int16_t, tri + 10u);
                                        uint32_t sig_tbl = *VIEW(uint32_t, bsp + 0x3Cu);
                                        uint32_t sig = *VIEW(uint32_t, sig_tbl + (uint32_t)(sig_idx << 2));
                                        c->r[4] = inst;
                                        c->r[5] = sig + 4u;
                                        CALL(FN_SIGNAL_HANDLE);
                                    }
                                } else {
                                    *EDIT(uint32_t, new_pos + 0u) = *VIEW(uint32_t, MRT_COL_HIT_POS_ADDR + 0u);
                                    *EDIT(uint32_t, new_pos + 4u) = *VIEW(uint32_t, MRT_COL_HIT_POS_ADDR + 4u);
                                    best_hit = tri;
                                    /* Skip coplanar continuation triangles marked with 0x8000 */
                                    uint32_t next_tri = tri + 12u;
                                    while (i < count && (*VIEW(int16_t, next_tri + 6u) & 0x8000) != 0) {
                                        i++;
                                        next_tri += 12u;
                                        if (i < count) SPEND(12);
                                    }
                                    tri = next_tri - 12u;
                                }
                            }
                            goto next_leaf_tri;
                        }
                    }
                    /* Skip coplanar continuation triangles when plane was not crossed */
                    {
                        uint32_t next_tri = tri + 12u;
                        while (i < count && (*VIEW(int16_t, next_tri + 6u) & 0x8000) != 0) {
                            i++;
                            next_tri += 12u;
                            if (i < count) SPEND(12);
                        }
                        tri = next_tri - 12u;
                    }
                }
next_leaf_tri:
                tri += 12u;
                if (i + 1 < count) SPEND(311);
            }
        } else {
            /* Interior BSP node: test child bounding boxes against segment */
            uint32_t child0 = *VIEW(uint32_t, node + 0x10u);
            uint32_t child1 = *VIEW(uint32_t, node + 0x14u);

            int16_t nx = *VIEW(int16_t, new_pos), ox = *VIEW(int16_t, old_pos);
            int16_t ny = *VIEW(int16_t, new_pos + 2u), oy = *VIEW(int16_t, old_pos + 2u);
            int16_t nz = *VIEW(int16_t, new_pos + 4u), oz = *VIEW(int16_t, old_pos + 4u);

            if ((nx <= *VIEW(int16_t, child0 + 6u) || ox <= *VIEW(int16_t, child0 + 6u)) &&
                (nx >= *VIEW(int16_t, child0 + 0u) || ox >= *VIEW(int16_t, child0 + 0u)) &&
                (ny <= *VIEW(int16_t, child0 + 8u) || oy <= *VIEW(int16_t, child0 + 8u)) &&
                (ny >= *VIEW(int16_t, child0 + 2u) || oy >= *VIEW(int16_t, child0 + 2u)) &&
                (nz <= *VIEW(int16_t, child0 + 10u) || oz <= *VIEW(int16_t, child0 + 10u)) &&
                (nz >= *VIEW(int16_t, child0 + 4u) || oz >= *VIEW(int16_t, child0 + 4u))) {
                sp_ptr += 4u;
                *EDIT(uint32_t, sp_ptr) = child0;
            }
            if ((nx <= *VIEW(int16_t, child1 + 6u) || ox <= *VIEW(int16_t, child1 + 6u)) &&
                (nx >= *VIEW(int16_t, child1 + 0u) || ox >= *VIEW(int16_t, child1 + 0u)) &&
                (ny <= *VIEW(int16_t, child1 + 8u) || oy <= *VIEW(int16_t, child1 + 8u)) &&
                (ny >= *VIEW(int16_t, child1 + 2u) || oy >= *VIEW(int16_t, child1 + 2u)) &&
                (nz <= *VIEW(int16_t, child1 + 10u) || oz <= *VIEW(int16_t, child1 + 10u)) &&
                (nz >= *VIEW(int16_t, child1 + 4u) || oz >= *VIEW(int16_t, child1 + 4u))) {
                sp_ptr += 4u;
                *EDIT(uint32_t, sp_ptr) = child1;
            }
        }

        node = *VIEW(uint32_t, sp_ptr);
        if (node == sp_ptr) break;
        SPEND(525);
    }
    return best_hit;
}
PORT(8c0c13a0) {
    const uint32_t *args = VIEW(uint32_t, c->r[15]);
    c->r[0] = col_check_segment_bsp(c, c->r[4], c->r[5], c->r[6], c->r[7], args[0], args[1]);
}

/* 0x8C0C1300: test front-face segment against BSP tree with default ignore mask */
static uint32_t col_check_segment_bsp_default(kr_ctx *c, uint32_t bsp, uint32_t p0,
                                              uint32_t p1, uint32_t inst) {
    ENTER(0x8c0c1300u);
    FRAME(36);
    uint32_t mask = col_get_ignore_mask_ext(c, inst);
    uint32_t hit;
    ON_STACK(12) {
        hit = col_check_segment_bsp(c, bsp, p0, p1, 1u, inst, mask);
    }
    return hit;
}
PORT(8c0c1300) { c->r[0] = col_check_segment_bsp_default(c, c->r[4], c->r[5], c->r[6], c->r[7]); }

/* 0x8C0C1820: swept sphere-vs-triangle collision test */
static int32_t col_check_sphere_tri(kr_ctx *c, uint32_t work) {
    ENTER(0x8c0c1820u);
    FRAME(72);
    uint32_t tri = *VIEW(uint32_t, work + 0x20u);
    uint32_t verts = *VIEW(uint32_t, work + 0x28u);

    if (*VIEW(uint32_t, work + 0xB4u) == 0u && (*VIEW(int16_t, tri + 6u) & 512) != 0) {
        *EDIT(uint32_t, work + 0x98u) = *VIEW(uint32_t, work + 0xA0u);
        *EDIT(uint32_t, work + 0x9Cu) = *VIEW(uint32_t, work + 0xA4u);
        *EDIT(uint32_t, work + 0xA0u) = *VIEW(uint32_t, work + 0xA8u);
        *EDIT(uint32_t, work + 0xA4u) = *VIEW(uint32_t, work + 0xACu);
        uint32_t v2 = verts + (uint32_t)((int32_t)*VIEW(int16_t, tri + 4u) << 3);
        *EDIT(uint32_t, work + 0xA8u) = *VIEW(uint32_t, v2 + 0u);
        *EDIT(uint32_t, work + 0xACu) = *VIEW(uint32_t, v2 + 4u);
    } else {
        uint32_t v0 = verts + (uint32_t)((int32_t)*VIEW(int16_t, tri + 0u) << 3);
        uint32_t v1 = verts + (uint32_t)((int32_t)*VIEW(int16_t, tri + 2u) << 3);
        uint32_t v2 = verts + (uint32_t)((int32_t)*VIEW(int16_t, tri + 4u) << 3);
        *EDIT(uint32_t, work + 0x98u) = *VIEW(uint32_t, v0 + 0u);
        *EDIT(uint32_t, work + 0x9Cu) = *VIEW(uint32_t, v0 + 4u);
        *EDIT(uint32_t, work + 0xA0u) = *VIEW(uint32_t, v1 + 0u);
        *EDIT(uint32_t, work + 0xA4u) = *VIEW(uint32_t, v1 + 4u);
        *EDIT(uint32_t, work + 0xA8u) = *VIEW(uint32_t, v2 + 0u);
        *EDIT(uint32_t, work + 0xACu) = *VIEW(uint32_t, v2 + 4u);
        *EDIT(uint32_t, work + 0xB4u) = 0u;
    }

    int16_t v0x = *VIEW(int16_t, work + 0x98u);
    int16_t v0y = *VIEW(int16_t, work + 0x9Au);
    int16_t v0z = *VIEW(int16_t, work + 0x9Cu);
    *EDIT(int16_t, work + 0x5Cu) = (int16_t)(*VIEW(int16_t, work + 0u) - v0x);
    *EDIT(int16_t, work + 0x5Eu) = (int16_t)(*VIEW(int16_t, work + 2u) - v0y);
    *EDIT(int16_t, work + 0x60u) = (int16_t)(*VIEW(int16_t, work + 4u) - v0z);
    *EDIT(int16_t, work + 0x62u) = (int16_t)(*VIEW(int16_t, work + 8u) - v0x);
    *EDIT(int16_t, work + 0x64u) = (int16_t)(*VIEW(int16_t, work + 10u) - v0y);
    *EDIT(int16_t, work + 0x66u) = (int16_t)(*VIEW(int16_t, work + 12u) - v0z);

    if ((*VIEW(int16_t, tri + 6u) & 0x8000) == 0) {
        c->r[4] = (uint32_t)(int32_t)*VIEW(int16_t, tri + 8u);
        c->r[5] = *VIEW(uint32_t, work + 0x24u);
        c->r[6] = work + 0x90u;
        CALL(FN_COL_UNPACK_NORMAL);
        *EDIT(uint32_t, work + 0xB0u) = c->r[0];
    }

    *EDIT(int16_t, MRT_GTE_MAT_ADDR + 0u) = *VIEW(int16_t, work + 0x5Cu);
    *EDIT(int16_t, MRT_GTE_MAT_ADDR + 2u) = *VIEW(int16_t, work + 0x5Eu);
    *EDIT(int16_t, MRT_GTE_MAT_ADDR + 4u) = *VIEW(int16_t, work + 0x60u);
    *EDIT(int16_t, MRT_GTE_MAT_ADDR + 6u) = *VIEW(int16_t, work + 0x62u);
    *EDIT(int16_t, MRT_GTE_MAT_ADDR + 8u) = *VIEW(int16_t, work + 0x64u);
    *EDIT(int16_t, MRT_GTE_MAT_ADDR + 10u) = *VIEW(int16_t, work + 0x66u);
    *EDIT(int16_t, MRT_GTE_MAT_ADDR + 12u) = *VIEW(int16_t, work + 0x68u);
    *EDIT(int16_t, MRT_GTE_MAT_ADDR + 14u) = *VIEW(int16_t, work + 0x6Au);
    *EDIT(int16_t, MRT_GTE_MAT_ADDR + 16u) = *VIEW(int16_t, work + 0x6Cu);
    *EDIT(int16_t, MRT_GTE_VEC_ADDR + 0u) = *VIEW(int16_t, work + 0x90u);
    *EDIT(int16_t, MRT_GTE_VEC_ADDR + 2u) = *VIEW(int16_t, work + 0x92u);
    *EDIT(int16_t, MRT_GTE_VEC_ADDR + 4u) = *VIEW(int16_t, work + 0x94u);

    CALL(FN_GTE_MVMVA);

    int32_t d_new = *VIEW(int32_t, MRT_GTE_OUT_ADDR + 0u);
    int32_t d_old = *VIEW(int32_t, MRT_GTE_OUT_ADDR + 4u);
    int32_t d_aux = *VIEW(int32_t, MRT_GTE_OUT_ADDR + 8u);
    *EDIT(int32_t, work + 0x7Cu) = d_new;
    *EDIT(int32_t, work + 0x80u) = d_old;
    *EDIT(int32_t, work + 0x84u) = d_aux;

    int32_t radius = (int32_t)*VIEW(uint16_t, work + 6u);
    if (d_old > 0 || d_new <= 0) {
        if (d_new < radius && d_new != d_old) {
            if (d_new < 0 && d_old <= 0) return 0;

            int32_t t_hit = 0;
            if (d_new >= 0) {
                *EDIT(int16_t, work + 0x88u) =
                    (int16_t)(*VIEW(int16_t, work + 0u) - (((int32_t)*VIEW(int16_t, work + 0x90u) * d_new + 2048) >> 12));
                *EDIT(int16_t, work + 0x8Au) =
                    (int16_t)(*VIEW(int16_t, work + 2u) - (((int32_t)*VIEW(int16_t, work + 0x92u) * d_new + 2048) >> 12));
                *EDIT(int16_t, work + 0x8Cu) =
                    (int16_t)(*VIEW(int16_t, work + 4u) - (((int32_t)*VIEW(int16_t, work + 0x94u) * d_new + 2048) >> 12));
            } else {
                t_hit = ren_sdiv(c, d_old << 12, d_old - d_new);
                *EDIT(int16_t, work + 0x88u) =
                    (int16_t)((((int32_t)*VIEW(int16_t, work + 0x18u) * t_hit + 2048) >> 12) + *VIEW(int16_t, work + 8u));
                *EDIT(int16_t, work + 0x8Au) =
                    (int16_t)((((int32_t)*VIEW(int16_t, work + 0x1Au) * t_hit + 2048) >> 12) + *VIEW(int16_t, work + 10u));
                *EDIT(int16_t, work + 0x8Cu) =
                    (int16_t)((((int32_t)*VIEW(int16_t, work + 0x1Cu) * t_hit + 2048) >> 12) + *VIEW(int16_t, work + 12u));
            }

            c->r[4] = work;
            CALL(FN_COL_SPHERE_IN_TRI);
            if (c->r[0] != 0u) {
                int16_t tflags = *VIEW(int16_t, tri + 6u);
                if ((tflags & 1) != 0 && (tflags & 14) == 4) {
                    if (d_new <= 0 && d_old >= 0) return 1;
                    return 0;
                }
                if (d_new >= 0) {
                    t_hit = ren_sdiv(c, d_old << 12, d_old - d_new);
                }
                if (t_hit < *VIEW(int32_t, work + 0x48u)) {
                    *EDIT(int32_t, work + 0x48u) = t_hit;
                    *EDIT(int32_t, work + 0x44u) = radius - d_new;
                    *EDIT(int16_t, work + 0x4Cu) = *VIEW(int16_t, work + 0x90u);
                    *EDIT(int16_t, work + 0x4Eu) = *VIEW(int16_t, work + 0x92u);
                    *EDIT(int16_t, work + 0x50u) = *VIEW(int16_t, work + 0x94u);
                    return 1;
                }
            }
        }
    }

    if ((d_old > radius && d_new > radius) || d_new > d_old) {
        return -1;
    }
    return 0;
}
PORT(8c0c1820) { c->r[0] = (uint32_t)col_check_sphere_tri(c, c->r[4]); }

/* 0x8C0C1C00: wrapper calling col_check_sphere_tri on global scratch buffer and pushing out */
static int32_t col_check_sphere_tri_wrapper(kr_ctx *c, uint32_t new_pos, uint32_t old_pos,
                                            uint32_t tri_info) {
    ENTER(0x8c0c1c00u);
    FRAME(24);
    uint32_t w = MRT_COL_SPHERE_WORK_ADDR;
    *EDIT(int16_t, w + 0x18u) = (int16_t)(*VIEW(int16_t, w + 0u) - *VIEW(int16_t, w + 8u));
    *EDIT(int16_t, w + 0x1Au) = (int16_t)(*VIEW(int16_t, w + 2u) - *VIEW(int16_t, w + 10u));
    *EDIT(int16_t, w + 0x1Cu) = (int16_t)(*VIEW(int16_t, w + 4u) - *VIEW(int16_t, w + 12u));

    *EDIT(int16_t, w + 0u) = *VIEW(int16_t, new_pos + 0u);
    *EDIT(int16_t, w + 2u) = *VIEW(int16_t, new_pos + 2u);
    *EDIT(int16_t, w + 4u) = *VIEW(int16_t, new_pos + 4u);
    *EDIT(int16_t, w + 6u) = *VIEW(int16_t, new_pos + 6u);
    *EDIT(int16_t, w + 8u) = *VIEW(int16_t, old_pos + 0u);
    *EDIT(int16_t, w + 10u) = *VIEW(int16_t, old_pos + 2u);
    *EDIT(int16_t, w + 12u) = *VIEW(int16_t, old_pos + 4u);
    *EDIT(int16_t, w + 14u) = *VIEW(int16_t, old_pos + 6u);

    *EDIT(uint32_t, w + 0x20u) = *VIEW(uint32_t, tri_info + 0u);
    *EDIT(uint32_t, w + 0x24u) = *VIEW(uint32_t, tri_info + 4u);
    *EDIT(uint32_t, w + 0x28u) = *VIEW(uint32_t, tri_info + 8u);
    *EDIT(int32_t, w + 0x48u) = 0x7FFFFFFF;

    int32_t res = col_check_sphere_tri(c, w);
    if (res > 0) {
        int32_t pen = *VIEW(int32_t, w + 0x44u);
        int16_t px = (int16_t)(((int32_t)*VIEW(int16_t, w + 0x4Cu) * pen + 2048) >> 12);
        int16_t py = (int16_t)(((int32_t)*VIEW(int16_t, w + 0x4Eu) * pen + 2048) >> 12);
        int16_t pz = (int16_t)(((int32_t)*VIEW(int16_t, w + 0x50u) * pen + 2048) >> 12);
        *EDIT(int16_t, w + 0x54u) = px;
        *EDIT(int16_t, w + 0x56u) = py;
        *EDIT(int16_t, w + 0x58u) = pz;
        *EDIT(int16_t, new_pos + 0u) = (int16_t)(*VIEW(int16_t, new_pos + 0u) + px);
        *EDIT(int16_t, new_pos + 2u) = (int16_t)(*VIEW(int16_t, new_pos + 2u) + py);
        *EDIT(int16_t, new_pos + 4u) = (int16_t)(*VIEW(int16_t, new_pos + 4u) + pz);
    }
    return res;
}
PORT(8c0c1c00) { c->r[0] = (uint32_t)col_check_sphere_tri_wrapper(c, c->r[4], c->r[5], c->r[6]); }

/* ---- Kamui2 strip head setup & state management (0x8C0C1D60..0x8C0C25A0) --------------------- */

/* 0x8C0C1D60: initialize all Kamui2 untextured/textured strip heads, vertex buffers, and UV LUT */
static void render_init_strip_heads(kr_ctx *c) {
    ENTER(0x8c0c1d60u);
    FRAME(176);
    uint32_t ctx = IN_FRAME(0); /* KMSTRIPCONTEXT (144 bytes) */

    if (*VIEW(uint32_t, MRT_REN_ERR_TEX_INIT_ADDR) == 0u) {
        c->r[4] = STR_ERROR_PVR;
        c->r[5] = MRT_REN_ERR_SURF_ADDR;
        CALL(FN_LOAD_PVR_SURFACE);
        *EDIT(uint32_t, MRT_REN_ERR_TEX_INIT_ADDR) = 1u;
    }

    *EDIT(uint32_t, MRT_REN_VBUF_PTR_ADDR) = MRT_KAMUI_VBUF_DESC_ADDR;

    ren_memset(c, MRT_REN_V00_BUF0_ADDR, 0u, 32u);
    ren_memset(c, MRT_REN_V00_BUF1_ADDR, 0u, 32u);
    ren_memset(c, MRT_REN_V00_BUF2_ADDR, 0u, 32u);
    ren_memset(c, MRT_REN_V00_BUF3_ADDR, 0u, 32u);
    *EDIT(uint32_t, MRT_REN_V00_BUF0_ADDR) = 0xE0000000u;
    *EDIT(uint32_t, MRT_REN_V00_BUF1_ADDR) = 0xE0000000u;
    *EDIT(uint32_t, MRT_REN_V00_BUF2_ADDR) = 0xF0000000u;
    *EDIT(uint32_t, MRT_REN_V00_BUF3_ADDR) = 0xE0000000u;

    /* Untextured strip heads (KM_VERTEXTYPE_00 via kmGenerateStripHead03) */
    ren_memset(c, ctx, 0u, 144u);
    *EDIT(uint32_t, ctx + 0x00u) = 144u;
    *EDIT(uint32_t, ctx + 0x04u) = 0u;
    *EDIT(uint32_t, ctx + 0x08u) = *VIEW(uint32_t, MRT_REN_CLIP_MODE_ADDR);
    *EDIT(uint32_t, ctx + 0x0Cu) = 0u;
    *EDIT(uint32_t, ctx + 0x18u) = 1u;
    *EDIT(uint32_t, ctx + 0x1Cu) = *VIEW(uint32_t, MRT_REN_DEPTH_CMP_ADDR);
    *EDIT(uint32_t, ctx + 0x20u) = 1u;
    *EDIT(uint32_t, ctx + 0x24u) = *VIEW(uint32_t, MRT_REN_OPAQUE_ZW_ADDR);
    *EDIT(uint32_t, ctx + 0x50u) = 10u;
    *EDIT(uint32_t, ctx + 0x54u) = 11u;
    *EDIT(uint32_t, ctx + 0x58u) = 0u;
    *EDIT(uint32_t, ctx + 0x5Cu) = 0u;
    *EDIT(uint32_t, ctx + 0x60u) = 2u;
    *EDIT(uint32_t, ctx + 0x64u) = *VIEW(uint32_t, MRT_REN_COLOR_CLAMP_ADDR);
    *EDIT(uint32_t, ctx + 0x68u) = 0u;

    c->r[4] = STRIP_UNTEX_OPAQUE; c->r[5] = ctx; CALL(LIB_KM_GEN_STRIP_HEAD03);
    *EDIT(uint32_t, ctx + 0x20u) = 0u;
    c->r[4] = STRIP_UNTEX_NOCULL; c->r[5] = ctx; CALL(LIB_KM_GEN_STRIP_HEAD03);
    *EDIT(uint32_t, ctx + 0x20u) = 1u;

    if (*VIEW(uint32_t, MRT_REN_NO_TRANS_CFG_ADDR) == 0u) {
        *EDIT(uint32_t, ctx + 0x20u) = 1u;
        *EDIT(uint32_t, ctx + 0x24u) = *VIEW(uint32_t, MRT_REN_TRANS_ZW_ADDR);
        *EDIT(uint32_t, ctx + 0x04u) = 2u;
        *EDIT(uint32_t, ctx + 0x50u) = 8u;
        *EDIT(uint32_t, ctx + 0x68u) = 1u;
        *EDIT(uint32_t, ctx + 0x54u) = 6u;
    }
    c->r[4] = STRIP_UNTEX_TRANS0; c->r[5] = ctx; CALL(LIB_KM_GEN_STRIP_HEAD03);

    *EDIT(uint32_t, ctx + 0x1Cu) = 7u;
    c->r[4] = STRIP_UNTEX_TRANS0_ALWAYS; c->r[5] = ctx; CALL(LIB_KM_GEN_STRIP_HEAD03);

    *EDIT(uint32_t, ctx + 0x1Cu) = *VIEW(uint32_t, MRT_REN_DEPTH_CMP_ADDR);
    if (*VIEW(uint32_t, MRT_REN_NO_TRANS_CFG_ADDR) == 0u) {
        *EDIT(uint32_t, ctx + 0x50u) = 8u;
        *EDIT(uint32_t, ctx + 0x54u) = 10u;
    }
    c->r[4] = STRIP_UNTEX_ADD; c->r[5] = ctx; CALL(LIB_KM_GEN_STRIP_HEAD03);

    if (*VIEW(uint32_t, MRT_REN_NO_TRANS_CFG_ADDR) == 0u) {
        *EDIT(uint32_t, ctx + 0x50u) = *VIEW(uint32_t, MRT_REN_SUB_SRC_BLEND_ADDR);
        *EDIT(uint32_t, ctx + 0x54u) = *VIEW(uint32_t, MRT_REN_SUB_DST_BLEND_ADDR);
    }
    c->r[4] = STRIP_UNTEX_SUB; c->r[5] = ctx; CALL(LIB_KM_GEN_STRIP_HEAD03);

    /* Textured strip heads (KM_VERTEXTYPE_03 via kmGenerateStripHead05) */
    ren_memset(c, MRT_REN_V03_BUF0_ADDR, 0u, 32u);
    ren_memset(c, MRT_REN_V03_BUF1_ADDR, 0u, 32u);
    ren_memset(c, MRT_REN_V03_BUF2_ADDR, 0u, 32u);
    ren_memset(c, MRT_REN_V03_BUF3_ADDR, 0u, 32u);
    *EDIT(uint32_t, MRT_REN_V03_BUF0_ADDR) = 0xE0000000u;
    *EDIT(uint32_t, MRT_REN_V03_BUF1_ADDR) = 0xE0000000u;
    *EDIT(uint32_t, MRT_REN_V03_BUF2_ADDR) = 0xF0000000u;
    *EDIT(uint32_t, MRT_REN_V03_BUF3_ADDR) = 0xE0000000u;

    ren_memset(c, ctx, 0u, 144u);
    *EDIT(uint32_t, ctx + 0x00u) = 144u;
    *EDIT(uint32_t, ctx + 0x04u) = 0u;
    *EDIT(uint32_t, ctx + 0x08u) = *VIEW(uint32_t, MRT_REN_CLIP_MODE_ADDR);
    *EDIT(uint32_t, ctx + 0x0Cu) = 0u;
    *EDIT(uint32_t, ctx + 0x14u) = 0u;
    *EDIT(uint32_t, ctx + 0x18u) = 1u;
    *EDIT(uint32_t, ctx + 0x1Cu) = *VIEW(uint32_t, MRT_REN_DEPTH_CMP_ADDR);
    *EDIT(uint32_t, ctx + 0x20u) = 1u;
    *EDIT(uint32_t, ctx + 0x24u) = *VIEW(uint32_t, MRT_REN_OPAQUE_ZW_ADDR);
    *EDIT(uint32_t, ctx + 0x28u) = 0u;
    *EDIT(uint32_t, ctx + 0x50u) = 10u;
    *EDIT(uint32_t, ctx + 0x54u) = 11u;
    *EDIT(uint32_t, ctx + 0x58u) = 0u;
    *EDIT(uint32_t, ctx + 0x5Cu) = 0u;
    *EDIT(uint32_t, ctx + 0x60u) = 2u;
    *EDIT(uint32_t, ctx + 0x64u) = *VIEW(uint32_t, MRT_REN_COLOR_CLAMP_ADDR);
    *EDIT(uint32_t, ctx + 0x68u) = 0u;
    *EDIT(uint32_t, ctx + 0x6Cu) = 0u;
    *EDIT(uint32_t, ctx + 0x70u) = *VIEW(uint32_t, MRT_REN_FLIP_UV_ADDR);
    *EDIT(uint32_t, ctx + 0x74u) = 0u;
    *EDIT(uint32_t, ctx + 0x78u) = 1u;
    *EDIT(uint32_t, ctx + 0x7Cu) = 0u;
    *EDIT(uint32_t, ctx + 0x80u) = *VIEW(uint32_t, MRT_REN_MIPMAP_ADJ_ADDR);
    *EDIT(uint32_t, ctx + 0x84u) = 1u;
    *EDIT(uint32_t, ctx + 0x8Cu) = MRT_REN_ERR_SURF_ADDR;

    c->r[4] = STRIP_TEX_OPAQUE; c->r[5] = ctx; CALL(LIB_KM_GEN_STRIP_HEAD05);
    *EDIT(uint32_t, ctx + 0x70u) = 2u;
    c->r[4] = STRIP_TEX_OPAQUE_FLIP; c->r[5] = ctx; CALL(LIB_KM_GEN_STRIP_HEAD05);
    *EDIT(uint32_t, ctx + 0x70u) = *VIEW(uint32_t, MRT_REN_FLIP_UV_ADDR);

    *EDIT(uint32_t, ctx + 0x04u) = 4u;
    *EDIT(uint32_t, ctx + 0x50u) = 8u;
    *EDIT(uint32_t, ctx + 0x68u) = 1u;
    *EDIT(uint32_t, ctx + 0x54u) = 6u;
    c->r[4] = STRIP_TEX_PUNCHTHRU; c->r[5] = ctx; CALL(LIB_KM_GEN_STRIP_HEAD05);

    if (*VIEW(uint32_t, MRT_REN_NO_TRANS_CFG_ADDR) == 0u) {
        *EDIT(uint32_t, ctx + 0x24u) = *VIEW(uint32_t, MRT_REN_TRANS_ZW_ADDR);
        *EDIT(uint32_t, ctx + 0x04u) = 2u;
        *EDIT(uint32_t, ctx + 0x84u) = 3u;
    }
    c->r[4] = STRIP_TEX_TRANS0; c->r[5] = ctx; CALL(LIB_KM_GEN_STRIP_HEAD05);
    *EDIT(uint32_t, ctx + 0x70u) = 2u;
    c->r[4] = STRIP_TEX_TRANS0_FLIP; c->r[5] = ctx; CALL(LIB_KM_GEN_STRIP_HEAD05);
    *EDIT(uint32_t, ctx + 0x70u) = *VIEW(uint32_t, MRT_REN_FLIP_UV_ADDR);

    if (*VIEW(uint32_t, MRT_REN_NO_TRANS_CFG_ADDR) == 0u) {
        *EDIT(uint32_t, ctx + 0x50u) = 8u;
        *EDIT(uint32_t, ctx + 0x54u) = 10u;
    }
    c->r[4] = STRIP_TEX_ADD; c->r[5] = ctx; CALL(LIB_KM_GEN_STRIP_HEAD05);
    *EDIT(uint32_t, ctx + 0x70u) = 2u;
    c->r[4] = STRIP_TEX_ADD_FLIP; c->r[5] = ctx; CALL(LIB_KM_GEN_STRIP_HEAD05);
    *EDIT(uint32_t, ctx + 0x70u) = *VIEW(uint32_t, MRT_REN_FLIP_UV_ADDR);

    if (*VIEW(uint32_t, MRT_REN_NO_TRANS_CFG_ADDR) == 0u) {
        *EDIT(uint32_t, ctx + 0x50u) = *VIEW(uint32_t, MRT_REN_SUB_SRC_BLEND_ADDR);
        *EDIT(uint32_t, ctx + 0x54u) = *VIEW(uint32_t, MRT_REN_SUB_DST_BLEND_ADDR);
    }
    c->r[4] = STRIP_TEX_SUB; c->r[5] = ctx; CALL(LIB_KM_GEN_STRIP_HEAD05);

    /* Populate UV lookup table: float[768] = i / 255.0f */
    for (int32_t i = 0; i < 768; i++) {
        *EDIT(float, MRT_REN_UV_LUT_ADDR + ((uint32_t)i << 2)) = (float)i / 255.0f;
        if (i + 1 < 768) SPEND(8);
    }

    *EDIT(uint32_t, MRT_REN_CUR_TEX_ADDR) = 0u;
    *EDIT(uint32_t, MRT_REN_CUR_STRIP_ADDR) = 0u;
    *EDIT(float, MRT_REN_CUR_Z_ADDR) = *VIEW(float, MRT_REN_Z_BASE_ADDR);
}
PORT(8c0c1d60) { render_init_strip_heads(c); }

/* 0x8C0C2140: update user clip mode across all registered strip heads */
static void render_set_clip_mode(kr_ctx *c, uint32_t enable) {
    ENTER(0x8c0c2140u);
    FRAME(20);
    uint32_t mode = (enable != 0u) ? *VIEW(uint32_t, MRT_REN_CLIP_MODE_ADDR) : 0u;
    uint32_t ptr = MRT_REN_STRIP_LIST_ADDR;
    uint32_t strip = *VIEW(uint32_t, ptr);
    while (strip != 0u) {
        c->r[4] = strip;
        c->r[5] = mode;
        CALL(LIB_KM_CHANGE_STRIP_CLIP);
        ptr += 4u;
        strip = *VIEW(uint32_t, ptr);
        if (strip != 0u) SPEND(7);
    }
}
PORT(8c0c2140) { render_set_clip_mode(c, c->r[4]); }

/* 0x8C0C21A0: bind strip head and optional texture surface to Kamui2 vertex buffer if changed */
static void render_submit_strip_head(kr_ctx *c, uint32_t strip, uint32_t surface) {
    ENTER(0x8c0c21a0u);
    FRAME(20);
    if (strip == *VIEW(uint32_t, MRT_REN_CUR_STRIP_ADDR)) {
        if (surface == 0u || surface == *VIEW(uint32_t, MRT_REN_CUR_TEX_ADDR)) {
            return;
        }
    }
    if (surface != 0u) {
        c->r[4] = strip;
        c->r[5] = 0u;
        c->r[6] = surface;
        CALL(LIB_KM_CHANGE_STRIP_TEX);
    }
    c->r[4] = *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR);
    c->r[5] = strip;
    CALL(LIB_KM_SET_VERTEX_QUAD);
    *EDIT(uint32_t, MRT_REN_CUR_TEX_ADDR) = surface;
    *EDIT(uint32_t, MRT_REN_CUR_STRIP_ADDR) = strip;
}
PORT(8c0c21a0) { render_submit_strip_head(c, c->r[4], c->r[5]); }

/* 0x8C0C2220: resolve tpage/blend flags and bind appropriate textured strip head */
static uint32_t render_select_textured_strip(kr_ctx *c, uint32_t tpage, uint32_t semi_trans) {
    ENTER(0x8c0c2220u);
    FRAME(52);
    uint32_t tex_id = tpage & 0x3FFFu;
    uint32_t semi = semi_trans & 0xFFu;
    uint32_t surf;

    if (tex_id == 0x3FFFu) {
        surf = (*VIEW(int32_t, MRT_VIEWPORT_COUNT_ADDR) > 1) ? MRT_RT_SURFACE1_ADDR : MRT_RT_SURFACE0_ADDR;
        if (surf == 0u) return 0u;
        *EDIT(uint32_t, MRT_REN_RT_USED_ADDR) = 1u;
    } else {
        if ((int32_t)tex_id >= *VIEW(int32_t, MRT_TEX_TABLE_COUNT_ADDR)) return 0u;
        uint32_t tbl = *VIEW(uint32_t, MRT_TEX_TABLE_PTR_ADDR);
        surf = *VIEW(uint32_t, tbl + (tex_id << 2));
        if (surf == 0u) return 0u;
    }

    *EDIT(uint32_t, MRT_REN_UV_BASE_PTR_ADDR) = MRT_REN_UV_LUT_ADDR;
    *EDIT(uint32_t, MRT_REN_LAST_TEX_ID_ADDR) = tex_id;

    if (*VIEW(uint32_t, MRT_REN_DEBUG_TEX_ADDR) != 0u && surf != 0u) {
        uint32_t buf = IN_FRAME(0);
        ON_STACK(8) {
            uint32_t *sp = EDIT(uint32_t, c->r[15]);
            sp[0] = STR_TEX_FMT;
            sp[1] = tex_id;
            c->r[4] = buf;
            CALL(LIB_SPRINTF);
            c->r[4] = MRT_KAMUI_CTX_ADDR;
            c->r[5] = surf;
            c->r[6] = buf;
            CALL(FN_KAMUI_DEBUG_TEX);
        }
    }

    uint32_t blend = ((uint32_t)((int32_t)tpage >> 14)) & 3u;
    *EDIT(uint32_t, MRT_REN_BLEND_MODE_ADDR) = blend;

    if (semi != 0u || blend != 0u) {
        switch (blend) {
        case 0u:
            render_submit_strip_head(c, STRIP_TEX_TRANS0, surf);
            *EDIT(int8_t, MRT_REN_ALPHA_BYTE_ADDR) = -1;
            return 1u;
        case 1u:
            render_submit_strip_head(c, STRIP_TEX_ADD, surf);
            *EDIT(int8_t, MRT_REN_ALPHA_BYTE_ADDR) = -1;
            return 1u;
        case 2u:
            render_submit_strip_head(c, STRIP_TEX_SUB, surf);
            *EDIT(int8_t, MRT_REN_ALPHA_BYTE_ADDR) = -128;
            return 1u;
        case 3u:
            if ((*VIEW(int8_t, surf + 0x26u) & 1) != 0) {
                render_submit_strip_head(c, STRIP_TEX_TRANS0, surf);
                *EDIT(int8_t, MRT_REN_ALPHA_BYTE_ADDR) = -1;
            } else {
                render_submit_strip_head(c, STRIP_TEX_ADD, surf);
                *EDIT(int8_t, MRT_REN_ALPHA_BYTE_ADDR) = 64;
            }
            return 1u;
        default:
            SPEND(47);
            return 0u;
        }
    }

    *EDIT(int8_t, MRT_REN_ALPHA_BYTE_ADDR) = -1;
    uint32_t fmt = *VIEW(uint32_t, surf + 8u);
    if (fmt == 0x10000000u) {
        uint32_t strip = ((*VIEW(int8_t, surf + 0x26u) & 1) != 0) ? STRIP_TEX_TRANS0 : STRIP_TEX_PUNCHTHRU;
        render_submit_strip_head(c, strip, surf);
    } else if (fmt == 0u) {
        render_submit_strip_head(c, STRIP_TEX_PUNCHTHRU, surf);
    } else if ((*VIEW(int8_t, surf + 0x26u) & 2) != 0) {
        render_submit_strip_head(c, STRIP_TEX_OPAQUE_FLIP, surf);
        *EDIT(uint32_t, MRT_REN_UV_BASE_PTR_ADDR) =
            MRT_REN_UV_LUT_ADDR + ((uint32_t)*VIEW(uint8_t, surf + 0x25u) << 2);
    } else {
        render_submit_strip_head(c, STRIP_TEX_OPAQUE, surf);
    }
    return 1u;
}
PORT(8c0c2220) { c->r[0] = render_select_textured_strip(c, c->r[4], c->r[5]); }

/* 0x8C0C2480: bind untextured strip head based on semi-transparency and blend mode */
static void render_select_untextured_strip(kr_ctx *c, uint32_t semi_trans) {
    ENTER(0x8c0c2480u);
    FRAME(12);
    if ((semi_trans & 0xFFu) != 0u) {
        uint32_t blend = *VIEW(uint32_t, MRT_REN_BLEND_MODE_ADDR);
        if (blend <= 3u) {
            switch (blend) {
            case 0u:
                render_submit_strip_head(c, STRIP_UNTEX_TRANS0, 0u);
                *EDIT(int8_t, MRT_REN_ALPHA_BYTE_ADDR) = -128;
                return;
            case 1u:
                render_submit_strip_head(c, STRIP_UNTEX_ADD, 0u);
                *EDIT(int8_t, MRT_REN_ALPHA_BYTE_ADDR) = -1;
                return;
            case 2u:
                render_submit_strip_head(c, STRIP_UNTEX_SUB, 0u);
                *EDIT(int8_t, MRT_REN_ALPHA_BYTE_ADDR) = -128;
                return;
            default: /* 3u */
                render_submit_strip_head(c, STRIP_UNTEX_ADD, 0u);
                *EDIT(int8_t, MRT_REN_ALPHA_BYTE_ADDR) = 64;
                return;
            }
        }
    }
    *EDIT(int8_t, MRT_REN_ALPHA_BYTE_ADDR) = -1;
    render_submit_strip_head(c, STRIP_UNTEX_OPAQUE, 0u);
}
PORT(8c0c2480) { render_select_untextured_strip(c, c->r[4]); }

/* 0x8C0C2560: reset per-frame Kamui strip cache, Z cursor, and clip sentinel */
static void render_reset_frame_state(kr_ctx *c) {
    ENTER(0x8c0c2560u);
    *EDIT(uint32_t, MRT_REN_CUR_STRIP_ADDR) = 0u;
    *EDIT(float, MRT_REN_CUR_Z_ADDR) = *VIEW(float, MRT_REN_Z_BASE_ADDR);
    *EDIT(int32_t, MRT_REN_CLIP_X1_ADDR) = -1;
    *EDIT(uint32_t, MRT_REN_FRAME_FLAG_ADDR) = 0u;
}
PORT(8c0c2560) { render_reset_frame_state(c); }

/* 0x8C0C25A0: emit a 1px-thick untextured screen-space line quad */
static void render_draw_line_quad(kr_ctx *c, uint32_t r, uint32_t g, uint32_t b,
                                  float x0, float y0, float z0, float x1, float y1, float z1) {
    ENTER(0x8c0c25a0u);
    FRAME(64);
    int32_t dx = kr_ftrc_f(x1 - x0);
    int32_t adx = (dx < 0) ? -dx : dx;

    *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x0Cu) = *VIEW(float, MRT_REN_CUR_Z_ADDR);
    render_submit_strip_head(c, STRIP_UNTEX_NOCULL, 0u);

    *EDIT(uint8_t, MRT_REN_V00_BUF0_ADDR + 0x18u) = (uint8_t)b;
    *EDIT(uint8_t, MRT_REN_V00_BUF0_ADDR + 0x19u) = (uint8_t)g;
    *EDIT(uint8_t, MRT_REN_V00_BUF0_ADDR + 0x1Au) = (uint8_t)r;
    *EDIT(uint8_t, MRT_REN_V00_BUF0_ADDR + 0x1Bu) = 0xFFu;

    *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x04u) = x0;
    *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x08u) = y0;
    *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x0Cu) = z0;
    ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V00_BUF0_ADDR, 0u, 32u);

    int32_t dy = kr_ftrc_f(y1 - y0);
    int32_t ady = (dy < 0) ? -dy : dy;
    float ex = x1, ey = y1;
    if (ady < adx) {
        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x04u) = x1;
        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x08u) = y1;
        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x0Cu) = z1;
        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V00_BUF0_ADDR, 0u, 32u);

        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x04u) = x0;
        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x08u) = y0 + 1.0f;
        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x0Cu) = z0;
        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V00_BUF0_ADDR, 0u, 32u);
        ey = y1 + 1.0f;
    } else {
        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x04u) = x1;
        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x08u) = y1;
        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x0Cu) = z1;
        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V00_BUF0_ADDR, 0u, 32u);

        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x04u) = x0 + 1.0f;
        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x08u) = y0;
        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x0Cu) = z0;
        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V00_BUF0_ADDR, 0u, 32u);
        ex = x1 + 1.0f;
    }

    *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x04u) = ex;
    *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x08u) = ey;
    *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x0Cu) = z1;
    *EDIT(uint32_t, MRT_REN_V00_BUF0_ADDR + 0x00u) = 0xF0000000u;
    ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V00_BUF0_ADDR, 0u, 32u);
    *EDIT(uint32_t, MRT_REN_V00_BUF0_ADDR + 0x00u) = 0xE0000000u;
}
PORT(8c0c25a0) {
    render_draw_line_quad(c, c->r[4], c->r[5], c->r[6],
                          kr_f(c, 4), kr_f(c, 5), kr_f(c, 6),
                          kr_f(c, 7), kr_f(c, 8), kr_f(c, 9));
}

/* ---- PS1-to-Kamui2 packet converter (0x8C0C2740) --------------------------------------------- */

static void render_set_clip_rect(kr_ctx *c, int32_t x, int32_t y, int32_t w, int32_t h);

static inline int ren_ps1_cull_bbox(int32_t min_x, int32_t max_x, int32_t min_y, int32_t max_y) {
    int32_t dx = max_x - min_x;
    if (dx < 0) dx = -dx;
    if (dx > 1023) return 1;
    int32_t dy = max_y - min_y;
    if (dy < 0) dy = -dy;
    if (dy > 510) return 1;
    if (min_x < -1023 || min_x > 1023) return 1;
    if (min_y < -1023 || min_y > 1023) return 1;
    if (max_x < -1023 || max_x > 1023) return 1;
    if (max_y < -1023 || max_y > 1023) return 1;
    return 0;
}

static inline int ren_ps1_cull_tri(int32_t x0, int32_t y0, int32_t x1, int32_t y1,
                                   int32_t x2, int32_t y2) {
    int32_t min_x = x0, max_x = x0, min_y = y0, max_y = y0;
    if (x1 < min_x) min_x = x1;
    if (x2 < min_x) min_x = x2;
    if (x1 > max_x) max_x = x1;
    if (x2 > max_x) max_x = x2;
    if (y1 < min_y) min_y = y1;
    if (y2 < min_y) min_y = y2;
    if (y1 > max_y) max_y = y1;
    if (y2 > max_y) max_y = y2;
    return ren_ps1_cull_bbox(min_x, max_x, min_y, max_y);
}

static inline int ren_ps1_cull_quad(int32_t x0, int32_t y0, int32_t x1, int32_t y1,
                                    int32_t x2, int32_t y2, int32_t x3, int32_t y3) {
    int32_t min_x = x0, max_x = x0, min_y = y0, max_y = y0;
    if (x1 < min_x) min_x = x1;
    if (x2 < min_x) min_x = x2;
    if (x3 < min_x) min_x = x3;
    if (x1 > max_x) max_x = x1;
    if (x2 > max_x) max_x = x2;
    if (x3 > max_x) max_x = x3;
    if (y1 < min_y) min_y = y1;
    if (y2 < min_y) min_y = y2;
    if (y3 < min_y) min_y = y3;
    if (y1 > max_y) max_y = y1;
    if (y2 > max_y) max_y = y2;
    if (y3 > max_y) max_y = y3;
    return ren_ps1_cull_bbox(min_x, max_x, min_y, max_y);
}

static inline uint8_t ren_double_ch(int8_t v) {
    return (v >= 0) ? (uint8_t)(v + v) : 0xFFu;
}

static inline void ren_write_v00_rgb(kr_ctx *c, uint32_t vaddr, uint32_t pkt, uint32_t off,
                                     uint32_t raw, int set_alpha) {
    (void)c;
    if (raw == 0u) {
        *EDIT(uint8_t, vaddr + 0x18u) = *VIEW(uint8_t, pkt + off + 2u);
        *EDIT(uint8_t, vaddr + 0x19u) = *VIEW(uint8_t, pkt + off + 1u);
        *EDIT(uint8_t, vaddr + 0x1Au) = *VIEW(uint8_t, pkt + off + 0u);
    } else {
        *EDIT(uint32_t, vaddr + 0x18u) = 0xFFFFFFFFu;
    }
    if (set_alpha) {
        *EDIT(uint8_t, vaddr + 0x1Bu) = *VIEW(uint8_t, MRT_REN_ALPHA_BYTE_ADDR);
    }
}

static inline void ren_write_doubled_rgb(kr_ctx *c, uint32_t vaddr, uint32_t pkt, uint32_t off,
                                         uint32_t raw, int set_alpha) {
    (void)c;
    if (raw == 0u) {
        *EDIT(uint8_t, vaddr + 0x18u) = ren_double_ch(*VIEW(int8_t, pkt + off + 2u));
        *EDIT(uint8_t, vaddr + 0x19u) = ren_double_ch(*VIEW(int8_t, pkt + off + 1u));
        *EDIT(uint8_t, vaddr + 0x1Au) = ren_double_ch(*VIEW(int8_t, pkt + off + 0u));
    } else {
        *EDIT(uint32_t, vaddr + 0x18u) = 0xFFFFFFFFu;
    }
    if (set_alpha) {
        *EDIT(uint8_t, vaddr + 0x1Bu) = *VIEW(uint8_t, MRT_REN_ALPHA_BYTE_ADDR);
    }
}

static inline uint32_t ren_lut_u(kr_ctx *c, uint32_t pkt, uint32_t off) {
    (void)c;
    uint32_t base = *VIEW(uint32_t, MRT_REN_U_LUT_PTR_ADDR);
    return *VIEW(uint32_t, base + ((uint32_t)*VIEW(uint8_t, pkt + off) << 2));
}

static inline uint32_t ren_lut_v(kr_ctx *c, uint32_t pkt, uint32_t off) {
    (void)c;
    uint32_t base = *VIEW(uint32_t, MRT_REN_UV_BASE_PTR_ADDR);
    return *VIEW(uint32_t, base + ((uint32_t)*VIEW(uint8_t, pkt + off) << 2));
}

/* 0x8C0C2740: convert and submit a legacy PS1 GPU ordering-table packet to Kamui2 */
static void render_convert_packet(kr_ctx *c, uint32_t pkt) {
    ENTER(0x8c0c2740u);
    FRAME(244);

    if (*VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR) == 0u) {
        render_init_strip_heads(c);
    }

    uint8_t code = *VIEW(uint8_t, pkt + 0x0Bu);
    if (code == 0xE1u) {
        *EDIT(uint32_t, MRT_REN_BLEND_MODE_ADDR) =
            ((*VIEW(uint32_t, pkt + 8u) & 2559u) >> 5) & 3u;
        pkt += 4u;
        code = *VIEW(uint8_t, pkt + 0x0Bu);
    }

    uint32_t op = (uint32_t)code & 0xFCu;
    uint32_t semi = (uint32_t)code & 2u;
    uint32_t raw = (uint32_t)code & 1u;

    switch (op) {
    case 0x00u:
        break;

    case 0xACu: {
        uint32_t vptr = *VIEW(uint32_t, pkt + 0x0Cu);
        int32_t vcnt = (int32_t)*VIEW(uint8_t, pkt + 0x0Au);
        render_submit_strip_head(c, *VIEW(uint32_t, pkt + 0x14u), *VIEW(uint32_t, pkt + 0x10u));
        if (vcnt > 0) {
            for (int32_t rem = vcnt - 1; ; rem--) {
                ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), vptr,
                                  *VIEW(uint8_t, pkt + 8u), *VIEW(uint8_t, pkt + 9u));
                vptr += 32u;
                if (rem <= 0) break;
                SPEND(15);
            }
        }
        if (*VIEW(uint32_t, MRT_REN_DEBUG_TEX_ADDR) != 0u) {
            uint32_t surf = *VIEW(uint32_t, pkt + 0x10u);
            if (surf != 0u) {
                c->r[4] = MRT_KAMUI_CTX_ADDR;
                c->r[5] = surf;
                c->r[6] = STR_UNKNOWN_TEX;
                CALL(FN_KAMUI_DEBUG_TEX);
            }
        }
        break;
    }

    case 0x20u: { /* POLY_F3 */
        render_select_untextured_strip(c, semi);
        int32_t x0 = *VIEW(int16_t, pkt + 0x0Cu), y0 = *VIEW(int16_t, pkt + 0x0Eu);
        int32_t x1 = *VIEW(int16_t, pkt + 0x10u), y1 = *VIEW(int16_t, pkt + 0x12u);
        int32_t x2 = *VIEW(int16_t, pkt + 0x14u), y2 = *VIEW(int16_t, pkt + 0x16u);
        if (ren_ps1_cull_tri(x0, y0, x1, y1, x2, y2)) break;

        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x04u) = (float)x0;
        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x08u) = (float)y0;
        *EDIT(float, MRT_REN_V00_BUF1_ADDR + 0x04u) = (float)x1;
        *EDIT(float, MRT_REN_V00_BUF1_ADDR + 0x08u) = (float)y1;
        *EDIT(float, MRT_REN_V00_BUF2_ADDR + 0x04u) = (float)x2;
        *EDIT(float, MRT_REN_V00_BUF2_ADDR + 0x08u) = (float)y2;
        float z = *VIEW(float, MRT_REN_CUR_Z_ADDR);
        *EDIT(float, MRT_REN_V00_BUF2_ADDR + 0x0Cu) = z;
        *EDIT(float, MRT_REN_V00_BUF1_ADDR + 0x0Cu) = z;
        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x0Cu) = z;
        *EDIT(float, MRT_REN_CUR_Z_ADDR) = z + *VIEW(float, MRT_REN_Z_STEP_ADDR);

        ren_write_v00_rgb(c, MRT_REN_V00_BUF0_ADDR, pkt, 8u, raw, 1);
        uint32_t col = *VIEW(uint32_t, MRT_REN_V00_BUF0_ADDR + 0x18u);
        *EDIT(uint32_t, MRT_REN_V00_BUF2_ADDR + 0x18u) = col;
        *EDIT(uint32_t, MRT_REN_V00_BUF1_ADDR + 0x18u) = col;

        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V00_BUF0_ADDR, 0u, 32u);
        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V00_BUF1_ADDR, 0u, 32u);
        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V00_BUF2_ADDR, 0u, 32u);
        break;
    }

    case 0x28u: { /* POLY_F4 */
        render_select_untextured_strip(c, semi);
        int32_t x0 = *VIEW(int16_t, pkt + 0x0Cu), y0 = *VIEW(int16_t, pkt + 0x0Eu);
        int32_t x1 = *VIEW(int16_t, pkt + 0x10u), y1 = *VIEW(int16_t, pkt + 0x12u);
        int32_t x2 = *VIEW(int16_t, pkt + 0x14u), y2 = *VIEW(int16_t, pkt + 0x16u);
        int32_t x3 = *VIEW(int16_t, pkt + 0x18u), y3 = *VIEW(int16_t, pkt + 0x1Au);
        if (ren_ps1_cull_quad(x0, y0, x1, y1, x2, y2, x3, y3)) break;

        float z = *VIEW(float, MRT_REN_CUR_Z_ADDR);
        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x04u) = (float)x0;
        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x08u) = (float)y0;
        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x0Cu) = z;
        *EDIT(float, MRT_REN_CUR_Z_ADDR) = z + *VIEW(float, MRT_REN_Z_STEP_ADDR);
        ren_write_v00_rgb(c, MRT_REN_V00_BUF0_ADDR, pkt, 8u, raw, 1);
        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V00_BUF0_ADDR, 0u, 32u);

        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x04u) = (float)x1;
        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x08u) = (float)y1;
        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V00_BUF0_ADDR, 0u, 32u);

        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x04u) = (float)x2;
        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x08u) = (float)y2;
        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V00_BUF0_ADDR, 0u, 32u);

        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x04u) = (float)x3;
        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x08u) = (float)y3;
        *EDIT(uint32_t, MRT_REN_V00_BUF0_ADDR + 0x00u) = 0xF0000000u;
        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V00_BUF0_ADDR, 0u, 32u);
        *EDIT(uint32_t, MRT_REN_V00_BUF0_ADDR + 0x00u) = 0xE0000000u;
        break;
    }

    case 0x30u: { /* POLY_G3 */
        render_select_untextured_strip(c, semi);
        int32_t x0 = *VIEW(int16_t, pkt + 0x0Cu), y0 = *VIEW(int16_t, pkt + 0x0Eu);
        int32_t x1 = *VIEW(int16_t, pkt + 0x14u), y1 = *VIEW(int16_t, pkt + 0x16u);
        int32_t x2 = *VIEW(int16_t, pkt + 0x1Cu), y2 = *VIEW(int16_t, pkt + 0x1Eu);
        if (ren_ps1_cull_tri(x0, y0, x1, y1, x2, y2)) break;

        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x04u) = (float)x0;
        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x08u) = (float)y0;
        *EDIT(float, MRT_REN_V00_BUF1_ADDR + 0x04u) = (float)x1;
        *EDIT(float, MRT_REN_V00_BUF1_ADDR + 0x08u) = (float)y1;
        *EDIT(float, MRT_REN_V00_BUF2_ADDR + 0x04u) = (float)x2;
        *EDIT(float, MRT_REN_V00_BUF2_ADDR + 0x08u) = (float)y2;
        float z = *VIEW(float, MRT_REN_CUR_Z_ADDR) + *VIEW(float, MRT_REN_Z_STEP_ADDR);
        *EDIT(float, MRT_REN_CUR_Z_ADDR) = z;
        *EDIT(float, MRT_REN_V00_BUF2_ADDR + 0x0Cu) = z;
        *EDIT(float, MRT_REN_V00_BUF1_ADDR + 0x0Cu) = z;
        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x0Cu) = z;

        ren_write_v00_rgb(c, MRT_REN_V00_BUF0_ADDR, pkt, 0x08u, raw, 1);
        ren_write_v00_rgb(c, MRT_REN_V00_BUF1_ADDR, pkt, 0x10u, raw, 1);
        ren_write_v00_rgb(c, MRT_REN_V00_BUF2_ADDR, pkt, 0x18u, raw, 1);

        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V00_BUF0_ADDR, 0u, 32u);
        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V00_BUF1_ADDR, 0u, 32u);
        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V00_BUF2_ADDR, 0u, 32u);
        break;
    }

    case 0x38u: { /* POLY_G4 */
        render_select_untextured_strip(c, semi);
        int32_t x0 = *VIEW(int16_t, pkt + 0x0Cu), y0 = *VIEW(int16_t, pkt + 0x0Eu);
        int32_t x1 = *VIEW(int16_t, pkt + 0x14u), y1 = *VIEW(int16_t, pkt + 0x16u);
        int32_t x2 = *VIEW(int16_t, pkt + 0x1Cu), y2 = *VIEW(int16_t, pkt + 0x1Eu);
        int32_t x3 = *VIEW(int16_t, pkt + 0x24u), y3 = *VIEW(int16_t, pkt + 0x26u);
        if (ren_ps1_cull_quad(x0, y0, x1, y1, x2, y2, x3, y3)) break;

        float z = *VIEW(float, MRT_REN_CUR_Z_ADDR);
        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x04u) = (float)x0;
        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x08u) = (float)y0;
        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x0Cu) = z;
        *EDIT(float, MRT_REN_CUR_Z_ADDR) = z + *VIEW(float, MRT_REN_Z_STEP_ADDR);
        ren_write_v00_rgb(c, MRT_REN_V00_BUF0_ADDR, pkt, 0x08u, raw, 1);
        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V00_BUF0_ADDR, 0u, 32u);

        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x04u) = (float)x1;
        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x08u) = (float)y1;
        ren_write_v00_rgb(c, MRT_REN_V00_BUF0_ADDR, pkt, 0x10u, raw, 0);
        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V00_BUF0_ADDR, 0u, 32u);

        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x04u) = (float)x2;
        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x08u) = (float)y2;
        ren_write_v00_rgb(c, MRT_REN_V00_BUF0_ADDR, pkt, 0x18u, raw, 0);
        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V00_BUF0_ADDR, 0u, 32u);

        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x04u) = (float)x3;
        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x08u) = (float)y3;
        ren_write_v00_rgb(c, MRT_REN_V00_BUF0_ADDR, pkt, 0x20u, raw, 0);
        *EDIT(uint32_t, MRT_REN_V00_BUF0_ADDR + 0x00u) = 0xF0000000u;
        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V00_BUF0_ADDR, 0u, 32u);
        *EDIT(uint32_t, MRT_REN_V00_BUF0_ADDR + 0x00u) = 0xE0000000u;
        break;
    }

    case 0x24u: { /* POLY_FT3 */
        if (render_select_textured_strip(c, *VIEW(uint16_t, pkt + 0x1Au), semi) == 0u) break;
        int32_t x0 = *VIEW(int16_t, pkt + 0x0Cu), y0 = *VIEW(int16_t, pkt + 0x0Eu);
        int32_t x1 = *VIEW(int16_t, pkt + 0x14u), y1 = *VIEW(int16_t, pkt + 0x16u);
        int32_t x2 = *VIEW(int16_t, pkt + 0x1Cu), y2 = *VIEW(int16_t, pkt + 0x1Eu);
        if (ren_ps1_cull_tri(x0, y0, x1, y1, x2, y2)) break;

        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x04u) = (float)x0;
        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x08u) = (float)y0;
        *EDIT(uint32_t, MRT_REN_V03_BUF0_ADDR + 0x10u) = ren_lut_u(c, pkt, 0x10u);
        *EDIT(uint32_t, MRT_REN_V03_BUF0_ADDR + 0x14u) = ren_lut_v(c, pkt, 0x11u);
        *EDIT(float, MRT_REN_V03_BUF1_ADDR + 0x04u) = (float)x1;
        *EDIT(float, MRT_REN_V03_BUF1_ADDR + 0x08u) = (float)y1;
        *EDIT(uint32_t, MRT_REN_V03_BUF1_ADDR + 0x10u) = ren_lut_u(c, pkt, 0x18u);
        *EDIT(uint32_t, MRT_REN_V03_BUF1_ADDR + 0x14u) = ren_lut_v(c, pkt, 0x19u);
        *EDIT(float, MRT_REN_V03_BUF2_ADDR + 0x04u) = (float)x2;
        *EDIT(float, MRT_REN_V03_BUF2_ADDR + 0x08u) = (float)y2;
        *EDIT(uint32_t, MRT_REN_V03_BUF2_ADDR + 0x10u) = ren_lut_u(c, pkt, 0x20u);
        *EDIT(uint32_t, MRT_REN_V03_BUF2_ADDR + 0x14u) = ren_lut_v(c, pkt, 0x21u);

        float z = *VIEW(float, MRT_REN_CUR_Z_ADDR);
        *EDIT(float, MRT_REN_V03_BUF2_ADDR + 0x0Cu) = z;
        *EDIT(float, MRT_REN_V03_BUF1_ADDR + 0x0Cu) = z;
        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x0Cu) = z;
        *EDIT(float, MRT_REN_CUR_Z_ADDR) = z + *VIEW(float, MRT_REN_Z_STEP_ADDR);

        ren_write_doubled_rgb(c, MRT_REN_V03_BUF0_ADDR, pkt, 8u, raw, 1);
        uint32_t col = *VIEW(uint32_t, MRT_REN_V03_BUF0_ADDR + 0x18u);
        *EDIT(uint32_t, MRT_REN_V03_BUF2_ADDR + 0x18u) = col;
        *EDIT(uint32_t, MRT_REN_V03_BUF1_ADDR + 0x18u) = col;

        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V03_BUF0_ADDR, 3u, 32u);
        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V03_BUF1_ADDR, 3u, 32u);
        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V03_BUF2_ADDR, 3u, 32u);
        break;
    }

    case 0x2Cu: { /* POLY_FT4 */
        if (render_select_textured_strip(c, *VIEW(uint16_t, pkt + 0x1Au), semi) == 0u) break;
        int32_t x0 = *VIEW(int16_t, pkt + 0x0Cu), y0 = *VIEW(int16_t, pkt + 0x0Eu);
        int32_t x1 = *VIEW(int16_t, pkt + 0x14u), y1 = *VIEW(int16_t, pkt + 0x16u);
        int32_t x2 = *VIEW(int16_t, pkt + 0x1Cu), y2 = *VIEW(int16_t, pkt + 0x1Eu);
        int32_t x3 = *VIEW(int16_t, pkt + 0x24u), y3 = *VIEW(int16_t, pkt + 0x26u);
        if (ren_ps1_cull_quad(x0, y0, x1, y1, x2, y2, x3, y3)) break;

        float z = *VIEW(float, MRT_REN_CUR_Z_ADDR);
        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x04u) = (float)x0;
        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x08u) = (float)y0;
        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x0Cu) = z;
        *EDIT(uint32_t, MRT_REN_V03_BUF0_ADDR + 0x10u) = ren_lut_u(c, pkt, 0x10u);
        *EDIT(uint32_t, MRT_REN_V03_BUF0_ADDR + 0x14u) = ren_lut_v(c, pkt, 0x11u);
        *EDIT(float, MRT_REN_CUR_Z_ADDR) = z + *VIEW(float, MRT_REN_Z_STEP_ADDR);
        ren_write_doubled_rgb(c, MRT_REN_V03_BUF0_ADDR, pkt, 8u, raw, 1);
        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V03_BUF0_ADDR, 3u, 32u);

        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x04u) = (float)x1;
        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x08u) = (float)y1;
        *EDIT(uint32_t, MRT_REN_V03_BUF0_ADDR + 0x10u) = ren_lut_u(c, pkt, 0x18u);
        *EDIT(uint32_t, MRT_REN_V03_BUF0_ADDR + 0x14u) = ren_lut_v(c, pkt, 0x19u);
        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V03_BUF0_ADDR, 3u, 32u);

        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x04u) = (float)x2;
        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x08u) = (float)y2;
        *EDIT(uint32_t, MRT_REN_V03_BUF0_ADDR + 0x10u) = ren_lut_u(c, pkt, 0x20u);
        *EDIT(uint32_t, MRT_REN_V03_BUF0_ADDR + 0x14u) = ren_lut_v(c, pkt, 0x21u);
        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V03_BUF0_ADDR, 3u, 32u);

        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x04u) = (float)x3;
        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x08u) = (float)y3;
        *EDIT(uint32_t, MRT_REN_V03_BUF0_ADDR + 0x10u) = ren_lut_u(c, pkt, 0x28u);
        *EDIT(uint32_t, MRT_REN_V03_BUF0_ADDR + 0x14u) = ren_lut_v(c, pkt, 0x29u);
        *EDIT(uint32_t, MRT_REN_V03_BUF0_ADDR + 0x00u) = 0xF0000000u;
        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V03_BUF0_ADDR, 3u, 32u);
        *EDIT(uint32_t, MRT_REN_V03_BUF0_ADDR + 0x00u) = 0xE0000000u;
        break;
    }

    case 0x34u: /* POLY_GT3 */
    case 0x9Cu: /* alpha-override GT3 */
    case 0xB4u: { /* per-vertex-Z GT3 */
        uint32_t use_semi = (op == 0x9Cu) ? 1u : semi;
        if (render_select_textured_strip(c, *VIEW(uint16_t, pkt + 0x1Eu), use_semi) == 0u) break;
        if (op == 0x9Cu) {
            *EDIT(uint8_t, MRT_REN_ALPHA_BYTE_ADDR) = *VIEW(uint8_t, pkt + 0x12u);
        }
        int32_t x0 = *VIEW(int16_t, pkt + 0x0Cu), y0 = *VIEW(int16_t, pkt + 0x0Eu);
        int32_t x1 = *VIEW(int16_t, pkt + 0x18u), y1 = *VIEW(int16_t, pkt + 0x1Au);
        int32_t x2 = *VIEW(int16_t, pkt + 0x24u), y2 = *VIEW(int16_t, pkt + 0x26u);
        if (ren_ps1_cull_tri(x0, y0, x1, y1, x2, y2)) break;

        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x04u) = (float)x0;
        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x08u) = (float)y0;
        *EDIT(uint32_t, MRT_REN_V03_BUF0_ADDR + 0x10u) = ren_lut_u(c, pkt, 0x10u);
        *EDIT(uint32_t, MRT_REN_V03_BUF0_ADDR + 0x14u) = ren_lut_v(c, pkt, 0x11u);
        *EDIT(float, MRT_REN_V03_BUF1_ADDR + 0x04u) = (float)x1;
        *EDIT(float, MRT_REN_V03_BUF1_ADDR + 0x08u) = (float)y1;
        *EDIT(uint32_t, MRT_REN_V03_BUF1_ADDR + 0x10u) = ren_lut_u(c, pkt, 0x1Cu);
        *EDIT(uint32_t, MRT_REN_V03_BUF1_ADDR + 0x14u) = ren_lut_v(c, pkt, 0x1Du);
        *EDIT(float, MRT_REN_V03_BUF2_ADDR + 0x04u) = (float)x2;
        *EDIT(float, MRT_REN_V03_BUF2_ADDR + 0x08u) = (float)y2;
        *EDIT(uint32_t, MRT_REN_V03_BUF2_ADDR + 0x10u) = ren_lut_u(c, pkt, 0x28u);
        *EDIT(uint32_t, MRT_REN_V03_BUF2_ADDR + 0x14u) = ren_lut_v(c, pkt, 0x29u);

        float z = *VIEW(float, MRT_REN_CUR_Z_ADDR);
        if (op == 0xB4u && *VIEW(uint32_t, MRT_REN_SIMPLE_OT_ADDR) == 0u) {
            *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x0Cu) = 1.0f / (float)*VIEW(int16_t, pkt + 0x2Cu);
            *EDIT(float, MRT_REN_V03_BUF1_ADDR + 0x0Cu) = 1.0f / (float)*VIEW(int16_t, pkt + 0x2Eu);
            *EDIT(float, MRT_REN_V03_BUF2_ADDR + 0x0Cu) = 1.0f / (float)*VIEW(int16_t, pkt + 0x30u);
        } else {
            *EDIT(float, MRT_REN_V03_BUF2_ADDR + 0x0Cu) = z;
            *EDIT(float, MRT_REN_V03_BUF1_ADDR + 0x0Cu) = z;
            *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x0Cu) = z;
        }
        *EDIT(float, MRT_REN_CUR_Z_ADDR) = z + *VIEW(float, MRT_REN_Z_STEP_ADDR);

        ren_write_doubled_rgb(c, MRT_REN_V03_BUF0_ADDR, pkt, 0x08u, raw, 1);
        ren_write_doubled_rgb(c, MRT_REN_V03_BUF1_ADDR, pkt, 0x14u, raw, 1);
        ren_write_doubled_rgb(c, MRT_REN_V03_BUF2_ADDR, pkt, 0x20u, raw, 1);

        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V03_BUF0_ADDR, 3u, 32u);
        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V03_BUF1_ADDR, 3u, 32u);
        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V03_BUF2_ADDR, 3u, 32u);
        break;
    }

    case 0x3Cu: { /* POLY_GT4 */
        if (render_select_textured_strip(c, *VIEW(uint16_t, pkt + 0x1Eu), semi) == 0u) break;
        int32_t x0 = *VIEW(int16_t, pkt + 0x0Cu), y0 = *VIEW(int16_t, pkt + 0x0Eu);
        int32_t x1 = *VIEW(int16_t, pkt + 0x18u), y1 = *VIEW(int16_t, pkt + 0x1Au);
        int32_t x2 = *VIEW(int16_t, pkt + 0x24u), y2 = *VIEW(int16_t, pkt + 0x26u);
        int32_t x3 = *VIEW(int16_t, pkt + 0x30u), y3 = *VIEW(int16_t, pkt + 0x32u);
        if (ren_ps1_cull_quad(x0, y0, x1, y1, x2, y2, x3, y3)) break;

        float z = *VIEW(float, MRT_REN_CUR_Z_ADDR);
        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x04u) = (float)x0;
        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x08u) = (float)y0;
        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x0Cu) = z;
        *EDIT(uint32_t, MRT_REN_V03_BUF0_ADDR + 0x10u) = ren_lut_u(c, pkt, 0x10u);
        *EDIT(uint32_t, MRT_REN_V03_BUF0_ADDR + 0x14u) = ren_lut_v(c, pkt, 0x11u);
        *EDIT(float, MRT_REN_CUR_Z_ADDR) = z + *VIEW(float, MRT_REN_Z_STEP_ADDR);
        ren_write_doubled_rgb(c, MRT_REN_V03_BUF0_ADDR, pkt, 0x08u, raw, 1);
        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V03_BUF0_ADDR, 3u, 32u);

        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x04u) = (float)x1;
        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x08u) = (float)y1;
        *EDIT(uint32_t, MRT_REN_V03_BUF0_ADDR + 0x10u) = ren_lut_u(c, pkt, 0x1Cu);
        *EDIT(uint32_t, MRT_REN_V03_BUF0_ADDR + 0x14u) = ren_lut_v(c, pkt, 0x1Du);
        ren_write_doubled_rgb(c, MRT_REN_V03_BUF0_ADDR, pkt, 0x14u, raw, 0);
        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V03_BUF0_ADDR, 3u, 32u);

        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x04u) = (float)x2;
        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x08u) = (float)y2;
        *EDIT(uint32_t, MRT_REN_V03_BUF0_ADDR + 0x10u) = ren_lut_u(c, pkt, 0x28u);
        *EDIT(uint32_t, MRT_REN_V03_BUF0_ADDR + 0x14u) = ren_lut_v(c, pkt, 0x29u);
        ren_write_doubled_rgb(c, MRT_REN_V03_BUF0_ADDR, pkt, 0x20u, raw, 0);
        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V03_BUF0_ADDR, 3u, 32u);

        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x04u) = (float)x3;
        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x08u) = (float)y3;
        *EDIT(uint32_t, MRT_REN_V03_BUF0_ADDR + 0x10u) = ren_lut_u(c, pkt, 0x34u);
        *EDIT(uint32_t, MRT_REN_V03_BUF0_ADDR + 0x14u) = ren_lut_v(c, pkt, 0x35u);
        ren_write_doubled_rgb(c, MRT_REN_V03_BUF0_ADDR, pkt, 0x2Cu, raw, 0);
        *EDIT(uint32_t, MRT_REN_V03_BUF0_ADDR + 0x00u) = 0xF0000000u;
        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V03_BUF0_ADDR, 3u, 32u);
        *EDIT(uint32_t, MRT_REN_V03_BUF0_ADDR + 0x00u) = 0xE0000000u;
        break;
    }

    case 0x40u: { /* LINE_F2 */
        float z = *VIEW(float, MRT_REN_CUR_Z_ADDR);
        render_draw_line_quad(c, *VIEW(uint8_t, pkt + 8u), *VIEW(uint8_t, pkt + 9u),
                              *VIEW(uint8_t, pkt + 0x0Au),
                              (float)*VIEW(int16_t, pkt + 0x0Cu), (float)*VIEW(int16_t, pkt + 0x0Eu), z,
                              (float)*VIEW(int16_t, pkt + 0x10u), (float)*VIEW(int16_t, pkt + 0x12u), z);
        *EDIT(float, MRT_REN_CUR_Z_ADDR) = *VIEW(float, MRT_REN_CUR_Z_ADDR) + *VIEW(float, MRT_REN_Z_STEP_ADDR);
        break;
    }

    case 0x48u: { /* closed 3-segment LINE_F3 */
        uint32_t r = *VIEW(uint8_t, pkt + 8u);
        uint32_t g = *VIEW(uint8_t, pkt + 9u);
        uint32_t b = *VIEW(uint8_t, pkt + 0x0Au);
        float z = *VIEW(float, MRT_REN_CUR_Z_ADDR);
        render_draw_line_quad(c, r, g, b,
                              (float)*VIEW(int16_t, pkt + 0x0Cu), (float)*VIEW(int16_t, pkt + 0x0Eu), z,
                              (float)*VIEW(int16_t, pkt + 0x10u), (float)*VIEW(int16_t, pkt + 0x12u), z);
        z = *VIEW(float, MRT_REN_CUR_Z_ADDR);
        render_draw_line_quad(c, r, g, b,
                              (float)*VIEW(int16_t, pkt + 0x10u), (float)*VIEW(int16_t, pkt + 0x12u), z,
                              (float)*VIEW(int16_t, pkt + 0x14u), (float)*VIEW(int16_t, pkt + 0x16u), z);
        z = *VIEW(float, MRT_REN_CUR_Z_ADDR);
        render_draw_line_quad(c, r, g, b,
                              (float)*VIEW(int16_t, pkt + 0x14u), (float)*VIEW(int16_t, pkt + 0x16u), z,
                              (float)*VIEW(int16_t, pkt + 0x0Cu), (float)*VIEW(int16_t, pkt + 0x0Eu), z);
        *EDIT(float, MRT_REN_CUR_Z_ADDR) = *VIEW(float, MRT_REN_CUR_Z_ADDR) + *VIEW(float, MRT_REN_Z_STEP_ADDR);
        break;
    }

    case 0x4Cu: { /* closed 4-segment LINE_F4 */
        uint32_t r = *VIEW(uint8_t, pkt + 8u);
        uint32_t g = *VIEW(uint8_t, pkt + 9u);
        uint32_t b = *VIEW(uint8_t, pkt + 0x0Au);
        float z = *VIEW(float, MRT_REN_CUR_Z_ADDR);
        render_draw_line_quad(c, r, g, b,
                              (float)*VIEW(int16_t, pkt + 0x0Cu), (float)*VIEW(int16_t, pkt + 0x0Eu), z,
                              (float)*VIEW(int16_t, pkt + 0x10u), (float)*VIEW(int16_t, pkt + 0x12u), z);
        z = *VIEW(float, MRT_REN_CUR_Z_ADDR);
        render_draw_line_quad(c, r, g, b,
                              (float)*VIEW(int16_t, pkt + 0x10u), (float)*VIEW(int16_t, pkt + 0x12u), z,
                              (float)*VIEW(int16_t, pkt + 0x14u), (float)*VIEW(int16_t, pkt + 0x16u), z);
        z = *VIEW(float, MRT_REN_CUR_Z_ADDR);
        render_draw_line_quad(c, r, g, b,
                              (float)*VIEW(int16_t, pkt + 0x14u), (float)*VIEW(int16_t, pkt + 0x16u), z,
                              (float)*VIEW(int16_t, pkt + 0x18u), (float)*VIEW(int16_t, pkt + 0x1Au), z);
        z = *VIEW(float, MRT_REN_CUR_Z_ADDR);
        render_draw_line_quad(c, r, g, b,
                              (float)*VIEW(int16_t, pkt + 0x18u), (float)*VIEW(int16_t, pkt + 0x1Au), z,
                              (float)*VIEW(int16_t, pkt + 0x0Cu), (float)*VIEW(int16_t, pkt + 0x0Eu), z);
        *EDIT(float, MRT_REN_CUR_Z_ADDR) = *VIEW(float, MRT_REN_CUR_Z_ADDR) + *VIEW(float, MRT_REN_Z_STEP_ADDR);
        break;
    }

    case 0x64u: { /* SPRT */
        if (render_select_textured_strip(c, *VIEW(uint16_t, pkt + 0x12u), semi) == 0u) {
            SPEND(35);
            break;
        }
        const float sx = 1.25f;
        const float uv_scale = 1.0f / 256.0f;

        float x0 = (float)(int16_t)kr_ftrc_f((float)*VIEW(int16_t, pkt + 0x0Cu) * sx);
        uint32_t tex_tbl = *VIEW(uint32_t, MRT_TEX_TABLE_PTR_ADDR);
        uint32_t surf = *VIEW(uint32_t, tex_tbl + (*VIEW(uint32_t, MRT_REN_LAST_TEX_ID_ADDR) << 2));
        float x1 = (float)(int16_t)kr_ftrc_f((float)*VIEW(int16_t, surf + 0x20u) * sx) + x0;

        int32_t sy0 = *VIEW(int16_t, pkt + 0x0Eu);
        float y0 = (float)(sy0 + sy0);
        int32_t sh = *VIEW(int16_t, surf + 0x22u);
        float y1 = (float)(sh + sh) + y0;

        float u0 = (float)*VIEW(uint8_t, pkt + 0x10u) * uv_scale;
        float u1 = (float)*VIEW(int16_t, pkt + 0x14u) * uv_scale + u0;
        float v0 = (float)*VIEW(uint8_t, pkt + 0x11u) * uv_scale;
        float v1 = (float)*VIEW(int16_t, pkt + 0x16u) * uv_scale + v0;

        float z = *VIEW(float, MRT_REN_CUR_Z_ADDR);
        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x04u) = x0;
        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x08u) = y0;
        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x0Cu) = z;
        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x10u) = u0;
        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x14u) = v0;
        *EDIT(float, MRT_REN_CUR_Z_ADDR) = z + *VIEW(float, MRT_REN_Z_STEP_ADDR);
        ren_write_doubled_rgb(c, MRT_REN_V03_BUF0_ADDR, pkt, 8u, raw, 1);
        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V03_BUF0_ADDR, 3u, 32u);

        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x04u) = x1;
        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x08u) = y0;
        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x10u) = u1;
        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x14u) = v0;
        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V03_BUF0_ADDR, 3u, 32u);

        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x04u) = x0;
        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x08u) = y1;
        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x10u) = u0;
        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x14u) = v1;
        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V03_BUF0_ADDR, 3u, 32u);

        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x04u) = x1;
        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x08u) = y1;
        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x10u) = u1;
        *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x14u) = v1;
        *EDIT(uint32_t, MRT_REN_V03_BUF0_ADDR + 0x00u) = 0xF0000000u;
        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V03_BUF0_ADDR, 3u, 32u);
        *EDIT(uint32_t, MRT_REN_V03_BUF0_ADDR + 0x00u) = 0xE0000000u;
        break;
    }

    case 0x60u: { /* TILE */
        render_select_untextured_strip(c, semi);
        const float sx = 1.25f;

        float x0 = (float)(int16_t)kr_ftrc_f((float)*VIEW(int16_t, pkt + 0x0Cu) * sx);
        int32_t sy0 = *VIEW(int16_t, pkt + 0x0Eu);
        float y0 = (float)(sy0 + sy0);
        float w = (float)(int16_t)kr_ftrc_f((float)*VIEW(int16_t, pkt + 0x10u) * sx);
        int32_t sh = *VIEW(int16_t, pkt + 0x12u);
        float h = (float)(sh + sh);

        float z = *VIEW(float, MRT_REN_CUR_Z_ADDR);
        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x04u) = x0;
        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x08u) = y0;
        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x0Cu) = z;
        *EDIT(float, MRT_REN_CUR_Z_ADDR) = z + *VIEW(float, MRT_REN_Z_STEP_ADDR);
        ren_write_doubled_rgb(c, MRT_REN_V00_BUF0_ADDR, pkt, 8u, raw, 1);
        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V00_BUF0_ADDR, 0u, 32u);

        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x04u) = x0 + w;
        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V00_BUF0_ADDR, 0u, 32u);

        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x04u) = x0;
        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x08u) = y0 + h;
        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V00_BUF0_ADDR, 0u, 32u);

        *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x04u) = x0 + w;
        *EDIT(uint32_t, MRT_REN_V00_BUF0_ADDR + 0x00u) = 0xF0000000u;
        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V00_BUF0_ADDR, 0u, 32u);
        *EDIT(uint32_t, MRT_REN_V00_BUF0_ADDR + 0x00u) = 0xE0000000u;
        break;
    }

    case 0xE4u: { /* DR_ENV / split-screen viewport switch */
        if (*VIEW(uint32_t, MRT_REN_IN_DR_ENV_ADDR) != 0u) break;
        *EDIT(uint32_t, MRT_REN_IN_DR_ENV_ADDR) = 1u;

        if (*VIEW(uint32_t, MRT_REN_FRAME_FLAG_ADDR) != 0u) {
            *EDIT(float, MRT_REN_Z_STEP_ADDR) = ren_bits_to_float(0x38D1B717u); /* 1e-4f */
            float z_floor = ren_bits_to_float(0x3F8CCCCDu); /* 1.1f */
            if (z_floor > *VIEW(float, MRT_REN_CUR_Z_ADDR)) {
                *EDIT(float, MRT_REN_CUR_Z_ADDR) = z_floor;
            }
            uint32_t cur = *VIEW(uint32_t, MRT_REN_OT_SPLIT_ADDR);
            while (cur != 0xFFFFFFFFu && cur != 0u) {
                if (*VIEW(uint32_t, cur) != 0u) {
                    render_convert_packet(c, cur);
                }
                cur = *VIEW(uint32_t, cur + 4u);
                if (cur != 0xFFFFFFFFu && cur != 0u) SPEND(14);
            }
            c->r[4] = MRT_KAMUI_CTX_ADDR;
            c->r[5] = 0u;
            CALL(FN_KAMUI_FLUSH_FRAME);
            c->r[4] = MRT_KAMUI_CTX_ADDR;
            CALL(FN_KAMUI_BEGIN_FRAME);
            render_reset_frame_state(c);
        }

        *EDIT(float, MRT_REN_CUR_Z_ADDR) = *VIEW(float, MRT_REN_Z_BASE_ADDR);
        render_set_clip_rect(c,
                             (int32_t)*VIEW(uint16_t, pkt + 0x10u),
                             (int32_t)*VIEW(uint16_t, pkt + 0x0Cu),
                             (int32_t)*VIEW(uint16_t, pkt + 0x12u),
                             (int32_t)*VIEW(uint16_t, pkt + 0x0Eu));
        *EDIT(uint32_t, MRT_REN_FRAME_FLAG_ADDR) = 1u;
        *EDIT(uint8_t, pkt + 0x0Bu) = 0u;
        *EDIT(uint32_t, MRT_REN_IN_DR_ENV_ADDR) = 0u;
        break;
    }

    default:
        *EDIT(uint8_t, MRT_REN_BAD_PRIM_OP_ADDR) = (uint8_t)op;
        break;
    }

    if (*VIEW(uint32_t, MRT_REN_DEBUG_TEX_ADDR) != 0u) {
        c->r[4] = MRT_KAMUI_CTX_ADDR;
        c->r[5] = 1u;
        CALL(FN_KAMUI_FLUSH_FRAME);
        c->r[4] = MRT_KAMUI_CTX_ADDR;
        CALL(FN_KAMUI_BEGIN_FRAME);
    }
}
PORT(8c0c2740) { render_convert_packet(c, c->r[4]); }

/* ---- Pre-built Kamui packets, OT submission, fades, and clip rects (0x8C0C5EE0..0x8C0C6E80) -- */

/* 0x8C0C5EE0: populate header of a pre-built textured Kamui OT packet (tag 0xAC) */
static uint32_t render_setup_textured_packet(kr_ctx *c, uint32_t pkt, uint32_t tpage,
                                             uint32_t semi_trans) {
    ENTER(0x8c0c5ee0u);
    uint32_t tex_id = tpage & 0x3FFFu;
    uint32_t surf;

    if (tex_id == 0x3FFFu) {
        surf = (*VIEW(int32_t, MRT_VIEWPORT_COUNT_ADDR) > 1) ? MRT_RT_SURFACE1_ADDR : MRT_RT_SURFACE0_ADDR;
        if (surf == 0u) return 0u;
        *EDIT(uint32_t, MRT_REN_RT_USED_ADDR) = 1u;
    } else {
        if ((int32_t)tex_id >= *VIEW(int32_t, MRT_TEX_TABLE_COUNT_ADDR)) return 0u;
        uint32_t tbl = *VIEW(uint32_t, MRT_TEX_TABLE_PTR_ADDR);
        surf = *VIEW(uint32_t, tbl + (tex_id << 2));
        if (surf == 0u) return 0u;
    }

    *EDIT(uint32_t, MRT_REN_UV_BASE_PTR_ADDR) = MRT_REN_UV_LUT_ADDR;
    *EDIT(uint8_t, pkt + 0x0Bu) = 0xACu;
    *EDIT(uint32_t, pkt + 0x10u) = surf;
    *EDIT(uint8_t, pkt + 0x08u) = 3u;  /* KM_VERTEXTYPE_03 */
    *EDIT(uint8_t, pkt + 0x09u) = 32u; /* sizeof(KMVERTEX_03) */

    uint32_t blend = ((uint32_t)((int32_t)tpage >> 14)) & 3u;
    if (semi_trans != 0u || blend != 0u) {
        switch (blend) {
        case 0u:
            if ((*VIEW(int8_t, surf + 0x26u) & 2) != 0) {
                *EDIT(uint32_t, pkt + 0x14u) = STRIP_TEX_TRANS0_FLIP;
                *EDIT(uint32_t, MRT_REN_UV_BASE_PTR_ADDR) =
                    MRT_REN_UV_LUT_ADDR + ((uint32_t)*VIEW(uint8_t, surf + 0x25u) << 2);
            } else {
                *EDIT(uint32_t, pkt + 0x14u) = STRIP_TEX_TRANS0;
            }
            return 0xFF000000u;
        case 1u:
            *EDIT(uint32_t, pkt + 0x14u) = STRIP_TEX_ADD;
            return 0xFF000000u;
        case 2u:
            *EDIT(uint32_t, pkt + 0x14u) = STRIP_TEX_SUB;
            return 0x80000000u;
        case 3u:
            {
                int8_t flags = *VIEW(int8_t, surf + 0x26u);
                if ((flags & 1) != 0) {
                    *EDIT(uint32_t, pkt + 0x14u) = STRIP_TEX_TRANS0;
                    return 0xFF000000u;
                }
                if ((flags & 2) != 0) {
                    *EDIT(uint32_t, pkt + 0x14u) = STRIP_TEX_ADD_FLIP;
                    *EDIT(uint32_t, MRT_REN_UV_BASE_PTR_ADDR) =
                        MRT_REN_UV_LUT_ADDR + ((uint32_t)*VIEW(uint8_t, surf + 0x25u) << 2);
                } else {
                    *EDIT(uint32_t, pkt + 0x14u) = STRIP_TEX_ADD;
                }
                return 0x40000000u;
            }
        default:
            SPEND(38);
            return 0u;
        }
    }

    uint32_t fmt = *VIEW(uint32_t, surf + 8u);
    if (fmt == 0x10000000u) {
        *EDIT(uint32_t, pkt + 0x14u) =
            ((*VIEW(int8_t, surf + 0x26u) & 1) != 0) ? STRIP_TEX_TRANS0 : STRIP_TEX_PUNCHTHRU;
    } else if (fmt == 0u) {
        *EDIT(uint32_t, pkt + 0x14u) = STRIP_TEX_PUNCHTHRU;
    } else if ((*VIEW(int8_t, surf + 0x26u) & 2) != 0) {
        *EDIT(uint32_t, pkt + 0x14u) = STRIP_TEX_OPAQUE_FLIP;
        *EDIT(uint32_t, MRT_REN_UV_BASE_PTR_ADDR) =
            MRT_REN_UV_LUT_ADDR + ((uint32_t)*VIEW(uint8_t, surf + 0x25u) << 2);
    } else {
        *EDIT(uint32_t, pkt + 0x14u) = STRIP_TEX_OPAQUE;
    }
    return 0xFF000000u;
}
PORT(8c0c5ee0) { c->r[0] = render_setup_textured_packet(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0C6120: populate header of a pre-built untextured Kamui OT packet (tag 0xAC) */
static uint32_t render_setup_untextured_packet(kr_ctx *c, uint32_t pkt, uint32_t semi_trans) {
    ENTER(0x8c0c6120u);
    *EDIT(uint8_t, pkt + 0x0Bu) = 0xACu;
    *EDIT(uint32_t, pkt + 0x10u) = 0u;
    *EDIT(uint8_t, pkt + 0x08u) = 0u;  /* KM_VERTEXTYPE_00 */
    *EDIT(uint8_t, pkt + 0x09u) = 32u; /* sizeof(KMVERTEX_00) */

    uint32_t strip = STRIP_UNTEX_OPAQUE;
    uint32_t alpha_mask = 0xFF000000u;
    if ((semi_trans & 0xFFu) != 0u) {
        uint32_t blend = *VIEW(uint32_t, MRT_REN_BLEND_MODE_ADDR);
        if (blend <= 3u) {
            switch (blend) {
            case 0u: strip = STRIP_UNTEX_TRANS0; alpha_mask = 0x80000000u; break;
            case 1u: strip = STRIP_UNTEX_ADD;    alpha_mask = 0xFF000000u; break;
            case 2u: strip = STRIP_UNTEX_SUB;    alpha_mask = 0x80000000u; break;
            default: strip = STRIP_UNTEX_ADD;    alpha_mask = 0x40000000u; break;
            }
        }
    }
    *EDIT(uint32_t, pkt + 0x14u) = strip;
    return alpha_mask;
}
PORT(8c0c6120) { c->r[0] = render_setup_untextured_packet(c, c->r[4], c->r[5]); }

/* 0x8C0C62A0: walk ordering table and submit primitives (native 0xAC or legacy PS1 converter) */
static void render_submit_ot(kr_ctx *c, uint32_t ot_head) {
    ENTER(0x8c0c62a0u);
    FRAME(36);
    if (*VIEW(uint32_t, MRT_REN_NEED_INIT_ADDR) != 0u) {
        render_init_strip_heads(c);
        *EDIT(uint32_t, MRT_REN_NEED_INIT_ADDR) = 0u;
    }

    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    if (*VIEW(uint32_t, gt + 0x17DD8u) == 0u) return;
    *EDIT(float, MRT_REN_CUR_Z_ADDR) = *VIEW(float, MRT_REN_Z_BASE_ADDR);
    if (*VIEW(uint32_t, MRT_REN_SKIP_SUBMIT_ADDR) != 0u) return;

    const float z_step_fine = ren_bits_to_float(0x33D6BF95u); /* 1e-7f */
    const float z_step_coarse = ren_bits_to_float(0x38D1B717u); /* 1e-4f */

    if (*VIEW(uint32_t, MRT_REN_RT_USED_ADDR) != 0u &&
        *VIEW(uint32_t, MRT_VBLANK_COUNT_ADDR) > *VIEW(uint32_t, MRT_REN_RT_NEXT_VBL_ADDR) &&
        *VIEW(int32_t, MRT_VIEWPORT_COUNT_ADDR) <= 1) {
        render_set_clip_mode(c, 0u);
        uint32_t pkt = ot_head;
        while (pkt != 0xFFFFFFFFu && pkt != 0u) {
            if (pkt == *VIEW(uint32_t, MRT_REN_OT_SPLIT_ADDR)) break;
            int32_t tag = *VIEW(int32_t, pkt);
            if (tag < 0) {
                *EDIT(float, MRT_REN_CUR_Z_ADDR) = 1.0f / (float)(-tag);
                *EDIT(float, MRT_REN_Z_STEP_ADDR) = z_step_fine;
            } else if (tag == 0) {
                *EDIT(float, MRT_REN_Z_STEP_ADDR) = z_step_coarse;
            } else if (*VIEW(uint8_t, pkt + 0x0Bu) == 0xACu) {
                int32_t vcnt = (int32_t)*VIEW(uint8_t, pkt + 0x0Au);
                uint32_t vptr = *VIEW(uint32_t, pkt + 0x0Cu);
                render_submit_strip_head(c, *VIEW(uint32_t, pkt + 0x14u), *VIEW(uint32_t, pkt + 0x10u));
                if (vcnt > 0) {
                    for (int32_t i = vcnt - 1; ; i--) {
                        uint32_t vtype = *VIEW(uint8_t, pkt + 0x08u);
                        uint32_t vsize = *VIEW(uint8_t, pkt + 0x09u);
                        ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), vptr, vtype, vsize);
                        vptr += vsize;
                        if (i <= 0) break;
                        SPEND(17);
                    }
                }
            } else {
                render_convert_packet(c, pkt);
            }
            pkt = *VIEW(uint32_t, pkt + 4u);
            if (pkt != 0xFFFFFFFFu && pkt != 0u) SPEND(105);
        }

        c->r[4] = MRT_KAMUI_CTX_ADDR;
        CALL(FN_KAMUI_END_FRAME);
        c->r[4] = MRT_KAMUI_CTX_ADDR;
        CALL(FN_KAMUI_BEGIN_FRAME);
        *EDIT(uint32_t, MRT_REN_RT_USED_ADDR) = 0u;
        *EDIT(uint32_t, MRT_REN_RT_NEXT_VBL_ADDR) = *VIEW(uint32_t, MRT_VBLANK_COUNT_ADDR) + 7u;
        render_set_clip_mode(c, 0u);
    }

    uint32_t pkt = ot_head;
    while (pkt != 0xFFFFFFFFu && pkt != 0u) {
        int32_t tag = *VIEW(int32_t, pkt);
        if (tag < 0) {
            *EDIT(float, MRT_REN_CUR_Z_ADDR) = 1.0f / (float)(-tag);
            *EDIT(float, MRT_REN_Z_STEP_ADDR) = z_step_fine;
        } else if (tag == 0) {
            *EDIT(float, MRT_REN_Z_STEP_ADDR) = z_step_coarse;
        } else if (*VIEW(uint8_t, pkt + 0x0Bu) == 0xACu) {
            int32_t vcnt = (int32_t)*VIEW(uint8_t, pkt + 0x0Au);
            uint32_t vptr = *VIEW(uint32_t, pkt + 0x0Cu);
            render_submit_strip_head(c, *VIEW(uint32_t, pkt + 0x14u), *VIEW(uint32_t, pkt + 0x10u));
            if (vcnt > 0) {
                for (int32_t i = vcnt - 1; ; i--) {
                    uint32_t vtype = *VIEW(uint8_t, pkt + 0x08u);
                    uint32_t vsize = *VIEW(uint8_t, pkt + 0x09u);
                    ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), vptr, vtype, vsize);
                    vptr += vsize;
                    if (i <= 0) break;
                    SPEND(17);
                }
            }
        } else {
            render_convert_packet(c, pkt);
        }
        pkt = *VIEW(uint32_t, pkt + 4u);
        if (pkt != 0xFFFFFFFFu && pkt != 0u) SPEND(98);
    }
}
PORT(8c0c62a0) { render_submit_ot(c, c->r[4]); }

/* 0x8C0C6580: clear and reverse-link the ordering table with depth sentinel headers */
static void render_clear_ot(kr_ctx *c, uint32_t ot_base, int32_t count) {
    ENTER(0x8c0c6580u);
    FRAME(36);
    CALL(FN_DC_CLEAR_OT_PREP);

    uint32_t cur = ot_base + (uint32_t)(count << 3) - 8u;
    if (*VIEW(uint32_t, MRT_REN_SIMPLE_OT_ADDR) != 0u) {
        while (cur > ot_base) {
            *EDIT(uint32_t, cur + 0u) = 0u;
            *EDIT(uint32_t, cur + 4u) = cur - 8u;
            cur -= 8u;
            if (cur > ot_base) SPEND(7);
        }
        *EDIT(uint32_t, cur + 4u) = 0xFFFFFFFFu;
        *EDIT(uint32_t, cur + 0u) = 0u;
        return;
    }

    int32_t num_vp = *VIEW(int32_t, MRT_VIEWPORT_COUNT_ADDR);
    int32_t z_range = count - 128;
    for (int32_t vp = 0; vp < num_vp; vp++) {
        uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        int32_t ot_len = *VIEW(int32_t, gt + 0x28u);
        int32_t rem = ot_len - 12;
        int32_t neg_z = -(rem << 2);
        int32_t i = 0;
        for (; i < ot_len; i++) {
            *EDIT(uint32_t, cur + 4u) = cur - 8u;
            *EDIT(int32_t, cur + 0u) = (rem > 0) ? neg_z : 0;
            cur -= 8u;
            neg_z += 4;
            rem--;
            if (i + 1 < ot_len) SPEND(16);
        }
        for (;;) {
            int32_t limit = *VIEW(int32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x28u) + 128;
            if (i >= limit) break;
            *EDIT(uint32_t, cur + 0u) = 0u;
            *EDIT(uint32_t, cur + 4u) = cur - 8u;
            cur -= 8u;
            i++;
            SPEND(11);
        }
        if (vp + 1 < num_vp) SPEND(62);
    }

    while (cur > ot_base) {
        *EDIT(uint32_t, cur + 0u) = 0u;
        *EDIT(uint32_t, cur + 4u) = cur - 8u;
        cur -= 8u;
        if (cur > ot_base) SPEND(7);
    }
    *EDIT(uint32_t, cur + 4u) = 0xFFFFFFFFu;
    *EDIT(uint32_t, cur + 0u) = 0u;
    *EDIT(float, MRT_REN_Z_BASE_ADDR) = 1.0f / (float)(z_range << 2);
}
PORT(8c0c6580) { render_clear_ot(c, c->r[4], (int32_t)c->r[5]); }

/* 0x8C0C66E0: draw an alpha-blended black fade rectangle */
static void render_draw_fade_rect(kr_ctx *c, int32_t x, int32_t y, int32_t w, int32_t h, float alpha) {
    ENTER(0x8c0c66e0u);
    FRAME(48);
    if (*VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR) == 0u) {
        render_init_strip_heads(c);
    }
    if (alpha < 0.0f) alpha = 0.0f;
    else if (alpha > 1.0f) alpha = 1.0f;

    render_submit_strip_head(c, STRIP_UNTEX_TRANS0, 0u);

    float fx0 = (float)x;
    float fy0 = (float)y;
    float fx1 = (float)(x + w);
    float fy1 = (float)(y + h);
    float z = *VIEW(float, MRT_REN_CUR_Z_ADDR);
    *EDIT(float, MRT_REN_CUR_Z_ADDR) = z + *VIEW(float, MRT_REN_Z_STEP_ADDR);

    uint32_t col = ((uint32_t)kr_ftrc_f(255.0f * alpha)) << 24;
    *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x04u) = fx0;
    *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x08u) = fy0;
    *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x0Cu) = z;
    *EDIT(uint32_t, MRT_REN_V00_BUF0_ADDR + 0x18u) = col;
    ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V00_BUF0_ADDR, 0u, 32u);

    *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x04u) = fx1;
    *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x08u) = fy0;
    ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V00_BUF0_ADDR, 0u, 32u);

    *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x04u) = fx0;
    *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x08u) = fy1;
    ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V00_BUF0_ADDR, 0u, 32u);

    *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x04u) = fx1;
    *EDIT(float, MRT_REN_V00_BUF0_ADDR + 0x08u) = fy1;
    *EDIT(uint32_t, MRT_REN_V00_BUF0_ADDR + 0x00u) = 0xF0000000u;
    ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V00_BUF0_ADDR, 0u, 32u);
    *EDIT(uint32_t, MRT_REN_V00_BUF0_ADDR + 0x00u) = 0xE0000000u;
}
PORT(8c0c66e0) {
    render_draw_fade_rect(c, (int32_t)c->r[4], (int32_t)c->r[5],
                          (int32_t)c->r[6], (int32_t)c->r[7], kr_f(c, 4));
}

/* 0x8C0C6820: draw a fullscreen 640x480 fade overlay */
static void render_draw_fullscreen_fade(kr_ctx *c, float alpha) {
    ENTER(0x8c0c6820u);
    FRAME(8);
    render_draw_fade_rect(c, 0, 0, 640, 480, alpha);
}
PORT(8c0c6820) { render_draw_fullscreen_fade(c, kr_f(c, 4)); }

/* 0x8C0C6860: draw a brightness-tinted textured screen-space quad */
static void render_draw_textured_rect(kr_ctx *c, uint32_t surf, int32_t x, int32_t y,
                                      int32_t w, int32_t h, float bright,
                                      float u0, float v0, float u1, float v1) {
    ENTER(0x8c0c6860u);
    FRAME(68);
    if (*VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR) == 0u) {
        render_init_strip_heads(c);
    }
    if (bright < 0.0f) bright = 0.0f;
    else if (bright > 1.0f) bright = 1.0f;

    render_submit_strip_head(c, STRIP_TEX_OPAQUE, surf);

    float fx0 = (float)x;
    float fy0 = (float)y;
    float fx1 = (float)(x + w);
    float fy1 = (float)(y + h);
    float z = *VIEW(float, MRT_REN_CUR_Z_ADDR);
    *EDIT(float, MRT_REN_CUR_Z_ADDR) = z + *VIEW(float, MRT_REN_Z_STEP_ADDR);

    uint32_t ch = (uint32_t)kr_ftrc_f(255.0f * bright);
    uint32_t col = 0xFF000000u | (ch << 16) | (ch << 8) | ch;

    *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x04u) = fx0;
    *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x08u) = fy0;
    *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x0Cu) = z;
    *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x10u) = u0;
    *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x14u) = v0;
    *EDIT(uint32_t, MRT_REN_V03_BUF0_ADDR + 0x18u) = col;
    ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V03_BUF0_ADDR, 3u, 32u);

    *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x04u) = fx1;
    *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x08u) = fy0;
    *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x10u) = u1;
    *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x14u) = v0;
    ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V03_BUF0_ADDR, 3u, 32u);

    *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x04u) = fx0;
    *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x08u) = fy1;
    *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x10u) = u0;
    *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x14u) = v1;
    ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V03_BUF0_ADDR, 3u, 32u);

    *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x04u) = fx1;
    *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x08u) = fy1;
    *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x10u) = u1;
    *EDIT(float, MRT_REN_V03_BUF0_ADDR + 0x14u) = v1;
    *EDIT(uint32_t, MRT_REN_V03_BUF0_ADDR + 0x00u) = 0xF0000000u;
    ren_km_set_vertex(c, *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR), MRT_REN_V03_BUF0_ADDR, 3u, 32u);
    *EDIT(uint32_t, MRT_REN_V03_BUF0_ADDR + 0x00u) = 0xE0000000u;
}
PORT(8c0c6860) {
    int32_t h = *VIEW(int32_t, c->r[15]);
    render_draw_textured_rect(c, c->r[4], (int32_t)c->r[5], (int32_t)c->r[6], (int32_t)c->r[7], h,
                              kr_f(c, 4), kr_f(c, 5), kr_f(c, 6), kr_f(c, 7), kr_f(c, 8));
}

/* 0x8C0C6BE0: advance animated texture table entries for the current time */
static void render_update_anim_textures(kr_ctx *c, uint32_t anim_list, uint32_t cur_time) {
    ENTER(0x8c0c6be0u);
    FRAME(36);
    if (anim_list == 0u) return;
    int32_t count = *VIEW(int32_t, anim_list);
    uint32_t ptr = anim_list + 4u;
    for (int32_t i = 0; i < count; i++) {
        uint32_t entry = *VIEW(uint32_t, ptr);
        ptr += 4u;
        uint32_t period = *VIEW(uint32_t, entry + 0x1Cu);
        uint32_t step = ren_udiv(c, cur_time, period);
        uint32_t num_frames = *VIEW(uint32_t, entry + 0x18u);
        uint32_t q = ren_udiv(c, step, num_frames);
        uint32_t frame = step - q * num_frames;

        uint32_t frame_off = 32u + (frame << 3);
        int32_t src_idx = *VIEW(int16_t, entry + frame_off);
        int32_t dst_idx = *VIEW(int16_t, entry);
        uint32_t uv_shift = *VIEW(uint32_t, entry + frame_off + 4u);

        uint32_t tex_tbl = *VIEW(uint32_t, MRT_TEX_TABLE_PTR_ADDR);
        uint32_t surf = *VIEW(uint32_t, tex_tbl + (uint32_t)(src_idx << 2));
        *EDIT(uint32_t, tex_tbl + (uint32_t)(dst_idx << 2)) = surf;

        *EDIT(uint8_t, surf + 0x25u) = (uint8_t)uv_shift;
        if (uv_shift != 0u) {
            *EDIT(uint8_t, surf + 0x26u) = (uint8_t)(*VIEW(uint8_t, surf + 0x26u) | 2u);
        } else {
            *EDIT(uint8_t, surf + 0x26u) = (uint8_t)(*VIEW(uint8_t, surf + 0x26u) & (uint8_t)~2u);
        }
        if (i + 1 < count) SPEND(53);
    }
}
PORT(8c0c6be0) { render_update_anim_textures(c, c->r[4], c->r[5]); }

/* 0x8C0C6CA0: set Kamui2 region and tile-accelerator clipping rectangle */
static void render_set_clip_rect(kr_ctx *c, int32_t x, int32_t y, int32_t w, int32_t h) {
    ENTER(0x8c0c6ca0u);
    FRAME(20);
    int32_t x2 = x + w;
    int32_t y2 = y + h;
    int32_t x1 = x2 - 1;
    int32_t y1 = y2 - 1;

    *EDIT(int32_t, MRT_REN_CLIP_X0_ADDR) = x;
    *EDIT(int32_t, MRT_REN_CLIP_Y0_ADDR) = y;
    *EDIT(int32_t, MRT_REN_CLIP_X1_ADDR) = x1;
    *EDIT(int32_t, MRT_REN_CLIP_Y1_ADDR) = y1;

    *EDIT(int32_t, MRT_REN_TILE_CLIP_ADDR + 0x00u) = ((x < 0) ? (x + 31) : x) >> 5;
    *EDIT(int32_t, MRT_REN_TILE_CLIP_ADDR + 0x04u) = ((y < 0) ? (y + 31) : y) >> 5;
    *EDIT(int32_t, MRT_REN_TILE_CLIP_ADDR + 0x08u) = ((x1 < 0) ? (x2 + 30) : x1) >> 5;
    *EDIT(int32_t, MRT_REN_TILE_CLIP_ADDR + 0x0Cu) = ((y1 < 0) ? (y2 + 30) : y1) >> 5;

    c->r[4] = (uint32_t)x;
    c->r[5] = (uint32_t)y;
    c->r[6] = (uint32_t)x2;
    c->r[7] = (uint32_t)y2;
    CALL(LIB_KM_SET_REGION_CLIP);

    uint32_t vbuf = *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR);
    c->r[4] = vbuf; c->r[5] = 2u; c->r[6] = 0u; c->r[7] = MRT_REN_TILE_CLIP_ADDR;
    CALL(LIB_KM_START_VERTEX_STRIP);

    vbuf = *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR);
    c->r[4] = vbuf; c->r[5] = 2u; c->r[6] = 2u; c->r[7] = MRT_REN_TILE_CLIP_ADDR;
    CALL(LIB_KM_START_VERTEX_STRIP);

    vbuf = *VIEW(uint32_t, MRT_REN_VBUF_PTR_ADDR);
    c->r[4] = vbuf; c->r[5] = 2u; c->r[6] = 4u; c->r[7] = MRT_REN_TILE_CLIP_ADDR;
    CALL(LIB_KM_START_VERTEX_STRIP);
}
PORT(8c0c6ca0) {
    render_set_clip_rect(c, (int32_t)c->r[4], (int32_t)c->r[5], (int32_t)c->r[6], (int32_t)c->r[7]);
}

/* 0x8C0C6E60: populate a PS1 RECT {x, y, w, h} of int16_t */
static void render_set_rect_i16(kr_ctx *c, uint32_t rect, int16_t x, int16_t y, int16_t w, int16_t h) {
    ENTER(0x8c0c6e60u);
    *EDIT(int16_t, rect + 0u) = x;
    *EDIT(int16_t, rect + 2u) = y;
    *EDIT(int16_t, rect + 4u) = w;
    *EDIT(int16_t, rect + 6u) = h;
}
PORT(8c0c6e60) {
    int16_t h = (int16_t)*VIEW(int32_t, c->r[15]);
    render_set_rect_i16(c, c->r[4], (int16_t)c->r[5], (int16_t)c->r[6], (int16_t)c->r[7], h);
}

/* 0x8C0C6E80: build a PS1 DR_ENV (0xE4) viewport/clip packet from a DRAWENV struct */
static void render_build_dr_area_packet(kr_ctx *c, uint32_t pkt, uint32_t env) {
    ENTER(0x8c0c6e80u);
    FRAME(16);
    ren_memset(c, pkt, 0u, 68u);
    *EDIT(uint8_t, pkt + 0x0Bu) = 0xE4u;
    *EDIT(int16_t, pkt + 0x08u) = (int16_t)*VIEW(int8_t, env + 0x14u);
    *EDIT(int16_t, pkt + 0x10u) = *VIEW(int16_t, env + 0x00u);
    *EDIT(int16_t, pkt + 0x0Cu) = *VIEW(int16_t, env + 0x02u);
    *EDIT(int16_t, pkt + 0x12u) = *VIEW(int16_t, env + 0x04u);
    *EDIT(int16_t, pkt + 0x0Eu) = *VIEW(int16_t, env + 0x06u);
}
PORT(8c0c6e80) { render_build_dr_area_packet(c, c->r[4], c->r[5]); }
