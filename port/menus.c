/* OpenMagicalRacingTour's port: localized strings, doubly-linked list helpers,
 * menu framework (menu.c), and frontend/pause menus (menus.c, menuutil.c).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "mrt_port.h"

/* ---- global addresses ------------------------------------------------------------------------ */

#define LOCALSTR_TABLE_PTR      0x8C1786A8u
#define LOCALSTR_LANG_EN        0x8C177140u
#define LOCALSTR_LANG_FR        0x8C177588u
#define LOCALSTR_LANG_DE        0x8C1779D0u
#define LOCALSTR_LANG_ES        0x8C177E18u
#define LOCALSTR_LANG_IT        0x8C178260u

#define MENU_ACTIVE_FLAG        0x8C123904u
#define MENU_DISPLAY_MODE_REQ   0x8C1238E8u
#define MENU_DISPLAY_MODE_CAP   0x8C1238ECu
#define MENU_DISPLAY_MODE_CUR   0x8C1238F0u
#define MENU_PLAYERS_FLAG       0x8C13CE78u
#define MENU_DISABLED_ITEM_FLAG 0x8C1D06D4u

#define FMT_STR_INT             0x8C11C13Cu     /* "%s %d" */
#define FMT_STR_STR             0x8C11C154u     /* "%s %s" */

/* External game and library routines */
#define FN_ASSERT_MENU          0x8C085B40u     /* no-op assert stub */
#define FN_ASSERT_LOCALSTR      0x8C085B80u     /* no-op assert stub */
#define FN_CAMERA_CYCLE_MODE    0x8C05CE00u
#define FN_VMU_GET_MASK         0x8C05E420u
#define FN_PAD_INIT_GAME        0x8C05F5E0u
#define FN_PAD_GET_COUNT        0x8C05FE40u
#define FN_PAD_GET_PORT         0x8C05FE80u
#define FN_PAD_SET_PRIMARY      0x8C05FF00u
#define FN_MOVIE_IS_ACTIVE      0x8C06BDC0u
#define FN_LEVEL_SHUTDOWN       0x8C06C2A0u
#define FN_FONT_DRAW_CENTERED   0x8C07E060u
#define FN_FONT_SET_COLOR       0x8C07E180u
#define FN_LEVEL_REQ_ENUM       0x8C084C60u     /* GAMELOOP_RequestLevelChange_Enum */
#define FN_LEVEL_REQ_NAME       0x8C084D20u
#define FN_KART_RESET_STATS     0x8C088A00u
#define FN_KART_INIT_ADV        0x8C088E20u
#define FN_KART_CHECK_FLAG      0x8C088F00u
#define FN_KART_INIT_VS         0x8C088F40u
#define FN_KART_INIT_TT         0x8C088F80u
#define FN_KART_GET_PLAYERS     0x8C089640u
#define FN_KART_SET_PLAYERS     0x8C089660u
#define FN_KART_SAVE_HIGHSCORE  0x8C08A820u
#define FN_KART_CHECK_UNLOCK    0x8C08CEC0u
#define FN_RUMBLE_IS_READY      0x8C0979A0u
#define FN_RUMBLE_DISABLE       0x8C097A20u
#define FN_RUMBLE_ENABLE        0x8C097A60u
#define FN_RUMBLE_GET_MASK      0x8C097AA0u
#define FN_SOUND_GET_STEREO     0x8C0D4C00u
#define FN_SOUND_SET_STEREO     0x8C0D4C20u
#define FN_SOUND_SET_SFX_VOL    0x8C0D5C00u
#define FN_SOUND_SET_VOICE_VOL  0x8C0D5C20u
#define FN_SOUND_PLAY_MENU_SFX  0x8C0D5D80u
#define FN_SOUND_SET_MUSIC_VOL  0x8C0D6AA0u
#define FN_PD_VIB_IS_READY      0x8C046FA8u
#define FN_PD_VIB_START         0x8C046F3Eu
#define FN_SY_MALLOC            0x8C0495EEu
#define FN_SY_FREE              0x8C0496A0u
#define FN_SY_CFG_INIT          0x8C047478u
#define FN_SY_CFG_EXIT          0x8C04748Au
#define FN_SY_CFG_SET_SOUND     0x8C047494u
#define FN_SPRINTF              0x8C0E49D0u
#define FN_STRLEN               0x8C0E4AB0u

/* Same-band cross-file routines (parkmap / mcard) */
#define FN_HIGHSCORE_SET_MODE   0x8C0B4B80u
#define FN_MC_SET_SLOT          0x8C0B9800u
#define FN_MC_SELECT_ACTION     0x8C0BA480u
#define FN_MC_SAVE_ACTION       0x8C0BAB00u
#define FN_MC_PROBE_SLOT        0x8C0BB8E0u
#define FN_MC_GET_OWNER         0x8C0B9740u

/* Menu utility routines (defined later in this file) */
#define FN_MENU_GET_MEMCARD     0x8C0B8340u
#define FN_MENU_PLAY_SOUND      0x8C0B8380u
#define FN_MENU_DRAW_LINE       0x8C0B8680u
#define FN_MENU_GET_PLAYER      0x8C0B86E0u
#define FN_MENU_POLL_INPUT      0x8C0B8720u
#define FN_MENU_HAS_VIBRATION   0x8C0B8900u
#define FN_MENU_GET_VIBRATION   0x8C0B8940u
#define FN_MENU_TOGGLE_VIB      0x8C0B8960u
#define FN_MENU_GET_VOLUME      0x8C0B8B00u
#define FN_MENU_ADJ_VOLUME      0x8C0B8B80u
#define FN_MENU_TOGGLE_CAMERA   0x8C0B8CA0u
#define FN_MENU_CONFIRM_CANCEL  0x8C0B8CE0u
#define FN_MENU_DO_RESTART      0x8C0B8D20u
#define FN_MENU_DO_QUIT         0x8C0B8D80u

/* Additional globals used by menus.c and menuutil.c */
#define MENU_GAME_MODE          0x8C13CE78u     /* 1=Adventure, 2=VS, 3=Time Trial */
#define MENU_LEVEL_MAIN_DIR     0x8C13CE7Cu
#define MENU_LEVEL_MAIN_NAME    0x8C13CE80u
#define MENU_LEVEL_SEL_DIR      0x8C13CE84u
#define MENU_LEVEL_SEL_NAME     0x8C13CE88u
#define MENU_LEVEL_CUR_DIR      0x8C13CE8Cu
#define MENU_LEVEL_CUR_NAME     0x8C13CE90u
#define MENU_DEBUG_LEVEL_NAMES  0x8C1770E4u     /* uint32_t[13] */
#define MENU_LOAD_SLOT_VALID    0x8C1786ACu     /* uint32_t[8] */
#define MENU_LOAD_SLOT_COUNT    0x8C1786CCu
#define MENU_LOAD_SLOT_FIRST    0x8C1786D0u
#define MENU_HAS_ANY_SAVE       0x8C1786D4u
#define MENU_SAVE_SLOT_VALID    0x8C1786D8u     /* uint32_t[8] */
#define MENU_SAVE_SLOT_COUNT    0x8C1786F8u
#define MENU_SAVE_SLOT_FIRST    0x8C1786FCu
#define MENU_SFX_TABLE          0x8C178708u     /* {uint32_t id, uint32_t sfx}[] */
#define MENU_VIB_PARAMS         0x8C178750u
#define MENU_SAVE_BEST_ERR      0x8C19832Cu
#define MENU_VMU_MASK_CACHE     0x8C198330u
#define MENU_MC_FLAG_A          0x8C1A8114u
#define MENU_MC_FLAG_B          0x8C1A8118u
#define MENU_MC_FLAG_C          0x8C1A811Cu
#define MENU_MC_FLAG_D          0x8C1A8128u
#define MENU_POST_RACE_FLAG     0x8C1CDA50u
#define MENU_NUM_PLAYERS        0x8C1CF2B8u
#define MENU_ACTIVE_PLAYER      0x8C1D06D8u
#define STR_NIGHT_DIR_1         0x8C11C15Cu     /* "night" */
#define STR_NIGHT_NAME_1        0x8C11C164u     /* "night01" */
#define STR_NIGHT_DIR_2         0x8C11C1BCu     /* "night" */
#define STR_NIGHT_NAME_2        0x8C11C1C4u     /* "night01" */

/* ---- structs --------------------------------------------------------------------------------- */

typedef struct {
    uint32_t prev;
    uint32_t next;
} mrt_dlist_node;

typedef struct {
    uint32_t draw_fn;
    int32_t selection;
    uint32_t param;
    uint32_t pop_fn;
} mrt_menu_frame;

typedef struct {
    uint32_t opaque;                /* 0x00 */
    int32_t sp;                     /* 0x04: active stack depth (-1 when empty, 0..7) */
    mrt_menu_frame stack[8];        /* 0x08..0x88 */
    uint32_t item_fn[16];           /* 0x88..0xC8 */
    int32_t nitems;                 /* 0xC8 */
    int32_t draw_y;                 /* 0xCC */
} mrt_menu;

_Static_assert(sizeof(mrt_menu) == 208, "mrt_menu must be 208 bytes");

/* ---- localized strings (local/localstr.c) ---------------------------------------------------- */

/* 0x8C0B4E40: localstr_get(id) -> string address */
static uint32_t localstr_get(kr_ctx *c, uint32_t id) {
    ENTER(0x8c0b4e40u);
    FRAME(20);
    if ((id - 1u) > 135u) {
        CALL(FN_ASSERT_LOCALSTR);
    }
    uint32_t table = *VIEW(uint32_t, LOCALSTR_TABLE_PTR);
    uint32_t off = id * 8u;
    if (*VIEW(uint32_t, table + off) != id) {
        CALL(FN_ASSERT_LOCALSTR);
    }
    return *VIEW(uint32_t, table + off + 4u);
}
PORT(8c0b4e40) { c->r[0] = localstr_get(c, c->r[4]); }

/* 0x8C0B4EC0: localstr_get_language() -> 0..4 */
static uint32_t localstr_get_language(kr_ctx *c) {
    ENTER(0x8c0b4ec0u);
    uint32_t tbl = *VIEW(uint32_t, LOCALSTR_TABLE_PTR);
    if (tbl == LOCALSTR_LANG_EN) return 0u;
    if (tbl == LOCALSTR_LANG_FR) return 1u;
    if (tbl == LOCALSTR_LANG_DE) return 2u;
    if (tbl == LOCALSTR_LANG_ES) return 3u;
    if (tbl == LOCALSTR_LANG_IT) return 4u;
    return 0u;
}
PORT(8c0b4ec0) { c->r[0] = localstr_get_language(c); }

/* 0x8C0B4F20: localstr_set_default() */
static void localstr_set_default(kr_ctx *c) {
    ENTER(0x8c0b4f20u);
    *EDIT(uint32_t, LOCALSTR_TABLE_PTR) = LOCALSTR_LANG_EN;
}
PORT(8c0b4f20) { localstr_set_default(c); }

/* ---- doubly-linked list helpers -------------------------------------------------------------- */

/* 0x8C0B4F40: dlist_insert_after(head, node) */
static void dlist_insert_after(kr_ctx *c, uint32_t head_addr, uint32_t node_addr) {
    ENTER(0x8c0b4f40u);
    mrt_dlist_node *head = EDIT(mrt_dlist_node, head_addr);
    mrt_dlist_node *node = EDIT(mrt_dlist_node, node_addr);
    uint32_t old_next = head->next;
    node->prev = head_addr;
    node->next = old_next;
    if (old_next != 0u) {
        EDIT(mrt_dlist_node, old_next)->prev = node_addr;
    }
    head->next = node_addr;
}
PORT(8c0b4f40) { dlist_insert_after(c, c->r[4], c->r[5]); }

/* 0x8C0B4F60: dlist_unlink(node) */
static void dlist_unlink(kr_ctx *c, uint32_t node_addr) {
    ENTER(0x8c0b4f60u);
    mrt_dlist_node *node = EDIT(mrt_dlist_node, node_addr);
    uint32_t prev = node->prev;
    uint32_t next = node->next;
    if (prev != 0u && next != 0u) {
        EDIT(mrt_dlist_node, prev)->next = next;
        EDIT(mrt_dlist_node, next)->prev = prev;
    } else if (next != 0u) {
        EDIT(mrt_dlist_node, next)->prev = 0u;
    } else if (prev != 0u) {
        EDIT(mrt_dlist_node, prev)->next = 0u;
    }
    node->next = 0u;
    node->prev = 0u;
}
PORT(8c0b4f60) { dlist_unlink(c, c->r[4]); }

