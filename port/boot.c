/* OpenMagicalRacingTour's port: boot, CRI Sofdec movie wrappers, VBLANK callbacks,
 * loading screens, system configuration, and frame update.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "mrt_port.h"

/* Library and external game addresses used by boot/movie routines */
#define FN_SD_DRV_INIT               0x8C022400u
#define FN_SD_LIB_INIT               0x8C022510u
#define FN_SD_MEMBLK_CREATE          0x8C022594u
#define FN_SD_MEMBLK_DESTROY         0x8C02262Cu
#define FN_SD_MEMBLK_SET_PRM         0x8C022750u
#define FN_SD_SET_MASTER_VOL         0x8C0228ECu
#define FN_SD_SET_SLOT_MAX           0x8C022BACu
#define FN_SD_SYS_FINISH             0x8C022C1Cu
#define FN_SD_SYS_SERVER             0x8C022D4Cu
#define FN_SD_VBLANK_HANDLER         0x8C022DACu

#define FN_MW_INIT_SOFDEC            0x8C026A40u
#define FN_MW_FINISH_SOFDEC          0x8C026BA8u
#define FN_MW_PREINIT_SOFDEC         0x8C026C84u
#define FN_MW_SET_DEF_VER            0x8C026CBEu
#define FN_MW_CREATE                 0x8C026FECu
#define FN_MW_EXEC_SVR_HNDL          0x8C028354u
#define FN_MW_EXEC_DRAW_SVR          0x8C0283B0u
#define FN_MW_CALC_WORK_SFD          0x8C028A16u
#define FN_MW_VSYNC_HNDL             0x8C0420E0u
#define FN_MW_ENTRY_ERR_FUNC         0x8C0420E6u

#define FN_GDFS_CHANGE_DIR           0x8C044384u
#define FN_GDFS_FINISH               0x8C044BF2u
#define FN_GDFS_GET_DRV_STAT         0x8C044D34u
#define FN_GDFS_EXEC_SERVER          0x8C044D4Cu
#define FN_PD_EXEC_SERVER            0x8C046BD6u
#define FN_PD_GET_PERIPHERAL         0x8C046D06u
#define FN_PD_GET_PERIPH_INFO        0x8C046D78u
#define FN_SY_BT_EXIT                0x8C047454u
#define FN_SY_CFG_INIT               0x8C047478u
#define FN_SY_CFG_EXIT               0x8C04748Au
#define FN_SY_CFG_GET_LANG           0x8C047548u
#define FN_SY_CFG_GET_BROADCAST      0x8C0475A6u
#define FN_SY_CFG_GET_REGION         0x8C0475D0u
#define FN_SY_CHAIN_ADD              0x8C0489E8u
#define FN_SY_CHAIN_DELETE           0x8C048CF0u
#define FN_SY_MALLOC_FINISH          0x8C049576u
#define FN_SY_MALLOC                 0x8C0495EEu
#define FN_SY_FREE                   0x8C0496A0u

#define FN_MEMSET                    0x8C0E4870u
#define FN_STRCHR                    0x8C0E4A6Cu
#define FN_STRCMP                    0x8C0E4A88u

/* Game globals in this subsystem */
#define MOVIE_SKIP_TABLE_ADDR        0x8C1236D0u  /* { const char *name; uint32_t mode; }[3] */
#define MOVIE_VBLANK_CHAIN_ADDR      0x8C1236E8u
#define MOVIE_LANG_DIRS_ADDR         0x8C1236ECu  /* const char *[5] */
#define MOVIE_FLAG_123700_ADDR       0x8C123700u
#define BOOT_FLAGS_ADDR              0x8C123804u
#define BOOT_STATE_PTR_ADDR          0x8C123808u
#define MUSIC_STARTED_ADDR           0x8C123810u
#define MOVIE_SKIPPED_ADDR           0x8C123814u
#define SOFT_RESET_ACTIVE_ADDR       0x8C123818u
#define CONSOLE_REGION_ADDR          0x8C12381Cu
#define MUSIC_TRACK_ID_ADDR          0x8C123820u
#define LOADING_PVR_NAME_ADDR        0x8C123824u  /* "loadingX.pvr" */
#define LOADING_PVR_CHAR_ADDR        0x8C123831u
#define SOFDEC_PVR_NAME_ADDR         0x8C123834u  /* "sofdec.pvr" */
#define SOFT_RESET_DONE_ADDR         0x8C1238BCu
#define VBLANK_COUNT_ADDR            0x8C1238C0u
#define MOVIE_ERR_1_ADDR             0x8C1238DCu
#define MOVIE_ERR_2_ADDR             0x8C1238E0u
#define DISPLAY_MODE_CFG_ADDR        0x8C1238F0u  /* uint32_t[4]: mode, bpp, ... */
#define LOADING_BANNER_TEX_ADDR      0x8C13BA64u
#define LOADING_BANNER_W_ADDR        0x8C13BA84u
#define LOADING_BANNER_H_ADDR        0x8C13BA86u
#define BOOT_VEC_SCRATCH_F_ADDR      0x8C13BA90u
#define GAME_MODE_ADDR               0x8C13CE78u
#define LEVEL_MUSIC_TABLE_ADDR       0x8C13CF2Cu  /* 20-byte entries */
#define KAMUI_CTX_ADDR               0x8C14B714u
#define KAMUI_VTX_DESC_ADDR          0x8C14B970u
#define MANATEE_BUF_ADDR             0x8C191D64u
#define MANATEE_VBLANK_CHAIN_ADDR    0x8C191D68u
#define MAIN_VBLANK_CHAIN_ADDR       0x8C191D6Cu
#define LAST_VBLANK_ADDR             0x8C191D74u
#define SKIP_STREAK_ADDR             0x8C191D78u

#define STR_VINTRO_SFD               0x8C0F7418u
#define STR_ROOT_DIR                 0x8C0F7468u
#define STR_MANATEE_DRV              0x8C0F746Cu
#define STR_OUT_OF_MEMORY            0x8C0F747Cu
#define STR_DIR_MAIN                 0x8C0F748Cu
#define STR_LEVEL_MAIN01             0x8C0F7494u
#define STR_UNABLE_ALLOC_MENUS       0x8C0F749Cu

static inline uint32_t mask_interrupts(kr_ctx *c) {
    uint32_t prev = (kr_get_sr(c) >> 4) & 0xFu;
    kr_set_sr(c, kr_get_sr(c) | 0xF0u);
    return prev;
}

static inline void restore_interrupts(kr_ctx *c, uint32_t prev_imask) {
    kr_set_sr(c, (kr_get_sr(c) & ~0xF0u) | (prev_imask << 4));
}

static void boot_exit_to_bios(kr_ctx *c);
static void boot_panic_exit(kr_ctx *c);
static void movie_install_vblank(kr_ctx *c);
static void movie_flush_frames(kr_ctx *c);
static void movie_init_sofdec(kr_ctx *c);
static void movie_play_loop(kr_ctx *c, uint32_t filename, uint32_t skip_mode, uint32_t button_mask);
static void movie_finish_sofdec(kr_ctx *c);

/* 0x8C05C6A0: pre-initialize CRI Sofdec thread pool */
static void movie_preinit_sofdec(kr_ctx *c) {
    ENTER(0x8c05c6a0u);
    FRAME(8);
    CALL(FN_MW_PREINIT_SOFDEC);
}
PORT(8c05c6a0) { movie_preinit_sofdec(c); }

