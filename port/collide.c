/* OpenMagicalRacingTour's port: Dreamcast/PSX model, terrain, sky-dome, and 2D primitive drawing.
 *
 * Covers 0x8C0634A0 through 0x8C066660 (14 routines: 12 reached + 2 dynamically entered
 * 0x8C0653E0 and 0x8C065420): legacy PSX model draw, near-plane triangle clipper, BSP terrain
 * renderer, sky dome draw, SH-4 model vertex transform, Dreamcast hardware model draw,
 * instance draw dispatcher, 2D gradient quad helper, and debug cursor setter.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "mrt_port.h"

/* External runtime & software GTE addresses */
#define GTE_V1_ADDR          0x8C1A8938u
#define GTE_MAC0_ADDR        0x8C1A8968u
#define GTE_RGB0_ADDR        0x8C1A896Cu
#define GTE_SXY0_ADDR        0x8C1A8974u
#define GTE_ROT_MAT_ADDR     0x8C1A89A0u
#define GTE_IR_ADDR          0x8C1A89C0u
#define GTE_DQB_ADDR         0x8C1A89DCu
#define GTE_IR0_ADDR         0x8C1A89F0u
#define GTE_V0_ADDR          0x8C1A89F8u
#define GTE_SZ0_ADDR         0x8C1A8A00u
#define GTE_SXY1_ADDR        0x8C1A8A04u
#define GTE_FLAG_ADDR        0x8C1A8C88u
#define GTE_SZ2_ADDR         0x8C1A8C8Cu
#define GTE_V0_OUT_ADDR      0x8C1A8C90u
#define GTE_RGB1_ADDR        0x8C1A8CA4u
#define GTE_SXY2_ADDR        0x8C1A8CD0u
#define GTE_SZ1_ADDR         0x8C1A8CF8u
#define GTE_RGB2_ADDR        0x8C1A8D28u
#define GTE_TRANS_BASE_ADDR  0x8C1A8D2Cu
#define GTE_DQA_ADDR         0x8C1A8D4Cu
#define GTE_LV0_OUT_ADDR     0x8C1A957Cu
#define GTE_V2_ADDR          0x8C1A9590u
#define GTE_LV0_ADDR         0x8C1A95C8u

#define DC_PROJ_SCALE_ADDR   0x8C0100A0u
#define DC_SCREEN_CX_ADDR    0x8C0100A4u
#define DC_SCREEN_CY_ADDR    0x8C0100A8u
#define DC_NEAR_Z_ADDR       0x8C0100BCu
#define DC_FAR_Z_ADDR        0x8C0100C0u
#define DC_NEAR_RHW_ADDR     0x8C0100C8u
#define DC_NEAR_SCALE_ADDR   0x8C0100CCu
#define DC_FOG_FACTOR_ADDR   0x8C0100E8u

#define DRAW_OLD_CODE_ADDR   0x8C123804u
#define DRAW_SKY_ZFLAG_ADDR  0x8C13BD58u
#define DBG_CURSOR_COL_ADDR  0x8C13BD74u
#define DBG_CURSOR_ROW_ADDR  0x8C13BD78u
#define DC_NORM_SRC_ADDR     0x8C13DDC0u
#define DC_ALT_TEX_TBL_ADDR  0x8C14B708u
#define DRAW_HOOK_FLAG_ADDR  0x8C1789D0u
#define DC_U_LUT_PTR_ADDR    0x8C178A4Cu
#define DC_V_LUT_PTR_ADDR    0x8C178A50u
#define DC_PAL_SLOT_ADDR     0x8C1924C8u
#define DRAW_SCRATCH_MAT     0x8C1A812Cu
#define DRAW_SCRATCH_MAT2    0x8C1A814Cu
#define DRAW_ENVMAP_ADDR     0x8C1A8170u
#define DC_DRAW_BUF_ADDR     0x8C1A9610u
#define DC_NORM_TABLE_ADDR   0x8C1A962Cu
#define DRAW_ENV_NORMS_ADDR  0x8C1CFBF4u

#define KM_VERT_CONT         0xE0000000u
#define KM_VERT_END          0xF0000000u

static int32_t sh4_sdiv_draw(kr_ctx *c, int32_t num, int32_t den) {
    c->r[4] = (uint32_t)num;
    c->r[5] = (uint32_t)den;
    CALL(0x8c0e840eu);
    return (int32_t)c->fpul;
}

static int32_t sh4_shad_neg(int32_t val, int32_t shift_right) {
    int32_t s = -shift_right;
    if (s >= 0) return (int32_t)((uint32_t)val << (s & 31));
    if ((s & 31) == 0) return val < 0 ? -1 : 0;
    return val >> ((-s) & 31);
}

static int32_t sh4_shld(int32_t val, int32_t shift) {
    if (shift >= 0) return (int32_t)((uint32_t)val << (shift & 31));
    if ((shift & 31) == 0) return 0;
    return (int32_t)((uint32_t)val >> ((-shift) & 31));
}

static void load_normal_to_gte(kr_ctx *c, uint32_t gte_v_addr, uint32_t norm_idx) {
    (void)c;
    uint32_t src = DC_NORM_SRC_ADDR + norm_idx * 8u;
    *EDIT(int16_t, gte_v_addr + 0u) = *VIEW(int16_t, src + 0u);
    *EDIT(int16_t, gte_v_addr + 2u) = *VIEW(int16_t, src + 2u);
    *EDIT(int16_t, gte_v_addr + 4u) = *VIEW(int16_t, src + 4u);
}

static uint32_t emit_prim_to_ot(kr_ctx *c, uint32_t prim, uint32_t prim_size,
                                uint32_t prim_pool, uint32_t ot_addr, int32_t otz) {
    if (*VIEW(uint32_t, DRAW_HOOK_FLAG_ADDR) != 0u) {
        c->r[4] = prim;
        CALL(0x8c0c2740u);
    }
    uint32_t ot_entry = ot_addr + (uint32_t)otz * 8u;
    *EDIT(uint32_t, prim + 4u) = *VIEW(uint32_t, ot_entry + 4u);
    *EDIT(uint32_t, prim + 0u) = prim_size;
    *EDIT(uint32_t, ot_entry + 4u) = prim;
    *EDIT(uint32_t, prim_pool) = *VIEW(uint32_t, prim_pool) + 1u;
    return prim + prim_size;
}

static void apply_alt_palette_override(kr_ctx *c, uint32_t prim) {
    (void)c;
    uint32_t tex = *VIEW(uint32_t, prim + 16u);
    if (tex == 0u) return;
    int8_t slot = *VIEW(int8_t, tex + 39u);
    if (slot < 0) return;
    int32_t pal_idx = *VIEW(int32_t, DC_PAL_SLOT_ADDR);
    if (pal_idx > 0) {
        tex = *VIEW(uint32_t, DC_ALT_TEX_TBL_ADDR) + (uint32_t)(((int32_t)slot * 12 + pal_idx) * 40 - 40);
    }
    *EDIT(uint32_t, prim + 16u) = tex;
}

static void write_textured_km_tri(kr_ctx *c, uint32_t vbuf, uint32_t v0, uint32_t v1, uint32_t v2,
                                  float rhw0, float rhw1, float rhw2, uint32_t tpage) {
    (void)c;
    uint32_t u_lut = *VIEW(uint32_t, DC_U_LUT_PTR_ADDR);
    uint32_t v_lut = *VIEW(uint32_t, DC_V_LUT_PTR_ADDR);
    uint32_t vs[3] = { v0, v1, v2 };
    float rhws[3] = { rhw0, rhw1, rhw2 };
    static const uint32_t uv_off[3] = { 0u, 4u, 8u };

    for (uint32_t i = 0u; i < 3u; i++) {
        uint32_t dst = vbuf + i * 32u;
        *EDIT(uint32_t, dst + 0u) = (i < 2u) ? KM_VERT_CONT : KM_VERT_END;
        *EDIT(float, dst + 4u) = *VIEW(float, vs[i] + 16u);
        *EDIT(float, dst + 8u) = *VIEW(float, vs[i] + 20u);
        *EDIT(float, dst + 12u) = rhws[i];
        uint32_t ub = *VIEW(uint8_t, tpage + uv_off[i] + 0u);
        uint32_t vb = *VIEW(uint8_t, tpage + uv_off[i] + 1u);
        *EDIT(float, dst + 16u) = *VIEW(float, u_lut + ub * 4u);
        *EDIT(float, dst + 20u) = *VIEW(float, v_lut + vb * 4u);
    }
}

static void write_untextured_km_tri(kr_ctx *c, uint32_t vbuf, uint32_t v0, uint32_t v1, uint32_t v2) {
    (void)c;
    uint32_t vs[3] = { v0, v1, v2 };
    for (uint32_t i = 0u; i < 3u; i++) {
        uint32_t dst = vbuf + i * 32u;
        *EDIT(uint32_t, dst + 0u) = (i < 2u) ? KM_VERT_CONT : KM_VERT_END;
        *EDIT(float, dst + 4u) = *VIEW(float, vs[i] + 16u);
        *EDIT(float, dst + 8u) = *VIEW(float, vs[i] + 20u);
        *EDIT(float, dst + 12u) = *VIEW(float, vs[i] + 12u);
    }
}

