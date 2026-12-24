/* OpenMagicalRacingTour's port: game loop static allocations, level loading, wipes,
 * OT primitive generation, and frame/mode dispatch (0x8C082760-0x8C084E80).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "b3_internal.h"

/* Static allocation & pool pointers */
#define MRT_INST_POOL_PTR_ADDR      0x8C1CED24u
#define MRT_LEAF_LIST_PTR_ADDR      0x8C1CED28u
#define MRT_LIGHT_INFO_PTR_ADDR     0x8C1CED2Cu
#define MRT_INST_LIST_PTR_ADDR      0x8C1CED30u
#define MRT_PRIM_POOL0_PTR_ADDR     0x8C1CED34u
#define MRT_PRIM_POOL1_PTR_ADDR     0x8C1CED38u
#define MRT_VERT_POOL_PTR_ADDR      0x8C1CED44u
#define MRT_FX_TRACKER0_PTR_ADDR    0x8C1CED48u
#define MRT_FX_TRACKER1_PTR_ADDR    0x8C1CED4Cu
#define MRT_MODEL_VERTS_PTR_ADDR    0x8C1CFBF4u

/* Level-specific mode & player flags */
#define MRT_IS_JUNGLE_ADDR          0x8C13BD58u
#define MRT_IS_BLIZZARD_ADDR        0x8C1CE0ECu
#define MRT_IS_WINN_ADDR            0x8C1912A4u
#define MRT_LEVEL_TAG_ADDR          0x8C1D06F4u
#define MRT_NUM_VS_PLAYERS_ADDR     0x8C1CF2B8u
#define MRT_GAME_MODE_TYPE_ADDR     0x8C13CE78u
#define MRT_WIPE_OBJ_PTR_ADDR       0x8C13D378u

/* GTE / Kamui ambient light registers */
#define GTE_BACK_R_ADDR             0x8C1A8934u
#define GTE_BACK_G_ADDR             0x8C1A8CF4u
#define GTE_BACK_B_ADDR             0x8C1A8944u
#define KAMUI_BACK_RF_ADDR          0x8C0100DCu
#define KAMUI_BACK_GF_ADDR          0x8C0100E0u
#define KAMUI_BACK_BF_ADDR          0x8C0100E4u
#define GTE_FOG_NEAR_ADDR           0x8C1A897Cu
#define GTE_FOG_FAR_ADDR            0x8C1A8CA0u

/* Read-only string literals in 1ST_READ.BIN */
#define STR_MAIN01_ADDR             0x8C117E44u
#define STR_MAIN_ADDR               0x8C117E4Cu
#define STR_JUNG_ADDR               0x8C117E6Cu
#define STR_BLIZ_ADDR               0x8C117E74u
#define STR_WINN_ADDR               0x8C117E7Cu
#define STR_DIR_SMALL_ADDR          0x8C117E84u
#define STR_DIR_ROOT_ADDR           0x8C117E8Cu
#define STR_LEVEL_OUTDATED_ADDR     0x8C117E90u

/* 0x8C082760: GAMELOOP_AllocStaticMemory(gameTracker, level) */
static void gameloop_alloc_static_memory(kr_ctx *c, uint32_t gt, uint32_t level) {
    ENTER(0x8c082760u);
    FRAME(36);

    c->r[4] = 1036u;
    CALL(0x8C090AA0u);
    *EDIT(uint32_t, MRT_INST_LIST_PTR_ADDR) = c->r[0];

    c->r[4] = 0x157C8u;
    CALL(0x8C090AA0u);
    *EDIT(uint32_t, MRT_INST_POOL_PTR_ADDR) = c->r[0];

    c->r[4] = 988u;
    CALL(0x8C090AA0u);
    *EDIT(uint32_t, MRT_LIGHT_INFO_PTR_ADDR) = c->r[0];

    c->r[4] = 16u;
    CALL(0x8C090AA0u);
    *EDIT(uint32_t, MRT_VERT_POOL_PTR_ADDR) = c->r[0];

    c->r[4] = 0x15020u;
    CALL(0x8C090AA0u);
    *EDIT(uint32_t, MRT_FX_TRACKER1_PTR_ADDR) = c->r[0];
    *EDIT(uint32_t, MRT_FX_TRACKER0_PTR_ADDR) = c->r[0];

    c->r[4] = 0x1004u;
    CALL(0x8C090AA0u);
    *EDIT(uint32_t, MRT_LEAF_LIST_PTR_ADDR) = c->r[0];

    c->r[4] = 2048u;
    CALL(0x8C090AA0u);
    uint32_t buf0 = c->r[0];

    c->r[4] = 2048u;
    CALL(0x8C090AA0u);
    uint32_t buf1 = c->r[0];

    c->r[4] = buf0;
    c->r[5] = 2048u;
    c->r[6] = buf1;
    c->r[7] = 2048u;
    CALL(0x8C06E860u);

    CALL(0x8C089640u);
    b3_graphics_setup_split_screen(c, (int32_t)c->r[0]);

    uint32_t ot_len = *VIEW(uint32_t, level + 0x100u);
    int32_t z_shift = *VIEW(int32_t, level + 0x104u);
    *EDIT(uint32_t, gt + 0x28u) = ot_len;
    *EDIT(int32_t,  gt + 0x2Cu) = z_shift;

    uint32_t players = *VIEW(uint32_t, MRT_GFX_PLAYERS_ADDR);
    c->r[4] = (players * (ot_len * 2u + 256u)) << 3;
    CALL(0x8C090AA0u);
    *EDIT(uint32_t, gt + 0x3Cu) = c->r[0];
    *EDIT(uint32_t, gt + 0x38u) = c->r[0] + 1024u;

    int32_t fog_pad = b3_shad32(1568, -*VIEW(int32_t, level + 0x104u));
    c->r[4] = (uint32_t)(((int32_t)*VIEW(uint32_t, gt + 0x28u) + fog_pad) * 2);
    CALL(0x8C090AA0u);
    *EDIT(uint32_t, level + 0x54u) = c->r[0];

    c->r[4] = *VIEW(uint32_t, level + 0x10Cu) * 12u;
    CALL(0x8C090AA0u);
    *EDIT(uint32_t, MRT_MODEL_VERTS_PTR_ADDR) = c->r[0];

    c->r[4] = *VIEW(uint32_t, level + 0x10Cu) << 4;
    CALL(0x8C090AA0u);
    *EDIT(uint32_t, MRT_VERT_POOL_PTR_ADDR) = c->r[0];

    c->r[4] = 0x3A66Cu;
    CALL(0x8C090AA0u);
    uint32_t pool0 = c->r[0];
    *EDIT(uint32_t, MRT_PRIM_POOL0_PTR_ADDR) = pool0;

    c->r[4] = 0x3A66Cu;
    CALL(0x8C090AA0u);
    uint32_t pool1 = c->r[0];
    *EDIT(uint32_t, MRT_PRIM_POOL1_PTR_ADDR) = pool1;

    *EDIT(uint32_t, gt + 0x78u) = 0xE998u;
    *EDIT(uint32_t, pool0 + 8u) = pool0 + 0x3A518u;
    *EDIT(uint32_t, pool0 + 4u) = pool0 + 12u;
    *EDIT(uint32_t, pool1 + 8u) = pool1 + (*VIEW(uint32_t, gt + 0x78u) << 2) - 328u;
    *EDIT(uint32_t, pool1 + 4u) = pool1 + 12u;
}
PORT(8c082760) {
    gameloop_alloc_static_memory(c, c->r[4], c->r[5]);
}

/* 0x8C082900: GAMELOOP_IsRaceTrackArea(area_name) -> 1 if area enum < main01 */
static uint32_t gameloop_is_race_track_area(kr_ctx *c, uint32_t area_name) {
    ENTER(0x8c082900u);
    FRAME(16);

    c->r[4] = area_name;
    CALL(0x8C098480u);
    int32_t area_id = (int32_t)c->r[0];

    c->r[4] = STR_MAIN01_ADDR;
    CALL(0x8C098480u);
    int32_t main_id = (int32_t)c->r[0];

    if (area_id == 0xFFFF) return 0u;
    return (main_id > area_id) ? 1u : 0u;
}
PORT(8c082900) {
    c->r[0] = gameloop_is_race_track_area(c, c->r[4]);
}

