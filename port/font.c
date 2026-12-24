/* OpenMagicalRacingTour's port: bitmap font queue, formatting, and 2D HUD sprite drawing.
 *
 * Covers all 22 reached routines in 0x8C07D520..0x8C07E4DF.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "b2_common.h"

/* ---- Font globals & tables ------------------------------------------------------------------ */

#define FONT_GLYPH_RECTS_ADDR   0x8C13CC58u /* 4 bytes/glyph: {u, v, w, h} (signed bytes) */
#define FONT_CHAR_MAP_ADDR      0x8C13CD5Cu /* 3 bytes/index: {sub0, main, accent} */
#define FONT_HUD_OBJ_TABLE_ADDR 0x8C13D290u /* 8-byte stride table of HUD objects */
#define FONT_DEFAULT_OBJ_ADDR   0x8C13D2D0u /* default font Object* */

#define FONT_QUEUE_ADDR         0x8C1CE0FCu /* 6 bytes/entry: {s16 x, s16 y, s8 ch, s8 pad} */
#define FONT_CUR_X_ADDR         0x8C1CECFCu /* int32_t */
#define FONT_CUR_Y_ADDR         0x8C1CED00u /* int32_t */
#define FONT_QUEUE_COUNT_ADDR   0x8C1CED04u /* int32_t */
#define FONT_QUEUE_BASE_ADDR    0x8C1CED08u /* int32_t */
#define FONT_TPAGE_ADDR         0x8C1CED0Cu /* int16_t */
#define FONT_CLUT_ADDR          0x8C1CED0Eu /* int16_t */
#define FONT_U_OFF_ADDR         0x8C1CED10u /* int16_t */
#define FONT_V_OFF_ADDR         0x8C1CED12u /* int16_t */
#define FONT_INDENT_FLAG_ADDR   0x8C1CED14u /* int16_t */
#define FONT_TALL_FLAG_ADDR     0x8C1CED16u /* int16_t */
#define FONT_HEIGHT_ADJ_ADDR    0x8C1CED1Au /* int16_t */
#define FONT_TEX_INFO_ADDR      0x8C1CED1Cu /* uint32_t */
#define FONT_TEX_EXTRA_ADDR     0x8C1CED20u /* uint32_t */

#define FONT_FMT_DEC_ADDR       0x8C117E34u /* "%d" */
#define FONT_FMT_HEX_ADDR       0x8C117E38u /* "%x" */

#define OBTABLE_FIND_OBJ_ADDR   0x8C090C40u
#define TEXTURE_SETUP_ADDR      0x8C096520u

/* ---- Forward declarations ------------------------------------------------------------------- */

static void font_enqueue_char(kr_ctx *c, int8_t ch, int32_t x, int32_t y);
static void font_print(kr_ctx *c);
static void font_flush_entry(kr_ctx *c, uint32_t entry_addr);
static int32_t font_char_to_index(kr_ctx *c, uint8_t ch);
static void font_draw_glyph(kr_ctx *c, int32_t glyph, int32_t x, int32_t y);
static void font_draw_char(kr_ctx *c, uint8_t ch, int32_t x, int32_t y);
static void font_draw_hud_sprite_xy(kr_ctx *c, int32_t x, int32_t y, uint32_t desc, uint32_t obj);
static void font_draw_hud_sprite(kr_ctx *c, uint32_t desc, uint32_t obj);
static void font_flush_queue(kr_ctx *c);
static void font_reset_queue(kr_ctx *c);
static void font_set_cursor(kr_ctx *c, int16_t x, int16_t y);
static int32_t font_char_width(kr_ctx *c, int8_t ch, int32_t space_width);
static int32_t font_string_width(kr_ctx *c, uint32_t str_addr);
static void font_vprint(kr_ctx *c, uint32_t fmt_addr, uint32_t va_addr);

/* 0x8C07D520: FONT_Init() */
static void font_init(kr_ctx *c) {
    ENTER(0x8c07d520u);
    *EDIT(int32_t, FONT_CUR_X_ADDR) = 10;
    *EDIT(int32_t, FONT_CUR_Y_ADDR) = 16;
    *EDIT(int32_t, FONT_QUEUE_COUNT_ADDR) = 0;
    *EDIT(int32_t, FONT_QUEUE_BASE_ADDR) = 0;
    *EDIT(int16_t, FONT_INDENT_FLAG_ADDR) = 0;
    *EDIT(int16_t, FONT_TALL_FLAG_ADDR) = 0;
    *EDIT(int16_t, FONT_HEIGHT_ADJ_ADDR) = 0;
}
PORT(8c07d520) { font_init(c); }

