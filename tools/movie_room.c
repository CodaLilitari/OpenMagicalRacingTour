/* OpenMagicalRacingTour Movie Room. The launcher supplies one verified extent
 * of the user's data track on standard input. Nothing is extracted to disk.
 * See docs/hd-packs.md. SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "kr/kr_film.h"
#include <SDL3/SDL.h>
#include <limits.h>
#include <math.h>
#include <string.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

enum { W = 320, H = 240, SCALE = 4, OW = W * SCALE, OH = H * SCALE, RATE = 44100 };
struct source { long start, length; };
static size_t movie_read(void *ptr, uint64_t offset, void *to, size_t n) {
    const struct source *s = ptr;
    if (offset >= (uint64_t)s->length) return 0;
    size_t left = s->length - (long)offset;
    if (fseek(stdin, s->start + (long)offset, SEEK_SET)) return 0;
    return fread(to, 1, n < left ? n : left, stdin);
}

/* Output pixel centres land on eighths of an input pixel for a 4x scale.
 * Compute the separable cubic weights in units of 1/1024. Keep the horizontal
 * results unrounded. Limit the final luma to the inner 2x2 source footprint,
 * like the movie shader. The two half-size chroma planes use bilinear taps. */
struct tap { int at[4], w[4], fraction; };
static struct tap xt[OW], yt[OH], cx[OW/2], cy[OH/2];
static int32_t rows[H][OW];
static uint8_t luma[OH][OW], blue[OH/2][OW/2], red[OH/2][OW/2];

static void taps(struct tap *out, int count) {
    for (int i = 0; i < count * SCALE; i++) {
        struct tap *t = out + i;
        int base = (2*i + 5) / 8 - 1;
        int f = 2*i - 3 - 8*base, s = f*f;
        t->fraction = f;
        for (int j = 0; j < 4; j++) {
            int k = base + j - 1;
            t->at[j] = k < 0 ? 0 : k >= count ? count-1 : k;
        }
        t->w[0] = -64*f + 16*s - s*f;
        t->w[1] = 1024 - 40*s + 3*s*f;
        t->w[2] = 64*f + 32*s - 3*s*f;
        t->w[3] = -8*s + s*f;
    }
}

static int min2(int a, int b) { return a < b ? a : b; }
static int max2(int a, int b) { return a > b ? a : b; }
static void resize_luma(const uint8_t *in, unsigned stride) {
    for (int y = 0; y < H; y++) {
        const uint8_t *q = in + y*stride;
        for (int x = 0; x < OW; x++) {
            const struct tap *t = xt + x;
            rows[y][x] = q[t->at[0]] * t->w[0] + q[t->at[1]] * t->w[1]
                       + q[t->at[2]] * t->w[2] + q[t->at[3]] * t->w[3];
        }
    }
    for (int y = 0; y < OH; y++) {
        const struct tap *t = yt + y;
        const uint8_t *a = in + t->at[1]*stride, *b = in + t->at[2]*stride;
        for (int x = 0; x < OW; x++) {
            int i = xt[x].at[1], j = xt[x].at[2];
            int lo = min2(min2(a[i], a[j]), min2(b[i], b[j]));
            int hi = max2(max2(a[i], a[j]), max2(b[i], b[j]));
            int v = rows[t->at[0]][x] * t->w[0] + rows[t->at[1]][x] * t->w[1]
                  + rows[t->at[2]][x] * t->w[2] + rows[t->at[3]][x] * t->w[3];
            luma[y][x] = (uint8_t)min2(hi, max2(lo, (v + 524288) / 1048576));
        }
    }
}

static void resize_chroma(uint8_t dest[][OW/2], const uint8_t *in, unsigned stride) {
    for (int y = 0; y < OH/2; y++) {
        const uint8_t *a = in + cy[y].at[1]*stride, *b = in + cy[y].at[2]*stride;
        int fy = cy[y].fraction;
        for (int x = 0; x < OW/2; x++) {
            int i = cx[x].at[1], j = cx[x].at[2], fx = cx[x].fraction;
            int u = (8-fx)*a[i] + fx*a[j], v = (8-fx)*b[i] + fx*b[j];
            dest[y][x] = (uint8_t)(((8-fy)*u + fy*v + 32) / 64);
        }
    }
}

