/* OpenMagicalRacingTour's port: private shared sound declarations for Band 7.
 *
 * Shared by port/audio64_glue.c and port/sound_sys.c (0x8C0D20E0..0x8C0D8B00).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef B7_SOUND_H
#define B7_SOUND_H

#include "mrt_port.h"

/* ---- Shared guest globals -------------------------------------------------------------------- */

#define MRT_VBLANK_COUNT_ADDR       0x8C1238C0u
#define MRT_MUSIC_TRACK_ADDR        0x8C123820u

#define MRT_SND_DSP_ENABLED_ADDR    0x8C191190u
#define MRT_SND_CDDA_ACTIVE_ADDR    0x8C191194u
#define MRT_SND_VOICE_STREAM_EN     0x8C191198u
#define MRT_SND_VOICE_FILES_ADDR    0x8C19119Cu
#define MRT_SND_LANG_DIRS_ADDR      0x8C191224u
#define MRT_SND_BANK_TABLE0_ADDR    0x8C191238u
#define MRT_SND_BANK_TABLE1_ADDR    0x8C19123Cu
#define MRT_SND_MAIN_BANK_ADDR      0x8C191248u
#define MRT_SND_GEN_BANK_ADDR       0x8C19124Cu
#define MRT_SND_DSP_BANK_ADDR       0x8C191250u
#define MRT_SND_SFX_ENABLED_ADDR    0x8C191258u
#define MRT_SND_FX_SEND_ADDR        0x8C191268u
#define MRT_SND_VSTREAM_RAM_ADDR    0x8C19126Cu
#define MRT_SND_VSTREAM_SIZE_ADDR   0x8C191270u
#define MRT_SND_VSTREAM_AICA_ADDR   0x8C191274u
#define MRT_SND_VSTREAM_HDL_ADDR    0x8C191278u
#define MRT_SND_MUSIC_SCALE_ADDR    0x8C191280u
#define MRT_SND_BUDGET_MAX_ADDR     0x8C191284u
#define MRT_SND_COST_STOP_ADDR      0x8C19128Cu
#define MRT_SND_COST_START_ADDR     0x8C191290u
#define MRT_SND_COST_UPDATE_ADDR    0x8C191294u
#define MRT_SND_UPDATE_TTL_ADDR     0x8C191298u
#define MRT_SND_PLAY_TTL_ADDR       0x8C19129Cu
#define MRT_SND_QUEUE_TTL_ADDR      0x8C1912A0u
#define MRT_SND_HOLD_ACTIVE_ADDR    0x8C1912A4u
#define MRT_SND_STREAM_CHUNK_ADDR   0x8C1912ACu
#define MRT_SND_ACTIVE_STREAMS_ADDR 0x8C1912B8u /* uint32_t[4] */
#define MRT_SND_STREAM_USED_ADDR    0x8C1912C8u /* uint32_t[4] */
#define MRT_SND_STREAM_PLAY_ADDR    0x8C1912D8u /* uint32_t[4] */
#define MRT_SND_CFG_INITED_ADDR     0x8C1912E8u
#define MRT_SND_EVENT_BITS_ADDR     0x8C1912F8u

#define MRT_SND_PCM_SLOTS_ADDR      0x8C199594u /* 10 slots * 20 bytes: {ram, size, aica, stream, pad} */
#define MRT_SND_PCM_SLOT_STRIDE     20u
#define MRT_SND_PCM_SLOT_COUNT      10u
#define MRT_SND_TMP_ALLOC_ADDR      0x8C199648u
#define MRT_SND_DUMMY_ALLOC_ADDR    0x8C199634u
#define MRT_SND_LEVEL_SNC_ADDR      0x8C19965Cu
#define MRT_SND_GEN_SNC_ADDR        0x8C19F65Cu
#define MRT_SND_STEREO_MODE_ADDR    0x8C1A665Cu
#define MRT_SND_STREAMS_LIVE_ADDR   0x8C1A6668u
#define MRT_SND_CUR_CDDA_TRACK_ADDR 0x8C1A666Cu

