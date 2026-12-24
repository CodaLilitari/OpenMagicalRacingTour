/* OpenMagicalRacingTour's port: private helpers for Band 7 object scripts (port/obj_scripts.c).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef MRT_B7_SCRIPTS_H
#define MRT_B7_SCRIPTS_H

#include "mrt_port.h"

/* ---- Shared guest globals -------------------------------------------------------------------- */

#define B7_VBLANK_COUNT_ADDR        0x8C1238C0u
#define B7_FRAME_TICKS_ADDR         0x8C123900u
#define B7_GAME_MODE_ADDR           0x8C13CE78u
#define B7_NEXT_LEVEL_ID_ADDR       0x8C13CE8Cu
#define B7_NEXT_LEVEL_NAME_ADDR     0x8C13CE90u
#define B7_LEVEL_INFO_TABLE_ADDR    0x8C13CF34u /* stride 20: +0 pcm_name, +4 music_id */
#define B7_LEVEL_MUSIC_TABLE_ADDR   0x8C13CF38u
#define B7_VIEWPORT_COUNT_ADDR      0x8C13D094u
#define B7_OBJ_COIN_ADDR            0x8C13D2D8u
#define B7_OBJ_SPARK_ALT_ADDR       0x8C13D2E8u
#define B7_OBJ_POWERUP_CFG_ADDR     0x8C13D300u
#define B7_OBJ_SPARK_DEF_ADDR       0x8C13D308u
#define B7_OBJ_COIN_DEF_ADDR        0x8C13D320u
#define B7_OBJ_BOOST_ADDR           0x8C13D338u
#define B7_OBJ_WIPE_ADDR            0x8C13D378u
#define B7_NORMAL_LUT_ADDR          0x8C13DDC0u /* packed int16_t[3]+pad normals, stride 8 */
#define B7_CHAR_OBJ_NAMES_ADDR      0x8C176CF8u
#define B7_REN_SKIP_SUBMIT_ADDR     0x8C1789D0u
#define B7_MAGIC_NAME_TABLE_ADDR    0x8C190E18u /* 8 x 8-byte names */
#define B7_POWERUP_WEIGHTS_ADDR     0x8C190E58u
#define B7_POWERUP_WEIGHT_TOP_ADDR  0x8C190F18u
#define B7_TAG_SKIP_TABLE_ADDR      0x8C190FB8u /* {uint32_t w0, w1, words}[] */
#define B7_PARSE_DEBUG_FLAG_ADDR    0x8C19109Cu
#define B7_LOD_INIT_DELAY_ADDR      0x8C191320u
#define B7_LOD_MIN_PLAYERS_ADDR     0x8C191324u
#define B7_LOD_FOG_SPAN_ADDR        0x8C191328u
#define B7_LOD_TICK_LO_ADDR         0x8C19132Cu
#define B7_LOD_TICK_HI_ADDR         0x8C191330u
#define B7_LOD_MIN_FAR_ADDR         0x8C191334u
#define B7_LOD_MIN_NEAR_ADDR        0x8C191338u
#define B7_LOD_STEP_RATE_ADDR       0x8C19133Cu
#define B7_LOD_INTERVAL_ADDR        0x8C191340u
#define B7_FXGEN_DEFAULT_CFG_ADDR   0x8C191348u
#define B7_WINNER_DELAY_ADDR        0x8C191420u
#define B7_WINNER_VO_STATE_ADDR     0x8C191424u

#define B7_CAR_POOL_ADDR            0x8C198800u /* 8 x 432-byte Car structs */
#define B7_CAR_COUNT_ADDR           0x8C199580u
#define B7_MAGIC_LAST_TIME_ADDR     0x8C199584u
#define B7_MAGIC_SHIELD_SND_ADDR    0x8C199588u
#define B7_POWERUP_CNT1_ADDR        0x8C19958Cu
#define B7_POWERUP_CNT5_ADDR        0x8C199590u

#define B7_LOD_TICK_SUM_ADDR        0x8C1A6670u
#define B7_LOD_FRAME_CNT_ADDR       0x8C1A6674u
#define B7_LOD_BASE_FAR_ADDR        0x8C1A6678u
#define B7_LOD_BASE_NEAR_ADDR       0x8C1A667Cu
#define B7_LOD_CUR_FAR_ADDR         0x8C1A6680u
#define B7_LOD_CUR_NEAR_ADDR        0x8C1A6684u
#define B7_LOD_NEXT_VBL_ADDR        0x8C1A6688u
#define B7_LOD_LAST_VBL_ADDR        0x8C1A668Cu

