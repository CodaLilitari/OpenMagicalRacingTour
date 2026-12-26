/* OpenMagicalRacingTour's port: VMU / memory card UI, state machine,
 * Dreamcast backup wrapper, and save-slot serialization
 * (menu/memcard.c, mcard/mcard.c, mcard/mcpsx.c, mcard/mcgame.c).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "mrt_port.h"
#include <stdio.h>
#include <stdlib.h>

/* ---- global addresses ------------------------------------------------------------------------ */

#define MC_MENU_ACTIVE_FLAG     0x8C123904u
#define MC_FRAME_CLOCK          0x8C1238C0u
#define MC_GAME_CONFIG_A        0x8C178764u
#define MC_GAME_CONFIG_B        0x8C1787E4u
#define MC_ERR_STATE_TABLE      0x8C178804u     /* {uint32_t err, uint32_t state}[] */
#define MC_PLAYER_INITIALS      0x8C1D0688u

#define MC_SAVE_MAGIC           0xABACABCDu
#define MC_SAVE_VERSION         9u

#define STR_MC_FMT_DESC         0x8C11C1CCu     /* "%s %d@" */
#define STR_MC_FILENAME         0x8C11C2F0u     /* "WDWORLDQ_MRT" */

/* External game and library routines */
#define FN_ASSERT_MENU          0x8C085B40u
#define FN_ASSERT_MCARD         0x8C085B80u
#define FN_VMU_INIT_A           0x8C05E380u
#define FN_VMU_GET_MASK         0x8C05E420u
#define FN_VMU_GET_STATUS       0x8C05E460u
#define FN_VMU_MOUNT            0x8C05E4C0u
#define FN_VMU_UNMOUNT          0x8C05E540u
#define FN_VMU_INIT_B           0x8C05E5A0u
#define FN_VMU_INIT_C           0x8C05E5C0u
#define FN_VMU_CHECK_CARD       0x8C05E5E0u
#define FN_VMU_FORMAT           0x8C05E660u
#define FN_VMU_READ_FILE        0x8C05E6A0u
#define FN_VMU_WRITE_FILE       0x8C05E7C0u
#define FN_VMU_CREATE_FILE      0x8C05EB60u
#define FN_VMU_FILE_EXISTS      0x8C05EBA0u
#define FN_VMU_CHECK_SPACE      0x8C05EBC0u
#define FN_VMU_GET_FREE_RAW     0x8C05EC00u
#define FN_VMU_DELETE_FILE      0x8C05EC40u
#define FN_VMU_GET_FREE_BLOCKS  0x8C05EC80u
#define FN_RAND                 0x8C084FA0u
#define FN_KART_MERGE_RECORDS   0x8C088D80u
#define FN_KART_GET_PERCENT     0x8C08CF80u
#define FN_KART_GET_SAVE_PTR    0x8C08D040u
#define FN_KART_GET_SAVE_SIZE   0x8C08D060u
#define FN_RUMBLE_DISABLE       0x8C097A20u
#define FN_RUMBLE_ENABLE        0x8C097A60u
#define FN_RUMBLE_GET_MASK      0x8C097AA0u
#define FN_LCD_GET_HANDLE       0x8C0ADEC0u
#define FN_LCD_SET_ICON         0x8C0AE0A0u
#define FN_SOUND_SET_SFX_VOL    0x8C0D5C00u
#define FN_SOUND_SET_VOICE_VOL  0x8C0D5C20u
#define FN_SOUND_SET_MUSIC_VOL  0x8C0D6AA0u
#define FN_MEMCPY               0x8C0E47B0u
#define FN_MEMSET               0x8C0E4870u
#define FN_SPRINTF              0x8C0E49D0u
#define FN_STRCPY               0x8C0E4A9Cu
#define FN_STRLEN               0x8C0E4AB0u

/* Cross-file Band 6 routines (parkmap / menus) */
#define FN_HIGHSCORE_SET_MODE   0x8C0B4B80u
#define FN_HIGHSCORE_GET_MODE   0x8C0B4BA0u
#define FN_HIGHSCORE_PREV       0x8C0B4BC0u
#define FN_HIGHSCORE_NEXT       0x8C0B4C00u
#define FN_HIGHSCORE_DRAW       0x8C0B4CC0u
#define FN_LOCALSTR_GET         0x8C0B4E40u
#define FN_MENU_GET_PARAM       0x8C0B5160u
#define FN_MENU_SET_PARAM       0x8C0B51E0u
#define FN_MENU_PUSH            0x8C0B53E0u
#define FN_MENU_POP             0x8C0B5480u
#define FN_MENU_ITEM_BACK       0x8C0B5500u
#define FN_MENU_ITEM_BACK_CLR   0x8C0B5540u
#define FN_MENU_ITEM            0x8C0B55E0u
#define FN_MENU_PROCESS         0x8C0B5820u
#define FN_MENU_GET_MC_OWNER    0x8C0B8320u
#define FN_MENU_GET_MEMCARD     0x8C0B8340u
#define FN_MENU_PLAY_SOUND      0x8C0B8380u
#define FN_MENU_DRAW_CENTERED   0x8C0B8400u
#define FN_MENU_DRAW_FOOTER     0x8C0B85A0u
#define FN_MENU_DRAW_FLASH      0x8C0B85E0u
#define FN_MENU_RESET_STATS     0x8C0B8AE0u
#define FN_MENU_GOTO_SELECT     0x8C0B8DE0u
#define FN_MENU_GOTO_AFTER_LOAD 0x8C0B8E20u

/* ---- forward declarations for same-file helpers ---------------------------------------------- */

static uint32_t mc_get_desc_buf(kr_ctx *c, uint32_t mc);
static void mc_set_loaded_ver(kr_ctx *c, uint32_t mc, uint32_t v);
static uint32_t mc_get_slot_idx(kr_ctx *c, uint32_t mc);
static void mc_set_slot_idx(kr_ctx *c, uint32_t mc, uint32_t v);
static void mc_set_desc_ver(kr_ctx *c, uint32_t mc, uint32_t v);
static void mc_close_card(kr_ctx *c, uint32_t mc);
static void mc_reset_state(kr_ctx *c, uint32_t mc);

static uint32_t mcard_struct_size(kr_ctx *c);
static void mcard_init(kr_ctx *c, uint32_t mcard, uint32_t cfg_blocks, uint32_t cfg_save_size,
                       uint32_t cfg_load_cb, uint32_t cfg_save_cb, uint32_t cfg_desc_cb,
                       uint32_t cfg_user, uint32_t cfg_nslots);
static void mcard_set_state(kr_ctx *c, uint32_t mcard, uint32_t state);
static uint32_t mcard_get_buf_size(kr_ctx *c, uint32_t mcard);
static uint32_t mcard_open(kr_ctx *c, uint32_t mcard, int32_t slot, uint32_t buf);
static void mcard_close(kr_ctx *c, uint32_t mcard);
static uint32_t mcard_step(kr_ctx *c, uint32_t mcard, uint32_t cmd, uint32_t slot_idx);
static uint32_t mcard_probe_slot(kr_ctx *c, uint32_t slot, uint32_t check_free);

static uint32_t mcpsx_translate_err(kr_ctx *c, int32_t err);
static uint32_t mcpsx_map_func(kr_ctx *c, uint32_t fn);
static uint32_t mcpsx_map_stat(kr_ctx *c, int32_t stat);
static uint32_t mcpsx_struct_size(kr_ctx *c);
static void mcpsx_init(kr_ctx *c, uint32_t psx, uint32_t cb, uint32_t ctx);
static void mcpsx_sync_idle(kr_ctx *c, uint32_t psx);
static void mcpsx_open_port(kr_ctx *c, uint32_t psx, uint32_t slot);
static void mcpsx_close_port(kr_ctx *c, uint32_t psx);
static uint32_t mcpsx_finish(kr_ctx *c, uint32_t psx);
static uint32_t mcpsx_poll(kr_ctx *c, uint32_t psx);
static uint32_t mcpsx_dispatch(kr_ctx *c, uint32_t psx);
static uint32_t mcpsx_start_check(kr_ctx *c, uint32_t psx, uint32_t slot);
static uint32_t mcpsx_start_format(kr_ctx *c, uint32_t psx, uint32_t slot);
static uint32_t mcpsx_start_read(kr_ctx *c, uint32_t psx, uint32_t slot, uint32_t name,
                                 uint32_t buf, int32_t off, int32_t len);
static uint32_t mcpsx_start_write(kr_ctx *c, uint32_t psx, uint32_t slot, uint32_t name,
                                  uint32_t buf, int32_t off, int32_t len);
static uint32_t mcpsx_start_create(kr_ctx *c, uint32_t psx, uint32_t slot, uint32_t name, uint32_t blocks);
static uint32_t mcpsx_start_space(kr_ctx *c, uint32_t psx, uint32_t slot);
static uint32_t mcpsx_start_free_blocks(kr_ctx *c, uint32_t psx, uint32_t slot, uint32_t out_ptr);
static uint32_t mcpsx_stub_op10(kr_ctx *c);
static uint32_t mcpsx_get_free_blocks(kr_ctx *c, uint32_t psx);

static int32_t mcgame_checksum(kr_ctx *c, uint32_t data, int32_t len);
static uint32_t mcgame_struct_size(kr_ctx *c);
static void mcgame_init(kr_ctx *c, uint32_t mg, int32_t save_size, uint32_t load_cb,
                        uint32_t save_cb, uint32_t desc_cb, uint32_t user_data);
static uint32_t mcgame_slot_bytes(kr_ctx *c, uint32_t mg);
static uint32_t mcgame_get_seq(kr_ctx *c, uint32_t mg, uint32_t slot_buf);
static uint32_t mcgame_load(kr_ctx *c, uint32_t mg, uint32_t slot_buf, uint32_t merge_only);
static uint32_t mcgame_save(kr_ctx *c, uint32_t mg, uint32_t slot_buf, uint32_t seq);
static void mcgame_describe(kr_ctx *c, uint32_t mg, uint32_t slot_buf);

/* ---- thin helpers for cross-file calls ------------------------------------------------------- */

static uint32_t call_localstr(kr_ctx *c, uint32_t id) {
    c->r[4] = id;
    CALL(FN_LOCALSTR_GET);
    return c->r[0];
}

static uint32_t call_menu_get_mc(kr_ctx *c, uint32_t menu) {
    c->r[4] = menu;
    CALL(FN_MENU_GET_MEMCARD);
    return c->r[0];
}

static void call_menu_sfx(kr_ctx *c, uint32_t id) {
    c->r[4] = id;
    CALL(FN_MENU_PLAY_SOUND);
}

static void call_menu_item(kr_ctx *c, uint32_t menu, int32_t idx, uint32_t str, uint32_t cb) {
    c->r[4] = menu;
    c->r[5] = (uint32_t)idx;
    c->r[6] = str;
    c->r[7] = cb;
    CALL(FN_MENU_ITEM);
}

static void call_menu_process(kr_ctx *c, uint32_t menu, int32_t sel, int32_t first, int32_t count) {
    c->r[4] = menu;
    c->r[5] = (uint32_t)sel;
    c->r[6] = (uint32_t)first;
    c->r[7] = (uint32_t)count;
    CALL(FN_MENU_PROCESS);
}

static void call_menu_push(kr_ctx *c, uint32_t menu, uint32_t fn, int32_t sel, uint32_t pop_fn) {
    c->r[4] = menu;
    c->r[5] = fn;
    c->r[6] = (uint32_t)sel;
    c->r[7] = pop_fn;
    CALL(FN_MENU_PUSH);
}

static void call_menu_pop(kr_ctx *c, uint32_t menu) {
    c->r[4] = menu;
    CALL(FN_MENU_POP);
}

static void call_menu_footer(kr_ctx *c, uint32_t menu, uint32_t str) {
    c->r[4] = menu;
    c->r[5] = str;
    CALL(FN_MENU_DRAW_FOOTER);
}

static void call_menu_flash(kr_ctx *c, uint32_t menu, uint32_t str) {
    c->r[4] = menu;
    c->r[5] = str;
    CALL(FN_MENU_DRAW_FLASH);
}

/* ---- save payload & memcard UI (menu/memcard.c) ---------------------------------------------- */

/* 0x8C0B8F20: mc_save_size() -> 456 */
static uint32_t mc_save_size(kr_ctx *c) {
    ENTER(0x8c0b8f20u);
    return 456u;
}
PORT(8c0b8f20) { c->r[0] = mc_save_size(c); }

/* 0x8C0B8F40: mc_apply_audio_rumble(gt, save_buf) */
static void mc_apply_audio_rumble(kr_ctx *c, uint32_t gt, uint32_t buf) {
    ENTER(0x8c0b8f40u);
    FRAME(16);
    int32_t sfx = *VIEW(int8_t, buf + 0x0Cu);
    *EDIT(int32_t, gt + 0x17DA0u) = sfx;
    c->r[4] = (uint32_t)sfx;
    CALL(FN_SOUND_SET_SFX_VOL);

    int32_t music = *VIEW(int8_t, buf + 0x0Du);
    *EDIT(int32_t, gt + 0x17D9Cu) = music;
    c->r[4] = (uint32_t)music;
    CALL(FN_SOUND_SET_MUSIC_VOL);

    int32_t voice = *VIEW(int8_t, buf + 0x0Eu);
    *EDIT(int32_t, gt + 0x17DA4u) = voice;
    c->r[4] = (uint32_t)voice;
    CALL(FN_SOUND_SET_VOICE_VOL);

    uint32_t rumble_fn = ((*VIEW(int8_t, buf + 0x0Fu) & 3) != 0) ? FN_RUMBLE_ENABLE : FN_RUMBLE_DISABLE;
    for (uint32_t i = 0; i < 4u; i++) {
        c->r[4] = i;
        CALL(rumble_fn);
    }
}
PORT(8c0b8f40) { mc_apply_audio_rumble(c, c->r[4], c->r[5]); }

