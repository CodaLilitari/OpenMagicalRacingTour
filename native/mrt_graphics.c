/* OpenMagicalRacingTour: native Kamui2 graphics library (US V1.001).
 *
 * Replaces the 25 hardware-facing Kamui2 functions called by the game with
 * Katana's own picture submission API (kr_picture.h), while leaving the
 * 12 pure-software strip-head/copy/version helpers recompiled.
 *
 * Vertex data for all 5 TA lists is staged inside the game's 2 MiB guest RAM
 * vertex buffer (KMSYSTEMCONFIGSTRUCT.pVertexBuffer) using 0x8Cxxxxxx pointers
 * in KMVERTEXBUFFDESC so both kmStartVertexStrip/kmSetVertex/kmSetUserClipping
 * and the game's direct Store Queue HUD text writer (0x8C066D00) append cleanly
 * into the same per-list buffers without touching hardware TA/PVR registers.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "kr/kr_console.h"
#include "kr/kr_lib.h"
#include "kr/kr_picture.h"
#include "kr/kr_state.h"
#include "mrt_coach.h"

#include <string.h>

/* The US V1.001 sky uses untextured strips at reciprocal depths from
 * 1e-6 (Blizzard Beach) through 5.01e-5 (Splash Mountain). Accept both
 * observed clip modes, excluding the nearer menu and fade rectangles. */
static int mrt_sky_material(uint32_t pcw, uint32_t isp, uint32_t tsp, float q) {
    return (pcw == 0x808e0102u || pcw == 0x808c0102u) &&
           isp == 0x88800001u && tsp == 0x20800000u && q >= 1.0e-6f && q <= 5.1e-5f;
}

#define KM_CALC_SURF_DESC   0x8C016660u     /* pure-software KMSURFACEDESC initializer */
#define KM_SMALL_VQ_SIZE    0x8C0169EAu     /* pure-software small-VQ byte size helper */

#define VRAM_FB0            0x00000000u     /* 32-bit path, 640x480x2 = 0x096000 */
#define VRAM_FB1            0x00100000u     /* 32-bit path, 640x480x2 = 0x096000 */
#define VRAM_BG_PLANE       0x001F0000u     /* 32-bit path, background plane scratch */
#define VRAM_TEX_BASE       0x00200000u     /* 64-bit path texture heap start */
#define VRAM_TEX_SIZE       0x00600000u     /* 6 MiB texture heap (0x200000..0x7FFFFF) */

#define MAX_VRAM_BLOCKS     2048u
#define SEND_CHUNK_BLOCKS   256u            /* 8 KiB host staging chunk for kr_picture_send */

struct vram_span {
    uint32_t off;
    uint32_t size;
};

static struct {
    uint32_t width, height;
    uint32_t bpp_mode, bpp_bytes, fb_format;
    uint32_t cfg_flags;
    uint32_t fb_addr[2];
    uint32_t back_idx;

    /* Clipping & render look state */
    uint32_t clip_x0, clip_y0, clip_x1, clip_y1;
    uint32_t tile_x0, tile_y0, tile_x1, tile_y1;
    uint32_t solid_from;
    float culling;
    uint32_t border_color;

    /* Background plane (3 header words + 3 vertices) */
    uint32_t bg_words[24];
    uint32_t bg_count;
    float bg_depth;

    /* Guest RAM vertex staging pointers */
    uint32_t vbuf_desc;
    uint32_t ptr_array_addr;
    uint32_t list_state_addr;
    uint32_t slice_base[5];
    uint32_t slice_end[5];

    /* Scene / pass / sync state */
    uint32_t picture;
    uint32_t pass_idx;
    uint32_t wait_vsync;
    uint32_t vblank_count;
    uint32_t last_flip_vblank;
    int in_scene;
    int render_busy;

    /* Coalescing VRAM free-list and active texture allocation table */
    uint32_t free_count;
    struct vram_span free_list[MAX_VRAM_BLOCKS];
    uint32_t alloc_count;
    struct vram_span allocs[MAX_VRAM_BLOCKS];
} gfx;

static int state_registered;
static const uint32_t zero_fog[128];
static const uint32_t zero_pal[1024];

static void register_state(void) {
    if (!state_registered) {
        kr_state_block("mrt-graphics", &gfx, sizeof gfx, KR_STATE_GAME);
        state_registered = 1;
    }
}

__attribute__((constructor))
static void init_graphics_state(void) {
    register_state();
}

void mrt_graphics_on_vblank(void) {
    gfx.vblank_count++;
}

void mrt_graphics_on_eor(void) {
    gfx.render_busy = 0;
}

static void vram_reset(void) {
    gfx.free_count = 1u;
    gfx.free_list[0].off = VRAM_TEX_BASE;
    gfx.free_list[0].size = VRAM_TEX_SIZE;
    gfx.alloc_count = 0u;
}