/* 0x8C082960: GAMELOOP_LevelLoadAndInit(base_area_name, vram_name, gameTracker) */
static void gameloop_level_load_and_init(kr_ctx *c, uint32_t base_name, uint32_t vram_name, uint32_t gt) {
    ENTER(0x8c082960u);
    FRAME(36);

    c->r[4] = base_name; c->r[5] = STR_JUNG_ADDR; c->r[6] = 4u;
    CALL(0x8C0E4AC0u);  /* strncmp */
    *EDIT(uint32_t, MRT_IS_JUNGLE_ADDR) = (c->r[0] == 0u) ? 1u : 0u;

    CALL(0x8C05F180u);

    c->r[4] = base_name; c->r[5] = STR_BLIZ_ADDR; c->r[6] = 4u;
    CALL(0x8C0E4AC0u);
    *EDIT(uint32_t, MRT_IS_BLIZZARD_ADDR) = (c->r[0] == 0u) ? 1u : 0u;

    c->r[4] = base_name; c->r[5] = STR_WINN_ADDR; c->r[6] = 4u;
    CALL(0x8C0E4AC0u);
    *EDIT(uint32_t, MRT_IS_WINN_ADDR) = (c->r[0] == 0u) ? 1u : 0u;

    *EDIT(int32_t, MRT_LEVEL_TAG_ADDR) = -1;

    c->r[4] = base_name; c->r[5] = STR_MAIN_ADDR; c->r[6] = 4u;
    CALL(0x8C0E4AC0u);
    if (c->r[0] == 0u) {
        *EDIT(int32_t, MRT_NUM_VS_PLAYERS_ADDR) = 1;
        *EDIT(int32_t, MRT_GAME_MODE_TYPE_ADDR) = 1;
    }

    CALL(0x8C0974C0u);
    CALL(0x8C097560u);

    if (*VIEW(uint32_t, gt + 0x18110u) != 0u) {
        CALL(0x8C097AE0u);
        CALL(0x8C0978A0u);
    }

    int use_small = 0;
    if (*VIEW(int32_t, MRT_NUM_VS_PLAYERS_ADDR) > 2) {
        uint32_t ggt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        if (gameloop_is_race_track_area(c, ggt + 0x17F94u) != 0u &&
            *VIEW(int32_t, MRT_GAME_MODE_TYPE_ADDR) == 2) {
            use_small = 1;
        }
    }
    if (use_small) {
        c->r[4] = STR_DIR_SMALL_ADDR;
        CALL(0x8C044384u);  /* gdFsChangeDir */
        c->r[4] = vram_name;
        CALL(0x8C09F7C0u);
        c->r[4] = STR_DIR_ROOT_ADDR;
        CALL(0x8C044384u);
    } else {
        c->r[4] = vram_name;
        CALL(0x8C09F7C0u);
    }

    CALL(0x8C085BA0u);

    use_small = 0;
    if (*VIEW(int32_t, MRT_NUM_VS_PLAYERS_ADDR) > 2) {
        uint32_t ggt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        if (gameloop_is_race_track_area(c, ggt + 0x17F94u) != 0u &&
            *VIEW(int32_t, MRT_GAME_MODE_TYPE_ADDR) == 2) {
            use_small = 1;
        }
    }
    uint32_t level;
    if (use_small) {
        c->r[4] = STR_DIR_SMALL_ADDR;
        CALL(0x8C044384u);
        c->r[4] = base_name;
        CALL(0x8C08E8E0u);  /* LOAD_LoadRelocBinary */
        level = c->r[0];
        c->r[4] = STR_DIR_ROOT_ADDR;
        CALL(0x8C044384u);
    } else {
        c->r[4] = base_name;
        CALL(0x8C08E8E0u);
        level = c->r[0];
    }

    c->r[4] = level;
    c->r[5] = gt + 0x17FE4u;
    CALL(0x8C08E8C0u);  /* LOAD_LoadScriptCode */

    *EDIT(uint32_t, gt + 0x60u) = level;
    CALL(0x8C06DDA0u);  /* G2Anim_Install */

    c->r[4] = *VIEW(uint32_t, MRT_GAME_MODE_TYPE_ADDR);
    CALL(0x8C088FC0u);  /* KART_InitTracker */

    gameloop_alloc_static_memory(c, gt, level);

    CALL(0x8C0C1D40u);
    CALL(0x8C0D8D80u);

    c->r[4] = 0u;
    CALL(0x8C06D260u);  /* CAMERA_Get */
    *EDIT(uint32_t, gt + 0x64u) = c->r[0];
    *EDIT(uint32_t, gt + 0x68u) = *VIEW(uint32_t, MRT_INST_LIST_PTR_ADDR);
    *EDIT(uint32_t, gt + 0x74u) = *VIEW(uint32_t, MRT_PRIM_POOL0_PTR_ADDR);
    *EDIT(uint32_t, gt + 0x6Cu) = *VIEW(uint32_t, MRT_INST_POOL_PTR_ADDR);
    *EDIT(uint32_t, gt + 0x70u) = *VIEW(uint32_t, MRT_VERT_POOL_PTR_ADDR);
    *EDIT(uint32_t, gt + 0x7Cu) = *VIEW(uint32_t, MRT_LIGHT_INFO_PTR_ADDR);

    *EDIT(uint32_t, gt + 0x1806Cu) = 0u;
    *EDIT(uint32_t, gt + 0x1810Cu) = 0u;
    *EDIT(uint32_t, gt + 0x17DACu) = 0u;
    *EDIT(uint32_t, gt + 0x17DB0u) = 0u;
    *EDIT(uint32_t, gt + 0x17DCCu) = 0u;
    *EDIT(uint32_t, gt + 0x17DC8u) = 0u;
    *EDIT(uint32_t, gt + 0x17DC4u) = 0u;
    *EDIT(uint32_t, gt + 0x17D8Cu) = 0u;
    *EDIT(uint32_t, gt + 0x180B0u) = 0u;
    *EDIT(uint32_t, gt + 0x18148u) = 0u;
    *EDIT(uint8_t,  gt + 0x180F2u) = 0u;
    *EDIT(uint8_t,  gt + 0x180F1u) = 0u;
    *EDIT(uint8_t,  gt + 0x180F0u) = 0u;
    *EDIT(uint32_t, gt + 0x1814Cu) = 0x2710u;
    *EDIT(uint32_t, gt + 0x18150u) = 4000u;
    *EDIT(uint32_t, gt + 0x180CCu) = 2048u;
    *EDIT(uint32_t, gt + 0x180E4u) = 0x7FFFu;
    *EDIT(uint32_t, gt + 0x180E8u) = 0u;
    *EDIT(uint32_t, gt + 0x180ECu) = 0u;
    *EDIT(uint32_t, gt + 0x18138u) = 0u;

    c->r[4] = gt;
    CALL(0x8C05F5E0u);

    c->r[4] = gt + 0x17E80u;
    CALL(0x8C05FEE0u);

    if (*VIEW(uint32_t, gt + 0x18034u) & 0x2000u) {
        *EDIT(int16_t, gt + 0x18100u) = 2;
    }

    c->r[4] = *VIEW(uint32_t, MRT_FX_TRACKER0_PTR_ADDR);
    CALL(0x8C07E4E0u);  /* FX_Init */

    b3_graphics_init_cameras(c, *VIEW(int32_t, level + 0x104u));

    c->r[4] = *VIEW(uint32_t, MRT_INST_LIST_PTR_ADDR);
    c->r[5] = *VIEW(uint32_t, MRT_INST_POOL_PTR_ADDR);
    CALL(0x8C086E00u);  /* INSTANCE_InitInstanceList */

    if (*VIEW(uint32_t, *VIEW(uint32_t, gt + 0x60u) + 8u) != 2u) {
        ON_STACK(4) {
            *EDIT(uint32_t, c->r[15]) = STR_LEVEL_OUTDATED_ADDR;
            CALL(0x8C07D640u);
            *EDIT(uint32_t, c->r[15]) = STR_LEVEL_OUTDATED_ADDR;
            CALL(0x8C0E48D8u);  /* printf */
        }
    }

    *EDIT(int16_t, gt + 0x180F6u) = 0;

    c->r[4] = level;
    CALL(0x8C098720u);  /* SCRIPT_LevelInit */

    c->r[4] = level;
    CALL(0x8C090F80u);  /* OBTABLE_LevelInit */

    c->r[4] = level;
    CALL(0x8C098780u);  /* SCRIPT_SendLevelBeginMessage */

    uint32_t cur_level = *VIEW(uint32_t, gt + 0x60u);
    c->r[4] = *VIEW(uint32_t, *VIEW(uint32_t, cur_level) + 0x14u);
    c->r[5] = *VIEW(uint32_t, cur_level + 0x7Cu);
    CALL(0x8C088460u);  /* INSTANCE_IntroLevelBegin */

    uint32_t ggt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    *EDIT(uint32_t, ggt + 0x10u) = *VIEW(uint32_t, level + 0x54u);

    c->r[4] = level;
    CALL(0x8C08D880u);  /* LIGHT_SetLevelAmbientLight */

    uint32_t br = *VIEW(uint8_t, level + 0x40u);
    uint32_t bg = *VIEW(uint8_t, level + 0x41u);
    uint32_t bb = *VIEW(uint8_t, level + 0x42u);
    *EDIT(uint32_t, GTE_BACK_R_ADDR) = br;
    *EDIT(uint32_t, GTE_BACK_G_ADDR) = bg;
    *EDIT(uint32_t, GTE_BACK_B_ADDR) = bb;
    *EDIT(float, KAMUI_BACK_RF_ADDR) = (float)br * 0.00390625f;
    *EDIT(float, KAMUI_BACK_GF_ADDR) = (float)bg * 0.00390625f;
    *EDIT(float, KAMUI_BACK_BF_ADDR) = (float)bb * 0.00390625f;

    int32_t neg_shift = -*VIEW(int32_t, level + 0x104u);
    *EDIT(int32_t, GTE_FOG_NEAR_ADDR) = b3_shad32(1365, neg_shift);
    *EDIT(int32_t, GTE_FOG_FAR_ADDR)  = b3_shad32(1024, neg_shift);

    c->r[4] = *VIEW(uint32_t, MRT_LIGHT_INFO_PTR_ADDR);
    CALL(0x8C08DF60u);  /* LIGHT_InitSources */

    *EDIT(uint32_t, gt + 0x180C0u) = 0u;
    CALL(0x8C098900u);  /* SIGNAL_InitSignals */
    CALL(0x8C098980u);  /* SIGNAL_InitLastLogicValues */

    *EDIT(int16_t, gt + 0x180FCu) = 0;
    *EDIT(int16_t, gt + 0x180F4u) = 60;
    *EDIT(int16_t, gt + 0x180F8u) = 60;

    ggt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    if ((uint16_t)(*VIEW(int16_t, ggt + 0x18100u) - 14) <= 1u) {
        *EDIT(int16_t, gt + 0x180FCu) = 10;
        *EDIT(int16_t, gt + 0x180F4u) = 15;
        *EDIT(int16_t, gt + 0x180F8u) = 15;
    }

    uint32_t init_sig = *VIEW(uint32_t, level + 0x74u);
    if (init_sig) {
        c->r[4] = 0u;
        c->r[5] = init_sig + 4u;
        CALL(0x8C09C6A0u);  /* SIGNAL_HandleSignal */
    }

    cur_level = *VIEW(uint32_t, gt + 0x60u);
    if (*VIEW(uint32_t, cur_level + 0x70u) & 8u) {
        c->r[4] = *VIEW(uint32_t, cur_level + 0xD8u);
        CALL(0x8C090C40u);  /* OBTABLE_FindObject */
        c->r[5] = c->r[0];
        c->r[4] = 0u;
        CALL(0x8C087E00u);  /* INSTANCE_BirthObject */
        if (c->r[0] == 0u) {
            CALL(0x8C085B40u);  /* GAMEPAD_Clear */
        }
    }

    ggt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    if ((uint16_t)(*VIEW(int16_t, ggt + 0x18100u) - 13) > 3u) {
        kr_setf(c, 4, 1.4f);
        CALL(0x8C0D6A00u);
        c->r[4] = 5u;
        CALL(0x8C0D41A0u);
    }

    CALL(0x8C0D8E00u);
    CALL(0x8C08E6E0u);

    ggt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    c->r[4] = *VIEW(uint32_t, ggt + 0x60u);
    CALL(0x8C08E700u);
}
PORT(8c082960) {
    gameloop_level_load_and_init(c, c->r[4], c->r[5], c->r[6]);
}