/* 0x8C0634A0: DRAW_ModelPSX(model, xverts, prim_pool, ot, fade_alpha) -> next_prim */
static uint32_t draw_model_psx(kr_ctx *c, uint32_t model, uint32_t xverts,
                               uint32_t prim_pool, uint32_t ot_addr, uint8_t fade_alpha) {
    ENTER(0x8c0634a0u);
    uint32_t verts = *VIEW(uint32_t, model + 8u);
    uint32_t colors = *VIEW(uint32_t, model + 12u);
    uint32_t face = *VIEW(uint32_t, model + 20u);
    int32_t num_faces = *VIEW(int16_t, model + 4u);
    uint32_t face_end = face + (uint32_t)(num_faces * 12);
    uint32_t prim = *VIEW(uint32_t, prim_pool + 4u);

    int32_t env_u_off = *VIEW(int32_t, DRAW_ENVMAP_ADDR + 0u);
    int32_t env_v_off = *VIEW(int32_t, DRAW_ENVMAP_ADDR + 4u);
    int32_t env_u_scale = *VIEW(int32_t, DRAW_ENVMAP_ADDR + 8u);
    int32_t env_v_scale = *VIEW(int32_t, DRAW_ENVMAP_ADDR + 12u);
    int32_t env_clut = (int16_t)(*VIEW(uint32_t, DRAW_ENVMAP_ADDR + 16u) >> 16);
    int32_t env_tpage = (int16_t)(*VIEW(uint32_t, DRAW_ENVMAP_ADDR + 20u) >> 16);
    int32_t env_tpage_add = *VIEW(int32_t, DRAW_ENVMAP_ADDR + 24u);

    while (face < face_end) {
        uint32_t i0 = *VIEW(uint16_t, face + 0u);
        uint32_t i1 = *VIEW(uint16_t, face + 2u);
        uint32_t i2 = *VIEW(uint16_t, face + 4u);
        uint32_t p0 = xverts + (i0 << 4);
        uint32_t p1 = xverts + (i1 << 4);
        uint32_t p2 = xverts + (i2 << 4);

        uint32_t clip_or = *VIEW(uint32_t, p0 + 8u) | *VIEW(uint32_t, p1 + 8u) | *VIEW(uint32_t, p2 + 8u);
        if ((clip_or & 0xFFFFEFFFu) != 0u) goto next_face;

        *EDIT(uint32_t, GTE_SXY0_ADDR) = *VIEW(uint32_t, p0);
        *EDIT(uint32_t, GTE_SXY1_ADDR) = *VIEW(uint32_t, p1);
        *EDIT(uint32_t, GTE_SXY2_ADDR) = *VIEW(uint32_t, p2);
        CALL(0x8c0614e0u);

        int32_t mac0 = *VIEW(int32_t, GTE_MAC0_ADDR);
        uint32_t sxy0 = *VIEW(uint32_t, GTE_SXY0_ADDR);
        uint32_t sxy1 = *VIEW(uint32_t, GTE_SXY1_ADDR);
        uint32_t sxy2 = *VIEW(uint32_t, GTE_SXY2_ADDR);

        if ((sxy0 & sxy1 & sxy2 & 0x80008000u) != 0u) goto next_face;
        if (((0x01E00280u - sxy0) & (0x01E00280u - sxy1) & (0x01E00280u - sxy2) & 0x80008000u) != 0u) {
            goto next_face;
        }

        uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        uint32_t flip = *VIEW(uint32_t, gt);
        if (flip == 0u) {
            if (mac0 >= 0) goto next_face;
        } else {
            if (mac0 <= 0) goto next_face;
        }

        uint8_t fflags = *VIEW(uint8_t, face + 7u);
        int32_t z0 = *VIEW(int32_t, p0 + 4u);
        int32_t z1 = *VIEW(int32_t, p1 + 4u);
        int32_t z2 = *VIEW(int32_t, p2 + 4u);
        int32_t otz;
        if ((fflags & 4u) != 0u) {
            int32_t sum_z = (int32_t)((uint32_t)z0 + (uint32_t)z1 + (uint32_t)z2);
            int32_t avg_z = (int32_t)(((int64_t)sum_z * 0x55555556LL) >> 32) + (int32_t)((uint32_t)sum_z >> 31);
            otz = sh4_shad_neg(avg_z, *VIEW(int32_t, gt + 44u));
        } else {
            int32_t mz = (z0 > z1) ? z0 : z1;
            if (z2 >= mz) mz = z2;
            otz = sh4_shad_neg(mz, *VIEW(int32_t, gt + 44u));
        }

        uint32_t tpage = 0u;
        if ((fflags & 2u) != 0u) {
            tpage = *VIEW(uint32_t, face + 8u);
            uint32_t b6 = *VIEW(uint8_t, face + 6u);
            if (b6 > 0xF4u) {
                uint32_t anim_tbl = *VIEW(uint32_t, gt + 80u);
                int32_t aidx = *VIEW(int16_t, anim_tbl + ((b6 - 0xF4u) << 5) - 14u);
                tpage += (uint32_t)(aidx << 4);
            }
            otz += (int32_t)(*VIEW(int8_t, tpage + 11u)) * 2;
        }

        int32_t ot_len = *VIEW(int32_t, gt + 40u);
        if (otz < 0 || otz >= ot_len) goto next_face;

        if (prim > *VIEW(uint32_t, prim_pool + 8u) - 52u) break;

        if ((fflags & 1u) == 0u) {
            if ((fflags & 2u) != 0u) {
                /* Flat textured (POLY_FT3, 36 bytes) */
                *EDIT(uint32_t, prim + 0u) = 8u;
                *EDIT(uint8_t, prim + 11u) = 36u;
                *EDIT(uint32_t, prim + 12u) = *VIEW(uint32_t, GTE_SXY0_ADDR);
                *EDIT(uint32_t, prim + 20u) = *VIEW(uint32_t, GTE_SXY1_ADDR);
                *EDIT(uint32_t, prim + 28u) = *VIEW(uint32_t, GTE_SXY2_ADDR);
                uint32_t col;
                if ((fflags & 8u) != 0u) {
                    col = *VIEW(uint32_t, tpage + 12u);
                } else {
                    load_normal_to_gte(c, GTE_V0_ADDR, *VIEW(uint8_t, face + 6u));
                    *EDIT(uint32_t, GTE_RGB0_ADDR) = *VIEW(uint32_t, tpage + 12u);
                    *EDIT(int32_t, GTE_IR0_ADDR) = *VIEW(int32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 24u);
                    CALL(0x8c060b40u);
                    col = *VIEW(uint32_t, GTE_RGB0_ADDR);
                }
                *EDIT(uint32_t, prim + 8u) = col;
                *EDIT(uint32_t, prim + 16u) = *VIEW(uint32_t, tpage + 0u);
                *EDIT(uint32_t, prim + 24u) = *VIEW(uint32_t, tpage + 4u);
                *EDIT(uint32_t, prim + 32u) = *VIEW(uint32_t, tpage + 8u);
                if ((fflags & 32u) != 0u) {
                    *EDIT(int16_t, prim + 18u) = (int16_t)(*VIEW(int16_t, prim + 18u) + env_tpage_add);
                }
                prim = emit_prim_to_ot(c, prim, 36u, prim_pool, ot_addr, otz);
            } else {
                /* Flat untextured (POLY_F3, 24 bytes) */
                *EDIT(uint32_t, prim + 0u) = 5u;
                *EDIT(uint8_t, prim + 11u) = 32u;
                *EDIT(uint32_t, prim + 12u) = *VIEW(uint32_t, GTE_SXY0_ADDR);
                *EDIT(uint32_t, prim + 16u) = *VIEW(uint32_t, GTE_SXY1_ADDR);
                *EDIT(uint32_t, prim + 20u) = *VIEW(uint32_t, GTE_SXY2_ADDR);
                uint32_t col;
                if ((fflags & 8u) != 0u) {
                    col = *VIEW(uint32_t, face + 8u);
                } else {
                    load_normal_to_gte(c, GTE_V0_ADDR, *VIEW(uint8_t, face + 6u));
                    *EDIT(uint32_t, GTE_RGB0_ADDR) = *VIEW(uint32_t, face + 8u);
                    *EDIT(int32_t, GTE_IR0_ADDR) = *VIEW(int32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 24u);
                    CALL(0x8c060b40u);
                    col = *VIEW(uint32_t, GTE_RGB0_ADDR);
                }
                *EDIT(uint32_t, prim + 8u) = col;
                prim = emit_prim_to_ot(c, prim, 24u, prim_pool, ot_addr, otz);
            }
        } else {
            if ((fflags & 2u) != 0u) {
                /* Gouraud textured (POLY_GT3, 44 bytes) */
                *EDIT(uint32_t, prim + 0u) = 10u;
                *EDIT(uint8_t, prim + 11u) = 0x9Cu;
                *EDIT(uint32_t, prim + 12u) = *VIEW(uint32_t, GTE_SXY0_ADDR);
                *EDIT(uint32_t, prim + 24u) = *VIEW(uint32_t, GTE_SXY1_ADDR);
                *EDIT(uint32_t, prim + 36u) = *VIEW(uint32_t, GTE_SXY2_ADDR);
                gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
                if (*VIEW(uint32_t, gt + 20u) != 0u) {
                    uint32_t idxs[3] = { i0, i1, i2 };
                    static const uint32_t col_offs[3] = { 8u, 20u, 32u };
                    for (uint32_t k = 0u; k < 3u; k++) {
                        *EDIT(uint32_t, GTE_RGB0_ADDR) = *VIEW(uint32_t, colors + (idxs[k] << 2));
                        *EDIT(int32_t, GTE_IR0_ADDR) = *VIEW(int32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 24u);
                        CALL(0x8c061560u);
                        *EDIT(uint32_t, prim + col_offs[k]) = *VIEW(uint32_t, GTE_RGB0_ADDR);
                    }
                    *EDIT(uint8_t, prim + 11u) = (uint8_t)(*VIEW(uint32_t, tpage + 12u) >> 24);
                } else if ((fflags & 8u) != 0u) {
                    uint32_t col = *VIEW(uint32_t, tpage + 12u);
                    *EDIT(uint32_t, prim + 8u) = col;
                    *EDIT(uint32_t, prim + 20u) = col;
                    *EDIT(uint32_t, prim + 32u) = col;
                } else {
                    load_normal_to_gte(c, GTE_V0_ADDR, *VIEW(uint16_t, verts + (i0 << 3) + 6u));
                    load_normal_to_gte(c, GTE_V1_ADDR, *VIEW(uint16_t, verts + (i1 << 3) + 6u));
                    load_normal_to_gte(c, GTE_V2_ADDR, *VIEW(uint16_t, verts + (i2 << 3) + 6u));
                    *EDIT(uint32_t, GTE_RGB0_ADDR) = *VIEW(uint32_t, tpage + 12u);
                    *EDIT(int32_t, GTE_IR0_ADDR) = *VIEW(int32_t, gt + 24u);
                    CALL(0x8c060d20u);
                    *EDIT(uint32_t, prim + 8u) = *VIEW(uint32_t, GTE_RGB0_ADDR);
                    *EDIT(uint32_t, prim + 20u) = *VIEW(uint32_t, GTE_RGB1_ADDR);
                    *EDIT(uint32_t, prim + 32u) = *VIEW(uint32_t, GTE_RGB2_ADDR);
                }

                if ((fflags & 16u) == 0u) {
                    *EDIT(uint32_t, prim + 16u) = *VIEW(uint32_t, tpage + 0u);
                    *EDIT(uint32_t, prim + 28u) = *VIEW(uint32_t, tpage + 4u);
                    *EDIT(uint32_t, prim + 40u) = *VIEW(uint32_t, tpage + 8u);
                    *EDIT(uint16_t, prim + 18u) = (uint16_t)fade_alpha;
                    *EDIT(uint8_t, prim + 11u) = 0x9Cu;
                    prim = emit_prim_to_ot(c, prim, 44u, prim_pool, ot_addr, otz);
                } else {
                    uint32_t base_prim = prim;
                    if ((fflags & 32u) != 0u) {
                        *EDIT(uint32_t, base_prim + 16u) = *VIEW(uint32_t, tpage + 0u);
                        *EDIT(uint32_t, base_prim + 28u) = *VIEW(uint32_t, tpage + 4u);
                        *EDIT(uint32_t, base_prim + 40u) = *VIEW(uint32_t, tpage + 8u);
                        prim = base_prim + 44u;
                        *EDIT(uint32_t, prim + 12u) = *VIEW(uint32_t, base_prim + 12u);
                        *EDIT(uint32_t, prim + 24u) = *VIEW(uint32_t, base_prim + 24u);
                        *EDIT(uint32_t, prim + 36u) = *VIEW(uint32_t, base_prim + 36u);
                        *EDIT(uint32_t, prim + 8u) = *VIEW(uint32_t, base_prim + 8u);
                        *EDIT(uint32_t, prim + 20u) = *VIEW(uint32_t, base_prim + 20u);
                        *EDIT(uint32_t, prim + 32u) = *VIEW(uint32_t, base_prim + 32u);
                        *EDIT(uint32_t, prim + 0u) = 10u;
                        *EDIT(uint8_t, prim + 11u) = 52u;
                    }
                    uint32_t env_norms = *VIEW(uint32_t, DRAW_ENV_NORMS_ADDR);
                    uint32_t idxs[3] = { i0, i1, i2 };
                    static const uint32_t uv_offs[3] = { 16u, 28u, 40u };
                    for (uint32_t k = 0u; k < 3u; k++) {
                        uint32_t naddr = env_norms + idxs[k] * 12u;
                        int32_t nx = *VIEW(int32_t, naddr + 0u);
                        int32_t ny = *VIEW(int32_t, naddr + 4u);
                        int32_t u = ((int32_t)((uint32_t)nx * (uint32_t)env_u_scale) >> 13) + env_u_off;
                        int32_t v = ((int32_t)((uint32_t)ny * (uint32_t)env_v_scale) >> 13) + env_v_off;
                        *EDIT(uint8_t, prim + uv_offs[k] + 0u) = (uint8_t)u;
                        *EDIT(uint8_t, prim + uv_offs[k] + 1u) = (uint8_t)v;
                    }
                    *EDIT(int16_t, prim + 18u) = (int16_t)env_clut;
                    *EDIT(int16_t, prim + 30u) = (int16_t)env_tpage;
                    uint8_t blend_mode = (uint8_t)((fflags & 0xC0u) >> 6);
                    if (blend_mode != 0u) {
                        uint32_t tp_val = (((uint32_t)(blend_mode - 1u)) << 5) | (uint32_t)env_tpage;
                        *EDIT(uint16_t, prim + 30u) = (uint16_t)tp_val;
                        *EDIT(uint8_t, prim + 11u) = *VIEW(uint8_t, prim + 11u) | 2u;
                    }
                    if ((fflags & 32u) != 0u) {
                        (void)emit_prim_to_ot(c, base_prim, 44u, prim_pool, ot_addr, otz);
                    }
                    *EDIT(uint16_t, prim + 18u) = (uint16_t)fade_alpha;
                    *EDIT(uint8_t, prim + 11u) = 0x9Cu;
                    prim = emit_prim_to_ot(c, prim, 44u, prim_pool, ot_addr, otz);
                }
            } else {
                /* Gouraud untextured (POLY_G3, 32 bytes) */
                *EDIT(uint32_t, prim + 0u) = 7u;
                *EDIT(uint8_t, prim + 11u) = 48u;
                *EDIT(uint32_t, prim + 12u) = *VIEW(uint32_t, GTE_SXY0_ADDR);
                *EDIT(uint32_t, prim + 20u) = *VIEW(uint32_t, GTE_SXY1_ADDR);
                *EDIT(uint32_t, prim + 28u) = *VIEW(uint32_t, GTE_SXY2_ADDR);
                if ((fflags & 8u) != 0u) {
                    uint32_t col = *VIEW(uint32_t, face + 8u);
                    *EDIT(uint32_t, prim + 8u) = col;
                    *EDIT(uint32_t, prim + 16u) = col;
                    *EDIT(uint32_t, prim + 24u) = col;
                } else {
                    load_normal_to_gte(c, GTE_V0_ADDR, *VIEW(uint16_t, verts + (i0 << 3) + 6u));
                    load_normal_to_gte(c, GTE_V1_ADDR, *VIEW(uint16_t, verts + (i1 << 3) + 6u));
                    load_normal_to_gte(c, GTE_V2_ADDR, *VIEW(uint16_t, verts + (i2 << 3) + 6u));
                    *EDIT(uint32_t, GTE_RGB0_ADDR) = *VIEW(uint32_t, face + 8u);
                    *EDIT(int32_t, GTE_IR0_ADDR) = *VIEW(int32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 24u);
                    CALL(0x8c060d20u);
                    *EDIT(uint32_t, prim + 8u) = *VIEW(uint32_t, GTE_RGB0_ADDR);
                    *EDIT(uint32_t, prim + 16u) = *VIEW(uint32_t, GTE_RGB1_ADDR);
                    *EDIT(uint32_t, prim + 24u) = *VIEW(uint32_t, GTE_RGB2_ADDR);
                }
                prim = emit_prim_to_ot(c, prim, 32u, prim_pool, ot_addr, otz);
            }
        }

    next_face:
        face += 12u;
        if (face < face_end) SPEND(1395);
    }
    return prim;
}
PORT(8c0634a0) {
    uint8_t fade_alpha = *VIEW(uint8_t, c->r[15]);
    c->r[0] = draw_model_psx(c, c->r[4], c->r[5], c->r[6], c->r[7], fade_alpha);
}