static uint32_t vram_alloc(uint32_t size) {
    if (!size) size = 32u;
    size = (size + 31u) & ~31u;
    if (gfx.alloc_count >= MAX_VRAM_BLOCKS) return 0u;
    for (uint32_t i = 0; i < gfx.free_count; i++) {
        if (gfx.free_list[i].size >= size) {
            uint32_t off = gfx.free_list[i].off;
            gfx.free_list[i].off += size;
            gfx.free_list[i].size -= size;
            if (gfx.free_list[i].size == 0u) {
                memmove(&gfx.free_list[i], &gfx.free_list[i + 1u],
                        (gfx.free_count - i - 1u) * sizeof gfx.free_list[0]);
                gfx.free_count--;
            }
            gfx.allocs[gfx.alloc_count].off = off;
            gfx.allocs[gfx.alloc_count].size = size;
            gfx.alloc_count++;
            return off;
        }
    }
    return 0u;
}

static void vram_free(uint32_t off) {
    uint32_t size = 0u;
    for (uint32_t i = 0; i < gfx.alloc_count; i++) {
        if (gfx.allocs[i].off == off) {
            size = gfx.allocs[i].size;
            gfx.allocs[i] = gfx.allocs[--gfx.alloc_count];
            break;
        }
    }
    if (!size) return;

    /* Insert into sorted free list and coalesce adjacent spans. */
    uint32_t pos = 0u;
    while (pos < gfx.free_count && gfx.free_list[pos].off < off) pos++;
    if (pos > 0u && gfx.free_list[pos - 1u].off + gfx.free_list[pos - 1u].size == off) {
        gfx.free_list[pos - 1u].size += size;
        if (pos < gfx.free_count &&
            gfx.free_list[pos - 1u].off + gfx.free_list[pos - 1u].size == gfx.free_list[pos].off) {
            gfx.free_list[pos - 1u].size += gfx.free_list[pos].size;
            memmove(&gfx.free_list[pos], &gfx.free_list[pos + 1u],
                    (gfx.free_count - pos - 1u) * sizeof gfx.free_list[0]);
            gfx.free_count--;
        }
        return;
    }
    if (pos < gfx.free_count && off + size == gfx.free_list[pos].off) {
        gfx.free_list[pos].off = off;
        gfx.free_list[pos].size += size;
        return;
    }
    if (gfx.free_count < MAX_VRAM_BLOCKS) {
        memmove(&gfx.free_list[pos + 1u], &gfx.free_list[pos],
                (gfx.free_count - pos) * sizeof gfx.free_list[0]);
        gfx.free_list[pos].off = off;
        gfx.free_list[pos].size = size;
        gfx.free_count++;
    }
}

static void reset_defaults(void) {
    memset(&gfx, 0, sizeof gfx);
    gfx.width = 640u;
    gfx.height = 480u;
    gfx.bpp_mode = 1u;          /* RGB565 */
    gfx.bpp_bytes = 2u;
    gfx.fb_format = 1u;
    gfx.fb_addr[0] = VRAM_FB0;
    gfx.fb_addr[1] = VRAM_FB1;
    gfx.clip_x0 = 0u;
    gfx.clip_y0 = 0u;
    gfx.clip_x1 = 640u;
    gfx.clip_y1 = 480u;
    gfx.tile_x0 = 0u;
    gfx.tile_y0 = 0u;
    gfx.tile_x1 = 19u;
    gfx.tile_y1 = 14u;
    gfx.solid_from = 0xFFu;
    gfx.culling = 1.0f;
    gfx.bg_depth = 1.0e-8f;
    gfx.wait_vsync = 1u;
    vram_reset();
}

static void reset_list_ptrs(kr_ctx *c, uint32_t vbuf_desc) {
    if (!gfx.ptr_array_addr) return;
    for (uint32_t l = 0; l < 5u; l++) {
        kr_write32(c, gfx.ptr_array_addr + 4u * l, gfx.slice_base[l]);
    }
    kr_write32(c, gfx.list_state_addr, 0u);
    if (vbuf_desc) {
        kr_write32(c, vbuf_desc + 0u, gfx.ptr_array_addr);
        kr_write32(c, vbuf_desc + 8u, gfx.list_state_addr);
    }
}

static int can_sleep_for_events(const kr_ctx *c) {
    return !((c->sr & KR_SR_BL) || (((c->sr & KR_SR_IMASK) >> 4) >= 6u));
}

static void wait_render_done(kr_ctx *c) {
    if (!can_sleep_for_events(c)) {
        gfx.render_busy = 0;
        return;
    }
    unsigned guard = 0;
    while (gfx.render_busy && guard++ < 64u) {
        kr_sleep(c, 0);
    }
    gfx.render_busy = 0;
}