/* Helper for solid screen-wipe quad via 0x8C079640 */
static void draw_wipe_quad(kr_ctx *c, uint32_t gt, uint32_t ot,
                           int16_t x0, int16_t y0, int16_t x1, int16_t y1,
                           int16_t x2, int16_t y2, int16_t x3, int16_t y3) {
    ON_STACK(28) {
        *EDIT(int32_t,  c->r[15] + 0x00u) = (int32_t)y1;
        *EDIT(int32_t,  c->r[15] + 0x04u) = (int32_t)x2;
        *EDIT(int32_t,  c->r[15] + 0x08u) = (int32_t)y2;
        *EDIT(int32_t,  c->r[15] + 0x0Cu) = (int32_t)x3;
        *EDIT(int32_t,  c->r[15] + 0x10u) = (int32_t)y3;
        *EDIT(uint32_t, c->r[15] + 0x14u) = *VIEW(uint32_t, gt + 0x74u);
        *EDIT(uint32_t, c->r[15] + 0x18u) = ot;
        c->r[4] = gt + 0x180F0u;
        c->r[5] = (uint32_t)(int32_t)x0;
        c->r[6] = (uint32_t)(int32_t)y0;
        c->r[7] = (uint32_t)(int32_t)x1;
        CALL(0x8C079640u);
    }
}

/* Helper for semi-transparent full-screen fade quad via 0x8C079700 */
static void draw_fade_quad(kr_ctx *c, uint32_t gt, uint32_t ot, int16_t shade, int32_t abr) {
    ON_STACK(40) {
        *EDIT(int32_t,  c->r[15] + 0x00u) = 0;
        *EDIT(int32_t,  c->r[15] + 0x04u) = 480;
        *EDIT(int32_t,  c->r[15] + 0x08u) = 640;
        *EDIT(int32_t,  c->r[15] + 0x0Cu) = 480;
        *EDIT(int32_t,  c->r[15] + 0x10u) = (int32_t)shade;
        *EDIT(int32_t,  c->r[15] + 0x14u) = (int32_t)shade;
        *EDIT(int32_t,  c->r[15] + 0x18u) = (int32_t)shade;
        *EDIT(int32_t,  c->r[15] + 0x1Cu) = abr;
        *EDIT(uint32_t, c->r[15] + 0x20u) = *VIEW(uint32_t, gt + 0x74u);
        *EDIT(uint32_t, c->r[15] + 0x24u) = ot;
        c->r[4] = 0u;
        c->r[5] = 0u;
        c->r[6] = 640u;
        c->r[7] = 0u;
        CALL(0x8C079700u);
    }
}

/* 0x8C082F20: GAMELOOP_ProcessWipes(gameTracker, ot) */
static void gameloop_process_wipes(kr_ctx *c, uint32_t gt, uint32_t ot) {
    ENTER(0x8c082f20u);
    FRAME(68);

    uint32_t cam = *VIEW(uint32_t, gt + 0x64u);
    int16_t tint0 = *VIEW(int16_t, cam + 0xD4u);
    int16_t tint1 = *VIEW(int16_t, cam + 0xD6u);
    int16_t tint2 = *VIEW(int16_t, cam + 0xD8u);
    int16_t tint3 = *VIEW(int16_t, cam + 0xDAu);

    for (uint32_t slot = 0u; slot <= 1u; slot++) {
        uint32_t off = slot * 2u;
        int16_t wtime = *VIEW(int16_t, gt + 0x180F4u + off);
        int16_t wtype = *VIEW(int16_t, gt + 0x180FCu + off);

        if (wtime > 0) {
            int32_t wtot = *VIEW(int16_t, gt + 0x180F8u + off);
            switch ((uint32_t)(int32_t)wtype) {
            case 0: {
                uint32_t wobj = *VIEW(uint32_t, MRT_WIPE_OBJ_PTR_ADDR);
                if (!wobj) {
                    int16_t prog = (int16_t)b3_sdivsi3(c, (wtot - wtime) * 200, wtot);
                    c->r[4] = (uint32_t)(int32_t)prog;
                    c->r[5] = *VIEW(uint32_t, gt + 0x74u);
                    c->r[6] = ot;
                    CALL(0x8C079980u);
                } else {
                    ON_STACK(8) {
                        *EDIT(uint32_t, c->r[15] + 0u) = 0u;
                        *EDIT(uint32_t, c->r[15] + 4u) = (uint32_t)(int32_t)(int16_t)(wtot - wtime);
                        b3_graphics_draw_animated_model_2d(c, 0, 0, wobj, 0u, c->r[15] + 0u, c->r[15] + 4u);
                    }
                }
                break;
            }
            case 1: {
                int16_t x = (int16_t)b3_sdivsi3(c, (wtot - wtime) * 640, wtot);
                draw_wipe_quad(c, gt, ot, x, 0, 640, 0, x, 480, 640, 480);
                break;
            }
            case 2: {
                int16_t x = (int16_t)b3_sdivsi3(c, wtime * 640, wtot);
                draw_wipe_quad(c, gt, ot, 0, 0, x, 0, 0, 480, x, 480);
                break;
            }
            case 3: {
                int16_t y = (int16_t)b3_sdivsi3(c, (wtot - wtime) * 480, wtot);
                draw_wipe_quad(c, gt, ot, 0, y, 640, y, 0, 480, 640, 480);
                break;
            }
            case 4: {
                int16_t y = (int16_t)b3_sdivsi3(c, wtime * 480, wtot);
                draw_wipe_quad(c, gt, ot, 0, 0, 640, 0, 0, y, 640, y);
                break;
            }
            case 10: {
                int16_t shade = (int16_t)b3_sdivsi3(c, wtime * 255, wtot);
                draw_fade_quad(c, gt, ot, shade, 2);
                break;
            }
            case 11: {
                int16_t bar = (int16_t)b3_sdivsi3(c, wtime * 60, wtot);
                draw_wipe_quad(c, gt, ot, 0, 0, 640, 0, 0, bar, 640, bar);
                int16_t bot = (int16_t)(480 - bar);
                draw_wipe_quad(c, gt, ot, 0, bot, 640, bot, 0, 480, 640, 480);
                break;
            }
            default:
                break;
            }
            if (*VIEW(int16_t, gt + 0x18104u) != 6) {
                int16_t nt = (int16_t)(*VIEW(int16_t, gt + 0x180F4u + off) - *VIEW(int16_t, gt + 0x17DD4u));
                if (nt < -1) nt = -1;
                *EDIT(int16_t, gt + 0x180F4u + off) = nt;
            }
        } else if (wtime < -1) {
            int32_t wtot = *VIEW(int16_t, gt + 0x180F8u + off);
            switch ((uint32_t)(int32_t)wtype) {
            case 1: {
                int16_t x = (int16_t)b3_sdivsi3(c, (wtime + wtot) * 640, wtot);
                draw_wipe_quad(c, gt, ot, 0, 0, x, 0, 0, 480, x, 480);
                break;
            }
            case 2: {
                int16_t x = (int16_t)b3_sdivsi3(c, (-wtime) * 640, wtot);
                draw_wipe_quad(c, gt, ot, x, 0, 640, 0, x, 480, 640, 480);
                break;
            }
            case 3: {
                int16_t y = (int16_t)b3_sdivsi3(c, (wtime + wtot) * 480, wtot);
                draw_wipe_quad(c, gt, ot, 0, 0, 640, 0, 0, y, 640, y);
                break;
            }
            case 4: {
                int16_t y = (int16_t)b3_sdivsi3(c, (-wtime) * 480, wtot);
                draw_wipe_quad(c, gt, ot, 0, y, 640, y, 0, 480, 640, 480);
                break;
            }
            case 10: {
                int16_t shade = (int16_t)b3_sdivsi3(c, (wtime + wtot) * 255, wtot);
                draw_fade_quad(c, gt, ot, shade, 2);
                break;
            }
            case 11: {
                int16_t bar = (int16_t)b3_sdivsi3(c, (wtime + wtot) * 60, wtot);
                draw_wipe_quad(c, gt, ot, 0, 0, 640, 0, 0, bar, 640, bar);
                int16_t bot = (int16_t)(480 - bar);
                draw_wipe_quad(c, gt, ot, 0, bot, 640, bot, 0, 480, 640, 480);
                break;
            }
            default:
                break;
            }
            if (*VIEW(int16_t, gt + 0x18104u) != 6) {
                int16_t nt = (int16_t)(*VIEW(int16_t, gt + 0x180F4u + off) + *VIEW(int16_t, gt + 0x17DD4u));
                if (nt > -1) nt = -1;
                *EDIT(int16_t, gt + 0x180F4u + off) = nt;
            }
        } else if (wtime == -1) {
            if (wtype == 11) {
                draw_wipe_quad(c, gt, ot, 0, 0, 640, 0, 0, 60, 640, 60);
                draw_wipe_quad(c, gt, ot, 0, 420, 640, 420, 0, 480, 640, 480);
            } else {
                draw_wipe_quad(c, gt, ot, 0, 0, 640, 0, 0, 480, 640, 480);
            }
        } else {
            tint0 = 0x1000;
            tint1 = 0x1000;
            tint2 = 0x1000;
        }

        if (slot == 0u) SPEND(973);
    }

    cam = *VIEW(uint32_t, gt + 0x64u);
    *EDIT(int16_t, cam + 0xD4u) = tint0;
    *EDIT(int16_t, cam + 0xD6u) = tint1;
    *EDIT(int16_t, cam + 0xD8u) = tint2;
    *EDIT(int16_t, cam + 0xDAu) = tint3;
}
PORT(8c082f20) {
    gameloop_process_wipes(c, c->r[4], c->r[5]);
}