/* 0x8C0B4FC0: dlist_pop_after(head) -> unlinked next node or 0 */
static uint32_t dlist_pop_after(kr_ctx *c, uint32_t head_addr) {
    ENTER(0x8c0b4fc0u);
    FRAME(12);
    uint32_t next = VIEW(mrt_dlist_node, head_addr)->next;
    if (next == 0u) return 0u;
    dlist_unlink(c, next);
    return next;
}
PORT(8c0b4fc0) { c->r[0] = dlist_pop_after(c, c->r[4]); }

/* 0x8C0B5060: dlist_splice(dst, src) — move all nodes after src onto dst */
static void dlist_splice(kr_ctx *c, uint32_t dst_addr, uint32_t src_addr) {
    ENTER(0x8c0b5060u);
    FRAME(28);
    if (VIEW(mrt_dlist_node, src_addr)->next == 0u) return;
    for (;;) {
        uint32_t node = VIEW(mrt_dlist_node, src_addr)->next;
        dlist_unlink(c, node);
        dlist_insert_after(c, dst_addr, node);
        if (VIEW(mrt_dlist_node, src_addr)->next == 0u) return;
        SPEND(11);
    }
}
PORT(8c0b5060) { dlist_splice(c, c->r[4], c->r[5]); }

/* ---- menu framework (menu/menu.c) ------------------------------------------------------------ */

/* 0x8C0B50C0: menu_data_size() -> sizeof(mrt_menu) = 208 */
static uint32_t menu_data_size(kr_ctx *c) {
    ENTER(0x8c0b50c0u);
    return 208u;
}
PORT(8c0b50c0) { c->r[0] = menu_data_size(c); }

/* 0x8C0B50E0: menu_initialize(menu, opaque) */
static void menu_initialize(kr_ctx *c, uint32_t menu_addr, uint32_t opaque) {
    ENTER(0x8c0b50e0u);
    FRAME(16);
    if (menu_addr == 0u) {
        CALL(FN_ASSERT_MENU);
        return;
    }
    mrt_menu *m = EDIT(mrt_menu, menu_addr);
    m->opaque = opaque;
    m->sp = -1;
}
PORT(8c0b50e0) { menu_initialize(c, c->r[4], c->r[5]); }

/* 0x8C0B5120: menu_format(menu) */
static void menu_format(kr_ctx *c, uint32_t menu_addr) {
    ENTER(0x8c0b5120u);
    FRAME(12);
    if (menu_addr == 0u) {
        CALL(FN_ASSERT_MENU);
    }
}
PORT(8c0b5120) { menu_format(c, c->r[4]); }

/* 0x8C0B5160: menu_get_param(menu) -> stack[sp].param */
static uint32_t menu_get_param(kr_ctx *c, uint32_t menu_addr) {
    ENTER(0x8c0b5160u);
    FRAME(16);
    int32_t sp = menu_addr ? VIEW(mrt_menu, menu_addr)->sp : -1;
    if (menu_addr == 0u || sp < 0 || sp > 7) {
        CALL(FN_ASSERT_MENU);
    }
    if (menu_addr != 0u && sp >= 0 && sp <= 7) {
        return VIEW(mrt_menu, menu_addr)->stack[sp].param;
    }
    return 0u;
}
PORT(8c0b5160) { c->r[0] = menu_get_param(c, c->r[4]); }

/* 0x8C0B51E0: menu_set_param(menu, param) */
static void menu_set_param(kr_ctx *c, uint32_t menu_addr, uint32_t param) {
    ENTER(0x8c0b51e0u);
    FRAME(20);
    int32_t sp = menu_addr ? VIEW(mrt_menu, menu_addr)->sp : -1;
    if (menu_addr == 0u || sp < 0 || sp > 7) {
        CALL(FN_ASSERT_MENU);
    }
    if (menu_addr != 0u && sp >= 0 && sp <= 7) {
        EDIT(mrt_menu, menu_addr)->stack[sp].param = param;
    }
}
PORT(8c0b51e0) { menu_set_param(c, c->r[4], c->r[5]); }

/* 0x8C0B5260: menu_is_root(menu) -> sp == 0 */
static uint32_t menu_is_root(kr_ctx *c, uint32_t menu_addr) {
    ENTER(0x8c0b5260u);
    return VIEW(mrt_menu, menu_addr)->sp == 0 ? 1u : 0u;
}
PORT(8c0b5260) { c->r[0] = menu_is_root(c, c->r[4]); }

/* 0x8C0B5280: menu_is_current(menu, draw_fn) */
static void menu_is_current(kr_ctx *c, uint32_t menu_addr, uint32_t fn) {
    ENTER(0x8c0b5280u);
    FRAME(20);
    int32_t sp = menu_addr ? VIEW(mrt_menu, menu_addr)->sp : -1;
    if (menu_addr == 0u || fn == 0u || sp < 0 || sp > 7) {
        CALL(FN_ASSERT_MENU);
    }
    if (menu_addr != 0u && fn != 0u && sp >= 0 && sp <= 7) {
        c->r[0] = (VIEW(mrt_menu, menu_addr)->stack[sp].draw_fn == fn) ? 1u : 0u;
    }
}
PORT(8c0b5280) { menu_is_current(c, c->r[4], c->r[5]); }

/* 0x8C0B5300: menu_set_frame(menu, draw_fn, sel, param, pop_fn) */
static void menu_set_frame(kr_ctx *c, uint32_t menu_addr, uint32_t draw_fn,
                           int32_t sel, uint32_t param, uint32_t pop_fn) {
    ENTER(0x8c0b5300u);
    FRAME(28);
    int32_t sp = menu_addr ? VIEW(mrt_menu, menu_addr)->sp : -1;
    if (menu_addr == 0u || draw_fn == 0u || sp < 0 || sp > 7) {
        CALL(FN_ASSERT_MENU);
    }
    if (menu_addr != 0u && draw_fn != 0u && sp >= 0 && sp <= 7) {
        mrt_menu_frame *f = &EDIT(mrt_menu, menu_addr)->stack[sp];
        f->draw_fn = draw_fn;
        f->selection = sel;
        f->param = param;
        f->pop_fn = pop_fn;
    }
}
PORT(8c0b5300) {
    uint32_t pop_fn = *VIEW(uint32_t, c->r[15]);
    menu_set_frame(c, c->r[4], c->r[5], (int32_t)c->r[6], c->r[7], pop_fn);
}

/* 0x8C0B53A0: menu_set_root(menu, draw_fn, sel, param) */
static void menu_set_root(kr_ctx *c, uint32_t menu_addr, uint32_t draw_fn,
                          int32_t sel, uint32_t param) {
    ENTER(0x8c0b53a0u);
    FRAME(8);
    if (menu_addr != 0u && draw_fn != 0u) {
        EDIT(mrt_menu, menu_addr)->sp = 0;
        ON_STACK(4) {
            menu_set_frame(c, menu_addr, draw_fn, sel, param, 0u);
        }
    }
}
PORT(8c0b53a0) { menu_set_root(c, c->r[4], c->r[5], (int32_t)c->r[6], c->r[7]); }

/* 0x8C0B53E0: menu_push(menu, draw_fn, sel, pop_fn) */
static void menu_push(kr_ctx *c, uint32_t menu_addr, uint32_t draw_fn,
                      int32_t sel, uint32_t pop_fn) {
    ENTER(0x8c0b53e0u);
    FRAME(28);
    int32_t sp = menu_addr ? VIEW(mrt_menu, menu_addr)->sp : -1;
    if (menu_addr == 0u || draw_fn == 0u || sp < 0 || sp + 1 > 7) {
        CALL(FN_ASSERT_MENU);
    }
    if (menu_addr != 0u && draw_fn != 0u && sp >= 0 && sp + 1 <= 7) {
        mrt_menu *m = EDIT(mrt_menu, menu_addr);
        uint32_t prev_param = m->stack[sp].param;
        m->sp = sp + 1;
        ON_STACK(4) {
            menu_set_frame(c, menu_addr, draw_fn, sel, prev_param, pop_fn);
        }
    }
}
PORT(8c0b53e0) { menu_push(c, c->r[4], c->r[5], (int32_t)c->r[6], c->r[7]); }

/* 0x8C0B5480: menu_pop(menu) */
static void menu_pop(kr_ctx *c, uint32_t menu_addr) {
    ENTER(0x8c0b5480u);
    FRAME(16);
    int32_t sp = menu_addr ? VIEW(mrt_menu, menu_addr)->sp : 0;
    if (menu_addr == 0u || sp <= 0 || sp > 7) {
        CALL(FN_ASSERT_MENU);
    }
    if (menu_addr != 0u && sp > 0 && sp <= 7) {
        uint32_t pop_fn = VIEW(mrt_menu, menu_addr)->stack[sp].pop_fn;
        if (pop_fn != 0u) {
            c->r[4] = menu_addr;
            CALL(pop_fn);
        }
        mrt_menu *m = EDIT(mrt_menu, menu_addr);
        m->sp = m->sp - 1;
    }
}
PORT(8c0b5480) { menu_pop(c, c->r[4]); }

/* 0x8C0B5500: menu_item_back(menu, idx, cmd) — play back sound & pop on confirm */
static void menu_item_back(kr_ctx *c, uint32_t menu_addr, uint32_t cmd) {
    ENTER(0x8c0b5500u);
    FRAME(12);
    if ((cmd - 7u) <= 1u) {
        c->r[4] = 2u;
        CALL(FN_MENU_PLAY_SOUND);
        menu_pop(c, menu_addr);
    }
}
PORT(8c0b5500) { menu_item_back(c, c->r[4], c->r[6]); }

/* 0x8C0B5540: menu_item_back_clear_flag(menu, idx, cmd) */
static void menu_item_back_clear_flag(kr_ctx *c, uint32_t menu_addr, uint32_t cmd) {
    ENTER(0x8c0b5540u);
    FRAME(12);
    if ((cmd - 7u) <= 1u) {
        c->r[4] = 3u;
        CALL(FN_MENU_PLAY_SOUND);
        menu_pop(c, menu_addr);
        *EDIT(uint32_t, MENU_ACTIVE_FLAG) = 0u;
    }
}
PORT(8c0b5540) { menu_item_back_clear_flag(c, c->r[4], c->r[6]); }

/* 0x8C0B5580: menu_clear_items(menu) */
static void menu_clear_items(kr_ctx *c, uint32_t menu_addr) {
    ENTER(0x8c0b5580u);
    FRAME(12);
    if (menu_addr == 0u) {
        CALL(FN_ASSERT_MENU);
        return;
    }
    mrt_menu *m = EDIT(mrt_menu, menu_addr);
    for (int i = 0; i < 16; i++) {
        m->item_fn[i] = 0u;
        if (i < 15) SPEND(4);
    }
    m->nitems = 0;
    m->draw_y = 0;
}
PORT(8c0b5580) { menu_clear_items(c, c->r[4]); }

/* 0x8C0B55E0: menu_item(menu, idx, text_addr, callback) */
static void menu_item(kr_ctx *c, uint32_t menu_addr, int32_t idx,
                      uint32_t text_addr, uint32_t cb) {
    ENTER(0x8c0b55e0u);
    FRAME(32);
    int32_t sp = menu_addr ? VIEW(mrt_menu, menu_addr)->sp : 0;
    if (menu_addr == 0u || idx < 0 || idx > 15) {
        CALL(FN_ASSERT_MENU);
    }
    if (menu_addr != 0u && idx >= 0 && idx <= 15) {
        mrt_menu *m = EDIT(mrt_menu, menu_addr);
        if (text_addr != 0u) {
            if (cb == 0u) {
                c->r[4] = 95u;
                CALL(FN_FONT_SET_COLOR);
                if (idx > 0 && m->item_fn[idx] == 0u && *VIEW(int32_t, MENU_DISABLED_ITEM_FLAG) == 0) {
                    m->draw_y -= 8;
                }
            }
            c->r[4] = menu_addr;
            c->r[5] = (uint32_t)m->draw_y;
            c->r[6] = text_addr;
            c->r[7] = (idx == m->stack[sp].selection) ? 1u : 0u;
            CALL(FN_MENU_DRAW_LINE);
            m->draw_y += (int32_t)c->r[0];
            if (cb == 0u) {
                c->r[4] = 98u;
                CALL(FN_FONT_SET_COLOR);
                if (*VIEW(int32_t, MENU_DISABLED_ITEM_FLAG) == 0) {
                    m->draw_y += 8;
                }
            }
        }
        m->item_fn[idx] = cb;
        if (idx >= m->nitems) {
            m->nitems = idx + 1;
        }
    }
    if (cb == 0u) {
        int32_t *flag = EDIT(int32_t, MENU_DISABLED_ITEM_FLAG);
        if (*flag != 0) {
            *flag -= 1;
        }
    }
}
PORT(8c0b55e0) { menu_item(c, c->r[4], (int32_t)c->r[5], c->r[6], c->r[7]); }