/* 0x8C05C6C0: play a Sofdec movie file with skip-table lookup and VINTRO language dir */
static void movie_play_file(kr_ctx *c, uint32_t filename, uint32_t button_mask) {
    ENTER(0x8c05c6c0u);
    FRAME(32);
    *EDIT(uint32_t, MOVIE_FLAG_123700_ADDR) = 0u;
    movie_init_sofdec(c);
    *EDIT(uint32_t, MOVIE_SKIPPED_ADDR) = 0u;

    uint32_t skip_mode = 4u;
    int8_t first = *VIEW(int8_t, filename);
    for (uint32_t i = 0; i < 3u; i++) {
        uint32_t entry_name = *VIEW(uint32_t, MOVIE_SKIP_TABLE_ADDR + i * 8u);
        int32_t diff = 0;
        if (first != 0) {
            uint32_t p = filename;
            uint32_t q = entry_name;
            for (;;) {
                int32_t a = *VIEW(int8_t, p++);
                int32_t b = *VIEW(int8_t, q++);
                diff = a - b;
                int32_t next = *VIEW(int8_t, p);
                if (next == 0 || diff != 0) break;
                SPEND(10);
            }
        }
        if (diff == 0) {
            skip_mode = *VIEW(uint32_t, MOVIE_SKIP_TABLE_ADDR + i * 8u + 4u);
            SPEND(37);
            break;
        }
        if (i < 2u) SPEND(25);
    }

    c->r[4] = filename;
    c->r[5] = STR_VINTRO_SFD;
    CALL(FN_STRCMP);
    if (c->r[0] == 0u) {
        CALL(0x8C0B4EC0u);
        uint32_t lang = c->r[0];
        c->r[4] = *VIEW(uint32_t, MOVIE_LANG_DIRS_ADDR + lang * 4u);
        CALL(FN_GDFS_CHANGE_DIR);
        movie_play_loop(c, filename, skip_mode, button_mask);
        c->r[4] = STR_ROOT_DIR;
        CALL(FN_GDFS_CHANGE_DIR);
    } else {
        movie_play_loop(c, filename, skip_mode, button_mask);
    }
    movie_finish_sofdec(c);
}
PORT(8c05c6c0) { movie_play_file(c, c->r[4], c->r[5]); }

/* 0x8C05C7E0: load MANATEE2.DRV and initialize Sofdec + Sega sound driver */
static void movie_init_sofdec(kr_ctx *c) {
    ENTER(0x8c05c7e0u);
    FRAME(52);
    uint32_t init_prm = IN_FRAME(0);
    uint32_t memblk_addr = IN_FRAME(32);

    *EDIT(uint32_t, memblk_addr) = 0u;
    c->r[4] = STR_MANATEE_DRV;
    c->r[5] = 0u;
    CALL(0x8C09F640u);
    *EDIT(uint32_t, MANATEE_BUF_ADDR) = c->r[0];

    movie_install_vblank(c);

    c->r[4] = init_prm;
    c->r[5] = 0u;
    c->r[6] = 32u;
    CALL(FN_MEMSET);

    uint32_t *prm = EDIT(uint32_t, init_prm);
    prm[0] = *VIEW(uint32_t, DISPLAY_MODE_CFG_ADDR + 0u);
    prm[1] = *VIEW(uint32_t, DISPLAY_MODE_CFG_ADDR + 4u);
    prm[2] = *VIEW(uint32_t, DISPLAY_MODE_CFG_ADDR + 8u);
    prm[3] = *VIEW(uint32_t, DISPLAY_MODE_CFG_ADDR + 12u);

    c->r[4] = init_prm;
    CALL(FN_MW_INIT_SOFDEC);

    c->r[4] = KAMUI_VTX_DESC_ADDR;
    CALL(FN_MW_SET_DEF_VER);

    c->r[4] = 0x8C05CDE0u; /* MOVIE_SofdecErrorCallback */
    c->r[5] = 0u;
    CALL(FN_MW_ENTRY_ERR_FUNC);

    c->r[4] = 0u;
    c->r[5] = 0u;
    c->r[6] = 0u;
    CALL(FN_SD_LIB_INIT);

    c->r[4] = memblk_addr;
    CALL(FN_SD_MEMBLK_CREATE);

    ON_STACK(4) {
        *EDIT(uint32_t, c->r[15]) = 0u;
        c->r[4] = *VIEW(uint32_t, memblk_addr);
        c->r[5] = *VIEW(uint32_t, MANATEE_BUF_ADDR);
        c->r[6] = 0u;
        c->r[7] = 0xFFFFFFFFu;
        CALL(FN_SD_MEMBLK_SET_PRM);

        c->r[4] = *VIEW(uint32_t, memblk_addr);
        CALL(FN_SD_DRV_INIT);

        c->r[4] = *VIEW(uint32_t, memblk_addr);
        CALL(FN_SD_MEMBLK_DESTROY);

        c->r[4] = 1u;
        CALL(FN_SD_SET_MASTER_VOL);
    }

    uint32_t prev_imask = mask_interrupts(c);
    c->r[4] = 0x900u;
    c->r[5] = FN_SD_VBLANK_HANDLER;
    c->r[6] = 0x60u;
    c->r[7] = 0u;
    CALL(FN_SY_CHAIN_ADD);
    *EDIT(uint32_t, MANATEE_VBLANK_CHAIN_ADDR) = c->r[0];
    restore_interrupts(c, prev_imask);

    movie_flush_frames(c);
}
PORT(8c05c7e0) { movie_init_sofdec(c); }

