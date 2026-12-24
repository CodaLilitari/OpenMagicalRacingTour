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
#define FN_FONT_SET_COLOR       0x8C07E180u
#define FN_SOUND_GET_STEREO     0x8C0D4C00u
#define FN_SOUND_SET_STEREO     0x8C0D4C20u
#define FN_SY_MALLOC            0x8C0495EEu
#define FN_SY_FREE              0x8C0496A0u
#define FN_SY_CFG_INIT          0x8C047478u
#define FN_SY_CFG_EXIT          0x8C04748Au
#define FN_SY_CFG_SET_SOUND     0x8C047494u
#define FN_SPRINTF              0x8C0E49D0u
#define FN_STRLEN               0x8C0E4AB0u

/* Menu utility and memcard routines (same band, not yet ported in Batch 1) */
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
#define FN_MC_SET_SLOT          0x8C0B9800u
#define FN_MC_SELECT_ACTION     0x8C0BA480u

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
