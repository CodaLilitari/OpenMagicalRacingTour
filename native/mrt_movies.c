/* OpenMagicalRacingTour: native CRI Sofdec movie player (US V1.001).
 *
 * Replaces CRI Sofdec (mwPly*) and Sega's movie sound library (sd*, MANATEE2.DRV)
 * with Katana's clean-room MPEG-1 / ADX decoder (kr_film.h), drawing decoded
 * frames through Kamui2 textures + vertex strips (compatible with both recompiled
 * Kamui2 and native mrt_graphics.c) and mixing decoded ADX movie audio into
 * kr_mixer_set_preclip.
 *
 * Retires CRI Sofdec, syThrd worker threading, hardware YUV conversion, Sega sd*,
 * MANATEE2.DRV, and G2 DMA ch0 while leaving MRT's movie wrapper (0x8C05C6A0..
 * 0x8C05CDD0) and skip/controller/Kamui lifecycle untouched.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "kr/kr_disc.h"
#include "kr/kr_files.h"
#include "kr/kr_film.h"
#include "kr/kr_lib.h"
#include "kr/kr_mixer.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GD_FS_OPEN          0x8C045930u
#define GD_FS_CLOSE         0x8C04439Cu
#define KM_CREATE_TEX       0x8C010EA0u
#define KM_FREE_TEX         0x8C012D80u
#define KM_START_STRIP      0x8C0165C0u
#define KM_SET_VERTEX       0x8C016540u
#define DEFAULT_VBUF_DESC   0x8C14B970u

#define FN_DESTROY          0x8C02736Au
#define FN_START_FNAME      0x8C0274C6u
#define FN_STOP             0x8C0276B4u
#define FN_GET_STAT         0x8C0276E2u

#define TEX_DIM             512u
#define FILM_TSP            0x20002036u
#define WORK_TOTAL_BYTES    1024u

#define KM_TEX_TWIDDLED_RGB565 0x0101u

enum {
    MWD_STAT_STOP    = 0,
    MWD_STAT_PREP    = 1,
    MWD_STAT_PLAYING = 2,
    MWD_STAT_PLAYEND = 3,
    MWD_STAT_ERROR   = 4
};

#define AUDIO_CHUNK 512u

static struct {
    kr_film *film;
    struct kr_disc_file file;
    struct kr_film_about about;
    uint32_t vbuf_desc;
    uint32_t work_base;
    uint32_t surf_addr;
    uint32_t head_addr;
    uint32_t vtx_addr;
    uint32_t vram_addr;         /* 0xA4000000 | (pSurface & 0x007FFFFF) */
    uint64_t start_cycles;
    uint64_t frames_shown;
    unsigned stat;
    unsigned volume;            /* 0..127 from sdSndSetMasterVolume */
    uint32_t texture_word;
    int has_tex;
    int has_frame;
    int log_files;
    int log_checked;
    /* Audio resampling state (source rate -> 44100 Hz) */
    int16_t pcm_l[AUDIO_CHUNK];
    int16_t pcm_r[AUDIO_CHUNK];
    unsigned pcm_pos, pcm_len;
    uint32_t resamp_phase;
    uint32_t resamp_step;
    int16_t last_l, last_r;
} mov;

static uint32_t twid_x[TEX_DIM], twid_y[TEX_DIM];
static int twid_ready;

static void init_twiddle(void) {
    if (twid_ready) return;
    for (unsigned i = 0; i < TEX_DIM; i++) {
        uint32_t vx = 0, vy = 0;
        for (unsigned b = 0; b < 9u; b++) {
            if (i & (1u << b)) {
                vy |= 1u << (2u * b);
                vx |= 1u << (2u * b + 1u);
            }
        }
        twid_x[i] = vx;
        twid_y[i] = vy;
    }
    twid_ready = 1;
}

static size_t movie_read(void *user, uint64_t offset, void *to, size_t bytes) {
    struct kr_disc_file *f = (struct kr_disc_file *)user;
    size_t got = kr_disc_read_file(f, offset, to, bytes);
    if (got && mov.log_files) {
        uint32_t first = (uint32_t)(offset / 2048u);
        uint32_t last = (uint32_t)((offset + got - 1u) / 2048u);
        fprintf(stderr, "files: read fad %u count %u\n",
                f->lba + first + 150u, last - first + 1u);
    }
    return got;
}