static void wait_vblank_flip(kr_ctx *c) {
    uint32_t need = gfx.wait_vsync ? gfx.wait_vsync : 1u;
    if (!can_sleep_for_events(c)) return;
    unsigned guard = 0;
    while ((uint32_t)(gfx.vblank_count - gfx.last_flip_vblank) < need && guard++ < 128u) {
        kr_sleep(c, 0);
    }
    gfx.last_flip_vblank = gfx.vblank_count;
}

static uint32_t width_to_log2(uint32_t w) {
    uint32_t lv = 0u;
    while (w > 1u && lv < 10u) {
        w >>= 1;
        lv++;
    }
    return lv;
}

static void copy_ram_to_vram64(kr_ctx *c, uint32_t vram_off, uint32_t src_addr, uint32_t bytes) {
    uint32_t dst = 0xA4000000u | (vram_off & 0x007FFFFFu);
    uint32_t i = 0u;
    if (((dst | src_addr) & 3u) == 0u) {
        for (; i + 4u <= bytes; i += 4u) {
            kr_write32(c, dst + i, kr_read32(c, src_addr + i));
        }
    }
    for (; i < bytes; i++) {
        kr_write8(c, dst + i, kr_read8(c, src_addr + i));
    }
}

static uint32_t pack_argb_f32(float a, float r, float g, float b) {
    int ia = (int)(a * 255.0f);
    int ir = (int)(r * 255.0f);
    int ig = (int)(g * 255.0f);
    int ib = (int)(b * 255.0f);
    if (ia < 0) ia = 0; else if (ia > 255) ia = 255;
    if (ir < 0) ir = 0; else if (ir > 255) ir = 255;
    if (ig < 0) ig = 0; else if (ig > 255) ig = 255;
    if (ib < 0) ib = 0; else if (ib > 255) ib = 255;
    return ((uint32_t)ia << 24) | ((uint32_t)ir << 16) | ((uint32_t)ig << 8) | (uint32_t)ib;
}

static float read_f32(kr_ctx *c, uint32_t addr) {
    uint32_t bits = kr_read32(c, addr);
    float v;
    memcpy(&v, &bits, 4u);
    return v;
}

static void build_look(kr_picture_look *look, uint32_t to, uint32_t row_bytes, uint32_t format,
                       uint32_t x0, uint32_t y0, uint32_t x1, uint32_t y1) {
    memset(look, 0, sizeof *look);
    uint32_t right = x1 > x0 ? x1 - 1u : x0;
    uint32_t bottom = y1 > y0 ? y1 - 1u : y0;
    if (right >= gfx.width) right = gfx.width - 1u;
    if (bottom >= gfx.height) bottom = gfx.height - 1u;
    if (x0 > right) x0 = 0u;
    if (y0 > bottom) y0 = 0u;
    look->to = to;
    look->row_bytes = row_bytes;
    look->format = format;
    look->left = (uint16_t)x0;
    look->top = (uint16_t)y0;
    look->right = (uint16_t)right;
    look->bottom = (uint16_t)bottom;
    look->smallest = gfx.culling;
    look->sampled_at = 7u;
    look->solid_from = gfx.solid_from & 0xFFu;
    look->brightest = 0xFFFFFFFFu;
    look->darkest = 0x00000000u;
    look->fog = zero_fog;
    look->palette = zero_pal;
    look->behind = gfx.bg_depth;
    look->plane_at = VRAM_BG_PLANE;
    look->plane_words = gfx.bg_count;
    look->plane = gfx.bg_words;
}

/* 0x8C0146E0: kmInitDevice(dev) */
void mrt_gfx_init_device(kr_ctx *c) {
    mrt_coach_init();
    kr_overlay_wide_backdrop(kr_overlay_classic_mode() ? NULL : mrt_sky_material);
    register_state();
    reset_defaults();
    c->r[0] = 0u;
}

/* 0x8C016D20: kmUnloadDevice() */
void mrt_gfx_unload_device(kr_ctx *c) {
    register_state();
    reset_defaults();
    c->r[0] = 0u;
}

