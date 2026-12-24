/* OpenMagicalRacingTour's port: debug overlays, debug menu actions, pad
 * disconnect handling, and camera utilities.
 *
 * Covers all 55 reached routines in 0x8C068000..0x8C06DD9F.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "b2_common.h"

#include <string.h>

/* ---- Globals in 1ST_READ.BIN (Dreamcast US V1.001) ------------------------------------------ */

#define ADDR_GAME_TRACKER_PTR   0x8C12380Cu
#define ADDR_DEBUG_CODE_FLAGS   0x8C123804u
#define ADDR_PAD_IGNORE_FLAG    0x8C123818u
#define ADDR_DEBUG_MENU_CTX     0x8C13BD9Cu
#define ADDR_DEBUG_MENU_PLAYER  0x8C13BDA0u
#define ADDR_DEBUG_MENU_STATE   0x8C13BDA4u
#define ADDR_DEBUG_MENU_INDEX   0x8C13BDA8u
#define ADDR_DEBUG_MENU_ITEMS   0x8C13BDB0u
#define ADDR_PAD_RETRY_TIMER    0x8C13CA00u
#define ADDR_PAD_PREV_MASK      0x8C13CA04u
#define ADDR_PROFILE_TIMERS     0x8C13CA08u
#define ADDR_GAME_MODE          0x8C13CE78u
#define ADDR_SPLIT_SCREEN_COUNT 0x8C13D094u
#define ADDR_DEBUG_CUBE_OBJ     0x8C13D298u
#define ADDR_DEBUG_SPHERE_OBJ   0x8C13D2A0u
#define ADDR_LEVEL_NAME_TABLE   0x8C1770E4u
#define ADDR_PAUSE_PAD_ACTIVE   0x8C1CDA50u
#define ADDR_PAUSE_SAVED_STATE  0x8C1CDA54u
#define ADDR_CAM_SHAKE_TABLE    0x8C1CDADCu
#define ADDR_CAM_SHAKE_LAST     0x8C1CDB54u
#define ADDR_CAM_GLOBAL_2       0x8C1CDB9Cu
#define ADDR_CAM_GLOBAL_3       0x8C1CDCD0u
#define ADDR_CAM_GLOBAL_0       0x8C1CDE84u
#define ADDR_CAM_GLOBAL_1       0x8C1CDFB8u
#define ADDR_TRACK_BOX_LIST     0x8C1CED28u
#define ADDR_NUM_PLAYERS        0x8C1CF2B8u

#define ADDR_PROJ_DIST_I32      0x8C1A9578u
#define ADDR_PROJ_DIST_F32      0x8C0100A0u
#define ADDR_HALF_PROJ_I32      0x8C1A89C8u
#define ADDR_HALF_PROJ_F32      0x8C0100C4u

/* ---- Read-only strings in 1ST_READ.BIN ------------------------------------------------------ */

#define STR_POLY_COUNT_FMT      0x8C117C20u /* "$\n\t\t\t\t\t %d polys\n" */
#define STR_ANGLE_OPEN          0x8C117C34u /* "<" */
#define STR_ANGLE_CLOSE         0x8C117C38u /* ">" */
#define STR_ANGLE_NONE          0x8C117C3Cu /* "<N O N E>" */
#define STR_QUOTE               0x8C117C48u /* "\"" */
#define STR_QUOTE_NONE          0x8C117C4Cu /* "\"N O N E\"" */
#define STR_USE_NEW_CODE        0x8C117C7Cu /* "use new code" */
#define STR_USE_OLD_CODE        0x8C117C8Cu /* "use old code" */
#define STR_TAG_ISAT            0x8C117CCCu /* "isat____" */
#define STR_TAG_LOOK            0x8C117CD8u /* "look" */
#define STR_TAG_WHENDONE        0x8C117CE0u /* "whendone" */
#define STR_TAG_ATSTART         0x8C117CECu /* "atstart_" */
#define STR_TAG_NOSKIP          0x8C117CF8u /* "noskip__" */
#define STR_TAG_NOFAST          0x8C117D04u /* "nofast__" */

/* ---- External routine addresses ------------------------------------------------------------- */

#define FN_EXIT_GAME            0x8C05CFC0u
#define FN_PAD_DISCONNECT_MASK  0x8C05E420u
#define FN_GAME_POLL_INPUT      0x8C05FA80u
#define FN_PAD_RESET_STATE      0x8C05FEC0u
#define FN_PAD_GET_PORT_MAP     0x8C05FEE0u
#define FN_ROT_MATRIX_Z         0x8C0622C0u
#define FN_SCALE_MATRIX         0x8C062900u
#define FN_DRAW_MODEL_TRIS      0x8C071DC0u
#define FN_FONT_PRINT           0x8C07D640u
#define FN_FONT_SET_CURSOR      0x8C07DF80u
#define FN_FONT_PRINT_CENTERED  0x8C07E060u
#define FN_FONT_SET_Y_SCALE     0x8C07E180u
#define FN_DEBUG_RESET_MENU     0x8C0847E0u
#define FN_PARSE_LEVEL_NAME     0x8C084BC0u
#define FN_REQ_LEVEL_ENUM       0x8C084C60u
#define FN_REQ_LEVEL_NAME       0x8C084D20u
#define FN_CLEAR_PAUSE_SFX      0x8C084E80u
#define FN_RAND                 0x8C084FA0u
#define FN_GET_SCREEN_W         0x8C085AC0u
#define FN_GET_SCREEN_H         0x8C085AE0u
#define FN_SIGNAL_HANDLE        0x8C09C6A0u
#define FN_LEVEL_UNLOAD_HOOK    0x8C089660u
#define FN_RACE_WIN_FINISH      0x8C089FE0u
#define FN_RACE_SET_BONUS       0x8C08BC40u
#define FN_RACE_TRIGGER_END     0x8C08BCA0u
#define FN_RACE_IS_SPECIAL      0x8C08CDE0u
#define FN_DEBUG_PREP_COLLISION 0x8C08D7E0u
#define FN_LIGHT_UPDATE_PROJ    0x8C08E700u
#define FN_MATH_ATAN2           0x8C08EB40u
#define FN_MATH_SQRT            0x8C08EDE0u
#define FN_MATH_SQRT_SHIFT      0x8C08EEA0u
#define FN_MAT_IDENTITY         0x8C08F4E0u
#define FN_VEC_NORMALIZE        0x8C0905C0u
#define FN_VEC_CROSS            0x8C090620u
#define FN_TIMER_PAUSE          0x8C097AE0u
#define FN_TIMER_RESUME         0x8C097B20u
#define FN_LEVEL_LOOKUP_BY_NAME 0x8C098480u
#define FN_SPLINE_GET_POINT     0x8C09D540u
#define FN_SPLINE_GET_ROT       0x8C09EE60u
#define FN_SPLINE_ADVANCE_ROT   0x8C09F200u
#define FN_GET_SECONDS          0x8C09FB80u
#define FN_DEBUG_TOGGLE_AI_OFF  0x8C0A5D40u
#define FN_DEBUG_GET_AI_MODE    0x8C0A7800u
#define FN_DEBUG_SET_AI_MODE    0x8C0A7840u
#define FN_DEBUG_FORCE_ACTION   0x8C0A7A20u
#define FN_PLAYER_WIN_SETUP     0x8C0A9D00u
#define FN_GET_PLAYER_STATE     0x8C0ADCC0u
#define FN_GET_LOCALIZED_STR    0x8C0B4E40u
#define FN_PAUSE_MENU_TICK      0x8C0B5780u
#define FN_PAUSE_MENU_IS_OPEN   0x8C0B81A0u
#define FN_PAUSE_MENU_OPEN_STD  0x8C0B81C0u
#define FN_PAUSE_MENU_OPEN_ALT  0x8C0B8260u
#define FN_SHOW_OVERLAY_MSG     0x8C0B8400u
#define FN_PAUSE_GET_OWNER_PAD  0x8C0B86E0u
#define FN_PAUSE_SET_OWNER_PAD  0x8C0B8700u
#define FN_PAUSE_CAN_UNPAUSE    0x8C0B92A0u
#define FN_SFX_PLAY_2D          0x8C0D5F80u
#define FN_SFX_PAUSE_ALL        0x8C0D6880u
#define FN_SFX_RESUME_ALL       0x8C0D68C0u
#define FN_MUSIC_PAUSE          0x8C0D6D00u
#define FN_MUSIC_RESUME         0x8C0D6D20u
#define FN_AUDIO_SHUTDOWN       0x8C0D6D60u

/* ---- Local helpers -------------------------------------------------------------------------- */

static inline int32_t dbg_max3_i32(int32_t a, int32_t b, int32_t d) {
    int32_t m = (a > b) ? a : b;
    return (d >= m) ? d : m;
}

static inline int32_t dbg_quarter_center(int32_t val, int32_t dim) {
    int32_t half = dim / 2;
    return (((val - half) >> 1) >> 1) + half;
}

static inline void dbg_call_line3d(kr_ctx *c, uint32_t r, uint32_t g, uint32_t b,
                                   int16_t x0, int16_t y0, int16_t z0,
                                   int16_t x1, int16_t y1, int16_t z1) {
    ON_STACK(20) {
        *EDIT(int32_t, c->r[15] + 0u) = (int32_t)y0;
        *EDIT(int32_t, c->r[15] + 4u) = (int32_t)z0;
        *EDIT(int32_t, c->r[15] + 8u) = (int32_t)x1;
        *EDIT(int32_t, c->r[15] + 12u) = (int32_t)y1;
        *EDIT(int32_t, c->r[15] + 16u) = (int32_t)z1;
        c->r[4] = r;
        c->r[5] = g;
        c->r[6] = b;
        c->r[7] = (uint32_t)(int32_t)x0;
        CALL(0x8C06AF80u);
    }
}

static inline void dbg_call_aabb(kr_ctx *c, uint32_t r, uint32_t g, uint32_t b,
                                 int16_t x0, int16_t y0, int16_t z0,
                                 int16_t x1, int16_t y1, int16_t z1) {
    dbg_call_line3d(c, r, g, b, x0, y0, z0, x1, y0, z0);
    dbg_call_line3d(c, r, g, b, x0, y1, z0, x1, y1, z0);
    dbg_call_line3d(c, r, g, b, x0, y0, z1, x1, y0, z1);
    dbg_call_line3d(c, r, g, b, x0, y1, z1, x1, y1, z1);
    dbg_call_line3d(c, r, g, b, x0, y0, z0, x0, y1, z0);
    dbg_call_line3d(c, r, g, b, x0, y0, z1, x0, y1, z1);
    dbg_call_line3d(c, r, g, b, x0, y0, z0, x0, y0, z1);
    dbg_call_line3d(c, r, g, b, x0, y1, z0, x0, y1, z1);
    dbg_call_line3d(c, r, g, b, x1, y0, z0, x1, y1, z0);
    dbg_call_line3d(c, r, g, b, x1, y0, z1, x1, y1, z1);
    dbg_call_line3d(c, r, g, b, x1, y0, z0, x1, y0, z1);
    dbg_call_line3d(c, r, g, b, x1, y1, z0, x1, y1, z1);
}

static inline void dbg_font_print_str(kr_ctx *c, uint32_t str_addr) {
    ON_STACK(4) {
        *EDIT(uint32_t, c->r[15]) = str_addr;
        CALL(FN_FONT_PRINT);
    }
}

static inline void dbg_call_scale_xy(kr_ctx *c, uint32_t fn, uint32_t addr) {
    c->r[4] = addr;
    CALL(fn);
}

/* ---- Debug geometry & overlay draw routines ------------------------------------------------- */

/* 0x8C068000: DEBUG_DrawRadarArc(unused, radius, prim, ot_slot, start_ang, end_ang) */
static uint32_t debug_draw_radar_arc(kr_ctx *c, int32_t radius, uint32_t prim,
                                     uint32_t ot_slot, int32_t start_ang, int32_t end_ang) {
    ENTER(0x8C068000u);
    FRAME(100);

    int32_t step = radius * 0x6488;
    if (step < 0) step += 127;
    step = (step >> 7) >> 7;

    int32_t prev_x = ((radius * b2_cos4096(start_ang)) >> 7) + 0x140000;
    int32_t prev_y = ((radius * b2_sin4096(start_ang)) >> 7) + 0xF0000;
    int32_t cur_x = prev_x;
    int32_t cur_y = prev_y;

    for (int32_t ang = start_ang; ang < end_ang; ) {
        int32_t tangent = ang + 1024;
        cur_x += (step * b2_cos4096(tangent)) >> 12;
        cur_y += (step * b2_sin4096(tangent)) >> 12;

        *EDIT(uint32_t, prim + 0x08u) = 0x40FFFFFFu;
        *EDIT(int16_t, prim + 0x0Cu) = (int16_t)(cur_x >> 12);
        *EDIT(int16_t, prim + 0x0Eu) = (int16_t)(cur_y >> 12);
        *EDIT(int16_t, prim + 0x10u) = (int16_t)(prev_x >> 12);
        *EDIT(int16_t, prim + 0x12u) = (int16_t)(prev_y >> 12);

        prev_x = cur_x;
        prev_y = cur_y;

        b2_dc_submit_prim(c, prim);
        b2_ot_link(ot_slot, prim, 20u);
        prim += 20u;

        ang += 32;
        if (ang < end_ang) SPEND(579);
    }

    return prim;
}
PORT(8c068000) {
    int32_t start_ang = *VIEW(int32_t, c->r[15] + 0u);
    int32_t end_ang = *VIEW(int32_t, c->r[15] + 4u);
    c->r[0] = debug_draw_radar_arc(c, (int32_t)c->r[5], c->r[6], c->r[7], start_ang, end_ang);
}