/* 0x8C07D560: FONT_SetFontObject(name_or_null) */
static void font_set_font_object(kr_ctx *c, uint32_t name_addr) {
    ENTER(0x8c07d560u);
    FRAME(8);
    uint32_t obj;
    if (name_addr != 0u) {
        c->r[4] = name_addr;
        CALL(OBTABLE_FIND_OBJ_ADDR);
        obj = c->r[0];
    } else {
        obj = *VIEW(uint32_t, FONT_DEFAULT_OBJ_ADDR);
    }
    if (obj != 0u) {
        uint32_t model = *VIEW(uint32_t, *VIEW(uint32_t, obj + 0x10u));
        uint32_t face = *VIEW(uint32_t, model + 0x14u);
        uint32_t tpage_info = *VIEW(uint32_t, face + 8u);
        *EDIT(int16_t, FONT_TPAGE_ADDR) = *VIEW(int16_t, tpage_info + 6u);
        *EDIT(int16_t, FONT_CLUT_ADDR) = *VIEW(int16_t, tpage_info + 2u);
        *EDIT(int16_t, FONT_U_OFF_ADDR) = 0;
        *EDIT(int16_t, FONT_V_OFF_ADDR) = 0;
        *EDIT(uint32_t, FONT_TEX_INFO_ADDR) = tpage_info;
        *EDIT(uint32_t, FONT_TEX_EXTRA_ADDR) = *VIEW(uint32_t, model + 0x1Cu);
    }
}
PORT(8c07d560) { font_set_font_object(c, c->r[4]); }

/* 0x8C07D5E0: FONT_EnqueueChar(ch, x, y) */
static void font_enqueue_char(kr_ctx *c, int8_t ch, int32_t x, int32_t y) {
    ENTER(0x8c07d5e0u);
    int32_t count = *VIEW(int32_t, FONT_QUEUE_COUNT_ADDR);
    if (count > 510) return;
    uint32_t entry = FONT_QUEUE_ADDR + (uint32_t)(count * 6);
    *EDIT(int16_t, entry + 0u) = (int16_t)x;
    *EDIT(int16_t, entry + 2u) = (int16_t)y;
    *EDIT(int8_t, entry + 4u) = ch;
    *EDIT(int8_t, entry + 5u) = *VIEW(int8_t, FONT_HEIGHT_ADJ_ADDR);
    *EDIT(int32_t, FONT_QUEUE_COUNT_ADDR) = count + 1;
}
PORT(8c07d5e0) { font_enqueue_char(c, (int8_t)c->r[4], (int32_t)c->r[5], (int32_t)c->r[6]); }

/* 0x8C07D640: FONT_Print(const char *fmt, ...) — SH-4 variadic stack args */
static void font_print(kr_ctx *c) {
    ENTER(0x8c07d640u);
    uint32_t sp = c->r[15];
    uint32_t fmt = *VIEW(uint32_t, sp);
    uint32_t va = sp + 4u;
    if (va & 3u) va += 4u;
    FRAME(8);
    font_vprint(c, fmt, va);
}
PORT(8c07d640) { font_print(c); }

/* 0x8C07D680: FONT_FlushEntry(entry_ptr) */
static void font_flush_entry(kr_ctx *c, uint32_t entry_addr) {
    ENTER(0x8c07d680u);
    FRAME(8);
    int32_t x = (int32_t)(*VIEW(int16_t, entry_addr + 0u));
    int32_t y = (int32_t)(*VIEW(int16_t, entry_addr + 2u));
    uint8_t ch = (uint8_t)(*VIEW(int8_t, entry_addr + 4u));
    if (ch == 127u) {
        if (x == 95) x = 97;
        int32_t pal_idx = x - 97;
        uint32_t tex_info = *VIEW(uint32_t, FONT_TEX_INFO_ADDR);
        if (tex_info != 0u && *VIEW(uint32_t, FONT_TEX_EXTRA_ADDR) != 0u) {
            *EDIT(int16_t, FONT_TPAGE_ADDR) = *VIEW(int16_t, tex_info + (uint32_t)(pal_idx << 4) + 0x16u);
        }
    } else {
        *EDIT(int16_t, FONT_HEIGHT_ADJ_ADDR) = (int16_t)(*VIEW(int8_t, entry_addr + 5u));
        font_draw_char(c, ch, x, y);
    }
}
PORT(8c07d680) { font_flush_entry(c, c->r[4]); }