static bool upload(SDL_Texture *t, const struct kr_film_picture *pic, bool hd) {
    if (pic->width != W || pic->height != H) return false;
    if (!hd)
        return SDL_UpdateYUVTexture(t, NULL, pic->y, pic->stride,
                                    pic->cb, pic->chroma_stride, pic->cr, pic->chroma_stride);
    resize_luma(pic->y, pic->stride);
    resize_chroma(blue, pic->cb, pic->chroma_stride);
    resize_chroma(red, pic->cr, pic->chroma_stride);
    return SDL_UpdateYUVTexture(t, NULL, luma[0], OW, blue[0], OW/2, red[0], OW/2);
}

/* The same 48-tap Blackman-windowed sinc as the player's HD stereo bus.
 * A film can provide the 24 future samples directly, so no leading silence
 * or delayed tail is needed. One phase counter spans all decoder blocks. */
enum { PHASES = 160, ADVANCE = 147, TAPS = 48, RING = 64, BLOCK = 1024,
       OUTPUT = ((BLOCK + TAPS/2) * PHASES + ADVANCE-1) / ADVANCE };

struct audio {
    bool hd;
    unsigned total, input, sent;
    int16_t tail[RING][2];
    float weights[PHASES][TAPS];
};

static void setup_filter(struct audio *a) {
    const double pi = 3.14159265358979323846;
    for (int phase = 0; phase < PHASES; phase++) {
        double sum = 0;
        for (int i = 0; i < TAPS; i++) {
            double x = pi * (i - (TAPS/2 - 1) - (double)phase/PHASES);
            double u = x * (2.0/TAPS);
            double w = .42 + .5*cos(u) + .08*cos(u + u);
            double v = w * (x == 0 ? 1 : sin(x)/x);
            a->weights[phase][i] = (float)v;
            sum += v;
        }
        for (int i = 0; i < TAPS; i++) a->weights[phase][i] /= (float)sum;
    }
}

static unsigned convert(struct audio *a, const int16_t *left, const int16_t *right,
                        unsigned count, float *out) {
    unsigned n = 0;
    for (unsigned i = 0; i < count; i++) {
        unsigned slot = a->input++ % RING;
        a->tail[slot][0] = left[i];
        a->tail[slot][1] = right[i];
        for (;;) {
            uint64_t pos = (uint64_t)a->sent * ADVANCE;
            unsigned centre = (unsigned)(pos / PHASES);
            if (centre >= a->input ||
                (centre + TAPS/2 >= a->input && a->input < a->total)) break;
            const float *w = a->weights[pos % PHASES];
            double l = 0, r = 0;
            for (int k = 0; k < TAPS; k++) {
                int j = (int)centre + k - (TAPS/2 - 1);
                unsigned at = (j < 0 ? 0 : (unsigned)j >= a->input ? a->input-1 : (unsigned)j) % RING;
                l += a->tail[at][0] * w[k];
                r += a->tail[at][1] * w[k];
            }
            out[2*n] = (float)(l/32768.0);
            out[2*n+1] = (float)(r/32768.0);
            a->sent++;
            n++;
        }
    }
    return n;
}

static bool queue_sound(kr_film *film, SDL_AudioStream *stream, struct audio *a, unsigned goal) {
    int16_t left[BLOCK], right[BLOCK], pair[2*BLOCK];
    float stereo[2*OUTPUT];
    while (a->input < goal) {
        unsigned count = min2(BLOCK, (int)(goal - a->input));
        if (kr_film_sound(film, left, right, count) != count) return false;
        if (a->hd) {
            unsigned n = convert(a, left, right, count, stereo);
            if (n && stream && !SDL_PutAudioStreamData(stream, stereo, (int)(n*2*sizeof(float)))) return false;
        } else {
            for (unsigned i = 0; i < count; i++) {
                pair[2*i] = left[i];
                pair[2*i+1] = right[i];
            }
            if (stream && !SDL_PutAudioStreamData(stream, pair, (int)(4*count))) return false;
            a->sent += count;
            a->input += count;
        }
    }
    return true;
}

