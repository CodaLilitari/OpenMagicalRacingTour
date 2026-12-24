/* OpenMagicalRacingTour's port: timing and sub-frame accumulator helpers.
 *
 * Note: TIMER_InitTmu1 (0x8C09F8A0) and TIMER_ReadTmu1 (0x8C09F920) directly access
 * SH-4 TMU1 registers and are replaced natively in native/mrt_console.c.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "mrt_port.h"

#define TIMER_INIT_TMU1 0x8C09F8A0u
#define TMU1_HZ         0x00BEBC20u     /* 12,500,000 Hz (Pphi / 4) */

/* 0x8C09F8E0: TIMER_GetFrequency(out_hz) -> 1 */
static uint32_t timer_get_frequency(kr_ctx *c, uint32_t *out_hz) {
    ENTER(0x8c09f8e0u);
    FRAME(12);
    CALL(TIMER_INIT_TMU1);
    *out_hz = TMU1_HZ;
    return 1u;
}
PORT(8c09f8e0) {
    c->r[0] = timer_get_frequency(c, EDIT(uint32_t, c->r[4]));
}

/* 0x8C09F940: TIMER_NextSequence() -> increments and returns previous sequence number */
static uint32_t timer_next_sequence(kr_ctx *c) {
    ENTER(0x8c09f940u);
    uint32_t *seq = EDIT(uint32_t, MRT_TIMER_SEQ_ADDR);
    uint32_t prev = *seq;
    *seq = prev + 1u;
    return prev;
}
PORT(8c09f940) {
    c->r[0] = timer_next_sequence(c);
}

/* 0x8C09FBC0: TIMER_AddFixedDelta(delta_24_8) */
static void timer_add_fixed_delta(kr_ctx *c, int32_t delta) {
    ENTER(0x8c09fbc0u);
    int32_t *accum = EDIT(int32_t, MRT_TIMER_ACCUM_ADDR);
    int32_t next = *accum + delta;
    *accum = next;
    *EDIT(int32_t, MRT_TIMER_WHOLE_ADDR) = next >> 8;
}
PORT(8c09fbc0) {
    timer_add_fixed_delta(c, (int32_t)c->r[4]);
}