/* 0x8C07D720: FONT_CharToIndex(ch) -> glyph map index */
static int32_t font_char_to_index(kr_ctx *c, uint8_t ch) {
    ENTER(0x8c07d720u);
    if ((uint8_t)(ch - 97u) <= 25u) return (int32_t)(ch - 97u);
    if ((uint8_t)(ch - 48u) <= 9u) return (int32_t)ch - 22;
    if ((uint8_t)(ch - 65u) <= 25u) return (int32_t)ch - 13;
    switch (ch) {
    case '!':  return 37;
    case '/':  return 38;
    case '-':  return 39;
    case '"':  return 40;
    case '@':  return 41;
    case ':':  return 42;
    case '(':  return 43;
    case ')':  return 44;
    case '+':  return 45;
    case '=':  return 46;
    case '*':  return 47;
    case '?':  return 48;
    case '~':  return 49;
    case ',':  return 50;
    case '\\': return 51;
    case '#':  return 78;
    case '|':  return 79;
    case '>':  return 80;
    case '<':  return 81;
    default:   return 36;
    }
}
PORT(8c07d720) { c->r[0] = (uint32_t)font_char_to_index(c, (uint8_t)c->r[4]); }

/* 0x8C07D840: FONT_DrawGlyph(glyph_idx, x, y) */
static void font_draw_glyph(kr_ctx *c, int32_t glyph, int32_t x, int32_t y) {
    ENTER(0x8c07d840u);
    FRAME(48);
    uint32_t rect_addr = FONT_GLYPH_RECTS_ADDR + ((uint32_t)glyph << 2);
    int32_t gu = (int32_t)(*VIEW(int8_t, rect_addr + 0u));
    int32_t gv = (int32_t)(*VIEW(int8_t, rect_addr + 1u));
    int32_t gw = (int32_t)(*VIEW(int8_t, rect_addr + 2u));
    int32_t gh = (int32_t)(*VIEW(int8_t, rect_addr + 3u));

    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    uint32_t ot = *VIEW(uint32_t, gt + 0x38u);
    uint32_t prim_pool = *VIEW(uint32_t, gt + 0x74u);
    uint32_t prim = *VIEW(uint32_t, prim_pool + 4u);

    int32_t u0 = (int16_t)((gu + (int32_t)(*VIEW(int16_t, FONT_U_OFF_ADDR))) * 2);
    int32_t u1 = u0 + gw * 2;
    int32_t v_base = (int32_t)(int16_t)(gv + (int32_t)(*VIEW(int16_t, FONT_V_OFF_ADDR))) << 8;
    int32_t v0 = (int16_t)((((int32_t)(((int64_t)v_base * (int32_t)0xA0A0A0A1) >> 32) + v_base) >> 6) + (v_base < 0 ? 1 : 0));
    int32_t h_scaled = gh << 8;
    int32_t vh = (((int32_t)(((int64_t)h_scaled * (int32_t)0xA0A0A0A1) >> 32) + h_scaled) >> 6) + (h_scaled < 0 ? 1 : 0);
    int32_t v1 = v0 + vh;

    int16_t x0 = (int16_t)kr_ftrc_f((float)x * 1.25f);
    int16_t x1 = (int16_t)kr_ftrc_f((float)(x + gw) * 1.25f);
    int16_t y0 = (int16_t)((y - (gh - 15)) * 2);
    int16_t y1 = (int16_t)((y + (int32_t)(*VIEW(int16_t, FONT_HEIGHT_ADJ_ADDR)) + 15) * 2);

    uint8_t *p = (uint8_t *)kr_port_edit(prim, 44u);
    p[0x0Bu] = 45u;
    p[0x10u] = (uint8_t)u0;
    p[0x11u] = (uint8_t)v0;
    p[0x18u] = (uint8_t)u1;
    p[0x19u] = (uint8_t)v0;
    p[0x20u] = (uint8_t)u0;
    p[0x21u] = (uint8_t)v1;
    p[0x28u] = (uint8_t)u1;
    p[0x29u] = (uint8_t)v1;

    *EDIT(int16_t, prim + 0x0Cu) = x0;
    *EDIT(int16_t, prim + 0x0Eu) = y0;
    *EDIT(int16_t, prim + 0x14u) = x1;
    *EDIT(int16_t, prim + 0x16u) = y0;
    *EDIT(int16_t, prim + 0x1Cu) = x0;
    *EDIT(int16_t, prim + 0x1Eu) = y1;
    *EDIT(int16_t, prim + 0x24u) = x1;
    *EDIT(int16_t, prim + 0x26u) = y1;

    *EDIT(int16_t, prim + 0x1Au) = *VIEW(int16_t, FONT_TPAGE_ADDR);
    *EDIT(int16_t, prim + 0x12u) = *VIEW(int16_t, FONT_CLUT_ADDR);
    if ((uint32_t)(glyph - 61) <= 3u) {
        uint32_t tex_info = *VIEW(uint32_t, FONT_TEX_INFO_ADDR);
        *EDIT(int16_t, prim + 0x12u) = *VIEW(int16_t, tex_info + 0x52u);
    }

    b2_dc_submit_prim(c, prim);
    b2_ot_link(ot, prim, 44u);
    uint32_t gt2 = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    *EDIT(uint32_t, *VIEW(uint32_t, gt2 + 0x74u) + 4u) = prim + 44u;
}
PORT(8c07d840) { font_draw_glyph(c, (int32_t)c->r[4], (int32_t)c->r[5], (int32_t)c->r[6]); }