#define MRT_SND_FLUSH_FLAG_ADDR     0x8C1D0700u
#define MRT_SND_STOP_LIST_ADDR      0x8C1D0704u
#define MRT_SND_STREAM_POOL_ADDR    0x8C1D070Cu /* 4 structs * 1032 bytes */
#define MRT_SND_FD_TABLE_ADDR       0x8C1D1730u /* uint32_t[32] */
#define MRT_SND_VOICES_ADDR         0x8C1D17B0u /* 44 voices * 128 bytes */
#define MRT_SND_CONFLICT_VOICE_ADDR 0x8C1D37B0u
#define MRT_SND_START_LIST_ADDR     0x8C1D37B8u
#define MRT_SND_UNLINK_ERR_ADDR     0x8C1D37C8u
#define MRT_SND_BUDGET_USED_ADDR    0x8C1D3804u
#define MRT_SND_UPDATE_LIST_ADDR    0x8C1D3808u
#define MRT_SND_AM_ERROR_PTR_ADDR   0x8C1D3810u
#define MRT_SND_FREE_LIST_ADDR      0x8C1D3818u
#define MRT_SND_PORT_MAP_ADDR       0x8C1D3824u /* uint32_t[64] */
#define MRT_SND_AC_ERROR_PTR_ADDR   0x8C1D3924u
#define MRT_SND_AMB_CHANNELS_ADDR   0x8C1D3930u /* 24 slots * 36 bytes */

/* GameTracker audio field offsets */
#define GT_OFF_MASTER_VOL           0x17D98u
#define GT_OFF_MUSIC_VOL            0x17D9Cu
#define GT_OFF_SFX_VOL              0x17DA0u
#define GT_OFF_VOICE_VOL            0x17DA4u
#define GT_OFF_SFX_EN               0x17DA8u
#define GT_OFF_MUSIC_EN             0x17DA9u
#define GT_OFF_VOICE_EN             0x17DAAu
#define GT_OFF_GAME_MODE            0x18104u
#define GT_OFF_DEBUG_FLAGS          0x1810Cu

/* ---- Shared library addresses ---------------------------------------------------------------- */

#define LIB_GDFS_CHANGE_DIR         0x8C044384u
#define LIB_GDFS_CLOSE              0x8C04439Cu
#define LIB_GDFS_GET_FILE_SIZE      0x8C0443D4u
#define LIB_GDFS_SEEK               0x8C044422u
#define LIB_GDFS_READ               0x8C0444C6u
#define LIB_GDFS_OPEN               0x8C044C7Eu
#define LIB_GDFS_DA_PLAY            0x8C044D64u
#define LIB_GDFS_DA_STOP            0x8C044D94u
#define LIB_GDFS_DA_PAUSE           0x8C044DACu
#define LIB_GDFS_DA_CONTINUE        0x8C044DCEu
#define LIB_SY_CFG_INIT             0x8C047478u
#define LIB_SY_CFG_EXIT             0x8C04748Au
#define LIB_SY_CFG_GET_SOUND_MODE   0x8C0474CAu
#define LIB_SY_CHAIN_ADD            0x8C0489E8u
#define LIB_SY_CHAIN_DELETE         0x8C048CF0u
#define LIB_SY_MALLOC               0x8C0495EEu
#define LIB_SY_FREE                 0x8C0496A0u