/* Software GTE scratch registers & sine table */
#define B7_GTE_V1_ADDR              0x8C1A8938u
#define B7_GTE_LMAT_ADDR            0x8C1A8948u
#define B7_GTE_MAC0_ADDR            0x8C1A8968u
#define B7_GTE_RGBC_ADDR            0x8C1A896Cu
#define B7_GTE_SXY0_ADDR            0x8C1A8974u
#define B7_GTE_RMAT_ADDR            0x8C1A89A0u
#define B7_GTE_VEC_ROT_ADDR         0x8C1A89C0u
#define B7_GTE_IR0_ADDR             0x8C1A89F0u
#define B7_GTE_V0_ADDR              0x8C1A89F8u
#define B7_GTE_SZ1_ADDR             0x8C1A8A00u
#define B7_GTE_SXY1_ADDR            0x8C1A8A04u
#define B7_GTE_FLAG_ADDR            0x8C1A8C88u
#define B7_GTE_SZ3_ADDR             0x8C1A8C8Cu
#define B7_GTE_OUT_ADDR             0x8C1A8C90u
#define B7_GTE_SXY2_ADDR            0x8C1A8CD0u
#define B7_GTE_SZ2_ADDR             0x8C1A8CF8u
#define B7_GTE_TRX_ADDR             0x8C1A8D40u
#define B7_SIN_LUT_ADDR             0x8C1A8D50u /* int16_t[1025], sin(0..pi/2) in 4.12 */
#define B7_GTE_CMAT_ADDR            0x8C1A9554u
#define B7_GTE_TRANS_OUT_ADDR       0x8C1A957Cu
#define B7_GTE_V2_ADDR              0x8C1A9590u
#define B7_GTE_TRANS_IN_ADDR        0x8C1A95C8u

#define B7_FX_POOL_PTR_ADDR         0x8C1CED4Cu
#define B7_RACER_STATE_BASE_ADDR    0x8C1CFBFCu /* stride 332 per racer */
#define B7_MAGIC_GATE_WAVE_ADDR     0x8C1D06F4u
#define B7_WINNER_END_VBL_ADDR      0x8C1D4910u

/* ---- External library & game routine addresses ----------------------------------------------- */

#define B7_LIB_MEMSET               0x8C0E4870u
#define B7_LIB_PRINTF               0x8C0E48D8u
#define B7_LIB_MOVSTRSI12_I4        0x8C0E83F2u
#define B7_LIB_SDIVSI3              0x8C0E840Eu

#define B7_FN_CAMERA_GET            0x8C06D260u
#define B7_FN_GAMEPAD_CLEAR         0x8C085B40u
#define B7_FN_INSTANCE_BIRTH_OBJECT 0x8C087E00u
#define B7_FN_OBTABLE_FIND_OBJECT   0x8C090C40u
#define B7_FN_SIGNAL_HANDLE_SIGNAL  0x8C09C6A0u

/* ---- Inline arithmetic, trig, and GTE helpers ------------------------------------------------ */

static inline int32_t b7_sdiv(kr_ctx *c, int32_t num, int32_t den) {
    c->r[4] = (uint32_t)num;
    c->r[5] = (uint32_t)den;
    CALL(B7_LIB_SDIVSI3);
    return (int32_t)c->fpul;
}

static inline int32_t b7_rand(kr_ctx *c) {
    CALL(0x8C084FA0u);
    return (int32_t)c->r[0];
}

static inline void b7_memset(kr_ctx *c, uint32_t dst, uint32_t val, uint32_t len) {
    c->r[4] = dst;
    c->r[5] = val;
    c->r[6] = len;
    CALL(B7_LIB_MEMSET);
}

/* Fixed-point cos(angle) where 4096 = 2*pi, result in 4.12 ([-4096, 4096]). */
static inline int32_t b7_rcos(kr_ctx *c, int32_t a) {
    (void)c;
    if (a < 0) a = -a;
    if (a > 4095) a &= 4095;
    if (a <= 1023) return (int32_t)*VIEW(int16_t, B7_SIN_LUT_ADDR + (uint32_t)((1024 - a) << 1));
    if (a <= 2047) return -(int32_t)*VIEW(int16_t, B7_SIN_LUT_ADDR + (uint32_t)((a - 1024) << 1));
    if (a <= 3071) return -(int32_t)*VIEW(int16_t, B7_SIN_LUT_ADDR + (uint32_t)((3072 - a) << 1));
    return (int32_t)*VIEW(int16_t, B7_SIN_LUT_ADDR + (uint32_t)((a - 3072) << 1));
}

/* Fixed-point sin(angle) where 4096 = 2*pi, result in 4.12 ([-4096, 4096]). */
static inline int32_t b7_rsin(kr_ctx *c, int32_t a) {
    (void)c;
    int neg = 0;
    if (a < 0) {
        a = -a;
        neg = 1;
    }
    if (a > 4095) a &= 4095;
    int32_t v;
    if (a <= 1023)      v =  (int32_t)*VIEW(int16_t, B7_SIN_LUT_ADDR + (uint32_t)(a << 1));
    else if (a <= 2047) v =  (int32_t)*VIEW(int16_t, B7_SIN_LUT_ADDR + (uint32_t)((2048 - a) << 1));
    else if (a <= 3071) v = -(int32_t)*VIEW(int16_t, B7_SIN_LUT_ADDR + (uint32_t)((a - 2048) << 1));
    else                v = -(int32_t)*VIEW(int16_t, B7_SIN_LUT_ADDR + (uint32_t)((4096 - a) << 1));
    return neg ? -v : v;
}

static inline void b7_gte_load_mat(kr_ctx *c, uint32_t dst, uint32_t src) {
    (void)c;
    for (uint32_t i = 0; i < 9u; i++) {
        *EDIT(int16_t, dst + (i << 1)) = *VIEW(int16_t, src + (i << 1));
    }
}

static inline int b7_tag_eq8(kr_ctx *c, uint32_t p, uint32_t tag_addr) {
    (void)c;
    return *VIEW(uint32_t, p) == *VIEW(uint32_t, tag_addr) &&
           *VIEW(uint32_t, p + 4u) == *VIEW(uint32_t, tag_addr + 4u);
}

#endif /* MRT_B7_SCRIPTS_H */