/* 0x8C064080: DC_ScreenCross2D(v0, v1, v2) -> signed 2D area */
static float dc_screen_cross_2d(kr_ctx *c, uint32_t v0, uint32_t v1, uint32_t v2) {
    ENTER(0x8c064080u);
    float x0 = *VIEW(float, v0 + 16u);
    float y0 = *VIEW(float, v0 + 20u);
    float x1 = *VIEW(float, v1 + 16u);
    float y1 = *VIEW(float, v1 + 20u);
    float x2 = *VIEW(float, v2 + 16u);
    float y2 = *VIEW(float, v2 + 20u);
    return (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0);
}
PORT(8c064080) {
    kr_setf(c, 0, dc_screen_cross_2d(c, c->r[4], c->r[5], c->r[6]));
}

/* 0x8C0640C0: DC_ClipNearEdge(dst, va, vb) — intersect edge with near plane */
static void dc_clip_near_edge(kr_ctx *c, uint32_t dst, uint32_t va, uint32_t vb) {
    ENTER(0x8c0640c0u);
    float za = *VIEW(float, va + 8u);
    float zb = *VIEW(float, vb + 8u);
    float z_near = *VIEW(float, DC_NEAR_Z_ADDR);
    float t = (za - z_near) / (za - zb);

    float ua = *VIEW(float, va + 32u);
    float ub = *VIEW(float, vb + 32u);
    *EDIT(float, dst + 32u) = (ub - ua) * t + ua;

    float va_t = *VIEW(float, va + 36u);
    float vb_t = *VIEW(float, vb + 36u);
    *EDIT(float, dst + 36u) = (vb_t - va_t) * t + va_t;

    uint32_t ca = *VIEW(uint32_t, va + 28u);
    uint32_t cb = *VIEW(uint32_t, vb + 28u);
    if (ca == cb) {
        *EDIT(uint32_t, dst + 28u) = ca;
    } else {
        int32_t tf = (int32_t)kr_ftrc_f(65536.0f * t);
        for (uint32_t k = 0u; k < 3u; k++) {
            int32_t ba = (int32_t)((ca >> (k * 8u)) & 0xFFu);
            int32_t bb = (int32_t)((cb >> (k * 8u)) & 0xFFu);
            uint32_t blended = ((uint32_t)ba << 16) + (uint32_t)(bb - ba) * (uint32_t)tf;
            *EDIT(uint8_t, dst + 28u + k) = (uint8_t)(blended >> 16);
        }
        *EDIT(uint8_t, dst + 31u) = (uint8_t)(ca >> 24);
    }

    *EDIT(float, dst + 12u) = *VIEW(float, DC_NEAR_RHW_ADDR);
    float scale = *VIEW(float, DC_NEAR_SCALE_ADDR);

    float xa = *VIEW(float, va + 0u);
    float xb = *VIEW(float, vb + 0u);
    float cx = (xb - xa) * t + xa;
    *EDIT(float, dst + 16u) = scale * cx + *VIEW(float, DC_SCREEN_CX_ADDR);

    float ya = *VIEW(float, va + 4u);
    float yb = *VIEW(float, vb + 4u);
    float cy = (yb - ya) * t + ya;
    *EDIT(float, dst + 20u) = scale * cy + *VIEW(float, DC_SCREEN_CY_ADDR);
}
PORT(8c0640c0) {
    dc_clip_near_edge(c, c->r[4], c->r[5], c->r[6]);
}

/* 0x8C0641E0: DC_WriteKmVert(dst_km, param_word, src_xvert) */
static void dc_write_km_vert(kr_ctx *c, uint32_t dst_km, uint32_t param_word, uint32_t src_v) {
    ENTER(0x8c0641e0u);
    *EDIT(uint32_t, dst_km + 0u) = param_word;
    *EDIT(float, dst_km + 4u) = *VIEW(float, src_v + 16u);
    *EDIT(float, dst_km + 8u) = *VIEW(float, src_v + 20u);
    *EDIT(float, dst_km + 12u) = *VIEW(float, src_v + 12u);
    *EDIT(float, dst_km + 16u) = *VIEW(float, src_v + 32u);
    *EDIT(float, dst_km + 20u) = *VIEW(float, src_v + 36u);
    *EDIT(uint32_t, dst_km + 24u) = *VIEW(uint32_t, src_v + 28u);
}
PORT(8c0641e0) {
    dc_write_km_vert(c, c->r[4], c->r[5], c->r[6]);
}

/* 0x8C064220: DC_ClipTri1In(prim, v_out0, v_out1, v_in, face_flags) */
static void dc_clip_tri_1in(kr_ctx *c, uint32_t prim, uint32_t v_out0, uint32_t v_out1,
                            uint32_t v_in, uint32_t face_flags) {
    ENTER(0x8c064220u);
    FRAME(80);
    uint32_t clip_a = IN_FRAME(0u);
    uint32_t clip_b = IN_FRAME(40u);

    *EDIT(uint8_t, prim + 10u) = 0u;
    c->r[4] = clip_a; c->r[5] = v_out0; c->r[6] = v_in;
    CALL(0x8c0640c0u);
    c->r[4] = clip_b; c->r[5] = v_out1; c->r[6] = v_in;
    CALL(0x8c0640c0u);

    c->r[4] = clip_b; c->r[5] = v_in; c->r[6] = clip_a;
    CALL(0x8c064080u);
    float cross = kr_f(c, 0);
    if ((face_flags & 0x0400u) != 0u) cross = -cross;
    if (0.0f > cross) {
        c->r[4] = 3u;
        CALL(0x8c062ce0u);
        uint32_t verts = c->r[0];
        if (verts != 0u) {
            *EDIT(uint32_t, prim + 12u) = verts;
            *EDIT(uint8_t, prim + 10u) = 3u;
            c->r[4] = verts + 0u;  c->r[5] = KM_VERT_CONT; c->r[6] = clip_a; CALL(0x8c0641e0u);
            c->r[4] = verts + 32u; c->r[5] = KM_VERT_CONT; c->r[6] = v_in;   CALL(0x8c0641e0u);
            c->r[4] = verts + 64u; c->r[5] = KM_VERT_END;  c->r[6] = clip_b; CALL(0x8c0641e0u);
        }
    }
}
PORT(8c064220) {
    uint32_t face_flags = *VIEW(uint32_t, c->r[15]);
    dc_clip_tri_1in(c, c->r[4], c->r[5], c->r[6], c->r[7], face_flags);
}