/* 0x8C07D9E0: FONT_DrawChar(ch, x, y) */
static void font_draw_char(kr_ctx *c, uint8_t ch, int32_t x, int32_t y) {
    ENTER(0x8c07d9e0u);
    FRAME(36);
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    uint32_t pool = *VIEW(uint32_t, gt + 0x74u);
    if (*VIEW(uint32_t, pool + 4u) > *VIEW(uint32_t, pool + 8u) - 52u) return;

    int32_t idx = font_char_to_index(c, ch);
    uint32_t map_addr = FONT_CHAR_MAP_ADDR + (uint32_t)(idx * 3);
    int32_t main_g = (int32_t)(*VIEW(int8_t, map_addr + 0u));
    int32_t sub_g = (int32_t)(*VIEW(int8_t, map_addr + 1u));
    int32_t acc_g = (int32_t)(*VIEW(int8_t, map_addr + 2u));

    int32_t base_w = (main_g >= 0) ? (int32_t)(*VIEW(int8_t, FONT_GLYPH_RECTS_ADDR + ((uint32_t)main_g << 2) + 2u)) : 8;
    int32_t base_h = (main_g >= 0) ? (int32_t)(*VIEW(int8_t, FONT_GLYPH_RECTS_ADDR + ((uint32_t)main_g << 2) + 3u)) : 12;

    if (sub_g >= 0) {
        int32_t sw = (int32_t)(*VIEW(int8_t, FONT_GLYPH_RECTS_ADDR + ((uint32_t)sub_g << 2) + 2u));
        int32_t diff = base_w - sw;
        int32_t sx = (diff / 2) + x;
        int32_t sy = (ch == 65u) ? (y + 5) : y;
        font_draw_glyph(c, sub_g, sx, sy);
    }
    if (main_g >= 0) {
        int32_t my = (main_g == 50) ? (y + 5) : y;
        font_draw_glyph(c, main_g, x, my);
    }
    if (acc_g >= 0) {
        int32_t aw = (int32_t)(*VIEW(int8_t, FONT_GLYPH_RECTS_ADDR + ((uint32_t)acc_g << 2) + 2u));
        int32_t diff = base_w - aw;
        font_draw_glyph(c, acc_g, (diff / 2) + x, (y - base_h) + 2);
    }
}
PORT(8c07d9e0) { font_draw_char(c, (uint8_t)c->r[4], (int32_t)c->r[5], (int32_t)c->r[6]); }

/* 0x8C07DB00: FONT_DrawHudSprite(desc, obj) */
static void font_draw_hud_sprite(kr_ctx *c, uint32_t desc, uint32_t obj) {
    ENTER(0x8c07db00u);
    FRAME(8);
    font_draw_hud_sprite_xy(c, *VIEW(int32_t, desc + 0x0Cu), *VIEW(int32_t, desc + 0x10u), desc, obj);
}
PORT(8c07db00) { font_draw_hud_sprite(c, c->r[4], c->r[5]); }