/* 0x8C068920: DEBUG_DrawRadar(gameTracker, ot_slot) */
static void debug_draw_radar(kr_ctx *c, uint32_t gt, uint32_t ot_slot) {
    ENTER(0x8C068920u);
    FRAME(152);

    uint32_t prim_pool = *VIEW(uint32_t, gt + 0x74u);
    uint32_t cam = *VIEW(uint32_t, gt + 0x64u);
    uint32_t inst = *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x68u) + 4u);

    if ((*VIEW(uint32_t, gt + 0x18034u) & 128u) == 0u) return;

    uint32_t rot_mat = IN_FRAME(0);
    c->r[4] = rot_mat;
    CALL(FN_MAT_IDENTITY);

    uint32_t cam_src = *VIEW(uint32_t, gt + 0x58u);
    int16_t cam_rz = *VIEW(int16_t, cam_src + 0x0Cu);
    c->r[4] = (uint32_t)(int32_t)(-cam_rz);
    c->r[5] = rot_mat;
    CALL(FN_ROT_MATRIX_Z);

    uint32_t prim = *VIEW(uint32_t, prim_pool + 4u);
    while (inst != 0u) {
        if (prim >= *VIEW(uint32_t, prim_pool + 8u) - 52u) break;

        int16_t dx = (int16_t)(*VIEW(int16_t, inst + 0x58u) - *VIEW(int16_t, cam + 0u));
        int16_t dy = (int16_t)(*VIEW(int16_t, inst + 0x5Au) - *VIEW(int16_t, cam + 2u));
        int16_t dz = (int16_t)(*VIEW(int16_t, inst + 0x5Cu) - *VIEW(int16_t, cam + 4u));

        b2_gte_load_rt(rot_mat);
        b2_gte_set_v(B2_GTE_V0_ADDR, dx, dy, dz);
        CALL(B2_GTE_MVMVA_V0);

        int16_t rx = *VIEW(int16_t, B2_GTE_MAC_ADDR + 0u);
        int16_t ry = *VIEW(int16_t, B2_GTE_MAC_ADDR + 4u);
        int16_t sx = (int16_t)((rx >> 7) + 320);
        int16_t sy = (int16_t)((-ry >> 7) + 240);

        *EDIT(uint32_t, prim + 0x08u) = 0x4CFFFFFFu;
        *EDIT(uint32_t, prim + 0x1Cu) = 0x55555555u;
        *EDIT(int16_t, prim + 0x0Cu) = sx;
        *EDIT(int16_t, prim + 0x0Eu) = sy;
        uint32_t packed = *VIEW(uint32_t, prim + 0x0Cu);
        *EDIT(uint32_t, prim + 0x10u) = packed;
        *EDIT(uint32_t, prim + 0x14u) = packed;
        *EDIT(uint32_t, prim + 0x18u) = packed;
        *EDIT(int16_t, prim + 0x10u) = (int16_t)(sx - 3);
        *EDIT(int16_t, prim + 0x12u) = (int16_t)(sy - 3);
        *EDIT(int16_t, prim + 0x14u) = (int16_t)(sx + 3);
        *EDIT(int16_t, prim + 0x16u) = (int16_t)(sy - 3);

        b2_dc_submit_prim(c, prim);
        b2_ot_link(ot_slot, prim, 32u);

        c->r[4] = inst;
        c->r[5] = (uint32_t)(int32_t)sx;
        c->r[6] = (uint32_t)(int32_t)sy;
        c->r[7] = 0u;
        CALL(0x8C06C5A0u);

        prim += 32u;
        inst = *VIEW(uint32_t, inst + 8u);
        if (inst != 0u) SPEND(256);
    }

    if (prim < *VIEW(uint32_t, prim_pool + 8u) - 52u) {
        int32_t far_plane = *VIEW(int32_t, cam + 0x74u);
        int32_t proj = *VIEW(int32_t, cam + 0x78u);
        int32_t q = b2_sdiv(c, (far_plane * 640) >> 1, proj);
        *EDIT(uint32_t, prim + 0x08u) = 0x40FFFFFFu;
        *EDIT(int16_t, prim + 0x0Cu) = (int16_t)((q >> 7) + 320);
        *EDIT(int16_t, prim + 0x0Eu) = (int16_t)((-far_plane >> 7) + 240);
        *EDIT(int16_t, prim + 0x10u) = 320;
        *EDIT(int16_t, prim + 0x12u) = 240;
        b2_dc_submit_prim(c, prim);
        b2_ot_link(ot_slot, prim, 20u);
        prim += 20u;
    }

    if (prim < *VIEW(uint32_t, prim_pool + 8u) - 52u) {
        int32_t far_plane = *VIEW(int32_t, cam + 0x74u);
        int32_t proj = *VIEW(int32_t, cam + 0x78u);
        int32_t q = b2_sdiv(c, -((far_plane * 640) >> 1), proj);
        *EDIT(uint32_t, prim + 0x08u) = 0x40FFFFFFu;
        *EDIT(int16_t, prim + 0x0Cu) = (int16_t)((q >> 7) + 320);
        *EDIT(int16_t, prim + 0x0Eu) = (int16_t)((-far_plane >> 7) + 240);
        *EDIT(int16_t, prim + 0x10u) = 320;
        *EDIT(int16_t, prim + 0x12u) = 240;
        b2_dc_submit_prim(c, prim);
        b2_ot_link(ot_slot, prim, 20u);
        prim += 20u;
    }

    static const int32_t arc_radii[3] = { 0x2710, 0x2EE0, 0x1770 };
    static const int32_t arc_start[3] = { 2350, 2350, -302 };
    static const int32_t arc_end[3] = { 3794, 3794, 2350 };
    for (int i = 0; i < 3; i++) {
        if (prim < *VIEW(uint32_t, prim_pool + 8u)) {
            ON_STACK(8) {
                *EDIT(int32_t, c->r[15] + 0u) = arc_start[i];
                *EDIT(int32_t, c->r[15] + 4u) = arc_end[i];
                c->r[4] = gt;
                c->r[5] = (uint32_t)arc_radii[i];
                c->r[6] = prim;
                c->r[7] = ot_slot;
                CALL(0x8C068000u);
                prim = c->r[0];
            }
        }
    }

    *EDIT(uint32_t, prim_pool + 4u) = prim;
}
PORT(8c068920) { debug_draw_radar(c, c->r[4], c->r[5]); }

/* 0x8C068D60: DEBUG_DrawAxes(gameTracker, ot) */
static void debug_draw_axes(kr_ctx *c, uint32_t gt, uint32_t ot) {
    ENTER(0x8C068D60u);
    FRAME(296);

    uint32_t inst = *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x68u) + 4u);
    uint32_t cam_mat = *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x64u) + 0x68u);
    uint32_t prim_pool = *VIEW(uint32_t, gt + 0x74u);
    uint32_t prim = *VIEW(uint32_t, prim_pool + 4u);

    if ((*VIEW(uint32_t, gt + 0x18038u) & 0x4000u) != 0u) {
        b2_gte_load_rt(cam_mat);
        *EDIT(int32_t, B2_GTE_TR_ADDR + 0u) = 0;
        *EDIT(int32_t, B2_GTE_TR_ADDR + 4u) = 0;
        *EDIT(int32_t, B2_GTE_TR_ADDR + 8u) = 2048;

        b2_gte_set_v(B2_GTE_V0_ADDR, 0, 0, 0);
        CALL(B2_GTE_RTPS);
        uint32_t origin = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);

        b2_gte_set_v(B2_GTE_V0_ADDR, 300, 0, 0);
        b2_gte_set_v(B2_GTE_V1_ADDR, 0, 300, 0);
        b2_gte_set_v(B2_GTE_V2_ADDR, 0, 0, 300);
        CALL(B2_GTE_RTPT);
        uint32_t px = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
        uint32_t py = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);
        uint32_t pz = *VIEW(uint32_t, B2_GTE_SXY2_ADDR);

        uint32_t slot = ot + 800u;
        const uint32_t colors[3] = { 0x40FFFFFFu, 0x400000A0u, 0x40A00000u };
        const uint32_t tips[3] = { py, pz, px };
        for (int i = 0; i < 3; i++) {
            *EDIT(uint32_t, prim + 0x08u) = colors[i];
            *EDIT(uint32_t, prim + 0x0Cu) = tips[i];
            *EDIT(uint32_t, prim + 0x10u) = origin;
            b2_dc_submit_prim(c, prim);
            b2_ot_link(slot, prim, 20u);
            prim += 20u;
        }
    }

    *EDIT(uint32_t, prim_pool + 4u) = prim;

    if ((*VIEW(uint32_t, gt + 0x18034u) & 256u) == 0u) return;

    while (inst != 0u) {
        if (prim >= *VIEW(uint32_t, prim_pool + 8u) - 104u) break;

        uint32_t inst_mat = *VIEW(uint32_t, inst + 0x30u);
        if (inst_mat != 0u) {
            int16_t comp_m[9];
            int32_t comp_t[3];
            b2_gte_comp_matrix(c, cam_mat, inst_mat, comp_m, comp_t);
            b2_gte_load_rt_arr(comp_m);
            b2_gte_load_tr_arr(comp_t);

            b2_gte_set_v(B2_GTE_V0_ADDR, 0, 0, 0);
            CALL(B2_GTE_RTPS);
            if ((*VIEW(uint32_t, B2_GTE_FLAG_ADDR) & 0x60000u) == 0u) {
                int32_t ot_shift = *VIEW(int32_t, gt + 0x2Cu);
                int32_t ot_size = *VIEW(int32_t, gt + 0x28u);
                int32_t otz = (*VIEW(int32_t, B2_GTE_SZ1_ADDR) >> ot_shift) - 20;
                if (otz > 0 && otz < ot_size) {
                    uint32_t origin = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
                    b2_gte_set_v(B2_GTE_V0_ADDR, 300, 0, 0);
                    b2_gte_set_v(B2_GTE_V1_ADDR, 0, 300, 0);
                    b2_gte_set_v(B2_GTE_V2_ADDR, 0, 0, 300);
                    CALL(B2_GTE_RTPT);
                    if ((*VIEW(uint32_t, B2_GTE_FLAG_ADDR) & 0x60000u) == 0u) {
                        int32_t max_sz = dbg_max3_i32(
                            *VIEW(int32_t, B2_GTE_SZ1_ADDR),
                            *VIEW(int32_t, B2_GTE_SZ2_ADDR),
                            *VIEW(int32_t, B2_GTE_SZ3_ADDR));
                        int32_t otz2 = (max_sz >> ot_shift) - 20;
                        if (otz2 > 0 && otz2 < ot_size) {
                            uint32_t px = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
                            uint32_t py = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);
                            uint32_t pz = *VIEW(uint32_t, B2_GTE_SXY2_ADDR);
                            uint32_t slot = ot + (uint32_t)(otz2 * 8);
                            const uint32_t colors[3] = { 0x40FFFFFFu, 0x400000A0u, 0x40A00000u };
                            const uint32_t tips[3] = { py, pz, px };
                            for (int i = 0; i < 3; i++) {
                                *EDIT(uint32_t, prim + 0x08u) = colors[i];
                                *EDIT(uint32_t, prim + 0x0Cu) = tips[i];
                                *EDIT(uint32_t, prim + 0x10u) = origin;
                                b2_dc_submit_prim(c, prim);
                                b2_ot_link(slot, prim, 20u);
                                prim += 20u;
                            }
                        }
                    }
                }
            }
        }

        inst = *VIEW(uint32_t, inst + 8u);
        if (inst != 0u) SPEND(595);
    }

    *EDIT(uint32_t, prim_pool + 4u) = prim;
}
PORT(8c068d60) { debug_draw_axes(c, c->r[4], c->r[5]); }

/* 0x8C0695C0: DEBUG_ProjectSegmentOrigin(gameTracker, inst, seg_idx, out_sxy) */
static int32_t debug_project_segment_origin(kr_ctx *c, uint32_t gt, uint32_t inst,
                                            int16_t seg_idx, uint32_t out_sxy) {
    ENTER(0x8C0695C0u);
    FRAME(120);

    uint32_t cam_mat = *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x64u) + 0x68u);
    uint32_t seg_mat = *VIEW(uint32_t, inst + 0x30u) + (uint32_t)((int32_t)seg_idx << 5);

    int16_t comp_m[9];
    int32_t comp_t[3];
    b2_gte_comp_matrix(c, cam_mat, seg_mat, comp_m, comp_t);
    b2_gte_load_rt_arr(comp_m);
    b2_gte_load_tr_arr(comp_t);

    b2_gte_set_v(B2_GTE_V0_ADDR, 0, 0, 0);
    CALL(B2_GTE_RTPS);
    *EDIT(uint32_t, out_sxy) = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);

    int32_t ot_shift = *VIEW(int32_t, gt + 0x2Cu);
    return (*VIEW(int32_t, B2_GTE_SZ1_ADDR) >> ot_shift) - 20;
}
PORT(8c0695c0) {
    c->r[0] = (uint32_t)debug_project_segment_origin(c, c->r[4], c->r[5], (int16_t)c->r[6], c->r[7]);
}

/* 0x8C069940: DEBUG_DrawSkeleton(gameTracker, ot) */
static void debug_draw_skeleton(kr_ctx *c, uint32_t gt, uint32_t ot) {
    ENTER(0x8C069940u);
    FRAME(76);

    uint32_t prim_pool = *VIEW(uint32_t, gt + 0x74u);
    if ((*VIEW(uint32_t, gt + 0x18034u) & 512u) == 0u) return;

    uint32_t inst = *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x68u) + 4u);
    uint32_t prim = *VIEW(uint32_t, prim_pool + 4u);
    uint32_t sxy_child = IN_FRAME(0);
    uint32_t sxy_parent = IN_FRAME(4);

    while (inst != 0u) {
        uint32_t obj = *VIEW(uint32_t, inst + 0x1Cu);
        if (*VIEW(uint32_t, obj + 0x14u) != 0u) {
            int16_t model_idx = *VIEW(int16_t, inst + 0xA2u);
            uint32_t model_list = *VIEW(uint32_t, obj + 0x10u);
            uint32_t model = *VIEW(uint32_t, model_list + (uint32_t)((int32_t)model_idx << 2));
            int16_t num_segs = *VIEW(int16_t, model + 6u);
            int32_t seg_idx = 0;

            while (seg_idx < num_segs) {
                if (prim <= *VIEW(uint32_t, prim_pool + 8u) - 52u) {
                    uint32_t seg = *VIEW(uint32_t, model + 0x18u) + (uint32_t)(seg_idx * 24);
                    int16_t parent = *VIEW(int16_t, seg + 0x12u);
                    if (parent != -1) {
                        int32_t ot_size = *VIEW(int32_t, gt + 0x28u);
                        c->r[4] = gt;
                        c->r[5] = inst;
                        c->r[6] = (uint32_t)(int32_t)(int16_t)seg_idx;
                        c->r[7] = sxy_child;
                        CALL(0x8C0695C0u);
                        int32_t otz = (int32_t)c->r[0];
                        if (otz > 0 && otz < ot_size) {
                            c->r[4] = gt;
                            c->r[5] = inst;
                            c->r[6] = (uint32_t)(int32_t)parent;
                            c->r[7] = sxy_parent;
                            CALL(0x8C0695C0u);
                            otz = (int32_t)c->r[0];
                            if (otz > 0 && otz < ot_size) {
                                uint32_t p0 = *VIEW(uint32_t, sxy_child);
                                uint32_t p1 = *VIEW(uint32_t, sxy_parent);
                                *EDIT(uint32_t, prim + 0x08u) = 0x4CFFFFFFu;
                                *EDIT(uint32_t, prim + 0x1Cu) = 0x55555555u;
                                *EDIT(uint32_t, prim + 0x0Cu) = p0;
                                *EDIT(uint32_t, prim + 0x10u) = p1;
                                *EDIT(uint32_t, prim + 0x14u) = p1;
                                *EDIT(uint32_t, prim + 0x18u) = p1;
                                b2_dc_submit_prim(c, prim);
                                b2_ot_link(ot + (uint32_t)(otz * 8), prim, 32u);
                                prim += 32u;
                            }
                        }
                    }
                }
                seg_idx++;
                if (seg_idx < num_segs) SPEND(93);
            }
        }

        inst = *VIEW(uint32_t, inst + 8u);
        if (inst != 0u) SPEND(120);
    }

    *EDIT(uint32_t, prim_pool + 4u) = prim;
}
PORT(8c069940) { debug_draw_skeleton(c, c->r[4], c->r[5]); }

/* 0x8C069AA0: DEBUG_DrawBoundingBoxes(gameTracker) */
static void debug_draw_bounding_boxes(kr_ctx *c, uint32_t gt) {
    ENTER(0x8C069AA0u);
    FRAME(72);

    if ((*VIEW(uint32_t, gt + 0x18034u) & 1024u) == 0u) return;

    uint32_t inst = *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x68u) + 4u);
    while (inst != 0u) {
        int16_t cx = *VIEW(int16_t, inst + 0xC8u);
        int16_t cy = *VIEW(int16_t, inst + 0xCCu);
        int16_t cz = *VIEW(int16_t, inst + 0xD0u);
        int16_t hx = *VIEW(int16_t, inst + 0xD4u);
        int16_t hy = *VIEW(int16_t, inst + 0xD6u);
        int16_t hz = *VIEW(int16_t, inst + 0xD8u);

        dbg_call_aabb(c, 255u, 255u, 255u,
                      (int16_t)(cx - hx), (int16_t)(cy - hy), (int16_t)(cz - hz),
                      (int16_t)(cx + hx), (int16_t)(cy + hy), (int16_t)(cz + hz));

        inst = *VIEW(uint32_t, inst + 8u);
        if (inst != 0u) SPEND(269);
    }
}
PORT(8c069aa0) { debug_draw_bounding_boxes(c, c->r[4]); }