/* 0x8C0B5700: menu_dispatch_item(menu, idx, cmd) */
static void menu_dispatch_item(kr_ctx *c, uint32_t menu_addr, int32_t idx, uint32_t cmd) {
    ENTER(0x8c0b5700u);
    FRAME(20);
    if (menu_addr == 0u || idx < 0 || idx > 15) {
        CALL(FN_ASSERT_MENU);
    }
    if (menu_addr != 0u && idx >= 0 && idx <= 15) {
        uint32_t fn = VIEW(mrt_menu, menu_addr)->item_fn[idx];
        if (fn != 0u) {
            c->r[4] = menu_addr;
            c->r[5] = (uint32_t)idx;
            c->r[6] = cmd;
            CALL(fn);
        }
    }
}
PORT(8c0b5700) { menu_dispatch_item(c, c->r[4], (int32_t)c->r[5], c->r[6]); }

/* 0x8C0B5780: menu_run(menu) — clear items and invoke current frame's draw/update callback */
static void menu_run(kr_ctx *c, uint32_t menu_addr) {
    ENTER(0x8c0b5780u);
    FRAME(20);
    int32_t sp = menu_addr ? VIEW(mrt_menu, menu_addr)->sp : -1;
    if (menu_addr == 0u || sp < 0 || sp > 7) {
        CALL(FN_ASSERT_MENU);
    }
    if (menu_addr != 0u && sp >= 0 && sp <= 7) {
        menu_clear_items(c, menu_addr);
        const mrt_menu_frame *f = &VIEW(mrt_menu, menu_addr)->stack[sp];
        c->r[4] = menu_addr;
        c->r[5] = (uint32_t)f->selection;
        CALL(f->draw_fn);
    }
}
PORT(8c0b5780) { menu_run(c, c->r[4]); }

/* 0x8C0B5820: menu_process(menu, sel, first, count) — poll input, dispatch item, move cursor */
static void menu_process(kr_ctx *c, uint32_t menu_addr, int32_t sel, int32_t first, int32_t count) {
    ENTER(0x8c0b5820u);
    FRAME(44);
    int32_t sp = menu_addr ? VIEW(mrt_menu, menu_addr)->sp : -1;
    if (menu_addr == 0u || sp < 0 || sp > 7) {
        CALL(FN_ASSERT_MENU);
    }
    if (menu_addr == 0u || sp < 0 || sp > 7) {
        return;
    }

    int32_t orig_sel = sel;
    c->r[4] = menu_addr;
    CALL(FN_MENU_POLL_INPUT);
    uint32_t cmd = c->r[0];

    mrt_menu *m = EDIT(mrt_menu, menu_addr);
    mrt_menu_frame *f = &m->stack[sp];
    f->selection = sel;

    if (m->item_fn[orig_sel] == 0u) {
        for (;;) {
            if (sel == count - 1) {
                f->selection = first;
            } else if (sel >= first && sel + 1 < count) {
                f->selection = f->selection + 1;
            }
            sel = f->selection;
            if (sel == orig_sel || m->item_fn[sel] != 0u) break;
            SPEND(23);
        }
    }

    int in_lo = (sel >= first);
    int in_hi = (count >= sel);
    if (in_lo && in_hi) {
        menu_dispatch_item(c, menu_addr, sel, cmd);
    }

    if (cmd == 3u) {
        if (sel == count - 1) {
            f->selection = first;
        } else if (in_lo && sel + 1 < count) {
            f->selection = f->selection + 1;
        }
        if (sel != f->selection) {
            c->r[4] = 1u;
            CALL(FN_MENU_PLAY_SOUND);
        }
        int32_t cur = f->selection;
        if (m->item_fn[cur] == 0u) {
            for (;;) {
                if (cur == count - 1) {
                    f->selection = first;
                } else if (cur >= first && cur + 1 < count) {
                    f->selection = cur + 1;
                }
                cur = f->selection;
                if (cur == orig_sel || m->item_fn[cur] != 0u) break;
                SPEND(23);
            }
        }
    } else if (cmd == 2u) {
        if (sel == first) {
            f->selection = count - 1;
        } else if (sel > first && in_hi) {
            f->selection = f->selection - 1;
        }
        if (sel != f->selection) {
            c->r[4] = 1u;
            CALL(FN_MENU_PLAY_SOUND);
        }
        int32_t cur = f->selection;
        if (m->item_fn[cur] == 0u) {
            for (;;) {
                if (cur == first) {
                    f->selection = count - 1;
                } else if (cur > first && cur <= count) {
                    f->selection = cur - 1;
                }
                cur = f->selection;
                if (cur == orig_sel || m->item_fn[cur] != 0u) break;
                SPEND(21);
            }
        }
    } else if (cmd > 3u) {
        if (cmd != 6u) {
            SPEND(18);
            return;
        }
        if (menu_is_root(c, menu_addr) != 0u) {
            SPEND(24);
            return;
        }
        c->r[4] = 2u;
        CALL(FN_MENU_PLAY_SOUND);
        menu_pop(c, menu_addr);
    }
}
PORT(8c0b5820) {
    menu_process(c, c->r[4], (int32_t)c->r[5], (int32_t)c->r[6], (int32_t)c->r[7]);
}

/* ---- pause / confirmation / options menus (menu/menus.c) ------------------------------------- */

/* 0x8C0B5AA0: menu_confirm_quit(menu, sel) */
static void menu_confirm_quit(kr_ctx *c, uint32_t menu_addr, int32_t sel) {
    ENTER(0x8c0b5aa0u);
    FRAME(32);
    menu_item(c, menu_addr, 0, localstr_get(c, 20u), 0u);
    menu_item(c, menu_addr, 1, localstr_get(c, 92u), 0u);
    menu_item(c, menu_addr, 2, localstr_get(c, 93u), FN_MENU_DO_QUIT);
    menu_item(c, menu_addr, 3, localstr_get(c, 94u), 0x8C0B5500u);
    menu_process(c, menu_addr, sel, 2, 4);
}
PORT(8c0b5aa0) { menu_confirm_quit(c, c->r[4], (int32_t)c->r[5]); }

/* 0x8C0B5B40: menu_confirm_quit_alt(menu, sel) */
static void menu_confirm_quit_alt(kr_ctx *c, uint32_t menu_addr, int32_t sel) {
    ENTER(0x8c0b5b40u);
    FRAME(32);
    menu_item(c, menu_addr, 0, localstr_get(c, 20u), 0u);
    menu_item(c, menu_addr, 1, localstr_get(c, 92u), 0u);
    menu_item(c, menu_addr, 2, localstr_get(c, 93u), FN_MENU_DO_QUIT);
    menu_item(c, menu_addr, 3, localstr_get(c, 94u), FN_MENU_CONFIRM_CANCEL);
    menu_process(c, menu_addr, sel, 2, 4);
}
PORT(8c0b5b40) { menu_confirm_quit_alt(c, c->r[4], (int32_t)c->r[5]); }

/* 0x8C0B5BE0: menu_item_open_quit_confirm(menu, idx, cmd) */
static void menu_item_open_quit_confirm(kr_ctx *c, uint32_t menu_addr, uint32_t cmd) {
    ENTER(0x8c0b5be0u);
    FRAME(12);
    if ((cmd - 7u) <= 1u) {
        c->r[4] = 3u;
        CALL(FN_MENU_PLAY_SOUND);
        menu_push(c, menu_addr, 0x8C0B5AA0u, 3, 0u);
    }
}
PORT(8c0b5be0) { menu_item_open_quit_confirm(c, c->r[4], c->r[6]); }

/* 0x8C0B5C20: menu_confirm_restart(menu, sel) */
static void menu_confirm_restart(kr_ctx *c, uint32_t menu_addr, int32_t sel) {
    ENTER(0x8c0b5c20u);
    FRAME(32);
    menu_item(c, menu_addr, 0, localstr_get(c, 90u), 0u);
    menu_item(c, menu_addr, 1, localstr_get(c, 92u), 0u);
    menu_item(c, menu_addr, 2, localstr_get(c, 93u), FN_MENU_DO_RESTART);
    menu_item(c, menu_addr, 3, localstr_get(c, 94u), 0x8C0B5500u);
    menu_process(c, menu_addr, sel, 2, 4);
}
PORT(8c0b5c20) { menu_confirm_restart(c, c->r[4], (int32_t)c->r[5]); }

/* 0x8C0B5CC0: menu_item_open_restart_confirm(menu, idx, cmd) */
static void menu_item_open_restart_confirm(kr_ctx *c, uint32_t menu_addr, uint32_t cmd) {
    ENTER(0x8c0b5cc0u);
    FRAME(12);
    if ((cmd - 7u) <= 1u) {
        c->r[4] = 3u;
        CALL(FN_MENU_PLAY_SOUND);
        menu_push(c, menu_addr, 0x8C0B5C20u, 3, 0u);
    }
}
PORT(8c0b5cc0) { menu_item_open_restart_confirm(c, c->r[4], c->r[6]); }

/* 0x8C0B5D00: menu_item_toggle_sound_mode(menu, idx, cmd) */
static void menu_item_toggle_sound_mode(kr_ctx *c, uint32_t cmd) {
    ENTER(0x8c0b5d00u);
    FRAME(16);
    if ((cmd - 7u) <= 1u || cmd == 4u || cmd == 5u) {
        CALL(FN_SOUND_GET_STEREO);
        uint32_t new_mode = (c->r[0] == 0u) ? 1u : 0u;
        c->r[4] = 0x4000u;
        CALL(FN_SY_MALLOC);
        uint32_t cfg_buf = c->r[0];
        c->r[4] = cfg_buf;
        CALL(FN_SY_CFG_INIT);
        c->r[4] = new_mode ^ 1u;
        CALL(FN_SY_CFG_SET_SOUND);
        if (c->r[0] == 0u) {
            c->r[4] = new_mode;
            CALL(FN_SOUND_SET_STEREO);
        }
        CALL(FN_SY_CFG_EXIT);
        c->r[4] = cfg_buf;
        CALL(FN_SY_FREE);
        c->r[4] = 3u;
        CALL(FN_MENU_PLAY_SOUND);
    }
}
PORT(8c0b5d00) { menu_item_toggle_sound_mode(c, c->r[6]); }

/* 0x8C0B5DA0: menu_add_volume_item(menu, idx, label) */
static void menu_add_volume_item(kr_ctx *c, uint32_t menu_addr, int32_t idx, uint32_t label) {
    ENTER(0x8c0b5da0u);
    FRAME(52);
    uint32_t buf = IN_FRAME(0);
    c->r[4] = menu_addr;
    c->r[5] = (uint32_t)idx;
    CALL(FN_MENU_GET_VOLUME);
    uint32_t val = c->r[0];
    ON_STACK(12) {
        *EDIT(uint32_t, c->r[15] + 0u) = FMT_STR_INT;
        *EDIT(uint32_t, c->r[15] + 4u) = label;
        *EDIT(uint32_t, c->r[15] + 8u) = val;
        c->r[4] = buf;
        CALL(FN_SPRINTF);
        c->r[4] = buf;
        CALL(FN_STRLEN);
    }
    if (c->r[0] > 31u) {
        CALL(FN_ASSERT_MENU);
    }
    menu_item(c, menu_addr, idx, buf, FN_MENU_ADJ_VOLUME);
}
PORT(8c0b5da0) { menu_add_volume_item(c, c->r[4], (int32_t)c->r[5], c->r[6]); }

/* 0x8C0B5E40: menu_item_toggle_display_mode(menu, idx, cmd) */
static void menu_item_toggle_display_mode(kr_ctx *c, uint32_t cmd) {
    ENTER(0x8c0b5e40u);
    if ((cmd - 7u) <= 1u || cmd == 4u || cmd == 5u) {
        uint32_t cur = *VIEW(uint32_t, MENU_DISPLAY_MODE_CUR);
        *EDIT(uint32_t, MENU_DISPLAY_MODE_REQ) = (cur == 56u) ? 58u : 56u;
    }
}
PORT(8c0b5e40) { menu_item_toggle_display_mode(c, c->r[6]); }

/* 0x8C0B5EA0: menu_add_sound_mode_item(menu, idx, label, on_str, off_str) */
static void menu_add_sound_mode_item(kr_ctx *c, uint32_t menu_addr, int32_t idx,
                                     uint32_t label, uint32_t on_str, uint32_t off_str) {
    ENTER(0x8c0b5ea0u);
    FRAME(56);
    uint32_t buf = IN_FRAME(0);
    CALL(FN_SOUND_GET_STEREO);
    uint32_t state_str = c->r[0] ? on_str : off_str;
    ON_STACK(12) {
        *EDIT(uint32_t, c->r[15] + 0u) = FMT_STR_STR;
        *EDIT(uint32_t, c->r[15] + 4u) = label;
        *EDIT(uint32_t, c->r[15] + 8u) = state_str;
        c->r[4] = buf;
        CALL(FN_SPRINTF);
        c->r[4] = buf;
        CALL(FN_STRLEN);
    }
    if (c->r[0] > 31u) {
        CALL(FN_ASSERT_MENU);
    }
    menu_item(c, menu_addr, idx, buf, 0x8C0B5D00u);
}
PORT(8c0b5ea0) {
    uint32_t off_str = *VIEW(uint32_t, c->r[15]);
    menu_add_sound_mode_item(c, c->r[4], (int32_t)c->r[5], c->r[6], c->r[7], off_str);
}