/* 0x8C07DB40: FONT_DrawHudSpriteXY(x, y, desc, obj) */
static void font_draw_hud_sprite_xy(kr_ctx *c, int32_t x, int32_t y, uint32_t desc, uint32_t obj) {
    ENTER(0x8c07db40u);
    FRAME(56);
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    uint32_t ot = *VIEW(uint32_t, gt + 0x38u);
    uint32_t pool = *VIEW(uint32_t, gt + 0x74u);
    uint32_t prim = *VIEW(uint32_t, pool + 4u);
    if (obj == 0u || prim >= *VIEW(uint32_t, pool + 8u) - 208u) return;

    uint32_t model = *VIEW(uint32_t, *VIEW(uint32_t, obj + 0x10u));
    c->r[4] = *VIEW(uint32_t, model + 0x1Cu);
    c->r[5] = *VIEW(uint32_t, desc + 8u);
    CALL(TEXTURE_SETUP_ADDR);

    model = *VIEW(uint32_t, *VIEW(uint32_t, obj + 0x10u));
    int32_t half_faces = (int32_t)(*VIEW(int16_t, model + 4u)) / 2;
    int32_t frame = *VIEW(int32_t, desc + 4u);
    if (frame >= half_faces) return;

    uint32_t face = *VIEW(uint32_t, model + 0x14u) + (uint32_t)(frame * 24);
    uint32_t tex = *VIEW(uint32_t, face + 8u);
    *EDIT(int16_t, prim + 0x1Au) = *VIEW(int16_t, tex + 6u);
    *EDIT(int16_t, prim + 0x12u) = *VIEW(int16_t, tex + 2u);

    uint8_t u0_s = *VIEW(uint8_t, tex + 0u);
    uint8_t u1_s = *VIEW(uint8_t, tex + 4u);
    uint8_t u2_s = *VIEW(uint8_t, tex + 8u);
    uint8_t v0_s = *VIEW(uint8_t, tex + 1u);
    uint8_t v1_s = *VIEW(uint8_t, tex + 5u);
    uint8_t v2_s = *VIEW(uint8_t, tex + 9u);

    uint8_t umin = (u0_s < u1_s) ? ((u0_s < u2_s) ? u0_s : u2_s) : ((u1_s < u2_s) ? u1_s : u2_s);
    uint8_t vmin = (v0_s < v1_s) ? ((v0_s < v2_s) ? v0_s : v2_s) : ((v1_s < v2_s) ? v1_s : v2_s);
    uint8_t umax = (u0_s > u1_s) ? ((u0_s > u2_s) ? u0_s : u2_s) : ((u1_s > u2_s) ? u1_s : u2_s);
    uint8_t vmax = (v0_s > v1_s) ? ((v0_s > v2_s) ? v0_s : v2_s) : ((v1_s > v2_s) ? v1_s : v2_s);

    uint8_t *p = (uint8_t *)kr_port_edit(prim, 44u);
    p[0x10u] = umin;
    p[0x11u] = vmin;
    p[0x18u] = umax;
    p[0x19u] = vmin;
    p[0x20u] = umin;
    p[0x21u] = vmax;
    p[0x28u] = umax;
    p[0x29u] = vmax;
    *EDIT(uint32_t, prim + 0u) = 10u;
    p[0x0Bu] = 45u;

    int32_t half_w = (*VIEW(int32_t, desc + 0x20u) * (*VIEW(int32_t, desc + 0x18u) * 640)) >> 21;
    int32_t half_h = (*VIEW(int32_t, desc + 0x24u) * (*VIEW(int32_t, desc + 0x1Cu) * 480)) >> 21;
    int16_t blend = *VIEW(int16_t, desc + 0x16u);
    if (blend != 0) {
        p[0x0Bu] = 47u;
        uint32_t tp = (uint32_t)(*VIEW(int16_t, tex + 6u) & 0x3FFF);
        uint32_t mode = ((uint32_t)((int32_t)blend - 1) << 16) >> 2;
        *EDIT(int16_t, prim + 0x1Au) = (int16_t)(tp + mode);
    }

    int16_t cx = (int16_t)kr_ftrc_f((float)x * 1.25f);
    int16_t hw = (int16_t)kr_ftrc_f((float)half_w * 1.25f);
    int16_t x0 = (int16_t)(cx - hw);
    int16_t x1 = (int16_t)(cx + hw);
    int16_t y0 = (int16_t)(y * 2 - half_h * 2);
    int16_t y1 = (int16_t)(y * 2 + half_h * 2);

    *EDIT(int16_t, prim + 0x0Cu) = x0;
    *EDIT(int16_t, prim + 0x0Eu) = y0;
    *EDIT(int16_t, prim + 0x14u) = x1;
    *EDIT(int16_t, prim + 0x16u) = y0;
    *EDIT(int16_t, prim + 0x1Cu) = x0;
    *EDIT(int16_t, prim + 0x1Eu) = y1;
    *EDIT(int16_t, prim + 0x24u) = x1;
    *EDIT(int16_t, prim + 0x26u) = y1;

    b2_dc_submit_prim(c, prim);
    b2_ot_link(ot, prim, 44u);
    uint32_t gt2 = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    *EDIT(uint32_t, *VIEW(uint32_t, gt2 + 0x74u) + 4u) = prim + 44u;
}
PORT(8c07db40) { font_draw_hud_sprite_xy(c, (int32_t)c->r[4], (int32_t)c->r[5], c->r[6], c->r[7]); }