/* 0x8C069D20: DEBUG_DrawCollision(gameTracker, ot) */
static void debug_draw_collision(kr_ctx *c, uint32_t gt, uint32_t ot) {
    ENTER(0x8C069D20u);
    FRAME(492);

    if ((*VIEW(uint32_t, gt + 0x18034u) & 32u) == 0u) return;

    uint32_t sphere_obj = *VIEW(uint32_t, ADDR_DEBUG_SPHERE_OBJ);
    uint32_t cube_obj = *VIEW(uint32_t, ADDR_DEBUG_CUBE_OBJ);
    if (sphere_obj == 0u || cube_obj == 0u) return;

    c->r[4] = gt;
    CALL(FN_DEBUG_PREP_COLLISION);

    uint32_t sphere_model = *VIEW(uint32_t, *VIEW(uint32_t, sphere_obj + 0x10u));
    uint32_t cube_model = *VIEW(uint32_t, *VIEW(uint32_t, cube_obj + 0x10u));
    uint32_t inst = *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x68u) + 4u);
    uint32_t prim_pool = *VIEW(uint32_t, gt + 0x74u);
    uint32_t cam_mat = *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x64u) + 0x68u);

    if (inst == 0u) return;

    uint32_t sph_mat_addr = IN_FRAME(0);    /* 32 bytes */
    uint32_t sph_scale_addr = IN_FRAME(32); /* 12 bytes */
    uint32_t box_mat_addr = IN_FRAME(48);   /* 32 bytes */
    uint32_t box_comp_addr = IN_FRAME(80);  /* 32 bytes (adjacent to box_mat+0x20) */
    uint32_t box_scale_addr = IN_FRAME(112);/* 12 bytes */

    while (inst != 0u) {
        uint32_t obj = *VIEW(uint32_t, inst + 0x1Cu);
        int16_t model_idx = *VIEW(int16_t, inst + 0xA2u);
        uint32_t model = *VIEW(uint32_t, *VIEW(uint32_t, obj + 0x10u) + (uint32_t)((int32_t)model_idx << 2));
        uint32_t seg_mat = *VIEW(uint32_t, inst + 0x30u);

        if (seg_mat != 0u) {
            int16_t num_segs = *VIEW(int16_t, model + 6u);
            uint32_t seg = *VIEW(uint32_t, model + 0x18u);
            uint32_t seg_end = seg + (uint32_t)((int32_t)num_segs * 24);

            while (seg < seg_end) {
                uint32_t hinfo = *VIEW(uint32_t, seg + 0x14u);
                if (hinfo != 0u) {
                    int16_t seg_view_m[9];
                    int32_t seg_view_t[3];
                    b2_gte_comp_matrix(c, cam_mat, seg_mat, seg_view_m, seg_view_t);

                    /* 1. Collision spheres */
                    uint32_t num_spheres = *VIEW(uint32_t, hinfo + 8u);
                    if (num_spheres != 0u) {
                        uint32_t need = num_spheres * (uint32_t)(int32_t)(*VIEW(int16_t, sphere_model + 4u)) * 52u;
                        if (*VIEW(uint32_t, prim_pool + 4u) < *VIEW(uint32_t, prim_pool + 8u) - need) {
                            uint32_t sph = *VIEW(uint32_t, hinfo + 12u);
                            uint32_t sph_end = sph + (num_spheres << 4);
                            while (sph < sph_end) {
                                memcpy(kr_port_edit(sph_mat_addr, 32u), kr_port_view(cam_mat, 32u), 32u);
                                b2_gte_load_rt_arr(seg_view_m);
                                b2_gte_load_tr_arr(seg_view_t);
                                b2_gte_set_v(B2_GTE_V0_ADDR,
                                             *VIEW(int16_t, sph + 8u),
                                             *VIEW(int16_t, sph + 10u),
                                             *VIEW(int16_t, sph + 12u));
                                CALL(B2_GTE_TRANS_MUL);
                                *EDIT(int32_t, sph_mat_addr + 0x14u) = *VIEW(int32_t, B2_GTE_MAC_ADDR + 0u);
                                *EDIT(int32_t, sph_mat_addr + 0x18u) = *VIEW(int32_t, B2_GTE_MAC_ADDR + 4u);
                                *EDIT(int32_t, sph_mat_addr + 0x1Cu) = *VIEW(int32_t, B2_GTE_MAC_ADDR + 8u);

                                uint32_t rad = *VIEW(uint16_t, sph + 14u);
                                *EDIT(uint32_t, sph_scale_addr + 0u) = rad;
                                *EDIT(uint32_t, sph_scale_addr + 4u) = rad;
                                *EDIT(uint32_t, sph_scale_addr + 8u) = rad;
                                c->r[4] = sph_mat_addr;
                                c->r[5] = sph_scale_addr;
                                CALL(FN_SCALE_MATRIX);

                                b2_gte_load_rt(sph_mat_addr);
                                b2_gte_load_tr(sph_mat_addr + 0x14u);

                                c->r[4] = *VIEW(uint32_t, sphere_model + 0x18u);
                                c->r[5] = prim_pool;
                                c->r[6] = sphere_model;
                                c->r[7] = ot;
                                CALL(FN_DRAW_MODEL_TRIS);
                                *EDIT(uint32_t, prim_pool + 4u) = c->r[0];

                                sph += 16u;
                                if (sph < sph_end) SPEND(245);
                            }
                        }
                    }

                    /* 2. Collision triangles */
                    uint32_t num_faces = *VIEW(uint32_t, hinfo + 0u);
                    if (num_faces != 0u) {
                        uint32_t prim = *VIEW(uint32_t, prim_pool + 4u);
                        if (prim < *VIEW(uint32_t, prim_pool + 8u) - num_faces * 52u) {
                            b2_gte_load_rt_arr(seg_view_m);
                            b2_gte_load_tr_arr(seg_view_t);
                            uint32_t verts = *VIEW(uint32_t, model + 8u);
                            uint32_t face = *VIEW(uint32_t, hinfo + 4u);
                            uint32_t face_end = face + num_faces * 12u;
                            int32_t ot_shift = *VIEW(int32_t, gt + 0x2Cu);
                            int32_t ot_size = *VIEW(int32_t, gt + 0x28u);

                            while (face < face_end) {
                                uint32_t v0 = verts + (uint32_t)((int32_t)(*VIEW(int16_t, face + 0u)) * 8);
                                uint32_t v1 = verts + (uint32_t)((int32_t)(*VIEW(int16_t, face + 2u)) * 8);
                                uint32_t v2 = verts + (uint32_t)((int32_t)(*VIEW(int16_t, face + 4u)) * 8);
                                b2_gte_set_v(B2_GTE_V0_ADDR, *VIEW(int16_t, v0), *VIEW(int16_t, v0 + 2u), *VIEW(int16_t, v0 + 4u));
                                b2_gte_set_v(B2_GTE_V1_ADDR, *VIEW(int16_t, v1), *VIEW(int16_t, v1 + 2u), *VIEW(int16_t, v1 + 4u));
                                b2_gte_set_v(B2_GTE_V2_ADDR, *VIEW(int16_t, v2), *VIEW(int16_t, v2 + 2u), *VIEW(int16_t, v2 + 4u));
                                CALL(B2_GTE_RTPT);

                                if ((*VIEW(uint32_t, B2_GTE_FLAG_ADDR) & 0x60000u) == 0u) {
                                    CALL(B2_GTE_NCLIP);
                                    if (*VIEW(int32_t, B2_GTE_MAC0_ADDR) < 0) {
                                        int32_t max_sz = dbg_max3_i32(
                                            *VIEW(int32_t, B2_GTE_SZ1_ADDR),
                                            *VIEW(int32_t, B2_GTE_SZ2_ADDR),
                                            *VIEW(int32_t, B2_GTE_SZ3_ADDR));
                                        int32_t otz = (max_sz >> ot_shift) - 20;
                                        if (otz > 0 && otz < ot_size) {
                                            uint32_t p0 = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
                                            *EDIT(uint32_t, prim + 0x08u) = 0x4CFFFFFFu;
                                            *EDIT(uint32_t, prim + 0x1Cu) = 0x55555555u;
                                            *EDIT(uint32_t, prim + 0x0Cu) = p0;
                                            *EDIT(uint32_t, prim + 0x10u) = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);
                                            *EDIT(uint32_t, prim + 0x14u) = *VIEW(uint32_t, B2_GTE_SXY2_ADDR);
                                            *EDIT(uint32_t, prim + 0x18u) = p0;
                                            b2_dc_submit_prim(c, prim);
                                            b2_ot_link(ot + (uint32_t)(otz * 8), prim, 32u);
                                            prim += 32u;
                                        }
                                    }
                                }

                                face += 12u;
                                if (face < face_end) SPEND(292);
                            }
                            *EDIT(uint32_t, prim_pool + 4u) = prim;
                        }
                    }

                    /* 3. Collision OBB boxes */
                    uint32_t num_boxes = *VIEW(uint32_t, hinfo + 0x10u);
                    if (num_boxes != 0u) {
                        int16_t cube_faces = *VIEW(int16_t, cube_model + 4u);
                        uint32_t need = num_boxes * (uint32_t)(int32_t)cube_faces * 52u;
                        if (*VIEW(uint32_t, prim_pool + 4u) < *VIEW(uint32_t, prim_pool + 8u) - need) {
                            uint32_t box = *VIEW(uint32_t, hinfo + 0x14u);
                            uint32_t box_end = box + num_boxes * 28u;
                            while (box < box_end) {
                                memcpy(kr_port_edit(box_mat_addr, 32u), kr_port_view(seg_mat, 32u), 32u);

                                int16_t comp1_m[9];
                                int32_t comp1_t[3];
                                b2_gte_comp_matrix(c, cam_mat, box_mat_addr, comp1_m, comp1_t);
                                for (int i = 0; i < 9; i++) {
                                    *EDIT(int16_t, box_comp_addr + (uint32_t)(i * 2)) = comp1_m[i];
                                }

                                int16_t bx0 = *VIEW(int16_t, box + 0x10u);
                                int16_t by0 = *VIEW(int16_t, box + 0x12u);
                                int16_t bz0 = *VIEW(int16_t, box + 0x14u);
                                int16_t bx1 = *VIEW(int16_t, box + 0x16u);
                                int16_t by1 = *VIEW(int16_t, box + 0x18u);
                                int16_t bz1 = *VIEW(int16_t, box + 0x1Au);

                                *EDIT(int32_t, box_scale_addr + 0u) = (int32_t)(bx1 - bx0) << 4;
                                *EDIT(int32_t, box_scale_addr + 4u) = (int32_t)(by1 - by0) << 4;
                                *EDIT(int32_t, box_scale_addr + 8u) = (int32_t)(bz1 - bz0) << 4;
                                c->r[4] = box_mat_addr;
                                c->r[5] = box_scale_addr;
                                CALL(FN_SCALE_MATRIX);

                                b2_gte_comp_matrix(c, cam_mat, box_mat_addr, seg_view_m, seg_view_t);

                                b2_gte_load_rt_arr(comp1_m);
                                b2_gte_load_tr_arr(seg_view_t);
                                b2_gte_set_v(B2_GTE_V0_ADDR,
                                             (int16_t)((bx1 + bx0) >> 1),
                                             (int16_t)((by1 + by0) >> 1),
                                             (int16_t)((bz1 + bz0) >> 1));
                                CALL(B2_GTE_TRANS_MUL);
                                seg_view_t[0] = *VIEW(int32_t, B2_GTE_MAC_ADDR + 0u);
                                seg_view_t[1] = *VIEW(int32_t, B2_GTE_MAC_ADDR + 4u);
                                seg_view_t[2] = *VIEW(int32_t, B2_GTE_MAC_ADDR + 8u);

                                b2_gte_load_rt_arr(seg_view_m);
                                b2_gte_load_tr_arr(seg_view_t);

                                uint32_t cverts = *VIEW(uint32_t, cube_model + 8u);
                                uint32_t cface = *VIEW(uint32_t, cube_model + 0x14u);
                                uint32_t cface_end = cface + (uint32_t)((int32_t)cube_faces * 12);
                                uint32_t prim = *VIEW(uint32_t, prim_pool + 4u);
                                int32_t ot_shift = *VIEW(int32_t, gt + 0x2Cu);
                                int32_t ot_size = *VIEW(int32_t, gt + 0x28u);

                                while (cface < cface_end) {
                                    uint32_t v0 = cverts + ((uint32_t)(*VIEW(uint16_t, cface + 0u)) * 8u);
                                    uint32_t v1 = cverts + ((uint32_t)(*VIEW(uint16_t, cface + 2u)) * 8u);
                                    uint32_t v2 = cverts + ((uint32_t)(*VIEW(uint16_t, cface + 4u)) * 8u);
                                    b2_gte_set_v(B2_GTE_V0_ADDR, *VIEW(int16_t, v0), *VIEW(int16_t, v0 + 2u), *VIEW(int16_t, v0 + 4u));
                                    b2_gte_set_v(B2_GTE_V1_ADDR, *VIEW(int16_t, v1), *VIEW(int16_t, v1 + 2u), *VIEW(int16_t, v1 + 4u));
                                    b2_gte_set_v(B2_GTE_V2_ADDR, *VIEW(int16_t, v2), *VIEW(int16_t, v2 + 2u), *VIEW(int16_t, v2 + 4u));
                                    CALL(B2_GTE_RTPT);

                                    if ((*VIEW(uint32_t, B2_GTE_FLAG_ADDR) & 0x60000u) == 0u) {
                                        CALL(B2_GTE_NCLIP);
                                        if (*VIEW(int32_t, B2_GTE_MAC0_ADDR) < 0) {
                                            int32_t max_sz = dbg_max3_i32(
                                                *VIEW(int32_t, B2_GTE_SZ1_ADDR),
                                                *VIEW(int32_t, B2_GTE_SZ2_ADDR),
                                                *VIEW(int32_t, B2_GTE_SZ3_ADDR));
                                            int32_t otz = (max_sz >> ot_shift) - 20;
                                            if (otz > 0 && otz < ot_size &&
                                                prim < *VIEW(uint32_t, prim_pool + 8u) - 52u) {
                                                uint32_t p0 = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
                                                *EDIT(uint32_t, prim + 0x08u) = 0x4C00FF00u;
                                                *EDIT(uint32_t, prim + 0x1Cu) = 0x55555555u;
                                                *EDIT(uint32_t, prim + 0x0Cu) = p0;
                                                *EDIT(uint32_t, prim + 0x10u) = *VIEW(uint32_t, B2_GTE_SXY1_ADDR);
                                                *EDIT(uint32_t, prim + 0x14u) = *VIEW(uint32_t, B2_GTE_SXY2_ADDR);
                                                *EDIT(uint32_t, prim + 0x18u) = p0;
                                                b2_dc_submit_prim(c, prim);
                                                b2_ot_link(ot + (uint32_t)(otz * 8), prim, 32u);
                                                prim += 32u;
                                            }
                                        }
                                    }

                                    cface += 12u;
                                    if (cface < cface_end) SPEND(247);
                                }
                                *EDIT(uint32_t, prim_pool + 4u) = prim;

                                box += 28u;
                                if (box < box_end) SPEND(1065);
                            }
                        }
                    }
                }

                seg += 24u;
                seg_mat += 32u;
                if (seg < seg_end) SPEND(2170);
            }
        }

        inst = *VIEW(uint32_t, inst + 8u);
        if (inst != 0u) SPEND(2226);
    }
}
PORT(8c069d20) { debug_draw_collision(c, c->r[4], c->r[5]); }

/* 0x8C06AF80: DEBUG_DrawLine3D(r, g, b, x0, y0, z0, x1, y1, z1) */
static void debug_draw_line3d(kr_ctx *c, uint8_t r, uint8_t g, uint8_t b,
                              int16_t x0, int16_t y0, int16_t z0,
                              int16_t x1, int16_t y1, int16_t z1) {
    ENTER(0x8C06AF80u);
    FRAME(72);

    uint32_t gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
    uint32_t prim_pool = *VIEW(uint32_t, gt + 0x74u);
    uint32_t ot = *VIEW(uint32_t, gt + 0x38u);
    uint32_t prim = *VIEW(uint32_t, prim_pool + 4u);
    uint32_t cam_mat = *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x64u) + 0x68u);

    b2_gte_load_rt(cam_mat);
    b2_gte_load_tr(cam_mat + 0x14u);

    b2_gte_set_v(B2_GTE_V0_ADDR, x0, y0, z0);
    CALL(B2_GTE_RTPS);
    if ((*VIEW(uint32_t, B2_GTE_FLAG_ADDR) & 0x60000u) != 0u) return;

    *EDIT(uint32_t, prim + 0x0Cu) = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
    int32_t sz0 = *VIEW(int32_t, B2_GTE_SZ1_ADDR);

    b2_gte_set_v(B2_GTE_V0_ADDR, x1, y1, z1);
    CALL(B2_GTE_RTPS);
    if ((*VIEW(uint32_t, B2_GTE_FLAG_ADDR) & 0x60000u) != 0u) return;

    if (prim >= *VIEW(uint32_t, prim_pool + 8u) - 52u) return;

    *EDIT(uint32_t, prim + 0x10u) = *VIEW(uint32_t, B2_GTE_SXY0_ADDR);
    uint32_t rgb = (uint32_t)r | ((uint32_t)g << 8) | ((uint32_t)b << 16);
    *EDIT(uint32_t, prim + 0x08u) = rgb;
    *EDIT(uint32_t, prim + 0x00u) = 4u;
    *EDIT(uint8_t, prim + 0x0Bu) = 0x40u;

    int32_t sz1 = *VIEW(int32_t, B2_GTE_SZ1_ADDR);
    int32_t min_sz = (sz0 < sz1) ? sz0 : sz1;
    int32_t otz = min_sz >> *VIEW(int32_t, gt + 0x2Cu);
    if (otz < 0 || otz >= *VIEW(int32_t, gt + 0x28u)) return;

    b2_dc_submit_prim(c, prim);
    b2_ot_link(ot + (uint32_t)(otz * 8), prim, 20u);
    *EDIT(uint32_t, prim_pool + 4u) = prim + 20u;
}
PORT(8c06af80) {
    int16_t y0 = *VIEW(int16_t, c->r[15] + 0u);
    int16_t z0 = (int16_t)*VIEW(int32_t, c->r[15] + 4u);
    int16_t x1 = (int16_t)*VIEW(int32_t, c->r[15] + 8u);
    int16_t y1 = (int16_t)*VIEW(int32_t, c->r[15] + 12u);
    int16_t z1 = (int16_t)*VIEW(int32_t, c->r[15] + 16u);
    debug_draw_line3d(c, (uint8_t)c->r[4], (uint8_t)c->r[5], (uint8_t)c->r[6],
                      (int16_t)c->r[7], y0, z0, x1, y1, z1);
}

