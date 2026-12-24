/* OpenMagicalRacingTour's port: split-screen viewports, ordering-table submission,
 * camera batch updates, and 2D HUD model/needle rendering (0x8C084FE0-0x8C086920).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "b3_internal.h"

/* Viewport table (5 slots x 208 bytes at 0x8C1CEEA0) */
#define MRT_VIEWPORT_TABLE_ADDR     0x8C1CEEA0u
#define MRT_VIEWPORT_STRIDE         208u
#define MRT_GFX_EXTRA_VIEW_ADDR     0x8C13D098u     /* 3-player 4th-quadrant filler flag */
#define MRT_GFX_CLEAR_PRIM_ADDR     0x8C1CF2B4u
#define MRT_GFX_HUD_ENV_PRIM_ADDR   0x8C1CF2ACu
#define MRT_GFX_HUD_OT_ADDR         0x8C178B14u
#define MRT_GFX_DIAG_HOOK_ADDR      0x8C1789D0u
#define MRT_GFX_PROJ_FLAG_ADDR      0x8C13D394u

/* GTE / Kamui software projection & lighting globals */
#define GTE_LIGHT_MAT_ADDR          0x8C1A8948u
#define GTE_COLOR_MAT_ADDR          0x8C1A9554u
#define GTE_ROT_MAT_ADDR            0x8C1A89A0u
#define GTE_IR_VEC_ADDR             0x8C1A89C0u
#define GTE_V0_VEC_ADDR             0x8C1A89F8u
#define GTE_MAC_VEC_ADDR            0x8C1A8C90u
#define GTE_SCR_CENTER_X_ADDR       0x8C1A9574u
#define GTE_SCR_CENTER_Y_ADDR       0x8C1A8CF0u
#define GTE_PROJ_H_ADDR             0x8C1A9578u
#define GTE_PROJ_HALF_H_ADDR        0x8C1A89C8u
#define GTE_AMBIENT_R_ADDR          0x8C1A89F4u
#define GTE_AMBIENT_G_ADDR          0x8C1A8940u
#define GTE_AMBIENT_B_ADDR          0x8C1A8CCCu
#define GTE_MODEL_SCRATCH_ADDR      0x8C1A819Cu

#define KAMUI_PROJ_H_F_ADDR         0x8C0100A0u
#define KAMUI_CENTER_X_F_ADDR       0x8C0100A4u
#define KAMUI_CENTER_Y_F_ADDR       0x8C0100A8u
#define KAMUI_CLIP_X0_F_ADDR        0x8C0100ACu
#define KAMUI_CLIP_X1_F_ADDR        0x8C0100B0u
#define KAMUI_CLIP_Y0_F_ADDR        0x8C0100B4u
#define KAMUI_CLIP_Y1_F_ADDR        0x8C0100B8u
#define KAMUI_HALF_H_F_ADDR         0x8C0100C4u
#define KAMUI_AMBIENT_RF_ADDR       0x8C0100D0u
#define KAMUI_AMBIENT_GF_ADDR       0x8C0100D4u
#define KAMUI_AMBIENT_BF_ADDR       0x8C0100D8u

/* 0x8C0851E0: GRAPHICS_SetViewport(idx, x, y, w, h) */
static void graphics_set_viewport(kr_ctx *c, uint32_t idx, int16_t x, int16_t y, int16_t w, int16_t h) {
    ENTER(0x8c0851e0u);
    FRAME(40);

    uint32_t base = MRT_VIEWPORT_TABLE_ADDR + idx * MRT_VIEWPORT_STRIDE;
    *EDIT(int16_t, base + 0xC0u) = x;
    *EDIT(int16_t, base + 0xC2u) = y;
    *EDIT(int16_t, base + 0xC4u) = w;
    *EDIT(int16_t, base + 0xC6u) = h;
    *EDIT(int16_t, base + 0xC8u) = (int16_t)b3_div2_trunc(w);
    *EDIT(int16_t, base + 0xCAu) = (int16_t)b3_div2_trunc(h);

    ON_STACK(4) {
        *EDIT(uint32_t, c->r[15]) = (uint32_t)(int32_t)h;
        c->r[4] = base + 0x00u;
        c->r[5] = (uint32_t)(int32_t)x;
        c->r[6] = (uint32_t)(int32_t)y;
        c->r[7] = (uint32_t)(int32_t)w;
        CALL(0x8C0C6E60u);
    }

    *EDIT(int16_t, base + 0x14u) = (int16_t)idx;
    *EDIT(int16_t, base + 0x74u) = (int16_t)idx;

    ON_STACK(4) {
        *EDIT(uint32_t, c->r[15]) = (uint32_t)(int32_t)h;
        c->r[4] = base + 0x60u;
        c->r[5] = (uint32_t)(int32_t)x;
        c->r[6] = (uint32_t)(int32_t)y;
        c->r[7] = (uint32_t)(int32_t)w;
        CALL(0x8C0C6E60u);
    }

    *EDIT(uint8_t, base + 0x76u) = 1u;
    *EDIT(uint8_t, base + 0x16u) = 1u;
    *EDIT(uint8_t, base + 0x77u) = 1u;
    *EDIT(uint8_t, base + 0x17u) = 1u;
    *EDIT(uint8_t, base + 0x78u) = 0u;
    *EDIT(uint8_t, base + 0x18u) = 0u;

    c->r[4] = base + 0x1Cu;
    c->r[5] = base + 0x00u;
    CALL(0x8C0C6E80u);

    c->r[4] = base + 0x7Cu;
    c->r[5] = base + 0x60u;
    CALL(0x8C0C6E80u);
}
PORT(8c0851e0) {
    int16_t h = *VIEW(int16_t, c->r[15]);
    graphics_set_viewport(c, c->r[4], (int16_t)c->r[5], (int16_t)c->r[6], (int16_t)c->r[7], h);
}