/* 0x8C064300: DC_ClipTri2In(prim, v_out, v_in0, v_in1, face_flags) */
static void dc_clip_tri_2in(kr_ctx *c, uint32_t prim, uint32_t v_out, uint32_t v_in0,
                            uint32_t v_in1, uint32_t face_flags) {
    ENTER(0x8c064300u);
    FRAME(80);
    uint32_t clip_a = IN_FRAME(0u);
    uint32_t clip_b = IN_FRAME(40u);

    *EDIT(uint8_t, prim + 10u) = 0u;
    c->r[4] = clip_a; c->r[5] = v_out; c->r[6] = v_in0;
    CALL(0x8c0640c0u);
    c->r[4] = clip_b; c->r[5] = v_out; c->r[6] = v_in1;
    CALL(0x8c0640c0u);

    c->r[4] = clip_b; c->r[5] = clip_a; c->r[6] = v_in0;
    CALL(0x8c064080u);
    float cross = kr_f(c, 0);
    if ((face_flags & 0x0400u) != 0u) cross = -cross;
    if (0.0f > cross) {
        c->r[4] = 4u;
        CALL(0x8c062ce0u);
        uint32_t verts = c->r[0];
        if (verts != 0u) {
            *EDIT(uint32_t, prim + 12u) = verts;
            *EDIT(uint8_t, prim + 10u) = 4u;
            c->r[4] = verts + 0u;  c->r[5] = KM_VERT_CONT; c->r[6] = clip_a; CALL(0x8c0641e0u);
            c->r[4] = verts + 32u; c->r[5] = KM_VERT_CONT; c->r[6] = v_in0;  CALL(0x8c0641e0u);
            c->r[4] = verts + 64u; c->r[5] = KM_VERT_CONT; c->r[6] = clip_b; CALL(0x8c0641e0u);
            c->r[4] = verts + 96u; c->r[5] = KM_VERT_END;  c->r[6] = v_in1;  CALL(0x8c0641e0u);
        }
    }
}
PORT(8c064300) {
    uint32_t face_flags = *VIEW(uint32_t, c->r[15]);
    dc_clip_tri_2in(c, c->r[4], c->r[5], c->r[6], c->r[7], face_flags);
}

/* 0x8C0643E0: DRAW_TerrainTreeDC(leaf_list, terrain, camera, prim_pool, ot) -> next_prim */
static uint32_t draw_terrain_tree_dc(kr_ctx *c, uint32_t leaf_list, uint32_t terrain,
                                     uint32_t camera, uint32_t prim_pool, uint32_t ot_addr) {
    ENTER(0x8c0643e0u);
    FRAME(136);
    uint32_t verts = *VIEW(uint32_t, terrain + 48u);
    uint32_t tpages = *VIEW(uint32_t, terrain + 68u);
    uint32_t colors = *VIEW(uint32_t, terrain + 52u);
    uint32_t prim = *VIEW(uint32_t, prim_pool + 4u);

    uint32_t vp[3] = { IN_FRAME(0u), IN_FRAME(40u), IN_FRAME(80u) };

    c->r[4] = *VIEW(uint32_t, camera + 104u);
    CALL(0x8c063160u);

    *EDIT(float, DC_FAR_Z_ADDR) = (float)(*VIEW(int32_t, camera + 116u));
    *EDIT(float, DC_NEAR_Z_ADDR) = 1.0f;
    *EDIT(float, DC_NEAR_RHW_ADDR) = 1.0f;
    *EDIT(float, DC_NEAR_SCALE_ADDR) = (*VIEW(float, DC_PROJ_SCALE_ADDR)) * 1.0f;

    uint32_t leaf_count = *VIEW(uint32_t, leaf_list);
    uint32_t leaf_ptr = leaf_list + 4u;
    uint32_t leaf_end = leaf_ptr + (leaf_count << 2);

    while (leaf_ptr < leaf_end) {
        uint32_t leaf = *VIEW(uint32_t, leaf_ptr);
        leaf_ptr += 4u;
        uint32_t num_faces = *VIEW(uint8_t, leaf + 13u);

        if (*VIEW(uint32_t, prim_pool + 4u) + num_faces * 52u < *VIEW(uint32_t, prim_pool + 8u)) {
            uint32_t face = *VIEW(uint32_t, leaf + 16u);
            uint32_t face_end = face + num_faces * 12u;

            while (face < face_end) {
                int16_t fflags = *VIEW(int16_t, face + 6u);
                if ((fflags & 1) != 0) goto next_tface;

                uint32_t v0_src = verts + ((uint32_t)(*VIEW(uint16_t, face + 0u)) << 3);
                uint32_t v1_src = verts + ((uint32_t)(*VIEW(uint16_t, face + 2u)) << 3);
                uint32_t v2_src = verts + ((uint32_t)(*VIEW(uint16_t, face + 4u)) << 3);

                if ((fflags & 0x0200) != 0) {
                    uint32_t tmp = vp[0];
                    vp[0] = vp[1];
                    vp[1] = vp[2];
                    vp[2] = tmp;
                    c->r[4] = v2_src;
                    c->r[5] = vp[2];
                    CALL(0x8c0101fcu);
                } else {
                    c->r[4] = v0_src; c->r[5] = vp[0]; CALL(0x8c0101fcu);
                    c->r[4] = v1_src; c->r[5] = vp[1]; CALL(0x8c0101fcu);
                    c->r[4] = v2_src; c->r[5] = vp[2]; CALL(0x8c0101fcu);
                }

                uint32_t f0 = *VIEW(uint32_t, vp[0] + 24u);
                uint32_t f1 = *VIEW(uint32_t, vp[1] + 24u);
                uint32_t f2 = *VIEW(uint32_t, vp[2] + 24u);
                if ((f0 & f1 & f2) != 0u) goto next_tface;

                uint32_t c_ptrs[3] = {
                    colors + ((uint32_t)(*VIEW(uint16_t, v0_src + 6u)) << 2),
                    colors + ((uint32_t)(*VIEW(uint16_t, v1_src + 6u)) << 2),
                    colors + ((uint32_t)(*VIEW(uint16_t, v2_src + 6u)) << 2),
                };
                uint32_t tpage = tpages + (uint32_t)(int32_t)(*VIEW(int16_t, face + 10u));

                float z0 = *VIEW(float, vp[0] + 8u);
                float z1 = *VIEW(float, vp[1] + 8u);
                float z2 = *VIEW(float, vp[2] + 8u);
                float mz;
                if (z0 > z1) {
                    mz = (z0 > z2) ? z0 : z2;
                } else {
                    mz = (z1 > z2) ? z1 : z2;
                }
                int32_t max_zi = (int32_t)kr_ftrc_f(mz);
                uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
                int32_t otz = sh4_shad_neg(max_zi, *VIEW(int32_t, gt + 44u)) +
                              ((int32_t)(*VIEW(int8_t, tpage + 11u)) << 2);
                if (otz >= *VIEW(int32_t, gt + 40u)) goto next_tface;
                if (otz < 0) otz = 0;

                if (((f0 | f1 | f2) & 0x10u) != 0u) {
                    c->r[4] = prim;
                    c->r[5] = (uint32_t)(int32_t)(*VIEW(int16_t, tpage + 6u));
                    c->r[6] = (*VIEW(uint8_t, c_ptrs[0] + 3u)) & 2u;
                    CALL(0x8c0c5ee0u);
                    uint32_t mat_h = c->r[0];

                    uint32_t v_srcs[3] = { v0_src, v1_src, v2_src };
                    static const uint32_t uv_off[3] = { 0u, 4u, 8u };
                    for (uint32_t k = 0u; k < 3u; k++) {
                        uint32_t cidx = *VIEW(uint16_t, v_srcs[k] + 6u);
                        c->r[4] = mat_h;
                        c->r[5] = colors + (cidx << 2);
                        CALL(0x8c0102c0u);
                        *EDIT(uint32_t, vp[k] + 28u) = c->r[0];

                        uint32_t ub = *VIEW(uint8_t, tpage + uv_off[k] + 0u);
                        uint32_t vb = *VIEW(uint8_t, tpage + uv_off[k] + 1u);
                        *EDIT(float, vp[k] + 32u) = *VIEW(float, *VIEW(uint32_t, DC_U_LUT_PTR_ADDR) + ub * 4u);
                        *EDIT(float, vp[k] + 36u) = *VIEW(float, *VIEW(uint32_t, DC_V_LUT_PTR_ADDR) + vb * 4u);
                    }

                    uint32_t mask = ((*VIEW(uint32_t, vp[0] + 24u) >> 4) & 1u) |
                                    (((*VIEW(uint32_t, vp[1] + 24u) & 16u) != 0u) ? 2u : 0u) |
                                    (((*VIEW(uint32_t, vp[2] + 24u) & 16u) != 0u) ? 4u : 0u);
                    if (mask >= 1u && mask <= 6u) {
                        uint32_t clip_fn = (mask == 1u || mask == 2u || mask == 4u) ? 0x8c064300u : 0x8c064220u;
                        uint32_t a1 = vp[0], a2 = vp[1], a3 = vp[2];
                        if (mask == 2u || mask == 6u) { a1 = vp[1]; a2 = vp[2]; a3 = vp[0]; }
                        else if (mask == 4u || mask == 5u) { a1 = vp[2]; a2 = vp[0]; a3 = vp[1]; }
                        ON_STACK(4) {
                            *EDIT(uint32_t, c->r[15]) = (uint32_t)(int32_t)fflags;
                            c->r[4] = prim;
                            c->r[5] = a1;
                            c->r[6] = a2;
                            c->r[7] = a3;
                            CALL(clip_fn);
                        }
                    }
                    if (*VIEW(uint8_t, prim + 10u) != 0u) {
                        prim = emit_prim_to_ot(c, prim, 24u, prim_pool, ot_addr, otz);
                    }
                } else {
                    c->r[4] = vp[0]; c->r[5] = vp[1]; c->r[6] = vp[2];
                    CALL(0x8c064080u);
                    float cross = kr_f(c, 0);
                    if ((fflags & 0x0400) != 0) cross = -cross;
                    if (!(0.0f > cross)) {
                        SPEND(35);
                        goto next_tface;
                    }

                    c->r[4] = 3u;
                    CALL(0x8c062ce0u);
                    uint32_t vbuf = c->r[0];
                    if (vbuf == 0u) {
                        SPEND(42);
                        goto next_tface;
                    }
                    *EDIT(uint32_t, prim + 12u) = vbuf;

                    c->r[4] = prim;
                    c->r[5] = (uint32_t)(int32_t)(*VIEW(int16_t, tpage + 6u));
                    c->r[6] = (*VIEW(uint8_t, c_ptrs[0] + 3u)) & 2u;
                    CALL(0x8c0c5ee0u);
                    uint32_t mat_h = c->r[0];

                    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
                    if (max_zi >= *VIEW(int32_t, gt + 12u)) {
                        for (uint32_t k = 0u; k < 3u; k++) {
                            gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
                            *EDIT(uint32_t, GTE_RGB0_ADDR) = *VIEW(uint32_t, c_ptrs[k]);
                            int32_t z_idx = sh4_shad_neg((int32_t)kr_ftrc_f(*VIEW(float, vp[k] + 8u)),
                                                         *VIEW(int32_t, gt + 44u));
                            uint32_t fog_tbl = *VIEW(uint32_t, gt + 16u);
                            *EDIT(int32_t, GTE_IR0_ADDR) = *VIEW(int16_t, fog_tbl + (uint32_t)z_idx * 2u);
                            CALL(0x8c061560u);
                            uint32_t slot = IN_FRAME(120u + k * 4u);
                            *EDIT(uint32_t, slot) = *VIEW(uint32_t, GTE_RGB0_ADDR);
                            c_ptrs[k] = slot;
                        }
                    }

                    uint32_t u_lut = *VIEW(uint32_t, DC_U_LUT_PTR_ADDR);
                    uint32_t v_lut = *VIEW(uint32_t, DC_V_LUT_PTR_ADDR);
                    static const uint32_t uv_off[3] = { 0u, 4u, 8u };
                    for (uint32_t k = 0u; k < 3u; k++) {
                        uint32_t dst = vbuf + k * 32u;
                        *EDIT(uint32_t, dst + 0u) = (k < 2u) ? KM_VERT_CONT : KM_VERT_END;
                        *EDIT(float, dst + 4u) = *VIEW(float, vp[k] + 16u);
                        *EDIT(float, dst + 8u) = *VIEW(float, vp[k] + 20u);
                        *EDIT(float, dst + 12u) = *VIEW(float, vp[k] + 12u);
                        uint32_t ub = *VIEW(uint8_t, tpage + uv_off[k] + 0u);
                        uint32_t vb = *VIEW(uint8_t, tpage + uv_off[k] + 1u);
                        *EDIT(float, dst + 16u) = *VIEW(float, u_lut + ub * 4u);
                        *EDIT(float, dst + 20u) = *VIEW(float, v_lut + vb * 4u);
                        c->r[4] = mat_h;
                        c->r[5] = c_ptrs[k];
                        CALL(0x8c0102c0u);
                        *EDIT(uint32_t, dst + 24u) = c->r[0];
                    }

                    *EDIT(uint8_t, prim + 10u) = 3u;
                    prim = emit_prim_to_ot(c, prim, 24u, prim_pool, ot_addr, otz);
                }

            next_tface:
                face += 12u;
                if (face < face_end) SPEND(1000);
            }
        }
        if (leaf_ptr < leaf_end) SPEND(1037);
    }

    *EDIT(uint32_t, prim_pool + 4u) = prim;
    return prim;
}
PORT(8c0643e0) {
    uint32_t ot_addr = *VIEW(uint32_t, c->r[15]);
    c->r[0] = draw_terrain_tree_dc(c, c->r[4], c->r[5], c->r[6], c->r[7], ot_addr);
}

