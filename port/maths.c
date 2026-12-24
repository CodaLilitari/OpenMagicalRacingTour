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

/* 0x8C08E9A0: fast octant fixed-point atan2(y=r4, x=r5) -> angle in 0..4095 */
PORT(8c08e9a0) {
    ENTER(0x8c08e9a0u);
    int32_t y = (int32_t)c->r[4];
    int32_t x = (int32_t)c->r[5];
    if (x == 0) x = 1;
    if (y == 0) {
        c->r[0] = (x > 0) ? 0u : 2048u;
        return;
    }
    int32_t ax = abs32(x), ay = abs32(y);
    int32_t ang;
    if (x > 0) {
        if (y > 0) {
            if (ax >= ay) ang = mrt_sdiv(c, ay << 9, ax);
            else          ang = 1024 - mrt_sdiv(c, ax << 9, ay);
        } else {
            if (ax > ay)  ang = 4096 - mrt_sdiv(c, ay << 9, ax);
            else          ang = 3072 + mrt_sdiv(c, ax << 9, ay);
        }
    } else {
        if (y > 0) {
            if (ax >= ay) ang = 2048 - mrt_sdiv(c, ay << 9, ax);
            else          ang = 1024 + mrt_sdiv(c, ax << 9, ay);
        } else {
            if (ax > ay)  ang = 2048 + mrt_sdiv(c, ay << 9, ax);
            else          ang = 3072 - mrt_sdiv(c, ax << 9, ay);
        }
    }
    c->r[0] = (uint32_t)(int32_t)(int16_t)ang;
}

/* 0x8C08EB40: exact atan2(y=r4, x=r5) via libm atan2f (0x8C0E4528) -> fixed angle (4096 = 2*pi) */
PORT(8c08eb40) {
    ENTER(0x8c08eb40u);
    int32_t y = (int32_t)c->r[4];
    int32_t x = (int32_t)c->r[5];
    if (x == 0) {
        c->r[0] = (uint32_t)(y >= 0 ? 1024 : -1024);
        return;
    }
    if (y == 0) {
        c->r[0] = (x > 0) ? 0u : 2048u;
        return;
    }
    kr_setf(c, 4, (float)y);
    kr_setf(c, 5, (float)x);
    CALL(0x8c0e4528u);
    float rad = kr_f(c, 0);
    float two_pi = *VIEW(float, 0x8C08EBB4u);
    float scale = *VIEW(float, 0x8C08EBB8u);
    int16_t res = (int16_t)kr_ftrc_f(scale * (rad / two_pi));
    c->r[0] = (uint32_t)(int32_t)res;
}

/* 0x8C08EBC0: fixed-point acos(r4 in [-4096, 4096]) by binary search against rcos table */
PORT(8c08ebc0) {
    ENTER(0x8c08ebc0u);
    int16_t v = (int16_t)c->r[4];
    int16_t target = (v >= 0) ? v : (int16_t)-v;
    int32_t cur = 512;
    if (target != 0) {
        int32_t step = 256;
        int first = 1;
        for (;;) {
            if (!first) SPEND(203);
            first = 0;
            int16_t cv = (int16_t)mrt_rcos(c, cur);
            int32_t next = (cv < target) ? (cur - step) : (cur + step);
            cur = (int16_t)next;
            step >>= 1;
            if (cv == target || step == 0) break;
        }
    }
    if (v < 0) cur = (int16_t)(2048 - cur);
    c->r[0] = (uint32_t)cur;
}

/* 0x8C08EDE0: fixed-point sqrt(r4) returning 26.6 fixed-point result */
PORT(8c08ede0) {
    ENTER(0x8c08ede0u);
    uint32_t rem = c->r[4];
    if (rem == 0u) {
        c->r[0] = 0u;
        return;
    }
    int32_t bit = 31;
    uint32_t mask = 0x80000000u;
    while ((rem & mask) == 0u) {
        if (bit < 31) SPEND(4);
        bit--;
        mask >>= 1;
    }
    int32_t half = bit >> 1;
    uint32_t base = 1u << (half + half);
    rem -= base;
    uint32_t root = 1u << (half + 6);
    uint32_t root_bit = root;
    uint32_t trial_step = base;
    int32_t iters = half - 1;
    if (iters != -1) {
        int first = 1;
        do {
            if (!first) SPEND(20);
            first = 0;
            uint32_t q = trial_step >> 2;
            uint32_t sub = base + q;
            root_bit >>= 1;
            trial_step = q;
            if ((int32_t)(rem - sub) >= 0) {
                rem -= sub;
                base = (base >> 1) + trial_step;
                root |= root_bit;
            } else {
                base >>= 1;
            }
            iters--;
        } while (iters != -1);
    }
    base <<= 12;
    rem <<= 12;
    root_bit >>= 1;
    trial_step = 0x1000u;
    if (root_bit != 0u) {
        int first = 1;
        do {
            if (!first) SPEND(21);
            first = 0;
            uint32_t q = trial_step >> 2;
            uint32_t sub = base + q;
            trial_step = q;
            if ((int32_t)(rem - sub) >= 0) {
                rem -= sub;
                base = (base >> 1) + q;
                root |= root_bit;
            } else {
                base >>= 1;
            }
            root_bit >>= 1;
        } while (root_bit != 0u);
    }
    c->r[0] = root;
}