/* 0x8C016120: kmSetDisplayMode(mode, bpp, dither, aa) */
void mrt_gfx_set_display_mode(kr_ctx *c) {
    uint32_t mode = c->r[4], bpp = c->r[5], dither = c->r[6];
    register_state();
    (void)mode;
    gfx.width = 640u;
    gfx.height = 480u;
    gfx.bpp_mode = bpp;
    switch (bpp) {
    case 0u: gfx.fb_format = 0u; gfx.bpp_bytes = 2u; break;     /* RGB555 */
    case 1u: gfx.fb_format = 1u; gfx.bpp_bytes = 2u; break;     /* RGB565 */
    case 2u: gfx.fb_format = 3u; gfx.bpp_bytes = 2u; break;     /* ARGB1555 */
    case 3u: gfx.fb_format = 2u; gfx.bpp_bytes = 2u; break;     /* ARGB4444 */
    case 4u: gfx.fb_format = 4u; gfx.bpp_bytes = 3u; break;     /* RGB888 */
    case 5u: gfx.fb_format = 5u; gfx.bpp_bytes = 4u; break;     /* RGB0888 */
    case 6u: gfx.fb_format = 6u; gfx.bpp_bytes = 4u; break;     /* ARGB8888 */
    default: gfx.fb_format = 1u; gfx.bpp_bytes = 2u; break;
    }
    if (dither) gfx.fb_format |= 8u;
    gfx.clip_x0 = 0u;
    gfx.clip_y0 = 0u;
    gfx.clip_x1 = gfx.width;
    gfx.clip_y1 = gfx.height;
    gfx.tile_x0 = 0u;
    gfx.tile_y0 = 0u;
    gfx.tile_x1 = (gfx.width / 32u) - 1u;
    gfx.tile_y1 = (gfx.height / 32u) - 1u;
    c->r[0] = 0u;
}

/* 0x8C010620: kmSetSystemConfiguration(cfg) */
void mrt_gfx_set_system_configuration(kr_ctx *c) {
    uint32_t cfg = c->r[4];
    register_state();
    if (!cfg) { c->r[0] = 0u; return; }

    gfx.cfg_flags = kr_read32(c, cfg + 4u);
    uint32_t pp_fb = kr_read32(c, cfg + 8u);
    uint32_t num_fb = kr_read32(c, cfg + 12u);
    uint32_t vbuf_desc = kr_read32(c, cfg + 36u);
    uint32_t p_vbuf = kr_read32(c, cfg + 44u);
    uint32_t vbuf_size = kr_read32(c, cfg + 48u);

    vram_reset();
    gfx.back_idx = 0u;
    gfx.render_busy = 0;
    gfx.in_scene = 0;
    gfx.pass_idx = 0u;

    /* Populate caller's framebuffer surface descriptors. */
    if (pp_fb && num_fb) {
        if (num_fb > 2u) num_fb = 2u;
        for (uint32_t i = 0; i < num_fb; i++) {
            uint32_t sd = kr_read32(c, pp_fb + 4u * i);
            if (!sd) continue;
            kr_write32(c, sd + 0u, 1u);                         /* framebuffer surface */
            kr_write32(c, sd + 4u, 0u);
            kr_write32(c, sd + 8u, gfx.bpp_mode);
            kr_write32(c, sd + 12u, gfx.width);
            kr_write32(c, sd + 16u, gfx.height);
            kr_write32(c, sd + 20u, gfx.width * gfx.height * gfx.bpp_bytes);
            kr_write32(c, sd + 24u, 0u);
            kr_write32(c, sd + 28u, 0xA5000000u | gfx.fb_addr[i]);
        }
    }

    /* Partition the game's guest RAM vertex buffer into 5 per-list TA slices. */
    uint32_t base = (0x80000000u | (p_vbuf & 0x0FFFFFFFu));
    base = (base + 31u) & ~31u;
    uint32_t avail = vbuf_size > 0x100u ? (vbuf_size - 0x100u) & ~31u : 0u;
    gfx.vbuf_desc = vbuf_desc;
    gfx.ptr_array_addr = base + 0x00u;
    gfx.list_state_addr = base + 0x20u;

    static const uint32_t pct[5] = { 38u, 2u, 38u, 2u, 20u };
    uint32_t cursor = base + 0x100u;
    for (uint32_t l = 0; l < 5u; l++) {
        uint32_t sz = (l == 4u)
            ? ((base + 0x100u + avail) - cursor) & ~31u
            : ((avail / 100u) * pct[l]) & ~31u;
        gfx.slice_base[l] = cursor;
        gfx.slice_end[l] = cursor + sz;
        cursor += sz;
    }
    reset_list_ptrs(c, vbuf_desc);
    c->r[0] = 0u;
}

/* 0x8C010840: kmSetWaitVsyncCount(count) */
void mrt_gfx_set_wait_vsync_count(kr_ctx *c) {
    int32_t n = (int32_t)c->r[4];
    if (n < 0) n = -n;
    gfx.wait_vsync = n > 0 ? (uint32_t)n : 1u;
    c->r[0] = 0u;
}

/* 0x8C010C80: kmBlankScreen(flag) */
void mrt_gfx_blank_screen(kr_ctx *c) {
    (void)c;
    c->r[0] = 0u;
}

void (*mrt_before_scene)(kr_ctx *c);            /* mrt_sight.c, if it is in the build */