/* 0x8C06B1A0: DEBUG_DrawSphereAtOrigin(gameTracker, ot) */
static void debug_draw_sphere_at_origin(kr_ctx *c, uint32_t gt, uint32_t ot) {
    ENTER(0x8C06B1A0u);
    FRAME(84);

    uint32_t flags = *VIEW(uint32_t, gt + 0x18034u);
    if ((flags & 8u) == 0u || (flags & 32u) == 0u) return;

    uint32_t sphere_obj = *VIEW(uint32_t, ADDR_DEBUG_SPHERE_OBJ);
    if (sphere_obj == 0u) return;

    uint32_t prim_pool = *VIEW(uint32_t, gt + 0x74u);
    uint32_t sphere_model = *VIEW(uint32_t, *VIEW(uint32_t, sphere_obj + 0x10u));

    uint32_t mat_addr = IN_FRAME(0);
    uint32_t scale_addr = IN_FRAME(32);
    memset(kr_port_edit(mat_addr, 32u), 0, 32u);

    *EDIT(int32_t, mat_addr + 0x14u) += ((int32_t)(*VIEW(int16_t, mat_addr + 2u)) * 320) >> 12;
    *EDIT(int32_t, mat_addr + 0x18u) += ((int32_t)(*VIEW(int16_t, mat_addr + 8u)) * 320) >> 12;
    *EDIT(int32_t, mat_addr + 0x1Cu) += ((int32_t)(*VIEW(int16_t, mat_addr + 14u)) * 320) >> 12;

    *EDIT(int32_t, scale_addr + 0u) = 0x1900;
    *EDIT(int32_t, scale_addr + 4u) = 0x1900;
    *EDIT(int32_t, scale_addr + 8u) = 0x1900;
    c->r[4] = mat_addr;
    c->r[5] = scale_addr;
    CALL(FN_SCALE_MATRIX);

    b2_gte_load_rt(mat_addr);
    b2_gte_load_tr(mat_addr + 0x14u);

    c->r[4] = *VIEW(uint32_t, sphere_model + 0x18u);
    c->r[5] = prim_pool;
    c->r[6] = sphere_model;
    c->r[7] = ot;
    CALL(FN_DRAW_MODEL_TRIS);
    *EDIT(uint32_t, prim_pool + 4u) = c->r[0];
}
PORT(8c06b1a0) { debug_draw_sphere_at_origin(c, c->r[4], c->r[5]); }

/* 0x8C06B2E0: DEBUG_DrawLine2D(ot_slot, color, x0, y0, x1, y1) */
static void debug_draw_line2d(kr_ctx *c, uint32_t ot_slot, uint32_t color,
                              int16_t x0, int16_t y0, int16_t x1, int16_t y1) {
    ENTER(0x8C06B2E0u);
    FRAME(24);

    uint32_t gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
    uint32_t prim_pool = *VIEW(uint32_t, gt + 0x74u);
    uint32_t prim = *VIEW(uint32_t, prim_pool + 4u);
    if (prim >= *VIEW(uint32_t, prim_pool + 8u) - 52u) return;

    *EDIT(uint32_t, prim + 0x00u) = 4u;
    *EDIT(uint8_t, prim + 0x0Bu) = 0x40u;
    *EDIT(int16_t, prim + 0x0Cu) = x0;
    *EDIT(int16_t, prim + 0x10u) = x1;
    *EDIT(int16_t, prim + 0x0Eu) = y0;
    *EDIT(int16_t, prim + 0x12u) = y1;
    *EDIT(uint32_t, prim + 0x08u) = color;

    b2_dc_submit_prim(c, prim);
    b2_ot_link(ot_slot, prim, 20u);
    *EDIT(uint32_t, prim_pool + 4u) = prim + 20u;
}
PORT(8c06b2e0) {
    int16_t x1 = *VIEW(int16_t, c->r[15] + 0u);
    int16_t y1 = (int16_t)*VIEW(int32_t, c->r[15] + 4u);
    debug_draw_line2d(c, c->r[4], c->r[5], (int16_t)c->r[6], (int16_t)c->r[7], x1, y1);
}

/* 0x8C06B380: DEBUG_DrawRect2D(ot_slot, color, x0, y0, x1, y1) */
static void debug_draw_rect2d(kr_ctx *c, uint32_t ot_slot, uint32_t color,
                              int16_t x0, int16_t y0, int16_t x1, int16_t y1) {
    ENTER(0x8C06B380u);
    FRAME(40);

    const int16_t coords[4][4] = {
        { x0, y0, x1, y0 },
        { x1, y0, x1, y1 },
        { x1, y1, x0, y1 },
        { x0, y1, x0, y0 },
    };
    for (int i = 0; i < 4; i++) {
        ON_STACK(8) {
            *EDIT(int32_t, c->r[15] + 0u) = (int32_t)coords[i][2];
            *EDIT(int32_t, c->r[15] + 4u) = (int32_t)coords[i][3];
            c->r[4] = ot_slot;
            c->r[5] = color;
            c->r[6] = (uint32_t)(int32_t)coords[i][0];
            c->r[7] = (uint32_t)(int32_t)coords[i][1];
            CALL(0x8C06B2E0u);
        }
    }
}
PORT(8c06b380) {
    int16_t x1 = *VIEW(int16_t, c->r[15] + 0u);
    int16_t y1 = (int16_t)*VIEW(int32_t, c->r[15] + 4u);
    debug_draw_rect2d(c, c->r[4], c->r[5], (int16_t)c->r[6], (int16_t)c->r[7], x1, y1);
}

/* 0x8C06B420: DEBUG_DrawScreenGuides(ot_slot) */
static void debug_draw_screen_guides(kr_ctx *c, uint32_t ot_slot) {
    ENTER(0x8C06B420u);
    FRAME(32);

    uint32_t gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
    int32_t sw = *VIEW(int32_t, gt + 0x54u);
    int32_t sh = *VIEW(int32_t, gt + 0x58u);

    ON_STACK(8) {
        *EDIT(int32_t, c->r[15] + 0u) = (int32_t)(int16_t)dbg_quarter_center(sw, sw);
        *EDIT(int32_t, c->r[15] + 4u) = (int32_t)(int16_t)dbg_quarter_center(sh, sh);
        c->r[4] = ot_slot;
        c->r[5] = 0x40FFFFFFu;
        c->r[6] = (uint32_t)(int32_t)(int16_t)dbg_quarter_center(0, sw);
        c->r[7] = (uint32_t)(int32_t)(int16_t)dbg_quarter_center(0, sh);
        CALL(0x8C06B380u);
    }

    ON_STACK(8) {
        *EDIT(int32_t, c->r[15] + 0u) = (int32_t)(int16_t)dbg_quarter_center(1023, sw);
        *EDIT(int32_t, c->r[15] + 4u) = (int32_t)(int16_t)dbg_quarter_center(1023, sh);
        c->r[4] = ot_slot;
        c->r[5] = 0x40FFFFFFu;
        c->r[6] = (uint32_t)(int32_t)(int16_t)dbg_quarter_center(-1024, sw);
        c->r[7] = (uint32_t)(int32_t)(int16_t)dbg_quarter_center(-1024, sh);
        CALL(0x8C06B380u);
    }
}
PORT(8c06b420) { debug_draw_screen_guides(c, c->r[4]); }

/* 0x8C06B520: DEBUG_ScaleXQuarter(coord_ptr) */
static void debug_scale_x_quarter(kr_ctx *c, uint32_t coord_ptr) {
    ENTER(0x8C06B520u);
    uint32_t gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
    int32_t sw = *VIEW(int32_t, gt + 0x54u);
    int16_t x = *VIEW(int16_t, coord_ptr);
    *EDIT(int16_t, coord_ptr) = (int16_t)dbg_quarter_center((int32_t)x, sw);
}
PORT(8c06b520) { debug_scale_x_quarter(c, c->r[4]); }

/* 0x8C06B560: DEBUG_ScaleYQuarter(coord_ptr) */
static void debug_scale_y_quarter(kr_ctx *c, uint32_t coord_ptr) {
    ENTER(0x8C06B560u);
    uint32_t gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
    int32_t sh = *VIEW(int32_t, gt + 0x58u);
    int16_t y = *VIEW(int16_t, coord_ptr);
    *EDIT(int16_t, coord_ptr) = (int16_t)dbg_quarter_center((int32_t)y, sh);
}
PORT(8c06b560) { debug_scale_y_quarter(c, c->r[4]); }

/* 0x8C06B5A0: DEBUG_ScaleOTQuarter(ot_head) */
static void debug_scale_ot_quarter(kr_ctx *c, uint32_t ot_head) {
    ENTER(0x8C06B5A0u);
    FRAME(32);

    uint32_t gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
    uint32_t prim_pool = *VIEW(uint32_t, gt + 0x74u);
    *EDIT(uint32_t, gt + 0x180B4u) = (*VIEW(uint32_t, prim_pool + 4u) - 12u) - prim_pool;

    if ((*VIEW(uint32_t, gt + 0x18034u) & 64u) == 0u) return;

    uint32_t prim = ot_head;
    if (*VIEW(uint32_t, prim + 4u) != 0xFFFFFFFFu) {
        for (;;) {
            uint32_t body = prim;
            if (*VIEW(uint8_t, prim + 0x0Bu) == 225u) body = prim + 4u;
            uint8_t code_top = (uint8_t)(*VIEW(uint8_t, body + 0x0Bu) >> 2);

            if (code_top == 9u || code_top == 12u || code_top == 11u || code_top == 14u) {
                dbg_call_scale_xy(c, 0x8C06B520u, body + 12u);
                dbg_call_scale_xy(c, 0x8C06B520u, body + 20u);
                dbg_call_scale_xy(c, 0x8C06B520u, body + 28u);
                dbg_call_scale_xy(c, 0x8C06B560u, body + 14u);
                dbg_call_scale_xy(c, 0x8C06B560u, body + 22u);
                dbg_call_scale_xy(c, 0x8C06B560u, body + 30u);
            }
            code_top = (uint8_t)(*VIEW(uint8_t, body + 0x0Bu) >> 2);
            if (code_top == 11u || code_top == 14u) {
                dbg_call_scale_xy(c, 0x8C06B520u, body + 36u);
                dbg_call_scale_xy(c, 0x8C06B560u, body + 38u);
            }
            code_top = (uint8_t)(*VIEW(uint8_t, body + 0x0Bu) >> 2);
            if (code_top == 13u || code_top == 45u || code_top == 15u) {
                dbg_call_scale_xy(c, 0x8C06B520u, prim + 12u);
                dbg_call_scale_xy(c, 0x8C06B520u, prim + 24u);
                dbg_call_scale_xy(c, 0x8C06B520u, prim + 36u);
                dbg_call_scale_xy(c, 0x8C06B560u, prim + 14u);
                dbg_call_scale_xy(c, 0x8C06B560u, prim + 26u);
                dbg_call_scale_xy(c, 0x8C06B560u, prim + 38u);
            }
            code_top = (uint8_t)(*VIEW(uint8_t, body + 0x0Bu) >> 2);
            if (code_top == 15u) {
                dbg_call_scale_xy(c, 0x8C06B520u, prim + 48u);
                dbg_call_scale_xy(c, 0x8C06B560u, prim + 50u);
            }
            code_top = (uint8_t)(*VIEW(uint8_t, body + 0x0Bu) >> 2);
            if (code_top == 8u) {
                dbg_call_scale_xy(c, 0x8C06B520u, prim + 12u);
                dbg_call_scale_xy(c, 0x8C06B520u, prim + 16u);
                dbg_call_scale_xy(c, 0x8C06B520u, prim + 20u);
                dbg_call_scale_xy(c, 0x8C06B560u, prim + 14u);
                dbg_call_scale_xy(c, 0x8C06B560u, prim + 18u);
                dbg_call_scale_xy(c, 0x8C06B560u, prim + 22u);
            }
            code_top = (uint8_t)(*VIEW(uint8_t, body + 0x0Bu) >> 2);
            if (code_top == 19u) {
                dbg_call_scale_xy(c, 0x8C06B520u, prim + 12u);
                dbg_call_scale_xy(c, 0x8C06B520u, prim + 16u);
                dbg_call_scale_xy(c, 0x8C06B520u, prim + 20u);
                dbg_call_scale_xy(c, 0x8C06B520u, prim + 24u);
                dbg_call_scale_xy(c, 0x8C06B560u, prim + 14u);
                dbg_call_scale_xy(c, 0x8C06B560u, prim + 18u);
                dbg_call_scale_xy(c, 0x8C06B560u, prim + 22u);
                dbg_call_scale_xy(c, 0x8C06B560u, prim + 26u);
            }
            code_top = (uint8_t)(*VIEW(uint8_t, body + 0x0Bu) >> 2);
            if (code_top == 16u) {
                dbg_call_scale_xy(c, 0x8C06B520u, prim + 12u);
                dbg_call_scale_xy(c, 0x8C06B520u, prim + 16u);
                dbg_call_scale_xy(c, 0x8C06B560u, prim + 14u);
                dbg_call_scale_xy(c, 0x8C06B560u, prim + 18u);
            }

            prim = *VIEW(uint32_t, prim + 4u);
            if (*VIEW(uint32_t, prim + 4u) == 0xFFFFFFFFu) break;
            SPEND(212);
        }
    }

    uint32_t ot_size = *VIEW(uint32_t, gt + 0x28u);
    c->r[4] = (ot_head - (ot_size * 8u)) + 24u;
    CALL(0x8C06B420u);

    if (*VIEW(int32_t, ADDR_SPLIT_SCREEN_COUNT) == 2) {
        c->r[4] = (ot_head - ((ot_size << 4) + 2048u)) + 1048u;
        CALL(0x8C06B420u);
    }
}
PORT(8c06b5a0) { debug_scale_ot_quarter(c, c->r[4]); }