/* 0x8C064CC0: DRAW_SkyDome(mat, sky_mesh, prim_pool, ot) */
static void draw_sky_dome(kr_ctx *c, uint32_t mat_addr, uint32_t sky_mesh,
                          uint32_t prim_pool, uint32_t ot_addr) {
    ENTER(0x8c064cc0u);
    int32_t num_faces = *VIEW(int16_t, sky_mesh + 2u);
    uint32_t prim = *VIEW(uint32_t, prim_pool + 4u);
    uint32_t prim_end = *VIEW(uint32_t, prim_pool + 8u);
    if (prim > prim_end - (uint32_t)(num_faces * 52)) return;

    for (uint32_t i = 0u; i < 9u; i++) {
        *EDIT(int16_t, GTE_ROT_MAT_ADDR + i * 2u) = *VIEW(int16_t, mat_addr + i * 2u);
    }
    for (uint32_t i = 0u; i < 3u; i++) {
        int32_t t = (*VIEW(int32_t, mat_addr + 20u + i * 4u)) >> 4;
        *EDIT(int32_t, DRAW_SCRATCH_MAT + 20u + i * 4u) = t;
        *EDIT(int32_t, GTE_TRANS_BASE_ADDR + 20u + i * 4u) = t;
    }

    uint32_t face = *VIEW(uint32_t, sky_mesh + 8u);
    uint32_t face_end = face + (uint32_t)(num_faces * 12);
    uint32_t verts = *VIEW(uint32_t, sky_mesh + 4u);

    while (face < face_end) {
        static const uint32_t gte_vs[3] = { GTE_V0_ADDR, GTE_V1_ADDR, GTE_V2_ADDR };
        for (uint32_t k = 0u; k < 3u; k++) {
            int32_t idx = *VIEW(int16_t, face + k * 2u);
            uint32_t src = verts + (uint32_t)(idx << 3);
            *EDIT(int16_t, gte_vs[k] + 0u) = *VIEW(int16_t, src + 0u);
            *EDIT(int16_t, gte_vs[k] + 2u) = *VIEW(int16_t, src + 2u);
            *EDIT(int16_t, gte_vs[k] + 4u) = *VIEW(int16_t, src + 4u);
        }

        CALL(0x8c060540u);

        uint32_t sxy0 = *VIEW(uint32_t, GTE_SXY0_ADDR);
        uint32_t sxy1 = *VIEW(uint32_t, GTE_SXY1_ADDR);
        uint32_t sxy2 = *VIEW(uint32_t, GTE_SXY2_ADDR);
        if ((sxy0 & sxy1 & sxy2 & 0x80008000u) == 0u &&
            (((0x01E00280u - sxy0) & (0x01E00280u - sxy1) & (0x01E00280u - sxy2) & 0x80008000u) == 0u) &&
            ((*VIEW(uint32_t, GTE_FLAG_ADDR) & 0x7E05E000u) == 0u)) {
            uint32_t tpage = *VIEW(uint32_t, face + 8u);
            if (tpage != 0u) {
                uint32_t col = *VIEW(uint32_t, tpage + 12u);
                *EDIT(uint32_t, prim + 8u) = col;
                *EDIT(uint32_t, prim + 20u) = col;
                *EDIT(uint32_t, prim + 32u) = col;
                *EDIT(uint32_t, prim + 12u) = sxy0;
                *EDIT(uint32_t, prim + 24u) = sxy1;
                *EDIT(uint32_t, prim + 36u) = sxy2;
                *EDIT(uint32_t, prim + 16u) = *VIEW(uint32_t, tpage + 0u);
                *EDIT(uint32_t, prim + 28u) = *VIEW(uint32_t, tpage + 4u);
                *EDIT(uint32_t, prim + 40u) = *VIEW(uint32_t, tpage + 8u);
                *EDIT(uint8_t, prim + 11u) = 0xB4u;

                if (*VIEW(uint32_t, DRAW_SKY_ZFLAG_ADDR) != 0u) {
                    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
                    int32_t zval = sh4_shld(*VIEW(int32_t, gt + 40u) - 20, *VIEW(int32_t, gt + 44u));
                    *EDIT(int16_t, prim + 44u) = (int16_t)zval;
                    *EDIT(int16_t, prim + 46u) = (int16_t)zval;
                    *EDIT(int16_t, prim + 48u) = (int16_t)zval;
                } else {
                    *EDIT(int16_t, prim + 44u) = *VIEW(int16_t, GTE_SZ0_ADDR);
                    *EDIT(int16_t, prim + 46u) = *VIEW(int16_t, GTE_SZ1_ADDR);
                    *EDIT(int16_t, prim + 48u) = *VIEW(int16_t, GTE_SZ2_ADDR);
                }

                uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
                int32_t tail_otz = *VIEW(int32_t, gt + 40u) - 1;
                prim = emit_prim_to_ot(c, prim, 52u, prim_pool, ot_addr, tail_otz);
            }
        }

        face += 12u;
        if (face < face_end) SPEND(193);
    }

    *EDIT(uint32_t, prim_pool + 4u) = prim;
}
PORT(8c064cc0) {
    draw_sky_dome(c, c->r[4], c->r[5], c->r[6], c->r[7]);
}

/* 0x8C064FA0: DRAW_TransformModelVertsDC(verts, xverts, model, cam_mat, mat_list, extra_mat, start_seg) */
static void draw_transform_model_verts_dc(kr_ctx *c, uint32_t verts, uint32_t xverts, uint32_t model,
                                          uint32_t cam_mat, uint32_t mat_list, uint32_t extra_mat,
                                          int32_t start_seg) {
    ENTER(0x8c064fa0u);
    uint32_t seg_base = *VIEW(uint32_t, model + 24u);
    int32_t num_segs = *VIEW(int16_t, model + 6u);
    uint32_t xvert_cur = xverts;
    int32_t seg = start_seg;
    uint32_t seg_ptr = seg_base + (uint32_t)(seg * 24);
    uint32_t mat_cur = mat_list + ((uint32_t)seg << 5);

    while (seg < num_segs) {
        int32_t last_v = *VIEW(int16_t, seg_base + (uint32_t)(seg * 24) + 10u);
        if (last_v != -1) {
            uint32_t v_start = verts + (uint32_t)((int32_t)(*VIEW(int16_t, seg_ptr + 8u)) << 3);
            uint32_t v_end = verts + (uint32_t)((int32_t)(*VIEW(int16_t, seg_ptr + 10u)) << 3);

            uint32_t src_mat = mat_cur;
            if (extra_mat != 0u) {
                c->r[4] = DRAW_SCRATCH_MAT2;
                c->r[5] = mat_cur;
                c->r[6] = extra_mat;
                CALL(0x8c094c80u);
                src_mat = DRAW_SCRATCH_MAT2;
            }

            for (uint32_t i = 0u; i < 9u; i++) {
                *EDIT(int16_t, GTE_ROT_MAT_ADDR + i * 2u) = *VIEW(int16_t, cam_mat + i * 2u);
            }
            for (uint32_t col = 0u; col < 3u; col++) {
                *EDIT(int16_t, GTE_IR_ADDR + 0u) = *VIEW(int16_t, src_mat + (col + 0u) * 2u);
                *EDIT(int16_t, GTE_IR_ADDR + 2u) = *VIEW(int16_t, src_mat + (col + 3u) * 2u);
                *EDIT(int16_t, GTE_IR_ADDR + 4u) = *VIEW(int16_t, src_mat + (col + 6u) * 2u);
                CALL(0x8c05ff20u);
                *EDIT(int16_t, DRAW_SCRATCH_MAT + (col + 0u) * 2u) = *VIEW(int16_t, GTE_IR_ADDR + 0u);
                *EDIT(int16_t, DRAW_SCRATCH_MAT + (col + 3u) * 2u) = *VIEW(int16_t, GTE_IR_ADDR + 2u);
                *EDIT(int16_t, DRAW_SCRATCH_MAT + (col + 6u) * 2u) = *VIEW(int16_t, GTE_IR_ADDR + 4u);
            }

            for (uint32_t i = 0u; i < 3u; i++) {
                *EDIT(int32_t, GTE_TRANS_BASE_ADDR + 20u + i * 4u) = *VIEW(int32_t, cam_mat + 20u + i * 4u);
            }
            for (uint32_t i = 0u; i < 4u; i++) {
                *EDIT(uint32_t, GTE_LV0_ADDR + i * 4u) = *VIEW(uint32_t, src_mat + 20u + i * 4u);
            }
            CALL(0x8c0600c0u);

            for (uint32_t i = 0u; i < 3u; i++) {
                *EDIT(int32_t, DRAW_SCRATCH_MAT + 20u + i * 4u) = *VIEW(int32_t, GTE_LV0_OUT_ADDR + i * 4u);
            }

            c->r[4] = DRAW_SCRATCH_MAT;
            CALL(0x8c063160u);

            c->r[4] = xvert_cur;
            c->r[5] = v_start;
            c->r[6] = v_end;
            CALL(0x8c010320u);
            xvert_cur = c->r[0];
        }

        seg_ptr += 24u;
        seg++;
        mat_cur += 32u;
        num_segs = *VIEW(int16_t, model + 6u);
        if (seg < num_segs) SPEND(378);
    }

    float z0 = *VIEW(float, xverts + 8u);
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    if (z0 > 0.0f) {
        int32_t q = sh4_sdiv_draw(c, *VIEW(int32_t, GTE_DQA_ADDR), (int32_t)kr_ftrc_f(z0));
        int32_t fog = q + *VIEW(int32_t, GTE_DQB_ADDR);
        if (fog > 0x1000) fog = 0x1000;
        else if (fog < 0) fog = 0;
        *EDIT(int32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 24u) = fog;
    } else {
        *EDIT(int32_t, gt + 24u) = 0;
    }
}
PORT(8c064fa0) {
    uint32_t mat_list = *VIEW(uint32_t, c->r[15] + 0u);
    uint32_t extra_mat = *VIEW(uint32_t, c->r[15] + 4u);
    int32_t start_seg = *VIEW(int32_t, c->r[15] + 8u);
    draw_transform_model_verts_dc(c, c->r[4], c->r[5], c->r[6], c->r[7], mat_list, extra_mat, start_seg);
}