/* 0x8C05C940: create Sofdec player, pump playback loop until finish or skip, teardown */
static void movie_play_loop(kr_ctx *c, uint32_t filename, uint32_t skip_mode, uint32_t button_mask) {
    ENTER(0x8c05c940u);
    FRAME(84);
    uint32_t cprm_addr = IN_FRAME(0);
    uint32_t pad_idx_addr = IN_FRAME(36);

    c->r[4] = cprm_addr;
    c->r[5] = 0u;
    c->r[6] = 36u;
    CALL(FN_MEMSET);

    uint32_t *cprm = (uint32_t *)kr_port_edit(cprm_addr, 36u);
    cprm[0] = 1u;
    cprm[1] = 0x00384000u;
    cprm[2] = 320u;
    cprm[3] = 480u;
    cprm[4] = 8u;
    cprm[7] = 0u;

    uint32_t work_buf;
    ON_STACK(4) {
        *EDIT(uint32_t, c->r[15]) = 8u;
        c->r[4] = 1u;
        c->r[5] = 0x00384000u;
        c->r[6] = 320u;
        c->r[7] = 480u;
        CALL(FN_MW_CALC_WORK_SFD);
        uint32_t work_size = c->r[0];
        *EDIT(uint32_t, cprm_addr + 24u) = work_size;

        c->r[4] = work_size;
        CALL(FN_SY_MALLOC);
        work_buf = c->r[0];
        *EDIT(uint32_t, cprm_addr + 20u) = work_buf;
    }

    if (work_buf == 0u) {
        ON_STACK(4) {
            *EDIT(uint32_t, c->r[15]) = STR_OUT_OF_MEMORY;
            boot_panic_exit(c);
        }
    }

    c->r[4] = cprm_addr;
    CALL(FN_MW_CREATE);
    uint32_t ply = c->r[0];
    if (ply == 0u) {
        c->r[4] = *VIEW(uint32_t, cprm_addr + 20u);
        CALL(FN_SY_FREE);
        return;
    }

    if (*VIEW(uint32_t, MOVIE_ERR_2_ADDR) != 0u || *VIEW(uint32_t, MOVIE_ERR_1_ADDR) != 0u) {
        *EDIT(uint32_t, MOVIE_SKIPPED_ADDR) = 1u;
        uint32_t vtbl = *VIEW(uint32_t, ply);
        c->r[4] = ply;
        CALL(*VIEW(uint32_t, vtbl + 20u)); /* mwPlyDestroy */
        c->r[4] = *VIEW(uint32_t, cprm_addr + 20u);
        CALL(FN_SY_FREE);
        return;
    }

    uint32_t single_port = 0u;
    if (skip_mode == 1u) {
        c->r[4] = pad_idx_addr;
        CALL(0x8C05FEE0u);
        uint32_t p = *VIEW(uint32_t, pad_idx_addr);
        if (p == 3u) single_port = 18u;
        else if (p == 2u) single_port = 12u;
        else single_port = (p == 1u) ? 6u : 0u;
    }

    {
        uint32_t vtbl = *VIEW(uint32_t, ply);
        c->r[4] = ply;
        c->r[5] = filename;
        CALL(*VIEW(uint32_t, vtbl + 24u)); /* mwPlyStartFname */
    }
    c->r[4] = 124u;
    CALL(FN_SD_SET_SLOT_MAX);

    for (;;) {
        LET_GO();
        CALL(FN_MW_EXEC_SVR_HNDL);
        c->r[4] = KAMUI_CTX_ADDR;
        CALL(0x8C0AF1C0u);
        CALL(FN_MW_VSYNC_HNDL);
        CALL(FN_MW_EXEC_DRAW_SVR);

        if (*VIEW(uint32_t, MOVIE_ERR_2_ADDR) != 0u || *VIEW(uint32_t, MOVIE_ERR_1_ADDR) != 0u) {
            *EDIT(uint32_t, MOVIE_SKIPPED_ADDR) = 1u;
            break;
        }

        if (skip_mode == 1u) {
            c->r[4] = single_port;
            CALL(FN_PD_GET_PERIPH_INFO);
            if (c->r[0] == 0u) {
                c->r[4] = single_port;
                CALL(FN_PD_GET_PERIPHERAL);
                if ((*VIEW(uint32_t, c->r[0] + 16u) & button_mask) != 0u) {
                    *EDIT(uint32_t, MOVIE_SKIPPED_ADDR) = 1u;
                    break;
                }
            }
        } else {
            int skipped = 0;
            for (uint32_t port = 0u; port <= 18u; port += 6u) {
                c->r[4] = port;
                CALL(FN_PD_GET_PERIPH_INFO);
                if (c->r[0] == 0u) {
                    c->r[4] = port;
                    CALL(FN_PD_GET_PERIPHERAL);
                    if ((*VIEW(uint32_t, c->r[0] + 16u) & button_mask) != 0u) {
                        skipped = 1;
                        break;
                    }
                }
            }
            if (skipped) {
                SPEND(178);
                *EDIT(uint32_t, MOVIE_SKIPPED_ADDR) = 1u;
                break;
            }
        }

        uint32_t vtbl = *VIEW(uint32_t, ply);
        c->r[4] = ply;
        CALL(*VIEW(uint32_t, vtbl + 32u)); /* mwPlyGetStat */
        if ((c->r[0] - 3u) <= 1u) break;

        c->r[4] = KAMUI_CTX_ADDR;
        c->r[5] = 1u;
        CALL(0x8C0AF3E0u);
        SPEND(161);
    }

    c->r[4] = KAMUI_CTX_ADDR;
    c->r[5] = 1u;
    CALL(0x8C0AF3E0u);
    {
        uint32_t vtbl = *VIEW(uint32_t, ply);
        c->r[4] = ply;
        CALL(*VIEW(uint32_t, vtbl + 28u)); /* mwPlyStop */
    }
    {
        uint32_t vtbl = *VIEW(uint32_t, ply);
        c->r[4] = ply;
        CALL(*VIEW(uint32_t, vtbl + 20u)); /* mwPlyDestroy */
    }
    c->r[4] = *VIEW(uint32_t, cprm_addr + 20u);
    CALL(FN_SY_FREE);
}
PORT(8c05c940) { movie_play_loop(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C05CC20: tear down Sofdec + Manatee2 after movie playback */
static void movie_finish_sofdec(kr_ctx *c) {
    ENTER(0x8c05cc20u);
    FRAME(12);
    movie_flush_frames(c);
    c->r[4] = *VIEW(uint32_t, MANATEE_VBLANK_CHAIN_ADDR);
    CALL(FN_SY_CHAIN_DELETE);
    c->r[4] = *VIEW(uint32_t, MOVIE_VBLANK_CHAIN_ADDR);
    CALL(FN_SY_CHAIN_DELETE);
    CALL(FN_SD_SYS_FINISH);
    CALL(FN_MW_FINISH_SOFDEC);
    uint32_t drv = *VIEW(uint32_t, MANATEE_BUF_ADDR);
    if (drv != 0u) {
        c->r[4] = drv;
        CALL(FN_SY_FREE);
        *EDIT(uint32_t, MANATEE_BUF_ADDR) = 0u;
    }
}
PORT(8c05cc20) { movie_finish_sofdec(c); }

/* 0x8C05CCA0: flush three empty Kamui frames around Sofdec transitions */
static void movie_flush_frames(kr_ctx *c) {
    ENTER(0x8c05cca0u);
    FRAME(20);
    for (int i = 0; i < 3; i++) {
        c->r[4] = KAMUI_CTX_ADDR;
        CALL(0x8C0AF1C0u);
        c->r[4] = KAMUI_CTX_ADDR;
        c->r[5] = 1u;
        CALL(0x8C0AF3E0u);
    }
}
PORT(8c05cca0) { movie_flush_frames(c); }

/* 0x8C05CD00: replace movie VBLANK chain handler */
static void movie_install_vblank(kr_ctx *c) {
    ENTER(0x8c05cd00u);
    FRAME(20);
    uint32_t old = *VIEW(uint32_t, MOVIE_VBLANK_CHAIN_ADDR);
    if (old != 0u) {
        c->r[4] = old;
        CALL(FN_SY_CHAIN_DELETE);
    }
    uint32_t prev_imask = mask_interrupts(c);
    c->r[4] = 0x900u;
    c->r[5] = 0x8C05CD80u; /* MOVIE_VblankCallback */
    c->r[6] = 0x90u;
    c->r[7] = 0u;
    CALL(FN_SY_CHAIN_ADD);
    *EDIT(uint32_t, MOVIE_VBLANK_CHAIN_ADDR) = c->r[0];
    restore_interrupts(c, prev_imask);
}
PORT(8c05cd00) { movie_install_vblank(c); }

/* 0x8C05CD80: MOVIE_VblankCallback */
static uint32_t movie_vblank_callback(kr_ctx *c) {
    ENTER(0x8c05cd80u);
    FRAME(8);
    CALL(FN_PD_EXEC_SERVER);
    CALL(FN_SD_SYS_SERVER);
    CALL(FN_GDFS_GET_DRV_STAT);
    uint32_t stat = c->r[0];
    if (stat == 6u || stat == 0u) {
        CALL(FN_GDFS_EXEC_SERVER);
        stat = c->r[0];
    }
    return stat;
}
PORT(8c05cd80) { c->r[0] = movie_vblank_callback(c); }

/* 0x8C05CDE0: MOVIE_SofdecErrorCallback */
PORT(8c05cde0) {
    ENTER(0x8c05cde0u);
    *EDIT(uint32_t, MOVIE_ERR_2_ADDR) = 1u;
    *EDIT(uint32_t, MOVIE_ERR_1_ADDR) = 1u;
}

/* 0x8C05CE00: soft-reset back to title screen (or BIOS if already on title) */
static void boot_soft_reset(kr_ctx *c) {
    ENTER(0x8c05ce00u);
    FRAME(24);
    *EDIT(uint32_t, SOFT_RESET_DONE_ADDR) = 1u;
    *EDIT(uint32_t, SOFT_RESET_ACTIVE_ADDR) = 1u;

    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    c->r[4] = *VIEW(uint32_t, gt + 0x17D94u);
    CALL(0x8C0B92A0u);
    if (c->r[0] != 0u) {
        gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        c->r[4] = *VIEW(uint32_t, gt + 0x17D94u);
        CALL(0x8C0B9480u);
    }

    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    if (*VIEW(int16_t, gt + 0x18100u) == 13) {
        uint32_t st = *VIEW(uint32_t, BOOT_STATE_PTR_ADDR);
        *EDIT(uint32_t, st + 0x18u) = 1u;
        *EDIT(uint32_t, st + 0x1Cu) = 1u;
    } else {
        if (*VIEW(int16_t, gt + 0x18104u) == 6) {
            CALL(0x8C06BD80u);
            *EDIT(uint32_t, 0x8C1CF2B8u) = 0u;
            *EDIT(uint32_t, 0x8C1CDA50u) = 1u;
            c->r[4] = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
            CALL(0x8C06C2A0u);
        }
        gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        *EDIT(uint32_t, gt + 0x18138u) = 0u;
        c->r[4] = STR_DIR_MAIN;
        c->r[5] = STR_LEVEL_MAIN01;
        c->r[6] = gt;
        CALL(0x8C084D20u);

        gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        if (*VIEW(int16_t, gt + 0x18102u) == 17) {
            *EDIT(int16_t, gt + 0x18102u) = 16;
        }
        *EDIT(uint32_t, gt + 0x17DE4u) &= 0xFFFFBFFFu;
        *EDIT(uint32_t, gt + 0x17DF8u) &= 0xFFFFBFFFu;
        *EDIT(uint32_t, gt + 0x17E0Cu) &= 0xFFFFBFFFu;
        *EDIT(uint32_t, gt + 0x17E20u) &= 0xFFFFBFFFu;
    }
    *EDIT(uint32_t, SOFT_RESET_ACTIVE_ADDR) = 0u;
}
PORT(8c05ce00) { boot_soft_reset(c); }

/* 0x8C05CF40: clean shutdown and return to Dreamcast BIOS */
static void boot_exit_to_bios(kr_ctx *c) {
    ENTER(0x8c05cf40u);
    FRAME(16);
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    c->r[4] = *VIEW(uint32_t, gt + 0x17D94u);
    CALL(0x8C0B92C0u);
    if (c->r[0] != 0u) {
        gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        c->r[4] = *VIEW(uint32_t, gt + 0x17D94u);
        CALL(0x8C0B98E0u);
    }
    c->r[4] = KAMUI_CTX_ADDR;
    CALL(0x8C0AEE40u);
    CALL(0x8C067260u); /* DC_ShutdownSystem */
    CALL(FN_GDFS_FINISH);
    CALL(FN_SY_MALLOC_FINISH);
    CALL(FN_SY_BT_EXIT);
}
PORT(8c05cf40) { boot_exit_to_bios(c); }

/* 0x8C05CFC0: fatal-error exit wrapper */
static void boot_panic_exit(kr_ctx *c) {
    ENTER(0x8c05cfc0u);
    FRAME(8);
    boot_exit_to_bios(c);
}
PORT(8c05cfc0) { boot_panic_exit(c); }

/* 0x8C05CFE0: GDROM_ErrorCallback */
PORT(8c05cfe0) {
    ENTER(0x8c05cfe0u);
    int32_t err = (int32_t)c->r[5];
    if (err == -23 || err == -33) {
        uint32_t st = *VIEW(uint32_t, BOOT_STATE_PTR_ADDR);
        *EDIT(uint32_t, st + 0x18u) = 1u;
        *EDIT(uint32_t, st + 0x1Cu) = 1u;
    }
    c->r[0] = (uint32_t)err;
}

/* 0x8C05D020: MAIN_VblankCallback (void syChain callback; r0 is unread) */
static void main_vblank_callback(kr_ctx *c) {
    ENTER(0x8c05d020u);
    FRAME(8);
    uint32_t count = *VIEW(uint32_t, VBLANK_COUNT_ADDR) + 1u;
    *EDIT(uint32_t, VBLANK_COUNT_ADDR) = count;
    if ((count & 1u) != 0u) {
        CALL(0x8C0ADFE0u);
    }
}
PORT(8c05d020) { main_vblank_callback(c); }

/* 0x8C05D060: install main 60 Hz VBLANK callback */
static void boot_install_main_vblank(kr_ctx *c) {
    ENTER(0x8c05d060u);
    FRAME(12);
    kr_set_sr(c, kr_get_sr(c) | 0xF0u);
    c->r[4] = 0x900u;
    c->r[5] = 0x8C05D020u; /* MAIN_VblankCallback */
    c->r[6] = 0x58u;
    c->r[7] = 0u;
    CALL(FN_SY_CHAIN_ADD);
    *EDIT(uint32_t, MAIN_VBLANK_CHAIN_ADDR) = c->r[0];
    /* Match the original's exact SR restore sequence (shifts current SR left 4 into IMASK clear). */
    uint32_t sr_now = kr_get_sr(c);
    kr_set_sr(c, (sr_now & ~0xF0u) | (sr_now << 4));
}
PORT(8c05d060) { boot_install_main_vblank(c); }

/* 0x8C05D0C0: no-op hook in main loop */
PORT(8c05d0c0) { ENTER(0x8c05d0c0u); }

/* 0x8C05D0E0: format "loadingX.pvr" with requested or random ('a'..'m') character */
static uint32_t boot_loading_pvr_name(kr_ctx *c, int8_t ch) {
    ENTER(0x8c05d0e0u);
    FRAME(28);
    c->r[4] = LOADING_PVR_NAME_ADDR;
    c->r[5] = '.';
    CALL(FN_STRCHR);
    uint32_t slot = c->r[0] - 1u;
    if (ch == 0) {
        CALL(0x8C084FA0u); /* rand */
        int32_t r = (int32_t)c->r[0];
        ch = (int8_t)((r % 13) + 'a');
    }
    *EDIT(int8_t, slot) = ch;
    *EDIT(int8_t, LOADING_PVR_CHAR_ADDR) = ch;
    return LOADING_PVR_NAME_ADDR;
}
PORT(8c05d0e0) { c->r[0] = boot_loading_pvr_name(c, (int8_t)c->r[4]); }

/* 0x8C05D160: load and display loading screen artwork + localized banner */
static void boot_draw_loading_screen(kr_ctx *c, int8_t card_char) {
    ENTER(0x8c05d160u);
    FRAME(84);
    uint32_t card_tex = IN_FRAME(0);

    if (*VIEW(int16_t, LOADING_BANNER_W_ADDR) <= 0) {
        CALL(0x8C0B4EC0u);
        int8_t lang_ch;
        switch (c->r[0]) {
        case 1u: lang_ch = '1'; break;
        case 2u: lang_ch = '2'; break;
        case 3u: lang_ch = '3'; break;
        case 4u: lang_ch = '4'; break;
        default: lang_ch = '_'; break;
        }
        uint32_t banner_name = boot_loading_pvr_name(c, lang_ch);
        c->r[4] = banner_name;
        c->r[5] = LOADING_BANNER_TEX_ADDR;
        CALL(0x8C0AE8A0u);
    }

    uint32_t card_name = boot_loading_pvr_name(c, card_char);
    c->r[4] = card_name;
    c->r[5] = card_tex;
    CALL(0x8C0AE8A0u);
    if (c->r[0] == 0u) return;

    c->r[4] = KAMUI_CTX_ADDR;
    c->r[5] = 0u;
    c->r[6] = 0u;
    CALL(0x8C0AF800u);
    CALL(0x8C0C2560u);
    c->r[4] = KAMUI_CTX_ADDR;
    CALL(0x8C0AF1C0u);
    c->r[4] = 0u;
    c->r[5] = 0u;
    c->r[6] = 640u;
    c->r[7] = 480u;
    CALL(0x8C0C6CA0u);

    int16_t card_w = (int16_t)kr_ftrc_f((float)(*VIEW(int16_t, card_tex + 32u)) * 1.25f);
    int32_t card_h = (int32_t)(*VIEW(int16_t, card_tex + 34u)) * 2;
    int16_t ban_w = (int16_t)kr_ftrc_f((float)(*VIEW(int16_t, LOADING_BANNER_W_ADDR)) * 1.25f);
    int32_t ban_h = (int32_t)(*VIEW(int16_t, LOADING_BANNER_H_ADDR)) * 2;

    int32_t top_y = (480 - ban_h - card_h - 8) / 2;
    int32_t card_x = (640 - (int32_t)card_w) / 2;
    int32_t ban_x = (640 - (int32_t)ban_w) / 2;

    ON_STACK(4) {
        *EDIT(uint32_t, c->r[15]) = (uint32_t)card_h;
        c->r[4] = card_tex;
        c->r[5] = (uint32_t)card_x;
        c->r[6] = (uint32_t)top_y;
        c->r[7] = (uint32_t)(int32_t)card_w;
        kr_setf(c, 4, 1.0f);
        kr_setf(c, 5, 0.0f);
        kr_setf(c, 6, 0.0f);
        kr_setf(c, 7, 1.0f);
        kr_setf(c, 8, 1.0f);
        CALL(0x8C0C6860u);

        *EDIT(uint32_t, c->r[15]) = (uint32_t)ban_h;
        c->r[4] = LOADING_BANNER_TEX_ADDR;
        c->r[5] = (uint32_t)ban_x;
        c->r[6] = (uint32_t)(top_y + card_h + 8);
        c->r[7] = (uint32_t)(int32_t)ban_w;
        kr_setf(c, 4, 1.0f);
        kr_setf(c, 5, 0.0f);
        kr_setf(c, 6, 0.0f);
        kr_setf(c, 7, 1.0f);
        kr_setf(c, 8, 1.0f);
        CALL(0x8C0C6860u);

        c->r[4] = KAMUI_CTX_ADDR;
        c->r[5] = 1u;
        CALL(0x8C0AF3E0u);
        CALL(0x8C0C2560u);
        c->r[4] = card_tex;
        CALL(0x8C0AE940u);
    }
}
PORT(8c05d160) { boot_draw_loading_screen(c, (int8_t)c->r[4]); }

/* 0x8C05D380: load and display centered "sofdec.pvr" splash screen */
static void boot_draw_sofdec_logo(kr_ctx *c) {
    ENTER(0x8c05d380u);
    FRAME(64);
    uint32_t tex = IN_FRAME(0);

    c->r[4] = SOFDEC_PVR_NAME_ADDR;
    c->r[5] = tex;
    CALL(0x8C0AE8A0u);
    if (c->r[0] == 0u) return;

    c->r[4] = KAMUI_CTX_ADDR;
    c->r[5] = 0u;
    c->r[6] = 0u;
    CALL(0x8C0AF800u);
    CALL(0x8C0C2560u);
    c->r[4] = KAMUI_CTX_ADDR;
    CALL(0x8C0AF1C0u);
    c->r[4] = 0u;
    c->r[5] = 0u;
    c->r[6] = 640u;
    c->r[7] = 480u;
    CALL(0x8C0C6CA0u);

    int32_t w = *VIEW(int16_t, tex + 32u);
    int32_t h = *VIEW(int16_t, tex + 34u);
    ON_STACK(4) {
        *EDIT(uint32_t, c->r[15]) = (uint32_t)h;
        c->r[4] = tex;
        c->r[5] = (uint32_t)((640 - w) / 2);
        c->r[6] = (uint32_t)((480 - h) / 2);
        c->r[7] = (uint32_t)w;
        kr_setf(c, 4, 1.0f);
        kr_setf(c, 5, 0.0f);
        kr_setf(c, 6, 0.0f);
        kr_setf(c, 7, 1.0f);
        kr_setf(c, 8, 1.0f);
        CALL(0x8C0C6860u);

        c->r[4] = KAMUI_CTX_ADDR;
        c->r[5] = 1u;
        CALL(0x8C0AF3E0u);
        CALL(0x8C0C2560u);
        c->r[4] = tex;
        CALL(0x8C0AE940u);
    }
}
PORT(8c05d380) { boot_draw_sofdec_logo(c); }

/* 0x8C05D460: allocate and initialize menu + memory-card UI controllers */
static void boot_alloc_menus(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c05d460u);
    FRAME(24);
    CALL(0x8C0B50C0u);
    uint32_t menu_size = c->r[0];
    CALL(0x8C0B9280u);
    uint32_t mc_size = c->r[0];

    c->r[4] = menu_size;
    CALL(FN_SY_MALLOC);
    uint32_t menu_obj = c->r[0];

    c->r[4] = mc_size;
    CALL(FN_SY_MALLOC);
    uint32_t mc_obj = c->r[0];

    if (menu_obj != 0u && mc_obj != 0u) {
        *EDIT(uint32_t, gt + 0x17D90u) = menu_obj;
        *EDIT(uint32_t, gt + 0x17D94u) = mc_obj;

        c->r[4] = menu_obj;
        c->r[5] = gt;
        CALL(0x8C0B50E0u);

        c->r[4] = mc_obj;
        c->r[5] = gt;
        CALL(0x8C0B9540u);

        c->r[4] = mc_obj;
        CALL(0x8C0B9620u);

        c->r[4] = c->r[0];
        CALL(0x8C090AA0u); /* MEMPACK_Malloc */
        if (c->r[0] != 0u) {
            c->r[4] = mc_obj;
            c->r[5] = c->r[0];
            CALL(0x8C0B9680u);
            return;
        }
    }

    ON_STACK(4) {
        *EDIT(uint32_t, c->r[15]) = STR_UNABLE_ALLOC_MENUS;
        boot_panic_exit(c);
    }
}
PORT(8c05d460) { boot_alloc_menus(c, c->r[4]); }

/* 0x8C05D540: read Dreamcast FlashROM language, broadcast format, and console region */
static void boot_init_system_config(kr_ctx *c) {
    ENTER(0x8c05d540u);
    FRAME(16416);
    uint32_t cfg_work = IN_FRAME(0);
    uint32_t lang_out = IN_FRAME(0x4000u);
    uint32_t region_out = IN_FRAME(0x4004u);

    c->r[4] = cfg_work;
    CALL(FN_SY_CFG_INIT);

    c->r[4] = lang_out;
    CALL(FN_SY_CFG_GET_LANG);
    int have_lang = (c->r[0] == 0u);
    if (!have_lang) {
        c->r[4] = lang_out;
        CALL(FN_SY_CFG_GET_BROADCAST);
        have_lang = (c->r[0] == 0u);
    }

    if (have_lang) {
        uint32_t raw = *VIEW(uint32_t, lang_out);
        uint32_t lang;
        switch (raw) {
        case 2u: case 50u: lang = 4u; break;
        case 3u: case 51u: lang = 3u; break;
        case 4u: case 52u: lang = 2u; break;
        case 5u: case 53u: lang = 1u; break;
        default:           lang = 0u; break;
        }
        c->r[4] = lang;
        CALL(0x8C0B4F20u);
    }

    c->r[4] = region_out;
    CALL(FN_SY_CFG_GET_REGION);
    if (c->r[0] == 0u) {
        *EDIT(uint32_t, CONSOLE_REGION_ADDR) = *VIEW(uint32_t, region_out);
    }

    CALL(FN_SY_CFG_EXIT);
}
PORT(8c05d540) { boot_init_system_config(c); }

/* 0x8C05D720: step one game frame (vblank pacing, frameskip, GAMELOOP_Process, music triggers) */
static void boot_step_frame(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c05d720u);
    FRAME(28);
    uint32_t vblank = *VIEW(uint32_t, VBLANK_COUNT_ADDR);
    uint32_t delta = vblank - *VIEW(uint32_t, LAST_VBLANK_ADDR);
    uint32_t flags = *VIEW(uint32_t, BOOT_FLAGS_ADDR);

    if (((flags & 4u) == 0u) && delta <= 1u) return;

    *EDIT(uint32_t, LAST_VBLANK_ADDR) = vblank;

    int skipped_draw = 0;
    if ((flags & 16u) != 0u) {
        if (delta > 2u) {
            int32_t streak = *VIEW(int32_t, SKIP_STREAK_ADDR);
            if (streak <= 2) {
                *EDIT(uint32_t, gt + 0x17DCCu) += 2u;
                *EDIT(int32_t, SKIP_STREAK_ADDR) = streak + 1;
                *EDIT(uint32_t, gt + 0x17DD8u) = 0u;
                CALL(0x8C0D4FE0u);
                c->r[4] = gt;
                CALL(0x8C05F5E0u);
                c->r[4] = gt;
                CALL(0x8C084500u); /* GAMELOOP_Process */
                *EDIT(uint32_t, gt + 0x17DD8u) = 1u;
                skipped_draw = 1;
            } else {
                *EDIT(int32_t, SKIP_STREAK_ADDR) = 0;
            }
        } else {
            *EDIT(int32_t, SKIP_STREAK_ADDR) = 0;
        }
    }

    if (!skipped_draw) {
        *EDIT(uint32_t, gt + 0x17DCCu) += delta;
        c->r[4] = KAMUI_CTX_ADDR;
        CALL(0x8C0AF1C0u);
        CALL(0x8C0D4FE0u);
        c->r[4] = gt;
        CALL(0x8C05F5E0u);
        c->r[4] = gt;
        CALL(0x8C084500u); /* GAMELOOP_Process */
        c->r[4] = KAMUI_CTX_ADDR;
        c->r[5] = 1u;
        CALL(0x8C0AF3E0u);
    }

    uint32_t gtp = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    if (*VIEW(int16_t, gtp + 0x18106u) != 0 && *VIEW(int16_t, gtp + 0x18104u) == 0) {
        *EDIT(int16_t, gtp + 0x18104u) = 0;
        CALL(0x8C0D6D60u);
        CALL(0x8C0974C0u);
        CALL(0x8C097560u);
        CALL(0x8C090BC0u);

        uint32_t st = *VIEW(uint32_t, BOOT_STATE_PTR_ADDR);
        *EDIT(uint32_t, st) = 3u;
        uint32_t mode = *VIEW(uint32_t, GAME_MODE_ADDR);
        if (mode == 1u) {
            gtp = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
            if (*VIEW(uint32_t, gtp + 0x18110u) == 0u) {
                if (*VIEW(int16_t, gtp + 0x18102u) == 13) {
                    c->r[4] = 0u;
                    CALL(0x8C088F00u);
                    if (c->r[0] == 0u) {
                        st = *VIEW(uint32_t, BOOT_STATE_PTR_ADDR);
                        *EDIT(uint32_t, st) = 4u;
                        *EDIT(uint32_t, st + 8u) = mode;
                    }
                }
                gtp = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
                if (*VIEW(int16_t, gtp + 0x18102u) == 17) {
                    st = *VIEW(uint32_t, BOOT_STATE_PTR_ADDR);
                    *EDIT(uint32_t, st) = 4u;
                    *EDIT(uint32_t, st + 8u) = 2u;
                }
            }
        }
        st = *VIEW(uint32_t, BOOT_STATE_PTR_ADDR);
        if (*VIEW(uint32_t, st + 0x10u) != 0u) {
            *EDIT(uint32_t, st + 0x10u) = 0u;
            *EDIT(uint32_t, st) = 4u;
        }
    }

    if (*VIEW(uint32_t, MUSIC_STARTED_ADDR) != 0u) return;

    CALL(0x8C0D6940u);
    if (c->r[0] == 0u) {
        gtp = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        int16_t lvl = *VIEW(int16_t, gtp + 0x18100u);
        if ((uint16_t)(lvl - 13) > 3u) {
            uint32_t entry = LEVEL_MUSIC_TABLE_ADDR + (uint32_t)(uint16_t)lvl * 20u;
            if (*VIEW(int16_t, entry + 6u) >= 0 && *VIEW(uint32_t, gtp + 0x1811Cu) == 0u) {
                kr_setf(c, 4, *VIEW(float, entry + 12u));
                CALL(0x8C0D6A00u);
                c->r[4] = *VIEW(uint32_t, MUSIC_TRACK_ID_ADDR);
                c->r[5] = 0u;
                CALL(0x8C0D66E0u);
                *EDIT(uint32_t, MUSIC_STARTED_ADDR) = 1u;
            }
        }
    }

    gtp = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    {
        int16_t lvl = *VIEW(int16_t, gtp + 0x18100u);
        if ((uint16_t)(lvl - 13) <= 3u && *VIEW(int32_t, MUSIC_TRACK_ID_ADDR) > 3) {
            CALL(0x8C0D6640u);
            gtp = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
            uint16_t lvl_u = (uint16_t)*VIEW(int16_t, gtp + 0x18100u);
            kr_setf(c, 4, *VIEW(float, LEVEL_MUSIC_TABLE_ADDR + (uint32_t)lvl_u * 20u + 12u));
            CALL(0x8C0D6A00u);
            c->r[4] = *VIEW(uint32_t, MUSIC_TRACK_ID_ADDR);
            c->r[5] = 0u;
            CALL(0x8C0D66E0u);
            *EDIT(uint32_t, MUSIC_STARTED_ADDR) = 1u;
        }
    }

    gtp = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    {
        uint16_t lvl_u = (uint16_t)*VIEW(int16_t, gtp + 0x18100u);
        if ((uint16_t)(lvl_u - 14u) <= 1u || lvl_u == 17u) {
            kr_setf(c, 4, *VIEW(float, LEVEL_MUSIC_TABLE_ADDR + (uint32_t)lvl_u * 20u + 12u));
            CALL(0x8C0D6A00u);
            c->r[4] = 0u;
            CALL(0x8C0D41A0u);
            *EDIT(uint32_t, MUSIC_STARTED_ADDR) = 1u;
        }
    }
}
PORT(8c05d720) { boot_step_frame(c, c->r[4]); }

