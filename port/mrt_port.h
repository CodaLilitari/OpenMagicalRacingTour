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

#endif /* MRT_PORT_H */