/* 0x8C083780: GAMELOOP_SetGTFunctionPtrs(gameTracker) */
static void gameloop_set_gt_function_ptrs(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c083780u);
    *EDIT(uint32_t, gt + 0x17E90u) = 0x8C0711E0u;
    *EDIT(uint32_t, gt + 0x17E94u) = 0x8C075CE0u;
    *EDIT(uint32_t, gt + 0x17E98u) = 0x8C0643E0u;
    *EDIT(uint32_t, gt + 0x17E9Cu) = 0x8C06FCC0u;
    *EDIT(uint32_t, gt + 0x17EA0u) = 0x8C070040u;
}
PORT(8c083780) {
    gameloop_set_gt_function_ptrs(c, c->r[4]);
}

/* 0x8C0837C0: GAMELOOP_AnimateTextures(gameTracker) */
static void gameloop_animate_textures(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c0837c0u);
    FRAME(32);

    uint32_t level = *VIEW(uint32_t, gt + 0x60u);
    uint32_t terrain = *VIEW(uint32_t, level);
    *EDIT(uint32_t, gt + 0x1807Cu) = 0u;

    c->r[4] = *VIEW(uint32_t, terrain + 0x48u);
    c->r[5] = *VIEW(uint32_t, gt + 0x17DC4u);
    CALL(0x8C0C6BE0u);

    c->r[4] = *VIEW(uint32_t, level + 0x84u);
    c->r[5] = *VIEW(uint32_t, gt + 0x17DC4u);
    CALL(0x8C0C6BE0u);

    *EDIT(uint32_t, gt + 0x1807Cu) = 0u;
}
PORT(8c0837c0) {
    gameloop_animate_textures(c, c->r[4]);
}

/* 0x8C083840: GAMELOOP_ProcessLighting(gameTracker) */
static void gameloop_process_lighting(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c083840u);
    FRAME(36);

    uint32_t light_info = *VIEW(uint32_t, gt + 0x7Cu);
    uint32_t level = *VIEW(uint32_t, gt + 0x60u);
    uint32_t cam = *VIEW(uint32_t, gt + 0x64u);
    *EDIT(uint32_t, gt + 0x18080u) = 0u;

    CALL(0x8C08E020u);
    *EDIT(uint32_t, light_info + 0x3D8u) = 0u;

    c->r[4] = cam;
    c->r[5] = level;
    c->r[6] = light_info;
    CALL(0x8C08E1A0u);

    c->r[4] = light_info;
    c->r[5] = *VIEW(uint32_t, gt + 0x68u);
    CALL(0x8C08E2C0u);

    CALL(0x8C08E040u);
    *EDIT(uint32_t, gt + 0x18080u) = 0u;
}
PORT(8c083840) {
    gameloop_process_lighting(c, c->r[4]);
}

/* 0x8C0838E0: GAMELOOP_DrawDebugOverlay(gameTracker) */
static void gameloop_draw_debug_overlay(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c0838e0u);
    FRAME(12);

    CALL(0x8C084F40u);
    c->r[4] = gt;
    c->r[5] = *VIEW(uint32_t, gt + 0x38u);
    CALL(0x8C067740u);
    CALL(0x8C07DF40u);
    CALL(0x8C084F60u);
    *EDIT(uint32_t, gt + 0x1809Cu) = *VIEW(uint32_t, gt + 0x18098u);
}
PORT(8c0838e0) {
    gameloop_draw_debug_overlay(c, c->r[4]);
}

/* 0x8C083940: GAMELOOP_DrawSky(gameTracker) */
static void gameloop_draw_sky(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c083940u);
    FRAME(16);

    uint32_t level = *VIEW(uint32_t, gt + 0x60u);
    *EDIT(uint32_t, gt + 0x18084u) = 0u;
    *EDIT(uint32_t, gt + 0x34u) = (uint32_t)(uint16_t)*VIEW(int16_t, level + 0x4Eu);

    if (*VIEW(uint32_t, gt + 0x180C0u) == 0u) {
        uint32_t draw_sky_fn = *VIEW(uint32_t, gt + 0x17E9Cu);
        c->r[4] = level;
        c->r[5] = *VIEW(uint32_t, gt + 0x64u);
        c->r[6] = *VIEW(uint32_t, gt + 0x74u);
        c->r[7] = *VIEW(uint32_t, gt + 0x38u);
        CALL(draw_sky_fn);
    }
    *EDIT(uint32_t, gt + 0x18084u) = 0u;
}
PORT(8c083940) {
    gameloop_draw_sky(c, c->r[4]);
}

/* 0x8C0839A0: GAMELOOP_DrawInstances(gameTracker) */
static void gameloop_draw_instances(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c0839a0u);
    FRAME(40);

    uint32_t ot = *VIEW(uint32_t, gt + 0x38u);
    uint32_t level = *VIEW(uint32_t, gt + 0x60u);
    *EDIT(uint32_t, gt + 0x18088u) = 0u;

    /* Retail hand-written SH-4 transform kernel 0x8C010320 (called via 0x8C0956E0) has
     * a prologue/epilogue bug that saves dr12 to 0x8C0103C8 and dr14 to 0x8C0103C0, then
     * restores dr12 from 0x8C0103C0 and dr14 from 0x8C0103C8 (swapping dr12 <-> dr14 on
     * every call). Original 0x8C0839A0 holds 1/256.0f in callee-saved fr12 across the
     * call; matching that register lifetime keeps check, runs, and rewind bit-identical. */
    uint32_t saved_fr12 = c->fr[12];
    kr_setf(c, 12, 0.00390625f);
    float scale = kr_f(c, 12);

    uint32_t r0 = *VIEW(uint8_t, level + 0x48u);
    uint32_t g0 = *VIEW(uint8_t, level + 0x49u);
    uint32_t b0 = *VIEW(uint8_t, level + 0x4Au);
    *EDIT(uint32_t, GTE_BACK_R_ADDR) = r0;
    *EDIT(uint32_t, GTE_BACK_G_ADDR) = g0;
    *EDIT(uint32_t, GTE_BACK_B_ADDR) = b0;
    *EDIT(float, KAMUI_BACK_RF_ADDR) = (float)r0 * scale;
    *EDIT(float, KAMUI_BACK_GF_ADDR) = (float)g0 * scale;
    *EDIT(float, KAMUI_BACK_BF_ADDR) = (float)b0 * scale;

    c->r[4] = gt;
    c->r[5] = ot;
    CALL(0x8C0956E0u);

    float scale_after = kr_f(c, 12);
    uint32_t r1 = *VIEW(uint8_t, level + 0x40u);
    uint32_t g1 = *VIEW(uint8_t, level + 0x41u);
    uint32_t b1 = *VIEW(uint8_t, level + 0x42u);
    *EDIT(uint32_t, GTE_BACK_R_ADDR) = r1;
    *EDIT(uint32_t, GTE_BACK_G_ADDR) = g1;
    *EDIT(uint32_t, GTE_BACK_B_ADDR) = b1;
    *EDIT(float, KAMUI_BACK_RF_ADDR) = (float)r1 * scale_after;
    *EDIT(float, KAMUI_BACK_GF_ADDR) = (float)g1 * scale_after;
    *EDIT(float, KAMUI_BACK_BF_ADDR) = (float)b1 * scale_after;

    *EDIT(uint32_t, gt + 0x18088u) = 0u;
    c->fr[12] = saved_fr12;
}
PORT(8c0839a0) {
    gameloop_draw_instances(c, c->r[4]);
}

/* 0x8C083AA0: GAMELOOP_DeactivateFar(gameTracker, ref1, ref2) */
static void gameloop_deactivate_far(kr_ctx *c, uint32_t gt, uint32_t ref1, uint32_t ref2) {
    ENTER(0x8c083aa0u);
    FRAME(16);

    *EDIT(uint32_t, gt + 0x1808Cu) = 0u;
    c->r[4] = gt;
    c->r[5] = ref1;
    c->r[6] = ref2;
    CALL(0x8C0873E0u);
    *EDIT(uint32_t, gt + 0x1808Cu) = 0u;
}
PORT(8c083aa0) {
    gameloop_deactivate_far(c, c->r[4], c->r[5], c->r[6]);
}