/* 0x8C0B8FE0: mc_cb_load(mc, save_buf, merge_only) -> 0/1 */
static uint32_t mc_cb_load(kr_ctx *c, uint32_t mc, uint32_t buf, uint32_t merge_only) {
    ENTER(0x8c0b8fe0u);
    FRAME(20);
    c->r[4] = mc;
    CALL(FN_MENU_GET_MC_OWNER);
    uint32_t gt = c->r[0];

    if (*VIEW(uint32_t, buf + 0x14u) != MC_SAVE_MAGIC ||
        *VIEW(uint32_t, buf + 0x00u) != MC_SAVE_VERSION ||
        *VIEW(uint32_t, buf + 0x08u) != *VIEW(uint32_t, buf + 0x1C4u)) {
        return 0u;
    }
    if (merge_only == 0u) {
        mc_apply_audio_rumble(c, gt, buf);
        mc_set_loaded_ver(c, mc, *VIEW(uint32_t, buf + 0x00u));
        mc_set_slot_idx(c, mc, *VIEW(uint32_t, buf + 0x04u));
        c->r[4] = MC_PLAYER_INITIALS;
        c->r[5] = buf + 24u;
        CALL(FN_STRCPY);
        uint32_t cur_gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        *EDIT(int32_t, cur_gt + 0x18120u) = *VIEW(int8_t, buf + 0x11u);
        CALL(FN_KART_GET_SAVE_PTR);
        uint32_t dst = c->r[0];
        CALL(FN_KART_GET_SAVE_SIZE);
        uint32_t sz = c->r[0];
        c->r[4] = dst;
        c->r[5] = buf + 28u;
        c->r[6] = sz;
        CALL(FN_MEMCPY);
        /* Read back the game state after a successful full load. A backup
         * library read alone cannot prove the slot passed validation. */
        if (getenv("KR_LOG_BACKUP")) {
            fprintf(stderr, "mrt: loaded options sfx=%u music=%u voice=%u character=%u\n",
                    *VIEW(uint32_t, gt + 0x17DA0u), *VIEW(uint32_t, gt + 0x17D9Cu),
                    *VIEW(uint32_t, gt + 0x17DA4u), *VIEW(uint32_t, cur_gt + 0x18120u));
        }
    } else {
        c->r[4] = buf + 28u;
        CALL(FN_KART_MERGE_RECORDS);
    }
    return 1u;
}
PORT(8c0b8fe0) { c->r[0] = mc_cb_load(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0B90E0: mc_cb_save(mc, save_buf) -> 452 */
static uint32_t mc_cb_save(kr_ctx *c, uint32_t mc, uint32_t buf) {
    ENTER(0x8c0b90e0u);
    FRAME(20);
    c->r[4] = mc;
    CALL(FN_MENU_GET_MC_OWNER);
    uint32_t gt = c->r[0];

    *EDIT(uint32_t, buf + 0x00u) = MC_SAVE_VERSION;
    *EDIT(uint32_t, buf + 0x04u) = mc_get_slot_idx(c, mc);
    *EDIT(int8_t, buf + 0x0Du) = *VIEW(int8_t, gt + 0x17D9Cu);
    *EDIT(int8_t, buf + 0x0Cu) = *VIEW(int8_t, gt + 0x17DA0u);
    *EDIT(int8_t, buf + 0x0Eu) = *VIEW(int8_t, gt + 0x17DA4u);
    CALL(FN_RUMBLE_GET_MASK);
    *EDIT(int8_t, buf + 0x0Fu) = (int8_t)c->r[0];
    CALL(FN_KART_GET_PERCENT);
    *EDIT(int8_t, buf + 0x10u) = (int8_t)c->r[0];

    c->r[4] = buf + 24u;
    c->r[5] = MC_PLAYER_INITIALS;
    CALL(FN_STRCPY);

    uint32_t cur_gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    *EDIT(int8_t, buf + 0x11u) = *VIEW(int8_t, cur_gt + 0x18120u);

    CALL(FN_KART_GET_SAVE_PTR);
    uint32_t src = c->r[0];
    CALL(FN_KART_GET_SAVE_SIZE);
    uint32_t sz = c->r[0];
    c->r[4] = buf + 28u;
    c->r[5] = src;
    c->r[6] = sz;
    CALL(FN_MEMCPY);

    *EDIT(uint32_t, buf + 0x14u) = MC_SAVE_MAGIC;
    CALL(FN_RAND);
    uint32_t token = c->r[0];
    *EDIT(uint32_t, buf + 0x1C4u) = token;
    *EDIT(uint32_t, buf + 0x08u) = token;
    return 452u;
}
PORT(8c0b90e0) { c->r[0] = mc_cb_save(c, c->r[4], c->r[5]); }

/* 0x8C0B91E0: mc_cb_describe(mc, save_buf) */
static void mc_cb_describe(kr_ctx *c, uint32_t mc, uint32_t buf) {
    ENTER(0x8c0b91e0u);
    FRAME(16);
    uint32_t dst = mc_get_desc_buf(c, mc);
    if (buf != 0u &&
        *VIEW(uint32_t, buf + 0x14u) == MC_SAVE_MAGIC &&
        *VIEW(uint32_t, buf + 0x08u) == *VIEW(uint32_t, buf + 0x1C4u)) {
        int32_t pct = *VIEW(int8_t, buf + 0x10u);
        ON_STACK(12) {
            *EDIT(uint32_t, c->r[15] + 0u) = STR_MC_FMT_DESC;
            *EDIT(uint32_t, c->r[15] + 4u) = buf + 24u;
            *EDIT(int32_t, c->r[15] + 8u) = pct;
            c->r[4] = dst;
            CALL(FN_SPRINTF);
        }
        mc_set_desc_ver(c, mc, *VIEW(uint32_t, buf + 0x00u));
    } else {
        *EDIT(int8_t, dst) = 0;
        mc_set_desc_ver(c, mc, (uint32_t)-1);
    }
}
PORT(8c0b91e0) { mc_cb_describe(c, c->r[4], c->r[5]); }

/* 0x8C0B9280: mc_data_size() -> mcard_struct_size() * 2 + 84 */
static uint32_t mc_data_size(kr_ctx *c) {
    ENTER(0x8c0b9280u);
    FRAME(8);
    uint32_t sz = mcard_struct_size(c);
    return sz * 2u + 84u;
}
PORT(8c0b9280) { c->r[0] = mc_data_size(c); }

/* 0x8C0B92A0: mc_is_open(mc) */
static uint32_t mc_is_open(kr_ctx *c, uint32_t mc) {
    ENTER(0x8c0b92a0u);
    return *VIEW(uint32_t, mc + 0x30u);
}
PORT(8c0b92a0) { c->r[0] = mc_is_open(c, c->r[4]); }

/* 0x8C0B92C0: mc_is_busy(mc) */
static uint32_t mc_is_busy(kr_ctx *c, uint32_t mc) {
    ENTER(0x8c0b92c0u);
    if (*VIEW(uint32_t, mc + 0x08u) == 9u || *VIEW(uint32_t, mc + 0x50u) != 0u) {
        return 1u;
    }
    return 0u;
}
PORT(8c0b92c0) { c->r[0] = mc_is_busy(c, c->r[4]); }

/* 0x8C0B92E0: mc_open_card(mc) */
static void mc_open_card(kr_ctx *c, uint32_t mc) {
    ENTER(0x8c0b92e0u);
    FRAME(44);
    uint32_t st_out = IN_FRAME(0);
    int32_t cur_slot = *VIEW(int32_t, mc + 0x40u);
    if (cur_slot >= 0) {
        *EDIT(uint32_t, mc + 0x30u) = 1u;
        mcard_open(c, *VIEW(uint32_t, mc + 0x00u), cur_slot, *VIEW(uint32_t, mc + 0x04u));
        for (;;) {
            c->r[4] = (uint32_t)*VIEW(int32_t, mc + 0x40u);
            c->r[6] = 0u;
            c->r[7] = st_out;
            CALL(FN_VMU_GET_STATUS);
            if (c->r[0] != 0u) break;
            SPEND(8);
        }
        c->r[4] = (uint32_t)*VIEW(int32_t, mc + 0x40u);
        CALL(FN_VMU_CHECK_CARD);
        for (;;) {
            c->r[4] = (uint32_t)*VIEW(int32_t, mc + 0x40u);
            c->r[6] = 0u;
            c->r[7] = st_out;
            CALL(FN_VMU_GET_STATUS);
            if (c->r[0] != 0u) break;
            SPEND(8);
        }
        *EDIT(uint32_t, mc + 0x08u) = 0u;
        return;
    }

    if (*VIEW(uint32_t, mc + 0x0Cu) == 3u) {
        CALL(FN_VMU_GET_MASK);
        uint32_t mask = c->r[0];
        *EDIT(uint32_t, mc + 0x30u) = 1u;
        *EDIT(uint32_t, mc + 0x08u) = 1u;
        for (int32_t i = 0; i < 8; i++) {
            if ((mask & (1u << (uint32_t)i)) != 0u) {
                uint32_t probe = mcard_probe_slot(c, (uint32_t)i, 1u);
                *EDIT(uint32_t, mc + 0x08u) = probe;
                if (probe == 8u) {
                    mcard_open(c, *VIEW(uint32_t, mc + 0x00u), i, *VIEW(uint32_t, mc + 0x04u));
                    for (;;) {
                        c->r[4] = (uint32_t)i;
                        c->r[6] = 0u;
                        c->r[7] = st_out;
                        CALL(FN_VMU_GET_STATUS);
                        if (c->r[0] != 0u) break;
                        SPEND(8);
                    }
                    *EDIT(int32_t, mc + 0x40u) = i;
                    return;
                }
            }
            if (i < 7) SPEND(36);
        }
        return;
    }

    *EDIT(uint32_t, mc + 0x30u) = 1u;
    int32_t i = 0;
    for (;;) {
        mcard_open(c, *VIEW(uint32_t, mc + 0x00u), i, *VIEW(uint32_t, mc + 0x04u));
        for (;;) {
            c->r[4] = (uint32_t)i;
            c->r[6] = 0u;
            c->r[7] = st_out;
            CALL(FN_VMU_GET_STATUS);
            if (c->r[0] != 0u) break;
            SPEND(8);
        }
        c->r[4] = (uint32_t)i;
        CALL(FN_VMU_CHECK_CARD);
        for (;;) {
            c->r[4] = (uint32_t)i;
            c->r[6] = 0u;
            c->r[7] = st_out;
            CALL(FN_VMU_GET_STATUS);
            if (c->r[0] != 0u) break;
            SPEND(8);
        }
        if (*VIEW(uint32_t, st_out) == 0u) break;
        mcard_close(c, *VIEW(uint32_t, mc + 0x00u));
        i++;
        if (i > 7) break;
        SPEND(35);
    }
    if (i <= 7) {
        *EDIT(int32_t, mc + 0x40u) = i;
    }
    *EDIT(uint32_t, mc + 0x08u) = 0u;
}
PORT(8c0b92e0) { mc_open_card(c, c->r[4]); }

/* 0x8C0B9480: mc_close_card(mc) */
static void mc_close_card(kr_ctx *c, uint32_t mc) {
    ENTER(0x8c0b9480u);
    FRAME(12);
    mcard_close(c, *VIEW(uint32_t, mc + 0x00u));
    *EDIT(uint32_t, mc + 0x30u) = 0u;
}
PORT(8c0b9480) { mc_close_card(c, c->r[4]); }

/* 0x8C0B94C0: mc_reset_state(mc) */
static void mc_reset_state(kr_ctx *c, uint32_t mc) {
    ENTER(0x8c0b94c0u);
    *EDIT(uint32_t, mc + 0x08u) = 0u;
    *EDIT(uint32_t, mc + 0x0Cu) = 0u;
    *EDIT(int32_t, mc + 0x38u) = -1;
    *EDIT(int32_t, mc + 0x3Cu) = -1;
    *EDIT(int32_t, mc + 0x40u) = -1;
    *EDIT(uint32_t, mc + 0x44u) = 0u;
}
PORT(8c0b94c0) { mc_reset_state(c, c->r[4]); }

/* 0x8C0B9540: mc_initialize(mc, gt) */
static void mc_initialize(kr_ctx *c, uint32_t mc, uint32_t gt) {
    ENTER(0x8c0b9540u);
    FRAME(24);
    uint32_t save_sz = mc_save_size(c);
    if (mc == 0u) {
        CALL(FN_ASSERT_MENU);
        return;
    }
    uint32_t mcard_ptr = mc + 84u;
    ON_STACK(40) {
        *EDIT(uint32_t, c->r[15] + 0x00u) = 3u;
        *EDIT(uint32_t, c->r[15] + 0x04u) = 1u;
        *EDIT(uint32_t, c->r[15] + 0x08u) = MC_GAME_CONFIG_B;
        *EDIT(uint32_t, c->r[15] + 0x0Cu) = MC_GAME_CONFIG_A;
        *EDIT(uint32_t, c->r[15] + 0x10u) = save_sz;
        *EDIT(uint32_t, c->r[15] + 0x14u) = 0x8C0B8FE0u;
        *EDIT(uint32_t, c->r[15] + 0x18u) = 0x8C0B90E0u;
        *EDIT(uint32_t, c->r[15] + 0x1Cu) = 0x8C0B91E0u;
        *EDIT(uint32_t, c->r[15] + 0x20u) = mc;
        *EDIT(uint32_t, c->r[15] + 0x24u) = 3u;
        mcard_init(c, mcard_ptr, 3u, save_sz, 0x8C0B8FE0u, 0x8C0B90E0u, 0x8C0B91E0u, mc, 3u);
    }
    *EDIT(uint32_t, mc + 0x4Cu) = gt;
    *EDIT(uint32_t, mc + 0x00u) = mcard_ptr;
    *EDIT(uint32_t, mc + 0x04u) = 0u;
    *EDIT(uint32_t, mc + 0x30u) = 0u;
    *EDIT(uint32_t, mc + 0x50u) = 0u;
    mc_reset_state(c, mc);
}
PORT(8c0b9540) { mc_initialize(c, c->r[4], c->r[5]); }

/* 0x8C0B9620: mc_buffer_size(mc) */
static uint32_t mc_buffer_size(kr_ctx *c, uint32_t mc) {
    ENTER(0x8c0b9620u);
    FRAME(12);
    if (mc == 0u || *VIEW(uint32_t, mc + 0x00u) == 0u) {
        CALL(FN_ASSERT_MENU);
    }
    if (mc != 0u && *VIEW(uint32_t, mc + 0x00u) != 0u) {
        return mcard_get_buf_size(c, *VIEW(uint32_t, mc + 0x00u));
    }
    return 0u;
}
PORT(8c0b9620) { c->r[0] = mc_buffer_size(c, c->r[4]); }

/* 0x8C0B9680: mc_set_buffer(mc, buf) */
static void mc_set_buffer(kr_ctx *c, uint32_t mc, uint32_t buf) {
    ENTER(0x8c0b9680u);
    FRAME(24);
    if (mc == 0u || buf == 0u) {
        CALL(FN_ASSERT_MENU);
    }
    if (mc != 0u && buf != 0u) {
        *EDIT(uint32_t, mc + 0x04u) = buf;
    }
}
PORT(8c0b9680) { mc_set_buffer(c, c->r[4], c->r[5]); }

/* 0x8C0B9720..0x8C0B9800: simple accessors on mc struct */
static uint32_t mc_get_desc_buf(kr_ctx *c, uint32_t mc) {
    ENTER(0x8c0b9720u);
    return mc + 16u;
}
PORT(8c0b9720) { c->r[0] = mc_get_desc_buf(c, c->r[4]); }

static uint32_t mc_get_owner(kr_ctx *c, uint32_t mc) {
    ENTER(0x8c0b9740u);
    return *VIEW(uint32_t, mc + 0x4Cu);
}
PORT(8c0b9740) { c->r[0] = mc_get_owner(c, c->r[4]); }

static void mc_set_loaded_ver(kr_ctx *c, uint32_t mc, uint32_t v) {
    ENTER(0x8c0b9780u);
    *EDIT(uint32_t, mc + 0x3Cu) = v;
}
PORT(8c0b9780) { mc_set_loaded_ver(c, c->r[4], c->r[5]); }

static uint32_t mc_get_slot_idx(kr_ctx *c, uint32_t mc) {
    ENTER(0x8c0b97a0u);
    return *VIEW(uint32_t, mc + 0x38u);
}
PORT(8c0b97a0) { c->r[0] = mc_get_slot_idx(c, c->r[4]); }

static void mc_set_slot_idx(kr_ctx *c, uint32_t mc, uint32_t v) {
    ENTER(0x8c0b97c0u);
    *EDIT(uint32_t, mc + 0x38u) = v;
}
PORT(8c0b97c0) { mc_set_slot_idx(c, c->r[4], c->r[5]); }

static void mc_set_desc_ver(kr_ctx *c, uint32_t mc, uint32_t v) {
    ENTER(0x8c0b97e0u);
    *EDIT(uint32_t, mc + 0x34u) = v;
}
PORT(8c0b97e0) { mc_set_desc_ver(c, c->r[4], c->r[5]); }

static void mc_set_port_slot(kr_ctx *c, uint32_t mc, uint32_t v) {
    ENTER(0x8c0b9800u);
    *EDIT(uint32_t, mc + 0x40u) = v;
}
PORT(8c0b9800) { mc_set_port_slot(c, c->r[4], c->r[5]); }

/* 0x8C0B9820: mc_finish_to_select(menu) */
static void mc_finish_to_select(kr_ctx *c, uint32_t menu) {
    ENTER(0x8c0b9820u);
    FRAME(12);
    uint32_t mc = call_menu_get_mc(c, menu);
    mc_close_card(c, mc);
    c->r[4] = menu;
    CALL(FN_MENU_GOTO_SELECT);
}
PORT(8c0b9820) { mc_finish_to_select(c, c->r[4]); }

/* 0x8C0B9860: mc_finish_after_load(menu) */
static void mc_finish_after_load(kr_ctx *c, uint32_t menu) {
    ENTER(0x8c0b9860u);
    FRAME(12);
    uint32_t mc = call_menu_get_mc(c, menu);
    mc_close_card(c, mc);
    c->r[4] = menu;
    CALL(FN_MENU_GOTO_AFTER_LOAD);
}
PORT(8c0b9860) { mc_finish_after_load(c, c->r[4]); }

/* 0x8C0B98A0: mc_item_continue_without_save(menu, idx, cmd) */
static void mc_item_continue_without_save(kr_ctx *c, uint32_t menu, uint32_t cmd) {
    ENTER(0x8c0b98a0u);
    FRAME(12);
    if ((cmd - 7u) <= 1u) {
        call_menu_sfx(c, 3u);
        mc_finish_to_select(c, menu);
    }
}
PORT(8c0b98a0) { mc_item_continue_without_save(c, c->r[4], c->r[6]); }

/* 0x8C0B98E0: mc_flush_and_close(mc) */
static void mc_flush_and_close(kr_ctx *c, uint32_t mc) {
    ENTER(0x8c0b98e0u);
    FRAME(32);
    uint32_t mcard = *VIEW(uint32_t, mc + 0x00u);
    for (;;) {
        int32_t countdown = *VIEW(int32_t, mc + 0x50u);
        if (countdown > 1) {
            if (countdown == 11) {
                mcard_step(c, *VIEW(uint32_t, mc + 0x00u), 6u, *VIEW(uint32_t, mc + 0x48u));
            }
            *EDIT(int32_t, mc + 0x50u) = *VIEW(int32_t, mc + 0x50u) - 1;
            SPEND(16);
            continue;
        }
        uint32_t res_flag = *VIEW(uint32_t, mc + 0x44u);
        if (res_flag == 1u || res_flag == 2u) break;
        uint32_t prev = *VIEW(uint32_t, mc + 0x08u);
        uint32_t cur = mcard_step(c, mcard, 1u, 0u);
        *EDIT(uint32_t, mc + 0x08u) = cur;
        if (cur == 10u) break;
        if (cur != 9u && prev == 9u) break;
        SPEND(43);
    }
    mc_close_card(c, mc);
}
PORT(8c0b98e0) { mc_flush_and_close(c, c->r[4]); }

/* 0x8C0B9980: mc_item_confirm_overwrite(menu, idx, cmd) */
static void mc_item_confirm_overwrite(kr_ctx *c, uint32_t menu, uint32_t cmd) {
    ENTER(0x8c0b9980u);
    FRAME(12);
    if ((cmd - 7u) <= 1u) {
        uint32_t mc = call_menu_get_mc(c, menu);
        *EDIT(uint32_t, mc + 0x38u) = *VIEW(uint32_t, mc + 0x48u);
        *EDIT(int32_t, mc + 0x50u) = 11;
        call_menu_pop(c, menu);
        call_menu_sfx(c, 3u);
    }
}
PORT(8c0b9980) { mc_item_confirm_overwrite(c, c->r[4], c->r[6]); }

/* 0x8C0B99E0: mc_menu_overwrite_confirm(menu, sel) */
static void mc_menu_overwrite_confirm(kr_ctx *c, uint32_t menu, int32_t sel) {
    ENTER(0x8c0b99e0u);
    FRAME(28);
    call_menu_footer(c, menu, call_localstr(c, 13u));
    call_menu_item(c, menu, 0, call_localstr(c, 14u), 0x8C0B9980u);
    call_menu_item(c, menu, 1, call_localstr(c, 12u), FN_MENU_ITEM_BACK);
    if (sel < 0) sel = 1;
    call_menu_process(c, menu, sel, 0, 2);
}
PORT(8c0b99e0) { mc_menu_overwrite_confirm(c, c->r[4], (int32_t)c->r[5]); }

/* 0x8C0B9A80: mc_item_save_overwrite(menu, idx, cmd) */
static void mc_item_save_overwrite(kr_ctx *c, uint32_t menu, uint32_t slot, uint32_t cmd) {
    ENTER(0x8c0b9a80u);
    FRAME(20);
    if ((cmd - 7u) <= 1u) {
        uint32_t mc = call_menu_get_mc(c, menu);
        call_menu_sfx(c, 3u);
        *EDIT(uint32_t, mc + 0x48u) = slot;
        call_menu_push(c, menu, 0x8C0B99E0u, -1, 0u);
    }
}
PORT(8c0b9a80) { mc_item_save_overwrite(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0B9AE0: mc_pop_close(menu) */
static void mc_pop_close(kr_ctx *c, uint32_t menu) {
    ENTER(0x8c0b9ae0u);
    FRAME(8);
    uint32_t mc = call_menu_get_mc(c, menu);
    mc_close_card(c, mc);
}
PORT(8c0b9ae0) { mc_pop_close(c, c->r[4]); }

/* 0x8C0B9B20: mc_item_save_empty(menu, idx, cmd) */
static void mc_item_save_empty(kr_ctx *c, uint32_t menu, uint32_t slot, uint32_t cmd) {
    ENTER(0x8c0b9b20u);
    FRAME(16);
    if ((cmd - 7u) <= 1u) {
        uint32_t mc = call_menu_get_mc(c, menu);
        *EDIT(uint32_t, mc + 0x48u) = slot;
        *EDIT(uint32_t, mc + 0x38u) = slot;
        call_menu_sfx(c, 3u);
        *EDIT(int32_t, mc + 0x50u) = 11;
    }
}
PORT(8c0b9b20) { mc_item_save_empty(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0B9B80: mc_item_load_slot(menu, idx, cmd) */
static void mc_item_load_slot(kr_ctx *c, uint32_t menu, uint32_t slot, uint32_t cmd) {
    ENTER(0x8c0b9b80u);
    FRAME(20);
    if ((cmd - 7u) <= 1u) {
        uint32_t mc = call_menu_get_mc(c, menu);
        call_menu_sfx(c, 3u);
        uint32_t res = mcard_step(c, *VIEW(uint32_t, mc + 0x00u), 5u, slot);
        if (res == 11u) {
            mc_finish_after_load(c, menu);
        }
    }
}
PORT(8c0b9b80) { mc_item_load_slot(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0B9BE0: mc_item_highscores_input(menu, idx, cmd) */
static void mc_item_highscores_input(kr_ctx *c, uint32_t menu, uint32_t cmd) {
    ENTER(0x8c0b9be0u);
    FRAME(20);
    if ((cmd - 7u) <= 1u) {
        call_menu_sfx(c, 3u);
        call_menu_pop(c, menu);
        call_menu_pop(c, menu);
    }
    if (cmd == 4u) {
        CALL(FN_HIGHSCORE_PREV);
    }
    if (cmd == 5u) {
        CALL(FN_HIGHSCORE_NEXT);
    }
    if (cmd == 6u) {
        call_menu_pop(c, menu);
    }
}
PORT(8c0b9be0) { mc_item_highscores_input(c, c->r[4], c->r[6]); }

/* 0x8C0B9C60: mc_menu_highscores(menu, sel) */
static void mc_menu_highscores(kr_ctx *c, uint32_t menu, int32_t sel) {
    ENTER(0x8c0b9c60u);
    FRAME(20);
    call_menu_item(c, menu, 0, call_localstr(c, 135u), 0x8C0B9BE0u);
    c->r[4] = 2u;
    CALL(FN_HIGHSCORE_SET_MODE);
    CALL(FN_HIGHSCORE_DRAW);
    call_menu_process(c, menu, sel, 0, 1);
}
PORT(8c0b9c60) { mc_menu_highscores(c, c->r[4], (int32_t)c->r[5]); }

/* 0x8C0B9CE0: mc_item_load_highscores(menu, idx, cmd) */
static void mc_item_load_highscores(kr_ctx *c, uint32_t menu, uint32_t slot, uint32_t cmd) {
    ENTER(0x8c0b9ce0u);
    FRAME(28);
    if ((cmd - 7u) <= 1u) {
        uint32_t mc = call_menu_get_mc(c, menu);
        call_menu_sfx(c, 3u);
        if (slot == 3u) {
            CALL(FN_MENU_RESET_STATS);
            uint32_t mcard = *VIEW(uint32_t, mc + 0x00u);
            uint32_t r0 = mcard_step(c, mcard, 7u, 0u);
            uint32_t r1 = mcard_step(c, mcard, 7u, 1u);
            uint32_t r2 = mcard_step(c, mcard, 7u, 2u);
            if (r0 == 11u || r1 == 11u || r2 == 11u) {
                call_menu_push(c, menu, 0x8C0B9C60u, 0, 0u);
            }
        } else {
            uint32_t res = mcard_step(c, *VIEW(uint32_t, mc + 0x00u), 5u, slot);
            if (res == 11u) {
                call_menu_push(c, menu, 0x8C0B9C60u, 0, 0u);
            }
        }
    }
}
PORT(8c0b9ce0) { mc_item_load_highscores(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0B9E80: mc_item_empty_buzz(menu, idx, cmd) */
static void mc_item_empty_buzz(kr_ctx *c, uint32_t cmd) {
    ENTER(0x8c0b9e80u);
    FRAME(8);
    if ((cmd - 7u) <= 1u) {
        call_menu_sfx(c, 6u);
    }
}
PORT(8c0b9e80) { mc_item_empty_buzz(c, c->r[6]); }

/* 0x8C0B9EC0: mc_menu_load_or_new(menu, sel) */
static void mc_menu_load_or_new(kr_ctx *c, uint32_t menu, int32_t sel) {
    ENTER(0x8c0b9ec0u);
    FRAME(44);
    uint32_t mc = call_menu_get_mc(c, menu);
    uint32_t mcard = *VIEW(uint32_t, mc + 0x00u);
    uint32_t mode = *VIEW(uint32_t, mc + 0x0Cu);
    if (menu == 0u || mc == 0u || mcard == 0u) {
        CALL(FN_ASSERT_MENU);
    }
    if ((mode - 1u) > 2u) {
        CALL(FN_ASSERT_MENU);
    }

    if (mode == 3u) {
        CALL(FN_VMU_GET_MASK);
        if (*VIEW(uint32_t, mc + 0x48u) != c->r[0]) {
            CALL(FN_VMU_GET_MASK);
            *EDIT(uint32_t, mc + 0x48u) = c->r[0];
            mc_open_card(c, mc);
        }
        if (*VIEW(int32_t, mc + 0x40u) >= 0) {
            mc_finish_to_select(c, menu);
            return;
        }
        uint32_t st = *VIEW(uint32_t, mc + 0x08u);
        uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        if (st == 1u) {
            c->r[4] = gt; c->r[5] = 32u; c->r[6] = call_localstr(c, 33u); c->r[7] = 2u;
            CALL(FN_MENU_DRAW_CENTERED);
        } else if (st == 6u) {
            c->r[4] = gt; c->r[5] = 32u; c->r[6] = call_localstr(c, 35u); c->r[7] = 2u;
            CALL(FN_MENU_DRAW_CENTERED);
        } else if (st == 3u) {
            c->r[4] = gt; c->r[5] = 32u; c->r[6] = call_localstr(c, 52u); c->r[7] = 2u;
            CALL(FN_MENU_DRAW_CENTERED);
        } else if (st == 2u) {
            c->r[4] = gt; c->r[5] = 32u; c->r[6] = call_localstr(c, 30u); c->r[7] = 2u;
            CALL(FN_MENU_DRAW_CENTERED);
        }
        call_menu_item(c, menu, 0, call_localstr(c, 57u), 0u);
        call_menu_item(c, menu, 1, call_localstr(c, 93u), 0x8C0B98A0u);
        call_menu_item(c, menu, 2, call_localstr(c, 94u), FN_MENU_ITEM_BACK);
        call_menu_process(c, menu, (sel > 0) ? sel : 1, 1, 3);
        return;
    }

    uint32_t st = mcard_step(c, mcard, 1u, 0u);
    if (st != *VIEW(uint32_t, mc + 0x08u)) {
        *EDIT(uint32_t, mc + 0x08u) = st;
        sel = -1;
    }
    switch (st) {
    case 1u:
        if (mode == 3u) {
            mc_finish_to_select(c, menu);
            return;
        }
        c->r[4] = menu;
        c->r[6] = 7u;
        CALL(FN_MENU_ITEM_BACK);
        return;
    case 2u:
    case 3u:
    case 6u: {
        uint32_t str_id = (st == 2u) ? 30u : (st == 3u) ? 52u : 35u;
        call_menu_footer(c, menu, call_localstr(c, str_id));
        if (mode == 3u) {
            call_menu_item(c, menu, 0, call_localstr(c, 37u), 0x8C0B98A0u);
        } else {
            call_menu_item(c, menu, 0, call_localstr(c, 12u), FN_MENU_ITEM_BACK);
        }
        call_menu_process(c, menu, (sel < 0) ? 0 : sel, 0, 1);
        return;
    }
    case 5u:
        call_menu_footer(c, menu, call_localstr(c, 28u));
        return;
    case 7u:
        call_menu_footer(c, menu, call_localstr(c, 34u));
        if (mode == 3u) {
            call_menu_item(c, menu, 0, call_localstr(c, 37u), 0x8C0B98A0u);
        } else {
            call_menu_item(c, menu, 0, call_localstr(c, 12u), FN_MENU_ITEM_BACK);
        }
        call_menu_process(c, menu, (sel < 0) ? 0 : sel, 0, 1);
        return;
    case 8u:
        if (mode != 2u) {
            mc_finish_to_select(c, menu);
            return;
        }
        {
            int32_t item = 0;
            uint32_t desc_buf = mc + 16u;
            for (int32_t s = 0; s < 3; s++) {
                uint32_t r = mcard_step(c, mcard, 3u, (uint32_t)s);
                if (r != *VIEW(uint32_t, mc + 0x08u)) {
                    call_menu_item(c, menu, item++, call_localstr(c, 16u), 0u);
                } else if (*VIEW(int8_t, desc_buf) != 0) {
                    c->r[4] = desc_buf;
                    CALL(FN_STRLEN);
                    if (c->r[0] > 31u) {
                        CALL(FN_ASSERT_MENU);
                    }
                    CALL(FN_HIGHSCORE_GET_MODE);
                    if (c->r[0] == 0u) {
                        call_menu_item(c, menu, item++, desc_buf, 0x8C0B9B80u);
                    } else {
                        call_menu_item(c, menu, item++, desc_buf, 0x8C0B9CE0u);
                    }
                } else {
                    call_menu_item(c, menu, item++, call_localstr(c, 15u), 0x8C0B9E80u);
                }
                if (s < 2) SPEND(103);
            }
            CALL(FN_HIGHSCORE_GET_MODE);
            if (c->r[0] != 0u) {
                call_menu_item(c, menu, item++, call_localstr(c, 55u), 0x8C0B9CE0u);
            }
            call_menu_footer(c, menu, call_localstr(c, 18u));
            call_menu_item(c, menu, item, call_localstr(c, 12u), FN_MENU_ITEM_BACK);
            call_menu_process(c, menu, (sel < 0) ? 0 : sel, 0, item + 1);
        }
        return;
    default:
        CALL(FN_ASSERT_MENU);
        call_menu_item(c, menu, 0, call_localstr(c, 12u), FN_MENU_ITEM_BACK);
        call_menu_process(c, menu, 0, 0, 1);
        return;
    }
}
PORT(8c0b9ec0) { mc_menu_load_or_new(c, c->r[4], (int32_t)c->r[5]); }

/* 0x8C0BA480: mc_item_select_action(menu, is_load, cmd) */
static void mc_item_select_action(kr_ctx *c, uint32_t menu, uint32_t is_load, uint32_t cmd) {
    ENTER(0x8c0ba480u);
    FRAME(24);
    if (menu == 0u) {
        CALL(FN_ASSERT_MENU);
    }
    if ((cmd - 7u) > 1u) return;

    uint32_t mc = call_menu_get_mc(c, menu);
    if (is_load > 1u) {
        CALL(FN_ASSERT_MCARD);
    }
    call_menu_sfx(c, 3u);
    *EDIT(uint32_t, mc + 0x0Cu) = is_load ? 2u : 3u;
    mc_open_card(c, mc);

    CALL(FN_HIGHSCORE_GET_MODE);
    if (c->r[0] != 0u) {
        call_menu_push(c, menu, 0x8C0B9EC0u, 0, 0x8C0B9AE0u);
        c->r[4] = menu;
        CALL(FN_MENU_GET_PARAM);
        c->r[4] = menu;
        c->r[5] = c->r[0] - 12u;
        CALL(FN_MENU_SET_PARAM);
    } else if (*VIEW(uint32_t, mc + 0x0Cu) == 3u && *VIEW(int32_t, mc + 0x40u) >= 0) {
        mc_finish_to_select(c, menu);
    } else {
        *EDIT(uint32_t, mc + 0x48u) = 0x8FFFFFFFu;
        call_menu_push(c, menu, 0x8C0B9EC0u, 0, 0x8C0B9AE0u);
        c->r[4] = menu;
        CALL(FN_MENU_GET_PARAM);
        c->r[4] = menu;
        c->r[5] = c->r[0] - 40u;
        CALL(FN_MENU_SET_PARAM);
    }
    mc_reset_state(c, mc);
    *EDIT(uint32_t, mc + 0x0Cu) = is_load ? 2u : 3u;
}
PORT(8c0ba480) { mc_item_select_action(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0BA600: mc_menu_save(menu, sel) */
static void mc_menu_save(kr_ctx *c, uint32_t menu, int32_t sel) {
    ENTER(0x8c0ba600u);
    FRAME(48);
    uint32_t mc = call_menu_get_mc(c, menu);
    uint32_t mcard = *VIEW(uint32_t, mc + 0x00u);
    if (menu == 0u || mc == 0u || mcard == 0u) {
        CALL(FN_ASSERT_MENU);
    }

    int32_t countdown = *VIEW(int32_t, mc + 0x50u);
    if (countdown > 1) {
        if (countdown == 11) {
            mcard_step(c, *VIEW(uint32_t, mc + 0x00u), 6u, *VIEW(uint32_t, mc + 0x48u));
        }
        *EDIT(int32_t, mc + 0x50u) = *VIEW(int32_t, mc + 0x50u) - 1;
        call_menu_flash(c, menu, call_localstr(c, 50u));
        *EDIT(uint32_t, MC_MENU_ACTIVE_FLAG) = *VIEW(uint32_t, MC_FRAME_CLOCK) + 60u;
        return;
    }

    uint32_t res_flag = *VIEW(uint32_t, mc + 0x44u);
    if (res_flag == 1u) {
        *EDIT(uint32_t, MC_MENU_ACTIVE_FLAG) = *VIEW(uint32_t, MC_FRAME_CLOCK) + 30u;
        call_menu_footer(c, menu, call_localstr(c, 49u));
        call_menu_item(c, menu, 0, call_localstr(c, 37u), FN_MENU_ITEM_BACK_CLR);
        call_menu_process(c, menu, 0, 0, 1);
        *EDIT(int32_t, mc + 0x50u) = 0;
        return;
    }
    if (res_flag == 2u) {
        *EDIT(uint32_t, MC_MENU_ACTIVE_FLAG) = *VIEW(uint32_t, MC_FRAME_CLOCK) + 30u;
        mcard_step(c, mcard, 1u, 0u);
        call_menu_footer(c, menu, call_localstr(c, 19u));
        call_menu_item(c, menu, 0, call_localstr(c, 37u), FN_MENU_ITEM_BACK_CLR);
        call_menu_process(c, menu, 0, 0, 1);
        *EDIT(int32_t, mc + 0x50u) = 0;
        return;
    }

    uint32_t prev = *VIEW(uint32_t, mc + 0x08u);
    uint32_t st = mcard_step(c, mcard, 1u, 0u);
    *EDIT(uint32_t, mc + 0x08u) = st;
    if (prev == 9u && (st - 9u) > 1u) {
        call_menu_sfx(c, 6u);
        *EDIT(uint32_t, mc + 0x44u) = 2u;
        *EDIT(int32_t, mc + 0x50u) = 0;
    }

    switch (st) {
    case 1u:
        c->r[4] = menu;
        c->r[6] = 7u;
        CALL(FN_MENU_ITEM_BACK);
        return;
    case 2u:
    case 3u: {
        uint32_t str_id = (st == 2u) ? 30u : 52u;
        call_menu_footer(c, menu, call_localstr(c, str_id));
        call_menu_item(c, menu, 0, call_localstr(c, 12u), FN_MENU_ITEM_BACK);
        call_menu_process(c, menu, (sel < 0) ? 0 : sel, 0, 1);
        return;
    }
    case 4u:
        call_menu_footer(c, menu, call_localstr(c, 29u));
        *EDIT(uint32_t, MC_MENU_ACTIVE_FLAG) = *VIEW(uint32_t, MC_FRAME_CLOCK) + 30u;
        return;
    case 5u:
        *EDIT(uint32_t, mc + 0x44u) = 0u;
        call_menu_footer(c, menu, call_localstr(c, 28u));
        return;
    case 6u:
        call_menu_item(c, menu, 0, call_localstr(c, 36u), 0u);
        call_menu_item(c, menu, 1, call_localstr(c, 93u), FN_MENU_ITEM_BACK);
        call_menu_item(c, menu, 2, call_localstr(c, 94u), FN_MENU_ITEM_BACK);
        call_menu_process(c, menu, (sel > 0) ? sel : 1, 1, 3);
        return;
    case 7u:
        for (int32_t i = 0; i < 3; i++) {
            call_menu_item(c, menu, i, call_localstr(c, 15u), 0x8C0B9B20u);
            if (i < 2) SPEND(16);
        }
        call_menu_footer(c, menu, call_localstr(c, 17u));
        call_menu_item(c, menu, 3, call_localstr(c, 12u), FN_MENU_ITEM_BACK);
        call_menu_process(c, menu, (sel < 0) ? 0 : sel, 0, 4);
        return;
    case 8u: {
        int32_t item = 0;
        uint32_t desc_buf = mc + 16u;
        for (int32_t s = 0; s < 3; s++) {
            uint32_t r = mcard_step(c, mcard, 3u, (uint32_t)s);
            if (r != *VIEW(uint32_t, mc + 0x08u)) {
                call_menu_item(c, menu, item++, call_localstr(c, 16u), 0u);
            } else if (*VIEW(int8_t, desc_buf) != 0) {
                c->r[4] = desc_buf;
                CALL(FN_STRLEN);
                if (c->r[0] > 31u) {
                    CALL(FN_ASSERT_MENU);
                }
                call_menu_item(c, menu, item++, desc_buf, 0x8C0B9A80u);
            } else {
                call_menu_item(c, menu, item++, call_localstr(c, 15u), 0x8C0B9B20u);
            }
            if (s < 2) SPEND(77);
        }
        call_menu_footer(c, menu, call_localstr(c, 17u));
        call_menu_item(c, menu, item, call_localstr(c, 12u), FN_MENU_ITEM_BACK);
        call_menu_process(c, menu, (sel < 0) ? 0 : sel, 0, item + 1);
        return;
    }
    case 10u:
        *EDIT(uint32_t, mc + 0x44u) = 1u;
        *EDIT(uint32_t, MC_MENU_ACTIVE_FLAG) = *VIEW(uint32_t, MC_FRAME_CLOCK) + 30u;
        /* fall through */
    case 9u:
        call_menu_flash(c, menu, call_localstr(c, 50u));
        *EDIT(uint32_t, MC_MENU_ACTIVE_FLAG) = *VIEW(uint32_t, MC_FRAME_CLOCK) + 30u;
        return;
    default:
        if (*VIEW(uint32_t, mc + 0x44u) == 0u) {
            call_menu_sfx(c, 6u);
            *EDIT(uint32_t, mc + 0x44u) = 2u;
        }
        call_menu_footer(c, menu, call_localstr(c, 19u));
        call_menu_item(c, menu, 0, call_localstr(c, 12u), FN_MENU_ITEM_BACK);
        call_menu_process(c, menu, 0, 0, 1);
        return;
    }
}
PORT(8c0ba600) { mc_menu_save(c, c->r[4], (int32_t)c->r[5]); }

/* 0x8C0BAB00: mc_item_save_action(menu, idx, cmd) */
static void mc_item_save_action(kr_ctx *c, uint32_t menu, uint32_t cmd) {
    ENTER(0x8c0bab00u);
    FRAME(16);
    if (menu == 0u) {
        CALL(FN_ASSERT_MENU);
    }
    if ((cmd - 7u) <= 1u) {
        uint32_t mc = call_menu_get_mc(c, menu);
        call_menu_sfx(c, 3u);
        mc_open_card(c, mc);
        call_menu_push(c, menu, 0x8C0BA600u, 0, 0x8C0B9AE0u);
        *EDIT(uint32_t, mc + 0x44u) = 0u;
    }
}
PORT(8c0bab00) { mc_item_save_action(c, c->r[4], c->r[6]); }

/* ---- high-level mcard state machine (mcard/mcard.c) ------------------------------------------ */

/* 0x8C0BABA0: mcard_struct_size() -> mcgame + mcpsx + 48 */
static uint32_t mcard_struct_size(kr_ctx *c) {
    ENTER(0x8c0baba0u);
    FRAME(12);
    uint32_t sz = mcgame_struct_size(c) + mcpsx_struct_size(c) + 48u;
    if ((sz & 3u) != 0u) {
        CALL(FN_ASSERT_MCARD);
    }
    return sz;
}
PORT(8c0baba0) { c->r[0] = mcard_struct_size(c); }

/* 0x8C0BAC00: mcard_init(mcard, cfg_on_stack) */
static void mcard_init(kr_ctx *c, uint32_t mcard, uint32_t cfg_blocks, uint32_t cfg_save_size,
                       uint32_t cfg_load_cb, uint32_t cfg_save_cb, uint32_t cfg_desc_cb,
                       uint32_t cfg_user, uint32_t cfg_nslots) {
    ENTER(0x8c0bac00u);
    FRAME(32);
    if (mcard == 0u) {
        CALL(FN_ASSERT_MCARD);
    }
    uint32_t mg_sz = mcgame_struct_size(c);
    for (uint32_t off = 0u; off <= 0x2Cu; off += 4u) {
        *EDIT(uint32_t, mcard + off) = 0u;
    }
    *EDIT(int32_t, mcard + 0x04u) = -1;
    *EDIT(uint32_t, mcard + 0x08u) = 6u;
    *EDIT(uint32_t, mcard + 0x0Cu) = 1u;
    *EDIT(uint32_t, mcard + 0x10u) = cfg_nslots;
    uint32_t mg_ptr = mcard + 48u;
    uint32_t psx_ptr = mg_ptr + mg_sz;
    *EDIT(uint32_t, mcard + 0x28u) = mg_ptr;
    *EDIT(uint32_t, mcard + 0x20u) = cfg_blocks;
    *EDIT(uint32_t, mcard + 0x24u) = psx_ptr;
    *EDIT(uint32_t, IN_FRAME(0)) = cfg_desc_cb;
    *EDIT(uint32_t, IN_FRAME(4)) = cfg_user;
    mcgame_init(c, mg_ptr, (int32_t)cfg_save_size, cfg_load_cb, cfg_save_cb, cfg_desc_cb, cfg_user);
    mcpsx_init(c, psx_ptr, 0x8C0BAD00u, mcard);
    *EDIT(uint32_t, mcard + 0x2Cu) = 0u;
    *EDIT(uint32_t, mcard + 0x00u) |= 1u;
}
PORT(8c0bac00) {
    uint32_t sp = c->r[15];
    mcard_init(c, c->r[4],
               *VIEW(uint32_t, sp + 0x00u),
               *VIEW(uint32_t, sp + 0x10u),
               *VIEW(uint32_t, sp + 0x14u),
               *VIEW(uint32_t, sp + 0x18u),
               *VIEW(uint32_t, sp + 0x1Cu),
               *VIEW(uint32_t, sp + 0x20u),
               *VIEW(uint32_t, sp + 0x24u));
}

/* 0x8C0BACE0: mcard_set_state(mcard, state) */
static void mcard_set_state(kr_ctx *c, uint32_t mcard, uint32_t state) {
    ENTER(0x8c0bace0u);
    *EDIT(uint32_t, mcard + 0x0Cu) = 1u;
    *EDIT(uint32_t, mcard + 0x08u) = state;
}
PORT(8c0bace0) { mcard_set_state(c, c->r[4], c->r[5]); }

/* 0x8C0BAD00: mcard_async_cb(mcard, err) -> 1 if idle else 0 */
static uint32_t mcard_async_cb(kr_ctx *c, uint32_t mcard, uint32_t err) {
    ENTER(0x8c0bad00u);
    FRAME(20);
    if (mcard == 0u) {
        CALL(FN_ASSERT_MCARD);
    }
    uint32_t next_state = *VIEW(uint32_t, mcard + 0x0Cu);
    if (next_state == 1u) {
        return 1u;
    }
    if (err == 1u) {
        mcard_set_state(c, mcard, next_state);
    } else {
        uint32_t entry = MC_ERR_STATE_TABLE + err * 8u;
        if (*VIEW(uint32_t, entry) != err) {
            CALL(FN_ASSERT_MCARD);
        }
        mcard_set_state(c, mcard, *VIEW(uint32_t, entry + 4u));
    }
    return 0u;
}
PORT(8c0bad00) { c->r[0] = mcard_async_cb(c, c->r[4], c->r[5]); }

/* 0x8C0BADA0: mcard_total_bytes(mcard) */
static uint32_t mcard_total_bytes(kr_ctx *c, uint32_t mcard) {
    ENTER(0x8c0bada0u);
    FRAME(20);
    uint32_t slot_bytes = mcgame_slot_bytes(c, *VIEW(uint32_t, mcard + 0x28u));
    int32_t total = *VIEW(int32_t, mcard + 0x10u) * (int32_t)slot_bytes;
    if ((total & 511) != 0) {
        CALL(FN_ASSERT_MCARD);
    }
    int32_t max_bytes = (*VIEW(int32_t, mcard + 0x20u) << 9);
    if (total > max_bytes) {
        CALL(FN_ASSERT_MCARD);
    }
    return (uint32_t)total;
}
PORT(8c0bada0) { c->r[0] = mcard_total_bytes(c, c->r[4]); }

/* 0x8C0BAE20: mcard_slot_offset(mcard, slot_idx) */
static uint32_t mcard_slot_offset(kr_ctx *c, uint32_t mcard, int32_t slot_idx) {
    ENTER(0x8c0bae20u);
    FRAME(16);
    uint32_t slot_bytes = mcgame_slot_bytes(c, *VIEW(uint32_t, mcard + 0x28u));
    uint32_t off = (uint32_t)(slot_idx * (int32_t)slot_bytes);
    if ((off & 511u) != 0u) {
        CALL(FN_ASSERT_MCARD);
    }
    return off;
}
PORT(8c0bae20) { c->r[0] = mcard_slot_offset(c, c->r[4], (int32_t)c->r[5]); }

/* 0x8C0BAE80: mcard_slot_ptr(mcard, slot_idx) */
static uint32_t mcard_slot_ptr(kr_ctx *c, uint32_t mcard, int32_t slot_idx) {
    ENTER(0x8c0bae80u);
    FRAME(12);
    uint32_t off = mcard_slot_offset(c, mcard, slot_idx);
    return *VIEW(uint32_t, mcard + 0x2Cu) + off;
}
PORT(8c0bae80) { c->r[0] = mcard_slot_ptr(c, c->r[4], (int32_t)c->r[5]); }

/* 0x8C0BAEC0: mcard_buf_ptr(mcard) */
static uint32_t mcard_buf_ptr(kr_ctx *c, uint32_t mcard) {
    ENTER(0x8c0baec0u);
    return *VIEW(uint32_t, mcard + 0x2Cu);
}
PORT(8c0baec0) { c->r[0] = mcard_buf_ptr(c, c->r[4]); }

/* 0x8C0BAEE0: mcard_zero_buf(mcard) */
static void mcard_zero_buf(kr_ctx *c, uint32_t mcard) {
    ENTER(0x8c0baee0u);
    FRAME(12);
    uint32_t total = mcard_total_bytes(c, mcard);
    c->r[4] = *VIEW(uint32_t, mcard + 0x2Cu);
    c->r[5] = 0u;
    c->r[6] = total;
    CALL(FN_MEMSET);
}
PORT(8c0baee0) { mcard_zero_buf(c, c->r[4]); }

/* 0x8C0BAF20: mcard_do_check(mcard) */
static void mcard_do_check(kr_ctx *c, uint32_t mcard) {
    ENTER(0x8c0baf20u);
    FRAME(12);
    if (mcpsx_start_check(c, *VIEW(uint32_t, mcard + 0x24u), *VIEW(uint32_t, mcard + 0x04u)) != 0u) {
        *EDIT(uint32_t, mcard + 0x0Cu) = *VIEW(uint32_t, mcard + 0x08u);
    }
}
PORT(8c0baf20) { mcard_do_check(c, c->r[4]); }

/* 0x8C0BAF60: mcard_do_format(mcard, next_state) */
static void mcard_do_format(kr_ctx *c, uint32_t mcard, uint32_t next_state) {
    ENTER(0x8c0baf60u);
    FRAME(16);
    if (mcpsx_start_format(c, *VIEW(uint32_t, mcard + 0x24u), *VIEW(uint32_t, mcard + 0x04u)) != 0u) {
        *EDIT(uint32_t, mcard + 0x0Cu) = next_state;
    }
}
PORT(8c0baf60) { mcard_do_format(c, c->r[4], c->r[5]); }

/* 0x8C0BAFA0: mcard_do_space(mcard, next_state) */
static void mcard_do_space(kr_ctx *c, uint32_t mcard, uint32_t next_state) {
    ENTER(0x8c0bafa0u);
    FRAME(16);
    if (mcpsx_start_space(c, *VIEW(uint32_t, mcard + 0x24u), *VIEW(uint32_t, mcard + 0x04u)) != 0u) {
        *EDIT(uint32_t, mcard + 0x0Cu) = next_state;
    }
}
PORT(8c0bafa0) { mcard_do_space(c, c->r[4], c->r[5]); }

/* 0x8C0BAFE0: mcard_do_free_blocks(mcard, next_state) */
static void mcard_do_free_blocks(kr_ctx *c, uint32_t mcard, uint32_t next_state) {
    ENTER(0x8c0bafe0u);
    FRAME(16);
    if (mcpsx_start_free_blocks(c, *VIEW(uint32_t, mcard + 0x24u),
                                *VIEW(uint32_t, mcard + 0x04u), mcard + 0x1Cu) != 0u) {
        *EDIT(uint32_t, mcard + 0x0Cu) = next_state;
    }
}
PORT(8c0bafe0) { mcard_do_free_blocks(c, c->r[4], c->r[5]); }

/* 0x8C0BB020: mcard_do_read(mcard, next_state) */
static void mcard_do_read(kr_ctx *c, uint32_t mcard, uint32_t next_state) {
    ENTER(0x8c0bb020u);
    FRAME(24);
    uint32_t buf = mcard_buf_ptr(c, mcard);
    uint32_t total = mcard_total_bytes(c, mcard);
    uint32_t ok;
    ON_STACK(8) {
        ok = mcpsx_start_read(c, *VIEW(uint32_t, mcard + 0x24u), *VIEW(uint32_t, mcard + 0x04u),
                              STR_MC_FILENAME, buf, 0, (int32_t)total);
    }
    if (ok != 0u) {
        *EDIT(uint32_t, mcard + 0x0Cu) = next_state;
    }
}
PORT(8c0bb020) { mcard_do_read(c, c->r[4], c->r[5]); }

/* 0x8C0BB0A0: mcard_do_create(mcard, next_state) */
static void mcard_do_create(kr_ctx *c, uint32_t mcard, uint32_t next_state) {
    ENTER(0x8c0bb0a0u);
    FRAME(16);
    if (mcpsx_start_create(c, *VIEW(uint32_t, mcard + 0x24u), *VIEW(uint32_t, mcard + 0x04u),
                           STR_MC_FILENAME, *VIEW(uint32_t, mcard + 0x20u)) != 0u) {
        *EDIT(uint32_t, mcard + 0x0Cu) = next_state;
    }
}
PORT(8c0bb0a0) { mcard_do_create(c, c->r[4], c->r[5]); }

/* 0x8C0BB0E0: mcard_do_write_all(mcard, next_state, slot_idx) */
static void mcard_do_write_all(kr_ctx *c, uint32_t mcard, uint32_t next_state, int32_t slot_idx) {
    ENTER(0x8c0bb0e0u);
    FRAME(28);
    uint32_t buf = mcard_buf_ptr(c, mcard);
    uint32_t total = mcard_total_bytes(c, mcard);
    uint32_t ok;
    ON_STACK(8) {
        ok = mcpsx_start_write(c, *VIEW(uint32_t, mcard + 0x24u), *VIEW(uint32_t, mcard + 0x04u),
                               STR_MC_FILENAME, buf, 0, (int32_t)total);
    }
    if (ok != 0u) {
        uint32_t slot_buf = mcard_slot_ptr(c, mcard, slot_idx);
        *EDIT(uint32_t, mcard + 0x0Cu) = next_state;
        mcard_zero_buf(c, mcard);
        uint32_t seq = mcgame_save(c, *VIEW(uint32_t, mcard + 0x28u), slot_buf,
                                   (uint32_t)*VIEW(uint16_t, mcard + 0x18u));
        *EDIT(uint16_t, mcard + 0x18u) = (uint16_t)seq;
    }
}
PORT(8c0bb0e0) { mcard_do_write_all(c, c->r[4], c->r[5], (int32_t)c->r[6]); }

/* 0x8C0BB180: mcard_do_write_slot(mcard, next_state, slot_idx) */
static void mcard_do_write_slot(kr_ctx *c, uint32_t mcard, uint32_t next_state, int32_t slot_idx) {
    ENTER(0x8c0bb180u);
    FRAME(28);
    uint32_t slot_buf = mcard_slot_ptr(c, mcard, slot_idx);
    uint32_t off = mcard_slot_offset(c, mcard, slot_idx);
    uint32_t slot_bytes = mcgame_slot_bytes(c, *VIEW(uint32_t, mcard + 0x28u));
    uint32_t ok;
    ON_STACK(8) {
        ok = mcpsx_start_write(c, *VIEW(uint32_t, mcard + 0x24u), *VIEW(uint32_t, mcard + 0x04u),
                               STR_MC_FILENAME, slot_buf, (int32_t)off, (int32_t)slot_bytes);
    }
    if (ok != 0u) {
        *EDIT(uint32_t, mcard + 0x0Cu) = next_state;
        uint32_t seq = mcgame_save(c, *VIEW(uint32_t, mcard + 0x28u), slot_buf,
                                   (uint32_t)*VIEW(uint16_t, mcard + 0x18u));
        *EDIT(uint16_t, mcard + 0x18u) = (uint16_t)seq;
    }
}
PORT(8c0bb180) { mcard_do_write_slot(c, c->r[4], c->r[5], (int32_t)c->r[6]); }

/* 0x8C0BB220: mcard_find_newest_slot(mcard) -> slot_idx */
static int32_t mcard_find_newest_slot(kr_ctx *c, uint32_t mcard) {
    ENTER(0x8c0bb220u);
    FRAME(32);
    uint32_t best_seq = 0u;
    int32_t best_slot = 0;
    int32_t nslots = *VIEW(int32_t, mcard + 0x10u);
    if (nslots > 0) {
        for (int32_t i = 0; ; ) {
            uint32_t slot_buf = mcard_slot_ptr(c, mcard, i);
            uint32_t seq = mcgame_get_seq(c, *VIEW(uint32_t, mcard + 0x28u), slot_buf);
            if (seq > best_seq) {
                best_seq = seq;
                best_slot = i;
            }
            i++;
            if (i >= *VIEW(int32_t, mcard + 0x10u)) break;
            SPEND(16);
        }
    }
    if (best_seq == 0u) {
        CALL(FN_ASSERT_MCARD);
    }
    return best_slot;
}
PORT(8c0bb220) { c->r[0] = (uint32_t)mcard_find_newest_slot(c, c->r[4]); }

/* 0x8C0BB2C0: mcard_load_newest_merge(mcard) */
static uint32_t mcard_load_newest_merge(kr_ctx *c, uint32_t mcard) {
    ENTER(0x8c0bb2c0u);
    FRAME(12);
    int32_t slot = mcard_find_newest_slot(c, mcard);
    uint32_t slot_buf = mcard_slot_ptr(c, mcard, slot);
    return mcgame_load(c, *VIEW(uint32_t, mcard + 0x28u), slot_buf, 1u);
}
PORT(8c0bb2c0) { c->r[0] = mcard_load_newest_merge(c, c->r[4]); }

/* 0x8C0BB300: mcard_get_buf_size(mcard) */
static uint32_t mcard_get_buf_size(kr_ctx *c, uint32_t mcard) {
    ENTER(0x8c0bb300u);
    FRAME(12);
    if (mcard == 0u || (*VIEW(uint32_t, mcard + 0x00u) & 1u) == 0u) {
        CALL(FN_ASSERT_MCARD);
    }
    return mcard_total_bytes(c, mcard);
}
PORT(8c0bb300) { c->r[0] = mcard_get_buf_size(c, c->r[4]); }

/* 0x8C0BB360: mcard_open(mcard, slot, buf) */
static uint32_t mcard_open(kr_ctx *c, uint32_t mcard, int32_t slot, uint32_t buf) {
    ENTER(0x8c0bb360u);
    FRAME(20);
    if (mcard == 0u || buf == 0u ||
        (*VIEW(uint32_t, mcard + 0x00u) & 1u) == 0u ||
        (*VIEW(uint32_t, mcard + 0x00u) & 2u) != 0u) {
        CALL(FN_ASSERT_MCARD);
    }
    *EDIT(uint32_t, mcard + 0x08u) = 6u;
    *EDIT(uint32_t, mcard + 0x2Cu) = buf;
    *EDIT(uint32_t, mcard + 0x0Cu) = 1u;
    *EDIT(int32_t, mcard + 0x04u) = slot;
    mcpsx_open_port(c, *VIEW(uint32_t, mcard + 0x24u), (uint32_t)slot);
    *EDIT(uint32_t, mcard + 0x00u) |= 2u;
    return 0u;
}
PORT(8c0bb360) { mcard_open(c, c->r[4], (int32_t)c->r[5], c->r[6]); }

/* 0x8C0BB3E0: mcard_close(mcard) */
static void mcard_close(kr_ctx *c, uint32_t mcard) {
    ENTER(0x8c0bb3e0u);
    FRAME(12);
    int32_t slot = *VIEW(int32_t, mcard + 0x04u);
    if (slot < 0) return;
    c->r[4] = (uint32_t)((slot / 2) * 2);
    CALL(FN_LCD_GET_HANDLE);
    c->r[4] = c->r[0];
    c->r[5] = 16u;
    CALL(FN_LCD_SET_ICON);
    *EDIT(int32_t, mcard + 0x04u) = -1;
    if (mcard == 0u || (*VIEW(uint32_t, mcard + 0x00u) & 2u) == 0u) {
        CALL(FN_ASSERT_MCARD);
    }
    mcpsx_close_port(c, *VIEW(uint32_t, mcard + 0x24u));
    *EDIT(uint32_t, mcard + 0x00u) &= ~2u;
}
PORT(8c0bb3e0) { mcard_close(c, c->r[4]); }

/* 0x8C0BB460: mcard_step(mcard, cmd, slot_idx) -> status 1..14 */
static uint32_t mcard_step(kr_ctx *c, uint32_t mcard, uint32_t cmd, uint32_t slot_idx) {
    ENTER(0x8c0bb460u);
    FRAME(24);
    if (mcard != 0u && *VIEW(int32_t, mcard + 0x04u) < 0) {
        return 1u;
    }
    if (mcard == 0u ||
        (*VIEW(uint32_t, mcard + 0x00u) & 2u) == 0u ||
        (int32_t)slot_idx < 0 ||
        (int32_t)slot_idx >= *VIEW(int32_t, mcard + 0x10u)) {
        CALL(FN_ASSERT_MCARD);
    }
    uint32_t slot_buf = mcard_slot_ptr(c, mcard, (int32_t)slot_idx);
    int32_t port = *VIEW(int32_t, mcard + 0x04u) / 2;
    uint32_t icon = (*VIEW(uint32_t, mcard + 0x08u) == 16u) ? 2u : 16u;
    c->r[4] = (uint32_t)port;
    CALL(FN_LCD_GET_HANDLE);
    c->r[4] = c->r[0];
    c->r[5] = icon;
    CALL(FN_LCD_SET_ICON);

    uint32_t state = *VIEW(uint32_t, mcard + 0x08u);
    switch (state) {
    case 2u:
        mcard_do_check(c, mcard);
        return 1u;
    case 3u:
        mcard_do_check(c, mcard);
        return 2u;
    case 4u:
        if (cmd == 2u) {
            mcard_set_state(c, mcard, 5u);
        } else {
            mcard_do_check(c, mcard);
        }
        return 3u;
    case 5u:
        mcard_do_space(c, mcard, 11u);
        return 4u;
    case 6u:
        mcard_do_format(c, mcard, 7u);
        return 5u;
    case 7u:
        mcard_do_read(c, mcard, 12u);
        return 5u;
    case 8u:
        mcard_do_free_blocks(c, mcard, 9u);
        return 5u;
    case 9u:
        if (*VIEW(int32_t, mcard + 0x1Cu) >= *VIEW(int32_t, mcard + 0x20u) + 2) {
            mcard_set_state(c, mcard, 11u);
        } else {
            mcard_set_state(c, mcard, 10u);
        }
        return 5u;
    case 10u:
        mcard_do_check(c, mcard);
        return 6u;
    case 11u:
        if (cmd == 6u) {
            *EDIT(uint32_t, mcard + 0x14u) = slot_idx;
            mcard_set_state(c, mcard, 13u);
        } else {
            mcard_do_check(c, mcard);
        }
        return 7u;
    case 12u:
        switch (cmd) {
        case 3u:
            mcgame_describe(c, *VIEW(uint32_t, mcard + 0x28u), slot_buf);
            return 8u;
        case 4u:
            return mcard_load_newest_merge(c, mcard) ? 13u : 14u;
        case 5u:
            return mcgame_load(c, *VIEW(uint32_t, mcard + 0x28u), slot_buf, 0u) ? 11u : 12u;
        case 6u:
            *EDIT(uint32_t, mcard + 0x14u) = slot_idx;
            mcard_set_state(c, mcard, 15u);
            return 8u;
        case 7u:
            return mcgame_load(c, *VIEW(uint32_t, mcard + 0x28u), slot_buf, 1u) ? 11u : 12u;
        default:
            mcard_do_check(c, mcard);
            return 8u;
        }
    case 13u:
        mcard_do_create(c, mcard, 14u);
        return 9u;
    case 14u:
        mcard_do_write_all(c, mcard, 16u, *VIEW(int32_t, mcard + 0x14u));
        return 9u;
    case 15u:
        mcard_do_write_slot(c, mcard, 16u, *VIEW(int32_t, mcard + 0x14u));
        return 9u;
    case 16u:
        mcard_do_check(c, mcard);
        return 10u;
    default:
        CALL(FN_ASSERT_MCARD);
        mcard_set_state(c, mcard, 6u);
        return 5u;
    }
}
PORT(8c0bb460) { c->r[0] = mcard_step(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0BB8E0: mcard_probe_slot(slot, check_free) -> status (1/2/3/6/8) */
static uint32_t mcard_probe_slot(kr_ctx *c, uint32_t slot, uint32_t check_free) {
    ENTER(0x8c0bb8e0u);
    FRAME(32);
    uint32_t err_out = IN_FRAME(0);
    CALL(FN_VMU_GET_MASK);
    if ((c->r[0] & (1u << slot)) == 0u) {
        return 1u;
    }
    c->r[4] = slot;
    CALL(FN_VMU_MOUNT);
    for (;;) {
        c->r[4] = slot;
        c->r[6] = 0u;
        c->r[7] = err_out;
        CALL(FN_VMU_GET_STATUS);
        if (c->r[0] != 0u) break;
        SPEND(8);
    }
    int32_t err = *VIEW(int32_t, err_out);
    uint32_t result = 0u;
    if (err != 0) {
        result = (err == -253) ? 3u : 2u;
    } else {
        c->r[4] = slot;
        CALL(FN_VMU_CHECK_CARD);
        for (;;) {
            c->r[4] = slot;
            c->r[6] = 0u;
            c->r[7] = err_out;
            CALL(FN_VMU_GET_STATUS);
            if (c->r[0] != 0u) break;
            SPEND(8);
        }
        err = *VIEW(int32_t, err_out);
        if (err != 0) {
            if (err == -253) result = 3u;
        } else {
            c->r[4] = slot;
            c->r[5] = STR_MC_FILENAME;
            CALL(FN_VMU_FILE_EXISTS);
            if (c->r[0] != 0u) {
                result = 8u;
            } else if (check_free != 0u) {
                c->r[4] = slot;
                CALL(FN_VMU_GET_FREE_BLOCKS);
                result = ((int32_t)c->r[0] > 4) ? 8u : 6u;
            } else {
                result = 6u;
            }
        }
    }
    c->r[4] = slot;
    CALL(FN_VMU_UNMOUNT);
    return result;
}
PORT(8c0bb8e0) { c->r[0] = mcard_probe_slot(c, c->r[4], c->r[5]); }

/* ---- Dreamcast backup-unit shim (mcard/mcpsx.c) ---------------------------------------------- */

/* 0x8C0BBA00: mcpsx_translate_err(bu_err) -> mcard err code */
static uint32_t mcpsx_translate_err(kr_ctx *c, int32_t err) {
    ENTER(0x8c0bba00u);
    switch (err) {
    case 0:          return 1u;
    case -1:         return 10u;
    case -125:
    case -127:
    case -192:
    case -223:
    case -224:
    case -240:       return 3u;
    case -191:
    case -246:
    case -249:
    case -251:       return 6u;
    case -245:
    case -247:
    case -248:
    case -250:       return 7u;
    case -252:       return 8u;
    case -253:       return 5u;
    case -255:       return 2u;
    case -256:       return 9u;
    case (int32_t)0xFFFF0000u: return 11u;
    default:
        /* Non-loop backward branches in original SH-4 binary search tree */
        if (err > -240 && err < -192) {
            if (err > -223) SPEND(20);
            else if (err < -224) SPEND(23);
        } else if (err > -125) {
            SPEND(12);
        }
        return 0u;
    }
}
PORT(8c0bba00) { c->r[0] = mcpsx_translate_err(c, (int32_t)c->r[4]); }

/* 0x8C0BBC60: mcpsx_map_func(fn) -> fn + 1 */
static uint32_t mcpsx_map_func(kr_ctx *c, uint32_t fn) {
    ENTER(0x8c0bbc60u);
    FRAME(12);
    if (fn > 10u) {
        CALL(FN_ASSERT_MCARD);
    }
    return fn + 1u;
}
PORT(8c0bbc60) { c->r[0] = mcpsx_map_func(c, c->r[4]); }

/* 0x8C0BBCA0: mcpsx_map_stat(stat) -> stat + 2 */
static uint32_t mcpsx_map_stat(kr_ctx *c, int32_t stat) {
    ENTER(0x8c0bbca0u);
    FRAME(12);
    if ((uint32_t)(stat + 1) > 3u) {
        CALL(FN_ASSERT_MCARD);
    }
    return (uint32_t)(stat + 2);
}
PORT(8c0bbca0) { c->r[0] = mcpsx_map_stat(c, (int32_t)c->r[4]); }

/* 0x8C0BBCE0: mcpsx_struct_size() -> 60 */
static uint32_t mcpsx_struct_size(kr_ctx *c) {
    ENTER(0x8c0bbce0u);
    return 60u;
}
PORT(8c0bbce0) { c->r[0] = mcpsx_struct_size(c); }

/* 0x8C0BBD00: mcpsx_init(psx, cb, ctx) */
static void mcpsx_init(kr_ctx *c, uint32_t psx, uint32_t cb, uint32_t ctx) {
    ENTER(0x8c0bbd00u);
    FRAME(24);
    if (psx == 0u || cb == 0u) {
        CALL(FN_ASSERT_MCARD);
    }
    c->r[4] = psx;
    c->r[5] = 0u;
    c->r[6] = 60u;
    CALL(FN_MEMSET);
    *EDIT(uint32_t, psx + 0x10u) = cb;
    *EDIT(uint32_t, psx + 0x14u) = ctx;
    *EDIT(uint32_t, psx + 0x04u) = 1u;
    *EDIT(uint32_t, psx + 0x08u) = 1u;
    CALL(FN_VMU_INIT_C);
    CALL(FN_VMU_INIT_A);
    CALL(FN_VMU_INIT_B);
    *EDIT(uint32_t, psx + 0x00u) |= 1u;
}
PORT(8c0bbd00) { mcpsx_init(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0BBE20: mcpsx_sync_idle(psx) */
static void mcpsx_sync_idle(kr_ctx *c, uint32_t psx) {
    ENTER(0x8c0bbe20u);
    FRAME(20);
    c->r[4] = *VIEW(uint32_t, psx + 0x18u);
    c->r[6] = IN_FRAME(0);
    c->r[7] = IN_FRAME(4);
    CALL(FN_VMU_GET_STATUS);
    (void)mcpsx_map_stat(c, (int32_t)c->r[0]);
    *EDIT(uint32_t, psx + 0x04u) = 1u;
    *EDIT(uint32_t, psx + 0x08u) = 1u;
}
PORT(8c0bbe20) { mcpsx_sync_idle(c, c->r[4]); }

/* 0x8C0BBE60: mcpsx_open_port(psx, slot) */
static void mcpsx_open_port(kr_ctx *c, uint32_t psx, uint32_t slot) {
    ENTER(0x8c0bbe60u);
    FRAME(16);
    if (psx == 0u) {
        CALL(FN_ASSERT_MCARD);
    }
    uint32_t flags = *VIEW(uint32_t, psx + 0x00u);
    if ((flags & 1u) == 0u || (flags & 6u) != 0u) {
        CALL(FN_ASSERT_MCARD);
    }
    *EDIT(uint32_t, psx + 0x18u) = slot;
    c->r[4] = slot;
    CALL(FN_VMU_MOUNT);
    mcpsx_sync_idle(c, psx);
    *EDIT(uint32_t, psx + 0x00u) |= 4u;
}
PORT(8c0bbe60) { mcpsx_open_port(c, c->r[4], c->r[5]); }

/* 0x8C0BBEE0: mcpsx_close_port(psx) */
static void mcpsx_close_port(kr_ctx *c, uint32_t psx) {
    ENTER(0x8c0bbee0u);
    FRAME(12);
    if (psx == 0u) {
        CALL(FN_ASSERT_MCARD);
    }
    if ((*VIEW(uint32_t, psx + 0x00u) & 4u) == 0u) {
        CALL(FN_ASSERT_MCARD);
    }
    mcpsx_sync_idle(c, psx);
    c->r[4] = *VIEW(uint32_t, psx + 0x18u);
    CALL(FN_VMU_UNMOUNT);
    *EDIT(uint32_t, psx + 0x00u) &= ~4u;
}
PORT(8c0bbee0) { mcpsx_close_port(c, c->r[4]); }

/* 0x8C0BBF60: mcpsx_finish(psx) */
static uint32_t mcpsx_finish(kr_ctx *c, uint32_t psx) {
    ENTER(0x8c0bbf60u);
    FRAME(8);
    *EDIT(uint32_t, psx + 0x04u) = 1u;
    *EDIT(uint32_t, psx + 0x08u) = 1u;
    uint32_t fn = *VIEW(uint32_t, psx + 0x10u);
    c->r[4] = *VIEW(uint32_t, psx + 0x14u);
    c->r[5] = *VIEW(uint32_t, psx + 0x0Cu);
    CALL(fn);
    return c->r[0];
}
PORT(8c0bbf60) { c->r[0] = mcpsx_finish(c, c->r[4]); }

/* 0x8C0BBF80: mcpsx_poll(psx) -> 1 if idle else 0 */
static uint32_t mcpsx_poll(kr_ctx *c, uint32_t psx) {
    ENTER(0x8c0bbf80u);
    FRAME(24);
    uint32_t st = *VIEW(uint32_t, psx + 0x04u);
    if (st == 4u) {
        return mcpsx_dispatch(c, psx);
    }
    if (st == 1u) {
        return 1u;
    }
    if (st == 3u) {
        return mcpsx_finish(c, psx);
    }
    if (st != 2u) {
        CALL(FN_ASSERT_MCARD);
    }
    uint32_t fn_out = IN_FRAME(0);
    uint32_t err_out = IN_FRAME(4);
    c->r[4] = *VIEW(uint32_t, psx + 0x18u);
    c->r[6] = fn_out;
    c->r[7] = err_out;
    CALL(FN_VMU_GET_STATUS);
    uint32_t mapped = mcpsx_map_stat(c, (int32_t)c->r[0]);
    *EDIT(uint32_t, psx + 0x04u) = mapped;
    if (mapped == 1u) {
        CALL(FN_ASSERT_MCARD);
    }
    uint32_t cur = *VIEW(uint32_t, psx + 0x04u);
    if (cur == 3u) {
        uint32_t f1 = mcpsx_map_func(c, *VIEW(uint32_t, fn_out));
        if (f1 != *VIEW(uint32_t, psx + 0x08u)) {
            CALL(FN_ASSERT_MCARD);
        }
        uint32_t f2 = mcpsx_map_func(c, *VIEW(uint32_t, fn_out));
        if (f2 != *VIEW(uint32_t, psx + 0x08u)) {
            *EDIT(uint32_t, psx + 0x04u) = 1u;
            *EDIT(uint32_t, psx + 0x08u) = 1u;
            return 1u;
        }
        *EDIT(uint32_t, psx + 0x0Cu) = mcpsx_translate_err(c, *VIEW(int32_t, err_out));
        return mcpsx_finish(c, psx);
    }
    if (cur != 2u) {
        CALL(FN_ASSERT_MCARD);
    }
    return 0u;
}
PORT(8c0bbf80) { c->r[0] = mcpsx_poll(c, c->r[4]); }

/* 0x8C0BC0A0: mcpsx_dispatch(psx) */
static uint32_t mcpsx_dispatch(kr_ctx *c, uint32_t psx) {
    ENTER(0x8c0bc0a0u);
    FRAME(16);
    uint32_t op = *VIEW(uint32_t, psx + 0x08u);
    if (op == 2u) {
        c->r[4] = *VIEW(uint32_t, psx + 0x18u);
        CALL(FN_VMU_CHECK_CARD);
        if (c->r[0] != 0u) {
            *EDIT(uint32_t, psx + 0x04u) = op;
            return 0u;
        }
    }
    if (*VIEW(uint32_t, psx + 0x08u) == 3u) {
        c->r[4] = *VIEW(uint32_t, psx + 0x18u);
        CALL(FN_VMU_FORMAT);
        if (c->r[0] != 0u) {
            *EDIT(uint32_t, psx + 0x04u) = 2u;
            return 0u;
        }
    }
    if (*VIEW(uint32_t, psx + 0x08u) == 4u) {
        ON_STACK(4) {
            *EDIT(uint32_t, c->r[15]) = *VIEW(uint32_t, psx + 0x2Cu);
            c->r[4] = *VIEW(uint32_t, psx + 0x18u);
            c->r[5] = *VIEW(uint32_t, psx + 0x20u);
            c->r[6] = *VIEW(uint32_t, psx + 0x24u);
            c->r[7] = *VIEW(uint32_t, psx + 0x28u);
            CALL(FN_VMU_READ_FILE);
        }
        if (c->r[0] != 0u) {
            *EDIT(uint32_t, psx + 0x04u) = 2u;
            return 0u;
        }
    }
    if (*VIEW(uint32_t, psx + 0x08u) == 5u) {
        ON_STACK(4) {
            *EDIT(uint32_t, c->r[15]) = *VIEW(uint32_t, psx + 0x2Cu);
            c->r[4] = *VIEW(uint32_t, psx + 0x18u);
            c->r[5] = *VIEW(uint32_t, psx + 0x20u);
            c->r[6] = *VIEW(uint32_t, psx + 0x24u);
            c->r[7] = *VIEW(uint32_t, psx + 0x28u);
            CALL(FN_VMU_WRITE_FILE);
        }
        if (c->r[0] != 0u) {
            *EDIT(uint32_t, psx + 0x04u) = 2u;
            return 0u;
        }
    }
    op = *VIEW(uint32_t, psx + 0x08u);
    if (op == 6u) {
        c->r[4] = *VIEW(uint32_t, psx + 0x18u);
        c->r[5] = *VIEW(uint32_t, psx + 0x20u);
        c->r[6] = *VIEW(uint32_t, psx + 0x1Cu);
        CALL(FN_VMU_CREATE_FILE);
        *EDIT(uint32_t, psx + 0x0Cu) = mcpsx_translate_err(c, (int32_t)c->r[0]);
        return mcpsx_finish(c, psx);
    }
    if (op == 7u) {
        c->r[4] = *VIEW(uint32_t, psx + 0x18u);
        c->r[5] = *VIEW(uint32_t, psx + 0x20u);
        CALL(FN_VMU_DELETE_FILE);
        *EDIT(uint32_t, psx + 0x0Cu) = mcpsx_translate_err(c, (int32_t)c->r[0]);
        return mcpsx_finish(c, psx);
    }
    if (op == 8u) {
        c->r[4] = *VIEW(uint32_t, psx + 0x18u);
        CALL(FN_VMU_CHECK_SPACE);
        *EDIT(uint32_t, psx + 0x0Cu) = mcpsx_translate_err(c, (int32_t)c->r[0]);
        return mcpsx_finish(c, psx);
    }
    if (op == 9u) {
        c->r[4] = *VIEW(uint32_t, psx + 0x18u);
        CALL(FN_VMU_GET_FREE_RAW);
        *EDIT(uint32_t, psx + 0x0Cu) = mcpsx_translate_err(c, (int32_t)c->r[0]);
        return mcpsx_finish(c, psx);
    }
    if (op == 10u) {
        *EDIT(uint32_t, psx + 0x0Cu) = mcpsx_stub_op10(c);
        return mcpsx_finish(c, psx);
    }
    if (op == 11u) {
        *EDIT(uint32_t, psx + 0x0Cu) = mcpsx_get_free_blocks(c, psx);
        return mcpsx_finish(c, psx);
    }
    CALL(FN_ASSERT_MCARD);
    *EDIT(uint32_t, psx + 0x08u) = 1u;
    *EDIT(uint32_t, psx + 0x04u) = 1u;
    return 1u;
}
PORT(8c0bc0a0) { c->r[0] = mcpsx_dispatch(c, c->r[4]); }

/* 0x8C0BC2E0, 0x8C0BC380, 0x8C0BC800: simple 1-arg async starters (ops 2, 3, 8) */
static uint32_t mcpsx_start_simple(kr_ctx *c, uint32_t entry, uint32_t psx, uint32_t slot, uint32_t op) {
    ENTER(entry);
    FRAME(16);
    if (psx == 0u) CALL(FN_ASSERT_MCARD);
    if (slot > 7u) CALL(FN_ASSERT_MCARD);
    if ((*VIEW(uint32_t, psx + 0x00u) & 4u) == 0u) CALL(FN_ASSERT_MCARD);
    if (mcpsx_poll(c, psx) == 0u) return 0u;
    *EDIT(uint32_t, psx + 0x08u) = op;
    *EDIT(uint32_t, psx + 0x18u) = slot;
    *EDIT(uint32_t, psx + 0x04u) = 4u;
    return 1u;
}
static uint32_t mcpsx_start_check(kr_ctx *c, uint32_t psx, uint32_t slot) {
    return mcpsx_start_simple(c, 0x8c0bc2e0u, psx, slot, 2u);
}
static uint32_t mcpsx_start_format(kr_ctx *c, uint32_t psx, uint32_t slot) {
    return mcpsx_start_simple(c, 0x8c0bc380u, psx, slot, 3u);
}
static uint32_t mcpsx_start_space(kr_ctx *c, uint32_t psx, uint32_t slot) {
    return mcpsx_start_simple(c, 0x8c0bc800u, psx, slot, 8u);
}
PORT(8c0bc2e0) { c->r[0] = mcpsx_start_check(c, c->r[4], c->r[5]); }
PORT(8c0bc380) { c->r[0] = mcpsx_start_format(c, c->r[4], c->r[5]); }
PORT(8c0bc800) { c->r[0] = mcpsx_start_space(c, c->r[4], c->r[5]); }

/* 0x8C0BC420, 0x8C0BC540: read / write async starters (ops 4, 5) */
static uint32_t mcpsx_start_rw(kr_ctx *c, uint32_t entry, uint32_t op, uint32_t psx, uint32_t slot,
                               uint32_t name, uint32_t buf, int32_t off, int32_t len) {
    ENTER(entry);
    FRAME(32);
    if (psx == 0u) CALL(FN_ASSERT_MCARD);
    if (slot > 7u) CALL(FN_ASSERT_MCARD);
    if (name == 0u || *VIEW(int8_t, name) == 0) CALL(FN_ASSERT_MCARD);
    if (buf == 0u) CALL(FN_ASSERT_MCARD);
    if (off < 0 || (off & 511) != 0) CALL(FN_ASSERT_MCARD);
    if (len <= 0 || (len & 511) != 0) CALL(FN_ASSERT_MCARD);
    if ((*VIEW(uint32_t, psx + 0x00u) & 4u) == 0u) CALL(FN_ASSERT_MCARD);
    if (mcpsx_poll(c, psx) == 0u) return 0u;
    *EDIT(uint32_t, psx + 0x18u) = slot;
    *EDIT(uint32_t, psx + 0x20u) = name;
    *EDIT(uint32_t, psx + 0x24u) = buf;
    *EDIT(int32_t, psx + 0x28u) = off;
    *EDIT(int32_t, psx + 0x2Cu) = len;
    *EDIT(uint32_t, psx + 0x08u) = op;
    *EDIT(uint32_t, psx + 0x04u) = 4u;
    return 1u;
}
static uint32_t mcpsx_start_read(kr_ctx *c, uint32_t psx, uint32_t slot, uint32_t name,
                                 uint32_t buf, int32_t off, int32_t len) {
    return mcpsx_start_rw(c, 0x8c0bc420u, 4u, psx, slot, name, buf, off, len);
}
static uint32_t mcpsx_start_write(kr_ctx *c, uint32_t psx, uint32_t slot, uint32_t name,
                                  uint32_t buf, int32_t off, int32_t len) {
    return mcpsx_start_rw(c, 0x8c0bc540u, 5u, psx, slot, name, buf, off, len);
}
PORT(8c0bc420) {
    int32_t off = *VIEW(int32_t, c->r[15] + 0u);
    int32_t len = *VIEW(int32_t, c->r[15] + 4u);
    c->r[0] = mcpsx_start_read(c, c->r[4], c->r[5], c->r[6], c->r[7], off, len);
}
PORT(8c0bc540) {
    int32_t off = *VIEW(int32_t, c->r[15] + 0u);
    int32_t len = *VIEW(int32_t, c->r[15] + 4u);
    c->r[0] = mcpsx_start_write(c, c->r[4], c->r[5], c->r[6], c->r[7], off, len);
}

/* 0x8C0BC660: mcpsx_start_create(psx, slot, name, blocks) */
static uint32_t mcpsx_start_create(kr_ctx *c, uint32_t psx, uint32_t slot,
                                   uint32_t name, uint32_t blocks) {
    ENTER(0x8c0bc660u);
    FRAME(24);
    if (psx == 0u) CALL(FN_ASSERT_MCARD);
    if (slot > 7u) CALL(FN_ASSERT_MCARD);
    if (name == 0u || *VIEW(int8_t, name) == 0) CALL(FN_ASSERT_MCARD);
    if ((blocks - 1u) > 199u) CALL(FN_ASSERT_MCARD);
    if ((*VIEW(uint32_t, psx + 0x00u) & 4u) == 0u) CALL(FN_ASSERT_MCARD);
    if (mcpsx_poll(c, psx) == 0u) return 0u;
    *EDIT(uint32_t, psx + 0x18u) = slot;
    *EDIT(uint32_t, psx + 0x20u) = name;
    *EDIT(uint32_t, psx + 0x08u) = 6u;
    *EDIT(uint32_t, psx + 0x1Cu) = blocks;
    *EDIT(uint32_t, psx + 0x04u) = 4u;
    return 1u;
}
PORT(8c0bc660) { c->r[0] = mcpsx_start_create(c, c->r[4], c->r[5], c->r[6], c->r[7]); }

/* 0x8C0BCA00: mcpsx_start_free_blocks(psx, slot, out_ptr) */
static uint32_t mcpsx_start_free_blocks(kr_ctx *c, uint32_t psx, uint32_t slot, uint32_t out_ptr) {
    ENTER(0x8c0bca00u);
    FRAME(20);
    if (psx == 0u) CALL(FN_ASSERT_MCARD);
    if (slot > 7u) CALL(FN_ASSERT_MCARD);
    if (out_ptr == 0u) CALL(FN_ASSERT_MCARD);
    if ((*VIEW(uint32_t, psx + 0x00u) & 4u) == 0u) CALL(FN_ASSERT_MCARD);
    if (mcpsx_poll(c, psx) == 0u) return 0u;
    *EDIT(uint32_t, psx + 0x18u) = slot;
    *EDIT(uint32_t, psx + 0x08u) = 11u;
    *EDIT(uint32_t, psx + 0x38u) = out_ptr;
    *EDIT(uint32_t, psx + 0x04u) = 4u;
    return 1u;
}
PORT(8c0bca00) { c->r[0] = mcpsx_start_free_blocks(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0BCAC0: mcpsx_stub_op10() -> assert + 1 */
static uint32_t mcpsx_stub_op10(kr_ctx *c) {
    ENTER(0x8c0bcac0u);
    FRAME(8);
    CALL(FN_ASSERT_MCARD);
    return 1u;
}
PORT(8c0bcac0) { c->r[0] = mcpsx_stub_op10(c); }

/* 0x8C0BCB00: mcpsx_get_free_blocks(psx) */
static uint32_t mcpsx_get_free_blocks(kr_ctx *c, uint32_t psx) {
    ENTER(0x8c0bcb00u);
    FRAME(12);
    c->r[4] = *VIEW(uint32_t, psx + 0x18u);
    CALL(FN_VMU_GET_FREE_BLOCKS);
    int32_t blocks = (int32_t)c->r[0];
    if (blocks < 0) {
        return mcpsx_translate_err(c, blocks);
    }
    uint32_t out_ptr = *VIEW(uint32_t, psx + 0x38u);
    *EDIT(int32_t, out_ptr) = blocks;
    return 1u;
}
PORT(8c0bcb00) { c->r[0] = mcpsx_get_free_blocks(c, c->r[4]); }

/* ---- save-slot framing and checksums (mcard/mcgame.c) ---------------------------------------- */

/* 0x8C0BCB60: mcgame_checksum(data, len) -> signed 16-bit byte sum */
static int32_t mcgame_checksum(kr_ctx *c, uint32_t data, int32_t len) {
    ENTER(0x8c0bcb60u);
    int16_t sum = 0;
    if (len > 0) {
        for (int32_t i = 0; ; ) {
            sum = (int16_t)(sum + *VIEW(int8_t, data + (uint32_t)i));
            i++;
            if (i >= len) break;
            SPEND(5);
        }
    }
    return (int32_t)sum;
}
PORT(8c0bcb60) { c->r[0] = (uint32_t)mcgame_checksum(c, c->r[4], (int32_t)c->r[5]); }

/* 0x8C0BCB80: mcgame_struct_size() -> 28 */
static uint32_t mcgame_struct_size(kr_ctx *c) {
    ENTER(0x8c0bcb80u);
    return 28u;
}
PORT(8c0bcb80) { c->r[0] = mcgame_struct_size(c); }

/* 0x8C0BCBA0: mcgame_init(mg, save_size, load_cb, save_cb, desc_cb, user_data) */
static void mcgame_init(kr_ctx *c, uint32_t mg, int32_t save_size, uint32_t load_cb,
                        uint32_t save_cb, uint32_t desc_cb, uint32_t user_data) {
    ENTER(0x8c0bcba0u);
    FRAME(28);
    if (mg == 0u) CALL(FN_ASSERT_MCARD);
    if (save_size <= 0) CALL(FN_ASSERT_MCARD);
    if (load_cb == 0u || save_cb == 0u || desc_cb == 0u) CALL(FN_ASSERT_MCARD);
    for (uint32_t off = 0u; off <= 0x18u; off += 4u) {
        *EDIT(uint32_t, mg + off) = 0u;
    }
    *EDIT(int32_t, mg + 0x04u) = save_size;
    *EDIT(uint32_t, mg + 0x08u) = (((uint32_t)(save_size + 515) >> 9) << 9);
    *EDIT(uint32_t, mg + 0x0Cu) = load_cb;
    *EDIT(uint32_t, mg + 0x10u) = save_cb;
    *EDIT(uint32_t, mg + 0x14u) = desc_cb;
    *EDIT(uint32_t, mg + 0x18u) = user_data;
    *EDIT(uint32_t, mg + 0x00u) |= 1u;
}
PORT(8c0bcba0) {
    uint32_t desc_cb = *VIEW(uint32_t, c->r[15] + 0u);
    uint32_t user_data = *VIEW(uint32_t, c->r[15] + 4u);
    mcgame_init(c, c->r[4], (int32_t)c->r[5], c->r[6], c->r[7], desc_cb, user_data);
}

/* 0x8C0BCC80: mcgame_slot_bytes(mg) */
static uint32_t mcgame_slot_bytes(kr_ctx *c, uint32_t mg) {
    ENTER(0x8c0bcc80u);
    FRAME(12);
    if (mg == 0u) CALL(FN_ASSERT_MCARD);
    if ((*VIEW(uint32_t, mg + 0x00u) & 1u) == 0u) CALL(FN_ASSERT_MCARD);
    return *VIEW(uint32_t, mg + 0x08u);
}
PORT(8c0bcc80) { c->r[0] = mcgame_slot_bytes(c, c->r[4]); }

/* 0x8C0BCCE0: mcgame_get_seq(mg, slot_buf) -> valid seq (u16) or 0 */
static uint32_t mcgame_get_seq(kr_ctx *c, uint32_t mg, uint32_t slot_buf) {
    ENTER(0x8c0bcce0u);
    FRAME(16);
    if (mg == 0u || slot_buf == 0u) CALL(FN_ASSERT_MCARD);
    if ((*VIEW(uint32_t, mg + 0x00u) & 1u) == 0u) CALL(FN_ASSERT_MCARD);
    if (*VIEW(int16_t, slot_buf + 0u) != 0) {
        int32_t sum = mcgame_checksum(c, slot_buf + 4u, *VIEW(int32_t, mg + 0x04u));
        if (sum == *VIEW(int16_t, slot_buf + 2u)) {
            return (uint32_t)*VIEW(uint16_t, slot_buf + 0u);
        }
    }
    return 0u;
}
PORT(8c0bcce0) { c->r[0] = mcgame_get_seq(c, c->r[4], c->r[5]); }

/* 0x8C0BCD80: mcgame_load(mg, slot_buf, merge_only) */
static uint32_t mcgame_load(kr_ctx *c, uint32_t mg, uint32_t slot_buf, uint32_t merge_only) {
    ENTER(0x8c0bcd80u);
    FRAME(24);
    if (mg == 0u || slot_buf == 0u) CALL(FN_ASSERT_MCARD);
    if ((*VIEW(uint32_t, mg + 0x00u) & 1u) == 0u) CALL(FN_ASSERT_MCARD);
    if (*VIEW(int16_t, slot_buf + 0u) != 0) {
        int32_t sum = mcgame_checksum(c, slot_buf + 4u, *VIEW(int32_t, mg + 0x04u));
        if (sum == *VIEW(int16_t, slot_buf + 2u)) {
            c->r[4] = *VIEW(uint32_t, mg + 0x18u);
            c->r[5] = slot_buf + 4u;
            c->r[6] = merge_only;
            CALL(*VIEW(uint32_t, mg + 0x0Cu));
            return c->r[0];
        }
    }
    return 0u;
}
PORT(8c0bcd80) { c->r[0] = mcgame_load(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0BCE40: mcgame_save(mg, slot_buf, seq) -> new seq (u16) */
static uint32_t mcgame_save(kr_ctx *c, uint32_t mg, uint32_t slot_buf, uint32_t seq) {
    ENTER(0x8c0bce40u);
    FRAME(20);
    uint16_t prev_seq = (uint16_t)seq;
    if (mg == 0u || slot_buf == 0u) CALL(FN_ASSERT_MCARD);
    if ((*VIEW(uint32_t, mg + 0x00u) & 1u) == 0u) CALL(FN_ASSERT_MCARD);
    uint32_t slot_bytes = *VIEW(uint32_t, mg + 0x08u);
    c->r[4] = slot_buf;
    c->r[5] = 0u;
    c->r[6] = slot_bytes;
    CALL(FN_MEMSET);

    c->r[4] = *VIEW(uint32_t, mg + 0x18u);
    c->r[5] = slot_buf + 4u;
    c->r[6] = slot_bytes;
    CALL(*VIEW(uint32_t, mg + 0x10u));

    int32_t sum = mcgame_checksum(c, slot_buf + 4u, *VIEW(int32_t, mg + 0x04u));
    *EDIT(int16_t, slot_buf + 2u) = (int16_t)sum;
    uint16_t next_seq = (uint16_t)(prev_seq + 1u);
    if (next_seq == 0u) next_seq = 1u;
    *EDIT(uint16_t, slot_buf + 0u) = next_seq;
    return (uint32_t)*VIEW(uint16_t, slot_buf + 0u);
}
PORT(8c0bce40) { c->r[0] = mcgame_save(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0BCF00: mcgame_describe(mg, slot_buf) */
static void mcgame_describe(kr_ctx *c, uint32_t mg, uint32_t slot_buf) {
    ENTER(0x8c0bcf00u);
    FRAME(20);
    if (mg == 0u || (*VIEW(uint32_t, mg + 0x00u) & 1u) == 0u) CALL(FN_ASSERT_MCARD);
    uint32_t payload = 0u;
    if (slot_buf != 0u && *VIEW(int16_t, slot_buf + 0u) != 0) {
        int32_t sum = mcgame_checksum(c, slot_buf + 4u, *VIEW(int32_t, mg + 0x04u));
        if (sum == *VIEW(int16_t, slot_buf + 2u)) {
            payload = slot_buf + 4u;
        }
    }
    c->r[4] = *VIEW(uint32_t, mg + 0x18u);
    c->r[5] = payload;
    CALL(*VIEW(uint32_t, mg + 0x14u));
}
PORT(8c0bcf00) { mcgame_describe(c, c->r[4], c->r[5]); }
