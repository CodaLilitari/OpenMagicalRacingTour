/* Private shared helpers for Band 2 (0x8C068000..0x8C080000) C port files.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef MRT_B2_COMMON_H
#define MRT_B2_COMMON_H

#include "mrt_port.h"

/* Library routine addresses in 1ST_READ.BIN (Dreamcast US V1.001) */
#define B2_LIB_MEMCPY   0x8C0E47B0u
#define B2_LIB_MEMSET   0x8C0E4870u
#define B2_LIB_PRINTF   0x8C0E48D8u
#define B2_LIB_SPRINTF  0x8C0E49D0u
#define B2_LIB_STRCMP   0x8C0E4A88u
#define B2_LIB_STRCPY   0x8C0E4A9Cu
#define B2_LIB_STRLEN   0x8C0E4AB0u
#define B2_LIB_VSPRINTF 0x8C0E4B4Cu
#define B2_LIB_SDIVSI3  0x8C0E840Eu
#define B2_LIB_UDIVSI3  0x8C0E8448u

/* SH-4 GCC -m4 FPU-backed integer division helpers return quotient in fpul. */
static inline int32_t b2_sdiv(kr_ctx *c, int32_t num, int32_t den) {
    c->r[4] = (uint32_t)num;
    c->r[5] = (uint32_t)den;
    CALL(B2_LIB_SDIVSI3);
    return (int32_t)c->fpul;
}

static inline uint32_t b2_udiv(kr_ctx *c, uint32_t num, uint32_t den) {
    c->r[4] = num;
    c->r[5] = den;
    CALL(B2_LIB_UDIVSI3);
    return c->fpul;
}

static inline uint32_t b2_memset(kr_ctx *c, uint32_t dst, int32_t val, uint32_t len) {
    c->r[4] = dst;
    c->r[5] = (uint32_t)val;
    c->r[6] = len;
    CALL(B2_LIB_MEMSET);
    return c->r[0];
}

static inline int32_t b2_strcmp(kr_ctx *c, uint32_t a, uint32_t b) {
    c->r[4] = a;
    c->r[5] = b;
    CALL(B2_LIB_STRCMP);
    return (int32_t)c->r[0];
}

#endif /* MRT_B2_COMMON_H */