/* 0x8C083AE0: GAMELOOP_CullTerrain(gameTracker) */
static void gameloop_cull_terrain(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c083ae0u);
    FRAME(32);

    uint32_t terrain = *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x60u));
    uint32_t cam = *VIEW(uint32_t, gt + 0x64u);
    *EDIT(uint32_t, gt + 0x18050u) = 0u;

    c->r[4] = 4u;
    CALL(0x8C06C9C0u);

    uint32_t cull_fn = *VIEW(uint32_t, gt + 0x17EA0u);
    c->r[4] = terrain;
    c->r[5] = cam;
    c->r[6] = *VIEW(uint32_t, MRT_LEAF_LIST_PTR_ADDR);
    CALL(cull_fn);

    c->r[4] = 4u;
    c->r[5] = *VIEW(uint32_t, *VIEW(uint32_t, MRT_LEAF_LIST_PTR_ADDR));
    CALL(0x8C06C980u);

    *EDIT(uint32_t, gt + 0x18050u) = 0u;
}
PORT(8c083ae0) {
    gameloop_cull_terrain(c, c->r[4]);
}

/* 0x8C083B60: GAMELOOP_DrawTerrain(gameTracker) */
static void gameloop_draw_terrain(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c083b60u);
    FRAME(24);

    uint32_t ot = *VIEW(uint32_t, gt + 0x38u);
    uint32_t level = *VIEW(uint32_t, gt + 0x60u);
    uint32_t terrain = *VIEW(uint32_t, level);
    uint32_t cam = *VIEW(uint32_t, gt + 0x64u);

    *EDIT(uint32_t, gt + 0x18048u) = 0u;
    *EDIT(uint32_t, gt + 0x20u) = *VIEW(uint32_t, level + 0xF4u);
    *EDIT(uint32_t, gt + 0x24u) = *VIEW(uint32_t, level + 0xF0u);

    int32_t max_z = b3_shad32(*VIEW(int32_t, cam + 0x74u), -*VIEW(int32_t, gt + 0x2Cu));
    int32_t ot_limit = *VIEW(int32_t, level + 0x100u);
    if (max_z > ot_limit) max_z = ot_limit;
    *EDIT(int32_t, gt + 0x30u) = max_z;

    *EDIT(uint32_t, gt + 0x5Cu) = *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x64u) + 0x78u);

    if ((*VIEW(uint32_t, gt + 0x1810Cu) & 4u) == 0u) {
        uint32_t draw_fn = *VIEW(uint32_t, gt + 0x17E98u);
        uint32_t prim_pool = *VIEW(uint32_t, gt + 0x74u);
        ON_STACK(4) {
            *EDIT(uint32_t, c->r[15]) = ot;
            c->r[4] = *VIEW(uint32_t, MRT_LEAF_LIST_PTR_ADDR);
            c->r[5] = terrain;
            c->r[6] = cam;
            c->r[7] = prim_pool;
            CALL(draw_fn);
        }
        *EDIT(uint32_t, *VIEW(uint32_t, gt + 0x74u) + 4u) = c->r[0];
    }

    *EDIT(uint32_t, gt + 0x18048u) = 0u;
}
PORT(8c083b60) {
    gameloop_draw_terrain(c, c->r[4]);
}

/* 0x8C083C00: GAMELOOP_UpdateTerrainLights(gameTracker) */
static void gameloop_update_terrain_lights(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c083c00u);
    FRAME(16);

    *EDIT(uint32_t, gt + 0x18090u) = 0u;
    c->r[4] = *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x60u));
    c->r[5] = *VIEW(uint32_t, gt + 0x64u);
    c->r[6] = *VIEW(uint32_t, gt + 0x7Cu);
    CALL(0x8C070900u);
    *EDIT(uint32_t, gt + 0x18090u) = 0u;
}
PORT(8c083c00) {
    gameloop_update_terrain_lights(c, c->r[4]);
}

/* 0x8C083C40: GAMELOOP_DrawFX(gameTracker) */
static void gameloop_draw_fx(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c083c40u);
    FRAME(16);

    uint32_t ot = *VIEW(uint32_t, gt + 0x38u);
    *EDIT(uint32_t, gt + 0x18094u) = 0u;
    if ((*VIEW(uint32_t, gt + 0x1810Cu) & 0x10u) == 0u) {
        c->r[4] = *VIEW(uint32_t, MRT_FX_TRACKER0_PTR_ADDR);
        c->r[5] = gt;
        c->r[6] = ot;
        CALL(0x8C07F920u);
    }
    *EDIT(uint32_t, gt + 0x18094u) = 0u;
}
PORT(8c083c40) {
    gameloop_draw_fx(c, c->r[4]);
}

/* 0x8C083CA0: GAMELOOP_PostOTHook(gameTracker) */
static void gameloop_post_ot_hook(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c083ca0u);
    FRAME(8);
    c->r[4] = gt;
    CALL(0x8C09C5E0u);
}
PORT(8c083ca0) {
    gameloop_post_ot_hook(c, c->r[4]);
}

/* 0x8C083CC0: GAMELOOP_GenerateOTPrimitives(gameTracker) */
static void gameloop_generate_ot_primitives(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c083cc0u);
    FRAME(16);

    if (*VIEW(int16_t, gt + 0x18104u) != 6) {
        gameloop_animate_textures(c, gt);
        gameloop_process_lighting(c, gt);

        uint32_t ggt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        if ((*VIEW(uint32_t, ggt + 0x18038u) & 0x80000u) == 0u &&
            (*VIEW(uint32_t, ggt + 0x18034u) & 0x40u) == 0u) {
            gameloop_draw_debug_overlay(c, gt);
        }

        if (*VIEW(int32_t, MRT_GFX_PLAYERS_ADDR) == 1) {
            gameloop_process_wipes(c, gt, *VIEW(uint32_t, gt + 0x38u));
        }

        gameloop_draw_sky(c, gt);
        gameloop_update_terrain_lights(c, gt);
        gameloop_draw_instances(c, gt);

        if (*VIEW(int32_t, MRT_GFX_PLAYERS_ADDR) == 1) {
            gameloop_deactivate_far(c, gt, *VIEW(uint32_t, gt + 0x64u), 0u);
        }

        gameloop_cull_terrain(c, gt);
        gameloop_draw_terrain(c, gt);
        gameloop_draw_fx(c, gt);
    } else {
        gameloop_process_lighting(c, gt);
        if (*VIEW(int32_t, MRT_GFX_PLAYERS_ADDR) == 1) {
            gameloop_process_wipes(c, gt, *VIEW(uint32_t, gt + 0x38u));
        }
        gameloop_draw_sky(c, gt);
        gameloop_draw_instances(c, gt);
        gameloop_cull_terrain(c, gt);
        gameloop_draw_terrain(c, gt);
        gameloop_draw_debug_overlay(c, gt);
        draw_fade_quad(c, gt, *VIEW(uint32_t, gt + 0x38u) - 8u, 0, 0);
    }

    gameloop_post_ot_hook(c, gt);
    *EDIT(uint32_t, gt + 0x1803Cu) = 0u;
}
PORT(8c083cc0) {
    gameloop_generate_ot_primitives(c, c->r[4]);
}

/* 0x8C083E60: GAMELOOP_GenerateOTPrimitives2(gameTracker, is_last_view) */
static void gameloop_generate_ot_primitives2(kr_ctx *c, uint32_t gt, uint32_t is_last_view) {
    ENTER(0x8c083e60u);
    FRAME(16);

    if (*VIEW(int16_t, gt + 0x18104u) != 6) {
        gameloop_process_lighting(c, gt);
        gameloop_draw_sky(c, gt);
        gameloop_update_terrain_lights(c, gt);
        gameloop_draw_instances(c, gt);
        if (is_last_view) {
            gameloop_deactivate_far(c, gt, 0u, 0u);
        }
        gameloop_cull_terrain(c, gt);
        gameloop_draw_terrain(c, gt);
        gameloop_draw_fx(c, gt);
    } else {
        gameloop_process_lighting(c, gt);
        gameloop_draw_sky(c, gt);
        gameloop_update_terrain_lights(c, gt);
        gameloop_draw_instances(c, gt);
        gameloop_cull_terrain(c, gt);
        gameloop_draw_terrain(c, gt);
    }

    *EDIT(uint32_t, gt + 0x1803Cu) = 0u;
}
PORT(8c083e60) {
    gameloop_generate_ot_primitives2(c, c->r[4], c->r[5]);
}

/* 0x8C083F40: GAMELOOP_WaitForOTDrawToFinish() — no-op on Dreamcast */
static void gameloop_wait_for_ot_draw(kr_ctx *c) {
    ENTER(0x8c083f40u);
}
PORT(8c083f40) {
    gameloop_wait_for_ot_draw(c);
}

/* 0x8C083F60: GAMELOOP_WaitForDisplaySwitch() — no-op on Dreamcast */
static void gameloop_wait_for_display_switch(kr_ctx *c) {
    ENTER(0x8c083f60u);
}
PORT(8c083f60) {
    gameloop_wait_for_display_switch(c);
}

/* 0x8C083F80: GAMELOOP_StartOTDraw(gameTracker) */
static void gameloop_start_ot_draw(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c083f80u);
    FRAME(20);

    uint32_t players = *VIEW(uint32_t, MRT_GFX_PLAYERS_ADDR);
    uint32_t ot_len = *VIEW(uint32_t, gt + 0x28u) + 128u;
    uint32_t total = players * ot_len;
    uint32_t page = *VIEW(uint32_t, gt + 0x17DC0u);
    uint32_t ot_end = *VIEW(uint32_t, gt + 0x3Cu) + ((page * total) << 3) + (total << 3) - 8u;

    c->r[4] = ot_end;
    CALL(0x8C06B820u);

    c->r[4] = ot_end;
    CALL(0x8C06B5A0u);

    uint32_t ggt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    if ((*VIEW(uint32_t, ggt + 0x18038u) & 0x80000u) != 0u ||
        (*VIEW(uint32_t, ggt + 0x18034u) & 0x40u) != 0u) {
        gameloop_draw_debug_overlay(c, gt);
    }

    int32_t *disp_page = EDIT(int32_t, gt + 0x17DBCu);
    *disp_page = 1 - *disp_page;

    b3_graphics_draw_otag(c, gt);
}
PORT(8c083f80) {
    gameloop_start_ot_draw(c, c->r[4]);
}

