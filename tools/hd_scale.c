/* 2x reconstruction for private texture packs. The Python driver supplies one
 * or more little-endian (width, height, RGBA8) records. Output is raw RGBA8.
 * No filenames, game data or external libraries.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif

typedef struct { uint8_t c[4]; } Pixel;

static int bounded(int v, int low, int high) {
    return v < low ? low : v > high ? high : v;
}

static int difference(Pixel a, Pixel b) {
    return (abs(a.c[0] - b.c[0]) + 2 * abs(a.c[1] - b.c[1]) + abs(a.c[2] - b.c[2]) + 2) / 4;
}

/* For each quadrant of a source sample, the new centre lies one quarter of
 * a sample away on both axes. Rotate the neighbourhood so it always looks
 * down and right. Per-axis Catmull-Rom weights at t=1/4, scaled by 128. */
static Pixel quadrant(const Pixel *p[4], const int x[4], int binary) {
    Pixel a = p[1][x[1]], b = p[1][x[2]], c = p[2][x[1]], d = p[2][x[2]];
    Pixel out;
    int alpha = 9 * a.c[3] + 3 * (b.c[3] + c.c[3]) + d.c[3];
    /* Preserve the area of hard cutouts exactly. Interpolate translucent
     * colours by coverage, including colour bleed into transparent texels. */
    out.c[3] = (uint8_t)(binary ? a.c[3] : (alpha + 8) / 16);
    if (alpha < 16 * 255) {
        for (int k = 0; k < 3; k++) {
            int value = 9 * a.c[k] * a.c[3] + 3 * (b.c[k] * b.c[3] + c.c[k] * c.c[3]) + d.c[k] * d.c[3];
            out.c[k] = (uint8_t)(alpha ? (value + alpha / 2) / alpha : a.c[k]);
        }
        return out;
    }
    int along = difference(a, d), across = difference(b, c);
    int edge = bounded(abs(along - across) - 10, 0, 96);
    for (int k = 0; k < 3; k++) {
        int rows[4];
        for (int j = 0; j < 4; j++) {
            const Pixel *s = p[j];
            int left = s[x[0]].c[3] == 255 ? s[x[0]].c[k] : s[x[1]].c[k];
            int right = s[x[3]].c[3] == 255 ? s[x[3]].c[k] : s[x[2]].c[k];
            rows[j] = 111 * s[x[1]].c[k] + 29 * s[x[2]].c[k] - 9 * left - 3 * right;
            if (j == 3 && (s[x[1]].c[3] < 255 || s[x[2]].c[3] < 255)) rows[3] = rows[2];
        }
        if (p[0][x[1]].c[3] < 255 || p[0][x[2]].c[3] < 255) rows[0] = rows[1];
        int value = (111 * rows[1] + 29 * rows[2] - 9 * rows[0] - 3 * rows[3] + 8192) / 16384;
        /* Favour interpolation along the more continuous diagonal. Limit the
         * reconstruction to the four central samples to avoid ringing. */
        int diagonal = along < across ? 3 * a.c[k] + d.c[k] : 2 * a.c[k] + b.c[k] + c.c[k];
        int lo = a.c[k], hi = a.c[k];
        if (b.c[k] < lo) lo = b.c[k];
        if (c.c[k] < lo) lo = c.c[k];
        if (d.c[k] < lo) lo = d.c[k];
        if (b.c[k] > hi) hi = b.c[k];
        if (c.c[k] > hi) hi = c.c[k];
        if (d.c[k] > hi) hi = d.c[k];
        value = (value * (128 - edge) + (edge * diagonal + 2) / 4 + 64) / 128;
        out.c[k] = (uint8_t)bounded(value, lo, hi);
    }
    return out;
}

static int scale(const Pixel *image, int w, int h) {
    int binary = 1;
    for (int i = 0; i < w * h; i++) {
        if (image[i].c[3] != 0 && image[i].c[3] != 255) { binary = 0; break; }
    }
    Pixel output[2048];
    for (int y = 0; y < 2 * h; y++) {
        const Pixel *p[4];
        for (int j = 0; j < 4; j++)
            p[j] = image + w * bounded(y / 2 + (j - 1) * (y & 1 ? 1 : -1), 0, h - 1);
        for (int x = 0; x < 2 * w; x++) {
            int cols[4];
            for (int i = 0; i < 4; i++)
                cols[i] = bounded(x / 2 + (i - 1) * (x & 1 ? 1 : -1), 0, w - 1);
            output[x] = quadrant(p, cols, binary);
        }
        if (fwrite(output, sizeof(Pixel), 2u * (unsigned)w, stdout) != 2u * (unsigned)w) return 0;
    }
    return 1;
}

int main(void) {
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    uint8_t hdr[4];
    for (;;) {
        size_t n = fread(hdr, 1, sizeof hdr, stdin);
        if (!n && feof(stdin)) return fflush(stdout) == 0 ? 0 : 1;
        if (n != sizeof hdr) return 1;
        int w = hdr[0] | hdr[1] << 8, h = hdr[2] | hdr[3] << 8;
        if (!w || !h || w > 1024 || h > 1024) return 1;
        size_t pixels = (size_t)w * (unsigned)h;
        Pixel *image = malloc(pixels * sizeof(Pixel));
        if (!image) return 1;
        int ok = fread(image, sizeof(Pixel), pixels, stdin) == pixels && scale(image, w, h);
        free(image);
        if (!ok) return 1;
    }
}