/* 0x8C0653E0: DC_ScreenCross2D_Model(v0, v1, v2) -> signed 2D area (dynamic) */
static float dc_screen_cross_2d_model(kr_ctx *c, uint32_t v0, uint32_t v1, uint32_t v2) {
    ENTER(0x8c0653e0u);
    float x0 = *VIEW(float, v0 + 16u);
    float y0 = *VIEW(float, v0 + 20u);
    float x1 = *VIEW(float, v1 + 16u);
    float y1 = *VIEW(float, v1 + 20u);
    float x2 = *VIEW(float, v2 + 16u);
    float y2 = *VIEW(float, v2 + 20u);
    return (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0);
}
PORT(8c0653e0) {
    kr_setf(c, 0, dc_screen_cross_2d_model(c, c->r[4], c->r[5], c->r[6]));
}

/* 0x8C065420: DRAW_ModelDC(model, xverts, prim_pool, ot) -> next_prim (dynamic) */
static uint32_t draw_model_dc(kr_ctx *c, uint32_t model, uint32_t xverts,
                              uint32_t prim_pool, uint32_t ot_addr) {
    ENTER(0x8c065420u);
    FRAME(16);
    uint32_t face = *VIEW(uint32_t, model + 20u);
    int32_t num_faces = *VIEW(int16_t, model + 4u);
    uint32_t face_end = face + (uint32_t)(num_faces * 12);
    uint32_t prim = *VIEW(uint32_t, prim_pool + 4u);
    uint32_t colors = *VIEW(uint32_t, model + 12u);
    uint32_t verts = *VIEW(uint32_t, model + 8u);

    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    *EDIT(float, DC_FOG_FACTOR_ADDR) = (float)(*VIEW(int32_t, gt + 24u)) * kr_bits_f(0x39800000u);

    while (face < face_end) {
        uint32_t i0 = *VIEW(uint16_t, face + 0u);
        uint32_t i1 = *VIEW(uint16_t, face + 2u);
        uint32_t i2 = *VIEW(uint16_t, face + 4u);
        uint32_t v0 = xverts + (i0 << 5);
        uint32_t v1 = xverts + (i1 << 5);
        uint32_t v2 = xverts + (i2 << 5);

        uint32_t f0 = *VIEW(uint32_t, v0 + 24u);
        uint32_t f1 = *VIEW(uint32_t, v1 + 24u);
        uint32_t f2 = *VIEW(uint32_t, v2 + 24u);
        if (((f0 | f1 | f2) & 0x10u) != 0u) goto next_dc_face;
        if ((f0 & f1 & f2) != 0u) goto next_dc_face;

        c->r[4] = v0; c->r[5] = v1; c->r[6] = v2;
        CALL(0x8c0653e0u);
        float cross = kr_f(c, 0);

        gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        uint32_t flip = *VIEW(uint32_t, gt);
        if (flip == 0u) {
            if (cross > 0.0f) goto next_dc_face;
        } else {
            if (0.0f > cross) goto next_dc_face;
        }

        uint8_t fflags = *VIEW(uint8_t, face + 7u);
        float z0 = *VIEW(float, v0 + 8u);
        float z1 = *VIEW(float, v1 + 8u);
        float z2 = *VIEW(float, v2 + 8u);
        int32_t otz_shift = *VIEW(int32_t, gt + 44u);
        int32_t otz;
        if ((fflags & 4u) != 0u) {
            float avg_z = ((z0 + z1) + z2) * kr_bits_f(0x3EAAAAABu);
            otz = sh4_shad_neg((int32_t)kr_ftrc_f(avg_z), otz_shift);
        } else {
            float mz;
            if (z0 > z1) {
                mz = (z0 > z2) ? z0 : z2;
            } else {
                mz = (z1 > z2) ? z1 : z2;
            }
            otz = sh4_shad_neg((int32_t)kr_ftrc_f(mz), otz_shift);
        }

        uint32_t tpage = 0u;
        if ((fflags & 2u) != 0u) {
            tpage = *VIEW(uint32_t, face + 8u);
            uint32_t b6 = *VIEW(uint8_t, face + 6u);
            if (b6 > 0xF4u) {
                uint32_t anim_tbl = *VIEW(uint32_t, gt + 80u);
                int32_t aidx = *VIEW(int16_t, anim_tbl + ((b6 - 0xF4u) << 5) - 14u);
                tpage += (uint32_t)(aidx << 4);
            }
            otz += (int32_t)(*VIEW(int8_t, tpage + 11u)) * 2;
        }

        if (otz >= *VIEW(int32_t, gt + 40u)) goto next_dc_face;
        if (otz < 0) otz = 0;

        if (prim > *VIEW(uint32_t, prim_pool + 8u) - 52u) return prim;

        if ((fflags & 1u) == 0u) {
            if ((fflags & 2u) != 0u) {
                /* Flat textured */
                c->r[4] = 3u;
                CALL(0x8c062ce0u);
                uint32_t vbuf = c->r[0];
                if (vbuf == 0u) goto next_dc_face;
                *EDIT(uint32_t, prim + 12u) = vbuf;

                c->r[4] = prim;
                c->r[5] = (uint32_t)(int32_t)(*VIEW(int16_t, tpage + 6u));
                c->r[6] = 0u;
                CALL(0x8c0c5ee0u);
                uint32_t mat_h = c->r[0];
                apply_alt_palette_override(c, prim);

                uint32_t col;
                if ((fflags & 8u) != 0u) {
                    c->r[4] = mat_h;
                    c->r[5] = tpage + 12u;
                    CALL(0x8c0102c0u);
                    col = c->r[0];
                } else {
                    c->r[4] = *VIEW(uint32_t, DC_NORM_TABLE_ADDR) + ((uint32_t)(*VIEW(uint8_t, face + 6u)) << 4);
                    c->r[5] = tpage + 12u;
                    c->r[6] = mat_h;
                    CALL(0x8c010418u);
                    col = c->r[0];
                }
                *EDIT(uint32_t, vbuf + 24u) = col;
                *EDIT(uint32_t, vbuf + 56u) = col;
                *EDIT(uint32_t, vbuf + 88u) = col;

                int8_t zb = *VIEW(int8_t, tpage + 11u);
                float rhw0, rhw1, rhw2;
                if (zb != 0) {
                    float dz = (float)sh4_shld((int32_t)zb, *VIEW(int32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 44u) + 1);
                    rhw0 = 1.0f / (z0 + dz);
                    rhw1 = 1.0f / (z1 + dz);
                    rhw2 = 1.0f / (z2 + dz);
                } else {
                    rhw0 = *VIEW(float, v0 + 12u);
                    rhw1 = *VIEW(float, v1 + 12u);
                    rhw2 = *VIEW(float, v2 + 12u);
                }
                write_textured_km_tri(c, vbuf, v0, v1, v2, rhw0, rhw1, rhw2, tpage);
                *EDIT(uint8_t, prim + 10u) = 3u;
                prim = emit_prim_to_ot(c, prim, 24u, prim_pool, ot_addr, otz);
            } else {
                /* Flat untextured */
                c->r[4] = 3u;
                CALL(0x8c062ce0u);
                uint32_t vbuf = c->r[0];
                if (vbuf == 0u) goto next_dc_face;
                *EDIT(uint32_t, prim + 12u) = vbuf;

                c->r[4] = prim;
                c->r[5] = 0u;
                CALL(0x8c0c6120u);
                uint32_t mat_h = c->r[0];

                uint32_t col;
                if ((fflags & 8u) != 0u) {
                    c->r[4] = mat_h;
                    c->r[5] = face + 8u;
                    CALL(0x8c010300u);
                    col = c->r[0];
                } else {
                    c->r[4] = *VIEW(uint32_t, DC_NORM_TABLE_ADDR) + ((uint32_t)(*VIEW(uint8_t, face + 6u)) << 4);
                    c->r[5] = face + 8u;
                    c->r[6] = mat_h;
                    CALL(0x8c01050cu);
                    col = c->r[0];
                }
                *EDIT(uint32_t, vbuf + 24u) = col;
                *EDIT(uint32_t, vbuf + 56u) = col;
                *EDIT(uint32_t, vbuf + 88u) = col;

                write_untextured_km_tri(c, vbuf, v0, v1, v2);
                *EDIT(uint8_t, prim + 10u) = 3u;
                prim = emit_prim_to_ot(c, prim, 24u, prim_pool, ot_addr, otz);
            }
        } else {
            if ((fflags & 2u) != 0u) {
                /* Gouraud textured */
                c->r[4] = 3u;
                CALL(0x8c062ce0u);
                uint32_t vbuf = c->r[0];
                if (vbuf == 0u) {
                    SPEND(25);
                    goto next_dc_face;
                }
                *EDIT(uint32_t, prim + 12u) = vbuf;

                c->r[4] = prim;
                c->r[5] = (uint32_t)(int32_t)(*VIEW(int16_t, tpage + 6u));
                c->r[6] = 0u;
                CALL(0x8c0c5ee0u);
                uint32_t mat_h = c->r[0];
                apply_alt_palette_override(c, prim);

                gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
                if (*VIEW(uint32_t, gt + 20u) != 0u) {
                    uint32_t idxs[3] = { i0, i1, i2 };
                    for (uint32_t k = 0u; k < 3u; k++) {
                        *EDIT(uint32_t, GTE_RGB0_ADDR) = *VIEW(uint32_t, colors + (idxs[k] << 2));
                        *EDIT(int32_t, GTE_IR0_ADDR) = *VIEW(int32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 24u);
                        CALL(0x8c061560u);
                        *EDIT(uint32_t, IN_FRAME(k * 4u)) = *VIEW(uint32_t, GTE_RGB0_ADDR);
                    }
                    for (uint32_t k = 0u; k < 3u; k++) {
                        c->r[4] = mat_h;
                        c->r[5] = IN_FRAME(k * 4u);
                        CALL(0x8c0102c0u);
                        *EDIT(uint32_t, vbuf + k * 32u + 24u) = c->r[0];
                    }
                } else if ((fflags & 8u) != 0u) {
                    c->r[4] = mat_h;
                    c->r[5] = tpage + 12u;
                    CALL(0x8c0102c0u);
                    uint32_t col = c->r[0];
                    *EDIT(uint32_t, vbuf + 24u) = col;
                    *EDIT(uint32_t, vbuf + 56u) = col;
                    *EDIT(uint32_t, vbuf + 88u) = col;
                } else {
                    uint32_t idxs[3] = { i0, i1, i2 };
                    for (uint32_t k = 0u; k < 3u; k++) {
                        uint32_t nidx = *VIEW(uint16_t, verts + (idxs[k] << 3) + 6u);
                        c->r[4] = *VIEW(uint32_t, DC_NORM_TABLE_ADDR) + (nidx << 4);
                        c->r[5] = tpage + 12u;
                        c->r[6] = mat_h;
                        CALL(0x8c010418u);
                        *EDIT(uint32_t, vbuf + k * 32u + 24u) = c->r[0];
                    }
                }

                int8_t zb = *VIEW(int8_t, tpage + 11u);
                float rhw0, rhw1, rhw2;
                if (zb != 0) {
                    float dz = (float)sh4_shld((int32_t)zb, *VIEW(int32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 44u) + 1);
                    rhw0 = 1.0f / (z0 + dz);
                    rhw1 = 1.0f / (z1 + dz);
                    rhw2 = 1.0f / (z2 + dz);
                } else {
                    rhw0 = *VIEW(float, v0 + 12u);
                    rhw1 = *VIEW(float, v1 + 12u);
                    rhw2 = *VIEW(float, v2 + 12u);
                }
                write_textured_km_tri(c, vbuf, v0, v1, v2, rhw0, rhw1, rhw2, tpage);
                *EDIT(uint8_t, prim + 10u) = 3u;
                prim = emit_prim_to_ot(c, prim, 24u, prim_pool, ot_addr, otz);
            } else {
                /* Gouraud untextured */
                c->r[4] = 3u;
                CALL(0x8c062ce0u);
                uint32_t vbuf = c->r[0];
                if (vbuf == 0u) goto next_dc_face;
                *EDIT(uint32_t, prim + 12u) = vbuf;

                c->r[4] = prim;
                c->r[5] = 0u;
                CALL(0x8c0c6120u);
                uint32_t mat_h = c->r[0];

                if ((fflags & 8u) != 0u) {
                    c->r[4] = mat_h;
                    c->r[5] = face + 8u;
                    CALL(0x8c010300u);
                    uint32_t col = c->r[0];
                    *EDIT(uint32_t, vbuf + 24u) = col;
                    *EDIT(uint32_t, vbuf + 56u) = col;
                    *EDIT(uint32_t, vbuf + 88u) = col;
                } else {
                    uint32_t idxs[3] = { i0, i1, i2 };
                    for (uint32_t k = 0u; k < 3u; k++) {
                        uint32_t nidx = *VIEW(uint16_t, verts + (idxs[k] << 3) + 6u);
                        c->r[4] = *VIEW(uint32_t, DC_NORM_TABLE_ADDR) + (nidx << 4);
                        c->r[5] = face + 8u;
                        c->r[6] = mat_h;
                        CALL(0x8c01050cu);
                        *EDIT(uint32_t, vbuf + k * 32u + 24u) = c->r[0];
                    }
                }
                write_untextured_km_tri(c, vbuf, v0, v1, v2);
                *EDIT(uint8_t, prim + 10u) = 3u;
                prim = emit_prim_to_ot(c, prim, 24u, prim_pool, ot_addr, otz);
            }
        }

    next_dc_face:
        face += 12u;
        if (face < face_end) SPEND(1344);
    }

    return prim;
}
PORT(8c065420) {
    c->r[0] = draw_model_dc(c, c->r[4], c->r[5], c->r[6], c->r[7]);
}