static int play(kr_film *film, const char *title, bool high_rate) {
    const struct kr_film_about *a = kr_film_about(film);
    if (a->width != W || a->height != H || !a->samples || a->rate != RATE ||
        a->channels != 2 || !a->pictures || !a->seconds) return 1;
    taps(xt, W); taps(yt, H); taps(cx, W/2); taps(cy, H/2);
    SDL_Window *window = NULL;
    SDL_Renderer *renderer = NULL;
    SDL_Texture *normal = NULL, *large = NULL;
    SDL_AudioStream *stream = NULL;
    int result = 1;
    if (!SDL_CreateWindowAndRenderer(title, 960, 720, SDL_WINDOW_RESIZABLE, &window, &renderer)) goto end;
    if (!SDL_SetRenderLogicalPresentation(renderer, OW, OH, SDL_LOGICAL_PRESENTATION_LETTERBOX)) goto end;
    normal = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_IYUV, SDL_TEXTUREACCESS_STREAMING, W, H);
    large = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_IYUV, SDL_TEXTUREACCESS_STREAMING, OW, OH);
    if (!normal || !large) goto end;
    SDL_SetTextureScaleMode(normal, SDL_SCALEMODE_LINEAR);
    SDL_SetTextureScaleMode(large, SDL_SCALEMODE_LINEAR);
    SDL_SetRenderVSync(renderer, 1);
    struct audio audio = {.hd = high_rate, .total = a->samples};
    if (high_rate) setup_filter(&audio);
    SDL_AudioSpec spec = {high_rate ? SDL_AUDIO_F32 : SDL_AUDIO_S16, 2, high_rate ? 48000 : RATE};
    if (SDL_InitSubSystem(SDL_INIT_AUDIO))
        stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
    unsigned pictures = 1;
    const struct kr_film_picture *pic = kr_film_next(film);
    if (!pic || !queue_sound(film, stream, &audio, min2(a->samples, RATE/5))) goto end;
    bool hd = true, paused = false, muted = false, dirty = true, playing = false;
    uint64_t start = 0, paused_at = 0, progress = 0;
    unsigned consumed = 0;
    if (stream) SDL_SetAudioStreamGain(stream, 0.7f);
    for (;;) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_EVENT_QUIT || ev.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED ||
                (ev.type == SDL_EVENT_KEY_DOWN && ev.key.key == SDLK_ESCAPE)) {
                result = 0;
                goto end;
            }
            if (ev.type == SDL_EVENT_WINDOW_EXPOSED || ev.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED)
                dirty = true;
            if (ev.type != SDL_EVENT_KEY_DOWN || ev.key.repeat) continue;
            switch (ev.key.key) {
                case SDLK_SPACE:
                    paused = !paused;
                    if (paused) {
                        paused_at = SDL_GetTicksNS();
                        if (stream) SDL_PauseAudioStreamDevice(stream);
                    } else if (playing) {
                        uint64_t resumed = SDL_GetTicksNS();
                        start += resumed - paused_at;
                        progress = resumed;
                        if (stream) SDL_ResumeAudioStreamDevice(stream);
                    }
                    break;
                case SDLK_TAB: hd = !hd; break;
                case SDLK_M:
                    muted = !muted;
                    if (stream) SDL_SetAudioStreamGain(stream, muted ? 0.0f : 0.7f);
                    break;
                case SDLK_F11:
                    SDL_SetWindowFullscreen(window, !(SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN));
                    break;
                default: continue;
            }
            dirty = true;
        }
        uint64_t now = SDL_GetTicksNS();
        uint64_t tick = playing ? (paused ? paused_at : now) - start : 0;
        unsigned sample = (unsigned)(tick * RATE / SDL_NS_PER_SECOND);
        if (!paused && playing) {
            /* Keep up with the source clock. When a disk read stalls, never
             * outrun sound that the device has not consumed yet. */
            if (stream) {
                int pending = SDL_GetAudioStreamQueued(stream);
                if (pending < 0) goto end;
                unsigned waiting = (unsigned)pending / (high_rate ? 2*sizeof(float) : 4);
                if (waiting > audio.sent) goto end;
                unsigned played = audio.sent - waiting;
                /* Image timing and read-ahead remain in the original 44.1 kHz clock. */
                if (high_rate) played = (unsigned)((uint64_t)played * ADVANCE / PHASES);
                if (played != consumed || !pending) {
                    consumed = played;
                    progress = now;
                } else if (now - progress > 3 * SDL_NS_PER_SECOND) {
                    /* A lost device can stop draining even the final buffer.
                     * Continue silently on the same clock instead of hanging. */
                    SDL_DestroyAudioStream(stream);
                    stream = NULL;
                    dirty = true;
                }
            }
            if (stream && audio.input < a->samples) {
                unsigned bound = consumed + RATE/40;
                if (sample > bound) {
                    sample = bound;
                    start = now - (uint64_t)sample * SDL_NS_PER_SECOND / RATE;
                }
            }
            unsigned goal = min2(a->samples, sample + RATE/5);
            if (goal > audio.input) {
                if (!queue_sound(film, stream, &audio, goal)) goto end;
                if (audio.input == a->samples && stream) SDL_FlushAudioStream(stream);
            }
            unsigned want = 1 + (unsigned)((uint64_t)sample * a->pictures / (RATE * a->seconds));
            while (pic && pictures < want) {
                pic = kr_film_next(film);
                if (pic) { pictures++; dirty = true; }
            }
            if (!pic && sample >= a->samples && (!stream || SDL_GetAudioStreamQueued(stream) == 0)) {
                if (stream) SDL_Delay(45);
                printf("Movie Room played %u pictures and %u stereo frames.\n", pictures, audio.input);
                printf("Output %u stereo frames at %d Hz.\n", audio.sent, spec.freq);
                result = 0;
                goto end;
            }
        }
        if (dirty && pic) {
            char caption[256];
            SDL_snprintf(caption, sizeof caption, "%s  |  %s%s%s%s  |  Space pause   Tab picture   M mute   F11 full screen   Esc close",
                         title, hd ? "HD" : "Native", high_rate ? "   48 kHz" : "   44.1 kHz", paused ? "   Paused" : "",
                         !stream ? "   No audio device" : muted ? "   Muted" : "");
            SDL_SetWindowTitle(window, caption);
            SDL_Texture *t = hd ? large : normal;
            if (!upload(t, pic, hd) || !SDL_RenderClear(renderer) ||
                !SDL_RenderTexture(renderer, t, NULL, NULL) || !SDL_RenderPresent(renderer)) goto end;
            dirty = false;
            if (!playing && !paused) {
                start = progress = SDL_GetTicksNS();
                if (stream && !SDL_ResumeAudioStreamDevice(stream)) goto end;
                playing = true;
            }
        }
        SDL_Delay(paused ? 15 : 3);
    }
end:
    if (result) fprintf(stderr, "Movie Room could not finish playback. %s\n", SDL_GetError());
    if (stream) SDL_DestroyAudioStream(stream);
    if (normal) SDL_DestroyTexture(normal);
    if (large) SDL_DestroyTexture(large);
    if (renderer) SDL_DestroyRenderer(renderer);
    if (window) SDL_DestroyWindow(window);
    return result;
}

int main(int argc, char **argv) {
    if (argc != 4 && (argc != 5 || strcmp(argv[4], "--hd-sound"))) return 2;
    struct source s = {strtol(argv[1], NULL, 10), strtol(argv[2], NULL, 10)};
    if (s.start < 0 || s.length <= 0 || s.length > 60000000L || s.start > 538431488L - s.length) return 2;
#ifdef _WIN32
    if (_setmode(_fileno(stdin), _O_BINARY) == -1) return 2;
#endif
    kr_film *film = kr_film_open(movie_read, &s);
    if (!film) return 1;
    int result = SDL_Init(SDL_INIT_VIDEO) ? play(film, argv[3], argc == 5) : 1;
    kr_film_close(film);
    SDL_Quit();
    return result;
}