/* 0x8C084FE0: GRAPHICS_SetupSplitScreen(num_players) */
void b3_graphics_setup_split_screen(kr_ctx *c, int32_t players) {
    ENTER(0x8c084fe0u);
    FRAME(32);

    *EDIT(uint32_t, MRT_GFX_PLAYERS_ADDR) = 0u;
    *EDIT(uint32_t, MRT_GFX_DRAW_MODE_ADDR) = 0u;
    *EDIT(uint32_t, MRT_GFX_EXTRA_VIEW_ADDR) = 0u;

    if (players == 2) {
        *EDIT(int32_t, MRT_GFX_PLAYERS_ADDR) = 2;
        ON_STACK(4) graphics_set_viewport(c, 0u, 0, 0, 640, 240);
        ON_STACK(4) graphics_set_viewport(c, 1u, 0, 240, 640, 240);
        uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        *EDIT(uint32_t, gt + 0x54u) = 640u;
        *EDIT(uint32_t, gt + 0x58u) = 480u;
        c->r[4] = 140u;
        c->r[5] = 150u;
        CALL(0x8C0A7F20u);
    } else if (players == 3) {
        *EDIT(int32_t, MRT_GFX_PLAYERS_ADDR) = 3;
        ON_STACK(4) graphics_set_viewport(c, 0u, 0, 0, 320, 240);
        ON_STACK(4) graphics_set_viewport(c, 1u, 320, 0, 320, 240);
        ON_STACK(4) graphics_set_viewport(c, 2u, 0, 240, 320, 240);
        ON_STACK(4) graphics_set_viewport(c, 3u, 320, 240, 320, 240);
        *EDIT(uint32_t, MRT_GFX_EXTRA_VIEW_ADDR) = 1u;
        uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        *EDIT(uint32_t, gt + 0x54u) = 320u;
        *EDIT(uint32_t, gt + 0x58u) = 240u;
        c->r[4] = 140u;
        c->r[5] = 150u;
        CALL(0x8C0A7F20u);
    } else if (players == 4) {
        *EDIT(int32_t, MRT_GFX_PLAYERS_ADDR) = 4;
        ON_STACK(4) graphics_set_viewport(c, 0u, 0, 0, 320, 240);
        ON_STACK(4) graphics_set_viewport(c, 1u, 320, 0, 320, 240);
        ON_STACK(4) graphics_set_viewport(c, 2u, 0, 240, 320, 240);
        ON_STACK(4) graphics_set_viewport(c, 3u, 320, 240, 320, 240);
        uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        *EDIT(uint32_t, gt + 0x54u) = 320u;
        *EDIT(uint32_t, gt + 0x58u) = 240u;
        c->r[4] = 140u;
        c->r[5] = 150u;
        CALL(0x8C0A7F20u);
    } else {
        *EDIT(int32_t, MRT_GFX_PLAYERS_ADDR) = 1;
        ON_STACK(4) graphics_set_viewport(c, 0u, 0, 0, 640, 480);
        uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        *EDIT(uint32_t, gt + 0x54u) = 640u;
        *EDIT(uint32_t, gt + 0x58u) = 480u;
        c->r[4] = 0u;
        c->r[5] = 0u;
        CALL(0x8C0A7F20u);
    }

    ON_STACK(4) graphics_set_viewport(c, 4u, 0, 0, 640, 480);
}
PORT(8c084fe0) {
    b3_graphics_setup_split_screen(c, (int32_t)c->r[4]);
}

/* 0x8C0852E0: GRAPHICS_UseView(view_idx) */
void b3_graphics_use_view(kr_ctx *c, uint32_t view_idx) {
    ENTER(0x8c0852e0u);

    *EDIT(uint32_t, MRT_GFX_DRAW_MODE_ADDR) = view_idx;

    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    uint32_t ot_len = *VIEW(uint32_t, gt + 0x28u) + 128u;
    uint32_t page = *VIEW(uint32_t, gt + 0x17DC0u);
    uint32_t players = *VIEW(uint32_t, MRT_GFX_PLAYERS_ADDR);
    uint32_t ot_base = *VIEW(uint32_t, gt + 0x3Cu);
    *EDIT(uint32_t, gt + 0x38u) = ot_base + ((page * players * ot_len) << 3) + ((view_idx * ot_len) << 3) + 1024u;

    uint32_t vp = MRT_VIEWPORT_TABLE_ADDR + view_idx * MRT_VIEWPORT_STRIDE + 0xC0u;
    int32_t x  = *VIEW(int16_t, vp + 0u);
    int32_t y  = *VIEW(int16_t, vp + 2u);
    int32_t w  = *VIEW(int16_t, vp + 4u);
    int32_t h  = *VIEW(int16_t, vp + 6u);
    int32_t cx = *VIEW(int16_t, vp + 8u) + x;
    int32_t cy = *VIEW(int16_t, vp + 10u) + y;

    *EDIT(int32_t, GTE_SCR_CENTER_X_ADDR) = cx;
    *EDIT(int32_t, GTE_SCR_CENTER_Y_ADDR) = cy;
    *EDIT(float, KAMUI_CENTER_X_F_ADDR) = (float)cx;
    *EDIT(float, KAMUI_CENTER_Y_F_ADDR) = (float)cy;
    *EDIT(float, KAMUI_CLIP_X0_F_ADDR)  = (float)x;
    *EDIT(float, KAMUI_CLIP_X1_F_ADDR)  = (float)(x + w - 1);
    *EDIT(float, KAMUI_CLIP_Y0_F_ADDR)  = (float)y;
    *EDIT(float, KAMUI_CLIP_Y1_F_ADDR)  = (float)(y + h - 1);
}
PORT(8c0852e0) {
    b3_graphics_use_view(c, c->r[4]);
}

/* 0x8C085420: GRAPHICS_Clear(gameTracker) */
void b3_graphics_clear(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c085420u);
    FRAME(20);

    uint32_t total = *VIEW(uint32_t, MRT_GFX_PLAYERS_ADDR) * (*VIEW(uint32_t, gt + 0x28u) + 128u);
    *EDIT(uint32_t, gt + 0x180A8u) = 0u;
    uint32_t ot_base = *VIEW(uint32_t, gt + 0x3Cu) + ((*VIEW(uint32_t, gt + 0x17DC0u) * total) << 3);
    *EDIT(uint32_t, gt + 0x38u) = ot_base + 1024u;

    c->r[4] = ot_base;
    c->r[5] = total;
    CALL(0x8C0C6580u);

    *EDIT(uint32_t, gt + 0x180A8u) = 0u;
}
PORT(8c085420) {
    b3_graphics_clear(c, c->r[4]);
}