/* 0x8C0B5F40: menu_add_display_mode_item(menu, idx, label, str56, str58) */
static void menu_add_display_mode_item(kr_ctx *c, uint32_t menu_addr, int32_t idx,
                                       uint32_t label, uint32_t str56, uint32_t str58) {
    ENTER(0x8c0b5f40u);
    FRAME(48);
    uint32_t buf = IN_FRAME(0);
    uint32_t state_str = (*VIEW(uint32_t, MENU_DISPLAY_MODE_CUR) == 56u) ? str56 : str58;
    ON_STACK(12) {
        *EDIT(uint32_t, c->r[15] + 0u) = FMT_STR_STR;
        *EDIT(uint32_t, c->r[15] + 4u) = label;
        *EDIT(uint32_t, c->r[15] + 8u) = state_str;
        c->r[4] = buf;
        CALL(FN_SPRINTF);
        c->r[4] = buf;
        CALL(FN_STRLEN);
    }
    if (c->r[0] > 31u) {
        CALL(FN_ASSERT_MENU);
    }
    menu_item(c, menu_addr, idx, buf, 0x8C0B5E40u);
}
PORT(8c0b5f40) {
    uint32_t str58 = *VIEW(uint32_t, c->r[15]);
    menu_add_display_mode_item(c, c->r[4], (int32_t)c->r[5], c->r[6], c->r[7], str58);
}

/* 0x8C0B5FE0: menu_options(menu, sel) */
static void menu_options(kr_ctx *c, uint32_t menu_addr, int32_t sel) {
    ENTER(0x8c0b5fe0u);
    FRAME(36);
    menu_item(c, menu_addr, 0, localstr_get(c, 38u), 0u);
    menu_add_volume_item(c, menu_addr, 1, localstr_get(c, 51u));
    menu_add_volume_item(c, menu_addr, 2, localstr_get(c, 31u));
    menu_add_volume_item(c, menu_addr, 3, localstr_get(c, 53u));
    uint32_t s59 = localstr_get(c, 59u);
    uint32_t s60 = localstr_get(c, 60u);
    uint32_t s61 = localstr_get(c, 61u);
    ON_STACK(4) {
        menu_add_sound_mode_item(c, menu_addr, 4, s59, s60, s61);
    }

    int32_t idx = 5;
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    CALL(FN_MENU_GET_PLAYER);
    uint32_t player = c->r[0];
    if (*VIEW(int8_t, gt + player + 0x17DDCu) != 0) {
        int16_t cam_mode = *VIEW(int16_t, gt + 0x18104u);
        uint32_t cam_str = localstr_get(c, (cam_mode == 6) ? 65u : 66u);
        idx = 6;
        menu_item(c, menu_addr, 5, cam_str, FN_MENU_TOGGLE_CAMERA);
    }

    CALL(FN_MENU_HAS_VIBRATION);
    if (c->r[0] != 0u) {
        CALL(FN_MENU_GET_VIBRATION);
        uint32_t vib_str = localstr_get(c, c->r[0] ? 21u : 22u);
        menu_item(c, menu_addr, idx, vib_str, FN_MENU_TOGGLE_VIB);
        idx++;
    } else {
        *EDIT(int32_t, MENU_DISABLED_ITEM_FLAG) = 1;
        uint32_t vib_str = localstr_get(c, 22u);
        menu_item(c, menu_addr, idx, vib_str, 0u);
        idx++;
    }

    if (*VIEW(uint32_t, MENU_DISPLAY_MODE_CAP) == 58u) {
        uint32_t s62 = localstr_get(c, 62u);
        uint32_t s63 = localstr_get(c, 63u);
        uint32_t s64 = localstr_get(c, 64u);
        ON_STACK(4) {
            menu_add_display_mode_item(c, menu_addr, idx, s62, s63, s64);
        }
        idx++;
    }

    menu_item(c, menu_addr, idx, localstr_get(c, 27u), 0x8C0B5540u);
    menu_process(c, menu_addr, sel, 1, idx + 1);
}
PORT(8c0b5fe0) { menu_options(c, c->r[4], (int32_t)c->r[5]); }

/* 0x8C0B61E0: menu_item_open_options_pause(menu, idx, cmd) */
static void menu_item_open_options_pause(kr_ctx *c, uint32_t menu_addr, uint32_t cmd) {
    ENTER(0x8c0b61e0u);
    FRAME(16);
    if ((cmd - 7u) <= 1u) {
        c->r[4] = 3u;
        CALL(FN_MENU_PLAY_SOUND);
        menu_push(c, menu_addr, 0x8C0B5FE0u, 1, 0u);
        uint32_t param = menu_get_param(c, menu_addr);
        menu_set_param(c, menu_addr, param - 56u);
    }
}
PORT(8c0b61e0) { menu_item_open_options_pause(c, c->r[4], c->r[6]); }

/* 0x8C0B6240: menu_item_open_options_frontend(menu, idx, cmd) */
static void menu_item_open_options_frontend(kr_ctx *c, uint32_t menu_addr, uint32_t cmd) {
    ENTER(0x8c0b6240u);
    FRAME(16);
    if ((cmd - 7u) <= 1u) {
        c->r[4] = 3u;
        CALL(FN_MENU_PLAY_SOUND);
        menu_push(c, menu_addr, 0x8C0B5FE0u, 1, 0u);
        if (*VIEW(uint32_t, MENU_PLAYERS_FLAG) != 2u) {
            uint32_t param = menu_get_param(c, menu_addr);
            menu_set_param(c, menu_addr, param - 16u);
        }
    }
}
PORT(8c0b6240) { menu_item_open_options_frontend(c, c->r[4], c->r[6]); }

/* 0x8C0B62C0..0x8C0B6640: menu_item_select_mc_slot_0..7(menu, idx, cmd) */
static void menu_item_select_mc_slot(kr_ctx *c, uint32_t entry, uint32_t menu_addr,
                                     uint32_t slot, uint32_t cmd) {
    ENTER(entry);
    FRAME(24);
    if ((cmd - 7u) <= 1u) {
        c->r[4] = menu_addr;
        CALL(FN_MENU_GET_MEMCARD);
        c->r[4] = c->r[0];
        c->r[5] = slot;
        CALL(FN_MC_SET_SLOT);
        menu_item_back(c, menu_addr, cmd);
        c->r[4] = menu_addr;
        c->r[5] = 1u;
        c->r[6] = 7u;
        CALL(FN_MC_SELECT_ACTION);
    }
}
PORT(8c0b62c0) { menu_item_select_mc_slot(c, 0x8c0b62c0u, c->r[4], 0u, c->r[6]); }
PORT(8c0b6340) { menu_item_select_mc_slot(c, 0x8c0b6340u, c->r[4], 1u, c->r[6]); }
PORT(8c0b63c0) { menu_item_select_mc_slot(c, 0x8c0b63c0u, c->r[4], 2u, c->r[6]); }
PORT(8c0b6440) { menu_item_select_mc_slot(c, 0x8c0b6440u, c->r[4], 3u, c->r[6]); }
PORT(8c0b64c0) { menu_item_select_mc_slot(c, 0x8c0b64c0u, c->r[4], 4u, c->r[6]); }
PORT(8c0b6540) { menu_item_select_mc_slot(c, 0x8c0b6540u, c->r[4], 5u, c->r[6]); }
PORT(8c0b65c0) { menu_item_select_mc_slot(c, 0x8c0b65c0u, c->r[4], 6u, c->r[6]); }
PORT(8c0b6640) { menu_item_select_mc_slot(c, 0x8c0b6640u, c->r[4], 7u, c->r[6]); }

/* Forward declarations for menuutil.c helpers defined below */
static uint32_t menu_get_gt(kr_ctx *c, uint32_t menu_addr);
static uint32_t menu_get_memcard(kr_ctx *c, uint32_t menu_addr);
static void menu_play_sound(kr_ctx *c, uint32_t sfx_idx);
static uint32_t menu_draw_centered(kr_ctx *c, uint32_t gt, int32_t y, uint32_t str_addr, uint32_t style);
static uint32_t menu_get_player(kr_ctx *c);
static void menu_set_player_1based(kr_ctx *c, int32_t player1);
static void menu_enable_splitscreen_flag(kr_ctx *c, uint32_t menu_addr);
static void menu_clear_splitscreen_flag(kr_ctx *c, uint32_t menu_addr);
static void menu_resume_game(kr_ctx *c, uint32_t menu_addr, uint32_t cmd);
static void menu_goto_select(kr_ctx *c, uint32_t menu_addr);

/* ---- frontend / mode / save-slot / pause / post-race menus (menu/menus.c) ------------------ */

/* 0x8C0B66C0: menu_mc_load_slot_picker(menu, sel) */
static void menu_mc_load_slot_picker(kr_ctx *c, uint32_t menu_addr, int32_t sel) {
    ENTER(0x8c0b66c0u);
    FRAME(36);
    static const uint32_t slot_cbs[8] = {
        0x8C0B62C0u, 0x8C0B6340u, 0x8C0B63C0u, 0x8C0B6440u,
        0x8C0B64C0u, 0x8C0B6540u, 0x8C0B65C0u, 0x8C0B6640u,
    };
    CALL(FN_VMU_GET_MASK);
    if (*VIEW(uint32_t, MENU_VMU_MASK_CACHE) != c->r[0]) {
        *EDIT(int32_t, MENU_LOAD_SLOT_COUNT) = 0;
        *EDIT(int32_t, MENU_LOAD_SLOT_FIRST) = -1;
        for (int32_t i = 0; i < 8; i++) {
            c->r[4] = (uint32_t)i;
            c->r[5] = 0u;
            CALL(FN_MC_PROBE_SLOT);
            uint32_t ok = (c->r[0] == 8u) ? 1u : 0u;
            *EDIT(uint32_t, MENU_LOAD_SLOT_VALID + (uint32_t)i * 4u) = ok;
            if (ok) {
                if (*VIEW(int32_t, MENU_LOAD_SLOT_FIRST) == -1) {
                    *EDIT(int32_t, MENU_LOAD_SLOT_FIRST) = i;
                }
                *EDIT(int32_t, MENU_LOAD_SLOT_COUNT) += 1;
            }
            if (i < 7) SPEND(22);
        }
        sel = *VIEW(int32_t, MENU_LOAD_SLOT_FIRST);
        CALL(FN_VMU_GET_MASK);
        *EDIT(uint32_t, MENU_VMU_MASK_CACHE) = c->r[0];
    }
    menu_set_param(c, menu_addr, (uint32_t)-32);
    int32_t count = *VIEW(int32_t, MENU_LOAD_SLOT_COUNT);
    if (count > 1) {
        uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        menu_draw_centered(c, gt, 16, localstr_get(c, 76u), 2u);
        *EDIT(int32_t, MENU_DISABLED_ITEM_FLAG) = 8 - *VIEW(int32_t, MENU_LOAD_SLOT_COUNT);
        for (int32_t i = 0; i < 8; i++) {
            uint32_t str = localstr_get(c, 77u + (uint32_t)i);
            uint32_t cb = (*VIEW(uint32_t, MENU_LOAD_SLOT_VALID + (uint32_t)i * 4u) != 0u) ? slot_cbs[i] : 0u;
            menu_item(c, menu_addr, i, str, cb);
        }
        menu_item(c, menu_addr, 8, localstr_get(c, 12u), 0x8C0B5500u);
        menu_process(c, menu_addr, sel, *VIEW(int32_t, MENU_LOAD_SLOT_FIRST), 9);
    } else if (*VIEW(int32_t, MENU_LOAD_SLOT_FIRST) >= 0) {
        uint32_t mc = menu_get_memcard(c, menu_addr);
        c->r[4] = mc;
        c->r[5] = (uint32_t)*VIEW(int32_t, MENU_LOAD_SLOT_FIRST);
        CALL(FN_MC_SET_SLOT);
        menu_item_back(c, menu_addr, 7u);
        c->r[4] = menu_addr;
        c->r[5] = 1u;
        c->r[6] = 7u;
        CALL(FN_MC_SELECT_ACTION);
    } else {
        menu_item_back(c, menu_addr, 7u);
    }
}
PORT(8c0b66c0) { menu_mc_load_slot_picker(c, c->r[4], (int32_t)c->r[5]); }