static void movie_preclip(int32_t *sum, unsigned frames, void *user) {
    (void)user;
    if (!mov.film || mov.stat != MWD_STAT_PLAYING || !mov.about.channels || !mov.resamp_step) return;
    int32_t gain = (int32_t)(mov.volume > 127u ? 127u : mov.volume);
    for (unsigned i = 0; i < frames; i++) {
        while (mov.resamp_phase >= 0x10000u) {
            mov.resamp_phase -= 0x10000u;
            if (mov.pcm_pos >= mov.pcm_len) {
                mov.pcm_len = kr_film_sound(mov.film, mov.pcm_l, mov.pcm_r, AUDIO_CHUNK);
                mov.pcm_pos = 0;
            }
            if (mov.pcm_pos < mov.pcm_len) {
                mov.last_l = mov.pcm_l[mov.pcm_pos];
                mov.last_r = mov.pcm_r[mov.pcm_pos];
                mov.pcm_pos++;
            } else {
                mov.last_l = 0;
                mov.last_r = 0;
            }
        }
        sum[2u * i + 0u] += (int32_t)mov.last_l * gain / 127;
        sum[2u * i + 1u] += (int32_t)mov.last_r * gain / 127;
        mov.resamp_phase += mov.resamp_step;
    }
}

static uint16_t ycbcr_to_rgb565(int y, int cb, int cr) {
    int c298 = 298 * (y - 16) + 128;
    int d = cb - 128;
    int e = cr - 128;
    int r = (c298 + 409 * e) >> 8;
    int g = (c298 - 100 * d - 208 * e) >> 8;
    int b = (c298 + 516 * d) >> 8;
    if (r < 0) r = 0; else if (r > 255) r = 255;
    if (g < 0) g = 0; else if (g > 255) g = 255;
    if (b < 0) b = 0; else if (b > 255) b = 255;
    return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

static void upload_picture(kr_ctx *c, const struct kr_film_picture *pic) {
    init_twiddle();
    uint32_t w = pic->width < TEX_DIM ? pic->width : TEX_DIM;
    uint32_t h = (pic->height < TEX_DIM ? pic->height : TEX_DIM) & ~1u;
    /* Write twiddled RGB565 pairs directly to 64-bit VRAM path (y bit 0 = adjacent 16-bit halfwords). */
    for (uint32_t y = 0; y < h; y += 2u) {
        const uint8_t *yr0 = pic->y + y * pic->stride;
        const uint8_t *yr1 = pic->y + (y + 1u) * pic->stride;
        const uint8_t *cbr = pic->cb + (y >> 1) * pic->chroma_stride;
        const uint8_t *crr = pic->cr + (y >> 1) * pic->chroma_stride;
        uint32_t ty = twid_y[y];
        for (uint32_t x = 0; x < w; x++) {
            int cb = cbr[x >> 1], cr = crr[x >> 1];
            uint32_t p0 = ycbcr_to_rgb565(yr0[x], cb, cr);
            uint32_t p1 = ycbcr_to_rgb565(yr1[x], cb, cr);
            kr_write32(c, mov.vram_addr + 2u * (ty | twid_x[x]), p0 | (p1 << 16));
        }
    }
    kr_film_surface(pic, FILM_TSP, mov.texture_word, TEX_DIM, TEX_DIM);
    mov.has_frame = 1;
}

static void write_f32(kr_ctx *c, uint32_t addr, float v) {
    uint32_t bits;
    memcpy(&bits, &v, 4u);
    kr_write32(c, addr, bits);
}

static void write_vtx(kr_ctx *c, uint32_t addr, uint32_t pcw, float x, float y, float u, float v) {
    kr_write32(c, addr + 0u, pcw);
    write_f32(c, addr + 4u, x);
    write_f32(c, addr + 8u, y);
    write_f32(c, addr + 12u, 1.0f);
    write_f32(c, addr + 16u, u);
    write_f32(c, addr + 20u, v);
    kr_write32(c, addr + 24u, 0xFFFFFFFFu);
    kr_write32(c, addr + 28u, 0x00000000u);
}

static void close_movie(kr_ctx *c) {
    kr_film_surface(NULL, 0, 0, 0, 0);
    kr_mixer_set_preclip(NULL, NULL);
    if (mov.film) {
        kr_film_close(mov.film);
        mov.film = NULL;
    }
    if (mov.has_tex && mov.surf_addr) {
        kr_lib_call(c, KM_FREE_TEX, mov.surf_addr, 0u, 0u, 0u);
        mov.has_tex = 0;
    }
    mov.has_frame = 0;
    mov.stat = MWD_STAT_STOP;
}

/* 0x8C022594: sdDrvInit(out_handle) */
void mrt_movies_sd_init(kr_ctx *c) {
    if (c->r[4]) kr_write32(c, c->r[4], 1u);
    c->r[0] = 0u;
}

/* 0x8C022BAC: sdSndSetMasterVolume(vol) */
void mrt_movies_sd_volume(kr_ctx *c) {
    mov.volume = c->r[4] & 0x7Fu;
    c->r[0] = 0u;
}

/* 0x8C026A40: mwPlyInitSfdFx */
void mrt_movies_init(kr_ctx *c) {
    memset(&mov, 0, sizeof mov);
    mov.vbuf_desc = DEFAULT_VBUF_DESC;
    mov.volume = 124u;
    if (!mov.log_checked) {
        mov.log_files = getenv("KR_LOG_FILES") != NULL;
        mov.log_checked = 1;
    }
    c->r[0] = 0u;
}

/* 0x8C026BA8: mwPlyFinishSfdFx */
void mrt_movies_finish(kr_ctx *c) {
    close_movie(c);
    c->r[0] = 0u;
}

/* 0x8C026CBE: mwPlySetVertexBuffer(vbuf_desc) */
void mrt_movies_set_vbuf(kr_ctx *c) {
    if (c->r[4]) mov.vbuf_desc = c->r[4];
    c->r[0] = 0u;
}

/* 0x8C028A16: mwPlyCalcWorkCrmd -> work bytes needed for handle + 512x512 upload buffer */
void mrt_movies_calc_work(kr_ctx *c) {
    c->r[0] = WORK_TOTAL_BYTES;
}

/* 0x8C026FEC: mwPlyCreateSofdec(cprm) -> handle */
void mrt_movies_create(kr_ctx *c) {
    uint32_t cprm = c->r[4];
    if (!cprm) { c->r[0] = 0u; return; }
    uint32_t work = kr_read32(c, cprm + 20u);
    uint32_t work_size = kr_read32(c, cprm + 24u);
    if (!work || work_size < WORK_TOTAL_BYTES) { c->r[0] = 0u; return; }

    close_movie(c);
    if (!mov.log_checked) {
        mov.log_files = getenv("KR_LOG_FILES") != NULL;
        mov.log_checked = 1;
    }
    if (!mov.vbuf_desc) mov.vbuf_desc = DEFAULT_VBUF_DESC;

    uint32_t aligned = (work + 31u) & ~31u;
    mov.work_base = aligned;
    uint32_t vtable = aligned + 0x010u;
    mov.surf_addr = aligned + 0x080u;
    mov.head_addr = aligned + 0x0C0u;
    mov.vtx_addr  = aligned + 0x100u;
    mov.vram_addr = 0u;

    /* Populate fake mwPly handle + vtable inside caller-owned work area. */
    kr_write32(c, aligned, vtable);
    for (uint32_t off = 0; off < 48u; off += 4u) kr_write32(c, vtable + off, 0u);
    kr_write32(c, vtable + 20u, FN_DESTROY);
    kr_write32(c, vtable + 24u, FN_START_FNAME);
    kr_write32(c, vtable + 28u, FN_STOP);
    kr_write32(c, vtable + 32u, FN_GET_STAT);

    c->r[0] = aligned;
}

/* 0x8C0274C6: mwPlyStartFname(handle, fname) */
void mrt_movies_start_fname(kr_ctx *c) {
    uint32_t fname_addr = c->r[5];
    close_movie(c);
    if (!fname_addr) { mov.stat = MWD_STAT_ERROR; c->r[0] = 0u; return; }

    uint32_t fd = kr_lib_call(c, GD_FS_OPEN, fname_addr, 0u, 0u, 0u);
    if (!fd) { mov.stat = MWD_STAT_ERROR; c->r[0] = 0u; return; }
    int ok = kr_files_place(c, fd, &mov.file);
    kr_lib_call(c, GD_FS_CLOSE, fd, 0u, 0u, 0u);
    if (!ok) { mov.stat = MWD_STAT_ERROR; c->r[0] = 0u; return; }

    mov.film = kr_film_open(movie_read, &mov.file);
    if (!mov.film) { mov.stat = MWD_STAT_ERROR; c->r[0] = 0u; return; }
    mov.about = *kr_film_about(mov.film);

    /* Create a 512x512 twiddled RGB565 texture surface via Kamui2. */
    for (uint32_t i = 0; i < 64u; i += 4u) kr_write32(c, mov.surf_addr + i, 0u);
    uint32_t rc = kr_lib_call(c, KM_CREATE_TEX, mov.surf_addr, TEX_DIM, TEX_DIM, KM_TEX_TWIDDLED_RGB565);
    if (rc != 0u) {
        kr_film_close(mov.film);
        mov.film = NULL;
        mov.stat = MWD_STAT_ERROR;
        c->r[0] = 0u;
        return;
    }
    mov.has_tex = 1;

    /* Build a 32-byte opaque textured TA strip head pointing at the surface. */
    uint32_t p_surface = kr_read32(c, mov.surf_addr + 28u);
    mov.vram_addr = 0xA4000000u | (p_surface & 0x007FFFFFu);
    kr_write32(c, mov.head_addr + 0u, 0x8008000Au);     /* PCW: opaque poly, strip len 4, tex+gouraud */
    kr_write32(c, mov.head_addr + 4u, 0xE2800000u);     /* ISP: ALWAYS, no cull, tex+gouraud */
    kr_write32(c, mov.head_addr + 8u, FILM_TSP);     /* TSP: ONE/ZERO, bilinear, DECAL, 512x512 */
    mov.texture_word = (1u << 27) | ((p_surface >> 3) & 0x1FFFFFu);
    kr_write32(c, mov.head_addr + 12u, mov.texture_word);
    for (uint32_t i = 16u; i < 32u; i += 4u) kr_write32(c, mov.head_addr + i, 0u);

    float u1 = (float)(mov.about.width ? mov.about.width : 320u) / (float)TEX_DIM;
    float v1 = (float)(mov.about.height ? mov.about.height : 480u) / (float)TEX_DIM;
    write_vtx(c, mov.vtx_addr + 0u,  0xE0000000u, 0.0f,   0.0f,   0.0f, 0.0f);
    write_vtx(c, mov.vtx_addr + 32u, 0xE0000000u, 0.0f,   480.0f, 0.0f, v1);
    write_vtx(c, mov.vtx_addr + 64u, 0xE0000000u, 640.0f, 0.0f,   u1,   0.0f);
    write_vtx(c, mov.vtx_addr + 96u, 0xF0000000u, 640.0f, 480.0f, u1,   v1);

    /* Prime the first picture and start audio mixing. */
    mov.start_cycles = kr_cycles;
    mov.frames_shown = 0;
    mov.pcm_pos = mov.pcm_len = 0;
    mov.resamp_phase = 0x10000u;
    mov.resamp_step = mov.about.rate ? (uint32_t)(((uint64_t)mov.about.rate << 16) / KR_MIXER_RATE) : 0u;
    mov.last_l = mov.last_r = 0;
    mov.stat = MWD_STAT_PLAYING;

    const struct kr_film_picture *first = kr_film_next(mov.film);
    if (first) {
        upload_picture(c, first);
        mov.frames_shown = 1;
    } else {
        mov.stat = MWD_STAT_PLAYEND;
    }
    if (mov.stat == MWD_STAT_PLAYING && mov.about.channels && mov.resamp_step) {
        kr_mixer_set_preclip(movie_preclip, NULL);
    }
    c->r[0] = 0u;
}

/* 0x8C0276B4: mwPlyStop(handle) */
void mrt_movies_stop(kr_ctx *c) {
    close_movie(c);
    c->r[0] = 0u;
}

/* 0x8C02736A: mwPlyDestroy(handle) */
void mrt_movies_destroy(kr_ctx *c) {
    close_movie(c);
    c->r[0] = 0u;
}

/* 0x8C0276E2: mwPlyGetStat(handle) -> MWD_STAT_* */
void mrt_movies_get_stat(kr_ctx *c) {
    c->r[0] = mov.stat;
}

/* 0x8C028354: mwPlyExecServer() */
void mrt_movies_exec_server(kr_ctx *c) {
    (void)c;
    if (mov.stat == MWD_STAT_PLAYING && kr_mixer_active()) {
        kr_mixer_render(kr_audio_tick());
    }
}

/* 0x8C0420E0: mwPlyDraw() — advances video to current virtual time and submits quad. */
void mrt_movies_draw(kr_ctx *c) {
    if (mov.stat != MWD_STAT_PLAYING || !mov.film) return;
    unsigned num = mov.about.pictures ? mov.about.pictures : 30u;
    unsigned den = mov.about.seconds ? mov.about.seconds : 1u;
    uint64_t elapsed = kr_cycles - mov.start_cycles;
    uint64_t want = (elapsed * num) / ((uint64_t)KR_CPU_HZ * den);

    const struct kr_film_picture *latest = NULL;
    while (mov.frames_shown <= want) {
        const struct kr_film_picture *pic = kr_film_next(mov.film);
        if (!pic) {
            mov.stat = MWD_STAT_PLAYEND;
            kr_mixer_set_preclip(NULL, NULL);
            break;
        }
        latest = pic;
        mov.frames_shown++;
    }
    if (latest) upload_picture(c, latest);
    if (!mov.has_frame) return;

    kr_lib_call(c, KM_START_STRIP, mov.vbuf_desc, mov.head_addr, 0u, 0u);
    for (uint32_t i = 0; i < 4u; i++) {
        kr_lib_call(c, KM_SET_VERTEX, mov.vbuf_desc, mov.vtx_addr + i * 32u, 3u, 32u);
    }
}

void mrt_movies_zero(kr_ctx *c) { c->r[0] = 0u; }
void mrt_movies_noop(kr_ctx *c) { (void)c; }