/* 0x8C0854E0: GRAPHICS_DrawOTag(gameTracker) */
void b3_graphics_draw_otag(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c0854e0u);
    FRAME(56);

    int32_t players = *VIEW(int32_t, MRT_GFX_PLAYERS_ADDR);
    uint32_t ot_len = *VIEW(uint32_t, gt + 0x28u) + 128u;
    uint32_t page = *VIEW(uint32_t, gt + 0x17DC0u);
    uint32_t total = (uint32_t)players * ot_len;
    uint32_t ot_base = *VIEW(uint32_t, gt + 0x3Cu) + ((page * total) << 3);
    uint32_t ot_end = ot_base + (total << 3) - 8u;

    if (*VIEW(uint32_t, gt + 0x180E4u) == 0x7FFFu) {
        uint32_t ggt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        uint32_t prim_pool = *VIEW(uint32_t, ggt + 0x74u);
        uint32_t prim = *VIEW(uint32_t, prim_pool + 4u);
        *EDIT(uint32_t, prim + 0x00u) = 4u;
        *EDIT(uint8_t,  prim + 0x0Bu) = 0xF0u;
        *EDIT(int16_t,  prim + 0x0Cu) = 0;
        *EDIT(int16_t,  prim + 0x0Eu) = (int16_t)(*VIEW(int32_t, gt + 0x17DC0u) << 8);
        *EDIT(int16_t,  prim + 0x10u) = 640;
        *EDIT(int16_t,  prim + 0x12u) = 480;
        uint32_t level = *VIEW(uint32_t, gt + 0x60u);
        *EDIT(uint8_t,  prim + 0x08u) = *VIEW(uint8_t, level + 0x44u);
        *EDIT(uint8_t,  prim + 0x09u) = *VIEW(uint8_t, level + 0x45u);
        *EDIT(uint8_t,  prim + 0x0Au) = *VIEW(uint8_t, level + 0x46u);

        if (*VIEW(uint32_t, MRT_GFX_DIAG_HOOK_ADDR) != 0u) {
            c->r[4] = prim;
            CALL(0x8C0C2740u);
        }

        *EDIT(uint32_t, prim + 4u) = *VIEW(uint32_t, ot_end + 4u);
        *EDIT(uint32_t, prim + 0u) = 20u;
        *EDIT(uint32_t, ot_end + 4u) = prim;

        ggt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        *EDIT(uint32_t, *VIEW(uint32_t, ggt + 0x74u) + 4u) = prim + 20u;
        *EDIT(uint32_t, MRT_GFX_CLEAR_PRIM_ADDR) = prim;
    } else {
        c->r[4] = *VIEW(uint32_t, gt + 0x74u);
        c->r[5] = ot_end;
        c->r[6] = MRT_VIEWPORT_TABLE_ADDR;
        c->r[7] = (uint32_t)players;
        CALL(0x8C07A6E0u);
        *EDIT(uint32_t, MRT_GFX_CLEAR_PRIM_ADDR) = 0u;
    }

    int32_t cur_players = *VIEW(int32_t, MRT_GFX_PLAYERS_ADDR);
    for (int32_t i = 0; i < cur_players; i++) {
        uint32_t ggt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        uint32_t prim = *VIEW(uint32_t, *VIEW(uint32_t, ggt + 0x74u) + 4u);
        uint32_t cur_page = *VIEW(uint32_t, gt + 0x17DC0u);
        uint32_t src = (MRT_VIEWPORT_TABLE_ADDR + 0x1Cu) + cur_page * 96u + (uint32_t)i * MRT_VIEWPORT_STRIDE;
        b3_movstrsi(c, prim, src, 7u);

        if (*VIEW(int16_t, gt + 0x18104u) != 6) {
            *EDIT(uint32_t, MRT_VIEWPORT_TABLE_ADDR + (uint32_t)i * MRT_VIEWPORT_STRIDE + 0xCCu) = prim;
        }

        uint32_t high_byte = *VIEW(uint32_t, prim) & 0xFF000000u;
        if (*VIEW(uint32_t, MRT_GFX_DIAG_HOOK_ADDR) != 0u) {
            c->r[4] = prim;
            CALL(0x8C0C2740u);
        }

        int32_t rev = *VIEW(int32_t, MRT_GFX_PLAYERS_ADDR) - i - 1;
        uint32_t span = (uint32_t)rev * (*VIEW(uint32_t, gt + 0x28u) + 128u);
        uint32_t slot = ot_end - (span << 3);
        *EDIT(uint32_t, prim + 4u) = *VIEW(uint32_t, slot + 4u);
        *EDIT(uint32_t, prim + 0u) = 68u;
        *EDIT(uint32_t, slot + 4u) = prim;
        *EDIT(uint32_t, prim + 0u) = (*VIEW(uint32_t, prim + 0u) & 0x00FFFFFFu) | high_byte;

        ggt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        *EDIT(uint32_t, *VIEW(uint32_t, ggt + 0x74u) + 4u) = prim + 68u;

        cur_players = *VIEW(int32_t, MRT_GFX_PLAYERS_ADDR);
        if (i + 1 < cur_players) SPEND(88);
    }

    uint32_t ggt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    uint32_t hud_prim = *VIEW(uint32_t, *VIEW(uint32_t, ggt + 0x74u) + 4u);
    uint32_t extra = *VIEW(uint32_t, MRT_GFX_EXTRA_VIEW_ADDR);
    uint32_t env_base = extra ? 0x8C1CF12Cu : 0x8C1CF1FCu;
    uint32_t env_src = env_base + *VIEW(uint32_t, gt + 0x17DC0u) * 96u;
    b3_movstrsi(c, hud_prim, env_src, 7u);

    if (*VIEW(int16_t, gt + 0x18104u) != 6) {
        *EDIT(uint32_t, MRT_GFX_HUD_ENV_PRIM_ADDR) = hud_prim;
    }

    uint32_t high_byte = *VIEW(uint32_t, hud_prim) & 0xFF000000u;
    uint32_t hud_slot = ot_base + 1016u;
    *EDIT(uint32_t, MRT_GFX_HUD_OT_ADDR) = hud_slot;

    if (*VIEW(uint32_t, MRT_GFX_EXTRA_VIEW_ADDR) != 0u) {
        if (*VIEW(uint32_t, MRT_GFX_DIAG_HOOK_ADDR) != 0u) {
            c->r[4] = hud_prim;
            CALL(0x8C0C2740u);
        }
        *EDIT(uint32_t, hud_prim + 4u) = *VIEW(uint32_t, hud_slot + 4u);
        *EDIT(uint32_t, hud_prim + 0u) = 68u;
        *EDIT(uint32_t, hud_slot + 4u) = hud_prim;
    }

    *EDIT(uint32_t, hud_prim + 0u) = (*VIEW(uint32_t, hud_prim + 0u) & 0x00FFFFFFu) | high_byte;
    ggt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    *EDIT(uint32_t, *VIEW(uint32_t, ggt + 0x74u) + 4u) = hud_prim + 68u;

    *EDIT(uint32_t, gt + 0x17DB0u) = gt + 0x1804Cu;
    *EDIT(uint32_t, gt + 0x17DB4u) = 0u;

    c->r[4] = ot_end;
    CALL(0x8C0C62A0u);
}
PORT(8c0854e0) {
    b3_graphics_draw_otag(c, c->r[4]);
}