#define LIB_AC_DMA_INSTALL_ALT      0x8C0DAD20u
#define LIB_AC_ERROR_SET            0x8C0DAE2Cu
#define LIB_AC_ERROR_GET_LAST       0x8C0DAEBAu
#define LIB_AC_G2_WAIT_FIFO         0x8C0DB44Eu
#define LIB_AC_INT_SET_MSG_MODE     0x8C0DBA26u
#define LIB_AC_INT_INSTALL_RELEASE  0x8C0DBA4Cu
#define LIB_AC_INT_INSTALL_ATTACH   0x8C0DBA60u
#define LIB_AC_INT_SET_CHAIN_ID     0x8C0DBAA4u
#define LIB_AC_DIGI_CLOSE           0x8C0DC6E0u
#define LIB_AC_DIGI_SET_PITCH       0x8C0DC726u
#define LIB_AC_CD_SET_VOLUME        0x8C0DD04Cu
#define LIB_AC_CD_SET_PAN           0x8C0DD09Eu
#define LIB_AC_SYSTEM_DELAY         0x8C0DD3ECu
#define LIB_AM_BANK_TRANSFER        0x8C0DD734u
#define LIB_AM_BANK_GET_SIZE        0x8C0DD7CCu
#define LIB_AM_BANK_LOAD            0x8C0DD816u
#define LIB_AM_DSP_FETCH_PROG       0x8C0DE0C8u
#define LIB_AM_DSP_FETCH_OUT        0x8C0DE124u
#define LIB_AM_ERROR_GET_LAST       0x8C0DE232u
#define LIB_AM_HEAP_ALLOC           0x8C0DE358u
#define LIB_AM_HEAP_FREE            0x8C0DE5D4u
#define LIB_AM_GET_DRV_FILENAME     0x8C0DF080u
#define LIB_AM_SELECT_DRIVER        0x8C0DF0FCu
#define LIB_AM_SHUTDOWN             0x8C0DF206u
#define LIB_AM_INIT                 0x8C0DF244u
#define LIB_AM_FILE_LOAD            0x8C0DF45Cu
#define LIB_AM_FILE_GET_SIZE        0x8C0DF568u
#define LIB_AM_FILE_INSTALL_CB      0x8C0DF5A0u
#define LIB_AM_MEM_ALLOC            0x8C0DFAE8u
#define LIB_AM_MEM_FREE             0x8C0DFB12u
#define LIB_AM_MEM_INSTALL_CB       0x8C0DFB44u
#define LIB_AM_SND_SET_FX_BUSS      0x8C0DFC2Au
#define LIB_AM_SND_RELEASE_VOICE    0x8C0DFD32u
#define LIB_AM_SND_FETCH_SAMPLE     0x8C0DFDE2u
#define LIB_AM_SND_ALLOC_VOICE      0x8C0DFF58u
#define LIB_AM_SND_SET_VOLUME       0x8C0E012Au
#define LIB_AM_SND_SET_PAN          0x8C0E017Cu
#define LIB_AM_SND_STOP             0x8C0E0278u
#define LIB_AM_SND_PLAY_RAW         0x8C0E04B2u
#define LIB_AM_STREAM_REL_VOICES    0x8C0E0724u
#define LIB_AM_STREAM_INIT          0x8C0E0990u
#define LIB_AM_STREAM_INIT_BUF      0x8C0E0A44u
#define LIB_AM_STREAM_SET_USER_CB   0x8C0E0C1Cu
#define LIB_AM_STREAM_REWIND        0x8C0E0CC8u
#define LIB_AM_STREAM_SET_BUFSIZES  0x8C0E0E0Eu
#define LIB_AM_STREAM_SET_BUFS      0x8C0E0E6Au
#define LIB_AM_STREAM_SET_PLAYBUF   0x8C0E102Au
#define LIB_AM_STREAM_ALLOC_VOICES  0x8C0E1072u
#define LIB_AM_STREAM_PRIME         0x8C0E118Au
#define LIB_AM_STREAM_SET_VOL       0x8C0E1628u
#define LIB_AM_STREAM_SET_PAN       0x8C0E173Cu
#define LIB_AM_STREAM_STOP          0x8C0E17E0u
#define LIB_AM_STREAM_PLAYING       0x8C0E1AA0u
#define LIB_AM_STREAM_CLOSE         0x8C0E1B68u
#define LIB_AM_STREAM_START         0x8C0E1BC2u
#define LIB_AM_STREAM_STEREO_UPDATE 0x8C0E1F72u
#define LIB_AM_STREAM_OPEN_DISPATCH 0x8C0E23A6u
#define LIB_AM_STREAM_INSTALL_IO    0x8C0E27ECu
#define LIB_SY_G2_DMA_SUSPEND       0x8C0E3B1Cu
#define LIB_SY_G2_DMA_RESUME        0x8C0E3BCCu
#define LIB_LOG10F                  0x8C0E4668u
#define LIB_MEMCPY                  0x8C0E47B0u
#define LIB_MEMSET                  0x8C0E4870u
#define LIB_STRCAT                  0x8C0E4A4Cu
#define LIB_STRCMP                  0x8C0E4A88u
#define LIB_STRCPY                  0x8C0E4A9Cu
#define LIB_FIXUNSSFSI              0x8C0E8380u
#define LIB_SDIVSI3                 0x8C0E840Eu
#define LIB_UDIVSI3                 0x8C0E8448u

/* External game functions (outside Band 7) */
#define FN_CAMERA_GET               0x8C06D260u
#define FN_MRT_RAND                 0x8C084FA0u
#define FN_GAMEPAD_CLEAR            0x8C085B40u
#define FN_GET_PLAYER_COUNT         0x8C089640u
#define FN_MATH_ATAN2               0x8C08EB40u
#define FN_MATH_ISQRT               0x8C08EEA0u
#define FN_GET_LANGUAGE             0x8C0B4EC0u