/* 0x8C07DE60: FONT_DrawHudElement(desc) */
static void font_draw_hud_element(kr_ctx *c, uint32_t desc) {
    ENTER(0x8c07de60u);
    FRAME(8);
    uint32_t idx = *VIEW(uint32_t, desc);
    uint32_t obj = *VIEW(uint32_t, FONT_HUD_OBJ_TABLE_ADDR + (idx << 3));
    font_draw_hud_sprite(c, desc, obj);
}
PORT(8c07de60) { font_draw_hud_element(c, c->r[4]); }

/* 0x8C07DEA0: FONT_FlushQueue() */
static void font_flush_queue(kr_ctx *c) {
    ENTER(0x8c07dea0u);
    FRAME(32);
    *EDIT(int32_t, FONT_CUR_X_ADDR) = 10;
    *EDIT(int32_t, FONT_CUR_Y_ADDR) = 16;
    int32_t count = *VIEW(int32_t, FONT_QUEUE_COUNT_ADDR);
    if (count > 0) {
        int32_t i = count - 1;
        uint32_t entry = FONT_QUEUE_ADDR + (uint32_t)(i * 6);
        for (;;) {
            if (*VIEW(int8_t, entry + 4u) != ' ') {
                font_flush_entry(c, entry);
            }
            entry -= 6u;
            i--;
            if (i < 0) break;
            SPEND(11);
        }
    }
    *EDIT(int16_t, FONT_HEIGHT_ADJ_ADDR) = 0;
}
PORT(8c07dea0) { font_flush_queue(c); }

/* 0x8C07DF20: FONT_ResetQueue() */
static void font_reset_queue(kr_ctx *c) {
    ENTER(0x8c07df20u);
    *EDIT(int32_t, FONT_QUEUE_COUNT_ADDR) = *VIEW(int32_t, FONT_QUEUE_BASE_ADDR);
}
PORT(8c07df20) { font_reset_queue(c); }

/* 0x8C07DF40: FONT_Flush() */
static void font_flush(kr_ctx *c) {
    ENTER(0x8c07df40u);
    FRAME(8);
    font_flush_queue(c);
    font_reset_queue(c);
}
PORT(8c07df40) { font_flush(c); }

/* 0x8C07DF80: FONT_SetCursor(x, y) */
static void font_set_cursor(kr_ctx *c, int16_t x, int16_t y) {
    ENTER(0x8c07df80u);
    if (x > 0) *EDIT(int32_t, FONT_CUR_X_ADDR) = (int32_t)x;
    if (y > 0) *EDIT(int32_t, FONT_CUR_Y_ADDR) = (int32_t)y;
}
PORT(8c07df80) { font_set_cursor(c, (int16_t)c->r[4], (int16_t)c->r[5]); }

/* 0x8C07DFC0: FONT_CharWidth(ch, space_width) -> pixel advance */
static int32_t font_char_width(kr_ctx *c, int8_t ch, int32_t space_width) {
    ENTER(0x8c07dfc0u);
    FRAME(12);
    if (ch == ' ') return space_width;
    int32_t idx = font_char_to_index(c, (uint8_t)ch);
    if (idx == -1) return space_width;
    int32_t main_g = (int32_t)(*VIEW(int8_t, FONT_CHAR_MAP_ADDR + (uint32_t)(idx * 3)));
    return (int32_t)(*VIEW(int8_t, FONT_GLYPH_RECTS_ADDR + ((uint32_t)main_g << 2) + 2u)) + 1;
}
PORT(8c07dfc0) { c->r[0] = (uint32_t)font_char_width(c, (int8_t)c->r[4], (int32_t)c->r[5]); }