/* 0x8C0859A0: GRAPHICS_InitCameras(unused_r4, unused_r5, shift) */
void b3_graphics_init_cameras(kr_ctx *c, int32_t shift) {
    ENTER(0x8c0859a0u);
    FRAME(32);

    int32_t players = *VIEW(int32_t, MRT_GFX_PLAYERS_ADDR);
    for (int32_t i = 0; i < players; i++) {
        c->r[4] = (uint32_t)i;
        CALL(0x8C06D260u);  /* CAMERA_Get */
        uint32_t cam = c->r[0];

        c->r[4] = cam;
        CALL(0x8C06D480u);

        c->r[4] = cam;
        CALL(0x8C06D2A0u);  /* CAMERA_CalculateViewVolumeNormals */

        int32_t far_clip = *VIEW(int32_t, cam + 0x74u) >> 2;
        *EDIT(int32_t, cam + 0x7Cu) = i;
        *EDIT(uint32_t, cam + 0x74u) = b3_shld32((uint32_t)far_clip, shift);

        players = *VIEW(int32_t, MRT_GFX_PLAYERS_ADDR);
        if (i + 1 < players) SPEND(23);
    }
}
PORT(8c0859a0) {
    b3_graphics_init_cameras(c, (int32_t)c->r[6]);
}

/* 0x8C085A20: GRAPHICS_ProcessCameras(gameTracker) */
void b3_graphics_process_cameras(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c085a20u);
    FRAME(32);

    *EDIT(uint32_t, gt + 0x18060u) = 0u;
    int32_t players = *VIEW(int32_t, MRT_GFX_PLAYERS_ADDR);
    for (int32_t i = 0; i < players; i++) {
        c->r[4] = (uint32_t)i;
        CALL(0x8C06D260u);  /* CAMERA_Get */
        uint32_t cam = c->r[0];

        c->r[4] = cam;
        c->r[5] = gt;
        CALL(0x8C06DB00u);

        c->r[4] = cam;
        CALL(0x8C091020u);

        uint32_t cam_mat = *VIEW(uint32_t, cam + 0x6Cu);
        *EDIT(int16_t, cam_mat + 0x12u) = 0;

        c->r[4] = *VIEW(uint32_t, cam + 0x70u);
        c->r[5] = cam_mat;
        CALL(0x8C091820u);

        c->r[4] = cam;
        CALL(0x8C06D660u);

        players = *VIEW(int32_t, MRT_GFX_PLAYERS_ADDR);
        if (i + 1 < players) SPEND(31);
    }
    *EDIT(uint32_t, gt + 0x18060u) = 0u;
}
PORT(8c085a20) {
    b3_graphics_process_cameras(c, c->r[4]);
}

/* 0x8C085AE0: GRAPHICS_GetAspectScale() -> 3072 in 2-player, 4096 otherwise */
static uint32_t graphics_get_aspect_scale(kr_ctx *c) {
    ENTER(0x8c085ae0u);
    return (*VIEW(int32_t, MRT_GFX_PLAYERS_ADDR) == 2) ? 3072u : 0x1000u;
}
PORT(8c085ae0) {
    c->r[0] = graphics_get_aspect_scale(c);
}

/* Helper: load a 3x3 int16_t matrix into GTE rotation matrix registers */
static void load_gte_rot_matrix(uint32_t mat_addr) {
    for (uint32_t i = 0u; i < 9u; i++) {
        *EDIT(int16_t, GTE_ROT_MAT_ADDR + i * 2u) = *VIEW(int16_t, mat_addr + i * 2u);
    }
}

/* Helper: set default 2D-model HUD light & color matrices */
static void load_hud_color_matrix(void) {
    static const int16_t color_mat[9] = {
        4095, 2048, 4095,
        4095, 2048, 4095,
        4095, 2048, 4095,
    };
    for (uint32_t i = 0u; i < 9u; i++) {
        *EDIT(int16_t, GTE_COLOR_MAT_ADDR + i * 2u) = color_mat[i];
    }
}