/* 0x8C05DA20: convert 3 int16 components to float into scratch global (startup FPU touch) */
static void boot_touch_vec_float(kr_ctx *c, uint32_t vec_addr) {
    ENTER(0x8c05da20u);
    FRAME(4);
    *EDIT(float, BOOT_VEC_SCRATCH_F_ADDR) = (float)(*VIEW(int16_t, vec_addr + 0u));
    *EDIT(float, BOOT_VEC_SCRATCH_F_ADDR) = (float)(*VIEW(int16_t, vec_addr + 2u));
    *EDIT(float, BOOT_VEC_SCRATCH_F_ADDR) = (float)(*VIEW(int16_t, vec_addr + 4u));
}
PORT(8c05da20) { boot_touch_vec_float(c, c->r[4]); }

/* 0x8C05DA60: TMU2 interrupt callback forwarding to sound update */
static uint32_t boot_timer_sound_callback(kr_ctx *c) {
    ENTER(0x8c05da60u);
    FRAME(8);
    CALL(0x8C0D4FE0u);
    return c->r[0];
}
PORT(8c05da60) { c->r[0] = boot_timer_sound_callback(c); }

/* Preserve main's caller registers in the exact stack slots that recompiled f_8c05da80 restores. */
static void boot_keep_main_callers(kr_ctx *c) {
    uint32_t *at = (uint32_t *)kr_port_edit(IN_FRAME(28), 40u);
    *at++ = c->pr;
    *at++ = c->macl;
    *at++ = c->mach;
    for (int i = 14; i >= 8; i--) *at++ = c->r[i];
}