/* 0x8C06B820: DEBUG_WireframeOT(ot_head) */
static void debug_wireframe_ot(kr_ctx *c, uint32_t ot_head) {
    ENTER(0x8C06B820u);
    FRAME(120);

    uint32_t gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
    uint32_t prim_pool = *VIEW(uint32_t, gt + 0x74u);
    int32_t ot_size = *VIEW(int32_t, gt + 0x28u);
    *EDIT(uint32_t, gt + 0x180B4u) = (*VIEW(uint32_t, prim_pool + 4u) - 12u) - prim_pool;

    if ((*VIEW(uint32_t, gt + 0x18038u) & 0x80000u) == 0u) return;

    int32_t poly_count = 0;
    uint32_t prim = ot_head;
    if (*VIEW(uint32_t, prim + 4u) != 0xFFFFFFFFu) {
        uint32_t next_ot_entry = ot_head - 8u;
        int32_t depth_acc = 0;
        uint32_t wire[8] = { 0 };

        for (;;) {
            uint32_t body = prim;
            if (prim == next_ot_entry) {
                depth_acc += 128;
                next_ot_entry = prim - 8u;
            }

            uint8_t shade = (uint8_t)(b2_sdiv(c, depth_acc, ot_size) + 64);
            wire[2] = (uint32_t)shade | ((uint32_t)shade << 8) |
                      ((uint32_t)shade << 16) | (0x4Cu << 24);
            wire[7] = 0x55555555u;

            if (*VIEW(uint8_t, prim + 0x0Bu) == 225u) body = prim + 4u;
            uint8_t code = *VIEW(uint8_t, body + 0x0Bu);
            uint8_t code_top = (uint8_t)(code >> 2);

            int16_t vx0 = 0, vy0 = 0, vx1 = 0, vy1 = 0, vx2 = 0, vy2 = 0, vx3 = 0, vy3 = 0;
            if (code_top == 9u || code_top == 12u || code_top == 11u || code_top == 14u) {
                vx0 = *VIEW(int16_t, body + 0x0Cu);
                vy0 = *VIEW(int16_t, body + 0x0Eu);
                vx1 = *VIEW(int16_t, body + 0x14u);
                vy1 = *VIEW(int16_t, body + 0x16u);
                vx2 = *VIEW(int16_t, body + 0x1Cu);
                vy2 = *VIEW(int16_t, body + 0x1Eu);
                vx3 = vx0;
                vy3 = vy0;
            }
            if (code_top == 11u || code_top == 14u) {
                vx2 = *VIEW(int16_t, body + 0x24u);
                vy2 = *VIEW(int16_t, body + 0x26u);
                vx3 = *VIEW(int16_t, body + 0x1Cu);
                vy3 = *VIEW(int16_t, body + 0x1Eu);
            }
            if (code_top == 13u || code_top == 45u || code_top == 15u) {
                vx0 = *VIEW(int16_t, prim + 0x0Cu);
                vy0 = *VIEW(int16_t, prim + 0x0Eu);
                vx1 = *VIEW(int16_t, prim + 0x18u);
                vy1 = *VIEW(int16_t, prim + 0x1Au);
                vx2 = *VIEW(int16_t, prim + 0x24u);
                vy2 = *VIEW(int16_t, prim + 0x26u);
                vx3 = vx0;
                vy3 = vy0;
            }
            if (code_top == 15u) {
                vx2 = *VIEW(int16_t, prim + 0x30u);
                vy2 = *VIEW(int16_t, prim + 0x32u);
                vx3 = *VIEW(int16_t, prim + 0x24u);
                vy3 = *VIEW(int16_t, prim + 0x26u);
            }

            wire[3] = (uint32_t)(uint16_t)vx0 | ((uint32_t)(uint16_t)vy0 << 16);
            wire[4] = (uint32_t)(uint16_t)vx1 | ((uint32_t)(uint16_t)vy1 << 16);
            wire[5] = (uint32_t)(uint16_t)vx2 | ((uint32_t)(uint16_t)vy2 << 16);
            wire[6] = (uint32_t)(uint16_t)vx3 | ((uint32_t)(uint16_t)vy3 << 16);

            uint32_t tag_len = (uint32_t)((int32_t)(*VIEW(uint32_t, prim + 0u)) >> 24);
            if (tag_len > 5u && code != 227u) {
                uint32_t dst = (tag_len == 225u) ? body : prim;
                for (int i = 0; i < 8; i++) {
                    *EDIT(uint32_t, dst + (uint32_t)(i * 4)) = wire[i];
                }
                poly_count++;
            } else {
                if (code_top == 14u) poly_count++;
            }

            prim = *VIEW(uint32_t, prim + 4u);
            if (*VIEW(uint32_t, prim + 4u) == 0xFFFFFFFFu) break;
            SPEND(246);
        }
    }

    ON_STACK(8) {
        *EDIT(uint32_t, c->r[15] + 0u) = STR_POLY_COUNT_FMT;
        *EDIT(int32_t, c->r[15] + 4u) = poly_count;
        CALL(FN_FONT_PRINT);
    }
}
PORT(8c06b820) { debug_wireframe_ot(c, c->r[4]); }

/* ---- Debug menu callbacks & controller disconnect / pause handling -------------------------- */

/* 0x8C06BAE0: DEBUG_MenuQuitGame() */
static uint32_t debug_menu_quit_game(kr_ctx *c) {
    ENTER(0x8C06BAE0u);
    FRAME(12);
    CALL(FN_AUDIO_SHUTDOWN);
    ON_STACK(4) {
        *EDIT(uint32_t, c->r[15]) = 0u;
        CALL(FN_EXIT_GAME);
    }
    return c->r[0];
}
PORT(8c06bae0) { c->r[0] = debug_menu_quit_game(c); }

/* 0x8C06BB20: DEBUG_FindLevelIndex(name) */
static uint32_t debug_find_level_index(kr_ctx *c, uint32_t name) {
    ENTER(0x8C06BB20u);
    FRAME(28);
    for (uint32_t i = 0u; i < 18u; ) {
        uint32_t entry = *VIEW(uint32_t, ADDR_LEVEL_NAME_TABLE + i * 4u);
        if (b2_strcmp(c, name, entry) == 0) return i;
        i++;
        if (i <= 17u) SPEND(12);
    }
    return 0xFFFFu;
}
PORT(8c06bb20) { c->r[0] = debug_find_level_index(c, c->r[4]); }

/* 0x8C06BB80: DEBUG_MenuLevelSelect() */
static uint32_t debug_menu_level_select(kr_ctx *c) {
    ENTER(0x8C06BB80u);
    FRAME(60);

    uint32_t idx = *VIEW(uint32_t, ADDR_DEBUG_MENU_INDEX);
    uint32_t items = *VIEW(uint32_t, ADDR_DEBUG_MENU_ITEMS);
    uint32_t level_str = *VIEW(uint32_t, items + idx * 24u + 12u);

    c->r[4] = level_str;
    CALL(FN_LEVEL_LOOKUP_BY_NAME);
    if (c->r[0] != 0xFFFFu) {
        uint32_t buf_a = IN_FRAME(0);
        uint32_t buf_b = IN_FRAME(16);
        uint32_t item_str = *VIEW(uint32_t, *VIEW(uint32_t, ADDR_DEBUG_MENU_ITEMS) +
                                  *VIEW(uint32_t, ADDR_DEBUG_MENU_INDEX) * 24u + 12u);
        c->r[4] = buf_a;
        c->r[5] = buf_b;
        c->r[6] = item_str;
        CALL(FN_PARSE_LEVEL_NAME);

        c->r[4] = buf_a;
        c->r[5] = buf_b;
        c->r[6] = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
        CALL(FN_REQ_LEVEL_NAME);
    } else {
        uint32_t item_str = *VIEW(uint32_t, *VIEW(uint32_t, ADDR_DEBUG_MENU_ITEMS) +
                                  *VIEW(uint32_t, ADDR_DEBUG_MENU_INDEX) * 24u + 12u);
        c->r[4] = item_str;
        CALL(0x8C06BB20u);
        c->r[4] = c->r[0];
        CALL(FN_REQ_LEVEL_ENUM);
    }

    c->r[4] = *VIEW(uint32_t, ADDR_DEBUG_MENU_CTX);
    CALL(FN_LEVEL_UNLOAD_HOOK);
    CALL(0x8C06BD40u);
    return c->r[0];
}
PORT(8c06bb80) { c->r[0] = debug_menu_level_select(c); }

/* 0x8C06BC60: DEBUG_MenuViewVRAM() */
static uint32_t debug_menu_view_vram(kr_ctx *c) {
    ENTER(0x8C06BC60u);
    uint32_t gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
    *EDIT(int16_t, gt + 0x18104u) = 7;
    return 0x18104u;
}
PORT(8c06bc60) { c->r[0] = debug_menu_view_vram(c); }

/* 0x8C06BC80: DEBUG_Stub1() */
PORT(8c06bc80) { ENTER(0x8C06BC80u); }

/* 0x8C06BCA0: DEBUG_Stub2() */
PORT(8c06bca0) { ENTER(0x8C06BCA0u); }

/* 0x8C06BCC0: DEBUG_ToggleStub() */
PORT(8c06bcc0) { ENTER(0x8C06BCC0u); }

/* 0x8C06BCE0: DEBUG_MenuDisableCheats() */
static uint32_t debug_menu_disable_cheats(kr_ctx *c) {
    ENTER(0x8C06BCE0u);
    FRAME(12);

    c->r[4] = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
    CALL(FN_DEBUG_RESET_MENU);

    uint32_t gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
    *EDIT(uint32_t, gt + 0x18034u) ^= 0x40000u;
    *EDIT(int16_t, gt + 0x18108u) = 0;
    return 0x18108u;
}
PORT(8c06bce0) { c->r[0] = debug_menu_disable_cheats(c); }

/* 0x8C06BD40: DEBUG_ClearMenu() */
static void debug_clear_menu(kr_ctx *c) {
    ENTER(0x8C06BD40u);
    FRAME(12);
    c->r[4] = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
    CALL(FN_DEBUG_RESET_MENU);
    uint32_t gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
    *EDIT(uint32_t, gt + 0x18118u) = 0u;
}
PORT(8c06bd40) { debug_clear_menu(c); }

/* 0x8C06BD80: DEBUG_PadCheckInit() */
static void debug_pad_check_init(kr_ctx *c) {
    ENTER(0x8C06BD80u);
    FRAME(12);
    *EDIT(uint32_t, ADDR_PAD_RETRY_TIMER) = 0u;
    CALL(FN_PAD_DISCONNECT_MASK);
    *EDIT(uint32_t, ADDR_PAD_PREV_MASK) = c->r[0];
}
PORT(8c06bd80) { debug_pad_check_init(c); }

/* 0x8C06BDC0: DEBUG_CheckDisconnectedPads() */
static uint32_t debug_check_disconnected_pads(kr_ctx *c) {
    ENTER(0x8C06BDC0u);
    FRAME(56);

    int32_t max_pads = 1;
    if (*VIEW(uint32_t, ADDR_PAD_IGNORE_FLAG) != 0u) return 0u;

    uint32_t gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
    if (*VIEW(int32_t, ADDR_GAME_MODE) == 2 && *VIEW(int16_t, gt + 0x18100u) != 13) {
        max_pads = *VIEW(int32_t, ADDR_NUM_PLAYERS);
    }

    uint32_t prev_mask = *VIEW(uint32_t, ADDR_PAD_PREV_MASK);
    CALL(FN_PAD_DISCONNECT_MASK);
    uint32_t cur_mask = c->r[0];
    *EDIT(uint32_t, ADDR_PAD_PREV_MASK) = cur_mask;

    uint32_t newly_disc = (~prev_mask) & cur_mask;
    if (newly_disc != 0u) {
        CALL(FN_GET_SECONDS);
        *EDIT(uint32_t, ADDR_PAD_RETRY_TIMER) = c->r[0] + 3u;
        gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
        if (*VIEW(int16_t, gt + 0x18104u) != 0) return 0xFFFFFFFFu;
        int32_t pad = (newly_disc & 1u) ? 1 :
                      (newly_disc & 2u) ? 2 :
                      (newly_disc & 4u) ? 3 : 4;
        return (uint32_t)((pad > max_pads) ? 1 : pad);
    }

    CALL(FN_GET_SECONDS);
    if (c->r[0] <= *VIEW(uint32_t, ADDR_PAD_RETRY_TIMER)) return 0xFFFFFFFFu;

    uint32_t port_map = IN_FRAME(0);
    for (int32_t i = 0; i < max_pads; ) {
        c->r[4] = port_map;
        CALL(FN_PAD_GET_PORT_MAP);

        gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
        int32_t assigned = *VIEW(int32_t, gt + 0x17E80u + (uint32_t)(i * 4));
        if (assigned == -1) {
            if (*VIEW(int16_t, gt + 0x18104u) == 0) {
                c->r[4] = gt + 0x17E80u;
                CALL(FN_PAD_GET_PORT_MAP);
            }
            if (*VIEW(uint32_t, ADDR_PAD_RETRY_TIMER) == 0u) {
                CALL(FN_GET_SECONDS);
                *EDIT(uint32_t, ADDR_PAD_RETRY_TIMER) = c->r[0] + 3u;
                gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
                return (*VIEW(int16_t, gt + 0x18104u) == 0) ? (uint32_t)(i + 1) : 0xFFFFFFFFu;
            }
            return (uint32_t)(i + 1);
        } else if (assigned >= 0) {
            int32_t j = i;
            while (j <= 3) {
                if (assigned == *VIEW(int32_t, port_map + (uint32_t)(j * 4))) break;
                j++;
                if (j <= 3) SPEND(8);
            }
            if (j == 4) {
                if (*VIEW(uint32_t, ADDR_PAD_RETRY_TIMER) == 0u) {
                    CALL(FN_GET_SECONDS);
                    *EDIT(uint32_t, ADDR_PAD_RETRY_TIMER) = c->r[0] + 3u;
                    gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
                    return (*VIEW(int16_t, gt + 0x18104u) == 0) ? (uint32_t)(i + 1) : 0xFFFFFFFFu;
                }
                return (uint32_t)(i + 1);
            }
        }

        i++;
        if (i < max_pads) SPEND(115);
    }

    *EDIT(uint32_t, ADDR_PAD_RETRY_TIMER) = 0u;
    return 0u;
}
PORT(8c06bdc0) { c->r[0] = debug_check_disconnected_pads(c); }

/* 0x8C06BFC0: DEBUG_HandlePadDisconnect() */
static void debug_handle_pad_disconnect(kr_ctx *c) {
    ENTER(0x8C06BFC0u);
    FRAME(48);

    CALL(0x8C06BDC0u);
    int32_t status = (int32_t)c->r[0];

    uint32_t gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
    if (status != 0 && *VIEW(int16_t, gt + 0x18100u) != 13 &&
        *VIEW(uint32_t, gt + 0x18110u) == 0u) {
        c->r[4] = 95u;
        CALL(FN_FONT_SET_Y_SCALE);

        gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
        if (status < 0 || *VIEW(int16_t, gt + 0x18104u) == 0) {
            c->r[4] = 85u;
            CALL(FN_GET_LOCALIZED_STR);
            uint32_t msg = c->r[0];
            c->r[4] = gt;
            c->r[5] = 134u;
            c->r[6] = msg;
            c->r[7] = 2u;
            CALL(FN_SHOW_OVERLAY_MSG);
            *EDIT(uint32_t, ADDR_PAUSE_PAD_ACTIVE) = 0u;
        } else {
            if (*VIEW(int32_t, ADDR_GAME_MODE) == 2) {
                uint32_t str_id = (status == 1) ? 95u :
                                  (status == 2) ? 96u :
                                  (status == 3) ? 97u : 98u;
                c->r[4] = str_id;
                CALL(FN_GET_LOCALIZED_STR);
                c->r[4] = c->r[0];
                c->r[5] = 102u;
                CALL(FN_FONT_PRINT_CENTERED);
            }
            c->r[4] = 86u;
            CALL(FN_GET_LOCALIZED_STR);
            c->r[4] = c->r[0];
            c->r[5] = 120u;
            CALL(FN_FONT_PRINT_CENTERED);

            c->r[4] = 87u;
            CALL(FN_GET_LOCALIZED_STR);
            c->r[4] = c->r[0];
            c->r[5] = 138u;
            CALL(FN_FONT_PRINT_CENTERED);

            *EDIT(uint32_t, ADDR_PAUSE_PAD_ACTIVE) = 1u;
        }

        c->r[4] = 100u;
        CALL(FN_FONT_SET_Y_SCALE);

        gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
        if (*VIEW(int16_t, gt + 0x18104u) == 0) {
            c->r[4] = gt;
            c->r[5] = (uint32_t)status;
            c->r[6] = FN_PAUSE_MENU_OPEN_STD;
            CALL(0x8C06C160u);
        }
        return;
    }

    gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
    if (*VIEW(int16_t, gt + 0x18100u) == 13) {
        c->r[4] = *VIEW(uint32_t, gt + 0x17D90u);
        CALL(FN_PAUSE_MENU_IS_OPEN);
        if (c->r[0] == 0u && status < 0) {
            gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
            c->r[4] = 85u;
            CALL(FN_GET_LOCALIZED_STR);
            uint32_t msg = c->r[0];
            c->r[4] = gt;
            c->r[5] = 134u;
            c->r[6] = msg;
            c->r[7] = 2u;
            CALL(FN_SHOW_OVERLAY_MSG);
        }
    }
}
PORT(8c06bfc0) { debug_handle_pad_disconnect(c); }