/* 0x8C085BC0: GRAPHICS_DrawModel2D(x, y, model, scale_xy, scale_z, rot_z, flag, custom_arg) */
static void graphics_draw_model_2d(kr_ctx *c, int16_t x, int16_t y, uint32_t model,
                                   uint32_t scale_xy, uint32_t scale_z, uint32_t rot_z_addr,
                                   uint32_t flag, uint32_t custom_arg) {
    ENTER(0x8c085bc0u);
    FRAME(392); /* 0x188; s_X = IN_FRAME(0x188 - 0xX) */

    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    uint32_t prim_pool = *VIEW(uint32_t, gt + 0x74u);
    uint32_t ot = *VIEW(uint32_t, gt + 0x38u) - 1024u;
    uint32_t seg_mats_base = *VIEW(uint32_t, gt + 0x17D84u);
    uint32_t verts = *VIEW(uint32_t, model + 0x08u);
    uint32_t vert_pool = *VIEW(uint32_t, gt + 0x70u);

    uint32_t rot_sv_addr = IN_FRAME(0x00u);     /* s_188 */
    uint32_t scale_v_addr = IN_FRAME(0x08u);    /* s_180 */
    uint32_t root_mat_addr = IN_FRAME(0x18u);   /* s_170 */
    uint32_t light_rot_addr = IN_FRAME(0x58u);  /* s_130 */
    uint32_t id_mat_addr = IN_FRAME(0xB8u);     /* s_D0 */

    *EDIT(int16_t, rot_sv_addr + 0u) = 1024;
    *EDIT(int16_t, rot_sv_addr + 2u) = 0;
    *EDIT(int16_t, rot_sv_addr + 4u) = 0;
    *EDIT(int16_t, rot_sv_addr + 6u) = 0;

    int32_t num_faces = *VIEW(int16_t, model + 0x04u);
    if (*VIEW(uint32_t, prim_pool + 4u) + (uint32_t)(num_faces * 52) >= *VIEW(uint32_t, prim_pool + 8u)) {
        return;
    }
    int32_t num_segs = *VIEW(int16_t, model + 0x06u);
    if (seg_mats_base + ((uint32_t)num_segs << 5) + 32u > *VIEW(uint32_t, gt + 0x17D88u)) {
        return;
    }

    uint32_t rot_z = *VIEW(uint32_t, rot_z_addr) & 4095u;
    *EDIT(uint32_t, rot_z_addr) = rot_z;        /* original writes masked rot_z back to a_4 */
    *EDIT(int16_t, rot_sv_addr + 4u) = (int16_t)rot_z;

    int32_t scr_w = *VIEW(int32_t, gt + 0x54u);
    int32_t scr_h = *VIEW(int32_t, gt + 0x58u);
    int16_t dx = (int16_t)((int32_t)x - b3_div2_trunc(scr_w));
    int16_t dy = (int16_t)((int32_t)y - b3_div2_trunc(scr_h));

    c->r[4] = rot_sv_addr;
    c->r[5] = root_mat_addr;
    CALL(0x8C062800u);

    *EDIT(uint32_t, scale_v_addr + 0u) = scale_xy;
    *EDIT(uint32_t, scale_v_addr + 4u) = scale_xy;
    *EDIT(uint32_t, scale_v_addr + 8u) = scale_z;

    c->r[4] = root_mat_addr;
    c->r[5] = scale_v_addr;
    CALL(0x8C062900u);

    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    *EDIT(int32_t, root_mat_addr + 0x14u) = (int32_t)dx;
    *EDIT(int32_t, root_mat_addr + 0x18u) = (int32_t)dy;
    *EDIT(uint32_t, root_mat_addr + 0x1Cu) = *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x64u) + 0x78u);

    *EDIT(int16_t, light_rot_addr + 0x00u) = 0x1000;
    *EDIT(int16_t, light_rot_addr + 0x02u) = 0;
    *EDIT(int16_t, light_rot_addr + 0x04u) = 0;
    *EDIT(int16_t, light_rot_addr + 0x06u) = 0;
    *EDIT(int16_t, light_rot_addr + 0x08u) = 0x1000;
    *EDIT(int16_t, light_rot_addr + 0x0Au) = 0;
    *EDIT(int16_t, light_rot_addr + 0x0Cu) = 0;
    *EDIT(int16_t, light_rot_addr + 0x0Eu) = 0;
    *EDIT(int16_t, light_rot_addr + 0x10u) = 0x1000;

    c->r[4] = rot_z;
    c->r[5] = light_rot_addr;
    CALL(0x8C0622C0u);

    /* Rotate directional light matrix into GTE light matrix */
    *EDIT(int16_t, GTE_ROT_MAT_ADDR + 0x00u) = 2364;
    *EDIT(int16_t, GTE_ROT_MAT_ADDR + 0x02u) = -4364;   /* 0xEEF4 */
    *EDIT(int16_t, GTE_ROT_MAT_ADDR + 0x04u) = 2364;
    *EDIT(int16_t, GTE_ROT_MAT_ADDR + 0x06u) = 0;
    *EDIT(int16_t, GTE_ROT_MAT_ADDR + 0x08u) = 0;
    *EDIT(int16_t, GTE_ROT_MAT_ADDR + 0x0Au) = 0;
    *EDIT(int16_t, GTE_ROT_MAT_ADDR + 0x0Cu) = 0;
    *EDIT(int16_t, GTE_ROT_MAT_ADDR + 0x0Eu) = 0;
    *EDIT(int16_t, GTE_ROT_MAT_ADDR + 0x10u) = 0;

    int16_t lm[9];
    for (uint32_t col = 0u; col < 3u; col++) {
        *EDIT(int16_t, GTE_IR_VEC_ADDR + 0u) = *VIEW(int16_t, light_rot_addr + col * 2u);
        *EDIT(int16_t, GTE_IR_VEC_ADDR + 2u) = *VIEW(int16_t, light_rot_addr + 6u + col * 2u);
        *EDIT(int16_t, GTE_IR_VEC_ADDR + 4u) = *VIEW(int16_t, light_rot_addr + 12u + col * 2u);
        CALL(0x8C05FF20u);
        lm[0u + col] = *VIEW(int16_t, GTE_IR_VEC_ADDR + 0u);
        lm[3u + col] = *VIEW(int16_t, GTE_IR_VEC_ADDR + 2u);
        lm[6u + col] = *VIEW(int16_t, GTE_IR_VEC_ADDR + 4u);
    }
    for (uint32_t i = 0u; i < 9u; i++) {
        *EDIT(int16_t, GTE_LIGHT_MAT_ADDR + i * 2u) = lm[i];
    }

    load_hud_color_matrix();
    *EDIT(int32_t, GTE_AMBIENT_R_ADDR) = 1024;
    *EDIT(int32_t, GTE_AMBIENT_G_ADDR) = 1024;
    *EDIT(int32_t, GTE_AMBIENT_B_ADDR) = 1024;
    *EDIT(float, KAMUI_AMBIENT_RF_ADDR) = 0.25f;
    *EDIT(float, KAMUI_AMBIENT_GF_ADDR) = 0.25f;
    *EDIT(float, KAMUI_AMBIENT_BF_ADDR) = 0.25f;

    if ((uint32_t)(int32_t)*VIEW(int16_t, model + 0x00u) <= 56u) {
        vert_pool = GTE_MODEL_SCRATCH_ADDR;
    }

    int32_t seg_count = *VIEW(int16_t, model + 0x06u);
    uint32_t cur_mat = seg_mats_base;
    for (int32_t i = 0; i < seg_count; i++) {
        uint32_t seg = *VIEW(uint32_t, model + 0x18u) + (uint32_t)i * 24u;
        if ((*VIEW(uint32_t, seg) & 2u) == 0u) {
            for (uint32_t w = 0u; w < 8u; w++) {
                *EDIT(uint32_t, cur_mat + w * 4u) = *VIEW(uint32_t, root_mat_addr + w * 4u);
            }
        } else {
            *EDIT(int16_t, rot_sv_addr + 4u) = 0;
            c->r[4] = rot_sv_addr;
            c->r[5] = cur_mat;
            CALL(0x8C062800u);
            c->r[4] = cur_mat;
            c->r[5] = scale_v_addr;
            CALL(0x8C062900u);
        }

        load_gte_rot_matrix(root_mat_addr);
        *EDIT(int16_t, GTE_V0_VEC_ADDR + 0u) = *VIEW(int16_t, seg + 0x0Cu);
        *EDIT(int16_t, GTE_V0_VEC_ADDR + 2u) = *VIEW(int16_t, seg + 0x0Eu);
        *EDIT(int16_t, GTE_V0_VEC_ADDR + 4u) = *VIEW(int16_t, seg + 0x10u);
        CALL(0x8C05FFC0u);

        int32_t mx = *VIEW(int32_t, GTE_MAC_VEC_ADDR + 0u);
        int32_t my = *VIEW(int32_t, GTE_MAC_VEC_ADDR + 4u);
        int32_t mz = *VIEW(int32_t, GTE_MAC_VEC_ADDR + 8u);
        *EDIT(int32_t, cur_mat + 0x14u) = mx + *VIEW(int32_t, root_mat_addr + 0x14u);
        *EDIT(int32_t, cur_mat + 0x18u) = my + *VIEW(int32_t, root_mat_addr + 0x18u);
        *EDIT(int32_t, cur_mat + 0x1Cu) = mz + *VIEW(int32_t, root_mat_addr + 0x1Cu);

        cur_mat += 32u;
        seg_count = *VIEW(int16_t, model + 0x06u);
        if (i + 1 < seg_count) SPEND(207);
    }

    *EDIT(int16_t, id_mat_addr + 0x00u) = 0x1000;
    *EDIT(int16_t, id_mat_addr + 0x02u) = 0;
    *EDIT(int16_t, id_mat_addr + 0x04u) = 0;
    *EDIT(int16_t, id_mat_addr + 0x06u) = 0;
    *EDIT(int16_t, id_mat_addr + 0x08u) = 0x1000;
    *EDIT(int16_t, id_mat_addr + 0x0Au) = 0;
    *EDIT(int16_t, id_mat_addr + 0x0Cu) = 0;
    *EDIT(int16_t, id_mat_addr + 0x0Eu) = 0;
    *EDIT(int16_t, id_mat_addr + 0x10u) = 0x1000;
    *EDIT(int32_t, id_mat_addr + 0x14u) = 0;
    *EDIT(int32_t, id_mat_addr + 0x18u) = 0;
    *EDIT(int32_t, id_mat_addr + 0x1Cu) = 0;

    *EDIT(uint32_t, MRT_GFX_PROJ_FLAG_ADDR) = flag ? 1u : 0u;

    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    int32_t proj_h = *VIEW(int32_t, *VIEW(uint32_t, gt + 0x64u) + 0x78u);
    int32_t half_h = b3_div2_trunc(proj_h);
    *EDIT(int32_t, GTE_PROJ_H_ADDR) = proj_h;
    *EDIT(float, KAMUI_PROJ_H_F_ADDR) = (float)proj_h;
    *EDIT(int32_t, GTE_PROJ_HALF_H_ADDR) = half_h;
    *EDIT(float, KAMUI_HALF_H_F_ADDR) = (float)half_h;

    ON_STACK(12) {
        *EDIT(uint32_t, c->r[15] + 0u) = seg_mats_base;
        *EDIT(uint32_t, c->r[15] + 4u) = 0u;
        *EDIT(uint32_t, c->r[15] + 8u) = 0u;
        c->r[4] = verts;
        c->r[5] = vert_pool;
        c->r[6] = model;
        c->r[7] = id_mat_addr;
        CALL(0x8C094EC0u);
    }

    if (flag) {
        gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        uint32_t level = *VIEW(uint32_t, gt + 0x60u);
        uint32_t fog = *VIEW(uint32_t, level + 0xF4u);
        for (uint32_t w = 0u; w < 5u; w++) {
            *EDIT(uint32_t, fog + w * 4u) = *VIEW(uint32_t, fog + 0x3Cu + w * 4u);
        }
        int32_t v = (int32_t)*VIEW(int16_t, fog + 0x12u) << 12;
        int32_t q = b3_sdivsi3(c, v, (int32_t)scale_xy);
        *EDIT(int16_t, fog + 0x12u) = (int16_t)q;
        c->r[4] = 1u;
        CALL(0x8C095640u);
    } else {
        c->r[4] = 0u;
        CALL(0x8C095640u);
    }

    uint32_t next_prim;
    if (custom_arg) {
        ON_STACK(4) {
            *EDIT(uint32_t, c->r[15]) = custom_arg;
            c->r[4] = model;
            c->r[5] = vert_pool;
            c->r[6] = prim_pool;
            c->r[7] = ot;
            CALL(0x8C0634A0u);
        }
        next_prim = c->r[0];
    } else {
        gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        uint32_t draw_fn = *VIEW(uint32_t, gt + 0x17E90u);
        c->r[4] = model;
        c->r[5] = vert_pool;
        c->r[6] = prim_pool;
        c->r[7] = ot;
        CALL(draw_fn);
        next_prim = c->r[0];
    }

    *EDIT(uint32_t, prim_pool + 4u) = next_prim;
    CALL(0x8C08D940u);
}
PORT(8c085bc0) {
    uint32_t sp = c->r[15];
    uint32_t scale_z = *VIEW(uint32_t, sp + 0u);
    uint32_t flag = *VIEW(uint32_t, sp + 8u);
    uint32_t custom_arg = *VIEW(uint32_t, sp + 12u);
    graphics_draw_model_2d(c, (int16_t)c->r[4], (int16_t)c->r[5], c->r[6], c->r[7],
                           scale_z, sp + 4u, flag, custom_arg);
}