/* 0x8C010A60: kmBeginScene(cfg) */
void mrt_gfx_begin_scene(kr_ctx *c) {
    if (mrt_before_scene) mrt_before_scene(c);
    gfx.in_scene = 1;
    gfx.pass_idx = 0u;
    gfx.picture = (gfx.picture + 1u) % KR_PICTURES;
    c->r[0] = 0u;
}

/* 0x8C0108C0: kmBeginPass(vbuf_desc) */
void mrt_gfx_begin_pass(kr_ctx *c) {
    reset_list_ptrs(c, c->r[4] ? c->r[4] : gfx.vbuf_desc);
    c->r[0] = 0u;
}

/* 0x8C010F60: kmEndPass(vbuf_desc) */
void mrt_gfx_end_pass(kr_ctx *c) {
    uint32_t vbuf_desc = c->r[4] ? c->r[4] : gfx.vbuf_desc;
    uint32_t cols = (gfx.tile_x1 >= gfx.tile_x0) ? (gfx.tile_x1 + 1u) : (gfx.width / 32u);
    uint32_t rows = (gfx.tile_y1 >= gfx.tile_y0) ? (gfx.tile_y1 + 1u) : (gfx.height / 32u);
    if (cols < 1u) cols = 1u; else if (cols > 20u) cols = 20u;
    if (rows < 1u) rows = 1u; else if (rows > 15u) rows = 15u;

    kr_picture_pass(gfx.picture, gfx.pass_idx == 0u, cols, rows, 0);

    uint32_t chunk[SEND_CHUNK_BLOCKS * 8u];
    static const uint32_t eol[8] = { 0u };

    uint32_t ptr_arr = vbuf_desc ? kr_read32(c, vbuf_desc + 0u) : gfx.ptr_array_addr;
    if (ptr_arr) {
        for (uint32_t l = 0; l < 5u; l++) {
            uint32_t cur = kr_read32(c, ptr_arr + 4u * l);
            uint32_t base = gfx.slice_base[l];
            if (cur <= base || cur > gfx.slice_end[l]) continue;
            uint32_t blocks = (cur - base) / 32u;
            if (!blocks) continue;

            uint32_t addr = base;
            while (blocks > 0u) {
                uint32_t take = blocks > SEND_CHUNK_BLOCKS ? SEND_CHUNK_BLOCKS : blocks;
                for (uint32_t i = 0; i < take * 8u; i++) {
                    chunk[i] = kr_read32(c, addr + 4u * i);
                }
                kr_picture_send(c, chunk, take);
                addr += take * 32u;
                blocks -= take;
            }
            kr_picture_send(c, eol, 1u);
        }
    }

    reset_list_ptrs(c, vbuf_desc);
    gfx.pass_idx++;
    c->r[0] = 0u;
}

/* 0x8C011100: kmEndScene(cfg) */
void mrt_gfx_end_scene(kr_ctx *c) {
    gfx.in_scene = 0;
    c->r[0] = 0u;
}

/* 0x8C0149A0: kmFlipFrameBuffer / kmRender variant (r4 == 1 -> no flip, r4 != 1 -> flip) */
void mrt_gfx_render_no_flip(kr_ctx *c) {
    uint32_t mode = c->r[4];
    wait_render_done(c);
    kr_picture_look look;
    build_look(&look, gfx.fb_addr[gfx.back_idx], gfx.width * gfx.bpp_bytes, gfx.fb_format,
               gfx.clip_x0, gfx.clip_y0, gfx.clip_x1, gfx.clip_y1);
    gfx.render_busy = 1;
    kr_picture_draw(gfx.picture, &look);
    wait_render_done(c);
    if (mode != 1u) {
        wait_vblank_flip(c);
        gfx.back_idx ^= 1u;
    }
    c->r[0] = 0u;
}

/* 0x8C014A40: kmRenderTexture(surf, autoflip) */
void mrt_gfx_render_texture(kr_ctx *c) {
    uint32_t surf = c->r[4];
    wait_render_done(c);
    if (surf) {
        uint32_t w = kr_read32(c, surf + 12u);
        uint32_t h = kr_read32(c, surf + 16u);
        uint32_t p_surf = kr_read32(c, surf + 28u);
        if (!w) w = gfx.width;
        if (!h) h = gfx.height;
        kr_picture_look look;
        build_look(&look, p_surf & 0x007FFFFFu, w * 2u, 1u, 0u, 0u, w, h);
        gfx.render_busy = 1;
        kr_picture_draw(gfx.picture, &look);
        wait_render_done(c);
    }
    c->r[0] = 0u;
}