/* 0x8C06C160: DEBUG_EnterPauseMenu(gameTracker, owner_pad, open_fn) */
static void debug_enter_pause_menu(kr_ctx *c, uint32_t gt, uint32_t owner_pad, uint32_t open_fn) {
    ENTER(0x8C06C160u);
    FRAME(20);

    if ((*VIEW(uint32_t, gt + 0x18034u) & 0x40000u) == 0u) {
        uint32_t global_gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
        if (*VIEW(uint32_t, global_gt + 0x18138u) == 0u) return;
    }

    if (*VIEW(int16_t, gt + 0x18100u) == 13) return;
    if (*VIEW(uint32_t, *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR) + 0x18110u) != 0u) return;

    c->r[4] = owner_pad;
    CALL(FN_PAUSE_SET_OWNER_PAD);
    CALL(FN_MUSIC_PAUSE);
    CALL(FN_SFX_PAUSE_ALL);

    c->r[4] = 2069u;
    c->r[5] = 80u;
    c->r[6] = 64u;
    c->r[7] = 0u;
    CALL(FN_SFX_PLAY_2D);

    if (open_fn == FN_PAUSE_MENU_OPEN_STD) {
        uint16_t rel = (uint16_t)(*VIEW(int16_t, gt + 0x18100u) - 13);
        if (rel <= 3u) open_fn = FN_PAUSE_MENU_OPEN_ALT;
    }

    c->r[4] = *VIEW(uint32_t, gt + 0x17D90u);
    CALL(open_fn);

    *EDIT(int16_t, gt + 0x18104u) = 6;
    *EDIT(uint32_t, gt + 0x18034u) |= 16u;

    *EDIT(uint32_t, ADDR_PAUSE_SAVED_STATE + 0x14u) = *VIEW(uint32_t, gt + 0x17DCCu);
    *EDIT(uint32_t, ADDR_PAUSE_SAVED_STATE + 0x00u) = *VIEW(uint32_t, gt + 0x17DC4u);
    *EDIT(uint32_t, ADDR_PAUSE_SAVED_STATE + 0x04u) = *VIEW(uint32_t, gt + 0x17DE4u);
    *EDIT(uint32_t, ADDR_PAUSE_SAVED_STATE + 0x08u) = *VIEW(uint32_t, gt + 0x17DE0u);
    *EDIT(uint32_t, ADDR_PAUSE_SAVED_STATE + 0x0Cu) = *VIEW(uint32_t, gt + 0x17E3Cu);
    *EDIT(uint32_t, ADDR_PAUSE_SAVED_STATE + 0x10u) = *VIEW(uint32_t, gt + 0x17E40u);
    *EDIT(uint32_t, ADDR_PAUSE_PAD_ACTIVE) = 0u;

    CALL(FN_TIMER_PAUSE);
}
PORT(8c06c160) { debug_enter_pause_menu(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C06C2A0: DEBUG_ResumeFromPadDisconnect(gameTracker) */
static void debug_resume_from_pad_disconnect(kr_ctx *c, uint32_t gt) {
    ENTER(0x8C06C2A0u);
    FRAME(20);

    if (*VIEW(uint32_t, ADDR_PAUSE_PAD_ACTIVE) == 0u) return;
    if (*VIEW(int16_t, gt + 0x18104u) != 6) return;

    CALL(0x8C06BDC0u);
    if (c->r[0] != 0u) return;

    c->r[4] = 2069u;
    c->r[5] = 80u;
    c->r[6] = 64u;
    c->r[7] = (uint32_t)-150;
    CALL(FN_SFX_PLAY_2D);

    CALL(FN_CLEAR_PAUSE_SFX);
    uint32_t global_gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
    *EDIT(uint32_t, global_gt + 0x18034u) &= ~16u;

    c->r[4] = gt;
    CALL(FN_DEBUG_RESET_MENU);

    if (*VIEW(int16_t, gt + 0x18106u) == 0) {
        CALL(FN_MUSIC_RESUME);
        CALL(FN_SFX_RESUME_ALL);
        CALL(FN_TIMER_RESUME);
    }

    global_gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
    *EDIT(int16_t, global_gt + 0x18108u) = 0;
    *EDIT(uint32_t, global_gt + 0x17DCCu) = *VIEW(uint32_t, ADDR_PAUSE_SAVED_STATE + 0x14u);
    *EDIT(uint32_t, global_gt + 0x17DC4u) = *VIEW(uint32_t, ADDR_PAUSE_SAVED_STATE + 0x00u);
    *EDIT(uint32_t, gt + 0x17DE4u) = *VIEW(uint32_t, ADDR_PAUSE_SAVED_STATE + 0x04u);
    *EDIT(uint32_t, gt + 0x17E3Cu) = *VIEW(uint32_t, ADDR_PAUSE_SAVED_STATE + 0x0Cu);
    *EDIT(uint32_t, gt + 0x17E40u) = *VIEW(uint32_t, ADDR_PAUSE_SAVED_STATE + 0x10u);

    CALL(FN_PAD_RESET_STATE);
}
PORT(8c06c2a0) { debug_resume_from_pad_disconnect(c, c->r[4]); }

/* 0x8C06C3C0: DEBUG_ProcessPauseMenu(gameTracker) */
static void debug_process_pause_menu(kr_ctx *c, uint32_t gt) {
    ENTER(0x8C06C3C0u);
    FRAME(44);

    if (*VIEW(int16_t, gt + 0x18106u) != 0) return;

    *EDIT(uint32_t, gt + 0x18034u) |= 16u;

    uint32_t p0 = IN_FRAME(0);
    uint32_t p1 = IN_FRAME(4);
    uint32_t p2 = IN_FRAME(8);
    uint32_t p3 = IN_FRAME(12);
    ON_STACK(4) {
        *EDIT(uint32_t, c->r[15]) = p3;
        c->r[4] = gt;
        c->r[5] = p0;
        c->r[6] = p1;
        c->r[7] = p2;
        CALL(FN_GAME_POLL_INPUT);
    }

    if (*VIEW(uint32_t, ADDR_PAUSE_PAD_ACTIVE) != 0u) {
        CALL(FN_PAUSE_GET_OWNER_PAD);
        int32_t pad_idx = (int32_t)c->r[0];
        if ((*VIEW(uint32_t, gt + 0x17E34u + (uint32_t)(pad_idx * 20)) & 0x4000u) != 0u) {
            CALL(0x8C06BDC0u);
            if (c->r[0] == 0u) {
                c->r[4] = *VIEW(uint32_t, gt + 0x17D94u);
                CALL(FN_PAUSE_CAN_UNPAUSE);
                if (c->r[0] == 0u) {
                    *EDIT(uint32_t, gt + 0x1810Cu) |= 512u;
                    return;
                }
            }
        }
    }

    *EDIT(uint32_t, ADDR_PAUSE_PAD_ACTIVE) = 1u;
    CALL(0x8C06BDC0u);
    if (c->r[0] == 0u) {
        c->r[4] = *VIEW(uint32_t, gt + 0x17D90u);
        CALL(FN_PAUSE_MENU_TICK);
    } else {
        c->r[4] = 39u;
        CALL(FN_GET_LOCALIZED_STR);
        c->r[4] = c->r[0];
        c->r[5] = 80u;
        CALL(FN_FONT_PRINT_CENTERED);
    }
}
PORT(8c06c3c0) { debug_process_pause_menu(c, c->r[4]); }

/* 0x8C06C520: DEBUG_DrawInstanceNames(gameTracker) */
static void debug_draw_instance_names(kr_ctx *c, uint32_t gt) {
    ENTER(0x8C06C520u);
    FRAME(24);

    uint32_t flags1 = *VIEW(uint32_t, gt + 0x18034u);
    if ((flags1 & 128u) != 0u) return;

    if ((flags1 & 0x100000u) == 0u && (*VIEW(uint32_t, gt + 0x18038u) & 0x2000u) == 0u) return;

    uint32_t inst = *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x68u) + 4u);
    while (inst != 0u) {
        uint32_t mode = ((*VIEW(uint32_t, gt + 0x18034u) & 0x100000u) != 0u) ? 0u : 1u;
        c->r[4] = inst;
        c->r[5] = mode;
        CALL(0x8C06C6A0u);

        inst = *VIEW(uint32_t, inst + 8u);
        if (inst != 0u) SPEND(14);
    }
}
PORT(8c06c520) { debug_draw_instance_names(c, c->r[4]); }

/* 0x8C06C5A0: DEBUG_PrintInstanceName(inst, x, y, use_script) */
static void debug_print_instance_name(kr_ctx *c, uint32_t inst, int16_t x, int16_t y,
                                      uint32_t use_script) {
    ENTER(0x8C06C5A0u);
    FRAME(24);

    c->r[4] = (uint32_t)(int32_t)x;
    c->r[5] = (uint32_t)(int32_t)y;
    CALL(FN_FONT_SET_CURSOR);

    uint32_t obj = *VIEW(uint32_t, inst + 0x1Cu);
    if (use_script != 0u) {
        uint32_t script_name = *VIEW(uint32_t, obj + 0x24u);
        if (script_name != 0u && *VIEW(uint32_t, inst + 0xF8u) != 0u) {
            dbg_font_print_str(c, STR_ANGLE_OPEN);
            dbg_font_print_str(c, *VIEW(uint32_t, *VIEW(uint32_t, inst + 0x1Cu) + 0x24u));
            dbg_font_print_str(c, STR_ANGLE_CLOSE);
        } else {
            dbg_font_print_str(c, STR_ANGLE_NONE);
        }
    } else {
        uint32_t obj_name = *VIEW(uint32_t, obj + 0x28u);
        if (obj_name != 0u) {
            dbg_font_print_str(c, STR_QUOTE);
            dbg_font_print_str(c, *VIEW(uint32_t, *VIEW(uint32_t, inst + 0x1Cu) + 0x28u));
            dbg_font_print_str(c, STR_QUOTE);
        } else {
            dbg_font_print_str(c, STR_QUOTE_NONE);
        }
    }
}
PORT(8c06c5a0) {
    debug_print_instance_name(c, c->r[4], (int16_t)c->r[5], (int16_t)c->r[6], c->r[7]);
}

/* 0x8C06C6A0: DEBUG_DrawSingleInstanceName(inst, mode) */
static void debug_draw_single_instance_name(kr_ctx *c, uint32_t inst, uint32_t mode) {
    ENTER(0x8C06C6A0u);
    FRAME(24);

    if (inst == 0u) return;
    if ((*VIEW(uint32_t, inst + 0x10u) & 512u) == 0u) return;
    if (*VIEW(uint32_t, inst + 0x1Cu) == 0u) return;

    uint32_t sxy_addr = IN_FRAME(0);
    c->r[4] = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
    c->r[5] = inst;
    c->r[6] = 0u;
    c->r[7] = sxy_addr;
    CALL(0x8C0695C0u);

    int16_t sx = *VIEW(int16_t, sxy_addr + 0u);
    int16_t sy = *VIEW(int16_t, sxy_addr + 2u);
    if ((uint16_t)(sx - 1) <= 638u && sy > 0 && sy <= 479) {
        c->r[4] = inst;
        c->r[5] = (uint32_t)(int32_t)sx;
        c->r[6] = (uint32_t)(int32_t)sy;
        c->r[7] = mode;
        CALL(0x8C06C5A0u);
    }
}
PORT(8c06c6a0) { debug_draw_single_instance_name(c, c->r[4], c->r[5]); }

/* 0x8C06C720: DEBUG_DrawTrackBoxes(gameTracker) */
static void debug_draw_track_boxes(kr_ctx *c, uint32_t gt) {
    ENTER(0x8C06C720u);
    FRAME(60);

    if ((*VIEW(uint32_t, gt + 0x18038u) & 4u) == 0u) return;

    int32_t count = *VIEW(int32_t, ADDR_TRACK_BOX_LIST);
    for (int32_t i = 0; i < count; ) {
        uint32_t box = *VIEW(uint32_t, ADDR_TRACK_BOX_LIST + 4u + (uint32_t)(i * 4));
        int16_t x0 = *VIEW(int16_t, box + 0u);
        int16_t y0 = *VIEW(int16_t, box + 2u);
        int16_t z0 = *VIEW(int16_t, box + 4u);
        int16_t x1 = *VIEW(int16_t, box + 6u);
        int16_t y1 = *VIEW(int16_t, box + 8u);
        int16_t z1 = *VIEW(int16_t, box + 10u);

        dbg_call_aabb(c, 255u, 255u, 255u, x0, y0, z0, x1, y1, z1);

        i++;
        count = *VIEW(int32_t, ADDR_TRACK_BOX_LIST);
        if (i < count) SPEND(245);
    }
}
PORT(8c06c720) { debug_draw_track_boxes(c, c->r[4]); }

/* 0x8C06C980: DEBUG_ProfileAdd(slot, delta) */
static void debug_profile_add(kr_ctx *c, uint32_t slot, int32_t delta) {
    ENTER(0x8C06C980u);
    if (slot > 5u) return;

    uint32_t entry = ADDR_PROFILE_TIMERS + slot * 24u;
    int32_t sum = *VIEW(int32_t, entry + 0u) + delta;
    *EDIT(int32_t, entry + 0u) = sum;
    if (sum > *VIEW(int32_t, entry + 4u)) {
        *EDIT(int32_t, entry + 4u) = sum;
    }
}
PORT(8c06c980) { debug_profile_add(c, c->r[4], (int32_t)c->r[5]); }

/* 0x8C06C9C0: DEBUG_ProfileReset(slot) */
static void debug_profile_reset(kr_ctx *c, uint32_t slot) {
    ENTER(0x8C06C9C0u);
    if (slot > 6u) return;

    if (slot == 6u) {
        for (uint32_t i = 0u; i < 6u; ) {
            *EDIT(uint32_t, ADDR_PROFILE_TIMERS + i * 24u) = 0u;
            i++;
            if (i <= 5u) SPEND(5);
        }
    } else {
        *EDIT(uint32_t, ADDR_PROFILE_TIMERS + slot * 24u) = 0u;
    }
}
PORT(8c06c9c0) { debug_profile_reset(c, c->r[4]); }

/* 0x8C06CAA0: DEBUG_MenuAction() */
static uint32_t debug_menu_action(kr_ctx *c) {
    ENTER(0x8C06CAA0u);
    FRAME(20);

    uint32_t idx = *VIEW(uint32_t, ADDR_DEBUG_MENU_INDEX);
    uint32_t items = *VIEW(uint32_t, ADDR_DEBUG_MENU_ITEMS);
    uint32_t label = *VIEW(uint32_t, items + idx * 24u + 12u);

    c->r[4] = *VIEW(uint32_t, ADDR_DEBUG_MENU_PLAYER);
    CALL(FN_GET_PLAYER_STATE);
    uint32_t player = c->r[0];

    if (label == 0u) return player;

    int8_t c0 = *VIEW(int8_t, label + 0u);
    int8_t c1 = *VIEW(int8_t, label + 1u);

    if (c0 == 'w' && c1 == 'i') {
        *EDIT(uint32_t, player + 0xCCu) = 0x7FFFu;
        *EDIT(uint32_t, player + 0xD4u) = 3u;
        c->r[4] = 0u;
        c->r[5] = 30u;
        CALL(FN_RACE_SET_BONUS);
        CALL(FN_RACE_IS_SPECIAL);
        if (c->r[0] != 0u) {
            c->r[4] = *VIEW(uint32_t, player + 0u);
            c->r[5] = 8u;
            CALL(FN_RACE_TRIGGER_END);
        } else {
            c->r[4] = player;
            CALL(FN_PLAYER_WIN_SETUP);
            c->r[4] = player;
            c->r[5] = 1u;
            CALL(FN_RACE_WIN_FINISH);
        }
        uint32_t gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
        *EDIT(int16_t, gt + 0x18104u) = 0;
        return 0x18104u;
    }

    if (c0 == 'r' && c1 == 'e') {
        uint32_t gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
        c->r[4] = (uint32_t)(uint16_t)(*VIEW(int16_t, gt + 0x18100u));
        CALL(FN_REQ_LEVEL_ENUM);
        gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
        *EDIT(int16_t, gt + 0x18104u) = 0;
        return 0x18104u;
    }

    if (c0 == 'f' && c1 == 'o') {
        c->r[4] = *VIEW(uint32_t, ADDR_DEBUG_MENU_STATE);
        c->r[5] = player;
        CALL(FN_DEBUG_FORCE_ACTION);
        return c->r[0];
    }

    if (c0 != 't') return (uint32_t)(int32_t)c0;
    if (c1 != 'o') return (uint32_t)(int32_t)c1;

    uint32_t gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
    if ((uint32_t)(int32_t)(*VIEW(int16_t, gt + 0x18100u)) > 9u) return 0x18100u;

    c->r[4] = *VIEW(uint32_t, ADDR_DEBUG_MENU_STATE);
    CALL(FN_DEBUG_GET_AI_MODE);
    if (c->r[0] != 2u) {
        c->r[4] = *VIEW(uint32_t, ADDR_DEBUG_MENU_STATE);
        c->r[5] = 2u;
        c->r[6] = *VIEW(uint32_t, player + 8u);
        CALL(FN_DEBUG_SET_AI_MODE);
    } else {
        c->r[4] = *VIEW(uint32_t, ADDR_DEBUG_MENU_STATE);
        c->r[5] = player;
        CALL(FN_DEBUG_TOGGLE_AI_OFF);
    }
    return c->r[0];
}
PORT(8c06caa0) { c->r[0] = debug_menu_action(c); }