static void boot_restore_main_regs(kr_ctx *c) {
    const uint32_t *at = (const uint32_t *)kr_port_view(IN_FRAME(40), 28u);
    for (int i = 14; i >= 8; i--) c->r[i] = *at++;
}

static inline void boot_main_sync_regs(kr_ctx *c) {
    c->r[11] = MRT_GAME_TRACKER_PTR;
    c->r[12] = BOOT_STATE_PTR_ADDR;
    c->r[14] = IN_FRAME(0);
}

/* 0x8C05DA80: main entry point and top-level game state loop */
static uint32_t boot_main(kr_ctx *c) {
    ENTER(0x8c05da80u);
    FRAME(68);
    boot_keep_main_callers(c);

    CALL(0x8C0E8340u);
    CALL(0x8C084FA0u);
    {
        int32_t r = (int32_t)c->r[0];
        int32_t rem = r % 13;
        *EDIT(uint16_t, IN_FRAME(0)) = 1u;
        *EDIT(uint16_t, IN_FRAME(2)) = 2u;
        *EDIT(uint16_t, IN_FRAME(4)) = 3u;
        *EDIT(int32_t, IN_FRAME(20)) = (int32_t)(int8_t)(rem + 97);
    }
    c->r[4] = IN_FRAME(0);
    CALL(0x8C05DA20u);

    if (*VIEW(float, BOOT_VEC_SCRATCH_F_ADDR) == 0.0f) {
        *EDIT(float, BOOT_VEC_SCRATCH_F_ADDR) = 1.0f;
    }

    CALL(0x8C05D540u);
    CALL(0x8C05C6A0u);

    c->r[4] = 0x8C05DA60u;
    c->r[5] = 0u;
    CALL(0x8C047DBAu);
    CALL(0x8C047DA0u);

    CALL(0x8C0E32FAu);
    {
        uint32_t cable = c->r[0];
        uint32_t disp_mode;
        if (cable == 1u) {
            disp_mode = 49u;
        } else if (cable == 0u) {
            disp_mode = 56u;
        } else if (cable == 2u) {
            disp_mode = 58u;
        } else {
            CALL(0x8C0E32C0u);
            uint32_t bc = c->r[0];
            if (bc == 0u || bc == 2u) {
                disp_mode = 56u;
            } else if (bc == 1u || bc == 3u) {
                disp_mode = 58u;
            } else {
                uint32_t reg = *VIEW(uint32_t, CONSOLE_REGION_ADDR);
                disp_mode = (reg == 48u || reg == 50u) ? 56u : 58u;
            }
        }
        *EDIT(uint32_t, DISPLAY_MODE_CFG_ADDR) = disp_mode;
        *EDIT(uint32_t, 0x8C1238E8u) = disp_mode;
        *EDIT(uint32_t, 0x8C1238ECu) = disp_mode;
        *EDIT(uint32_t, 0x8C1238F4u) = 0u;
        *EDIT(uint32_t, 0x8C1238F8u) = 1u;

        c->r[4] = disp_mode;
        c->r[5] = 0u;
        c->r[6] = 1u;
        CALL(0x8C0670E0u);
    }

    c->r[4] = KAMUI_CTX_ADDR;
    c->r[5] = 0u;
    CALL(0x8C0AF020u);
    CALL(0x8C062DE0u);
    CALL(0x8C05D060u);
    CALL(0x8C090A40u);

    {
        uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        *EDIT(uint32_t, gt + 0x18034u) = 0x00040000u;
        *EDIT(int16_t, gt + 0x18102u) = -1;
        *EDIT(int16_t, gt + 0x18100u) = -1;
        *EDIT(uint32_t, gt + 0x60u) = 0u;
        *EDIT(uint32_t, gt + 0x17DBCu) = 0u;
        *EDIT(uint32_t, gt + 0x17DC0u) = 0u;
        *EDIT(uint32_t, gt + 0x17DD8u) = 1u;
        *EDIT(uint32_t, gt + 0x18034u) |= 0x00040000u;
    }

    c->r[4] = STR_DIR_MAIN;
    c->r[5] = STR_LEVEL_MAIN01;
    c->r[6] = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    CALL(0x8C084AC0u);
    *EDIT(int16_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x18100u) = (int16_t)c->r[0];

    c->r[4] = IN_FRAME(8);
    CALL(0x8C0E33D2u);
    {
        uint32_t sec = *VIEW(uint8_t, IN_FRAME(14));
        uint32_t min = *VIEW(uint8_t, IN_FRAME(13));
        uint32_t hour = *VIEW(uint8_t, IN_FRAME(12));
        c->r[4] = (((sec * 60u) * min) * 0x0E10u) * hour;
    }
    CALL(0x8C084F80u);

    {
        uint32_t bs = *VIEW(uint32_t, BOOT_STATE_PTR_ADDR);
        *EDIT(uint32_t, bs + 4u) = 0u;
        *EDIT(uint32_t, bs + 24u) = 0u;
        *EDIT(uint32_t, bs) = 1u;
    }
    CALL(0x8C0D57E0u);
    *EDIT(int32_t, IN_FRAME(24)) = 1;

    for (;;) {
        boot_main_sync_regs(c);
        CAN_SAVE(0x8C05DC4Eu);

        c->r[13] = 0x8C047EC4u;
        CALL(0x8C047EC4u);
        c->r[0] = 0x8C09F960u;
        CALL(0x8C09F960u);
        c->r[0] = 0x8C05DE10u;
        kr_setf(c, 1, 0.5f + kr_f(c, 0));
        c->fpul = kr_ftrc_f(kr_f(c, 1));
        c->r[13] = 0x8C123900u;
        c->r[0] = c->fpul;
        *EDIT(int32_t, 0x8C123900u) = (int32_t)c->r[0];

        {
            c->r[13] = 0x8C1238B8u;
            uint32_t skip = *VIEW(uint32_t, 0x8C1238B8u);
            if (skip != 0u) {
                *EDIT(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x17DCCu) += skip;
            } else {
                c->r[1] = 0x8C05D0C0u;
                c->r[4] = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
                CALL(0x8C05D0C0u);
            }
        }

        c->r[0] = FN_GDFS_GET_DRV_STAT;
        CALL(FN_GDFS_GET_DRV_STAT);
        if (c->r[0] == 6u || c->r[0] == 0u) {
            c->r[1] = FN_GDFS_EXEC_SERVER;
            CALL(FN_GDFS_EXEC_SERVER);
        }
        c->r[13] = FN_PD_EXEC_SERVER;
        CALL(FN_PD_EXEC_SERVER);
        c->r[0] = 0x8C05EFC0u;
        CALL(0x8C05EFC0u);

        c->r[13] = BOOT_FLAGS_ADDR;
        if ((*VIEW(uint32_t, BOOT_FLAGS_ADDR) & 8u) != 0u) {
            c->r[4] = 6u;
            CALL(FN_PD_GET_PERIPHERAL);
            if (c->r[0] != 0u && (*VIEW(uint32_t, c->r[0] + 16u) & 8u) != 0u) {
                c->r[13] = 0x8C176990u;
                *EDIT(uint32_t, 0x8C176990u + 40u) = 1u;
            }
        }

        {
            uint32_t attract = 0u;
            c->r[9] = 0u;
            uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
            int check_idle = 1;
            if (*VIEW(int16_t, gt + 0x18100u) == 13) {
                if (*VIEW(uint32_t, *VIEW(uint32_t, BOOT_STATE_PTR_ADDR)) != 2u) {
                    check_idle = 0;
                } else {
                    c->r[4] = *VIEW(uint32_t, gt + 0x17D90u);
                    CALL(0x8C0B81A0u);
                    if (c->r[0] != 0u) check_idle = 0;
                }
            }
            if (check_idle && *VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x18110u) == 0u) {
                CALL(0x8C09FB80u);
                uint32_t now = c->r[0];
                c->r[8] = now;
                CALL(0x8C05FA00u);
                c->r[8] = (uint32_t)(now - c->r[0]);
                if (c->r[8] > 0x12Bu) {
                    attract = 1u;
                    c->r[9] = 1u;
                }
            }
            *EDIT(uint32_t, 0x8C176990u) = attract;
        }

        {
            uint32_t state = *VIEW(uint32_t, *VIEW(uint32_t, BOOT_STATE_PTR_ADDR));
            c->r[13] = 0x8C13BA8Cu;
            *EDIT(uint32_t, 0x8C13BA8Cu) = state;
            switch (state) {
            case 1u:
                CALL(0x8C0ADF40u);
                CALL(0x8C061640u);
                *EDIT(uint32_t, 0x8C1A9574u) = 0x140u;
                *EDIT(uint32_t, 0x8C1A8CF0u) = 0xF0u;
                *EDIT(float, 0x8C0100A4u) = 320.0f;
                *EDIT(float, 0x8C0100A8u) = 240.0f;
                *EDIT(uint32_t, 0x8C1A9578u) = 0x140u;
                *EDIT(float, 0x8C0100A0u) = 320.0f;
                *EDIT(uint32_t, 0x8C1A89C8u) = 0xA0u;
                *EDIT(float, 0x8C0100C4u) = 160.0f;
                CALL(0x8C07D520u);
                CALL(0x8C05F9A0u);
                *EDIT(uint32_t, *VIEW(uint32_t, BOOT_STATE_PTR_ADDR)) = 4u;
                c->r[4] = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
                CALL(0x8C05D460u);
                boot_main_sync_regs(c);
                CALL_FROM(0x8C088A00u, 0x8C05E210u);
                break;

            case 2u: {
                c->r[0] = 0x8C05DD40u;
                c->r[1] = 0x8C05D720u;
                c->r[2] = 3u;
                c->r[4] = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
                c->t = 0u;
                boot_main_sync_regs(c);
                CALL_FROM(0x8C05D720u, 0x8C05DD50u);

                uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
                int16_t lvl = *VIEW(int16_t, gt + 0x18100u);
                int32_t npads = 1;
                c->r[0] = (uint32_t)(int32_t)lvl;
                if (lvl != 13) {
                    uint32_t gm = *VIEW(uint32_t, GAME_MODE_ADDR);
                    c->r[0] = gm;
                    if (gm == 2u) npads = *VIEW(int32_t, 0x8C1CF2B8u);
                }
                c->r[3] = 0x44B0u;
                c->r[6] = gt;
                c->r[7] = (uint32_t)npads;
                int chord = ((*VIEW(uint32_t, gt + 0x17DE0u) & 0x44B0u) == 0x44B0u)
                    || (npads > 1 && (*VIEW(uint32_t, gt + 0x17DF4u) & 0x44B0u) == 0x44B0u)
                    || (npads > 2 && (c->r[0] = 0x00017E08u, (*VIEW(uint32_t, gt + 0x17E08u) & 0x44B0u) == 0x44B0u))
                    || (npads > 3 && (c->r[0] = 0x00017E1Cu, (*VIEW(uint32_t, gt + 0x17E1Cu) & 0x44B0u) == 0x44B0u));
                if (chord && *VIEW(uint32_t, SOFT_RESET_DONE_ADDR) == 0u) {
                    c->r[4] = *VIEW(uint32_t, gt + 0x17D94u);
                    CALL(0x8C0B92C0u);
                    if (c->r[0] == 0u && *VIEW(int16_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x18106u) == 0) {
                        boot_main_sync_regs(c);
                        CALL_FROM(0x8C05CE00u, 0x8C05E210u);
                    }
                }
                break;
            }

            case 4u: {
                uint32_t movie_idx = *VIEW(uint32_t, *VIEW(uint32_t, BOOT_STATE_PTR_ADDR) + 8u);
                uint32_t movie_entry = 0x8C123840u + movie_idx * 40u;
                if (*VIEW(int32_t, IN_FRAME(24)) != 0) {
                    CALL(0x8C0D59E0u);
                    *EDIT(int32_t, IN_FRAME(24)) = 0;
                }
                CALL(0x8C0ADF40u);
                ON_STACK(8) {
                    *EDIT(uint32_t, c->r[15]) = 0x8C0F74B8u;
                    *EDIT(uint32_t, c->r[15] + 4u) = movie_entry;
                    CALL(0x8C0E48D8u);
                    CALL(0x8C090B20u);
                    c->r[4] = KAMUI_CTX_ADDR;
                    c->r[5] = 0xFF000000u;
                    c->r[6] = 0xFF000000u;
                    CALL(0x8C0AF800u);
                }
                if (*VIEW(uint32_t, *VIEW(uint32_t, BOOT_STATE_PTR_ADDR) + 4u) != 4u) {
                    *EDIT(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x60u) = 0u;
                }
                c->r[4] = KAMUI_CTX_ADDR;
                c->r[5] = 1u;
                CALL(0x8C0AEF80u);
                if (*VIEW(uint32_t, *VIEW(uint32_t, BOOT_STATE_PTR_ADDR) + 24u) == 0u) {
                    if (*VIEW(uint32_t, *VIEW(uint32_t, BOOT_STATE_PTR_ADDR) + 4u) == 1u) {
                        uint32_t start_vb = *VIEW(uint32_t, VBLANK_COUNT_ADDR);
                        c->r[8] = start_vb;
                        c->r[9] = movie_entry;
                        c->r[10] = 0x8C05C6C0u;
                        boot_main_sync_regs(c);
                        CALL_FROM(0x8C05D380u, 0x8C05DFBAu);
                        while ((uint32_t)(*VIEW(uint32_t, VBLANK_COUNT_ADDR) - start_vb) <= 0xB3u) {
                            IDLE(4);
                        }
                    }
                    c->r[4] = movie_entry;
                    c->r[5] = 8u;
                    boot_main_sync_regs(c);
                    CALL_FROM(0x8C05C6C0u, 0x8C05DFCEu);
                    if (*VIEW(uint32_t, *VIEW(uint32_t, BOOT_STATE_PTR_ADDR) + 24u) == 0u) {
                        c->r[4] = KAMUI_CTX_ADDR;
                        c->r[5] = 0u;
                        CALL(0x8C0AEF80u);
                        CALL(0x8C090BC0u);
                        CALL(0x8C0ADF80u);
                        int to_load = 1;
                        if (*VIEW(uint32_t, MOVIE_SKIPPED_ADDR) == 0u) {
                            uint32_t bs = *VIEW(uint32_t, BOOT_STATE_PTR_ADDR);
                            int16_t next_idx = *VIEW(int16_t, 0x8C123840u + *VIEW(uint32_t, bs + 8u) * 40u + 38u);
                            if (next_idx >= 0) {
                                *EDIT(uint32_t, bs + 8u) = (uint32_t)(int32_t)next_idx;
                                to_load = 0;
                            }
                        }
                        if (to_load) {
                            *EDIT(uint32_t, *VIEW(uint32_t, BOOT_STATE_PTR_ADDR)) = 3u;
                        }
                    }
                }
                break;
            }

            case 3u:
                CALL(0x8C0D56A0u);
                CALL(0x8C0D6640u);
                c->r[4] = 0x8C0F74D0u;
                CALL(FN_GDFS_CHANGE_DIR);
                if (*VIEW(uint32_t, *VIEW(uint32_t, BOOT_STATE_PTR_ADDR) + 24u) != 0u) {
                    SPEND(27);
                    break;
                }
                CALL(0x8C090BC0u);
                *EDIT(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x17DC4u) = 0u;
                CALL(0x8C090B20u);
                CALL(0x8C0D4B80u);
                {
                    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
                    if ((uint32_t)(int32_t)*VIEW(int16_t, gt + 0x18100u) > 13u
                        && (uint32_t)(int32_t)*VIEW(int16_t, gt + 0x18102u) <= 12u) {
                        CALL(0x8C0ADF80u);
                    }
                }
                c->r[4] = KAMUI_CTX_ADDR;
                c->r[5] = 0xFF000000u;
                c->r[6] = 0xFF000000u;
                CALL(0x8C0AF800u);
                if (*VIEW(int32_t, IN_FRAME(24)) == 0) {
                    CALL(0x8C0D57E0u);
                    *EDIT(int32_t, IN_FRAME(24)) = 1;
                }
                if (*VIEW(uint32_t, *VIEW(uint32_t, BOOT_STATE_PTR_ADDR) + 24u) != 0u) break;
                c->r[4] = (uint32_t)*VIEW(int32_t, IN_FRAME(20));
                boot_main_sync_regs(c);
                CALL_FROM(0x8C05D160u, 0x8C05E15Cu);
                CALL(0x8C084FA0u);
                *EDIT(int32_t, IN_FRAME(20)) = (int32_t)(int8_t)(((int32_t)c->r[0] % 13) + 97);
                if (*VIEW(uint32_t, *VIEW(uint32_t, BOOT_STATE_PTR_ADDR) + 24u) != 0u) break;
                c->r[4] = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x17F44u;
                CALL(0x8C0D5A20u);
                if (*VIEW(uint32_t, *VIEW(uint32_t, BOOT_STATE_PTR_ADDR) + 24u) != 0u) break;
                {
                    uint16_t cur13 = (uint16_t)(*VIEW(int16_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x18100u) - 13);
                    if ((uint32_t)cur13 > 3u) {
                        CALL(0x8C0D4840u);
                    }
                }
                if (*VIEW(uint32_t, *VIEW(uint32_t, BOOT_STATE_PTR_ADDR) + 24u) != 0u) break;
                {
                    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
                    c->r[4] = gt + 0x17EA4u;
                    c->r[5] = gt + 0x17EF4u;
                    c->r[6] = gt;
                }
                boot_main_sync_regs(c);
                CALL_FROM(0x8C082960u, 0x8C05E1D0u);
                if (*VIEW(uint32_t, *VIEW(uint32_t, BOOT_STATE_PTR_ADDR) + 24u) != 0u) break;
                c->r[4] = 0x0007A120u;
                CALL(0x8C0DD3ECu);
                {
                    uint32_t obj = *VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x60u);
                    c->r[4] = *VIEW(uint32_t, obj + 164u);
                }
                CALL(0x8C07D560u);
                {
                    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
                    *EDIT(int16_t, gt + 0x18106u) = 0;
                    *EDIT(uint32_t, SOFT_RESET_DONE_ADDR) = 0u;
                    *EDIT(uint32_t, *VIEW(uint32_t, BOOT_STATE_PTR_ADDR)) = 2u;
                    *EDIT(uint32_t, MUSIC_STARTED_ADDR) = 0u;
                    *EDIT(uint8_t, gt + 0x18115u) = 0u;
                }
                boot_main_sync_regs(c);
                CALL_FROM(0x8C06BD80u, 0x8C05E210u);
                break;

            default:
                break;
            }
        }

        {
            uint32_t bs = *VIEW(uint32_t, BOOT_STATE_PTR_ADDR);
            uint32_t st = *VIEW(uint32_t, 0x8C13BA8Cu);
            *EDIT(uint32_t, bs + 4u) = st;
            c->r[13] = 0x8C13BA8Cu;
            c->r[2] = st;
            if (*VIEW(uint32_t, bs + 28u) != 0u) {
                c->r[4] = *VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x17D94u);
                CALL(0x8C0B92C0u);
                if (c->r[0] != 0u) {
                    *EDIT(uint32_t, 0x8C123904u) = *VIEW(uint32_t, VBLANK_COUNT_ADDR) + 60u;
                }
            }
            uint32_t exit_flag = *VIEW(uint32_t, *VIEW(uint32_t, BOOT_STATE_PTR_ADDR) + 24u);
            c->r[1] = exit_flag;
            c->t = (exit_flag == 0u) ? 1u : 0u;
            if (exit_flag != 0u
                && *VIEW(uint32_t, VBLANK_COUNT_ADDR) >= *VIEW(uint32_t, 0x8C123904u)) {
                break;
            }
        }
        SPEND(771);
    }

    {
        uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        c->r[4] = *VIEW(uint32_t, gt + 0x17D94u);
        CALL(0x8C0B92C0u);
        if (c->r[0] != 0u) {
            c->r[4] = *VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x17D94u);
            CALL(0x8C0B98E0u);
        }
    }
    c->r[4] = KAMUI_CTX_ADDR;
    CALL(0x8C0AEE40u);
    CALL(0x8C067260u);
    CALL(FN_GDFS_FINISH);
    CALL(FN_SY_MALLOC_FINISH);
    if (*VIEW(uint32_t, *VIEW(uint32_t, BOOT_STATE_PTR_ADDR) + 28u) != 0u) {
        CALL(FN_SY_BT_EXIT);
    }

    boot_restore_main_regs(c);
    return 0u;
}
PORT(8c05da80) { c->r[0] = boot_main(c); }
