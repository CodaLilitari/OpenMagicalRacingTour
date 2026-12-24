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