/* 0x8C07E020: FONT_StringWidth(str) -> total advance */
static int32_t font_string_width(kr_ctx *c, uint32_t str_addr) {
    ENTER(0x8c07e020u);
    FRAME(20);
    int32_t total = 0;
    if (*VIEW(int8_t, str_addr) != 0) {
        for (;;) {
            total += font_char_width(c, *VIEW(int8_t, str_addr), 8);
            str_addr++;
            if (*VIEW(int8_t, str_addr) == 0) break;
            SPEND(8);
        }
    }
    return total;
}
PORT(8c07e020) { c->r[0] = (uint32_t)font_string_width(c, c->r[4]); }

/* 0x8C07E060: FONT_PrintCentered(str, y) */
static void font_print_centered(kr_ctx *c, uint32_t str_addr, int16_t y) {
    ENTER(0x8c07e060u);
    FRAME(16);
    int32_t w = font_string_width(c, str_addr);
    font_set_cursor(c, (int16_t)(256 - (w >> 1)), y);
    ON_STACK(4) {
        *EDIT(uint32_t, c->r[15]) = str_addr;
        font_print(c);
    }
}
PORT(8c07e060) { font_print_centered(c, c->r[4], (int16_t)c->r[5]); }

/* 0x8C07E0C0: FONT_PrintCenteredLeft(str, y) */
static void font_print_centered_left(kr_ctx *c, uint32_t str_addr, int16_t y) {
    ENTER(0x8c07e0c0u);
    FRAME(16);
    int32_t w = font_string_width(c, str_addr);
    font_set_cursor(c, (int16_t)(128 - (w >> 1)), y);
    ON_STACK(4) {
        *EDIT(uint32_t, c->r[15]) = str_addr;
        font_print(c);
    }
}
PORT(8c07e0c0) { font_print_centered_left(c, c->r[4], (int16_t)c->r[5]); }

/* 0x8C07E120: FONT_PrintCenteredRight(str, y) */
static void font_print_centered_right(kr_ctx *c, uint32_t str_addr, int16_t y) {
    ENTER(0x8c07e120u);
    FRAME(16);
    int32_t w = font_string_width(c, str_addr);
    font_set_cursor(c, (int16_t)(384 - (w >> 1)), y);
    ON_STACK(4) {
        *EDIT(uint32_t, c->r[15]) = str_addr;
        font_print(c);
    }
}
PORT(8c07e120) { font_print_centered_right(c, c->r[4], (int16_t)c->r[5]); }

/* 0x8C07E180: FONT_SetColor(color_code) */
static void font_set_color(kr_ctx *c, int8_t code) {
    ENTER(0x8c07e180u);
    FRAME(8);
    font_enqueue_char(c, 127, (int32_t)code, 0);
}
PORT(8c07e180) { font_set_color(c, (int8_t)c->r[4]); }

