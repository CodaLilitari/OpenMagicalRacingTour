/* OpenMagicalRacingTour's port: the game's own code rewritten in C, one routine at a time.
 *
 * Magical Racing Tour (Dreamcast USA V1.001) was compiled from C/C++ for the SH-4 (0x8C05C6A0
 * to 0x8C0DAD20). Each routine here operates directly on guest memory through Katana's
 * kr_port.h macros so recompiled and ported routines interoperate seamlessly and are checked
 * call-by-call, frame-by-frame, and under rollback rewind against the original.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef MRT_PORT_H
#define MRT_PORT_H

#include "kr/kr_port.h"

/* Core global addresses in Dreamcast USA V1.001 RAM */
#define MRT_GAME_TRACKER_PTR    0x8C12380Cu     /* pointer to active GameTracker struct */
#define MRT_RAND_STATE_ADDR     0x8C13CF28u     /* LCG PRNG state */
#define MRT_GFX_PLAYERS_ADDR    0x8C13D094u     /* active split-screen viewport count (1..4) */
#define MRT_GFX_DRAW_MODE_ADDR  0x8C13D09Cu     /* current draw mode / view flag */
#define MRT_SCRIPT_TABLE_ADDR   0x8C13D28Cu     /* built-in object script table {name_ptr, fn}[] */
#define MRT_TIMER_SEQ_ADDR      0x8C13E564u     /* monotonic sequence counter */
#define MRT_TIMER_ACCUM_ADDR    0x8C13E580u     /* sub-frame fixed-point accumulator (24.8) */
#define MRT_TIMER_WHOLE_ADDR    0x8C13E584u     /* accumulator >> 8 */
#define MRT_MEMPACK_INDEX_ADDR  0x8C1CED58u     /* active MEMPACK pool index */
#define MRT_MEMPACK_POOLS_ADDR  0x8C1CED5Cu     /* struct { uint32_t cur; uint32_t left; }[] */
#define MRT_MEMPACK_LAST_ADDR   0x8C1CEE5Cu     /* last MEMPACK_Malloc aligned size */

typedef struct {
    int16_t m[9];
} mrt_smatrix;

typedef struct {
    int16_t x, y, z;
} mrt_svector;

typedef struct {
    int32_t x, y, z;
} mrt_vector;

typedef struct {
    int32_t x, y;
} mrt_vector2;

typedef struct {
    uint32_t ptr;
    uint32_t bits;
    int32_t left;
} mrt_bitstream;

/* SH-4 dynamic shifts (matching shad / shld semantics for any signed shift count) */
static inline int32_t mrt_shad(int32_t v, int32_t n) {
    if (n >= 0) return (int32_t)((uint32_t)v << (n & 31));
    if ((n & 31) == 0) return v < 0 ? -1 : 0;
    return v >> ((-n) & 31);
}

static inline uint32_t mrt_shld(uint32_t v, int32_t n) {
    if (n >= 0) return v << (n & 31);
    if ((n & 31) == 0) return 0u;
    return v >> ((-n) & 31);
}

/* GCC SH-4 __sdivsi3 (0x8C0E840E): takes r4/r5 and returns signed quotient in fpul */
static inline int32_t mrt_sdiv(kr_ctx *c, int32_t a, int32_t b) {
    c->r[4] = (uint32_t)a;
    c->r[5] = (uint32_t)b;
    CALL(0x8c0e840eu);
    return (int32_t)c->fpul;
}

/* GCC SH-4 __udivsi3 (0x8C0E8448): takes r4/r5 and returns unsigned quotient in fpul */
static inline uint32_t mrt_udiv(kr_ctx *c, uint32_t a, uint32_t b) {
    c->r[4] = a;
    c->r[5] = b;
    CALL(0x8c0e8448u);
    return c->fpul;
}

/* Fixed-point quarter-wave sine table at 0x8C1A8D50 (4096 units = 2*pi, 4096 = 1.0) */
#define MRT_SIN_TABLE_ADDR 0x8C1A8D50u

static inline int32_t mrt_rcos(kr_ctx *c, int32_t angle) {
    (void)c;
    uint32_t m = (uint32_t)(angle < 0 ? -angle : angle) & 4095u;
    if (m <= 1023u) return (int32_t)*VIEW(int16_t, MRT_SIN_TABLE_ADDR + ((1024u - m) << 1));
    if (m <= 2047u) return -(int32_t)*VIEW(int16_t, MRT_SIN_TABLE_ADDR + ((m - 1024u) << 1));
    if (m <= 3071u) return -(int32_t)*VIEW(int16_t, MRT_SIN_TABLE_ADDR + ((3072u - m) << 1));
    return (int32_t)*VIEW(int16_t, MRT_SIN_TABLE_ADDR + ((m - 3072u) << 1));
}

static inline int32_t mrt_rsin(kr_ctx *c, int32_t angle) {
    (void)c;
    int neg = angle < 0;
    uint32_t m = (uint32_t)(neg ? -angle : angle) & 4095u;
    int32_t v;
    if (m <= 1023u)      v = (int32_t)*VIEW(int16_t, MRT_SIN_TABLE_ADDR + (m << 1));
    else if (m <= 2047u) v = (int32_t)*VIEW(int16_t, MRT_SIN_TABLE_ADDR + ((2048u - m) << 1));
    else if (m <= 3071u) v = -(int32_t)*VIEW(int16_t, MRT_SIN_TABLE_ADDR + ((m - 2048u) << 1));
    else                 v = -(int32_t)*VIEW(int16_t, MRT_SIN_TABLE_ADDR + ((4096u - m) << 1));
    return neg ? -v : v;
}

#endif /* MRT_PORT_H */