/* 0x8C0B69A0: menu_item_open_load_slots(menu, idx, cmd) */
static void menu_item_open_load_slots(kr_ctx *c, uint32_t menu_addr, uint32_t cmd) {
    ENTER(0x8c0b69a0u);
    FRAME(24);
    if ((cmd - 7u) <= 1u) {
        menu_play_sound(c, 3u);
        uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        menu_draw_centered(c, gt, 194, localstr_get(c, 28u), 2u);
        *EDIT(uint32_t, MENU_VMU_MASK_CACHE) = 0x8FFFFFFFu;
        menu_push(c, menu_addr, 0x8C0B66C0u, 1, 0u);
    }
}
PORT(8c0b69a0) { menu_item_open_load_slots(c, c->r[4], c->r[6]); }

/* 0x8C0B6A40: menu_new_or_load(menu, sel) */
static void menu_new_or_load(kr_ctx *c, uint32_t menu_addr, int32_t sel) {
    ENTER(0x8c0b6a40u);
    FRAME(36);
    CALL(FN_VMU_GET_MASK);
    if (*VIEW(uint32_t, MENU_VMU_MASK_CACHE) != c->r[0]) {
        *EDIT(uint32_t, MENU_HAS_ANY_SAVE) = 0u;
        for (int32_t i = 0; i < 8; i++) {
            c->r[4] = (uint32_t)i;
            c->r[5] = 0u;
            CALL(FN_MC_PROBE_SLOT);
            uint32_t found = (c->r[0] == 8u) ? 1u : 0u;
            *EDIT(uint32_t, MENU_HAS_ANY_SAVE) = found;
            if (i == 7 || found != 0u) break;
            SPEND(13);
        }
        CALL(FN_VMU_GET_MASK);
        *EDIT(uint32_t, MENU_VMU_MASK_CACHE) = c->r[0];
    }
    menu_item(c, menu_addr, 0, localstr_get(c, 32u), FN_MC_SELECT_ACTION);
    if (*VIEW(uint32_t, MENU_HAS_ANY_SAVE) != 0u) {
        menu_item(c, menu_addr, 1, localstr_get(c, 45u), 0x8C0B69A0u);
    } else {
        *EDIT(int32_t, MENU_DISABLED_ITEM_FLAG) = 1;
        menu_item(c, menu_addr, 1, localstr_get(c, 45u), 0u);
    }
    menu_item(c, menu_addr, 2, localstr_get(c, 12u), 0x8C0B5500u);
    menu_process(c, menu_addr, sel, 0, 3);
}
PORT(8c0b6a40) { menu_new_or_load(c, c->r[4], (int32_t)c->r[5]); }

/* 0x8C0B6B80: menu_open_new_or_load(menu) */
static void menu_open_new_or_load(kr_ctx *c, uint32_t menu_addr) {
    ENTER(0x8c0b6b80u);
    FRAME(20);
    menu_play_sound(c, 3u);
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    menu_draw_centered(c, gt, 194, localstr_get(c, 28u), 2u);
    *EDIT(uint32_t, MENU_VMU_MASK_CACHE) = 0x8FFFFFFFu;
    menu_push(c, menu_addr, 0x8C0B6A40u, 0, 0u);
}
PORT(8c0b6b80) { menu_open_new_or_load(c, c->r[4]); }

/* 0x8C0B6C00: menu_item_adventure(menu, idx, cmd) */
static void menu_item_adventure(kr_ctx *c, uint32_t menu_addr, uint32_t cmd) {
    ENTER(0x8c0b6c00u);
    FRAME(24);
    if ((cmd - 7u) <= 1u) {
        menu_clear_splitscreen_flag(c, menu_addr);
        *EDIT(uint32_t, MENU_NUM_PLAYERS) = 1u;
        *EDIT(uint32_t, MENU_GAME_MODE) = 1u;
        CALL(FN_KART_INIT_ADV);
        menu_open_new_or_load(c, menu_addr);
    }
}
PORT(8c0b6c00) { menu_item_adventure(c, c->r[4], c->r[6]); }

/* 0x8C0B6C80, 0x8C0B6CE0, 0x8C0B6D40: menu_item_vs_2p / 3p / 4p */
static void menu_item_vs_players(kr_ctx *c, uint32_t entry, uint32_t menu_addr,
                                 uint32_t players, uint32_t cmd) {
    ENTER(entry);
    FRAME(12);
    if ((cmd - 7u) <= 1u) {
        menu_enable_splitscreen_flag(c, menu_addr);
        *EDIT(uint32_t, MENU_NUM_PLAYERS) = players;
        *EDIT(uint32_t, MENU_GAME_MODE) = 2u;
        CALL(FN_KART_INIT_VS);
        menu_goto_select(c, menu_addr);
    }
}
PORT(8c0b6c80) { menu_item_vs_players(c, 0x8c0b6c80u, c->r[4], 2u, c->r[6]); }
PORT(8c0b6ce0) { menu_item_vs_players(c, 0x8c0b6ce0u, c->r[4], 3u, c->r[6]); }
PORT(8c0b6d40) { menu_item_vs_players(c, 0x8c0b6d40u, c->r[4], 4u, c->r[6]); }

/* 0x8C0B6DA0: menu_vs_select(menu, sel) */
static void menu_vs_select(kr_ctx *c, uint32_t menu_addr, int32_t sel) {
    ENTER(0x8c0b6da0u);
    FRAME(36);
    CALL(FN_PAD_GET_COUNT);
    int32_t pads = (int32_t)c->r[0];
    if (pads <= 1) {
        menu_pop(c, menu_addr);
        return;
    }
    menu_item(c, menu_addr, 0, localstr_get(c, 72u), 0x8C0B6C80u);
    if (pads > 2) {
        menu_item(c, menu_addr, 1, localstr_get(c, 73u), 0x8C0B6CE0u);
    } else {
        *EDIT(int32_t, MENU_DISABLED_ITEM_FLAG) = 1;
        menu_item(c, menu_addr, 1, localstr_get(c, 73u), 0u);
    }
    if (pads > 3) {
        menu_item(c, menu_addr, 2, localstr_get(c, 74u), 0x8C0B6D40u);
    } else {
        *EDIT(int32_t, MENU_DISABLED_ITEM_FLAG) = 1;
        menu_item(c, menu_addr, 2, localstr_get(c, 74u), 0u);
    }
    menu_item(c, menu_addr, 3, localstr_get(c, 12u), 0x8C0B5500u);
    menu_process(c, menu_addr, sel, 0, 4);
}
PORT(8c0b6da0) { menu_vs_select(c, c->r[4], (int32_t)c->r[5]); }

/* 0x8C0B6F00: menu_item_open_vs(menu, idx, cmd) */
static void menu_item_open_vs(kr_ctx *c, uint32_t menu_addr, uint32_t cmd) {
    ENTER(0x8c0b6f00u);
    FRAME(8);
    if ((cmd - 7u) <= 1u) {
        menu_push(c, menu_addr, 0x8C0B6DA0u, 0, 0u);
    }
}
PORT(8c0b6f00) { menu_item_open_vs(c, c->r[4], c->r[6]); }

/* 0x8C0B6F40: menu_item_time_trial(menu, idx, cmd) */
static void menu_item_time_trial(kr_ctx *c, uint32_t menu_addr, uint32_t cmd) {
    ENTER(0x8c0b6f40u);
    FRAME(20);
    if ((cmd - 7u) <= 1u) {
        menu_clear_splitscreen_flag(c, menu_addr);
        *EDIT(uint32_t, MENU_GAME_MODE) = 3u;
        CALL(FN_KART_INIT_TT);
        menu_open_new_or_load(c, menu_addr);
    }
}
PORT(8c0b6f40) { menu_item_time_trial(c, c->r[4], c->r[6]); }

/* 0x8C0B6FA0: menu_item_high_scores(menu, idx, cmd) */
static void menu_item_high_scores(kr_ctx *c, uint32_t menu_addr, uint32_t cmd) {
    ENTER(0x8c0b6fa0u);
    FRAME(20);
    if ((cmd - 7u) <= 1u) {
        c->r[4] = 1u;
        CALL(FN_HIGHSCORE_SET_MODE);
        menu_item_open_load_slots(c, menu_addr, cmd);
    }
}
PORT(8c0b6fa0) { menu_item_high_scores(c, c->r[4], c->r[6]); }

/* 0x8C0B7000: menu_main(menu, sel) */
static void menu_main(kr_ctx *c, uint32_t menu_addr, int32_t sel) {
    ENTER(0x8c0b7000u);
    FRAME(36);
    *EDIT(int32_t, MENU_DISABLED_ITEM_FLAG) = 0;
    c->r[4] = 0u;
    CALL(FN_HIGHSCORE_SET_MODE);
    menu_item(c, menu_addr, 0, localstr_get(c, 68u), 0x8C0B6C00u);
    CALL(FN_PAD_GET_COUNT);
    if ((int32_t)c->r[0] > 1) {
        menu_item(c, menu_addr, 1, localstr_get(c, 69u), 0x8C0B6F00u);
    } else {
        *EDIT(int32_t, MENU_DISABLED_ITEM_FLAG) = 1;
        menu_item(c, menu_addr, 1, localstr_get(c, 69u), 0u);
    }
    menu_item(c, menu_addr, 2, localstr_get(c, 70u), 0x8C0B6F40u);
    uint32_t hs_ok = (*VIEW(uint32_t, MENU_MC_FLAG_C) & *VIEW(uint32_t, MENU_MC_FLAG_B) & *VIEW(uint32_t, MENU_MC_FLAG_D));
    if (hs_ok != 0u) {
        menu_item(c, menu_addr, 3, localstr_get(c, 71u), 0x8C0B6FA0u);
    } else {
        *EDIT(int32_t, MENU_DISABLED_ITEM_FLAG) = 1;
        menu_item(c, menu_addr, 3, localstr_get(c, 71u), 0u);
    }
    menu_item(c, menu_addr, 4, localstr_get(c, 38u), 0x8C0B61E0u);
    menu_process(c, menu_addr, sel, 0, 5);
}
PORT(8c0b7000) { menu_main(c, c->r[4], (int32_t)c->r[5]); }

/* 0x8C0B7160: menu_item_press_start(menu, idx, cmd) */
static void menu_item_press_start(kr_ctx *c, uint32_t menu_addr) {
    ENTER(0x8c0b7160u);
    FRAME(20);
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    int32_t pad = 0;
    for (;;) {
        if ((*VIEW(uint32_t, gt + 0x17DE4u + (uint32_t)pad * 20u) & 0x4000u) != 0u) break;
        if (pad + 1 > 3) {
            pad++;
            break;
        }
        pad++;
        SPEND(7);
    }
    if (pad <= 3) {
        menu_set_player_1based(c, 1);
        c->r[4] = (uint32_t)pad;
        CALL(FN_PAD_GET_PORT);
        c->r[4] = c->r[0];
        CALL(FN_PAD_SET_PRIMARY);
        c->r[4] = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        CALL(FN_PAD_INIT_GAME);
        menu_set_root(c, menu_addr, 0x8C0B7000u, 0, 34u);
    }
}
PORT(8c0b7160) { menu_item_press_start(c, c->r[4]); }

/* 0x8C0B7200: menu_title_screen(menu, sel) */
static void menu_title_screen(kr_ctx *c, uint32_t menu_addr, int32_t sel) {
    ENTER(0x8c0b7200u);
    FRAME(20);
    c->r[4] = 0u;
    CALL(FN_HIGHSCORE_SET_MODE);
    menu_item(c, menu_addr, 0, localstr_get(c, 67u), 0x8C0B7160u);
    menu_process(c, menu_addr, sel, 0, 1);
}
PORT(8c0b7200) { menu_title_screen(c, c->r[4], (int32_t)c->r[5]); }

/* 0x8C0B7280..0x8C0B7600: menu_item_save_mc_slot_0..7(menu, idx, cmd) */
static void menu_item_save_mc_slot(kr_ctx *c, uint32_t entry, uint32_t frame_bytes,
                                   uint32_t menu_addr, uint32_t slot, uint32_t cmd) {
    ENTER(entry);
    FRAME(frame_bytes);
    if ((cmd - 7u) <= 1u) {
        uint32_t mc = menu_get_memcard(c, menu_addr);
        c->r[4] = mc;
        c->r[5] = slot;
        CALL(FN_MC_SET_SLOT);
        menu_item_back(c, menu_addr, cmd);
        c->r[4] = menu_addr;
        c->r[5] = 0u;
        c->r[6] = 7u;
        CALL(FN_MC_SAVE_ACTION);
    }
}
PORT(8c0b7280) { menu_item_save_mc_slot(c, 0x8c0b7280u, 20u, c->r[4], 0u, c->r[6]); }
PORT(8c0b7300) { menu_item_save_mc_slot(c, 0x8c0b7300u, 24u, c->r[4], 1u, c->r[6]); }
PORT(8c0b7380) { menu_item_save_mc_slot(c, 0x8c0b7380u, 20u, c->r[4], 2u, c->r[6]); }
PORT(8c0b7400) { menu_item_save_mc_slot(c, 0x8c0b7400u, 20u, c->r[4], 3u, c->r[6]); }
PORT(8c0b7480) { menu_item_save_mc_slot(c, 0x8c0b7480u, 20u, c->r[4], 4u, c->r[6]); }
PORT(8c0b7500) { menu_item_save_mc_slot(c, 0x8c0b7500u, 20u, c->r[4], 5u, c->r[6]); }
PORT(8c0b7580) { menu_item_save_mc_slot(c, 0x8c0b7580u, 20u, c->r[4], 6u, c->r[6]); }
PORT(8c0b7600) { menu_item_save_mc_slot(c, 0x8c0b7600u, 20u, c->r[4], 7u, c->r[6]); }