/* 0x8C014AC0: kmRender(mode) — r4 == 0 (KM_RENDER_FLIP) flips on VBLANK, r4 == 1 does not */
void mrt_gfx_render(kr_ctx *c) {
    uint32_t mode = c->r[4];
    wait_render_done(c);
    kr_picture_look look;
    build_look(&look, gfx.fb_addr[gfx.back_idx], gfx.width * gfx.bpp_bytes, gfx.fb_format,
               gfx.clip_x0, gfx.clip_y0, gfx.clip_x1, gfx.clip_y1);
    gfx.render_busy = 1;
    kr_picture_draw(gfx.picture, &look);
    wait_render_done(c);
    if (mode != 1u) {
        wait_vblank_flip(c);
        gfx.back_idx ^= 1u;
    }
    c->r[0] = 0u;
}

/* 0x8C014BC0: kmSetBackGroundPlane(strip_head, vtype, v0, v1, v2) */
void mrt_gfx_set_background_plane(kr_ctx *c) {
    uint32_t head = c->r[4];
    uint32_t vtype = c->r[5];
    uint32_t verts[3] = { c->r[6], c->r[7], kr_read32(c, c->r[15]) };
    if (!head || !verts[0] || !verts[1] || !verts[2]) {
        c->r[0] = 0u;
        return;
    }
    uint32_t pcw = kr_read32(c, head + 0u);
    uint32_t isp = kr_read32(c, head + 4u);
    uint32_t tsp = kr_read32(c, head + 8u);
    uint32_t tcw = kr_read32(c, head + 12u);

    gfx.bg_words[0] = (isp & 0xFFC30000u) | ((pcw & 0xFu) << 22);
    gfx.bg_words[1] = tsp;
    gfx.bg_words[2] = tcw;
    gfx.bg_depth = read_f32(c, verts[0] + 12u);

    int textured = (pcw & 8u) != 0u;
    uint32_t w = 3u;
    for (int i = 0; i < 3; i++) {
        uint32_t v = verts[i];
        gfx.bg_words[w++] = kr_read32(c, v + 4u);   /* x */
        gfx.bg_words[w++] = kr_read32(c, v + 8u);   /* y */
        gfx.bg_words[w++] = kr_read32(c, v + 12u);  /* z */
        if (textured) {
            gfx.bg_words[w++] = kr_read32(c, v + 16u);  /* u */
            gfx.bg_words[w++] = kr_read32(c, v + 20u);  /* v */
        }
        uint32_t col;
        if (vtype == 1u) {
            col = pack_argb_f32(read_f32(c, v + 16u), read_f32(c, v + 20u),
                                read_f32(c, v + 24u), read_f32(c, v + 28u));
        } else if (vtype == 5u) {
            col = pack_argb_f32(read_f32(c, v + 32u), read_f32(c, v + 36u),
                                read_f32(c, v + 40u), read_f32(c, v + 44u));
        } else {
            col = kr_read32(c, v + 24u);
        }
        gfx.bg_words[w++] = col;
    }
    gfx.bg_count = w;
    c->r[0] = 0u;
}

/* 0x8C010EA0: kmCreateTextureSurface(surf, w, h, type) */
void mrt_gfx_create_texture_surface(kr_ctx *c) {
    uint32_t surf = c->r[4], w = c->r[5], h = c->r[6], type = c->r[7];
    uint32_t rc = kr_lib_call(c, KM_CALC_SURF_DESC, surf, w, h, type);
    if (rc != 0u) {
        c->r[0] = rc;
        return;
    }
    uint32_t surf_type = kr_read32(c, surf + 0u) & 0xFFFFu;
    uint32_t size = (surf_type == 3u)
        ? kr_lib_call(c, KM_SMALL_VQ_SIZE, surf, 0u, 0u, 0u)
        : kr_read32(c, surf + 20u);
    /* Small VQ textures place indices at pSurface + 0x800; ensure full span is reserved. */
    if (surf_type == 3u && size < 0x1000u) {
        uint32_t lv = width_to_log2(kr_read32(c, surf + 12u));
        static const uint32_t mip_idx[11] = {
            0x1, 0x2, 0x6, 0x16, 0x56, 0x156, 0x556, 0x1556, 0x5556, 0x15556, 0x55556
        };
        uint32_t need = 0x800u + mip_idx[lv] + 16u;
        if (size < need) size = need;
    }
    uint32_t off = vram_alloc(size);
    if (!off) {
        c->r[0] = 3u;   /* KMSTATUS_NOT_ENOUGH_MEMORY */
        return;
    }
    kr_write32(c, surf + 28u, 0xA4000000u | off);
    c->r[0] = 0u;
}

/* 0x8C012D80: kmFreeTexture(surf) */
void mrt_gfx_free_texture(kr_ctx *c) {
    uint32_t surf = c->r[4];
    if (surf) {
        uint32_t p = kr_read32(c, surf + 28u);
        if (p) {
            vram_free(p & 0x007FFFFFu);
            kr_write32(c, surf + 28u, 0u);
        }
    }
    c->r[0] = 0u;
}