/* 0x8C07E1A0: FONT_VPrint(fmt, va_list) */
static void font_vprint(kr_ctx *c, uint32_t fmt_addr, uint32_t va_addr) {
    ENTER(0x8c07e1a0u);
    FRAME(296);
    uint32_t buf_addr = IN_FRAME(0);
    if (fmt_addr == 0u) return;

    int32_t line_step = (int16_t)(*VIEW(int16_t, FONT_HEIGHT_ADJ_ADDR) +
                                  (*VIEW(int16_t, FONT_TALL_FLAG_ADDR) != 0 ? 21 : 15));
    int32_t start_x = *VIEW(int32_t, FONT_CUR_X_ADDR);
    uint32_t p = fmt_addr;
    int8_t ch = *VIEW(int8_t, p);
    if (ch == 0) return;

    for (;;) {
        if (ch == '%') {
            p++;
            int8_t spec = *VIEW(int8_t, p);
            if (spec == 'd' || spec == 'x') {
                uint32_t num_fmt = (spec == 'd') ? FONT_FMT_DEC_ADDR : FONT_FMT_HEX_ADDR;
                uint32_t next_va = va_addr + 4u;
                if (next_va & 3u) next_va += 4u;
                va_addr = next_va;
                uint32_t arg_ptr = next_va - 4u;
                if (arg_ptr & 3u) arg_ptr -= 4u;
                uint32_t val = *VIEW(uint32_t, arg_ptr);
                ON_STACK(8) {
                    *EDIT(uint32_t, c->r[15] + 0u) = num_fmt;
                    *EDIT(uint32_t, c->r[15] + 4u) = val;
                    c->r[4] = buf_addr;
                    CALL(B2_LIB_SPRINTF);
                }
                p++;
                if (*VIEW(int8_t, buf_addr) == 0) {
                    SPEND(66);
                } else {
                    uint32_t s = buf_addr;
                    for (;;) {
                        int8_t sc = *VIEW(int8_t, s);
                        font_enqueue_char(c, sc, *VIEW(int32_t, FONT_CUR_X_ADDR), *VIEW(int32_t, FONT_CUR_Y_ADDR));
                        int32_t adv = font_char_width(c, *VIEW(int8_t, s), 8);
                        *EDIT(int32_t, FONT_CUR_X_ADDR) += adv;
                        s++;
                        if (*VIEW(int8_t, s) == 0) break;
                        SPEND(17);
                    }
                }
            } else if (spec == 's') {
                uint32_t next_va = va_addr + 4u;
                if (next_va & 3u) next_va += 4u;
                va_addr = next_va;
                uint32_t arg_ptr = next_va - 4u;
                if (arg_ptr & 3u) arg_ptr -= 4u;
                uint32_t s = *VIEW(uint32_t, arg_ptr);
                p++;
                if (*VIEW(int8_t, s) != 0) {
                    for (;;) {
                        int8_t sc = *VIEW(int8_t, s);
                        font_enqueue_char(c, sc, *VIEW(int32_t, FONT_CUR_X_ADDR), *VIEW(int32_t, FONT_CUR_Y_ADDR));
                        int32_t adv = font_char_width(c, *VIEW(int8_t, s), 8);
                        *EDIT(int32_t, FONT_CUR_X_ADDR) += adv;
                        s++;
                        if (*VIEW(int8_t, s) == 0) break;
                        SPEND(17);
                    }
                }
            } else if (spec == '%') {
                font_enqueue_char(c, spec, *VIEW(int32_t, FONT_CUR_X_ADDR), *VIEW(int32_t, FONT_CUR_Y_ADDR));
                int32_t adv = font_char_width(c, *VIEW(int8_t, p), 8);
                *EDIT(int32_t, FONT_CUR_X_ADDR) += adv;
                p++;
            } else if (spec == 'c') {
                uint32_t next_va = va_addr + 4u;
                if (next_va & 3u) next_va += 4u;
                va_addr = next_va;
                uint32_t arg_ptr = next_va - 4u;
                if (arg_ptr & 3u) arg_ptr -= 4u;
                int8_t cc = *VIEW(int8_t, arg_ptr);
                font_enqueue_char(c, cc, *VIEW(int32_t, FONT_CUR_X_ADDR), *VIEW(int32_t, FONT_CUR_Y_ADDR));
                int32_t adv = font_char_width(c, cc, 8);
                *EDIT(int32_t, FONT_CUR_X_ADDR) += adv;
                p++;
            } else {
                p++;
                if (spec > 'd') SPEND(36);
            }
        } else if (ch == '\n') {
            *EDIT(int32_t, FONT_CUR_X_ADDR) = (*VIEW(int16_t, FONT_INDENT_FLAG_ADDR) != 0) ? start_x : 10;
            *EDIT(int32_t, FONT_CUR_Y_ADDR) += line_step;
            p++;
        } else if (ch == '$') {
            *EDIT(int32_t, FONT_CUR_X_ADDR) = 10;
            start_x = 10;
            *EDIT(int32_t, FONT_CUR_Y_ADDR) = 16;
            p++;
        } else if (ch != ' ' && ch != '\t' && ch != '_') {
            font_enqueue_char(c, ch, *VIEW(int32_t, FONT_CUR_X_ADDR), *VIEW(int32_t, FONT_CUR_Y_ADDR));
            int32_t adv = font_char_width(c, *VIEW(int8_t, p), 8);
            *EDIT(int32_t, FONT_CUR_X_ADDR) += adv;
            p++;
        } else if (ch == '\t') {
            *EDIT(int32_t, FONT_CUR_X_ADDR) += 32;
            p++;
        } else {
            *EDIT(int32_t, FONT_CUR_X_ADDR) += 8;
            p++;
        }
        ch = *VIEW(int8_t, p);
        if (ch == 0) break;
        SPEND(333);
    }
}
PORT(8c07e1a0) { font_vprint(c, c->r[4], c->r[5]); }