/* ---- frame loop, mode transitions, and level-change helpers (0x8C084040-0x8C084E80) ---- */

#define MRT_PRIM_POOL0_SAVE_ADDR    0x8C1CED3Cu
#define MRT_PRIM_POOL1_SAVE_ADDR    0x8C1CED40u
#define MRT_DEMO_INDEX_ADDR         0x8C13CF20u
#define MRT_DEMO_TABLE_ADDR         0x8C13CE9Cu
#define MRT_AREA_TABLE_ADDR         0x8C13CF2Cu
#define MRT_CDDA_TABLE_ADDR         0x8C13CEA8u
#define MRT_CDDA_TRACK_ADDR         0x8C123820u

#define GTE_PROJ_H_ADDR             0x8C1A9578u
#define GTE_PROJ_HALF_H_ADDR        0x8C1A89C8u
#define KAMUI_PROJ_H_F_ADDR         0x8C0100A0u
#define KAMUI_HALF_H_F_ADDR         0x8C0100C4u

#define STR_FMT_DDC_ADDR            0x8C117F38u     /* "%s.ddc" */
#define STR_FMT_VDC_ADDR            0x8C117F40u     /* "%s.vdc" */
#define STR_FMT_BIN_ADDR            0x8C117F48u     /* "%s.bin" */
#define STR_FMT_STR_ADDR            0x8C117F50u     /* "%s" */

static void gameloop_change_mode(kr_ctx *c, uint32_t gt);
static void gameloop_request_level_change_enum(kr_ctx *c, uint32_t area_enum);
static void gameloop_request_level_change(kr_ctx *c, uint32_t base_name, uint32_t full_name, uint32_t gt);

/* 0x8C084040: GAMELOOP_DisplayFrame(gameTracker) */
static void gameloop_display_frame(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c084040u);
    FRAME(32);

    if (*VIEW(uint32_t, gt + 0x17DD8u) == 0u) return;

    CALL(0x8C0D8EA0u);
    b3_graphics_clear(c, gt);
    b3_graphics_use_view(c, 0u);
    gameloop_set_gt_function_ptrs(c, gt);
    CALL(0x8C0AFB60u);  /* GLUE_Process */

    int32_t players = *VIEW(int32_t, MRT_GFX_PLAYERS_ADDR);
    for (int32_t i = 0; i < players; i++) {
        b3_graphics_use_view(c, (uint32_t)i);

        c->r[4] = (uint32_t)i;
        CALL(0x8C06D260u);  /* CAMERA_Get */
        uint32_t cam = c->r[0];
        *EDIT(uint32_t, gt + 0x64u) = cam;

        int32_t proj_h = *VIEW(int32_t, cam + 0x78u);
        int32_t half_h = b3_div2_trunc(proj_h);
        *EDIT(int32_t, GTE_PROJ_H_ADDR) = proj_h;
        *EDIT(float, KAMUI_PROJ_H_F_ADDR) = (float)proj_h;
        *EDIT(int32_t, GTE_PROJ_HALF_H_ADDR) = half_h;
        *EDIT(float, KAMUI_HALF_H_F_ADDR) = (float)half_h;

        c->r[4] = cam;
        CALL(0x8C06D2A0u);  /* CAMERA_CalculateViewVolumeNormals */

        if (*VIEW(uint32_t, gt + 0x17DD8u) != 0u) {
            if (i == 0) {
                gameloop_generate_ot_primitives(c, gt);
            } else {
                c->r[4] = (uint32_t)i;
                CALL(0x8C0938C0u);  /* PIPE3D_SetUpFacadeMatrices2 */
                uint32_t is_last = (i == (*VIEW(int32_t, MRT_GFX_PLAYERS_ADDR) - 1)) ? 1u : 0u;
                gameloop_generate_ot_primitives2(c, gt, is_last);
            }
        }

        players = *VIEW(int32_t, MRT_GFX_PLAYERS_ADDR);
        if (i + 1 < players) SPEND(70);
    }

    c->r[4] = 0u;
    CALL(0x8C06D260u);  /* CAMERA_Get */
    *EDIT(uint32_t, gt + 0x64u) = c->r[0];

    c->r[4] = gt;
    CALL(0x8C0854A0u);  /* GRAPHICS_FinalizeOTag */

    gameloop_wait_for_ot_draw(c);
    gameloop_wait_for_display_switch(c);
    gameloop_start_ot_draw(c, gt);
}
PORT(8c084040) {
    gameloop_display_frame(c, c->r[4]);
}

/* 0x8C0841C0: GAMELOOP_ClearFrameTimers(gameTracker) */
static void gameloop_clear_frame_timers(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c0841c0u);
    *EDIT(uint32_t, gt + 0x18054u) = 0u;
    *EDIT(uint32_t, gt + 0x1806Cu) = 0u;
    *EDIT(uint32_t, gt + 0x18040u) = 0u;
}
PORT(8c0841c0) {
    gameloop_clear_frame_timers(c, c->r[4]);
}

/* 0x8C0841E0: GAMELOOP_ResetPrimPool(gameTracker) */
static void gameloop_reset_prim_pool(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c0841e0u);
    FRAME(20);

    uint32_t ggt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    uint32_t page = *VIEW(uint32_t, ggt + 0x17DC0u);
    *EDIT(uint32_t, gt + 0x17D84u) = ggt + page * 0xBE80u + 128u;
    *EDIT(uint32_t, gt + 0x17D88u) = ggt + page * 0xBE80u + 0xBEE0u;

    c->r[4] = 1u;
    CALL(0x8C06C9C0u);

    uint32_t pool = *VIEW(uint32_t, MRT_PRIM_POOL0_PTR_ADDR + (*VIEW(uint32_t, gt + 0x17DC0u) << 2));
    *EDIT(uint32_t, gt + 0x74u) = pool;
    *EDIT(uint32_t, pool + 4u) = pool + 12u;
    *EDIT(uint32_t, *VIEW(uint32_t, gt + 0x74u)) = 0u;
}
PORT(8c0841e0) {
    gameloop_reset_prim_pool(c, c->r[4]);
}

/* 0x8C084280: GAMELOOP_ProcessFX(gameTracker) */
static void gameloop_process_fx(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c084280u);
    FRAME(16);

    *EDIT(uint32_t, gt + 0x18070u) = 0u;
    if (*VIEW(int16_t, gt + 0x18104u) != 6) {
        c->r[4] = *VIEW(uint32_t, MRT_FX_TRACKER0_PTR_ADDR);
        CALL(0x8C07F840u);
    }
    *EDIT(uint32_t, gt + 0x18070u) = 0u;
}
PORT(8c084280) {
    gameloop_process_fx(c, c->r[4]);
}

/* 0x8C0842E0: GAMELOOP_ProcessVM(gameTracker) */
static void gameloop_process_vm(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c0842e0u);
    FRAME(20);

    *EDIT(uint32_t, gt + 0x18074u) = 0u;
    c->r[4] = 256u;
    CALL(0x8C09FBC0u);  /* TIMER_AddFixedDelta */
    c->r[4] = *VIEW(uint32_t, gt + 0x60u);
    c->r[5] = *VIEW(uint32_t, gt + 0x64u);
    CALL(0x8C09FC00u);
    *EDIT(uint32_t, gt + 0x18074u) = 0u;
}
PORT(8c0842e0) {
    gameloop_process_vm(c, c->r[4]);
}

/* 0x8C084340: GAMELOOP_ProcessInstances(gameTracker) */
static void gameloop_process_instances(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c084340u);
    FRAME(20);

    *EDIT(uint32_t, gt + 0x18044u) = 0u;
    c->r[4] = *VIEW(uint32_t, gt + 0x68u);
    CALL(0x8C087960u);  /* INSTANCE_ProcessAll */
    c->r[4] = gt;
    CALL(0x8C0873C0u);  /* INSTANCE_CleanupAll */
    *EDIT(uint32_t, gt + 0x18044u) = 0u;
}
PORT(8c084340) {
    gameloop_process_instances(c, c->r[4]);
}

/* 0x8C0843A0: GAMELOOP_CalculateTransforms(gameTracker) */
static void gameloop_calculate_transforms(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c0843a0u);
    FRAME(16);

    *EDIT(uint32_t, gt + 0x18078u) = 0u;
    c->r[4] = gt;
    c->r[5] = *VIEW(uint32_t, MRT_GFX_PLAYERS_ADDR);
    CALL(0x8C093920u);
    *EDIT(uint32_t, gt + 0x18078u) = 0u;
}
PORT(8c0843a0) {
    gameloop_calculate_transforms(c, c->r[4]);
}

/* 0x8C0843E0: GAMELOOP_CalculateCollisions(gameTracker) */
static void gameloop_calculate_collisions(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c0843e0u);
    FRAME(16);

    *EDIT(uint32_t, gt + 0x180A0u) = 0u;
    if ((*VIEW(uint32_t, gt + 0x18034u) & 0x08000010u) == 0u &&
        *VIEW(int16_t, gt + 0x18104u) != 6) {
        CALL(0x8C09C7C0u);
    }
    if (*VIEW(int16_t, gt + 0x18104u) != 6) {
        c->r[4] = *VIEW(uint32_t, gt + 0x68u);
        CALL(0x8C0BE200u);
        c->r[4] = *VIEW(uint32_t, gt + 0x68u);
        c->r[5] = *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x60u));
        CALL(0x8C0BEB80u);
    }
    c->r[4] = gt;
    CALL(0x8C08DDA0u);
    *EDIT(uint32_t, gt + 0x180A0u) = 0u;
}
PORT(8c0843e0) {
    gameloop_calculate_collisions(c, c->r[4]);
}

