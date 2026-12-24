/* Private helpers for Lane E2 Band 5 (0x8C0A0000..0x8C0B0000: ai, racer, ckamui, glue).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef MRT_B5_COMMON_H
#define MRT_B5_COMMON_H

#include "mrt_port.h"

/* Common C-library / Shinobi / Kamui2 / engine routine addresses */
#define B5_MEMSET               0x8C0E4870u
#define B5_MEMCPY               0x8C0E4830u
#define B5_SDIVSI3              0x8C0E840Eu
#define B5_SY_MALLOC            0x8C0495EEu
#define B5_SY_FREE              0x8C0496A0u
#define B5_SY_MALLOC_STAT       0x8C04957Au
#define B5_OP_DELETE            0x8C0E84A0u
#define B5_TYPEINFO_INIT        0x8C0E8C40u
#define B5_GAMEPAD_CLEAR        0x8C085BA0u

static inline uint32_t b5_call0(kr_ctx *c, uint32_t addr) {
    CALL(addr);
    return c->r[0];
}

static inline uint32_t b5_call1(kr_ctx *c, uint32_t addr, uint32_t a0) {
    c->r[4] = a0;
    CALL(addr);
    return c->r[0];
}

static inline uint32_t b5_call2(kr_ctx *c, uint32_t addr, uint32_t a0, uint32_t a1) {
    c->r[4] = a0;
    c->r[5] = a1;
    CALL(addr);
    return c->r[0];
}

static inline uint32_t b5_call3(kr_ctx *c, uint32_t addr, uint32_t a0, uint32_t a1, uint32_t a2) {
    c->r[4] = a0;
    c->r[5] = a1;
    c->r[6] = a2;
    CALL(addr);
    return c->r[0];
}

static inline uint32_t b5_call4(kr_ctx *c, uint32_t addr, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3) {
    c->r[4] = a0;
    c->r[5] = a1;
    c->r[6] = a2;
    c->r[7] = a3;
    CALL(addr);
    return c->r[0];
}

static inline void b5_memset(kr_ctx *c, uint32_t dst, uint32_t val, uint32_t len) {
    b5_call3(c, B5_MEMSET, dst, val, len);
}

static inline uint32_t b5_symalloc(kr_ctx *c, uint32_t bytes) {
    return b5_call1(c, B5_SY_MALLOC, bytes);
}

static inline void b5_syfree(kr_ctx *c, uint32_t ptr) {
    b5_call1(c, B5_SY_FREE, ptr);
}

static inline int32_t b5_sdiv(kr_ctx *c, int32_t num, int32_t den) {
    c->r[4] = (uint32_t)num;
    c->r[5] = (uint32_t)den;
    CALL(B5_SDIVSI3);
    return (int32_t)c->fpul;
}

/* Cross-file Band 5 declarations */
uint32_t b5_vmu_get_slot(kr_ctx *c, uint32_t port_idx);
uint32_t b5_vmu_get_state(kr_ctx *c, uint32_t slot);
void b5_vmu_set_state(kr_ctx *c, uint32_t slot, uint32_t state);

#endif /* MRT_B5_COMMON_H */