/* 0x8C014840: kmLoadTexture(surf, data) */
void mrt_gfx_load_texture(kr_ctx *c) {
    uint32_t surf = c->r[4], src = c->r[5];
    if (!surf || !src) { c->r[0] = 0u; return; }

    uint32_t surf_type = kr_read32(c, surf + 0u) & 0xFFFFu;
    uint32_t w = kr_read32(c, surf + 12u);
    uint32_t size = kr_read32(c, surf + 20u);
    uint32_t attr = kr_read32(c, surf + 24u);
    uint32_t vram_off = kr_read32(c, surf + 28u) & 0x007FFFFFu;
    uint32_t lv = width_to_log2(w);

    if (surf_type == 3u) {
        static const uint32_t mip_cb[11]   = { 0, 0, 0, 0x80, 0x80, 0x200, 0x800, 0, 0, 0, 0xAC };
        static const uint32_t mip_idx[11]  = { 0x1, 0x2, 0x6, 0x16, 0x56, 0x156, 0x556, 0x1556, 0x5556, 0x15556, 0x55556 };
        static const uint32_t nomip_cb[11] = { 0, 0, 0, 0x80, 0x80, 0x100, 0x400, 0, 0, 0, 0x80 };
        static const uint32_t nomip_idx[11]= { 0, 0x1, 0x4, 0x10, 0x40, 0x100, 0x400, 0x1000, 0x4000, 0x10000, 0x40000 };
        uint32_t cb = (attr & 0x80000000u) ? mip_cb[lv] : nomip_cb[lv];
        uint32_t idx = (attr & 0x80000000u) ? (mip_idx[lv] + 10u) : nomip_idx[lv];
        copy_ram_to_vram64(c, vram_off, src, cb);
        copy_ram_to_vram64(c, vram_off + 0x800u, src + cb, idx);
    } else if (!(attr & 0x04000000u) && (attr & 0x80000000u) &&
               !(attr & 0x40000000u) && !(attr & 0x00008000u)) {
        static const uint32_t mip_tex[11] = {
            0, 0, 0, 0xAC, 0x2AC, 0xAAC, 0x2AAC, 0xAAAC, 0x2AAAC, 0xAAAAC, 0x2AAAAC
        };
        copy_ram_to_vram64(c, vram_off + 4u, src, mip_tex[lv] + 4u);
    } else {
        copy_ram_to_vram64(c, vram_off, src, size);
    }
    c->r[0] = 0u;
}

/* 0x8C016080: kmSetBorderColor(color) */
void mrt_gfx_set_border_color(kr_ctx *c) {
    gfx.border_color = kr_read32(c, c->r[15]);
    c->r[0] = 0u;
}

/* 0x8C0160C0: kmSetCullingRegister(fr4) */
void mrt_gfx_set_culling_register(kr_ctx *c) {
    gfx.culling = kr_f(c, 4);
    c->r[0] = 0u;
}

/* 0x8C016280: kmSetRegionClipping(x0, y0, x1, y1) — pixel coordinates */
void mrt_gfx_set_region_clipping(kr_ctx *c) {
    gfx.clip_x0 = c->r[4];
    gfx.clip_y0 = c->r[5];
    gfx.clip_x1 = c->r[6];
    gfx.clip_y1 = c->r[7];
    c->r[0] = 0u;
}

/* 0x8C0162C0: kmSetPunchthroughPolygonAlphaThreshold(ref) */
void mrt_gfx_set_punchthrough_alpha(kr_ctx *c) {
    gfx.solid_from = c->r[4] & 0xFFu;
    c->r[0] = 0u;
}

/* 0x8C016320: kmSetTileClipping(tx0, ty0, tx1, ty1) — inclusive tile coordinates */
void mrt_gfx_set_tile_clipping(kr_ctx *c) {
    gfx.tile_x0 = c->r[4];
    gfx.tile_y0 = c->r[5];
    gfx.tile_x1 = c->r[6];
    gfx.tile_y1 = c->r[7];
    c->r[0] = 0u;
}

static void append_words(kr_ctx *c, uint32_t ptr_arr, uint32_t list, const uint32_t *words, uint32_t count) {
    uint32_t cur = kr_read32(c, ptr_arr + 4u * list);
    uint32_t bytes = count * 4u;
    if (cur < gfx.slice_base[list] || cur + bytes > gfx.slice_end[list]) return;
    for (uint32_t i = 0; i < count; i++) {
        kr_write32(c, cur + 4u * i, words[i]);
    }
    kr_write32(c, ptr_arr + 4u * list, cur + bytes);
}