/* 0x8C0863A0: GRAPHICS_DrawPointerNeedle(x, y, angle) */
static void graphics_draw_pointer_needle(kr_ctx *c, int16_t x, int16_t y, uint32_t angle) {
    ENTER(0x8c0863a0u);
    FRAME(196); /* 0xC4; s_C4 = IN_FRAME(0), s_84 = IN_FRAME(0x40) */

    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    uint32_t ot = *VIEW(uint32_t, gt + 0x38u) - 1024u;
    uint32_t prim_pool = *VIEW(uint32_t, gt + 0x74u);

    if (*VIEW(uint32_t, prim_pool + 4u) + 52u >= *VIEW(uint32_t, prim_pool + 8u)) {
        return;
    }

    uint32_t prim = *VIEW(uint32_t, prim_pool + 4u);
    *EDIT(uint8_t, prim + 0x08u) = 0xC0u;
    *EDIT(uint8_t, prim + 0x09u) = 0xC0u;
    *EDIT(uint8_t, prim + 0x0Au) = 0xC0u;

    uint32_t mat_addr = IN_FRAME(0x00u);    /* s_C4 */
    uint32_t scl_addr = IN_FRAME(0x40u);    /* s_84 */

    *EDIT(int16_t, mat_addr + 0x00u) = 0x1000;
    *EDIT(int16_t, mat_addr + 0x02u) = 0;
    *EDIT(int16_t, mat_addr + 0x04u) = 0;
    *EDIT(int16_t, mat_addr + 0x06u) = 0;
    *EDIT(int16_t, mat_addr + 0x08u) = 0x1000;
    *EDIT(int16_t, mat_addr + 0x0Au) = 0;
    *EDIT(int16_t, mat_addr + 0x0Cu) = 0;
    *EDIT(int16_t, mat_addr + 0x0Eu) = 0;
    *EDIT(int16_t, mat_addr + 0x10u) = 0x1000;

    c->r[4] = angle;
    c->r[5] = mat_addr;
    CALL(0x8C0622C0u);

    *EDIT(int32_t, scl_addr + 0x00u) = 0x2000;
    *EDIT(int32_t, scl_addr + 0x04u) = 0x1000;
    *EDIT(int32_t, scl_addr + 0x08u) = 0x1000;
    *EDIT(int32_t, scl_addr + 0x0Cu) = 0;

    c->r[4] = mat_addr;
    c->r[5] = scl_addr;
    CALL(0x8C062A40u);

    int16_t pts[4][3] = {
        {  2, -5, 0 },
        { -2, -5, 0 },
        {  1, 52, 0 },
        { -1, 52, 0 },
    };

    for (uint32_t i = 0u; i < 4u; i++) {
        load_gte_rot_matrix(mat_addr);
        *EDIT(int16_t, GTE_V0_VEC_ADDR + 0u) = pts[i][0];
        *EDIT(int16_t, GTE_V0_VEC_ADDR + 2u) = pts[i][1];
        *EDIT(int16_t, GTE_V0_VEC_ADDR + 4u) = pts[i][2];
        CALL(0x8C05FFC0u);
        pts[i][0] = *VIEW(int16_t, GTE_MAC_VEC_ADDR + 0u);
        pts[i][1] = *VIEW(int16_t, GTE_MAC_VEC_ADDR + 4u);
        pts[i][2] = *VIEW(int16_t, GTE_MAC_VEC_ADDR + 8u);
    }

    *EDIT(int16_t, prim + 0x0Cu) = (int16_t)(pts[0][0] + x);
    *EDIT(int16_t, prim + 0x0Eu) = (int16_t)(pts[0][1] + y);
    *EDIT(int16_t, prim + 0x10u) = (int16_t)(pts[1][0] + x);
    *EDIT(int16_t, prim + 0x12u) = (int16_t)(pts[1][1] + y);
    *EDIT(int16_t, prim + 0x14u) = (int16_t)(pts[2][0] + x);
    *EDIT(int16_t, prim + 0x16u) = (int16_t)(pts[2][1] + y);
    *EDIT(int16_t, prim + 0x18u) = (int16_t)(pts[3][0] + x);
    *EDIT(int16_t, prim + 0x1Au) = (int16_t)(pts[3][1] + y);
    *EDIT(uint32_t, prim + 0x00u) = 6u;
    *EDIT(uint8_t,  prim + 0x0Bu) = 40u;

    if (*VIEW(uint32_t, MRT_GFX_DIAG_HOOK_ADDR) != 0u) {
        c->r[4] = prim;
        CALL(0x8C0C2740u);
    }

    *EDIT(uint32_t, prim + 4u) = *VIEW(uint32_t, ot + 4u);
    *EDIT(uint32_t, prim + 0u) = 28u;
    *EDIT(uint32_t, ot + 4u) = prim;

    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    *EDIT(uint32_t, *VIEW(uint32_t, gt + 0x74u) + 4u) += 28u;
}
PORT(8c0863a0) {
    graphics_draw_pointer_needle(c, (int16_t)c->r[4], (int16_t)c->r[5], c->r[6]);
}