/* 0x8C0B7680: menu_mc_save_slot_picker(menu, sel) */
static void menu_mc_save_slot_picker(kr_ctx *c, uint32_t menu_addr, int32_t sel) {
    ENTER(0x8c0b7680u);
    FRAME(44);
    static const uint32_t save_cbs[8] = {
        0x8C0B7280u, 0x8C0B7300u, 0x8C0B7380u, 0x8C0B7400u,
        0x8C0B7480u, 0x8C0B7500u, 0x8C0B7580u, 0x8C0B7600u,
    };
    CALL(FN_VMU_GET_MASK);
    if (*VIEW(uint32_t, MENU_VMU_MASK_CACHE) != c->r[0]) {
        *EDIT(int32_t, MENU_SAVE_SLOT_COUNT) = 0;
        *EDIT(int32_t, MENU_SAVE_SLOT_FIRST) = -1;
        *EDIT(int32_t, MENU_SAVE_BEST_ERR) = 1;
        for (int32_t i = 0; i < 8; i++) {
            c->r[4] = (uint32_t)i;
            c->r[5] = 1u;
            CALL(FN_MC_PROBE_SLOT);
            uint32_t res = c->r[0];
            if (res == 8u) {
                *EDIT(uint32_t, MENU_SAVE_SLOT_VALID + (uint32_t)i * 4u) = 1u;
                if (*VIEW(int32_t, MENU_SAVE_SLOT_FIRST) == -1) {
                    *EDIT(int32_t, MENU_SAVE_SLOT_FIRST) = i;
                }
                *EDIT(int32_t, MENU_SAVE_SLOT_COUNT) += 1;
            } else {
                *EDIT(uint32_t, MENU_SAVE_SLOT_VALID + (uint32_t)i * 4u) = 0u;
                int32_t cur_err = *VIEW(int32_t, MENU_SAVE_BEST_ERR);
                if (res == 6u ||
                    (res == 3u && (uint32_t)(cur_err - 1) <= 1u) ||
                    (res == 2u && cur_err == 1)) {
                    *EDIT(int32_t, MENU_SAVE_BEST_ERR) = (int32_t)res;
                }
            }
            if (i < 7) SPEND(55);
        }
        sel = *VIEW(int32_t, MENU_SAVE_SLOT_FIRST);
        CALL(FN_VMU_GET_MASK);
        *EDIT(uint32_t, MENU_VMU_MASK_CACHE) = c->r[0];
    }
    menu_set_param(c, menu_addr, (uint32_t)-32);
    int32_t count = *VIEW(int32_t, MENU_SAVE_SLOT_COUNT);
    if (count > 1) {
        uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        menu_draw_centered(c, gt, 16, localstr_get(c, 75u), 2u);
        *EDIT(int32_t, MENU_DISABLED_ITEM_FLAG) = 8 - *VIEW(int32_t, MENU_SAVE_SLOT_COUNT);
        for (int32_t i = 0; i < 8; i++) {
            uint32_t str = localstr_get(c, 77u + (uint32_t)i);
            uint32_t cb = (*VIEW(uint32_t, MENU_SAVE_SLOT_VALID + (uint32_t)i * 4u) != 0u) ? save_cbs[i] : 0u;
            menu_item(c, menu_addr, i, str, cb);
        }
        menu_item(c, menu_addr, 8, localstr_get(c, 12u), 0x8C0B5500u);
        menu_process(c, menu_addr, sel, *VIEW(int32_t, MENU_SAVE_SLOT_FIRST), 9);
    } else if (count == 1) {
        uint32_t mc = menu_get_memcard(c, menu_addr);
        c->r[4] = mc;
        c->r[5] = (uint32_t)*VIEW(int32_t, MENU_SAVE_SLOT_FIRST);
        CALL(FN_MC_SET_SLOT);
        menu_item_back(c, menu_addr, 7u);
        c->r[4] = menu_addr;
        c->r[5] = 0u;
        c->r[6] = 7u;
        CALL(FN_MC_SAVE_ACTION);
    } else {
        menu_set_param(c, menu_addr, (uint32_t)-20);
        int32_t err = *VIEW(int32_t, MENU_SAVE_BEST_ERR);
        uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        if (err == 1) {
            menu_draw_centered(c, gt, 32, localstr_get(c, 33u), 2u);
        } else if (err == 6) {
            menu_draw_centered(c, gt, 32, localstr_get(c, 35u), 2u);
        } else if (err == 3) {
            menu_draw_centered(c, gt, 32, localstr_get(c, 52u), 2u);
        } else if (err == 2) {
            menu_draw_centered(c, gt, 32, localstr_get(c, 30u), 2u);
        }
        menu_item(c, menu_addr, 0, localstr_get(c, 58u), 0u);
        menu_item(c, menu_addr, 1, localstr_get(c, 37u), 0x8C0B5500u);
        menu_process(c, menu_addr, (sel > 0) ? sel : 1, 1, 2);
    }
}
PORT(8c0b7680) { menu_mc_save_slot_picker(c, c->r[4], (int32_t)c->r[5]); }

/* 0x8C0B7A60: menu_item_open_save_slots(menu, idx, cmd) */
static void menu_item_open_save_slots(kr_ctx *c, uint32_t menu_addr, uint32_t cmd) {
    ENTER(0x8c0b7a60u);
    FRAME(24);
    if ((cmd - 7u) <= 1u) {
        menu_play_sound(c, 3u);
        uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        menu_draw_centered(c, gt, 194, localstr_get(c, 28u), 2u);
        *EDIT(uint32_t, MENU_VMU_MASK_CACHE) = 0x8FFFFFFFu;
        menu_push(c, menu_addr, 0x8C0B7680u, 1, 0u);
    }
}
PORT(8c0b7a60) { menu_item_open_save_slots(c, c->r[4], c->r[6]); }

/* 0x8C0B7B00: menu_pause_in_race(menu, sel) */
static void menu_pause_in_race(kr_ctx *c, uint32_t menu_addr, int32_t sel) {
    ENTER(0x8c0b7b00u);
    FRAME(32);
    int32_t p1 = (int32_t)menu_get_player(c) + 1;
    *EDIT(int32_t, MENU_DISABLED_ITEM_FLAG) = 0;
    uint32_t header_id;
    if (*VIEW(uint32_t, MENU_GAME_MODE) != 2u || p1 <= 0 || p1 > 4) {
        header_id = 39u;
    } else if (p1 == 1) {
        header_id = 40u;
    } else if (p1 == 2) {
        header_id = 41u;
    } else if (p1 == 3) {
        header_id = 42u;
    } else {
        header_id = 43u;
    }
    menu_item(c, menu_addr, 0, localstr_get(c, header_id), 0u);
    CALL(FN_MOVIE_IS_ACTIVE);
    if (c->r[0] != 0u) return;

    menu_item(c, menu_addr, 1, localstr_get(c, 47u), 0x8C0B8CE0u);
    menu_item(c, menu_addr, 2, localstr_get(c, 38u), 0x8C0B6240u);
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    if (*VIEW(int16_t, gt + 0x18100u) == 17) {
        menu_item(c, menu_addr, 3, localstr_get(c, 91u), 0x8C0B8D20u);
    } else {
        menu_item(c, menu_addr, 3, localstr_get(c, 90u), 0x8C0B5CC0u);
    }
    menu_process(c, menu_addr, sel, 1, 4);
}
PORT(8c0b7b00) { menu_pause_in_race(c, c->r[4], (int32_t)c->r[5]); }

/* 0x8C0B7C80: menu_pause_parkmap(menu, sel) */
static void menu_pause_parkmap(kr_ctx *c, uint32_t menu_addr, int32_t sel) {
    ENTER(0x8c0b7c80u);
    FRAME(32);
    int32_t p1 = (int32_t)menu_get_player(c) + 1;
    *EDIT(int32_t, MENU_DISABLED_ITEM_FLAG) = 0;
    uint32_t header_id;
    if (*VIEW(uint32_t, MENU_GAME_MODE) != 2u || p1 <= 0 || p1 > 4) {
        header_id = 39u;
    } else if (p1 == 1) {
        header_id = 40u;
    } else if (p1 == 2) {
        header_id = 41u;
    } else if (p1 == 3) {
        header_id = 42u;
    } else {
        header_id = 43u;
    }
    menu_item(c, menu_addr, 0, localstr_get(c, header_id), 0u);
    int32_t idx = 1;
    menu_item(c, menu_addr, idx++, localstr_get(c, 47u), 0x8C0B8CE0u);
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    if (*VIEW(int16_t, gt + 0x18100u) != 14 && *VIEW(uint32_t, MENU_GAME_MODE) != 2u) {
        uint32_t can_save = *VIEW(uint32_t, MENU_MC_FLAG_C) & *VIEW(uint32_t, MENU_MC_FLAG_B) &
                            (*VIEW(uint32_t, MENU_MC_FLAG_D) | *VIEW(uint32_t, MENU_MC_FLAG_A));
        if (can_save != 0u) {
            menu_item(c, menu_addr, idx++, localstr_get(c, 46u), 0x8C0B7A60u);
        } else {
            *EDIT(int32_t, MENU_DISABLED_ITEM_FLAG) = 1;
            menu_item(c, menu_addr, idx++, localstr_get(c, 46u), 0u);
        }
    }
    menu_item(c, menu_addr, idx, localstr_get(c, 38u), 0x8C0B6240u);
    menu_item(c, menu_addr, idx + 1, localstr_get(c, 20u), 0x8C0B5BE0u);
    menu_process(c, menu_addr, sel, 1, idx + 2);
}
PORT(8c0b7c80) { menu_pause_parkmap(c, c->r[4], (int32_t)c->r[5]); }

/* 0x8C0B7E60: menu_item_post_race_continue(menu, idx, cmd) */
static void menu_item_post_race_continue(kr_ctx *c, uint32_t menu_addr, uint32_t cmd) {
    ENTER(0x8c0b7e60u);
    FRAME(12);
    if ((cmd - 7u) <= 1u) {
        menu_resume_game(c, menu_addr, cmd);
        *EDIT(uint32_t, MENU_POST_RACE_FLAG) = 1u;
        uint32_t mode = *VIEW(uint32_t, MENU_GAME_MODE);
        int go_night = 0;
        if (mode == 1u) {
            c->r[4] = 1u;
            CALL(FN_KART_CHECK_UNLOCK);
            if (c->r[0] != 0u) {
                c->r[4] = 1u;
                CALL(FN_KART_CHECK_FLAG);
                if (c->r[0] == 0u) {
                    go_night = 1;
                }
            }
        }
        uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        if (go_night) {
            c->r[4] = STR_NIGHT_DIR_1;
            c->r[5] = STR_NIGHT_NAME_1;
            c->r[6] = gt;
        } else {
            c->r[4] = *VIEW(uint32_t, MENU_LEVEL_CUR_DIR);
            c->r[5] = *VIEW(uint32_t, MENU_LEVEL_CUR_NAME);
            c->r[6] = gt;
        }
        CALL(FN_LEVEL_REQ_NAME);
    }
}
PORT(8c0b7e60) { menu_item_post_race_continue(c, c->r[4], c->r[6]); }

/* 0x8C0B7F00: menu_post_race(menu, sel) */
static void menu_post_race(kr_ctx *c, uint32_t menu_addr, int32_t sel) {
    ENTER(0x8c0b7f00u);
    FRAME(36);
    *EDIT(uint32_t, MENU_POST_RACE_FLAG) = 0u;
    int32_t idx = 0;
    int32_t first = 0;
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    if ((*VIEW(uint32_t, gt + 0x18130u) & 1u) != 0u) {
        menu_item(c, menu_addr, 0, localstr_get(c, 111u), 0u);
        idx = 1;
        first = 1;
    }
    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    if ((*VIEW(uint32_t, gt + 0x18130u) & 2u) != 0u) {
        menu_item(c, menu_addr, idx, localstr_get(c, 110u), 0u);
        idx++;
        first++;
    }
    menu_item(c, menu_addr, idx++, localstr_get(c, 47u), 0x8C0B7E60u);
    uint32_t can_save = *VIEW(uint32_t, MENU_MC_FLAG_C) & *VIEW(uint32_t, MENU_MC_FLAG_B) &
                        (*VIEW(uint32_t, MENU_MC_FLAG_D) | *VIEW(uint32_t, MENU_MC_FLAG_A));
    if (can_save != 0u) {
        menu_item(c, menu_addr, idx++, localstr_get(c, 46u), 0x8C0B7A60u);
    } else {
        *EDIT(int32_t, MENU_DISABLED_ITEM_FLAG) = 1;
        menu_item(c, menu_addr, idx++, localstr_get(c, 46u), 0u);
    }
    menu_item(c, menu_addr, idx, localstr_get(c, 38u), 0x8C0B6240u);
    menu_process(c, menu_addr, sel, first, idx + 1);
}
PORT(8c0b7f00) { menu_post_race(c, c->r[4], (int32_t)c->r[5]); }