/* 0x8C016360: kmSetUserClipping(vbuf_desc, mode, list, rect) */
void mrt_gfx_set_user_clipping(kr_ctx *c) {
    uint32_t vbuf_desc = c->r[4] ? c->r[4] : gfx.vbuf_desc;
    uint32_t mode = c->r[5];
    uint32_t list = c->r[6];
    uint32_t rect = c->r[7];
    if (!vbuf_desc || list > 4u || !rect) { c->r[0] = 0u; return; }

    uint32_t ptr_arr = kr_read32(c, vbuf_desc + 0u);
    if (!ptr_arr) { c->r[0] = 0u; return; }

    /* If the list is still empty, open it with an offscreen dummy quad so kr_ta_track
     * latches ta.list = list before the User Tile Clip control block arrives. */
    uint32_t cur = kr_read32(c, ptr_arr + 4u * list);
    if (cur == gfx.slice_base[list]) {
        uint32_t head[8] = {
            ((list & 1u) ? 0x81000040u : 0xA0000000u) | (list << 24) | 0x00800000u | ((mode & 3u) << 16),
            0x01000000u, 0x00800440u, 0x00000000u, 0x00000000u, 0x00000000u, 0xFFFFFFFFu, 0xFFFFFFFFu
        };
        /* Valid 1x1 offscreen quad: (-10,-10), (-9,-10), (-9,-9), (-10,-9) at z=0.1 */
        static const uint32_t dummy_vtx[16] = {
            0xF0000000u,
            0xC1200000u, 0xC1200000u, 0x3DCCCCCDu,
            0xC1100000u, 0xC1200000u, 0x3DCCCCCDu,
            0xC1100000u, 0xC1100000u, 0x3DCCCCCDu,
            0xC1200000u, 0xC1100000u,
            0u, 0u, 0u, 0u
        };
        append_words(c, ptr_arr, list, head, 8u);
        append_words(c, ptr_arr, list, dummy_vtx, 16u);
    }
    uint32_t clip[8] = {
        0x20000000u, 0u, 0u, 0u,
        kr_read32(c, rect + 0u), kr_read32(c, rect + 4u),
        kr_read32(c, rect + 8u), kr_read32(c, rect + 12u)
    };
    append_words(c, ptr_arr, list, clip, 8u);
    c->r[0] = 0u;
}

/* 0x8C0165C0: kmStartVertexStrip(vbuf_desc, strip_head) */
void mrt_gfx_start_vertex_strip(kr_ctx *c) {
    uint32_t vbuf_desc = c->r[4] ? c->r[4] : gfx.vbuf_desc;
    uint32_t head = c->r[5];
    if (!vbuf_desc || !head) { c->r[0] = 0u; return; }

    uint32_t w0 = kr_read32(c, head);
    uint32_t list = (w0 >> 24) & 7u;
    if (list > 4u) { c->r[0] = 0u; return; }

    uint32_t ptr_arr = kr_read32(c, vbuf_desc + 0u);
    uint32_t list_st = kr_read32(c, vbuf_desc + 8u);
    if (!ptr_arr || !list_st) { c->r[0] = 0u; return; }

    kr_write32(c, list_st, list);
    uint32_t words = (w0 & 0x1400u) ? 16u : 8u;
    uint32_t cur = kr_read32(c, ptr_arr + 4u * list);
    if (cur >= gfx.slice_base[list] && cur + 4u * words <= gfx.slice_end[list]) {
        for (uint32_t i = 0; i < words; i++) {
            kr_write32(c, cur + 4u * i, kr_read32(c, head + 4u * i));
        }
        kr_write32(c, ptr_arr + 4u * list, cur + 4u * words);
    }
    c->r[0] = 0u;
}

/* 0x8C016540: kmSetVertex(vbuf_desc, vtx, vtype, vsize) */
void mrt_gfx_set_vertex(kr_ctx *c) {
    uint32_t vbuf_desc = c->r[4] ? c->r[4] : gfx.vbuf_desc;
    uint32_t vtx = c->r[5];
    uint32_t vsize = c->r[7];
    if (!vbuf_desc || !vtx) { c->r[0] = 0u; return; }

    uint32_t ptr_arr = kr_read32(c, vbuf_desc + 0u);
    uint32_t list_st = kr_read32(c, vbuf_desc + 8u);
    if (!ptr_arr || !list_st) { c->r[0] = 0u; return; }

    uint32_t list = kr_read32(c, list_st);
    if (list > 4u) { c->r[0] = 0u; return; }

    uint32_t words = (vsize == 64u) ? 16u : 8u;
    uint32_t cur = kr_read32(c, ptr_arr + 4u * list);
    if (cur >= gfx.slice_base[list] && cur + 4u * words <= gfx.slice_end[list]) {
        for (uint32_t i = 0; i < words; i++) {
            kr_write32(c, cur + 4u * i, kr_read32(c, vtx + 4u * i));
        }
        kr_write32(c, ptr_arr + 4u * list, cur + 4u * words);
    }
    c->r[0] = 0u;
}