/* 0x8C084480: GAMELOOP_CleanupInstances(gameTracker) */
static void gameloop_cleanup_instances(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c084480u);
    FRAME(16);

    *EDIT(uint32_t, gt + 0x1805Cu) = 0u;
    c->r[4] = gt;
    CALL(0x8C0873C0u);
    *EDIT(uint32_t, gt + 0x1805Cu) = 0u;
}
PORT(8c084480) {
    gameloop_cleanup_instances(c, c->r[4]);
}

/* 0x8C0844C0: GAMELOOP_ProcessDebug(gameTracker) */
static void gameloop_process_debug(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c0844c0u);
    FRAME(16);

    *EDIT(uint32_t, gt + 0x18098u) = 0u;
    c->r[4] = gt;
    CALL(0x8C0675C0u);  /* DEBUG_Process */
    *EDIT(uint32_t, gt + 0x18098u) = 0u;
}
PORT(8c0844c0) {
    gameloop_process_debug(c, c->r[4]);
}

/* 0x8C084500: GAMELOOP_Process(gameTracker) */
static void gameloop_process(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c084500u);
    FRAME(32);

    *EDIT(uint32_t, gt + 0x17DD4u) = 1u;

    uint32_t ggt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    int demo_active = 0;
    if (*VIEW(uint32_t, ggt + 0x18110u) != 0u) {
        demo_active = (*VIEW(int16_t, ggt + 0x18100u) != 13) ? 1 : 0;
    }

    gameloop_clear_frame_timers(c, gt);
    gameloop_reset_prim_pool(c, gt);

    c->r[4] = gt;
    CALL(0x8C085980u);  /* GRAPHICS_FlipDrawPage */

    gameloop_change_mode(c, gt);

    if (*VIEW(int16_t, gt + 0x18104u) != 6 && *VIEW(int16_t, gt + 0x18106u) == 0) {
        gameloop_process_fx(c, gt);
        gameloop_process_vm(c, gt);
        gameloop_process_instances(c, gt);
    }

    gameloop_calculate_transforms(c, gt);

    if (*VIEW(int16_t, gt + 0x18104u) != 6 && *VIEW(int16_t, gt + 0x18106u) == 0) {
        uint32_t page = *VIEW(uint32_t, gt + 0x17DC0u);
        uint32_t mat_base = gt + (1u - page) * 0xBE80u + 128u;
        uint32_t mat_used = (*VIEW(uint32_t, gt + 0x17D84u) - mat_base) >> 5;
        c->r[4] = 1u;
        c->r[5] = mat_used;
        CALL(0x8C06C980u);

        gameloop_calculate_collisions(c, gt);

        c->r[4] = gt;
        CALL(0x8C0888C0u);  /* INSTANCE_BackupInstances */

        gameloop_cleanup_instances(c, gt);
        b3_graphics_process_cameras(c, gt);
    }

    gameloop_process_debug(c, gt);

    if (*VIEW(int16_t, gt + 0x18106u) == 0) {
        gameloop_display_frame(c, gt);
    } else {
        CALL(0x8C07DF20u);
        int32_t *draw_page = EDIT(int32_t, gt + 0x17DC0u);
        *draw_page = 1 - *draw_page;
    }

    *EDIT(uint32_t, gt + 0x17DC4u) += 1u;
    *EDIT(uint32_t, gt + 0x18034u) &= 0xF7FFFFFFu;
    CALL(0x8C097580u);  /* RUMBLE_Process */

    if (demo_active) {
        ggt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        uint32_t rem = *VIEW(uint32_t, ggt + 0x18110u) - 1u;
        *EDIT(uint32_t, ggt + 0x18110u) = rem;

        if (rem == 0u ||
            *VIEW(uint32_t, ggt + 0x17DE4u) != 0u ||
            *VIEW(uint32_t, ggt + 0x17DF8u) != 0u ||
            *VIEW(uint32_t, ggt + 0x17E0Cu) != 0u ||
            *VIEW(uint32_t, ggt + 0x17E20u) != 0u) {
            ggt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
            if (*VIEW(uint32_t, ggt + 0x18110u) == 0u) {
                *EDIT(uint8_t, ggt + 0x18115u) = 1u;
            }
            *EDIT(uint32_t, ggt + 0x18110u) = 0u;
            gameloop_request_level_change_enum(c, 13u);
        } else {
            c->r[4] = 95u;
            CALL(0x8C07E180u);

            c->r[4] = 67u;
            CALL(0x8C0B4E40u);
            c->r[4] = c->r[0];
            c->r[5] = (*VIEW(int32_t, MRT_GAME_MODE_TYPE_ADDR) == 2) ? 112u : 144u;
            CALL(0x8C07E060u);

            c->r[4] = (*VIEW(uint32_t, gt + 0x17DC4u) & 4u) ? 99u : 100u;
            CALL(0x8C07E180u);

            c->r[4] = 95u;
            CALL(0x8C07E180u);

            c->r[4] = 88u;
            CALL(0x8C0B4E40u);
            c->r[4] = c->r[0];
            c->r[5] = 51u;
            CALL(0x8C07E060u);

            c->r[4] = (*VIEW(uint32_t, gt + 0x17DC4u) & 4u) ? 99u : 100u;
            CALL(0x8C07E180u);
        }
    }
}
PORT(8c084500) {
    gameloop_process(c, c->r[4]);
}

/* 0x8C0847E0: GAMELOOP_ResetGameMode(gameTracker) */
static void gameloop_reset_game_mode(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c0847e0u);
    FRAME(16);

    if (*VIEW(int16_t, gt + 0x18104u) == 4) {
        CALL(0x8C067880u);
    }
    *EDIT(int16_t, gt + 0x18104u) = 0;
}
PORT(8c0847e0) {
    gameloop_reset_game_mode(c, c->r[4]);
}

/* 0x8C084820: GAMELOOP_ChangeMode(gameTracker) */
static void gameloop_change_mode(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c084820u);
    FRAME(24);

    if (((*VIEW(uint32_t, gt + 0x18034u) & 0x40000u) == 0u ||
         (*VIEW(uint32_t, gt + 0x18118u) & 0x810u) != 0u) &&
        (*VIEW(uint32_t, gt + 0x17DE4u) & 0x8000u) != 0u) {
        int16_t mode = *VIEW(int16_t, gt + 0x18104u);
        if (mode == 0) {
            *EDIT(int16_t, gt + 0x18104u) = 4;
        } else if (mode == 7) {
            CALL(0x8C06BC80u);
            *EDIT(int16_t, gt + 0x18104u) = 0;
        } else if (mode != 6 && mode != 10) {
            gameloop_reset_game_mode(c, gt);
        }
    }

    CALL(0x8C06BFC0u);

    uint32_t ggt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    if (*VIEW(uint32_t, ggt + 0x18110u) == 0u) {
        int16_t mode = *VIEW(int16_t, gt + 0x18104u);
        if (mode == 0) {
            uint32_t queued = *VIEW(uint32_t, gt + 0x18138u);
            if (queued != 0u) {
                c->r[4] = gt;
                c->r[5] = *VIEW(uint32_t, gt + 0x1813Cu);
                c->r[6] = queued;
                CALL(0x8C06C160u);
                *EDIT(uint32_t, gt + 0x18138u) = 0u;
            } else {
                int start_pressed = 0;
                if (*VIEW(uint32_t, gt + 0x17DE4u) & 0x4000u) {
                    start_pressed = 1;
                } else {
                    int32_t mtype = *VIEW(int32_t, MRT_GAME_MODE_TYPE_ADDR);
                    if (mtype == 2 && (*VIEW(uint32_t, gt + 0x17DF8u) & 0x4000u)) {
                        start_pressed = 1;
                    } else if (mtype == 2 && *VIEW(int32_t, MRT_NUM_VS_PLAYERS_ADDR) > 2 &&
                               (*VIEW(uint32_t, gt + 0x17E0Cu) & 0x4000u)) {
                        start_pressed = 1;
                    } else if (*VIEW(int32_t, MRT_GAME_MODE_TYPE_ADDR) != 2) {
                        SPEND(35);
                    } else if (*VIEW(int32_t, MRT_NUM_VS_PLAYERS_ADDR) <= 3) {
                        SPEND(40);
                    } else if ((*VIEW(uint32_t, gt + 0x17E20u) & 0x4000u) == 0u) {
                        SPEND(45);
                    } else {
                        start_pressed = 1;
                    }
                }

                if (start_pressed) {
                    uint32_t player = 1u;
                    if (*VIEW(uint32_t, gt + 0x17DF8u) & 0x4000u) {
                        player = 2u;
                    } else if (*VIEW(uint32_t, gt + 0x17E0Cu) & 0x4000u) {
                        player = 3u;
                    } else if (*VIEW(uint32_t, gt + 0x17E20u) & 0x4000u) {
                        player = 4u;
                    }

                    int allow_pause = 1;
                    if ((uint32_t)(int32_t)*VIEW(int16_t, gt + 0x18100u) <= 9u) {
                        CALL(0x8C08CE40u);
                        if (c->r[0] != 0u) allow_pause = 0;
                    }

                    if (allow_pause) {
                        if (*VIEW(uint32_t, gt + 0x17DC4u) > 1u &&
                            (uint16_t)(*VIEW(int16_t, gt + 0x18100u) - 13) > 3u) {
                            c->r[4] = gt;
                            c->r[5] = player;
                            c->r[6] = 0x8C0B81C0u;
                            CALL(0x8C06C160u);
                        } else {
                            *EDIT(uint32_t, gt + 0x18138u) = 0x8C0B81C0u;
                            *EDIT(uint32_t, gt + 0x1813Cu) = player;
                        }
                    }
                }
            }
        } else if (*VIEW(uint32_t, gt + 0x18138u) == 0u) {
            CALL(0x8C0B86E0u);
            uint32_t pause_owner = c->r[0];
            if (*VIEW(uint32_t, gt + 0x17DE4u + pause_owner * 20u) & 0x4000u) {
                c->r[4] = *VIEW(uint32_t, gt + 0x17D94u);
                CALL(0x8C0B92A0u);
                if (c->r[0] == 0u) {
                    *EDIT(uint32_t, gt + 0x1810Cu) |= 512u;
                }
            }
        }
    }

    if (*VIEW(uint32_t, gt + 0x1810Cu) & 512u) {
        c->r[4] = gt;
        CALL(0x8C06C2A0u);
        *EDIT(uint32_t, gt + 0x1810Cu) &= ~512u;
    }
}
PORT(8c084820) {
    gameloop_change_mode(c, c->r[4]);
}