/* 0x8C08EEA0: fixed-point sqrt(r4) with configurable fractional shift r5 */
PORT(8c08eea0) {
    ENTER(0x8c08eea0u);
    uint32_t rem = c->r[4];
    int32_t shift = (int32_t)c->r[5];
    if (rem == 0u) {
        c->r[0] = 0u;
        return;
    }
    int32_t bit = 31;
    uint32_t mask = 0x80000000u;
    while ((rem & mask) == 0u) {
        if (bit < 31) SPEND(4);
        bit--;
        mask >>= 1;
    }
    int32_t half = bit >> 1;
    int32_t frac_bits = (shift + (shift < 0 ? 1 : 0)) >> 1;
    uint32_t base = 1u << (half + half);
    rem -= base;
    uint32_t root = mrt_shld(1u, frac_bits + half);
    uint32_t root_bit = root;
    uint32_t trial_step = base;
    int32_t iters = half - 1;
    if (iters != -1) {
        int first = 1;
        do {
            if (!first) SPEND(21);
            first = 0;
            uint32_t q = trial_step >> 2;
            uint32_t sub = base + q;
            trial_step = q;
            root_bit >>= 1;
            if ((int32_t)(rem - sub) >= 0) {
                rem -= sub;
                base = (base >> 1) + trial_step;
                root |= root_bit;
            } else {
                base >>= 1;
            }
            iters--;
        } while (iters != -1);
    }
    base = mrt_shld(base, shift);
    rem = mrt_shld(rem, shift);
    trial_step = mrt_shld(1u, shift);
    root_bit >>= 1;
    if (root_bit != 0u) {
        int first = 1;
        do {
            if (!first) SPEND(21);
            first = 0;
            uint32_t q = trial_step >> 2;
            uint32_t sub = base + q;
            trial_step = q;
            if ((int32_t)(rem - sub) >= 0) {
                rem -= sub;
                base = (base >> 1) + q;
                root |= root_bit;
            } else {
                base >>= 1;
            }
            root_bit >>= 1;
        } while (root_bit != 0u);
    }
    c->r[0] = root;
}