/* 0x8C0B8060: menu_item_debug_level(menu, idx, cmd) */
static void menu_item_debug_level(kr_ctx *c, uint32_t level_idx, uint32_t cmd) {
    ENTER(0x8c0b8060u);
    FRAME(16);
    if ((cmd - 7u) <= 1u) {
        CALL(FN_KART_GET_PLAYERS);
        uint32_t saved_players = c->r[0];
        uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        *EDIT(int16_t, gt + 0x18108u) = 0;
        c->r[4] = gt;
        CALL(FN_LEVEL_SHUTDOWN);
        c->r[4] = level_idx;
        CALL(FN_LEVEL_REQ_ENUM);
        c->r[4] = saved_players;
        CALL(FN_KART_SET_PLAYERS);
    }
}
PORT(8c0b8060) { menu_item_debug_level(c, c->r[5], c->r[6]); }

/* 0x8C0B80E0: menu_debug_level_select(menu, sel) */
static void menu_debug_level_select(kr_ctx *c, uint32_t menu_addr, int32_t sel) {
    ENTER(0x8c0b80e0u);
    FRAME(32);
    for (int32_t i = 0; i < 13; i++) {
        uint32_t name = *VIEW(uint32_t, MENU_DEBUG_LEVEL_NAMES + (uint32_t)i * 4u);
        menu_item(c, menu_addr, i, name, 0x8C0B8060u);
        if (i < 12) SPEND(9);
    }
    menu_process(c, menu_addr, sel, 0, 13);
}
PORT(8c0b80e0) { menu_debug_level_select(c, c->r[4], (int32_t)c->r[5]); }

/* 0x8C0B8160: menu_init_title(menu) */
static void menu_init_title(kr_ctx *c, uint32_t menu_addr) {
    ENTER(0x8c0b8160u);
    FRAME(8);
    menu_set_root(c, menu_addr, 0x8C0B7200u, 0, 64u);
}
PORT(8c0b8160) { menu_init_title(c, c->r[4]); }

/* 0x8C0B81A0: menu_is_title(menu) */
static void menu_is_title(kr_ctx *c, uint32_t menu_addr) {
    ENTER(0x8c0b81a0u);
    FRAME(8);
    menu_is_current(c, menu_addr, 0x8C0B7200u);
}
PORT(8c0b81a0) { menu_is_title(c, c->r[4]); }

/* 0x8C0B81C0: menu_init_pause_in_race(menu) */
static void menu_init_pause_in_race(kr_ctx *c, uint32_t menu_addr) {
    ENTER(0x8c0b81c0u);
    FRAME(8);
    menu_set_root(c, menu_addr, 0x8C0B7B00u, 1, 0u);
}
PORT(8c0b81c0) { menu_init_pause_in_race(c, c->r[4]); }

/* 0x8C0B8200: menu_init_post_race(menu) */
static void menu_init_post_race(kr_ctx *c, uint32_t menu_addr) {
    ENTER(0x8c0b8200u);
    FRAME(8);
    uint32_t flags = *VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x18130u);
    int32_t sel = (int32_t)((flags & 1u) != 0u) + (int32_t)((flags & 2u) != 0u);
    menu_set_root(c, menu_addr, 0x8C0B7F00u, sel, 0u);
}
PORT(8c0b8200) { menu_init_post_race(c, c->r[4]); }

/* 0x8C0B8260: menu_init_parkmap_pause(menu) */
static void menu_init_parkmap_pause(kr_ctx *c, uint32_t menu_addr) {
    ENTER(0x8c0b8260u);
    FRAME(8);
    menu_set_root(c, menu_addr, 0x8C0B7C80u, 1, 0u);
}
PORT(8c0b8260) { menu_init_parkmap_pause(c, c->r[4]); }

/* 0x8C0B82A0: menu_init_debug_levels(menu) */
static void menu_init_debug_levels(kr_ctx *c, uint32_t menu_addr) {
    ENTER(0x8c0b82a0u);
    FRAME(8);
    menu_set_root(c, menu_addr, 0x8C0B80E0u, 0, (uint32_t)-64);
}
PORT(8c0b82a0) { menu_init_debug_levels(c, c->r[4]); }

/* ---- menu utilities (menu/menuutil.c) -------------------------------------------------------- */

/* 0x8C0B82E0: menu_get_gt(menu) -> GameTracker* */
static uint32_t menu_get_gt(kr_ctx *c, uint32_t menu_addr) {
    ENTER(0x8c0b82e0u);
    FRAME(8);
    menu_format(c, menu_addr);
    return *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
}
PORT(8c0b82e0) { c->r[0] = menu_get_gt(c, c->r[4]); }

/* 0x8C0B8320: menu_get_mc_owner(mc) */
static uint32_t menu_get_mc_owner(kr_ctx *c, uint32_t mc_addr) {
    ENTER(0x8c0b8320u);
    FRAME(8);
    c->r[4] = mc_addr;
    CALL(FN_MC_GET_OWNER);
    return c->r[0];
}
PORT(8c0b8320) { c->r[0] = menu_get_mc_owner(c, c->r[4]); }

/* 0x8C0B8340: menu_get_memcard(menu) -> gt->memcard */
static uint32_t menu_get_memcard(kr_ctx *c, uint32_t menu_addr) {
    ENTER(0x8c0b8340u);
    FRAME(8);
    uint32_t gt = menu_get_gt(c, menu_addr);
    return *VIEW(uint32_t, gt + 0x17D94u);
}
PORT(8c0b8340) { c->r[0] = menu_get_memcard(c, c->r[4]); }

/* 0x8C0B8380: menu_play_sound(sfx_idx) */
static void menu_play_sound(kr_ctx *c, uint32_t sfx_idx) {
    ENTER(0x8c0b8380u);
    FRAME(32);
    if ((sfx_idx - 1u) > 8u) {
        CALL(FN_ASSERT_LOCALSTR);
    }
    if ((sfx_idx - 1u) <= 8u) {
        uint32_t entry = MENU_SFX_TABLE + sfx_idx * 8u;
        if (*VIEW(uint32_t, entry) == sfx_idx) {
            c->r[4] = *VIEW(uint32_t, entry + 4u);
            CALL(FN_SOUND_PLAY_MENU_SFX);
        }
    }
}
PORT(8c0b8380) { menu_play_sound(c, c->r[4]); }

/* 0x8C0B8400: menu_draw_centered(gt, y, str_addr, style) -> height drawn */
static uint32_t menu_draw_centered(kr_ctx *c, uint32_t gt, int32_t y,
                                   uint32_t str_addr, uint32_t style) {
    ENTER(0x8c0b8400u);
    FRAME(52);
    if (*VIEW(int8_t, str_addr) == 0) return 0u;
    uint32_t cur = str_addr;
    uint32_t p = str_addr;
    uint32_t next_line = cur + 1u;
    int32_t lines = 0;
    for (;;) {
        lines++;
        int32_t next_y = y + 16;
        int8_t ch = *VIEW(int8_t, cur);
        if (ch != 0 && ch != 10) {
            uint32_t nxt = p + 1u;
            for (;;) {
                ch = *VIEW(int8_t, p + 1u);
                p += 1u;
                nxt += 1u;
                if (ch == 0 || ch == 10) break;
                SPEND(10);
            }
            next_line = nxt;
        }
        *EDIT(int8_t, p) = 0;
        if (style == 2u) {
            c->r[4] = 95u;
            CALL(FN_FONT_SET_COLOR);
            c->r[4] = cur;
            c->r[5] = (uint32_t)y;
            CALL(FN_FONT_DRAW_CENTERED);
            c->r[4] = 100u;
            CALL(FN_FONT_SET_COLOR);
        } else if (style == 0u) {
            c->r[4] = cur;
            c->r[5] = (uint32_t)y;
            CALL(FN_FONT_DRAW_CENTERED);
        } else {
            c->r[4] = 95u;
            CALL(FN_FONT_SET_COLOR);
            c->r[4] = cur;
            c->r[5] = (uint32_t)y;
            CALL(FN_FONT_DRAW_CENTERED);
            if ((*VIEW(uint32_t, gt + 0x17DC4u) & 4u) != 0u) {
                c->r[4] = 99u;
            } else {
                c->r[4] = 100u;
            }
            CALL(FN_FONT_SET_COLOR);
        }
        *EDIT(int8_t, p) = ch;
        cur = next_line;
        y = next_y;
        if (ch == 0) break;
        SPEND(81);
    }
    return (uint32_t)(lines << 4);
}
PORT(8c0b8400) {
    c->r[0] = menu_draw_centered(c, c->r[4], (int32_t)c->r[5], c->r[6], c->r[7]);
}

/* 0x8C0B8500: menu_draw_footer_gt(gt, str_addr) */
static void menu_draw_footer_gt(kr_ctx *c, uint32_t gt, uint32_t str_addr) {
    ENTER(0x8c0b8500u);
    FRAME(32);
    uint32_t cur = str_addr;
    int32_t y_off = 0;
    for (;;) {
        int8_t ch = *VIEW(int8_t, cur);
        uint32_t p = cur;
        if (ch != 0 && ch != 10) {
            for (;;) {
                ch = *VIEW(int8_t, p + 1u);
                p += 1u;
                if (ch == 0 || ch == 10) break;
                SPEND(9);
            }
        }
        *EDIT(int8_t, p) = 0;
        (void)menu_draw_centered(c, gt, y_off + 168, cur, 2u);
        if (ch == 0) break;
        *EDIT(int8_t, p) = ch;
        cur = p + 1u;
        y_off += 16;
        SPEND(39);
    }
}
PORT(8c0b8500) { menu_draw_footer_gt(c, c->r[4], c->r[5]); }

/* 0x8C0B85A0: menu_draw_footer(menu, str_addr) */
static void menu_draw_footer(kr_ctx *c, uint32_t menu_addr, uint32_t str_addr) {
    ENTER(0x8c0b85a0u);
    FRAME(12);
    uint32_t gt = menu_get_gt(c, menu_addr);
    menu_draw_footer_gt(c, gt, str_addr);
}
PORT(8c0b85a0) { menu_draw_footer(c, c->r[4], c->r[5]); }

/* 0x8C0B85E0: menu_draw_footer_flash(menu, str_addr) */
static void menu_draw_footer_flash(kr_ctx *c, uint32_t menu_addr, uint32_t str_addr) {
    ENTER(0x8c0b85e0u);
    FRAME(36);
    uint32_t gt = menu_get_gt(c, menu_addr);
    uint32_t cur = str_addr;
    int32_t y_off = 0;
    for (;;) {
        int8_t ch = *VIEW(int8_t, cur);
        uint32_t p = cur;
        if (ch != 0 && ch != 10) {
            for (;;) {
                ch = *VIEW(int8_t, p + 1u);
                p += 1u;
                if (ch == 0 || ch == 10) break;
                SPEND(9);
            }
        }
        *EDIT(int8_t, p) = 0;
        (void)menu_draw_centered(c, gt, y_off + 168, cur, 1u);
        if (ch == 0) break;
        *EDIT(int8_t, p) = ch;
        cur = p + 1u;
        y_off += 16;
        SPEND(40);
    }
}
PORT(8c0b85e0) { menu_draw_footer_flash(c, c->r[4], c->r[5]); }

/* 0x8C0B8680: menu_draw_line(menu, y_off, text_addr, selected) */
static uint32_t menu_draw_line(kr_ctx *c, uint32_t menu_addr, int32_t y_off,
                               uint32_t text_addr, uint32_t selected) {
    ENTER(0x8c0b8680u);
    FRAME(28);
    uint32_t gt = menu_get_gt(c, menu_addr);
    int32_t base_y = (int32_t)menu_get_param(c, menu_addr);
    return menu_draw_centered(c, gt, y_off + base_y + 80, text_addr, selected);
}
PORT(8c0b8680) {
    c->r[0] = menu_draw_line(c, c->r[4], (int32_t)c->r[5], c->r[6], c->r[7]);
}

