/* OpenMagicalRacingTour's port: fixed-point 3D math and G2 animation bitstream helpers.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "mrt_port.h"

static int32_t abs32(int32_t v) {
    uint32_t mask = (uint32_t)(v >> 31);
    return (int32_t)(((uint32_t)v ^ mask) - mask);
}

static int32_t fast_length_3d(int32_t ax, int32_t ay, int32_t az) {
    int32_t lo = ax, mid = ay, hi = az;
    if (lo > mid) { int32_t t = lo; lo = mid; mid = t; }
    if (mid > hi) { int32_t t = mid; mid = hi; hi = t; }
    if (lo > mid) { int32_t t = lo; lo = mid; mid = t; }
    return (hi * 30 + mid * 12 + lo * 9) >> 5;
}

/* 0x8C06E3A0: G2Anim_BitStreamInit(buf, bit_offset, stream) */
static void g2anim_bitstream_init(kr_ctx *c, uint32_t buf, int32_t bit_offset, mrt_bitstream *s) {
    ENTER(0x8c06e3a0u);
    int32_t word_index = bit_offset >> 5;
    uint32_t bit_in_word = (uint32_t)(bit_offset & 31);
    uint32_t addr = buf + ((uint32_t)word_index << 2);
    s->ptr = addr;
    s->bits = *VIEW(uint32_t, addr) >> bit_in_word;
    s->left = 32 - (int32_t)bit_in_word;
}
PORT(8c06e3a0) {
    g2anim_bitstream_init(c, c->r[4], (int32_t)c->r[5], EDIT(mrt_bitstream, c->r[6]));
}

/* 0x8C06E3E0: G2Anim_BitStreamRead3(stream) -> next 3-bit value */
static uint32_t g2anim_bitstream_read3(kr_ctx *c, mrt_bitstream *s) {
    ENTER(0x8c06e3e0u);
    uint32_t ptr = s->ptr;
    if (!ptr) return 0u;
    int32_t old_left = s->left;
    uint32_t cur = s->bits;
    uint32_t val = cur & 7u;
    int32_t new_left = old_left - 3;
    s->left = new_left;
    s->bits = cur >> 3;
    if (new_left <= 0) {
        ptr += 4u;
        s->ptr = ptr;
        uint32_t next = *VIEW(uint32_t, ptr);
        s->bits = next;
        if (new_left < 0) {
            s->bits = next >> (uint32_t)(-new_left);
            val |= (next << (uint32_t)old_left) & 7u;
        }
        s->left = new_left + 32;
    }
    return val;
}
PORT(8c06e3e0) {
    c->r[0] = g2anim_bitstream_read3(c, EDIT(mrt_bitstream, c->r[4]));
}

/* 0x8C08F4E0: MATH3D_SetIdentityMatrix(mat) — 3x3 fixed-point 4.12 identity */
static void math3d_set_identity(kr_ctx *c, mrt_smatrix *mat) {
    ENTER(0x8c08f4e0u);
    mat->m[0] = 0x1000; mat->m[1] = 0;      mat->m[2] = 0;
    mat->m[3] = 0;      mat->m[4] = 0x1000; mat->m[5] = 0;
    mat->m[6] = 0;      mat->m[7] = 0;      mat->m[8] = 0x1000;
}
PORT(8c08f4e0) {
    math3d_set_identity(c, EDIT(mrt_smatrix, c->r[4]));
}

/* 0x8C090280: MATH3D_FastLengthSVector(v) -> octant 3D length approximation */
static int32_t math3d_fast_length_svector(kr_ctx *c, const mrt_svector *v) {
    ENTER(0x8c090280u);
    return fast_length_3d(abs32(v->x), abs32(v->y), abs32(v->z));
}
PORT(8c090280) {
    c->r[0] = (uint32_t)math3d_fast_length_svector(c, VIEW(mrt_svector, c->r[4]));
}

/* 0x8C090340: MATH3D_FastLengthVector(v) -> octant 3D length approximation */
static int32_t math3d_fast_length_vector(kr_ctx *c, const mrt_vector *v) {
    ENTER(0x8c090340u);
    return fast_length_3d(abs32(v->x), abs32(v->y), abs32(v->z));
}
PORT(8c090340) {
    c->r[0] = (uint32_t)math3d_fast_length_vector(c, VIEW(mrt_vector, c->r[4]));
}

/* 0x8C090460: MATH3D_FastLength2D(v) -> octant 2D length approximation */
static int32_t math3d_fast_length_2d(kr_ctx *c, const mrt_vector2 *v) {
    ENTER(0x8c090460u);
    int32_t a = abs32(v->x), b = abs32(v->y);
    int32_t hi = a > b ? a : b;
    int32_t lo = a > b ? b : a;
    return (hi * 30 + lo * 12) >> 5;
}
PORT(8c090460) {
    c->r[0] = (uint32_t)math3d_fast_length_2d(c, VIEW(mrt_vector2, c->r[4]));
}

/* 0x8C090620: MATH3D_CrossProduct(out, a, b) — 4.12 fixed-point cross product */
static void math3d_cross_product(kr_ctx *c, mrt_svector *out, const mrt_svector *a, const mrt_svector *b) {
    ENTER(0x8c090620u);
    int32_t ax = a->x, ay = a->y, az = a->z;
    int32_t bx = b->x, by = b->y, bz = b->z;
    out->x = (int16_t)((ay * bz - az * by) >> 12);
    out->y = (int16_t)(-((ax * bz - az * bx) >> 12));
    out->z = (int16_t)((ax * by - ay * bx) >> 12);
}
PORT(8c090620) {
    math3d_cross_product(c, EDIT(mrt_svector, c->r[4]),
                         VIEW(mrt_svector, c->r[5]), VIEW(mrt_svector, c->r[6]));
}