/* ---- Shared inline helpers ------------------------------------------------------------------- */

static inline float b7_u32_to_float(uint32_t v) {
    if ((int32_t)v >= 0) return (float)(int32_t)v;
    float half = (float)(int32_t)((v & 1u) | (v >> 1));
    return half + half;
}

static inline float b7_bits_to_float(uint32_t bits) {
    union { uint32_t u; float f; } cvt;
    cvt.u = bits;
    return cvt.f;
}

static inline uint32_t b7_call_fixunssfsi(kr_ctx *c, float v) {
    kr_setf(c, 4, v);
    CALL(LIB_FIXUNSSFSI);
    return c->r[0];
}

static inline uint32_t b7_call_udivsi3(kr_ctx *c, uint32_t num, uint32_t den) {
    c->r[4] = num;
    c->r[5] = den;
    CALL(LIB_UDIVSI3);
    return c->fpul;
}

static inline int32_t b7_call_sdivsi3(kr_ctx *c, int32_t num, int32_t den) {
    c->r[4] = (uint32_t)num;
    c->r[5] = (uint32_t)den;
    CALL(LIB_SDIVSI3);
    return (int32_t)c->fpul;
}

static inline void b7_call_memset(kr_ctx *c, uint32_t dst, uint32_t val, uint32_t len) {
    c->r[4] = dst;
    c->r[5] = val;
    c->r[6] = len;
    CALL(LIB_MEMSET);
}

static inline void b7_call_memcpy(kr_ctx *c, uint32_t dst, uint32_t src, uint32_t len) {
    c->r[4] = dst;
    c->r[5] = src;
    c->r[6] = len;
    CALL(LIB_MEMCPY);
}

/* ---- Cross-file declarations between audio64_glue.c and sound_sys.c -------------------------- */

/* Defined in port/audio64_glue.c */
uint32_t b7_snd_voice_alloc(kr_ctx *c);
void     b7_snd_voice_pool_init(kr_ctx *c);
uint32_t b7_snd_voice_lookup(kr_ctx *c, uint32_t handle);
void     b7_snd_voice_queue_stop(kr_ctx *c, uint32_t voice_addr);
uint32_t b7_snd_voice_is_active(kr_ctx *c, uint32_t voice_addr);
uint32_t b7_snd_voice_queue_start(kr_ctx *c, uint32_t voice_addr, uint32_t bank,
                                  uint32_t entry_idx, uint32_t vol, uint32_t pan,
                                  uint32_t pitch, uint32_t prio, uint32_t fx_level);
uint32_t b7_snd_voice_queue_update(kr_ctx *c, uint32_t voice_addr);
uint32_t b7_snd_stop_all_voices(kr_ctx *c);
void     b7_snd_process_voice_queues(kr_ctx *c);
void     b7_snd_drain_all_voices(kr_ctx *c);
uint32_t b7_snd_init_audio64(kr_ctx *c, uint32_t msg_mode);
void     b7_snd_shutdown_audio64(kr_ctx *c);
void     b7_snd_stream_update_all(kr_ctx *c);
void     b7_snd_stream_close_and_free(kr_ctx *c, uint32_t stream);
void     b7_snd_stream_stop_and_free(kr_ctx *c, uint32_t stream);
void     b7_snd_stream_set_chunk(kr_ctx *c, uint32_t chunk);
uint32_t b7_snd_stream_open_file(kr_ctx *c, uint32_t filename, uint32_t vol, uint32_t pan,
                                 uint32_t ram_buf, uint32_t aica_buf, uint32_t user_cb);
uint32_t b7_snd_stream_open_buf(kr_ctx *c, uint32_t ram_buf, uint32_t size, uint32_t aica_buf,
                                uint32_t vol, uint32_t pan, uint32_t rate, uint32_t bits,
                                uint32_t channels, uint32_t user_cb);
void     b7_snd_stream_start_with_pan(kr_ctx *c, uint32_t stream);

/* Defined in port/sound_sys.c */
uint32_t b7_snd_log_volume(kr_ctx *c, uint32_t v1, uint32_t v2);
void     b7_snd_update(kr_ctx *c);

#endif /* B7_SOUND_H */
