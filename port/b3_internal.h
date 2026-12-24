/* OpenMagicalRacingTour's port: private helpers shared across Band 3 (0x8C080000-0x8C088000).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef MRT_B3_INTERNAL_H
#define MRT_B3_INTERNAL_H

#include "mrt_port.h"

/* SH-4 logical dynamic shift (SHLD Rm, Rn) */
static inline uint32_t b3_shld32(uint32_t val, int32_t shift) {
    if (shift >= 0) return val << (shift & 31);
    uint32_t r = (uint32_t)shift & 31u;
    return r ? (val >> (32u - r)) : 0u;
}

/* SH-4 arithmetic dynamic shift (SHAD Rm, Rn) */
static inline int32_t b3_shad32(int32_t val, int32_t shift) {
    if (shift >= 0) return (int32_t)((uint32_t)val << (shift & 31));
    uint32_t r = (uint32_t)shift & 31u;
    return r ? (val >> (32u - r)) : (val < 0 ? -1 : 0);
}

/* libgcc __sdivsi3 (0x8C0E840E): preserves exact SH-4 cycles and FPU-double quotient in fpul */
static inline int32_t b3_sdivsi3(kr_ctx *c, int32_t num, int32_t den) {
    c->r[4] = (uint32_t)num;
    c->r[5] = (uint32_t)den;
    CALL(0x8C0E840Eu);
    return (int32_t)c->fpul;
}

/* libgcc __movstrSI (0x8C0E83C8): preserves exact SH-4 cycles and 4-byte block copy */
static inline void b3_movstrsi(kr_ctx *c, uint32_t dst, uint32_t src, uint32_t blocks) {
    c->r[4] = dst;
    c->r[5] = src;
    c->r[6] = blocks;
    CALL(0x8C0E83C8u);
}

/* Signed division by 2 rounding toward zero: (v - -(v < 0)) >> 1 */
static inline int32_t b3_div2_trunc(int32_t v) {
    return (v + (v < 0 ? 1 : 0)) >> 1;
}

/* Shared Band-3 entry points declared for direct C calls across gameloop/graphics/instance_core */
void b3_graphics_setup_split_screen(kr_ctx *c, int32_t players);
void b3_graphics_use_view(kr_ctx *c, uint32_t view_idx);
void b3_graphics_clear(kr_ctx *c, uint32_t gt);
void b3_graphics_draw_otag(kr_ctx *c, uint32_t gt);
void b3_graphics_init_cameras(kr_ctx *c, int32_t shift);
void b3_graphics_process_cameras(kr_ctx *c, uint32_t gt);
void b3_graphics_draw_animated_model_2d(kr_ctx *c, int16_t x, int16_t y, uint32_t obj,
                                        uint32_t model_idx, uint32_t a0_addr, uint32_t a4_addr);

#endif /* MRT_B3_INTERNAL_H */