/* 0x8C084AC0: GAMELOOP_SetAreaName(unused_r4, area_name, gameTracker) -> area_enum */
static int32_t gameloop_set_area_name(kr_ctx *c, uint32_t name, uint32_t gt) {
    ENTER(0x8c084ac0u);
    FRAME(32);

    c->r[4] = gt + 0x17F94u;
    c->r[5] = name;
    CALL(0x8C0E4A9Cu);  /* strcpy */

    ON_STACK(8) {
        *EDIT(uint32_t, c->r[15] + 4u) = name;
        *EDIT(uint32_t, c->r[15] + 0u) = STR_FMT_DDC_ADDR;
        c->r[4] = gt + 0x17EA4u;
        CALL(0x8C0E49D0u);  /* sprintf */

        *EDIT(uint32_t, c->r[15] + 4u) = name;
        *EDIT(uint32_t, c->r[15] + 0u) = STR_FMT_VDC_ADDR;
        c->r[4] = gt + 0x17EF4u;
        CALL(0x8C0E49D0u);

        *EDIT(uint32_t, c->r[15] + 4u) = name;
        *EDIT(uint32_t, c->r[15] + 0u) = STR_FMT_BIN_ADDR;
        c->r[4] = gt + 0x17FE4u;
        CALL(0x8C0E49D0u);

        *EDIT(uint32_t, c->r[15] + 4u) = name;
        *EDIT(uint32_t, c->r[15] + 0u) = STR_FMT_STR_ADDR;
        c->r[4] = gt + 0x17F44u;
        CALL(0x8C0E49D0u);
    }

    uint32_t entry = MRT_CDDA_TABLE_ADDR;
    if (*VIEW(uint32_t, entry) != 0u) {
        for (;;) {
            uint32_t prefix = *VIEW(uint32_t, entry);
            c->r[4] = prefix;
            CALL(0x8C0E4AB0u);  /* strlen */
            c->r[6] = c->r[0];
            c->r[4] = prefix;
            c->r[5] = name;
            CALL(0x8C0E4AC0u);  /* strncmp */
            if (c->r[0] == 0u) break;
            entry += 8u;
            if (*VIEW(uint32_t, entry) == 0u) break;
            SPEND(15);
        }
    }

    *EDIT(uint32_t, MRT_CDDA_TRACK_ADDR) = *VIEW(uint32_t, entry + 4u);

    c->r[4] = name;
    CALL(0x8C098480u);
    return (int32_t)(int16_t)c->r[0];
}
PORT(8c084ac0) {
    c->r[0] = (uint32_t)gameloop_set_area_name(c, c->r[5], c->r[6]);
}

/* 0x8C084BC0: GAMELOOP_SplitAreaName(dst_base, dst_full, src) */
static void gameloop_split_area_name(kr_ctx *c, uint32_t dst_base, uint32_t dst_full, uint32_t src) {
    ENTER(0x8c084bc0u);

    uint32_t i = 0u;
    if (*VIEW(int8_t, src) != 0) {
        for (;;) {
            *EDIT(int8_t, dst_full + i) = 0;
            *EDIT(int8_t, dst_base + i) = 0;
            int8_t ch = *VIEW(int8_t, src + i);
            if (ch == ' ' || ch == '\t' || ch == '\n' || ch == '_') break;
            if ((uint8_t)(ch - '0') > 9u) {
                *EDIT(int8_t, dst_base + i) = ch;
                *EDIT(int8_t, dst_full + i) = *VIEW(int8_t, src + i);
            } else {
                *EDIT(int8_t, dst_full + i) = ch;
            }
            i++;
            if (*VIEW(int8_t, src + i) == 0 || i > 12u) break;
            SPEND(38);
        }
    }
    *EDIT(int8_t, dst_base + i) = 0;
    *EDIT(int8_t, dst_full + i) = 0;
}
PORT(8c084bc0) {
    gameloop_split_area_name(c, c->r[4], c->r[5], c->r[6]);
}

/* 0x8C084C60: GAMELOOP_RequestLevelChange_Enum(area_enum) */
static void gameloop_request_level_change_enum(kr_ctx *c, uint32_t area_enum) {
    ENTER(0x8c084c60u);
    FRAME(48); /* 0x30: s_30 = IN_FRAME(0), s_20 = IN_FRAME(16) */

    uint32_t base_buf = IN_FRAME(0x00u);
    uint32_t full_buf = IN_FRAME(0x10u);
    uint32_t area_str = *VIEW(uint32_t, MRT_AREA_TABLE_ADDR + area_enum * 20u);

    gameloop_split_area_name(c, base_buf, full_buf, area_str);
    gameloop_request_level_change(c, base_buf, full_buf, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR));
}
PORT(8c084c60) {
    gameloop_request_level_change_enum(c, c->r[4]);
}

/* 0x8C084CC0: GAMELOOP_StartDemoMode() */
static void gameloop_start_demo_mode(kr_ctx *c) {
    ENTER(0x8c084cc0u);
    FRAME(8);

    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    *EDIT(uint32_t, gt + 0x18110u) = 1680u;

    uint32_t idx = *VIEW(uint32_t, MRT_DEMO_INDEX_ADDR) + 1u;
    if (idx == 3u) idx = 0u;
    *EDIT(uint32_t, MRT_DEMO_INDEX_ADDR) = idx;

    gameloop_request_level_change_enum(c, *VIEW(uint32_t, MRT_DEMO_TABLE_ADDR + (idx << 2)));
}
PORT(8c084cc0) {
    gameloop_start_demo_mode(c);
}

/* 0x8C084D20: GAMELOOP_RequestLevelChange(base_name, full_name, gameTracker) */
static void gameloop_request_level_change(kr_ctx *c, uint32_t base_name, uint32_t full_name, uint32_t gt) {
    ENTER(0x8c084d20u);
    FRAME(48); /* 0x30: s_30 = IN_FRAME(0) */

    if (*VIEW(int16_t, gt + 0x18106u) != 0) return;

    c->r[4] = 0xFFFFFFFFu;
    CALL(0x8C0AFE60u);
    CALL(0x8C0D6D60u);
    CALL(0x8C0974C0u);
    CALL(0x8C097560u);

    uint32_t tmp_buf = IN_FRAME(0x00u);
    c->r[4] = tmp_buf;
    c->r[5] = base_name;
    CALL(0x8C0E4A9Cu);  /* strcpy */

    c->r[4] = tmp_buf;
    CALL(0x8C0E4AB0u);  /* strlen */
    if (*VIEW(int8_t, tmp_buf + c->r[0] - 1u) == '0') {
        c->r[4] = tmp_buf;
        CALL(0x8C0E4AB0u);
        *EDIT(int8_t, tmp_buf + c->r[0] - 1u) = 0;
    }

    *EDIT(int16_t, gt + 0x18102u) = *VIEW(int16_t, gt + 0x18100u);
    int32_t area_id = gameloop_set_area_name(c, full_name, gt);
    *EDIT(int16_t, gt + 0x18100u) = (int16_t)area_id;
    *EDIT(int16_t, gt + 0x18106u) = 1;
}
PORT(8c084d20) {
    gameloop_request_level_change(c, c->r[4], c->r[5], c->r[6]);
}

/* 0x8C084E80: GAMELOOP_RestorePrimPools() */
static void gameloop_restore_prim_pools(kr_ctx *c) {
    ENTER(0x8c084e80u);
    FRAME(16);

    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    if ((*VIEW(uint32_t, gt + 0x1810Cu) & 0x400u) == 0u) return;

    c->r[4] = gt + 0x40u;
    c->r[5] = 2u;
    CALL(0x8C0C6580u);

    uint32_t p0 = *VIEW(uint32_t, MRT_PRIM_POOL0_SAVE_ADDR);
    uint32_t p1 = *VIEW(uint32_t, MRT_PRIM_POOL1_SAVE_ADDR);
    *EDIT(uint32_t, MRT_PRIM_POOL0_PTR_ADDR) = p0;
    *EDIT(uint32_t, MRT_PRIM_POOL1_PTR_ADDR) = p1;
    *EDIT(uint32_t, p1) = 0u;
    *EDIT(uint32_t, p0) = 0u;

    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    uint32_t pool_bytes = *VIEW(uint32_t, gt + 0x78u) << 2;
    *EDIT(uint32_t, p0 + 8u) = p0 + pool_bytes + 12u;
    *EDIT(uint32_t, p0 + 4u) = p0 + 12u;
    *EDIT(uint32_t, p1 + 8u) = p1 + pool_bytes + 12u;
    *EDIT(uint32_t, p1 + 4u) = p1 + 12u;

    *EDIT(uint32_t, gt + 0x74u) = *VIEW(uint32_t, MRT_PRIM_POOL1_PTR_ADDR - (*VIEW(uint32_t, gt + 0x17DC0u) << 2));
    *EDIT(uint32_t, gt + 0x1810Cu) &= ~0x400u;
}
PORT(8c084e80) {
    gameloop_restore_prim_pools(c);
}