/* 0x8C06CC60: DEBUG_MenuUseOldCode() */
static uint32_t debug_menu_use_old_code(kr_ctx *c) {
    ENTER(0x8C06CC60u);
    FRAME(12);

    uint32_t flags = *VIEW(uint32_t, ADDR_DEBUG_CODE_FLAGS) ^ 2u;
    *EDIT(uint32_t, ADDR_DEBUG_CODE_FLAGS) = flags;

    uint32_t item = *VIEW(uint32_t, ADDR_DEBUG_MENU_ITEMS) +
                    *VIEW(uint32_t, ADDR_DEBUG_MENU_INDEX) * 24u;
    *EDIT(uint32_t, item + 12u) = ((flags & 2u) != 0u) ? STR_USE_NEW_CODE : STR_USE_OLD_CODE;

    c->r[4] = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
    CALL(FN_DEBUG_RESET_MENU);
    return c->r[0];
}
PORT(8c06cc60) { c->r[0] = debug_menu_use_old_code(c); }

/* ---- Camera spline, frustum, shake, and free-cam routines ----------------------------------- */

/* 0x8C06CD60: CAMERA_FinishSpline(camera, gameTracker) */
static void camera_finish_spline(kr_ctx *c, uint32_t cam) {
    ENTER(0x8C06CD60u);
    FRAME(24);

    for (;;) {
        c->r[4] = cam;
        CALL(0x8C06CF20u);
        if (c->r[0] == 0u) break;
        SPEND(7);
    }

    uint32_t end_sig = *VIEW(uint32_t, cam + 0xE0u);
    if (end_sig != 0u) {
        c->r[4] = 0u;
        c->r[5] = end_sig + 4u;
        CALL(FN_SIGNAL_HANDLE);
        *EDIT(uint32_t, cam + 0xE0u) = 0u;
    }
}
PORT(8c06cd60) { camera_finish_spline(c, c->r[4]); }

/* 0x8C06CDC0: CAMERA_StartSpline(camera, chunk) */
static void camera_start_spline(kr_ctx *c, uint32_t cam, uint32_t chunk) {
    ENTER(0x8C06CDC0u);
    FRAME(44);

    *EDIT(uint32_t, cam + 0xDCu) = 0u;
    *EDIT(uint32_t, cam + 0xE0u) = 0u;
    *EDIT(uint32_t, cam + 0xE4u) = 0u;
    *EDIT(uint32_t, cam + 0xE8u) = 0u;

    uint32_t when_done = 0u;
    uint32_t at_start = 0u;
    uint32_t allow_skip = 1u;
    uint32_t allow_fast = 1u;

    uint32_t cur = chunk + 12u;
    uint32_t end = chunk + (*VIEW(uint32_t, chunk + 8u) << 2);

    uint32_t tag_isat_0 = *VIEW(uint32_t, STR_TAG_ISAT + 0u);
    uint32_t tag_isat_1 = *VIEW(uint32_t, STR_TAG_ISAT + 4u);
    uint32_t tag_look_0 = *VIEW(uint32_t, STR_TAG_LOOK + 0u);
    uint32_t tag_done_0 = *VIEW(uint32_t, STR_TAG_WHENDONE + 0u);
    uint32_t tag_done_1 = *VIEW(uint32_t, STR_TAG_WHENDONE + 4u);
    uint32_t tag_start_0 = *VIEW(uint32_t, STR_TAG_ATSTART + 0u);
    uint32_t tag_start_1 = *VIEW(uint32_t, STR_TAG_ATSTART + 4u);
    uint32_t tag_noskip_0 = *VIEW(uint32_t, STR_TAG_NOSKIP + 0u);
    uint32_t tag_noskip_1 = *VIEW(uint32_t, STR_TAG_NOSKIP + 4u);
    uint32_t tag_nofast_0 = *VIEW(uint32_t, STR_TAG_NOFAST + 0u);
    uint32_t tag_nofast_1 = *VIEW(uint32_t, STR_TAG_NOFAST + 4u);

    while (cur < end) {
        uint32_t w0 = *VIEW(uint32_t, cur + 0u);
        uint32_t w1 = *VIEW(uint32_t, cur + 4u);
        if (w0 == tag_isat_0 && w1 == tag_isat_1) {
            uint32_t p = *VIEW(uint32_t, cur + 12u);
            if (p != 0u) p = *VIEW(uint32_t, p + 0x24u);
            *EDIT(uint32_t, cam + 0xE4u) = p;
        } else if (w0 == tag_look_0) {
            uint32_t p = *VIEW(uint32_t, cur + 12u);
            if (p != 0u) p = *VIEW(uint32_t, p + 0x24u);
            *EDIT(uint32_t, cam + 0xE8u) = p;
        } else if (w0 == tag_done_0 && w1 == tag_done_1) {
            when_done = *VIEW(uint32_t, cur + 12u);
        } else if (w0 == tag_start_0 && w1 == tag_start_1) {
            at_start = *VIEW(uint32_t, cur + 12u);
        } else if (w0 == tag_noskip_0 && w1 == tag_noskip_1) {
            allow_skip = 0u;
        } else if (w0 == tag_nofast_0 && w1 == tag_nofast_1) {
            allow_fast = 0u;
        }

        cur += (*VIEW(uint32_t, cur + 8u) << 2);
        if (cur < end) SPEND(87);
    }

    uint32_t pos_spline = *VIEW(uint32_t, cam + 0xE4u);
    if (pos_spline != 0u && *VIEW(uint32_t, pos_spline + 0u) != 0u) {
        *EDIT(uint32_t, cam + 0xE0u) = when_done;
        *EDIT(uint32_t, cam + 0xDCu) = at_start;
        *EDIT(uint32_t, cam + 0x110u) = allow_skip;
        *EDIT(uint32_t, cam + 0x10Cu) = allow_fast;
        c->r[4] = cam;
        c->r[5] = 1u;
        CALL(0x8C06D460u);
    }
}
PORT(8c06cdc0) { camera_start_spline(c, c->r[4], c->r[5]); }

/* 0x8C06CF20: CAMERA_UpdateSpline(camera) */
static uint32_t camera_update_spline(kr_ctx *c, uint32_t cam) {
    ENTER(0x8C06CF20u);
    FRAME(40);

    uint32_t pos_spline = *VIEW(uint32_t, cam + 0xE4u);
    uint32_t look_spline = *VIEW(uint32_t, cam + 0xE8u);

    c->r[4] = *VIEW(uint32_t, pos_spline + 0u);
    c->r[5] = cam + 0xECu;
    CALL(FN_SPLINE_GET_POINT);
    uint32_t pos_pt = c->r[0];
    if (pos_pt != 0u) {
        *EDIT(int16_t, cam + 0u) = *VIEW(int16_t, pos_pt + 0u);
        *EDIT(int16_t, cam + 2u) = *VIEW(int16_t, pos_pt + 2u);
        *EDIT(int16_t, cam + 4u) = *VIEW(int16_t, pos_pt + 4u);
    }

    uint32_t look_pt = 0u;
    if (look_spline != 0u) {
        c->r[4] = *VIEW(uint32_t, look_spline + 0u);
        c->r[5] = cam + 0xFCu;
        CALL(FN_SPLINE_GET_POINT);
        look_pt = c->r[0];
    }

    uint32_t rot_spline = *VIEW(uint32_t, pos_spline + 4u);
    if (rot_spline != 0u) {
        c->r[4] = rot_spline;
        c->r[5] = cam + 0xF0u;
        CALL(FN_SPLINE_ADVANCE_ROT);
        if (c->r[0] != 0u) {
            uint32_t euler_addr = IN_FRAME(0);
            c->r[4] = *VIEW(uint32_t, pos_spline + 4u);
            c->r[5] = cam + 0xF0u;
            c->r[6] = euler_addr;
            CALL(FN_SPLINE_GET_ROT);
            *EDIT(int16_t, cam + 8u) = *VIEW(int16_t, euler_addr + 0u);
            *EDIT(int16_t, cam + 10u) = *VIEW(int16_t, euler_addr + 2u);
            *EDIT(int16_t, cam + 12u) = *VIEW(int16_t, euler_addr + 4u);
        }
    } else {
        c->r[4] = cam + 8u;
        c->r[5] = look_pt;
        c->r[6] = cam;
        CALL(0x8C06D020u);
    }

    return (pos_pt != 0u) ? 1u : 0u;
}
PORT(8c06cf20) { c->r[0] = camera_update_spline(c, c->r[4]); }