/* 0x8C086920: GRAPHICS_DrawAnimatedModel2D(x, y, obj, model_idx, anim_idx, frame) */
void b3_graphics_draw_animated_model_2d(kr_ctx *c, int16_t x, int16_t y, uint32_t obj,
                                        uint32_t model_idx, uint32_t a0_addr, uint32_t a4_addr) {
    ENTER(0x8c086920u);
    FRAME(564); /* 0x234; s_X = IN_FRAME(0x234 - 0xX) */

    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    uint32_t prim_pool = *VIEW(uint32_t, gt + 0x74u);
    uint32_t ot = *VIEW(uint32_t, gt + 0x38u);
    uint32_t seg_mats = *VIEW(uint32_t, gt + 0x17D84u);
    uint32_t vert_pool = *VIEW(uint32_t, gt + 0x70u);

    if (!obj) return;
    uint32_t model = *VIEW(uint32_t, *VIEW(uint32_t, obj + 0x10u) + (model_idx << 2));
    int32_t num_faces = *VIEW(int16_t, model + 0x04u);
    if (*VIEW(uint32_t, prim_pool + 4u) + (uint32_t)(num_faces * 52) >= *VIEW(uint32_t, prim_pool + 8u)) {
        return;
    }
    int32_t num_segs = *VIEW(int16_t, model + 0x06u);
    if (seg_mats + ((uint32_t)num_segs << 5) + 32u > *VIEW(uint32_t, gt + 0x17D88u)) {
        return;
    }
    if (*VIEW(int16_t, model + 0x2Eu) == 0) {
        return;
    }

    uint32_t verts = *VIEW(uint32_t, model + 0x08u);

    *EDIT(int16_t, GTE_LIGHT_MAT_ADDR + 0x00u) = 2364;
    *EDIT(int16_t, GTE_LIGHT_MAT_ADDR + 0x02u) = -4364;
    *EDIT(int16_t, GTE_LIGHT_MAT_ADDR + 0x04u) = 2364;
    *EDIT(int16_t, GTE_LIGHT_MAT_ADDR + 0x06u) = 0;
    *EDIT(int16_t, GTE_LIGHT_MAT_ADDR + 0x08u) = 0;
    *EDIT(int16_t, GTE_LIGHT_MAT_ADDR + 0x0Au) = 0;
    *EDIT(int16_t, GTE_LIGHT_MAT_ADDR + 0x0Cu) = 0;
    *EDIT(int16_t, GTE_LIGHT_MAT_ADDR + 0x0Eu) = 0;
    *EDIT(int16_t, GTE_LIGHT_MAT_ADDR + 0x10u) = 0;
    load_hud_color_matrix();

    *EDIT(int32_t, GTE_AMBIENT_R_ADDR) = 0;
    *EDIT(int32_t, GTE_AMBIENT_G_ADDR) = 0;
    *EDIT(int32_t, GTE_AMBIENT_B_ADDR) = 0;
    *EDIT(float, KAMUI_AMBIENT_RF_ADDR) = 0.0f;
    *EDIT(float, KAMUI_AMBIENT_GF_ADDR) = 0.0f;
    *EDIT(float, KAMUI_AMBIENT_BF_ADDR) = 0.0f;

    if ((uint32_t)(int32_t)*VIEW(int16_t, model + 0x00u) <= 56u) {
        vert_pool = GTE_MODEL_SCRATCH_ADDR;
    }

    uint32_t mat_addr = IN_FRAME(0x40u);    /* s_1F4 */
    uint32_t inst_addr = IN_FRAME(0x60u);   /* s_1D4 */

    c->r[4] = inst_addr;
    c->r[5] = obj;
    CALL(0x8C088140u);

    if (*VIEW(uint32_t, obj + 0x14u) != 0u) {
        c->r[4] = inst_addr;
        CALL(0x8C06DE00u);
        if (c->r[0] == 0u) return;
    }

    *EDIT(uint32_t, inst_addr + 0xA8u) = model;
    *EDIT(int16_t,  inst_addr + 0xA2u) = (int16_t)model_idx;
    *EDIT(int16_t,  inst_addr + 0x58u) = x;
    *EDIT(int16_t,  inst_addr + 0x5Au) = y;
    *EDIT(int16_t,  inst_addr + 0x5Cu) = 1;
    *EDIT(int16_t,  inst_addr + 0x60u) = 1024;
    *EDIT(int16_t,  inst_addr + 0x62u) = 0;
    *EDIT(int16_t,  inst_addr + 0x64u) = 0;

    uint32_t anim_idx = *VIEW(uint32_t, a0_addr);
    *EDIT(int16_t,  inst_addr + 0x6Eu) = (int16_t)anim_idx;
    anim_idx += 1u;
    *EDIT(uint32_t, a0_addr) = anim_idx;
    *EDIT(int16_t,  inst_addr + 0x86u) = (int16_t)anim_idx;

    uint32_t frame_idx = *VIEW(uint32_t, a4_addr);
    *EDIT(int16_t,  inst_addr + 0x5Eu) = (int16_t)frame_idx;
    frame_idx += 1u;
    *EDIT(uint32_t, a4_addr) = frame_idx;
    *EDIT(int16_t,  inst_addr + 0x76u) = (int16_t)frame_idx;

    *EDIT(int16_t,  inst_addr + 0x68u) = 0x1000;
    *EDIT(int16_t,  inst_addr + 0x6Au) = 0;
    *EDIT(int16_t,  inst_addr + 0x6Cu) = 0x1000;
    *EDIT(uint32_t, inst_addr + 0xA4u) = 0u;

    c->r[4] = inst_addr;
    c->r[5] = obj;
    c->r[6] = seg_mats;
    c->r[7] = model;
    CALL(0x8C094060u);

    c->r[4] = inst_addr;
    CALL(0x8C06DF60u);

    /* Aspect-scaled identity camera matrix: (4096 * 648) / 320 = 8294, (4096 * 484) / 240 = 8260 */
    *EDIT(int16_t, mat_addr + 0x00u) = 8294;
    *EDIT(int16_t, mat_addr + 0x02u) = 0;
    *EDIT(int16_t, mat_addr + 0x04u) = 0;
    *EDIT(int16_t, mat_addr + 0x06u) = 0;
    *EDIT(int16_t, mat_addr + 0x08u) = 8260;
    *EDIT(int16_t, mat_addr + 0x0Au) = 0;
    *EDIT(int16_t, mat_addr + 0x0Cu) = 0;
    *EDIT(int16_t, mat_addr + 0x0Eu) = 0;
    *EDIT(int16_t, mat_addr + 0x10u) = 0x1000;
    *EDIT(int32_t, mat_addr + 0x14u) = 0;
    *EDIT(int32_t, mat_addr + 0x18u) = 0;
    *EDIT(int32_t, mat_addr + 0x1Cu) = 0;

    *EDIT(int32_t, GTE_PROJ_H_ADDR) = 1;
    *EDIT(float, KAMUI_PROJ_H_F_ADDR) = 1.0f;
    *EDIT(int32_t, GTE_PROJ_HALF_H_ADDR) = 0;
    *EDIT(float, KAMUI_HALF_H_F_ADDR) = 0.0f;

    ON_STACK(12) {
        *EDIT(uint32_t, c->r[15] + 0u) = seg_mats + 32u;
        *EDIT(uint32_t, c->r[15] + 4u) = 0u;
        *EDIT(uint32_t, c->r[15] + 8u) = 0u;
        c->r[4] = verts;
        c->r[5] = vert_pool;
        c->r[6] = model;
        c->r[7] = mat_addr;
        CALL(0x8C094EC0u);
    }

    CALL(0x8C095640u);

    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    uint32_t draw_fn = *VIEW(uint32_t, gt + 0x17E90u);
    c->r[4] = model;
    c->r[5] = vert_pool;
    c->r[6] = prim_pool;
    c->r[7] = ot;
    CALL(draw_fn);
    *EDIT(uint32_t, prim_pool + 4u) = c->r[0];

    CALL(0x8C08D940u);

    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    int32_t proj_h = *VIEW(int32_t, *VIEW(uint32_t, gt + 0x64u) + 0x78u);
    int32_t half_h = b3_div2_trunc(proj_h);
    *EDIT(int32_t, GTE_PROJ_H_ADDR) = proj_h;
    *EDIT(float, KAMUI_PROJ_H_F_ADDR) = (float)proj_h;
    *EDIT(int32_t, GTE_PROJ_HALF_H_ADDR) = half_h;
    *EDIT(float, KAMUI_HALF_H_F_ADDR) = (float)half_h;
}
PORT(8c086920) {
    uint32_t sp = c->r[15];
    b3_graphics_draw_animated_model_2d(c, (int16_t)c->r[4], (int16_t)c->r[5],
                                       c->r[6], c->r[7], sp + 0u, sp + 4u);
}