/* 0x8C08EF80: angle between two 4.12 unit int16 vectors r4 and r5 */
PORT(8c08ef80) {
    ENTER(0x8c08ef80u);
    uint32_t a = c->r[4], b = c->r[5];
    int16_t ax = *VIEW(int16_t, a + 0u), ay = *VIEW(int16_t, a + 2u), az = *VIEW(int16_t, a + 4u);
    int16_t bx = *VIEW(int16_t, b + 0u), by = *VIEW(int16_t, b + 2u), bz = *VIEW(int16_t, b + 4u);
    if (ax == bx && ay == by && az == bz) {
        c->r[0] = 0u;
        return;
    }
    int32_t dot = ((int32_t)ax * bx + (int32_t)ay * by + (int32_t)az * bz + 2048) >> 12;
    if (dot > 0x1000) dot = 0x1000;
    if (dot < -0x1000) dot = -0x1000;
    c->r[4] = (uint32_t)(0x1000 - ((dot * dot) >> 12));
    CALL(0x8c08ede0u);
    c->r[4] = c->r[0];
    c->r[5] = (uint32_t)dot;
    CALL(0x8c08eb40u);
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

/* 0x8C08FD40: rotate 2D/3D int16 vector (x, y) around Z by fixed angle r5 */
PORT(8c08fd40) {
    ENTER(0x8c08fd40u);
    uint32_t v = c->r[4];
    int32_t ang = (int32_t)c->r[5];
    int16_t x = *VIEW(int16_t, v + 0u);
    int16_t y = *VIEW(int16_t, v + 2u);
    int16_t s = (int16_t)mrt_rsin(c, ang);
    int16_t co = (int16_t)mrt_rcos(c, ang);
    *EDIT(int16_t, v + 0u) = (int16_t)(((int32_t)co * x - (int32_t)s * y) >> 12);
    *EDIT(int16_t, v + 2u) = (int16_t)(((int32_t)s * x + (int32_t)co * y) >> 12);
}

/* 0x8C0901C0: exact 3D integer length of int16 vector */
PORT(8c0901c0) {
    ENTER(0x8c0901c0u);
    uint32_t v = c->r[4];
    int32_t x = *VIEW(int16_t, v + 0u);
    int32_t y = *VIEW(int16_t, v + 2u);
    int32_t z = *VIEW(int16_t, v + 4u);
    c->r[4] = (uint32_t)((x * x + y * y + z * z) << 4);
    c->r[5] = 4u;
    CALL(0x8c08eea0u);
    c->r[0] = (uint32_t)(((int32_t)c->r[0] + 8) >> 4);
}

/* 0x8C090220: exact 3D integer length of int32 vector */
PORT(8c090220) {
    ENTER(0x8c090220u);
    uint32_t v = c->r[4];
    int32_t x = *VIEW(int32_t, v + 0u);
    int32_t y = *VIEW(int32_t, v + 4u);
    int32_t z = *VIEW(int32_t, v + 8u);
    c->r[4] = (uint32_t)((x * x + y * y + z * z) << 4);
    c->r[5] = 4u;
    CALL(0x8c08eea0u);
    c->r[0] = (uint32_t)(((int32_t)c->r[0] + 8) >> 4);
}

/* 0x8C0905C0: normalize int16 vector in-place to 4.12 fixed point and return length */
PORT(8c0905c0) {
    ENTER(0x8c0905c0u);
    uint32_t v = c->r[4];
    c->r[4] = v;
    CALL(0x8c0901c0u);
    int32_t len = (int32_t)c->r[0];
    if (len != 0) {
        *EDIT(int16_t, v + 0u) = (int16_t)mrt_sdiv(c, (int32_t)*VIEW(int16_t, v + 0u) << 12, len);
        *EDIT(int16_t, v + 2u) = (int16_t)mrt_sdiv(c, (int32_t)*VIEW(int16_t, v + 2u) << 12, len);
        *EDIT(int16_t, v + 4u) = (int16_t)mrt_sdiv(c, (int32_t)*VIEW(int16_t, v + 4u) << 12, len);
    }
    c->r[0] = (uint32_t)len;
}

static int32_t fast_octant_div8(int16_t x, int16_t y, int16_t z) {
    int16_t a = (int16_t)abs32(x);
    int16_t b = (int16_t)abs32(y);
    int16_t c = (int16_t)abs32(z);
    int16_t lo = a, mid = b, hi = c;
    if (lo > mid) { int16_t t = lo; lo = mid; mid = t; }
    if (mid > hi) { int16_t t = mid; mid = hi; hi = t; }
    if (lo > mid) { int16_t t = lo; lo = mid; mid = t; }
    int32_t sum = (int32_t)hi * 30 + (int32_t)mid * 12 + (int32_t)lo * 9;
    return (sum < 0 ? (sum + 7) : sum) >> 3;
}

/* 0x8C0906A0: build orthonormal 3x3 matrix from Z/up normal vector r5 */
PORT(8c0906a0) {
    ENTER(0x8c0906a0u);
    uint32_t mat = c->r[4];
    uint32_t n = c->r[5];
    int16_t nx = *VIEW(int16_t, n + 0u);
    int16_t ny = *VIEW(int16_t, n + 2u);
    int16_t nz = *VIEW(int16_t, n + 4u);
    if (abs32(nx) <= 4 && abs32(ny) <= 4) {
        if (nz >= 0) {
            math3d_set_identity(c, EDIT(mrt_smatrix, mat));
        } else {
            mrt_smatrix *m = EDIT(mrt_smatrix, mat);
            m->m[0] = 0x1000; m->m[1] = 0;       m->m[2] = 0;
            m->m[3] = 0;      m->m[4] = -0x1000; m->m[5] = 0;
            m->m[6] = 0;      m->m[7] = 0;       m->m[8] = -0x1000;
        }
        return;
    }

    int16_t ux = (int16_t)-ny;
    int16_t uy = nx;
    int16_t uz = 0;
    int32_t ulen = fast_octant_div8(ux, uy, uz);
    if (ulen != 0) {
        ux = (int16_t)mrt_sdiv(c, (int32_t)ux << 14, ulen);
        uy = (int16_t)mrt_sdiv(c, (int32_t)uy << 14, ulen);
        uz = (int16_t)mrt_sdiv(c, (int32_t)uz << 14, ulen);
    }

    int16_t vx = (int16_t)(((int32_t)ny * uz - (int32_t)nz * uy) >> 12);
    int16_t vy = (int16_t)(-((int32_t)nx * uz - (int32_t)nz * ux) >> 12);
    int16_t vz = (int16_t)(((int32_t)nx * uy - (int32_t)ny * ux) >> 12);
    int32_t vlen = fast_octant_div8(vx, vy, vz);
    if (vlen != 0) {
        vx = (int16_t)mrt_sdiv(c, (int32_t)vx << 14, vlen);
        vy = (int16_t)mrt_sdiv(c, (int32_t)vy << 14, vlen);
        vz = (int16_t)mrt_sdiv(c, (int32_t)vz << 14, vlen);
    }

    mrt_smatrix *m = EDIT(mrt_smatrix, mat);
    m->m[0] = ux; m->m[1] = uy; m->m[2] = uz;
    m->m[3] = vx; m->m[4] = vy; m->m[5] = vz;
    m->m[6] = nx; m->m[7] = ny; m->m[8] = nz;

    FRAME(12);
    uint32_t euler = c->r[15];
    c->r[4] = mat;
    c->r[5] = euler;
    c->r[6] = 21u;
    CALL(0x8c07ca80u);
    c->r[4] = euler;
    c->r[5] = mat;
    CALL(0x8c062800u);
}