/* 0x8C06D020: CAMERA_LookAtTarget(out_rot, target, origin) */
static void camera_look_at_target(kr_ctx *c, uint32_t out_rot, uint32_t target, uint32_t origin) {
    ENTER(0x8C06D020u);
    FRAME(48);

    if (target == 0u) return;

    int32_t dx = (int32_t)(*VIEW(int16_t, origin + 0u)) - (int32_t)(*VIEW(int16_t, target + 0u));
    int32_t dy = (int32_t)(*VIEW(int16_t, origin + 2u)) - (int32_t)(*VIEW(int16_t, target + 2u));
    int32_t dz = (int32_t)(*VIEW(int16_t, origin + 4u)) - (int32_t)(*VIEW(int16_t, target + 4u));

    int32_t dist_sq = dx * dx + dy * dy;
    int32_t horiz;
    if (dist_sq > 0x8000000) {
        c->r[4] = (uint32_t)dist_sq;
        CALL(FN_MATH_SQRT);
        int32_t sq = (int32_t)c->r[0];
        if (sq < 0) sq += 63;
        horiz = sq >> 6;
    } else if (dist_sq > 0x80000) {
        c->r[4] = (uint32_t)(dist_sq << 4);
        c->r[5] = 4u;
        CALL(FN_MATH_SQRT_SHIFT);
        horiz = ((int32_t)c->r[0] + 8) >> 4;
    } else {
        c->r[4] = (uint32_t)(dist_sq << 12);
        CALL(FN_MATH_SQRT);
        horiz = ((int32_t)c->r[0]) >> 12;
    }

    c->r[4] = (uint32_t)dz;
    c->r[5] = (uint32_t)horiz;
    CALL(FN_MATH_ATAN2);
    *EDIT(int16_t, out_rot + 0u) = (int16_t)(-(int32_t)c->r[0]);
    *EDIT(int16_t, out_rot + 2u) = 0;

    c->r[4] = (uint32_t)dy;
    c->r[5] = (uint32_t)dx;
    CALL(FN_MATH_ATAN2);
    *EDIT(int16_t, out_rot + 4u) = (int16_t)((int32_t)c->r[0] + 1024);
}
PORT(8c06d020) { camera_look_at_target(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C06D120: CAMERA_ProcessSpline(camera, gameTracker) */
static void camera_process_spline(kr_ctx *c, uint32_t cam, uint32_t gt) {
    ENTER(0x8C06D120u);
    FRAME(24);

    uint32_t start_sig = *VIEW(uint32_t, cam + 0xDCu);
    if (start_sig != 0u) {
        c->r[4] = 0u;
        c->r[5] = start_sig + 4u;
        CALL(FN_SIGNAL_HANDLE);
        *EDIT(uint32_t, cam + 0xDCu) = 0u;
    }

    int skip = 0;
    if (*VIEW(uint32_t, cam + 0x110u) != 0u) {
        if (((*VIEW(uint32_t, gt + 0x17E30u) |
              *VIEW(uint32_t, gt + 0x17E44u) |
              *VIEW(uint32_t, gt + 0x17E58u) |
              *VIEW(uint32_t, gt + 0x17E6Cu)) & 0x4000u) != 0u) {
            skip = 1;
        }
    }

    if (!skip) {
        uint32_t global_gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
        if (*VIEW(int16_t, global_gt + 0x18100u) == 13) {
            uint16_t next_lvl = (uint16_t)(*VIEW(int16_t, gt + 0x18102u));
            if (next_lvl != 0xFFFFu && next_lvl != 14u && next_lvl != 15u && next_lvl != 16u) {
                skip = 1;
            }
        }
    }

    if (skip) {
        uint32_t global_gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
        if (*VIEW(int16_t, global_gt + 0x18100u) == 13) {
            *EDIT(int16_t, global_gt + 0x180F4u) = 0;
        }
    }

    if (*VIEW(uint32_t, cam + 0x10Cu) != 0u) {
        if (((*VIEW(uint32_t, gt + 0x17E30u) |
              *VIEW(uint32_t, gt + 0x17E44u) |
              *VIEW(uint32_t, gt + 0x17E58u) |
              *VIEW(uint32_t, gt + 0x17E6Cu)) & 240u) != 0u) {
            c->r[4] = cam;
            CALL(0x8C06CF20u);
        }
    }

    if (!skip) {
        c->r[4] = cam;
        CALL(0x8C06CF20u);
        if (c->r[0] != 0u) return;
    }

    c->r[4] = cam;
    c->r[5] = gt;
    CALL(0x8C06CD60u);
}
PORT(8c06d120) { camera_process_spline(c, c->r[4], c->r[5]); }

/* 0x8C06D260: CAMERA_Get(index) */
static uint32_t camera_get(kr_ctx *c, uint32_t idx) {
    ENTER(0x8C06D260u);
    if (idx == 0u) return ADDR_CAM_GLOBAL_0;
    if (idx == 1u) return ADDR_CAM_GLOBAL_1;
    if (idx == 2u) return ADDR_CAM_GLOBAL_2;
    return ADDR_CAM_GLOBAL_3;
}
PORT(8c06d260) { c->r[0] = camera_get(c, c->r[4]); }

/* 0x8C06D2A0: CAMERA_CalculateViewVolumeNormals(camera) */
static void camera_calculate_view_volume_normals(kr_ctx *c, uint32_t cam) {
    ENTER(0x8C06D2A0u);
    FRAME(76);

    CALL(FN_GET_SCREEN_W);
    int32_t hx = b2_sdiv(c, 0xA0000, (int32_t)c->r[0]) << 4;

    CALL(FN_GET_SCREEN_H);
    int32_t hy = b2_sdiv(c, 0x78000, (int32_t)c->r[0]) << 4;

    if (*VIEW(int32_t, ADDR_SPLIT_SCREEN_COUNT) == 2) hy >>= 1;

    int16_t z = (int16_t)((*VIEW(int16_t, cam + 0x78u)) << 4);
    int16_t sx = (int16_t)hx;
    int16_t sy = (int16_t)hy;

    uint32_t v_tl = IN_FRAME(0);
    uint32_t v_tr = IN_FRAME(8);
    uint32_t v_bl = IN_FRAME(16);
    uint32_t v_br = IN_FRAME(24);

    *EDIT(int16_t, v_tl + 0u) = (int16_t)(-sx);
    *EDIT(int16_t, v_tl + 2u) = (int16_t)(-sy);
    *EDIT(int16_t, v_tl + 4u) = z;

    *EDIT(int16_t, v_tr + 0u) = sx;
    *EDIT(int16_t, v_tr + 2u) = (int16_t)(-sy);
    *EDIT(int16_t, v_tr + 4u) = z;

    *EDIT(int16_t, v_bl + 0u) = (int16_t)(-sx);
    *EDIT(int16_t, v_bl + 2u) = sy;
    *EDIT(int16_t, v_bl + 4u) = z;

    *EDIT(int16_t, v_br + 0u) = sx;
    *EDIT(int16_t, v_br + 2u) = sy;
    *EDIT(int16_t, v_br + 4u) = z;

    *EDIT(int16_t, cam + 0x80u) = 0;
    *EDIT(int16_t, cam + 0x82u) = 0;
    *EDIT(int16_t, cam + 0x84u) = 0x1000;

    const uint32_t dst_off[4] = { 0x88u, 0x90u, 0x98u, 0xA0u };
    const uint32_t va[4] = { v_bl, v_tr, v_tl, v_br };
    const uint32_t vb[4] = { v_tl, v_br, v_tr, v_bl };
    for (int i = 0; i < 4; i++) {
        c->r[4] = cam + dst_off[i];
        c->r[5] = va[i];
        c->r[6] = vb[i];
        CALL(FN_VEC_CROSS);
        c->r[4] = cam + dst_off[i];
        CALL(FN_VEC_NORMALIZE);
    }
}
PORT(8c06d2a0) { camera_calculate_view_volume_normals(c, c->r[4]); }

/* 0x8C06D3E0: CAMERA_SetProjDistance(camera, dist) */
static void camera_set_proj_distance(kr_ctx *c, uint32_t cam, int32_t dist) {
    ENTER(0x8C06D3E0u);
    FRAME(8);

    int32_t half = dist / 2;
    *EDIT(int32_t, ADDR_PROJ_DIST_I32) = dist;
    *EDIT(float, ADDR_PROJ_DIST_F32) = (float)dist;
    *EDIT(int32_t, ADDR_HALF_PROJ_I32) = half;
    *EDIT(float, ADDR_HALF_PROJ_F32) = (float)half;
    *EDIT(int32_t, cam + 0x78u) = dist;

    c->r[4] = cam;
    CALL(0x8C06D2A0u);

    uint32_t gt = *VIEW(uint32_t, ADDR_GAME_TRACKER_PTR);
    c->r[4] = *VIEW(uint32_t, gt + 0x60u);
    CALL(FN_LIGHT_UPDATE_PROJ);
}
PORT(8c06d3e0) { camera_set_proj_distance(c, c->r[4], (int32_t)c->r[5]); }

/* 0x8C06D460: CAMERA_SetMode(camera, mode) */
static void camera_set_mode(kr_ctx *c, uint32_t cam, uint32_t mode) {
    ENTER(0x8C06D460u);
    *EDIT(uint32_t, cam + 0xC8u) = mode;
}
PORT(8c06d460) { camera_set_mode(c, c->r[4], c->r[5]); }

/* 0x8C06D480: CAMERA_Init(camera) */
static void camera_init(kr_ctx *c, uint32_t cam) {
    ENTER(0x8C06D480u);
    FRAME(48);

    int32_t sum_x = 0, sum_y = 0, sum_z = 0;
    b2_memset(c, cam, 0, 276u);

    for (int32_t i = 0; i < 15; ) {
        CALL(FN_RAND);
        int16_t rx = (int16_t)(((int32_t)c->r[0] % 256) - 128);
        *EDIT(int16_t, ADDR_CAM_SHAKE_TABLE + (uint32_t)(i * 8) + 0u) = rx;

        CALL(FN_RAND);
        int16_t ry = (int16_t)(((int32_t)c->r[0] % 256) - 128);
        *EDIT(int16_t, ADDR_CAM_SHAKE_TABLE + (uint32_t)(i * 8) + 2u) = ry;

        CALL(FN_RAND);
        int16_t rz = (int16_t)(((int32_t)c->r[0] % 256) - 128);
        *EDIT(int16_t, ADDR_CAM_SHAKE_TABLE + (uint32_t)(i * 8) + 4u) = rz;

        sum_x += rx;
        sum_y += ry;
        sum_z += rz;

        i++;
        if (i <= 14) SPEND(61);
    }

    *EDIT(int16_t, ADDR_CAM_SHAKE_LAST + 0u) = (int16_t)(-sum_x);
    *EDIT(int16_t, ADDR_CAM_SHAKE_LAST + 2u) = (int16_t)(-sum_y);
    *EDIT(int16_t, ADDR_CAM_SHAKE_LAST + 4u) = (int16_t)(-sum_z);

    *EDIT(uint32_t, cam + 0x74u) = 0x2FA8u;
    if (cam == ADDR_CAM_GLOBAL_0) {
        *EDIT(uint32_t, cam + 0x68u) = 0x8C1CDE24u;
        *EDIT(uint32_t, cam + 0x6Cu) = 0x8C1CDDE4u;
        *EDIT(uint32_t, cam + 0x70u) = 0x8C1CDA9Cu;
    } else if (cam == ADDR_CAM_GLOBAL_1) {
        *EDIT(uint32_t, cam + 0x68u) = 0x8C1CDE04u;
        *EDIT(uint32_t, cam + 0x6Cu) = 0x8C1CDE44u;
        *EDIT(uint32_t, cam + 0x70u) = 0x8C1CDCB0u;
    } else if (cam == ADDR_CAM_GLOBAL_2) {
        *EDIT(uint32_t, cam + 0x68u) = 0x8C1CDB5Cu;
        *EDIT(uint32_t, cam + 0x6Cu) = 0x8C1CDF98u;
        *EDIT(uint32_t, cam + 0x70u) = 0x8C1CDE64u;
    } else {
        *EDIT(uint32_t, cam + 0x68u) = 0x8C1CDABCu;
        *EDIT(uint32_t, cam + 0x6Cu) = 0x8C1CDA7Cu;
        *EDIT(uint32_t, cam + 0x70u) = 0x8C1CDB7Cu;
    }

    c->r[4] = cam;
    c->r[5] = 0u;
    CALL(0x8C06D460u);

    *EDIT(int16_t, cam + 0xD4u) = 0x1000;
    *EDIT(int16_t, cam + 0xD6u) = 0x1000;
    *EDIT(int16_t, cam + 0xD8u) = 0x1000;

    c->r[4] = cam;
    c->r[5] = 320u;
    CALL(0x8C06D3E0u);
}
PORT(8c06d480) { camera_init(c, c->r[4]); }

/* 0x8C06D660: CAMERA_UpdateViewVolume(camera) */
static void camera_update_view_volume(kr_ctx *c, uint32_t cam) {
    ENTER(0x8C06D660u);
    FRAME(36);

    const uint32_t src_off[5] = { 0x80u, 0x88u, 0x90u, 0x98u, 0xA0u };
    const uint32_t dst_off[5] = { 0x10u, 0x16u, 0x1Cu, 0x30u, 0x36u };

    for (int i = 0; i < 5; i++) {
        uint32_t inv_mat = *VIEW(uint32_t, cam + 0x70u);
        b2_gte_load_rt(inv_mat);
        b2_gte_set_v(B2_GTE_V0_ADDR,
                     *VIEW(int16_t, cam + src_off[i] + 0u),
                     *VIEW(int16_t, cam + src_off[i] + 2u),
                     *VIEW(int16_t, cam + src_off[i] + 4u));
        CALL(B2_GTE_MVMVA_V0);
        *EDIT(int16_t, cam + dst_off[i] + 0u) = *VIEW(int16_t, B2_GTE_MAC_ADDR + 0u);
        *EDIT(int16_t, cam + dst_off[i] + 2u) = *VIEW(int16_t, B2_GTE_MAC_ADDR + 4u);
        *EDIT(int16_t, cam + dst_off[i] + 4u) = *VIEW(int16_t, B2_GTE_MAC_ADDR + 8u);
    }

    b2_gte_load_rt(cam + 0x10u);
    b2_gte_set_v(B2_GTE_V0_ADDR,
                 *VIEW(int16_t, cam + 0u),
                 *VIEW(int16_t, cam + 2u),
                 *VIEW(int16_t, cam + 4u));
    CALL(B2_GTE_MVMVA_V0);
    *EDIT(int32_t, cam + 0x50u) = *VIEW(int32_t, B2_GTE_MAC_ADDR + 0u);
    *EDIT(int32_t, cam + 0x54u) = *VIEW(int32_t, B2_GTE_MAC_ADDR + 4u);
    *EDIT(int32_t, cam + 0x58u) = *VIEW(int32_t, B2_GTE_MAC_ADDR + 8u);

    b2_gte_load_rt(cam + 0x30u);
    b2_gte_set_v(B2_GTE_V0_ADDR,
                 *VIEW(int16_t, cam + 0u),
                 *VIEW(int16_t, cam + 2u),
                 *VIEW(int16_t, cam + 4u));
    CALL(B2_GTE_MVMVA_V0);
    *EDIT(int32_t, cam + 0x5Cu) = *VIEW(int32_t, B2_GTE_MAC_ADDR + 0u);
    *EDIT(int32_t, cam + 0x60u) = *VIEW(int32_t, B2_GTE_MAC_ADDR + 4u);
    *EDIT(int32_t, cam + 0x64u) = *VIEW(int32_t, B2_GTE_MAC_ADDR + 8u);
}
PORT(8c06d660) { camera_update_view_volume(c, c->r[4]); }

/* 0x8C06DB00: CAMERA_Process(camera, gameTracker) */
static void camera_process(kr_ctx *c, uint32_t cam, uint32_t gt) {
    ENTER(0x8C06DB00u);
    FRAME(24);

    int16_t px = *VIEW(int16_t, cam + 0u);
    int16_t py = *VIEW(int16_t, cam + 2u);
    int16_t pz = *VIEW(int16_t, cam + 4u);
    *EDIT(int16_t, cam + 0xC0u) = px;
    *EDIT(int16_t, cam + 0xC2u) = py;
    *EDIT(int16_t, cam + 0xC4u) = pz;

    int32_t timer = *VIEW(int32_t, cam + 0xCCu);
    if (timer > 0) {
        int32_t scale = *VIEW(int32_t, cam + 0xD0u);
        uint32_t idx = (uint32_t)(timer % 16);
        int16_t sx = *VIEW(int16_t, ADDR_CAM_SHAKE_TABLE + idx * 8u + 0u);
        *EDIT(int16_t, cam + 0u) = (int16_t)(((sx * scale) >> 12) + px);

        int32_t t1 = *VIEW(int32_t, cam + 0xCCu);
        uint32_t idx1 = (uint32_t)(t1 % 16);
        int16_t sy = *VIEW(int16_t, ADDR_CAM_SHAKE_TABLE + idx1 * 8u + 2u);
        *EDIT(int16_t, cam + 2u) = (int16_t)(((sy * *VIEW(int32_t, cam + 0xD0u)) >> 12) +
                                             *VIEW(int16_t, cam + 2u));

        int32_t t2 = *VIEW(int32_t, cam + 0xCCu);
        uint32_t idx2 = (uint32_t)(t2 % 16);
        int16_t sz = *VIEW(int16_t, ADDR_CAM_SHAKE_TABLE + idx2 * 8u + 4u);
        *EDIT(int16_t, cam + 4u) = (int16_t)(((sz * *VIEW(int32_t, cam + 0xD0u)) >> 12) +
                                             *VIEW(int16_t, cam + 4u));

        *EDIT(int32_t, cam + 0xCCu) = *VIEW(int32_t, cam + 0xCCu) - 1;
    }

    if (*VIEW(uint32_t, cam + 0xC8u) == 1u) {
        *EDIT(int32_t, cam + 0x78u) = 320;
        c->r[4] = cam;
        c->r[5] = gt;
        CALL(0x8C06D120u);
    }
}
PORT(8c06db00) { camera_process(c, c->r[4], c->r[5]); }

/* 0x8C06DC00: CAMERA_SaveFreeCam(camera) */
static void camera_save_free_cam(kr_ctx *c, uint32_t cam) {
    ENTER(0x8C06DC00u);
    *EDIT(int16_t, cam + 0xA8u) = *VIEW(int16_t, cam + 0u);
    *EDIT(int16_t, cam + 0xAAu) = *VIEW(int16_t, cam + 2u);
    *EDIT(int16_t, cam + 0xACu) = *VIEW(int16_t, cam + 4u);
    *EDIT(int16_t, cam + 0xB0u) = *VIEW(int16_t, cam + 8u);
    *EDIT(int16_t, cam + 0xB2u) = *VIEW(int16_t, cam + 10u);
    *EDIT(int16_t, cam + 0xB4u) = *VIEW(int16_t, cam + 12u);
}
PORT(8c06dc00) { camera_save_free_cam(c, c->r[4]); }

/* 0x8C06DC40: CAMERA_GetFreeCamRot(camera, out_rot) */
static void camera_get_free_cam_rot(kr_ctx *c, uint32_t cam, uint32_t dst) {
    ENTER(0x8C06DC40u);
    if (dst == 0u) return;
    *EDIT(int16_t, dst + 0u) = *VIEW(int16_t, cam + 0xB0u);
    *EDIT(int16_t, dst + 2u) = *VIEW(int16_t, cam + 0xB2u);
    *EDIT(int16_t, dst + 4u) = *VIEW(int16_t, cam + 0xB4u);
    *EDIT(int16_t, dst + 6u) = *VIEW(int16_t, cam + 0xB6u);
}
PORT(8c06dc40) { camera_get_free_cam_rot(c, c->r[4], c->r[5]); }

/* 0x8C06DC80: CAMERA_MoveFreeCamXY(camera, delta) */
static void camera_move_free_cam_xy(kr_ctx *c, uint32_t cam, uint32_t delta) {
    ENTER(0x8C06DC80u);
    *EDIT(int16_t, cam + 0xA8u) = (int16_t)(*VIEW(int16_t, cam + 0xA8u) + *VIEW(int16_t, delta + 0u));
    *EDIT(int16_t, cam + 0xAAu) = (int16_t)(*VIEW(int16_t, cam + 0xAAu) + *VIEW(int16_t, delta + 4u));
}
PORT(8c06dc80) { camera_move_free_cam_xy(c, c->r[4], c->r[5]); }

/* 0x8C06DCC0: CAMERA_UpdateFreeCam(camera, pad_ptr) */
static void camera_update_free_cam(kr_ctx *c, uint32_t cam, uint32_t pad_ptr) {
    ENTER(0x8C06DCC0u);
    uint32_t buttons = *VIEW(uint32_t, pad_ptr);

    if ((buttons & 0x4001u) == 0x4001u) {
        *EDIT(int16_t, cam + 0xACu) = (int16_t)(*VIEW(int16_t, cam + 0xACu) + 40);
        return;
    }
    if ((buttons & 0x4002u) == 0x4002u) {
        *EDIT(int16_t, cam + 0xACu) = (int16_t)(*VIEW(int16_t, cam + 0xACu) - 40);
        return;
    }

    if ((buttons & 256u) != 0u) {
        *EDIT(int16_t, cam + 0xB4u) = (int16_t)((*VIEW(int16_t, cam + 0xB4u) - 32) & 4095);
    }
    if ((*VIEW(uint32_t, pad_ptr) & 512u) != 0u) {
        *EDIT(int16_t, cam + 0xB4u) = (int16_t)((*VIEW(int16_t, cam + 0xB4u) + 32) & 4095);
    }

    if ((*VIEW(uint32_t, pad_ptr) & 0x40000002u) == 0x40000002u) {
        int32_t rx = *VIEW(int16_t, cam + 0xB0u) & 4095;
        *EDIT(int16_t, cam + 0xB0u) = (int16_t)rx;
        if ((uint16_t)(rx - 1008) > 1040u) {
            *EDIT(int16_t, cam + 0xB0u) = (int16_t)((rx + 8) & 4095);
        }
    }

    if ((*VIEW(uint32_t, pad_ptr) & 0x40000001u) == 0x40000001u) {
        int32_t rx = *VIEW(int16_t, cam + 0xB0u);
        if ((uint16_t)(rx - 2048) > 1040u) {
            *EDIT(int16_t, cam + 0xB0u) = (int16_t)((rx - 8) & 4095);
        }
    }
}
PORT(8c06dcc0) { camera_update_free_cam(c, c->r[4], c->r[5]); }