/* 0x8C065F80: DRAW_InstanceModel(instance, cam_mat, xverts, prim_pool, ot, extra_mat, light_param) */
static void draw_instance_model(kr_ctx *c, uint32_t instance, uint32_t cam_mat, uint32_t xverts,
                                uint32_t prim_pool, uint32_t ot_addr, uint32_t extra_mat,
                                uint32_t light_param) {
    ENTER(0x8c065f80u);
    uint32_t obj = *VIEW(uint32_t, instance + 28u);
    uint32_t model = *VIEW(uint32_t, instance + 168u);
    uint32_t verts = *VIEW(uint32_t, model + 8u);
    uint32_t inst_mat = *VIEW(uint32_t, instance + 48u);

    *EDIT(uint32_t, instance + 172u) = light_param;
    *EDIT(uint8_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x180CBu) = 0u;

    c->r[4] = 0u;
    CALL(0x8c095640u);

    if ((*VIEW(uint32_t, obj) & 0x40000000u) != 0u) {
        *EDIT(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 20u) = 1u;
    }

    uint32_t start_seg = (*VIEW(int16_t, model + 46u) != 0) ? 1u : 0u;

    if (extra_mat != 0u) {
        ON_STACK(12) {
            *EDIT(uint32_t, c->r[15] + 0u) = inst_mat;
            *EDIT(uint32_t, c->r[15] + 4u) = extra_mat;
            *EDIT(uint32_t, c->r[15] + 8u) = start_seg;
            c->r[4] = verts; c->r[5] = xverts; c->r[6] = model; c->r[7] = cam_mat;
            CALL(0x8c094ec0u);
        }
        uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        *EDIT(uint32_t, gt + 80u) = *VIEW(uint32_t, instance + 48u);
        *EDIT(uint32_t, gt) = 1u;
        int32_t water_z = *VIEW(int32_t, gt + 0x1813Cu + 12u);
        if (water_z == 0) {
            uint32_t draw_fn = *VIEW(uint32_t, gt + 0x17E90u);
            c->r[4] = model; c->r[5] = xverts; c->r[6] = prim_pool; c->r[7] = ot_addr;
            CALL(draw_fn);
            *EDIT(uint32_t, prim_pool + 4u) = c->r[0];
        } else {
            uint32_t cam = *VIEW(uint32_t, gt + 100u);
            for (uint32_t i = 0u; i < 9u; i++) {
                *EDIT(int16_t, GTE_ROT_MAT_ADDR + i * 2u) = *VIEW(int16_t, cam + 16u + i * 2u);
            }
            for (uint32_t i = 0u; i < 3u; i++) {
                *EDIT(int16_t, GTE_V0_ADDR + i * 2u) = *VIEW(int16_t, instance + 88u + i * 2u);
            }
            CALL(0x8c05ffc0u);
            int32_t rx = *VIEW(int32_t, GTE_V0_OUT_ADDR);
            gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
            cam = *VIEW(uint32_t, gt + 100u);
            int32_t dist = rx - *VIEW(int32_t, cam + 80u);
            int32_t w = *VIEW(int32_t, gt + 0x18148u);
            int32_t limit = *VIEW(int32_t, cam + 116u) - (int32_t)(*VIEW(int16_t, model + 38u));
            if (dist + w < limit) {
                int32_t old_ot_len = *VIEW(int32_t, gt + 40u);
                *EDIT(int32_t, gt + 40u) = old_ot_len - (w >> 2);
                uint32_t adj_ot = ot_addr + (((uint32_t)w & 0xFFFFFFFCu) << 1);
                uint32_t draw_fn = *VIEW(uint32_t, gt + 0x17E90u);
                c->r[4] = model; c->r[5] = xverts; c->r[6] = prim_pool; c->r[7] = adj_ot;
                CALL(draw_fn);
                *EDIT(uint32_t, prim_pool + 4u) = c->r[0];
                *EDIT(int32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 40u) = old_ot_len;
            }
        }
        *EDIT(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR)) = 0u;
    } else {
        uint32_t inst_flags2 = *VIEW(uint32_t, instance + 24u);
        uint32_t obj_flags = *VIEW(uint32_t, obj + 4u);
        if ((((obj_flags & 8u) != 0u) || ((inst_flags2 & 0x1000u) != 0u)) && ((inst_flags2 & 32u) == 0u)) {
            uint32_t cam = *VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 100u);
            ON_STACK(12) {
                *EDIT(uint32_t, c->r[15] + 0u) = inst_mat;
                *EDIT(uint32_t, c->r[15] + 4u) = extra_mat;
                *EDIT(uint32_t, c->r[15] + 8u) = start_seg;
                c->r[4] = verts; c->r[5] = xverts; c->r[6] = model; c->r[7] = cam_mat;
                CALL(0x8c094ec0u);
            }
            *EDIT(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 80u) = *VIEW(uint32_t, instance + 48u);

            int32_t fade;
            uint32_t cur_flags2 = *VIEW(uint32_t, instance + 24u);
            if ((cur_flags2 & 0x1000u) != 0u) {
                uint8_t timer = *VIEW(uint8_t, instance + 0x93u);
                if (timer == 0u) {
                    if (*VIEW(uint8_t, instance + 0x91u) == 0u) {
                        uint32_t parent = *VIEW(uint32_t, instance + 32u);
                        if (parent != 0u) {
                            *EDIT(uint32_t, parent + 24u) = *VIEW(uint32_t, parent + 24u) | 0x00078000u;
                        }
                        *EDIT(uint32_t, instance + 16u) = (*VIEW(uint32_t, instance + 16u) & 0xFFFFFBFFu) | 0x30u;
                        fade = 0;
                    } else {
                        *EDIT(uint32_t, instance + 24u) = cur_flags2 & 0xFFFFEFFFu;
                        fade = 255;
                    }
                } else {
                    uint8_t cur = *VIEW(uint8_t, instance + 0x90u);
                    uint8_t step = *VIEW(uint8_t, instance + 0x92u);
                    fade = (int32_t)cur;
                    uint8_t next = (*VIEW(uint8_t, instance + 0x91u) != 0u)
                                       ? (uint8_t)(cur + step)
                                       : (uint8_t)(cur - step);
                    *EDIT(uint8_t, instance + 0x90u) = next;
                    *EDIT(uint8_t, instance + 0x93u) = (uint8_t)(timer - 1u);
                }
            } else {
                int32_t dx = *VIEW(int16_t, instance + 88u) - *VIEW(int16_t, cam + 0u);
                int32_t dy = *VIEW(int16_t, instance + 90u) - *VIEW(int16_t, cam + 2u);
                int32_t dz = *VIEW(int16_t, instance + 92u) - *VIEW(int16_t, cam + 4u);
                uint32_t d2 = (uint32_t)(dx * dx) + (uint32_t)(dy * dy) + (uint32_t)(dz * dz);
                c->r[4] = d2;
                CALL(0x8c08ede0u);
                int32_t dist = ((int32_t)c->r[0]) >> 6;
                int32_t max_d = *VIEW(int16_t, obj + 26u);
                int32_t span = (max_d < 0 ? (max_d + 3) : max_d) >> 2;
                int32_t start_d = max_d - span;
                if (dist > max_d) {
                    fade = -1;
                } else if (dist < start_d) {
                    fade = 255;
                } else {
                    fade = 255 - sh4_sdiv_draw(c, (dist - start_d) * 255, span);
                }
            }

            if (fade == 255) {
                uint32_t draw_fn = *VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x17E90u);
                c->r[4] = model; c->r[5] = xverts; c->r[6] = prim_pool; c->r[7] = ot_addr;
                CALL(draw_fn);
                *EDIT(uint32_t, prim_pool + 4u) = c->r[0];
            } else if (fade >= 0) {
                ON_STACK(4) {
                    *EDIT(uint32_t, c->r[15]) = (uint32_t)fade;
                    c->r[4] = model; c->r[5] = xverts; c->r[6] = prim_pool; c->r[7] = ot_addr;
                    CALL(0x8c0634a0u);
                }
                *EDIT(uint32_t, prim_pool + 4u) = c->r[0];
            }
        } else if ((*VIEW(uint32_t, instance + 20u) & 0x0100u) != 0u) {
            ON_STACK(12) {
                *EDIT(uint32_t, c->r[15] + 0u) = inst_mat;
                *EDIT(uint32_t, c->r[15] + 4u) = extra_mat;
                *EDIT(uint32_t, c->r[15] + 8u) = start_seg;
                c->r[4] = verts; c->r[5] = xverts; c->r[6] = model; c->r[7] = cam_mat;
                CALL(0x8c094ec0u);
            }
            uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
            *EDIT(uint32_t, gt + 80u) = *VIEW(uint32_t, instance + 48u);
            ON_STACK(12) {
                *EDIT(uint32_t, c->r[15] + 0u) = *VIEW(uint8_t, gt + 0x180C8u);
                *EDIT(uint32_t, c->r[15] + 4u) = *VIEW(uint8_t, gt + 0x180C9u);
                *EDIT(uint32_t, c->r[15] + 8u) = *VIEW(uint8_t, gt + 0x180CAu);
                c->r[4] = model; c->r[5] = xverts; c->r[6] = prim_pool; c->r[7] = ot_addr;
                CALL(0x8c078ba0u);
            }
            *EDIT(uint32_t, prim_pool + 4u) = c->r[0];
        } else if ((*VIEW(int8_t, instance + 0xDAu) > 0) || ((inst_flags2 & 32u) != 0u)) {
            uint32_t dc_xverts = *VIEW(uint32_t, DC_DRAW_BUF_ADDR);
            ON_STACK(12) {
                *EDIT(uint32_t, c->r[15] + 0u) = inst_mat;
                *EDIT(uint32_t, c->r[15] + 4u) = extra_mat;
                *EDIT(uint32_t, c->r[15] + 8u) = start_seg;
                c->r[4] = verts; c->r[5] = dc_xverts; c->r[6] = model; c->r[7] = cam_mat;
                CALL(0x8c064fa0u);
            }
            *EDIT(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 80u) = *VIEW(uint32_t, instance + 48u);
            CALL(0x8c0103d4u);
            CALL(0x8c010404u);
            c->r[4] = model;
            c->r[5] = *VIEW(uint32_t, DC_DRAW_BUF_ADDR);
            c->r[6] = prim_pool;
            c->r[7] = ot_addr;
            CALL(0x8c065420u);
            *EDIT(uint32_t, prim_pool + 4u) = c->r[0];
        } else if ((*VIEW(uint32_t, DRAW_OLD_CODE_ADDR) & 2u) != 0u) {
            *EDIT(int32_t, DRAW_ENVMAP_ADDR + 24u) = (int32_t)(*VIEW(int8_t, instance + 0xDBu)) << 6;
            ON_STACK(12) {
                *EDIT(uint32_t, c->r[15] + 0u) = inst_mat;
                *EDIT(uint32_t, c->r[15] + 4u) = extra_mat;
                *EDIT(uint32_t, c->r[15] + 8u) = start_seg;
                c->r[4] = verts; c->r[5] = xverts; c->r[6] = model; c->r[7] = cam_mat;
                CALL(0x8c094ec0u);
            }
            uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
            *EDIT(uint32_t, gt + 80u) = *VIEW(uint32_t, instance + 48u);
            uint32_t draw_fn = *VIEW(uint32_t, gt + 0x17E90u);
            c->r[4] = model; c->r[5] = xverts; c->r[6] = prim_pool; c->r[7] = ot_addr;
            CALL(draw_fn);
            *EDIT(uint32_t, prim_pool + 4u) = c->r[0];
        } else {
            *EDIT(int32_t, DC_PAL_SLOT_ADDR) = *VIEW(int8_t, instance + 0xDBu);
            uint32_t dc_xverts = *VIEW(uint32_t, DC_DRAW_BUF_ADDR);
            ON_STACK(12) {
                *EDIT(uint32_t, c->r[15] + 0u) = inst_mat;
                *EDIT(uint32_t, c->r[15] + 4u) = extra_mat;
                *EDIT(uint32_t, c->r[15] + 8u) = start_seg;
                c->r[4] = verts; c->r[5] = dc_xverts; c->r[6] = model; c->r[7] = cam_mat;
                CALL(0x8c064fa0u);
            }
            *EDIT(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 80u) = *VIEW(uint32_t, instance + 48u);
            CALL(0x8c0103d4u);
            CALL(0x8c010404u);
            c->r[4] = model;
            c->r[5] = *VIEW(uint32_t, DC_DRAW_BUF_ADDR);
            c->r[6] = prim_pool;
            c->r[7] = ot_addr;
            CALL(0x8c065420u);
            *EDIT(uint32_t, prim_pool + 4u) = c->r[0];
        }
    }

    *EDIT(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 20u) = 0u;
}
PORT(8c065f80) {
    uint32_t ot_addr = *VIEW(uint32_t, c->r[15] + 0u);
    uint32_t extra_mat = *VIEW(uint32_t, c->r[15] + 4u);
    uint32_t light_param = *VIEW(uint32_t, c->r[15] + 8u);
    draw_instance_model(c, c->r[4], c->r[5], c->r[6], c->r[7], ot_addr, extra_mat, light_param);
}