/* 0x8C0B86E0: menu_get_player() */
static uint32_t menu_get_player(kr_ctx *c) {
    ENTER(0x8c0b86e0u);
    return *VIEW(uint32_t, MENU_ACTIVE_PLAYER);
}
PORT(8c0b86e0) { c->r[0] = menu_get_player(c); }

/* 0x8C0B8700: menu_set_player_1based(p) */
static void menu_set_player_1based(kr_ctx *c, int32_t player1) {
    ENTER(0x8c0b8700u);
    if (player1 <= 0) player1 = 1;
    *EDIT(int32_t, MENU_ACTIVE_PLAYER) = player1 - 1;
}
PORT(8c0b8700) { menu_set_player_1based(c, (int32_t)c->r[4]); }

/* 0x8C0B8720: menu_poll_input(menu) -> command code 1..8 */
static uint32_t menu_poll_input(kr_ctx *c, uint32_t menu_addr) {
    ENTER(0x8c0b8720u);
    FRAME(28);
    uint32_t gt = menu_get_gt(c, menu_addr);
    uint32_t p = menu_get_player(c);
    uint32_t btn = *VIEW(uint32_t, gt + p * 20u + 0x17DE4u);
    CALL(FN_MOVIE_IS_ACTIVE);
    if (c->r[0] != 0u) return 1u;

    uint32_t p2 = menu_get_player(c);
    if (*VIEW(int8_t, gt + p2 + 0x17DDCu) != 0) {
        if (btn & 512u) btn |= 32u;
        if (btn & 256u) btn |= 128u;
    }
    if (btn & 1u) return 2u;
    if (btn & 2u) return 3u;
    if (btn & 4u) return 4u;
    if (btn & 8u) return 5u;
    if (btn & 32u) return 6u;
    if (btn & 128u) return 7u;
    if ((btn & 0x4000u) != 0u &&
        *VIEW(int16_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x18104u) != 6) {
        return 8u;
    }
    return 1u;
}
PORT(8c0b8720) { c->r[0] = menu_poll_input(c, c->r[4]); }

/* 0x8C0B8900: menu_has_vibration() */
static uint32_t menu_has_vibration(kr_ctx *c) {
    ENTER(0x8c0b8900u);
    FRAME(8);
    int16_t player = (int16_t)menu_get_player(c);
    c->r[4] = (uint32_t)(int32_t)player;
    CALL(FN_RUMBLE_IS_READY);
    return c->r[0];
}
PORT(8c0b8900) { c->r[0] = menu_has_vibration(c); }

/* 0x8C0B8940: menu_get_vibration() */
static uint32_t menu_get_vibration(kr_ctx *c) {
    ENTER(0x8c0b8940u);
    FRAME(8);
    CALL(FN_RUMBLE_GET_MASK);
    return c->r[0] != 0u ? 1u : 0u;
}
PORT(8c0b8940) { c->r[0] = menu_get_vibration(c); }

/* 0x8C0B8960: menu_item_toggle_vibration(menu, idx, cmd) */
static void menu_item_toggle_vibration(kr_ctx *c, uint32_t cmd) {
    ENTER(0x8c0b8960u);
    FRAME(20);
    if ((cmd - 7u) <= 1u || cmd == 4u || cmd == 5u) {
        if (menu_get_vibration(c) != 0u) {
            menu_play_sound(c, 4u);
            for (uint32_t i = 0; i < 4u; i++) {
                c->r[4] = i;
                CALL(FN_RUMBLE_DISABLE);
            }
        } else {
            menu_play_sound(c, 5u);
            for (uint32_t i = 0; i < 4u; i++) {
                c->r[4] = i;
                CALL(FN_RUMBLE_ENABLE);
            }
            uint32_t p = menu_get_player(c);
            c->r[4] = p;
            CALL(FN_PAD_GET_PORT);
            uint32_t port = c->r[0] * 6u + 1u;
            c->r[4] = port;
            CALL(FN_PD_VIB_IS_READY);
            if (c->r[0] == 0u) {
                port += 1u;
                c->r[4] = port;
                CALL(FN_PD_VIB_IS_READY);
                if (c->r[0] == 0u) return;
            }
            c->r[4] = port;
            c->r[5] = MENU_VIB_PARAMS;
            CALL(FN_PD_VIB_START);
        }
    }
}
PORT(8c0b8960) { menu_item_toggle_vibration(c, c->r[6]); }

/* 0x8C0B8A60: menu_enable_splitscreen_flag(menu) */
static void menu_enable_splitscreen_flag(kr_ctx *c, uint32_t menu_addr) {
    ENTER(0x8c0b8a60u);
    FRAME(8);
    uint32_t gt = menu_get_gt(c, menu_addr);
    *EDIT(uint32_t, gt + 0x18038u) |= 0x200000u;
}
PORT(8c0b8a60) { menu_enable_splitscreen_flag(c, c->r[4]); }

/* 0x8C0B8AA0: menu_clear_splitscreen_flag(menu) */
static void menu_clear_splitscreen_flag(kr_ctx *c, uint32_t menu_addr) {
    ENTER(0x8c0b8aa0u);
    FRAME(8);
    uint32_t gt = menu_get_gt(c, menu_addr);
    *EDIT(uint32_t, gt + 0x18038u) &= ~0x200000u;
}
PORT(8c0b8aa0) { menu_clear_splitscreen_flag(c, c->r[4]); }

/* 0x8C0B8AE0: menu_reset_kart_stats() */
static void menu_reset_kart_stats(kr_ctx *c) {
    ENTER(0x8c0b8ae0u);
    FRAME(8);
    CALL(FN_KART_RESET_STATS);
}
PORT(8c0b8ae0) { menu_reset_kart_stats(c); }

/* 0x8C0B8B00: menu_get_volume_step(menu, idx) -> 0..11 */
static int32_t menu_get_volume_step(kr_ctx *c, uint32_t menu_addr, int32_t idx) {
    ENTER(0x8c0b8b00u);
    FRAME(20);
    uint32_t gt = menu_get_gt(c, menu_addr);
    int32_t raw = 0;
    int32_t which = idx - 1;
    if (which == 0) {
        raw = *VIEW(int32_t, gt + 0x17DA0u);
    } else if (which == 1) {
        raw = *VIEW(int32_t, gt + 0x17D9Cu);
    } else if (which == 2) {
        raw = *VIEW(int32_t, gt + 0x17DA4u);
    }
    return (raw * 11) / 127;
}
PORT(8c0b8b00) { c->r[0] = (uint32_t)menu_get_volume_step(c, c->r[4], (int32_t)c->r[5]); }

/* 0x8C0B8B80: menu_item_adjust_volume(menu, idx, cmd) */
static void menu_item_adjust_volume(kr_ctx *c, uint32_t menu_addr, int32_t idx, uint32_t cmd) {
    ENTER(0x8c0b8b80u);
    FRAME(24);
    int32_t step = menu_get_volume_step(c, menu_addr, idx);
    int32_t which = idx - 1;
    if ((cmd - 4u) > 1u) return;
    if (cmd == 4u) {
        if (step <= 0) return;
        step -= 1;
    }
    if (cmd == 5u) {
        if (step > 10) return;
        step += 1;
    }
    int32_t raw = (step * 127 + 10) / 11;
    uint32_t fn = 0u;
    if (which == 0) {
        fn = FN_SOUND_SET_SFX_VOL;
    } else if (which == 1) {
        fn = FN_SOUND_SET_MUSIC_VOL;
    } else if (which == 2) {
        fn = FN_SOUND_SET_VOICE_VOL;
    } else {
        return;
    }
    c->r[4] = (uint32_t)raw;
    CALL(fn);
    menu_play_sound(c, 4u);
}
PORT(8c0b8b80) { menu_item_adjust_volume(c, c->r[4], (int32_t)c->r[5], c->r[6]); }

/* 0x8C0B8CA0: menu_item_toggle_camera(menu, idx, cmd) */
static void menu_item_toggle_camera(kr_ctx *c, uint32_t cmd) {
    ENTER(0x8c0b8ca0u);
    FRAME(8);
    if ((cmd - 7u) <= 1u) {
        menu_play_sound(c, 3u);
        CALL(FN_CAMERA_CYCLE_MODE);
    }
}
PORT(8c0b8ca0) { menu_item_toggle_camera(c, c->r[6]); }

/* 0x8C0B8CE0: menu_resume_game(menu, idx, cmd) */
static void menu_resume_game(kr_ctx *c, uint32_t menu_addr, uint32_t cmd) {
    ENTER(0x8c0b8ce0u);
    FRAME(8);
    if ((cmd - 7u) <= 1u) {
        uint32_t gt = menu_get_gt(c, menu_addr);
        *EDIT(uint32_t, gt + 0x1810Cu) |= 512u;
    }
}
PORT(8c0b8ce0) { menu_resume_game(c, c->r[4], c->r[6]); }

/* 0x8C0B8D20: menu_item_restart_race(menu, idx, cmd) */
static void menu_item_restart_race(kr_ctx *c, uint32_t menu_addr, uint32_t cmd) {
    ENTER(0x8c0b8d20u);
    FRAME(20);
    if ((cmd - 7u) <= 1u) {
        uint32_t gt = menu_get_gt(c, menu_addr);
        c->r[4] = *VIEW(uint32_t, MENU_LEVEL_CUR_DIR);
        c->r[5] = *VIEW(uint32_t, MENU_LEVEL_CUR_NAME);
        c->r[6] = gt;
        CALL(FN_LEVEL_REQ_NAME);
        menu_resume_game(c, menu_addr, cmd);
    }
}
PORT(8c0b8d20) { menu_item_restart_race(c, c->r[4], c->r[6]); }

/* 0x8C0B8D80: menu_item_quit_to_main(menu, idx, cmd) */
static void menu_item_quit_to_main(kr_ctx *c, uint32_t menu_addr, uint32_t cmd) {
    ENTER(0x8c0b8d80u);
    FRAME(20);
    if ((cmd - 7u) <= 1u) {
        uint32_t gt = menu_get_gt(c, menu_addr);
        c->r[4] = *VIEW(uint32_t, MENU_LEVEL_MAIN_DIR);
        c->r[5] = *VIEW(uint32_t, MENU_LEVEL_MAIN_NAME);
        c->r[6] = gt;
        CALL(FN_LEVEL_REQ_NAME);
        menu_resume_game(c, menu_addr, cmd);
    }
}
PORT(8c0b8d80) { menu_item_quit_to_main(c, c->r[4], c->r[6]); }

/* 0x8C0B8DE0: menu_goto_select(menu) */
static void menu_goto_select(kr_ctx *c, uint32_t menu_addr) {
    ENTER(0x8c0b8de0u);
    FRAME(8);
    uint32_t gt = menu_get_gt(c, menu_addr);
    c->r[4] = *VIEW(uint32_t, MENU_LEVEL_SEL_DIR);
    c->r[5] = *VIEW(uint32_t, MENU_LEVEL_SEL_NAME);
    c->r[6] = gt;
    CALL(FN_LEVEL_REQ_NAME);
}
PORT(8c0b8de0) { menu_goto_select(c, c->r[4]); }

/* 0x8C0B8E20: menu_goto_after_load(menu) */
static void menu_goto_after_load(kr_ctx *c, uint32_t menu_addr) {
    ENTER(0x8c0b8e20u);
    FRAME(16);
    uint32_t gt = menu_get_gt(c, menu_addr);
    CALL(FN_KART_SAVE_HIGHSCORE);
    uint32_t mode = *VIEW(uint32_t, MENU_GAME_MODE);
    if ((mode - 2u) <= 1u) {
        c->r[4] = *VIEW(uint32_t, MENU_LEVEL_SEL_DIR);
        c->r[5] = *VIEW(uint32_t, MENU_LEVEL_SEL_NAME);
        c->r[6] = gt;
        CALL(FN_LEVEL_REQ_NAME);
        return;
    }
    int go_night = 0;
    if (mode == 1u) {
        c->r[4] = 1u;
        CALL(FN_KART_CHECK_UNLOCK);
        if (c->r[0] != 0u) {
            c->r[4] = 1u;
            CALL(FN_KART_CHECK_FLAG);
            if (c->r[0] == 0u) {
                go_night = 1;
            }
        }
    }
    uint32_t cur_gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    if (go_night) {
        c->r[4] = STR_NIGHT_DIR_2;
        c->r[5] = STR_NIGHT_NAME_2;
        c->r[6] = cur_gt;
    } else {
        c->r[4] = *VIEW(uint32_t, MENU_LEVEL_CUR_DIR);
        c->r[5] = *VIEW(uint32_t, MENU_LEVEL_CUR_NAME);
        c->r[6] = cur_gt;
    }
    CALL(FN_LEVEL_REQ_NAME);
}
PORT(8c0b8e20) { menu_goto_after_load(c, c->r[4]); }
