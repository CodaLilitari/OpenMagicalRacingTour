/* OpenMagicalRacingTour's port: timing and sub-frame accumulator helpers.
 *
 * Note: TIMER_InitTmu1 (0x8C09F8A0) and TIMER_ReadTmu1 (0x8C09F920) directly access
 * SH-4 TMU1 registers and are replaced natively in native/mrt_console.c.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "mrt_port.h"

#define TIMER_INIT_TMU1         0x8C09F8A0u
#define TIMER_READ_TMU1         0x8C09F920u
#define SY_RTC_GET_DATE         0x8C0E33D2u
#define SY_RTC_DATE_TO_COUNT    0x8C0E34C8u
#define TMU1_HZ                 0x00BEBC20u     /* 12,500,000 Hz (Pphi / 4) */

#define PERF_COUNT_ADDR         0x8C13E568u
#define PERF_WRAPS_ADDR         0x8C13E56Cu
#define PERF_USE_TMU_ADDR       0x8C13E570u
#define PERF_MAX_MS_ADDR        0x8C13E574u
#define PERF_MIN_MS_ADDR        0x8C13E578u
#define PERF_SUM_MS_ADDR        0x8C13E57Cu
#define PERF_FPS_CUR_ADDR       0x8C196AB8u
#define PERF_FPS_AVG_ADDR       0x8C196ABCu
#define PERF_FPS_MAX_ADDR       0x8C196AC0u
#define PERF_FPS_MIN_ADDR       0x8C196AC4u
#define PERF_FREQ_ADDR          0x8C196AC8u
#define PERF_TICKS_ADDR         0x8C196ACCu
#define PERF_PREV_MS_ADDR       0x8C196AD0u
#define PERF_CUR_MS_ADDR        0x8C196AD4u
#define PERF_MS_PER_TICK_ADDR   0x8C196AD8u
#define PERF_DELTA_MS_ADDR      0x8C196ADCu
#define PERF_AVG_MS_ADDR        0x8C196AE0u

static float u32_to_float_sh4(uint32_t v) {
    if ((int32_t)v >= 0) return (float)(int32_t)v;
    float half = (float)(int32_t)((v & 1u) | (v >> 1));
    return half + half;
}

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

/* 0x8C09F960: update frame-time profiler statistics and return current FPS in f0 */
PORT(8c09f960) {
    ENTER(0x8c09f960u);
    if (*VIEW(uint32_t, PERF_COUNT_ADDR) == 0u) {
        c->r[4] = PERF_FREQ_ADDR;
        CALL(0x8c09f8e0u);
        uint32_t use_tmu = c->r[0];
        *EDIT(uint32_t, PERF_USE_TMU_ADDR) = use_tmu;
        if (use_tmu != 0u) {
            c->r[4] = PERF_TICKS_ADDR;
            CALL(TIMER_READ_TMU1);
            float scale = 1000.0f / (float)*VIEW(int32_t, PERF_FREQ_ADDR);
            *EDIT(float, PERF_MS_PER_TICK_ADDR) = scale;
            float t = scale * u32_to_float_sh4(*VIEW(uint32_t, PERF_TICKS_ADDR));
            *EDIT(float, PERF_CUR_MS_ADDR) = t;
            *EDIT(float, PERF_PREV_MS_ADDR) = t;
        } else {
            CALL(0x8c09f940u);
            *EDIT(float, PERF_CUR_MS_ADDR) = u32_to_float_sh4(c->r[0]);
        }
    }

    if (*VIEW(uint32_t, PERF_USE_TMU_ADDR) != 0u) {
        c->r[4] = PERF_TICKS_ADDR;
        CALL(TIMER_READ_TMU1);
        *EDIT(float, PERF_PREV_MS_ADDR) = *VIEW(float, PERF_CUR_MS_ADDR);
        float ticks = u32_to_float_sh4(*VIEW(uint32_t, PERF_TICKS_ADDR));
        *EDIT(float, PERF_CUR_MS_ADDR) = ticks * *VIEW(float, PERF_MS_PER_TICK_ADDR);
    } else {
        *EDIT(float, PERF_PREV_MS_ADDR) = *VIEW(float, PERF_CUR_MS_ADDR);
        CALL(0x8c09f940u);
        *EDIT(float, PERF_CUR_MS_ADDR) = u32_to_float_sh4(c->r[0]);
    }

    float delta = *VIEW(float, PERF_CUR_MS_ADDR) - *VIEW(float, PERF_PREV_MS_ADDR);
    *EDIT(float, PERF_DELTA_MS_ADDR) = delta;
    if (delta > *VIEW(float, PERF_MAX_MS_ADDR)) *EDIT(float, PERF_MAX_MS_ADDR) = delta;
    if (*VIEW(float, PERF_MIN_MS_ADDR) > delta) *EDIT(float, PERF_MIN_MS_ADDR) = delta;

    float sum = *VIEW(float, PERF_SUM_MS_ADDR) + delta;
    *EDIT(float, PERF_SUM_MS_ADDR) = sum;
    int32_t cnt = *VIEW(int32_t, PERF_COUNT_ADDR);
    float avg = sum / ((float)cnt + 1.0f);
    *EDIT(float, PERF_AVG_MS_ADDR) = avg;
    float fps = 1000.0f / delta;
    *EDIT(float, PERF_FPS_CUR_ADDR) = fps;
    *EDIT(float, PERF_FPS_AVG_ADDR) = 1000.0f / avg;
    *EDIT(float, PERF_FPS_MAX_ADDR) = 1000.0f / *VIEW(float, PERF_MIN_MS_ADDR);
    *EDIT(float, PERF_FPS_MIN_ADDR) = 1000.0f / *VIEW(float, PERF_MAX_MS_ADDR);
    cnt++;
    *EDIT(int32_t, PERF_COUNT_ADDR) = cnt;
    if (cnt > 1000000) {
        *EDIT(int32_t, PERF_COUNT_ADDR) = 0;
        *EDIT(float, PERF_SUM_MS_ADDR) = 0.0f;
        *EDIT(int32_t, PERF_WRAPS_ADDR) = *VIEW(int32_t, PERF_WRAPS_ADDR) + 1;
    }
    kr_setf(c, 0, *VIEW(float, PERF_FPS_CUR_ADDR));
}

/* 0x8C09FB80: read Dreamcast RTC date and convert to seconds counter */
PORT(8c09fb80) {
    ENTER(0x8c09fb80u);
    FRAME(16);
    uint32_t date_buf = c->r[15];
    uint32_t count_buf = c->r[15] + 12u;
    c->r[4] = date_buf;
    CALL(SY_RTC_GET_DATE);
    c->r[4] = date_buf;
    c->r[5] = count_buf;
    CALL(SY_RTC_DATE_TO_COUNT);
    c->r[0] = *VIEW(uint32_t, count_buf);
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