/* 0x8C066520: DRAW_GradQuad2D(col_top, col_bot, x, y, y1, w, ot, prim) -> next_prim or 0 */
static uint32_t draw_grad_quad_2d(kr_ctx *c, uint32_t col_top, uint32_t col_bot,
                                  int32_t x, int32_t y, int32_t y1, int32_t w,
                                  uint32_t ot_entry, uint32_t prim) {
    ENTER(0x8c066520u);
    FRAME(8);
    *EDIT(uint32_t, IN_FRAME(0u)) = col_top;
    *EDIT(uint32_t, IN_FRAME(4u)) = col_bot;

    c->r[4] = 4u;
    CALL(0x8c062ce0u);
    uint32_t vbuf = c->r[0];
    if (vbuf == 0u) return 0u;

    *EDIT(uint32_t, prim + 12u) = vbuf;
    c->r[4] = prim;
    c->r[5] = 0u;
    CALL(0x8c0c6120u);
    uint32_t mat_h = c->r[0];

    c->r[4] = mat_h; c->r[5] = IN_FRAME(0u); CALL(0x8c010300u);
    uint32_t c_top = c->r[0];
    c->r[4] = mat_h; c->r[5] = IN_FRAME(4u); CALL(0x8c010300u);
    uint32_t c_bot = c->r[0];

    float fx = (float)x;
    float fy = (float)y;
    float fx1 = fx + (float)w;
    float fy1 = (float)y1;
    float fz = kr_bits_f(0x358637BDu); /* 1e-6f */

    *EDIT(uint32_t, vbuf + 0u)  = KM_VERT_CONT;
    *EDIT(float,    vbuf + 4u)  = fx;
    *EDIT(float,    vbuf + 8u)  = fy;
    *EDIT(float,    vbuf + 12u) = fz;
    *EDIT(uint32_t, vbuf + 24u) = c_top;

    *EDIT(uint32_t, vbuf + 32u) = KM_VERT_CONT;
    *EDIT(float,    vbuf + 36u) = fx1;
    *EDIT(float,    vbuf + 40u) = fy;
    *EDIT(float,    vbuf + 44u) = fz;
    *EDIT(uint32_t, vbuf + 56u) = c_top;

    *EDIT(uint32_t, vbuf + 64u) = KM_VERT_CONT;
    *EDIT(float,    vbuf + 68u) = fx;
    *EDIT(float,    vbuf + 72u) = fy1;
    *EDIT(float,    vbuf + 76u) = fz;
    *EDIT(uint32_t, vbuf + 88u) = c_bot;

    *EDIT(uint32_t, vbuf + 96u)  = KM_VERT_END;
    *EDIT(float,    vbuf + 100u) = fx1;
    *EDIT(float,    vbuf + 104u) = fy1;
    *EDIT(float,    vbuf + 108u) = fz;
    *EDIT(uint32_t, vbuf + 120u) = c_bot;

    *EDIT(uint8_t, prim + 10u) = 4u;
    if (*VIEW(uint32_t, DRAW_HOOK_FLAG_ADDR) != 0u) {
        c->r[4] = prim;
        CALL(0x8c0c2740u);
    }
    *EDIT(uint32_t, prim + 4u) = *VIEW(uint32_t, ot_entry + 4u);
    *EDIT(uint32_t, prim + 0u) = 40u;
    *EDIT(uint32_t, ot_entry + 4u) = prim;
    return prim + 40u;
}
PORT(8c066520) {
    int32_t y1 = *VIEW(int32_t, c->r[15] + 0u);
    int32_t w = *VIEW(int32_t, c->r[15] + 4u);
    uint32_t ot_entry = *VIEW(uint32_t, c->r[15] + 8u);
    uint32_t prim = *VIEW(uint32_t, c->r[15] + 12u);
    c->r[0] = draw_grad_quad_2d(c, c->r[4], c->r[5], (int32_t)c->r[6], (int32_t)c->r[7], y1, w, ot_entry, prim);
}

/* 0x8C066660: DEBUG_SetCursor(col, row) */
static void debug_set_cursor(kr_ctx *c, uint32_t col, uint32_t row) {
    ENTER(0x8c066660u);
    *EDIT(uint32_t, DBG_CURSOR_COL_ADDR) = col;
    *EDIT(uint32_t, DBG_CURSOR_ROW_ADDR) = row;
}
PORT(8c066660) {
    debug_set_cursor(c, c->r[4], c->r[5]);
}
