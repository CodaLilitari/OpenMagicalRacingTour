/* OpenMagicalRacingTour's port: Dreamcast Audio64 voice queue, file I/O, and stream glue.
 *
 * Covers the complete low-level Audio64 bridge (0x8C0D20E0..0x8C0D41A0, 59 routines):
 *   - Intrusive voice lists and 44-voice budgeted scheduler (0x8C0D20E0..0x8C0D2BC0)
 *   - SoundFile GD-ROM I/O and Audio64 platform callbacks/init (0x8C0D2CC0..0x8C0D35C0)
 *   - 4-slot Audio64 stream pool and music/jingle stream playback (0x8C0D3720..0x8C0D41A0)
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "b7_sound.h"

#define MRT_SND_VOICE_COUNT         44u
#define MRT_SND_VOICE_STRIDE        128u
#define MRT_SND_FD_COUNT            32u
#define MRT_SND_STREAM_POOL_COUNT   4u
#define MRT_SND_STREAM_POOL_STRIDE  1032u

/* Callback addresses in 1ST_READ.BIN */
#define CB_VOICE_END                0x8C0D2560u
#define CB_AM_FILE_IO               0x8C0D3100u
#define CB_AM_STREAM_IO             0x8C0D3200u
#define CB_AC_INT_ATTACH            0x8C0D32A0u
#define CB_AC_INT_RELEASE           0x8C0D32C0u
#define CB_AC_DMA_TRANSFER          0x8C0D34A0u
#define CB_AM_MEM_ALLOC             0x8C0D3540u
#define CB_AM_MEM_FREE              0x8C0D35A0u
#define CB_STREAM_LOOP_0            0x8C0D3D80u
#define CB_STREAM_LOOP_3            0x8C0D3DC0u
#define CB_STREAM_NEXT_1            0x8C0D3E00u
#define CB_STREAM_LOOP_4            0x8C0D3FA0u
#define CB_STREAM_NEXT_2            0x8C0D3FE0u
#define CB_STREAM_STOP_5            0x8C0D4160u

/* Error message strings in 1ST_READ.BIN rodata */
#define STR_REWIND_FD_NULL          0x8C11CBCCu
#define STR_REWIND_SEEK_FAIL        0x8C11CBECu
#define STR_READ_FD_NULL            0x8C11CC0Cu
#define STR_READ_BUF_NULL           0x8C11CC28u
#define STR_READ_BUF_UNALIGNED      0x8C11CC48u
#define STR_READ_SIZE_ZERO          0x8C11CC78u
#define STR_READ_GDFS_FAIL          0x8C11CC94u
#define STR_OPEN_NAME_NULL          0x8C11CCB4u
#define STR_OPEN_FD_NULL            0x8C11CCD8u
#define STR_OPEN_NOT_FOUND          0x8C11CCF4u
#define STR_CLOSE_FD_ZERO           0x8C11CD14u
#define STR_GETSIZE_SIZE_NULL       0x8C11CD30u
#define STR_GETSIZE_NAME_NULL       0x8C11CD50u
#define STR_GETSIZE_OPEN_FAIL       0x8C11CD74u
#define STR_GETSIZE_FAIL            0x8C11CDA8u

/* ---- Data structures ------------------------------------------------------------------------- */

typedef struct {
    uint32_t head;
    uint32_t tail_ptr;
} mrt_snd_list;

typedef struct {
    uint32_t list;          /* +0x00: owning mrt_snd_list address, or 0 */
    uint32_t next;          /* +0x04: next voice address in list, or 0 */
    uint32_t is_free;       /* +0x08: 1 while on free list */
    uint32_t playing;       /* +0x0C: 1 while hardware voice plays; cleared by callback */
    uint32_t handle;        /* +0x10: (gen << 6) | slot_index */
    uint32_t bank;          /* +0x14: Audio64 sound bank pointer */
    int32_t  sample_id;     /* +0x18: sample index in bank (-1 = none) */
    uint32_t expire_frame;  /* +0x1C: VBlank deadline for active voice */
    uint32_t pad_20;        /* +0x20 */
    uint32_t volume;        /* +0x24: volume (also update-queue priority) */
    uint32_t pan;           /* +0x28: stereo pan */
    uint32_t pitch;         /* +0x2C: pitch value */
    uint32_t priority;      /* +0x30: start-queue priority */
    uint32_t fx_level;      /* +0x34: DSP effects send level */
    uint32_t pending_op;    /* +0x38: 0=none, 1=stop, 2=start, 3=update */
    uint32_t active_handle; /* +0x3C: handle of active hardware voice, or 0 */
    uint32_t am[16];        /* +0x40..0x7F: embedded 64-byte AM_SOUND struct */
} mrt_snd_voice;

_Static_assert(sizeof(mrt_snd_voice) == 128, "mrt_snd_voice must be 128 bytes");

typedef struct {
    uint32_t ram_buf;       /* +0x00 */
    uint32_t size;          /* +0x04 */
    uint32_t aica_buf;      /* +0x08 */
    uint32_t stream;        /* +0x0C */
    uint32_t pad_10;        /* +0x10 */
} mrt_pcm_slot;

_Static_assert(sizeof(mrt_pcm_slot) == 20, "mrt_pcm_slot must be 20 bytes");

static void call_ac_error_set(kr_ctx *c, uint32_t code, uint32_t msg) {
    c->r[4] = code;
    c->r[5] = msg;
    CALL(LIB_AC_ERROR_SET);
}

static void sound_voice_free(kr_ctx *c, uint32_t voice_addr);

/* ---- Voice list & pool management (0x8C0D20E0..0x8C0D2BC0) ----------------------------------- */

/* 0x8C0D20E0: initialize an intrusive voice list */
static void sound_list_init(kr_ctx *c, uint32_t list_addr) {
    ENTER(0x8c0d20e0u);
    mrt_snd_list *list = EDIT(mrt_snd_list, list_addr);
    list->head = 0u;
    list->tail_ptr = list_addr;
}
PORT(8c0d20e0) { sound_list_init(c, c->r[4]); }

/* 0x8C0D2100: unlink a voice from whichever list currently owns it */
static void sound_list_remove(kr_ctx *c, uint32_t voice_addr) {
    ENTER(0x8c0d2100u);
    uint32_t list_addr = *VIEW(uint32_t, voice_addr);
    if (list_addr == 0u) return;

    uint32_t link_addr = list_addr;
    if (*VIEW(uint32_t, link_addr) != 0u) {
        uint32_t next_slot = voice_addr + 4u;
        for (;;) {
            uint32_t cur = *VIEW(uint32_t, link_addr);
            if (cur == voice_addr) {
                *EDIT(uint32_t, link_addr) = *VIEW(uint32_t, cur + 4u);
                if (next_slot == *VIEW(uint32_t, list_addr + 4u)) {
                    *EDIT(uint32_t, list_addr + 4u) = link_addr;
                }
                *EDIT(uint32_t, cur) = 0u;
                return;
            }
            link_addr = cur + 4u;
            if (*VIEW(uint32_t, link_addr) == 0u) break;
            SPEND(25);
        }
    }
    *EDIT(uint32_t, MRT_SND_UNLINK_ERR_ADDR) += 1u;
}
PORT(8c0d2100) { sound_list_remove(c, c->r[4]); }

/* 0x8C0D2160: unlink voice and append to the tail of list */
static void sound_list_push_tail(kr_ctx *c, uint32_t list_addr, uint32_t voice_addr) {
    ENTER(0x8c0d2160u);
    FRAME(16);
    sound_list_remove(c, voice_addr);
    mrt_snd_list *list = EDIT(mrt_snd_list, list_addr);
    *EDIT(uint32_t, list->tail_ptr) = voice_addr;
    list->tail_ptr = voice_addr + 4u;
    mrt_snd_voice *v = EDIT(mrt_snd_voice, voice_addr);
    v->next = 0u;
    v->list = list_addr;
}
PORT(8c0d2160) { sound_list_push_tail(c, c->r[4], c->r[5]); }

/* 0x8C0D21A0: unlink voice and insert into list sorted by descending priority (+0x30) */
static void sound_list_insert_by_priority(kr_ctx *c, uint32_t list_addr, uint32_t voice_addr) {
    ENTER(0x8c0d21a0u);
    FRAME(16);
    sound_list_remove(c, voice_addr);

    uint32_t link_addr = list_addr;
    if (*VIEW(uint32_t, link_addr) != 0u) {
        uint32_t prio = *VIEW(uint32_t, voice_addr + 0x30u);
        for (;;) {
            uint32_t cur = *VIEW(uint32_t, link_addr);
            if (prio > *VIEW(uint32_t, cur + 0x30u)) break;
            link_addr = cur + 4u;
            if (*VIEW(uint32_t, link_addr) == 0u) break;
            SPEND(9);
        }
    }

    mrt_snd_voice *v = EDIT(mrt_snd_voice, voice_addr);
    v->next = *VIEW(uint32_t, link_addr);
    *EDIT(uint32_t, link_addr) = voice_addr;
    if (link_addr == *VIEW(uint32_t, list_addr + 4u)) {
        *EDIT(uint32_t, list_addr + 4u) = voice_addr + 4u;
    }
    v->list = list_addr;
}
PORT(8c0d21a0) { sound_list_insert_by_priority(c, c->r[4], c->r[5]); }

/* 0x8C0D2200: unlink voice and insert into list sorted by descending volume (+0x24) */
static void sound_list_insert_by_volume(kr_ctx *c, uint32_t list_addr, uint32_t voice_addr) {
    ENTER(0x8c0d2200u);
    FRAME(16);
    sound_list_remove(c, voice_addr);

    uint32_t link_addr = list_addr;
    if (*VIEW(uint32_t, link_addr) != 0u) {
        uint32_t vol = *VIEW(uint32_t, voice_addr + 0x24u);
        for (;;) {
            uint32_t cur = *VIEW(uint32_t, link_addr);
            if (vol > *VIEW(uint32_t, cur + 0x24u)) break;
            link_addr = cur + 4u;
            if (*VIEW(uint32_t, link_addr) == 0u) break;
            SPEND(9);
        }
    }

    mrt_snd_voice *v = EDIT(mrt_snd_voice, voice_addr);
    v->next = *VIEW(uint32_t, link_addr);
    *EDIT(uint32_t, link_addr) = voice_addr;
    if (link_addr == *VIEW(uint32_t, list_addr + 4u)) {
        *EDIT(uint32_t, list_addr + 4u) = voice_addr + 4u;
    }
    v->list = list_addr;
}
PORT(8c0d2200) { sound_list_insert_by_volume(c, c->r[4], c->r[5]); }

/* 0x8C0D2260: pop and return the head voice of list (or 0 if empty) */
static uint32_t sound_list_pop_head(kr_ctx *c, uint32_t list_addr) {
    ENTER(0x8c0d2260u);
    uint32_t head = *VIEW(uint32_t, list_addr);
    if (head != 0u) {
        mrt_snd_list *list = EDIT(mrt_snd_list, list_addr);
        list->head = *VIEW(uint32_t, head + 4u);
        if (list->tail_ptr == head + 4u) {
            list->tail_ptr = list_addr;
        }
        *EDIT(uint32_t, head) = 0u;
    }
    return head;
}
PORT(8c0d2260) { c->r[0] = sound_list_pop_head(c, c->r[4]); }

/* 0x8C0D22A0: advance generation bits in voice handle (wrapping bit 26 back to 1) */
static void sound_voice_bump_handle(kr_ctx *c, uint32_t voice_addr) {
    ENTER(0x8c0d22a0u);
    uint32_t *hp = EDIT(uint32_t, voice_addr + 0x10u);
    uint32_t h = *hp + 64u;
    if (h & 0x04000000u) {
        h = (h & 63u) + 64u;
    }
    *hp = h;
}
PORT(8c0d22a0) { sound_voice_bump_handle(c, c->r[4]); }

/* 0x8C0D22C0: reset voice state and push back onto the free list */
static void sound_voice_free(kr_ctx *c, uint32_t voice_addr) {
    ENTER(0x8c0d22c0u);
    FRAME(16);
    if (*VIEW(uint32_t, voice_addr + 0x08u) != 0u) return;

    b7_call_memset(c, voice_addr + 0x40u, 0u, 64u);
    sound_voice_bump_handle(c, voice_addr);
    sound_list_push_tail(c, MRT_SND_FREE_LIST_ADDR, voice_addr);
    mrt_snd_voice *v = EDIT(mrt_snd_voice, voice_addr);
    v->pending_op = 0u;
    v->active_handle = 0u;
    v->is_free = 1u;
}
PORT(8c0d22c0) { sound_voice_free(c, c->r[4]); }

/* 0x8C0D2320: allocate a voice from the free list (or 0 if none) */
uint32_t b7_snd_voice_alloc(kr_ctx *c) {
    ENTER(0x8c0d2320u);
    FRAME(8);
    uint32_t voice_addr = sound_list_pop_head(c, MRT_SND_FREE_LIST_ADDR);
    if (voice_addr != 0u) {
        *EDIT(uint32_t, voice_addr + 0x08u) = 0u;
    }
    return voice_addr;
}
PORT(8c0d2320) { c->r[0] = b7_snd_voice_alloc(c); }

/* 0x8C0D2360: initialize all 4 voice queues and the 44-slot voice pool */
void b7_snd_voice_pool_init(kr_ctx *c) {
    ENTER(0x8c0d2360u);
    FRAME(32);
    sound_list_init(c, MRT_SND_FREE_LIST_ADDR);
    sound_list_init(c, MRT_SND_START_LIST_ADDR);
    sound_list_init(c, MRT_SND_STOP_LIST_ADDR);
    sound_list_init(c, MRT_SND_UPDATE_LIST_ADDR);
    b7_call_memset(c, MRT_SND_VOICES_ADDR, 0u, MRT_SND_VOICE_COUNT * MRT_SND_VOICE_STRIDE);

    uint32_t voice_addr = MRT_SND_VOICES_ADDR;
    for (uint32_t i = 0u; i < MRT_SND_VOICE_COUNT; i++) {
        mrt_snd_voice *v = EDIT(mrt_snd_voice, voice_addr);
        v->handle = (i & 63u) + 64u;
        v->sample_id = -1;
        sound_voice_free(c, voice_addr);
        voice_addr += MRT_SND_VOICE_STRIDE;
        if (i + 1u < MRT_SND_VOICE_COUNT) SPEND(16);
    }
}
PORT(8c0d2360) { b7_snd_voice_pool_init(c); }

/* 0x8C0D2420: look up a voice slot by handle (returns 0 on stale handle) */
uint32_t b7_snd_voice_lookup(kr_ctx *c, uint32_t handle) {
    ENTER(0x8c0d2420u);
    uint32_t voice_addr = MRT_SND_VOICES_ADDR + ((handle & 63u) << 7);
    return (*VIEW(uint32_t, voice_addr + 0x10u) == handle) ? voice_addr : 0u;
}
PORT(8c0d2420) { c->r[0] = b7_snd_voice_lookup(c, c->r[4]); }

/* 0x8C0D2460: execute a queued voice stop via amSoundStop */
static void sound_voice_exec_stop(kr_ctx *c, uint32_t voice_addr) {
    ENTER(0x8c0d2460u);
    FRAME(8);
    *EDIT(uint32_t, voice_addr + 0x38u) = 0u;
    if (*VIEW(uint32_t, voice_addr + 0x3Cu) != 0u && *VIEW(uint32_t, voice_addr + 0x78u) != 0u) {
        c->r[4] = voice_addr + 0x40u;
        CALL(LIB_AM_SND_STOP);
        *EDIT(uint32_t, MRT_SND_BUDGET_USED_ADDR) += *VIEW(uint32_t, MRT_SND_COST_STOP_ADDR);
    } else {
        sound_voice_free(c, voice_addr);
    }
}
PORT(8c0d2460) { sound_voice_exec_stop(c, c->r[4]); }

/* 0x8C0D24C0: execute a queued voice parameter update (volume, pan, pitch) */
static void sound_voice_exec_update(kr_ctx *c, uint32_t voice_addr) {
    ENTER(0x8c0d24c0u);
    FRAME(16);
    *EDIT(uint32_t, voice_addr + 0x38u) = 0u;
    const mrt_snd_voice *v = VIEW(mrt_snd_voice, voice_addr);
    if (v->active_handle != v->handle || v->am[14] == 0u) return;

    uint32_t am_addr = voice_addr + 0x40u;
    c->r[4] = am_addr;
    c->r[5] = v->volume;
    CALL(LIB_AM_SND_SET_VOLUME);
    if (c->r[0] == 0u) {
        b7_snd_voice_queue_stop(c, voice_addr);
        return;
    }

    c->r[4] = am_addr;
    c->r[5] = *VIEW(uint32_t, voice_addr + 0x28u);
    CALL(LIB_AM_SND_SET_PAN);
    if (c->r[0] == 0u) {
        b7_snd_voice_queue_stop(c, voice_addr);
        return;
    }

    uint32_t pitch = *VIEW(uint32_t, voice_addr + 0x2Cu);
    *EDIT(uint32_t, am_addr + 0x20u) = pitch;
    c->r[4] = *VIEW(uint32_t, am_addr + 0x28u);
    c->r[5] = pitch;
    CALL(LIB_AC_DIGI_SET_PITCH);

    *EDIT(uint32_t, MRT_SND_BUDGET_USED_ADDR) += *VIEW(uint32_t, MRT_SND_COST_UPDATE_ADDR);
    mrt_snd_voice *ve = EDIT(mrt_snd_voice, voice_addr);
    ve->active_handle = ve->handle;
}
PORT(8c0d24c0) { sound_voice_exec_update(c, c->r[4]); }

/* 0x8C0D2560: SOUND_VoiceEndCallback(port) — Audio64 voice completion callback */
static uint32_t sound_voice_end_callback(kr_ctx *c, uint32_t port) {
    ENTER(0x8c0d2560u);
    uint32_t off = port << 2;
    uint32_t voice_addr = *VIEW(uint32_t, MRT_SND_PORT_MAP_ADDR + off);
    if (voice_addr != 0u) {
        *EDIT(uint32_t, MRT_SND_PORT_MAP_ADDR + off) = 0u;
        *EDIT(uint32_t, voice_addr + 0x0Cu) = 0u;
    }
    return off;
}
PORT(8c0d2560) { c->r[0] = sound_voice_end_callback(c, c->r[4]); }

/* 0x8C0D25A0: execute a queued voice start (fetch sample, allocate voice, amSoundPlayRaw) */
static void sound_voice_exec_start(kr_ctx *c, uint32_t voice_addr) {
    ENTER(0x8c0d25a0u);
    FRAME(24);
    *EDIT(uint32_t, voice_addr + 0x38u) = 0u;
    if (*VIEW(int32_t, voice_addr + 0x18u) < 0 || *VIEW(uint32_t, voice_addr + 0x3Cu) != 0u) {
        return;
    }

    uint32_t am_addr = voice_addr + 0x40u;
    b7_call_memset(c, am_addr, 0u, 64u);

    c->r[4] = *VIEW(uint32_t, voice_addr + 0x14u);
    c->r[5] = *VIEW(uint32_t, voice_addr + 0x18u);
    c->r[6] = am_addr;
    CALL(LIB_AM_SND_FETCH_SAMPLE);
    if (c->r[0] != 0u) {
        const mrt_snd_voice *v = VIEW(mrt_snd_voice, voice_addr);
        uint32_t *am = EDIT(uint32_t, am_addr);
        am[2] = v->volume;
        am[3] = v->pan;
        am[8] = v->pitch;

        c->r[4] = am_addr;
        CALL(LIB_AM_SND_ALLOC_VOICE);
        if (c->r[0] != 0u) {
            uint32_t port = *VIEW(uint32_t, am_addr + 0x28u);
            if (*VIEW(uint32_t, MRT_SND_PORT_MAP_ADDR + (port << 2)) != 0u) {
                *EDIT(uint32_t, MRT_SND_CONFLICT_VOICE_ADDR) = voice_addr;
            } else {
                if (*VIEW(uint32_t, MRT_SND_DSP_ENABLED_ADDR) != 0u) {
                    c->r[4] = am_addr;
                    c->r[5] = 0u;
                    c->r[6] = *VIEW(uint32_t, voice_addr + 0x34u);
                    CALL(LIB_AM_SND_SET_FX_BUSS);
                }

                *EDIT(uint32_t, voice_addr + 0x0Cu) = 1u;
                *EDIT(uint32_t, am_addr + 0x38u) = 1u;
                port = *VIEW(uint32_t, am_addr + 0x28u);
                *EDIT(uint32_t, MRT_SND_PORT_MAP_ADDR + (port << 2)) = voice_addr;

                uint32_t played;
                ON_STACK(36) {
                    const uint32_t *amv = VIEW(uint32_t, am_addr);
                    uint32_t *sp = EDIT(uint32_t, c->r[15]);
                    sp[0] = amv[1];         /* +0x04 */
                    sp[1] = amv[8];         /* +0x20 */
                    sp[2] = amv[7];         /* +0x1C */
                    sp[3] = CB_VOICE_END;
                    sp[4] = amv[2];         /* +0x08 */
                    sp[5] = 0u;
                    sp[6] = amv[3];         /* +0x0C */
                    sp[7] = 0u;
                    sp[8] = 0u;
                    c->r[4] = amv[10];      /* +0x28 */
                    c->r[5] = amv[9];       /* +0x24 */
                    c->r[6] = amv[13];      /* +0x34 */
                    c->r[7] = amv[0];       /* +0x00 */
                    CALL(LIB_AM_SND_PLAY_RAW);
                    played = c->r[0];
                }

                if (played != 0u) {
                    *EDIT(uint32_t, MRT_SND_BUDGET_USED_ADDR) += *VIEW(uint32_t, MRT_SND_COST_START_ADDR);
                    mrt_snd_voice *ve = EDIT(mrt_snd_voice, voice_addr);
                    ve->active_handle = ve->handle;
                    ve->expire_frame = *VIEW(uint32_t, MRT_VBLANK_COUNT_ADDR) +
                                       *VIEW(uint32_t, MRT_SND_PLAY_TTL_ADDR);
                    return;
                }

                *EDIT(uint32_t, voice_addr + 0x0Cu) = 0u;
                *EDIT(uint32_t, am_addr + 0x38u) = 0u;
                port = *VIEW(uint32_t, am_addr + 0x28u);
                *EDIT(uint32_t, MRT_SND_PORT_MAP_ADDR + (port << 2)) = 0u;
                c->r[4] = am_addr;
                CALL(LIB_AM_SND_RELEASE_VOICE);
            }
        }
    }

    sound_voice_free(c, voice_addr);
    *EDIT(int32_t, voice_addr + 0x18u) = -1;
}
PORT(8c0d25a0) { sound_voice_exec_start(c, c->r[4]); }

/* 0x8C0D2700: invalidate voice handle and queue stop (or free immediately if inactive) */
void b7_snd_voice_queue_stop(kr_ctx *c, uint32_t voice_addr) {
    ENTER(0x8c0d2700u);
    FRAME(12);
    sound_voice_bump_handle(c, voice_addr);
    const mrt_snd_voice *v = VIEW(mrt_snd_voice, voice_addr);
    if (v->active_handle != 0u && v->am[14] != 0u) {
        if (v->list != MRT_SND_STOP_LIST_ADDR) {
            *EDIT(uint32_t, voice_addr + 0x38u) = 1u;
            sound_list_push_tail(c, MRT_SND_STOP_LIST_ADDR, voice_addr);
        }
    } else {
        sound_voice_free(c, voice_addr);
    }
}
PORT(8c0d2700) { b7_snd_voice_queue_stop(c, c->r[4]); }

/* 0x8C0D27C0: test whether a voice is actively playing (and reap if finished) */
uint32_t b7_snd_voice_is_active(kr_ctx *c, uint32_t voice_addr) {
    ENTER(0x8c0d27c0u);
    FRAME(8);
    const mrt_snd_voice *v = VIEW(mrt_snd_voice, voice_addr);
    if (v->is_free == 0u) {
        if (v->am[14] != 0u) return 1u;
        if (v->active_handle != 0u) {
            sound_voice_free(c, voice_addr);
        }
    }
    return 0u;
}
PORT(8c0d27c0) { c->r[0] = b7_snd_voice_is_active(c, c->r[4]); }

/* 0x8C0D2800: configure voice parameters and enqueue onto the start list */
uint32_t b7_snd_voice_queue_start(kr_ctx *c, uint32_t voice_addr, uint32_t bank,
                                  uint32_t entry_idx, uint32_t vol, uint32_t pan,
                                  uint32_t pitch, uint32_t prio, uint32_t fx_level) {
    ENTER(0x8c0d2800u);
    FRAME(28);
    sound_voice_bump_handle(c, voice_addr);
    mrt_snd_voice *v = EDIT(mrt_snd_voice, voice_addr);
    v->bank = bank;
    uint32_t table_ptr = (bank == *VIEW(uint32_t, MRT_SND_MAIN_BANK_ADDR))
                             ? *VIEW(uint32_t, MRT_SND_BANK_TABLE0_ADDR)
                             : *VIEW(uint32_t, MRT_SND_BANK_TABLE1_ADDR);
    v->sample_id = *VIEW(int32_t, table_ptr + entry_idx * 92u + 0x1Cu);
    v->pan = pan;
    v->pitch = pitch;
    v->priority = prio;
    v->fx_level = fx_level;
    v->pending_op = 2u;
    v->volume = vol;

    sound_list_insert_by_priority(c, MRT_SND_START_LIST_ADDR, voice_addr);
    v = EDIT(mrt_snd_voice, voice_addr);
    v->expire_frame = *VIEW(uint32_t, MRT_VBLANK_COUNT_ADDR) +
                      *VIEW(uint32_t, MRT_SND_QUEUE_TTL_ADDR);
    return v->handle;
}
PORT(8c0d2800) {
    const uint32_t *args = VIEW(uint32_t, c->r[15]);
    c->r[0] = b7_snd_voice_queue_start(c, c->r[4], c->r[5], c->r[6], c->r[7],
                                       args[0], args[1], args[2], args[3]);
}

/* 0x8C0D28A0: refresh voice TTL and enqueue onto the update list if idle */
uint32_t b7_snd_voice_queue_update(kr_ctx *c, uint32_t voice_addr) {
    ENTER(0x8c0d28a0u);
    FRAME(12);
    *EDIT(uint32_t, voice_addr + 0x1Cu) = *VIEW(uint32_t, MRT_VBLANK_COUNT_ADDR) +
                                          *VIEW(uint32_t, MRT_SND_UPDATE_TTL_ADDR);
    if (*VIEW(uint32_t, voice_addr + 0x38u) == 0u) {
        *EDIT(uint32_t, voice_addr + 0x38u) = 3u;
        sound_list_insert_by_volume(c, MRT_SND_UPDATE_LIST_ADDR, voice_addr);
    }
    return *VIEW(uint32_t, voice_addr + 0x10u);
}
PORT(8c0d28a0) { c->r[0] = b7_snd_voice_queue_update(c, c->r[4]); }

/* 0x8C0D2900: stop every allocated voice and return how many were active */
uint32_t b7_snd_stop_all_voices(kr_ctx *c) {
    ENTER(0x8c0d2900u);
    FRAME(32);
    uint32_t count = 0u;
    uint32_t voice_addr = MRT_SND_VOICES_ADDR;
    for (uint32_t i = 0u; i < MRT_SND_VOICE_COUNT; i++) {
        if (*VIEW(uint32_t, voice_addr + 0x08u) == 0u) {
            b7_snd_voice_queue_stop(c, voice_addr);
            count++;
        }
        voice_addr += MRT_SND_VOICE_STRIDE;
        if (i + 1u < MRT_SND_VOICE_COUNT) SPEND(11);
    }
    return count;
}
PORT(8c0d2900) { c->r[0] = b7_snd_stop_all_voices(c); }

/* 0x8C0D2960: per-frame voice reaper and budgeted stop/start/update queue pump */
void b7_snd_process_voice_queues(kr_ctx *c) {
    ENTER(0x8c0d2960u);
    FRAME(32);
    uint32_t voice_addr = MRT_SND_VOICES_ADDR;
    for (uint32_t i = 0u; i < MRT_SND_VOICE_COUNT; i++) {
        const mrt_snd_voice *v = VIEW(mrt_snd_voice, voice_addr);
        if (v->active_handle != 0u) {
            if (v->am[14] == 0u) {
                sound_voice_free(c, voice_addr);
            } else if ((v->playing == 0u ||
                        *VIEW(uint32_t, MRT_VBLANK_COUNT_ADDR) > v->expire_frame) &&
                       *VIEW(uint32_t, MRT_SND_HOLD_ACTIVE_ADDR) == 0u) {
                b7_snd_voice_queue_stop(c, voice_addr);
            }
        }
        voice_addr += MRT_SND_VOICE_STRIDE;
        if (i + 1u < MRT_SND_VOICE_COUNT) SPEND(42);
    }

    *EDIT(int32_t, MRT_SND_BUDGET_USED_ADDR) = 0;

    if (0 <= *VIEW(int32_t, MRT_SND_BUDGET_MAX_ADDR) - *VIEW(int32_t, MRT_SND_COST_STOP_ADDR)) {
        for (;;) {
            uint32_t v = sound_list_pop_head(c, MRT_SND_STOP_LIST_ADDR);
            if (v == 0u) break;
            sound_voice_exec_stop(c, v);
            if (*VIEW(int32_t, MRT_SND_BUDGET_USED_ADDR) >
                *VIEW(int32_t, MRT_SND_BUDGET_MAX_ADDR) - *VIEW(int32_t, MRT_SND_COST_STOP_ADDR)) {
                break;
            }
            SPEND(17);
        }
    }

    if (*VIEW(int32_t, MRT_SND_BUDGET_USED_ADDR) <=
        *VIEW(int32_t, MRT_SND_BUDGET_MAX_ADDR) - *VIEW(int32_t, MRT_SND_COST_START_ADDR)) {
        for (;;) {
            uint32_t v = sound_list_pop_head(c, MRT_SND_START_LIST_ADDR);
            if (v == 0u) break;
            sound_voice_exec_start(c, v);
            if (*VIEW(int32_t, MRT_SND_BUDGET_USED_ADDR) >
                *VIEW(int32_t, MRT_SND_BUDGET_MAX_ADDR) - *VIEW(int32_t, MRT_SND_COST_START_ADDR)) {
                break;
            }
            SPEND(17);
        }
    }

    if (*VIEW(int32_t, MRT_SND_BUDGET_USED_ADDR) <=
        *VIEW(int32_t, MRT_SND_BUDGET_MAX_ADDR) - *VIEW(int32_t, MRT_SND_COST_UPDATE_ADDR)) {
        for (;;) {
            uint32_t v = sound_list_pop_head(c, MRT_SND_UPDATE_LIST_ADDR);
            if (v == 0u) break;
            sound_voice_exec_update(c, v);
            if (*VIEW(int32_t, MRT_SND_BUDGET_USED_ADDR) >
                *VIEW(int32_t, MRT_SND_BUDGET_MAX_ADDR) - *VIEW(int32_t, MRT_SND_COST_UPDATE_ADDR)) {
                break;
            }
            SPEND(17);
        }
    }
}
PORT(8c0d2960) { b7_snd_process_voice_queues(c); }

/* 0x8C0D2AE0: spin until the VBlank counter advances */
static void sound_wait_vblank(kr_ctx *c) {
    ENTER(0x8c0d2ae0u);
    uint32_t start = *VIEW(uint32_t, MRT_VBLANK_COUNT_ADDR);
    while (*VIEW(uint32_t, MRT_VBLANK_COUNT_ADDR) == start) {
        IDLE(3);
    }
}
PORT(8c0d2ae0) { sound_wait_vblank(c); }

/* 0x8C0D2B00: drain all active voices across VBlanks */
void b7_snd_drain_all_voices(kr_ctx *c) {
    ENTER(0x8c0d2b00u);
    FRAME(20);
    for (;;) {
        if (b7_snd_stop_all_voices(c) == 0u) break;
        sound_wait_vblank(c);
        b7_snd_process_voice_queues(c);
        SPEND(10);
    }
    sound_wait_vblank(c);
}
PORT(8c0d2b00) { b7_snd_drain_all_voices(c); }

/* 0x8C0D2B80: find a free GD-ROM file descriptor slot (0..31) */
static uint32_t sound_fd_alloc(kr_ctx *c, uint32_t out_idx_addr) {
    ENTER(0x8c0d2b80u);
    for (uint32_t i = 0u; i < MRT_SND_FD_COUNT; i++) {
        if (*VIEW(uint32_t, MRT_SND_FD_TABLE_ADDR + (i << 2)) == 0u) {
            *EDIT(uint32_t, out_idx_addr) = i;
            return 1u;
        }
        if (i + 1u < MRT_SND_FD_COUNT) SPEND(10);
    }
    return 0u;
}
PORT(8c0d2b80) { c->r[0] = sound_fd_alloc(c, c->r[4]); }

/* 0x8C0D2BC0: release a GD-ROM file descriptor slot */
static void sound_fd_free(kr_ctx *c, uint32_t idx) {
    ENTER(0x8c0d2bc0u);
    *EDIT(uint32_t, MRT_SND_FD_TABLE_ADDR + (idx << 2)) = 0u;
}
PORT(8c0d2bc0) { sound_fd_free(c, c->r[4]); }

/* ---- SoundFile GD-ROM I/O & Audio64 callbacks (0x8C0D2CC0..0x8C0D35C0) ----------------------- */

/* 0x8C0D2CC0: SoundFileRewind(fd_idx) */
static uint32_t sound_file_rewind(kr_ctx *c, uint32_t fd_idx) {
    ENTER(0x8c0d2cc0u);
    FRAME(8);
    uint32_t handle = *VIEW(uint32_t, MRT_SND_FD_TABLE_ADDR + (fd_idx << 2));
    if (handle == 0u) {
        call_ac_error_set(c, 101u, STR_REWIND_FD_NULL);
        return 0u;
    }
    c->r[4] = handle;
    c->r[5] = 0u;
    c->r[6] = 0u;
    CALL(LIB_GDFS_SEEK);
    if (c->r[0] == 0u) return 1u;
    call_ac_error_set(c, 201u, STR_REWIND_SEEK_FAIL);
    return 0u;
}
PORT(8c0d2cc0) { c->r[0] = sound_file_rewind(c, c->r[4]); }

/* 0x8C0D2D20: SoundFileRead(fd_idx, buf, size) */
static uint32_t sound_file_read(kr_ctx *c, uint32_t fd_idx, uint32_t buf, uint32_t size) {
    ENTER(0x8c0d2d20u);
    FRAME(2116);
    if (*VIEW(uint32_t, MRT_SND_FD_TABLE_ADDR + (fd_idx << 2)) == 0u) {
        call_ac_error_set(c, 101u, STR_READ_FD_NULL);
        return 0u;
    }
    if (buf == 0u) {
        call_ac_error_set(c, 101u, STR_READ_BUF_NULL);
        return 0u;
    }
    if ((buf & 31u) != 0u) {
        call_ac_error_set(c, 501u, STR_READ_BUF_UNALIGNED);
        return 0u;
    }
    if (size == 0u) {
        call_ac_error_set(c, 103u, STR_READ_SIZE_ZERO);
        return 0u;
    }

    uint32_t full_sectors = b7_call_udivsi3(c, size, 2048u);
    uint32_t rem = size - full_sectors * 2048u;
    uint32_t rounded = rem != 0u ? (size - rem) + 2048u : size;
    uint32_t total_sectors = b7_call_udivsi3(c, rounded, 2048u);

    if (rem == 0u) {
        c->r[4] = *VIEW(uint32_t, MRT_SND_FD_TABLE_ADDR + (fd_idx << 2));
        c->r[5] = total_sectors;
        c->r[6] = buf;
        CALL(LIB_GDFS_READ);
        if (c->r[0] == 0u) return 1u;
        call_ac_error_set(c, 202u, STR_READ_GDFS_FAIL);
        return 0u;
    }

    uint32_t scratch_base = IN_FRAME(0);
    b7_call_memset(c, scratch_base, 0u, rem);
    uint32_t whole = total_sectors - 1u;
    c->r[4] = *VIEW(uint32_t, MRT_SND_FD_TABLE_ADDR + (fd_idx << 2));
    c->r[5] = whole;
    c->r[6] = buf;
    CALL(LIB_GDFS_READ);
    if (c->r[0] != 0u) {
        call_ac_error_set(c, 202u, STR_READ_GDFS_FAIL);
        return 0u;
    }

    uint32_t aligned = scratch_base;
    uint32_t mis = aligned & 31u;
    if (mis != 0u) aligned += 32u - mis;

    c->r[4] = *VIEW(uint32_t, MRT_SND_FD_TABLE_ADDR + (fd_idx << 2));
    c->r[5] = 1u;
    c->r[6] = aligned;
    CALL(LIB_GDFS_READ);
    if (c->r[0] != 0u) {
        call_ac_error_set(c, 202u, STR_READ_GDFS_FAIL);
        return 0u;
    }

    b7_call_memcpy(c, buf + (whole << 11), aligned, rem);
    return 1u;
}
PORT(8c0d2d20) { c->r[0] = sound_file_read(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0D2EC0: SoundFileOpen(filename, out_fd_idx) */
static uint32_t sound_file_open(kr_ctx *c, uint32_t filename, uint32_t out_fd_addr) {
    ENTER(0x8c0d2ec0u);
    FRAME(20);
    if (filename == 0u) {
        call_ac_error_set(c, 101u, STR_OPEN_NAME_NULL);
        return 0u;
    }
    if (out_fd_addr == 0u) {
        call_ac_error_set(c, 101u, STR_OPEN_FD_NULL);
        return 0u;
    }
    uint32_t slot_var = IN_FRAME(0);
    if (sound_fd_alloc(c, slot_var) == 0u) return 0u;

    c->r[4] = filename;
    c->r[5] = 0u;
    CALL(LIB_GDFS_OPEN);
    uint32_t handle = c->r[0];
    uint32_t idx = *VIEW(uint32_t, slot_var);
    *EDIT(uint32_t, MRT_SND_FD_TABLE_ADDR + (idx << 2)) = handle;
    if (handle != 0u) {
        *EDIT(uint32_t, out_fd_addr) = idx;
        return 1u;
    }
    sound_fd_free(c, idx);
    call_ac_error_set(c, 205u, STR_OPEN_NOT_FOUND);
    return 0u;
}
PORT(8c0d2ec0) { c->r[0] = sound_file_open(c, c->r[4], c->r[5]); }

/* 0x8C0D2F60: SoundFileClose(fd_idx) */
static uint32_t sound_file_close(kr_ctx *c, uint32_t fd_idx) {
    ENTER(0x8c0d2f60u);
    FRAME(12);
    uint32_t handle = *VIEW(uint32_t, MRT_SND_FD_TABLE_ADDR + (fd_idx << 2));
    if (handle == 0u) {
        call_ac_error_set(c, 101u, STR_CLOSE_FD_ZERO);
        return 0u;
    }
    c->r[4] = handle;
    CALL(LIB_GDFS_CLOSE);
    sound_fd_free(c, fd_idx);
    return 1u;
}
PORT(8c0d2f60) { c->r[0] = sound_file_close(c, c->r[4]); }

/* 0x8C0D2FE0: SoundFileGetSize(filename, out_size) */
static uint32_t sound_file_get_size(kr_ctx *c, uint32_t filename, uint32_t out_size_addr) {
    ENTER(0x8c0d2fe0u);
    FRAME(24);
    uint32_t size_var = IN_FRAME(0);
    *EDIT(uint32_t, size_var) = 0u;
    if (out_size_addr == 0u) {
        call_ac_error_set(c, 101u, STR_GETSIZE_SIZE_NULL);
        return 0u;
    }
    if (filename == 0u) {
        call_ac_error_set(c, 101u, STR_GETSIZE_NAME_NULL);
        return 0u;
    }
    c->r[4] = filename;
    c->r[5] = 0u;
    CALL(LIB_GDFS_OPEN);
    uint32_t handle = c->r[0];
    if (handle == 0u) {
        call_ac_error_set(c, 205u, STR_GETSIZE_OPEN_FAIL);
        return 0u;
    }
    c->r[4] = handle;
    c->r[5] = size_var;
    CALL(LIB_GDFS_GET_FILE_SIZE);
    uint32_t ok = c->r[0];
    if (ok == 1u) {
        c->r[4] = handle;
        CALL(LIB_GDFS_CLOSE);
        *EDIT(uint32_t, out_size_addr) = *VIEW(uint32_t, size_var);
        return ok;
    }
    call_ac_error_set(c, 203u, STR_GETSIZE_FAIL);
    c->r[4] = handle;
    CALL(LIB_GDFS_CLOSE);
    return 0u;
}
PORT(8c0d2fe0) { c->r[0] = sound_file_get_size(c, c->r[4], c->r[5]); }

/* 0x8C0D3100: SOUND_AmFileIoCallback(filename, fd_ptr, buf, size_ptr, op) */
static uint32_t sound_am_file_io_callback(kr_ctx *c, uint32_t filename, uint32_t fd_ptr,
                                          uint32_t buf, uint32_t size_ptr, uint32_t op) {
    ENTER(0x8c0d3100u);
    FRAME(24);
    uint32_t size_var = IN_FRAME(0);
    uint32_t fd_var = IN_FRAME(4);
    *EDIT(uint32_t, size_var) = 0u;

    uint32_t res;
    switch (op) {
    case 0u:
        res = sound_file_open(c, filename, fd_ptr);
        break;
    case 1u:
        res = sound_file_read(c, *VIEW(uint32_t, fd_ptr), buf, *VIEW(uint32_t, size_ptr));
        break;
    case 2u:
        res = sound_file_close(c, *VIEW(uint32_t, fd_ptr));
        break;
    case 3u:
        res = sound_file_get_size(c, filename, size_ptr);
        break;
    case 4u:
        if (sound_file_get_size(c, filename, size_var) == 0u) return 0u;
        if (sound_file_open(c, filename, fd_var) == 0u) return 0u;
        if (sound_file_read(c, *VIEW(uint32_t, fd_var), buf, *VIEW(uint32_t, size_var)) == 0u) return 0u;
        res = sound_file_close(c, *VIEW(uint32_t, fd_var));
        break;
    case 5u:
        res = sound_file_rewind(c, *VIEW(uint32_t, fd_ptr));
        break;
    default:
        return 0u;
    }
    return res != 0u ? 1u : 0u;
}
PORT(8c0d3100) {
    uint32_t op = *VIEW(uint32_t, c->r[15]);
    c->r[0] = sound_am_file_io_callback(c, c->r[4], c->r[5], c->r[6], c->r[7], op);
}

/* 0x8C0D3200: SOUND_AmStreamIoCallback(filename, fd_ptr, buf, size_ptr, op) */
static uint32_t sound_am_stream_io_callback(kr_ctx *c, uint32_t filename, uint32_t fd_ptr,
                                            uint32_t buf, uint32_t size_ptr, uint32_t op) {
    ENTER(0x8c0d3200u);
    FRAME(8);
    uint32_t res;
    switch (op) {
    case 0u:
        res = sound_file_open(c, filename, fd_ptr);
        break;
    case 1u:
        res = sound_file_read(c, *VIEW(uint32_t, fd_ptr), buf, *VIEW(uint32_t, size_ptr));
        break;
    case 2u:
        res = sound_file_close(c, *VIEW(uint32_t, fd_ptr));
        break;
    case 3u:
        res = sound_file_get_size(c, filename, size_ptr);
        break;
    case 5u:
        res = sound_file_rewind(c, *VIEW(uint32_t, fd_ptr));
        break;
    default:
        return 0u;
    }
    return res != 0u ? 1u : 0u;
}
PORT(8c0d3200) {
    uint32_t op = *VIEW(uint32_t, c->r[15]);
    c->r[0] = sound_am_stream_io_callback(c, c->r[4], c->r[5], c->r[6], c->r[7], op);
}

/* 0x8C0D32A0: SOUND_AcIntAttachCallback(chain_id, handler, prio, arg) */
static uint32_t sound_ac_int_attach_callback(kr_ctx *c, int16_t chain_id, uint32_t handler,
                                             uint32_t prio, uint32_t arg) {
    ENTER(0x8c0d32a0u);
    FRAME(8);
    c->r[4] = (uint32_t)(int32_t)chain_id;
    c->r[5] = handler;
    c->r[6] = prio;
    c->r[7] = arg;
    CALL(LIB_SY_CHAIN_ADD);
    return c->r[0];
}
PORT(8c0d32a0) {
    c->r[0] = sound_ac_int_attach_callback(c, (int16_t)c->r[4], c->r[5], c->r[6], c->r[7]);
}

/* 0x8C0D32C0: SOUND_AcIntReleaseCallback(handle) */
static uint32_t sound_ac_int_release_callback(kr_ctx *c, uint32_t handle) {
    ENTER(0x8c0d32c0u);
    FRAME(8);
    c->r[4] = handle;
    CALL(LIB_SY_CHAIN_DELETE);
    return c->r[0];
}
PORT(8c0d32c0) { c->r[0] = sound_ac_int_release_callback(c, c->r[4]); }

/* 0x8C0D34A0: SOUND_AcDmaTransferCallback(..., op) */
static uint32_t sound_ac_dma_transfer_callback(kr_ctx *c, uint32_t op) {
    ENTER(0x8c0d34a0u);
    FRAME(8);
    uint32_t err = 0u;
    if (op == 7u) {
        CALL(LIB_SY_G2_DMA_RESUME);
        err = c->r[0];
    } else if (op == 8u) {
        CALL(LIB_SY_G2_DMA_SUSPEND);
        err = c->r[0];
    } else if (op == 0u) {
        return 0u;
    }
    return err == 0u ? 1u : 0u;
}
PORT(8c0d34a0) { c->r[0] = sound_ac_dma_transfer_callback(c, c->r[7]); }

/* 0x8C0D3540: SOUND_AmMemAllocCallback(out_raw, out_aligned, size, align) */
static uint32_t sound_am_mem_alloc_callback(kr_ctx *c, uint32_t out_raw, uint32_t out_aligned,
                                            uint32_t size, uint32_t align) {
    ENTER(0x8c0d3540u);
    FRAME(24);
    c->r[4] = (size - 1u) + align;
    CALL(LIB_SY_MALLOC);
    uint32_t raw = c->r[0];
    if (raw == 0u) return 0u;
    uint32_t q = b7_call_udivsi3(c, raw, align);
    *EDIT(uint32_t, out_raw) = raw;
    *EDIT(uint32_t, out_aligned) = q * align + align;
    return 1u;
}
PORT(8c0d3540) {
    c->r[0] = sound_am_mem_alloc_callback(c, c->r[4], c->r[5], c->r[6], c->r[7]);
}

/* 0x8C0D35A0: SOUND_AmMemFreeCallback(ptr) */
static uint32_t sound_am_mem_free_callback(kr_ctx *c, uint32_t ptr) {
    ENTER(0x8c0d35a0u);
    FRAME(8);
    c->r[4] = ptr;
    CALL(LIB_SY_FREE);
    return c->r[0];
}
PORT(8c0d35a0) { c->r[0] = sound_am_mem_free_callback(c, c->r[4]); }

/* 0x8C0D35C0: SOUND_InitAudio64(msg_mode) */
uint32_t b7_snd_init_audio64(kr_ctx *c, uint32_t msg_mode) {
    ENTER(0x8c0d35c0u);
    FRAME(24);
    uint32_t size_var = IN_FRAME(0);
    uint32_t raw_var = IN_FRAME(4);
    uint32_t aligned_var = IN_FRAME(8);
    *EDIT(uint32_t, raw_var) = 0u;
    *EDIT(uint32_t, aligned_var) = 0u;
    *EDIT(uint32_t, size_var) = 0u;

    CALL(LIB_AM_ERROR_GET_LAST);
    *EDIT(uint32_t, MRT_SND_AM_ERROR_PTR_ADDR) = c->r[0];
    CALL(LIB_AC_ERROR_GET_LAST);
    *EDIT(uint32_t, MRT_SND_AC_ERROR_PTR_ADDR) = c->r[0];

    c->r[4] = (msg_mode == 1u) ? 1u : 0u;
    CALL(LIB_AC_INT_SET_MSG_MODE);

    c->r[4] = CB_AM_MEM_ALLOC;
    c->r[5] = CB_AM_MEM_FREE;
    CALL(LIB_AM_MEM_INSTALL_CB);

    c->r[4] = CB_AM_FILE_IO;
    CALL(LIB_AM_FILE_INSTALL_CB);

    c->r[4] = CB_AM_STREAM_IO;
    CALL(LIB_AM_STREAM_INSTALL_IO);

    c->r[4] = 0x0B20u; /* SYD_CDE_AICA_INT */
    CALL(LIB_AC_INT_SET_CHAIN_ID);

    c->r[4] = CB_AC_INT_ATTACH;
    CALL(LIB_AC_INT_INSTALL_ATTACH);

    c->r[4] = CB_AC_INT_RELEASE;
    CALL(LIB_AC_INT_INSTALL_RELEASE);

    c->r[4] = CB_AC_DMA_TRANSFER;
    CALL(LIB_AC_DMA_INSTALL_ALT);
    if (c->r[0] == 0u) return 0u;

    c->r[4] = 1u;
    CALL(LIB_AM_SELECT_DRIVER);
    if (c->r[0] == 0u) return 0u;

    CALL(LIB_AM_GET_DRV_FILENAME);
    c->r[4] = c->r[0];
    c->r[5] = size_var;
    CALL(LIB_AM_FILE_GET_SIZE);
    if (c->r[0] == 0u) return 0u;

    c->r[4] = raw_var;
    c->r[5] = aligned_var;
    c->r[6] = *VIEW(uint32_t, size_var);
    c->r[7] = 32u;
    CALL(LIB_AM_MEM_ALLOC);
    if (c->r[0] == 0u) return 0u;

    c->r[4] = *VIEW(uint32_t, aligned_var);
    c->r[5] = *VIEW(uint32_t, size_var);
    CALL(LIB_AM_INIT);
    if (c->r[0] == 0u) return 0u;

    c->r[4] = *VIEW(uint32_t, raw_var);
    CALL(LIB_AM_MEM_FREE);
    return 1u;
}
PORT(8c0d35c0) { c->r[0] = b7_snd_init_audio64(c, c->r[4]); }

/* ---- Audio64 stream pool & music/jingle playback (0x8C0D3720..0x8C0D41A0) -------------------- */

/* 0x8C0D3720: shut down Audio64 driver */
void b7_snd_shutdown_audio64(kr_ctx *c) {
    ENTER(0x8c0d3720u);
    FRAME(8);
    CALL(LIB_AM_SHUTDOWN);
}
PORT(8c0d3720) { b7_snd_shutdown_audio64(c); }

/* 0x8C0D3740: query whether an Audio64 stream is playing */
static uint32_t sound_stream_playing(kr_ctx *c, uint32_t stream) {
    ENTER(0x8c0d3740u);
    FRAME(8);
    c->r[4] = stream;
    CALL(LIB_AM_STREAM_PLAYING);
    return c->r[0];
}
PORT(8c0d3740) { c->r[0] = sound_stream_playing(c, c->r[4]); }

/* 0x8C0D3760: find pool index (0..3) of a stream struct */
static uint32_t sound_stream_find_index(kr_ctx *c, uint32_t stream, uint32_t out_idx_addr) {
    ENTER(0x8c0d3760u);
    uint32_t addr = MRT_SND_STREAM_POOL_ADDR;
    for (uint32_t i = 0u; i < MRT_SND_STREAM_POOL_COUNT; i++) {
        if (stream == addr) {
            *EDIT(uint32_t, out_idx_addr) = i;
            return 1u;
        }
        addr += MRT_SND_STREAM_POOL_STRIDE;
        if (i + 1u < MRT_SND_STREAM_POOL_COUNT) SPEND(10);
    }
    return 0u;
}
PORT(8c0d3760) { c->r[0] = sound_stream_find_index(c, c->r[4], c->r[5]); }

/* 0x8C0D37A0: allocate a free stream slot from the 4-entry pool */
static uint32_t sound_stream_alloc(kr_ctx *c, uint32_t out_stream_addr) {
    ENTER(0x8c0d37a0u);
    uint32_t addr = MRT_SND_STREAM_POOL_ADDR;
    for (uint32_t i = 0u; i < MRT_SND_STREAM_POOL_COUNT; i++) {
        if (*VIEW(uint32_t, MRT_SND_STREAM_USED_ADDR + (i << 2)) == 0u) {
            *EDIT(uint32_t, out_stream_addr) = addr;
            *EDIT(uint32_t, MRT_SND_STREAM_USED_ADDR + (i << 2)) = 1u;
            return 1u;
        }
        addr += MRT_SND_STREAM_POOL_STRIDE;
        if (i + 1u < MRT_SND_STREAM_POOL_COUNT) SPEND(13);
    }
    return 0u;
}
PORT(8c0d37a0) { c->r[0] = sound_stream_alloc(c, c->r[4]); }

/* 0x8C0D3800: release a stream slot back to the 4-entry pool */
static uint32_t sound_stream_free(kr_ctx *c, uint32_t stream) {
    ENTER(0x8c0d3800u);
    FRAME(16);
    uint32_t idx_var = IN_FRAME(0);
    *EDIT(uint32_t, idx_var) = 0u;
    if (sound_stream_find_index(c, stream, idx_var) == 0u) return 0u;
    uint32_t idx = *VIEW(uint32_t, idx_var);
    *EDIT(uint32_t, MRT_SND_STREAM_USED_ADDR + (idx << 2)) = 0u;
    return 1u;
}
PORT(8c0d3800) { c->r[0] = sound_stream_free(c, c->r[4]); }

/* 0x8C0D3840: register an active stream pointer in the 4-entry active table */
static uint32_t sound_stream_register(kr_ctx *c, uint32_t stream) {
    ENTER(0x8c0d3840u);
    for (uint32_t i = 0u; i < MRT_SND_STREAM_POOL_COUNT; i++) {
        if (*VIEW(uint32_t, MRT_SND_ACTIVE_STREAMS_ADDR + (i << 2)) == 0u) {
            *EDIT(uint32_t, MRT_SND_ACTIVE_STREAMS_ADDR + (i << 2)) = stream;
            return 1u;
        }
        if (i + 1u < MRT_SND_STREAM_POOL_COUNT) SPEND(11);
    }
    return 0u;
}
PORT(8c0d3840) { c->r[0] = sound_stream_register(c, c->r[4]); }

/* 0x8C0D3880: unregister an active stream pointer from the 4-entry active table */
static uint32_t sound_stream_unregister(kr_ctx *c, uint32_t stream) {
    ENTER(0x8c0d3880u);
    for (uint32_t i = 0u; i < MRT_SND_STREAM_POOL_COUNT; i++) {
        if (*VIEW(uint32_t, MRT_SND_ACTIVE_STREAMS_ADDR + (i << 2)) == stream) {
            *EDIT(uint32_t, MRT_SND_ACTIVE_STREAMS_ADDR + (i << 2)) = 0u;
            return 1u;
        }
        if (i + 1u < MRT_SND_STREAM_POOL_COUNT) SPEND(11);
    }
    return 0u;
}
PORT(8c0d3880) { c->r[0] = sound_stream_unregister(c, c->r[4]); }

/* 0x8C0D38C0: pump Audio64 stream stereo service for all active streams */
void b7_snd_stream_update_all(kr_ctx *c) {
    ENTER(0x8c0d38c0u);
    FRAME(24);
    for (uint32_t i = 0u; i < MRT_SND_STREAM_POOL_COUNT; i++) {
        uint32_t stream = *VIEW(uint32_t, MRT_SND_ACTIVE_STREAMS_ADDR + (i << 2));
        if (stream != 0u) {
            c->r[4] = stream;
            CALL(LIB_AM_STREAM_STEREO_UPDATE);
        }
        if (i + 1u < MRT_SND_STREAM_POOL_COUNT) SPEND(8);
    }
    /* Match loop exit `cmp/hi #3, r8` leaving T=1; caller 0x8C0D4FE0 reads SR immediately after. */
    c->t = 1u;
}
PORT(8c0d38c0) { b7_snd_stream_update_all(c); }

/* 0x8C0D3900: stop, close, unregister, and free a file-backed stream */
void b7_snd_stream_close_and_free(kr_ctx *c, uint32_t stream) {
    ENTER(0x8c0d3900u);
    FRAME(16);
    CALL(LIB_AC_G2_WAIT_FIFO);
    if (sound_stream_playing(c, stream) == 1u) {
        c->r[4] = stream;
        CALL(LIB_AM_STREAM_STOP);
    }
    c->r[4] = stream;
    CALL(LIB_AM_STREAM_CLOSE);
    CALL(LIB_AC_G2_WAIT_FIFO);
    if (sound_stream_unregister(c, stream) != 0u) {
        sound_stream_free(c, stream);
    }
}
PORT(8c0d3900) { b7_snd_stream_close_and_free(c, c->r[4]); }

/* 0x8C0D3980: stop, unregister, and free a memory-backed stream */
void b7_snd_stream_stop_and_free(kr_ctx *c, uint32_t stream) {
    ENTER(0x8c0d3980u);
    FRAME(16);
    CALL(LIB_AC_G2_WAIT_FIFO);
    if (sound_stream_playing(c, stream) == 1u) {
        c->r[4] = stream;
        CALL(LIB_AM_STREAM_STOP);
    }
    CALL(LIB_AC_G2_WAIT_FIFO);
    if (sound_stream_unregister(c, stream) != 0u) {
        sound_stream_free(c, stream);
    }
}
PORT(8c0d3980) { b7_snd_stream_stop_and_free(c, c->r[4]); }

/* 0x8C0D3A00: set Audio64 stream chunk size */
void b7_snd_stream_set_chunk(kr_ctx *c, uint32_t chunk) {
    ENTER(0x8c0d3a00u);
    *EDIT(uint32_t, MRT_SND_STREAM_CHUNK_ADDR) = chunk;
}
PORT(8c0d3a00) { b7_snd_stream_set_chunk(c, c->r[4]); }

/* 0x8C0D3A20: allocate, open, prime, and register a file-backed Audio64 stream */
uint32_t b7_snd_stream_open_file(kr_ctx *c, uint32_t filename, uint32_t vol, uint32_t pan,
                                 uint32_t ram_buf, uint32_t aica_buf, uint32_t user_cb) {
    ENTER(0x8c0d3a20u);
    FRAME(40);
    uint32_t idx_var = IN_FRAME(0);
    uint32_t stream_var = IN_FRAME(4);
    *EDIT(uint32_t, stream_var) = 0u;
    *EDIT(uint32_t, idx_var) = 0u;

    if (sound_stream_alloc(c, stream_var) == 0u) return 0u;
    uint32_t stream = *VIEW(uint32_t, stream_var);

    if (sound_stream_find_index(c, stream, idx_var) == 0u) {
        sound_stream_free(c, stream);
        return 0u;
    }
    uint32_t play_buf = *VIEW(uint32_t, MRT_SND_STREAM_PLAY_ADDR + (*VIEW(uint32_t, idx_var) << 2));

    c->r[4] = stream;
    c->r[5] = filename;
    CALL(LIB_AM_STREAM_INIT);
    if (c->r[0] == 0u) {
        sound_stream_free(c, stream);
        return 0u;
    }

    uint32_t chunk = *VIEW(uint32_t, MRT_SND_STREAM_CHUNK_ADDR);
    c->r[4] = stream;
    c->r[5] = chunk + chunk;
    c->r[6] = chunk;
    CALL(LIB_AM_STREAM_SET_BUFSIZES);
    if (c->r[0] == 0u) {
        sound_stream_free(c, stream);
        return 0u;
    }

    b7_snd_update(c);

    c->r[4] = stream;
    CALL(LIB_AM_STREAM_OPEN_DISPATCH);
    if (c->r[0] == 0u) {
        sound_stream_free(c, stream);
        return 0u;
    }

    c->r[4] = stream;
    c->r[5] = ram_buf;
    c->r[6] = aica_buf;
    CALL(LIB_AM_STREAM_SET_BUFS);
    if (c->r[0] == 0u) {
        c->r[4] = stream;
        CALL(LIB_AM_STREAM_CLOSE);
        sound_stream_free(c, stream);
        return 0u;
    }

    c->r[4] = stream;
    CALL(LIB_AM_STREAM_ALLOC_VOICES);
    if (c->r[0] == 0u) {
        c->r[4] = stream;
        CALL(LIB_AM_STREAM_CLOSE);
        sound_stream_free(c, stream);
        return 0u;
    }

    if (user_cb != 0u) {
        c->r[4] = stream;
        c->r[5] = user_cb;
        CALL(LIB_AM_STREAM_SET_USER_CB);
        if (c->r[0] == 0u) goto fail_release;
    }

    c->r[4] = stream;
    CALL(LIB_AM_STREAM_PRIME);
    if (c->r[0] == 0u) goto fail_release;

    c->r[4] = stream;
    c->r[5] = play_buf;
    CALL(LIB_AM_STREAM_SET_PLAYBUF);
    if (c->r[0] == 0u) goto fail_release;

    c->r[4] = stream;
    c->r[5] = vol & 0xFFu;
    c->r[6] = 0u;
    CALL(LIB_AM_STREAM_SET_VOL);

    c->r[4] = stream;
    c->r[5] = pan & 0xFFu;
    c->r[6] = 0u;
    CALL(LIB_AM_STREAM_SET_PAN);

    if (sound_stream_register(c, stream) == 0u) goto fail_release;
    return stream;

fail_release:
    c->r[4] = stream;
    CALL(LIB_AM_STREAM_CLOSE);
    c->r[4] = stream;
    CALL(LIB_AM_STREAM_REL_VOICES);
    sound_stream_free(c, stream);
    return 0u;
}
PORT(8c0d3a20) {
    const uint32_t *args = VIEW(uint32_t, c->r[15]);
    c->r[0] = b7_snd_stream_open_file(c, c->r[4], c->r[5], c->r[6], c->r[7], args[0], args[1]);
}

/* 0x8C0D3BA0: allocate, initialize, prime, and register a memory-buffer Audio64 stream */
uint32_t b7_snd_stream_open_buf(kr_ctx *c, uint32_t ram_buf, uint32_t size, uint32_t aica_buf,
                                uint32_t vol, uint32_t pan, uint32_t rate, uint32_t bits,
                                uint32_t channels, uint32_t user_cb) {
    ENTER(0x8c0d3ba0u);
    FRAME(40);
    uint32_t idx_var = IN_FRAME(0);
    uint32_t stream_var = IN_FRAME(4);
    *EDIT(uint32_t, stream_var) = 0u;
    *EDIT(uint32_t, idx_var) = 0u;

    if (sound_stream_alloc(c, stream_var) == 0u) return 0u;
    uint32_t stream = *VIEW(uint32_t, stream_var);

    if (sound_stream_find_index(c, stream, idx_var) == 0u) {
        sound_stream_free(c, stream);
        return 0u;
    }
    uint32_t play_buf = *VIEW(uint32_t, MRT_SND_STREAM_PLAY_ADDR + (*VIEW(uint32_t, idx_var) << 2));

    uint32_t init_ok;
    ON_STACK(8) {
        uint32_t *sp = EDIT(uint32_t, c->r[15]);
        sp[0] = bits;
        sp[1] = channels;
        c->r[4] = stream;
        c->r[5] = ram_buf;
        c->r[6] = size;
        c->r[7] = rate;
        CALL(LIB_AM_STREAM_INIT_BUF);
        init_ok = c->r[0];
    }
    if (init_ok == 0u) {
        sound_stream_free(c, stream);
        return 0u;
    }

    c->r[4] = stream;
    c->r[5] = size;
    c->r[6] = *VIEW(uint32_t, MRT_SND_STREAM_CHUNK_ADDR);
    CALL(LIB_AM_STREAM_SET_BUFSIZES);
    if (c->r[0] == 0u) {
        sound_stream_free(c, stream);
        return 0u;
    }

    c->r[4] = stream;
    CALL(LIB_AM_STREAM_OPEN_DISPATCH);
    if (c->r[0] == 0u) {
        sound_stream_free(c, stream);
        return 0u;
    }

    c->r[4] = stream;
    c->r[5] = ram_buf;
    c->r[6] = aica_buf;
    CALL(LIB_AM_STREAM_SET_BUFS);
    if (c->r[0] == 0u) {
        sound_stream_free(c, stream);
        return 0u;
    }

    c->r[4] = stream;
    CALL(LIB_AM_STREAM_ALLOC_VOICES);
    if (c->r[0] == 0u) {
        sound_stream_free(c, stream);
        return 0u;
    }

    if (user_cb != 0u) {
        c->r[4] = stream;
        c->r[5] = user_cb;
        CALL(LIB_AM_STREAM_SET_USER_CB);
        if (c->r[0] == 0u) goto fail_release;
    }

    c->r[4] = stream;
    CALL(LIB_AM_STREAM_PRIME);
    if (c->r[0] == 0u) goto fail_release;

    c->r[4] = stream;
    c->r[5] = play_buf;
    CALL(LIB_AM_STREAM_SET_PLAYBUF);
    if (c->r[0] == 0u) goto fail_release;

    c->r[4] = stream;
    c->r[5] = vol & 0xFFu;
    c->r[6] = 0u;
    CALL(LIB_AM_STREAM_SET_VOL);

    c->r[4] = stream;
    c->r[5] = pan & 0xFFu;
    c->r[6] = 0u;
    CALL(LIB_AM_STREAM_SET_PAN);

    if (sound_stream_register(c, stream) == 0u) goto fail_release;
    return stream;

fail_release:
    c->r[4] = stream;
    CALL(LIB_AM_STREAM_REL_VOICES);
    sound_stream_free(c, stream);
    return 0u;
}
PORT(8c0d3ba0) {
    const uint32_t *args = VIEW(uint32_t, c->r[15]);
    c->r[0] = b7_snd_stream_open_buf(c, c->r[4], c->r[5], c->r[6], c->r[7],
                                     args[0], args[1], args[2], args[3], args[4]);
}

/* 0x8C0D3D20: apply stereo/mono pan and start an Audio64 stream */
void b7_snd_stream_start_with_pan(kr_ctx *c, uint32_t stream) {
    ENTER(0x8c0d3d20u);
    FRAME(12);
    c->r[4] = stream;
    c->r[5] = (*VIEW(uint32_t, MRT_SND_STEREO_MODE_ADDR) == 0u) ? 127u : 64u;
    c->r[6] = 0u;
    CALL(LIB_AM_STREAM_SET_PAN);
    c->r[4] = stream;
    CALL(LIB_AM_STREAM_START);
}
PORT(8c0d3d20) { b7_snd_stream_start_with_pan(c, c->r[4]); }

/* Helper shared by 0x8C0D3D80, 0x8C0D3DC0, 0x8C0D3FA0 */
static uint32_t stream_rewind_and_restart(kr_ctx *c, uint32_t slot_stream_addr) {
    c->r[4] = *VIEW(uint32_t, slot_stream_addr);
    CALL(LIB_AM_STREAM_REWIND);
    c->r[4] = *VIEW(uint32_t, slot_stream_addr);
    CALL(LIB_AM_STREAM_PRIME);
    c->r[4] = *VIEW(uint32_t, slot_stream_addr);
    CALL(LIB_AM_STREAM_START);
    return c->r[0];
}

/* 0x8C0D3D80: loop callback for PCM slot 0 (smallloop.pcm) */
static uint32_t sound_stream_cb_loop0(kr_ctx *c) {
    ENTER(0x8c0d3d80u);
    FRAME(12);
    return stream_rewind_and_restart(c, MRT_SND_PCM_SLOTS_ADDR + 0u * MRT_SND_PCM_SLOT_STRIDE + 0x0Cu);
}
PORT(8c0d3d80) { c->r[0] = sound_stream_cb_loop0(c); }

/* 0x8C0D3DC0: loop callback for PCM slot 3 (goldloop.pcm) */
static uint32_t sound_stream_cb_loop3(kr_ctx *c) {
    ENTER(0x8c0d3dc0u);
    FRAME(12);
    return stream_rewind_and_restart(c, MRT_SND_PCM_SLOTS_ADDR + 3u * MRT_SND_PCM_SLOT_STRIDE + 0x0Cu);
}
PORT(8c0d3dc0) { c->r[0] = sound_stream_cb_loop3(c); }

/* 0x8C0D3E00: transition callback from gold.pcm (slot 1) -> goldloop.pcm (slot 3) */
static uint32_t sound_stream_cb_gold_next(kr_ctx *c) {
    ENTER(0x8c0d3e00u);
    FRAME(28);
    const float scale72 = b7_bits_to_float(0x3F3851ECu);
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    float music_scale = *VIEW(float, MRT_SND_MUSIC_SCALE_ADDR);
    float f_mus = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MUSIC_VOL));
    uint32_t v1 = b7_call_fixunssfsi(c, (f_mus * scale72) * music_scale);

    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    float f_master = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MASTER_VOL)) / 127.0f;
    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    float f_mus2 = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MUSIC_VOL));
    int32_t v2 = kr_ftrc_f(((f_master * f_mus2) * scale72) * music_scale);
    uint32_t vol = b7_snd_log_volume(c, v1, (uint32_t)v2);

    CALL(LIB_AC_G2_WAIT_FIFO);
    uint32_t slot1_stream = *VIEW(uint32_t, MRT_SND_PCM_SLOTS_ADDR + 1u * MRT_SND_PCM_SLOT_STRIDE + 0x0Cu);
    if (slot1_stream != 0u) {
        b7_snd_stream_stop_and_free(c, slot1_stream);
        *EDIT(uint32_t, MRT_SND_PCM_SLOTS_ADDR + 1u * MRT_SND_PCM_SLOT_STRIDE + 0x0Cu) = 0u;
    }
    uint32_t slot3_addr = MRT_SND_PCM_SLOTS_ADDR + 3u * MRT_SND_PCM_SLOT_STRIDE;
    b7_snd_stream_stop_and_free(c, *VIEW(uint32_t, slot3_addr + 0x0Cu));

    uint32_t s;
    ON_STACK(20) {
        const mrt_pcm_slot *sl = VIEW(mrt_pcm_slot, slot3_addr);
        s = b7_snd_stream_open_buf(c, sl->ram_buf, sl->size, sl->aica_buf,
                                   127u, 64u, 0x5622u, 16u, 1u, 0u);
    }
    *EDIT(uint32_t, slot3_addr + 0x0Cu) = s;

    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    c->r[4] = s;
    c->r[5] = (*VIEW(int16_t, gt + GT_OFF_GAME_MODE) == 6) ? 0u : (vol & 0xFFu);
    c->r[6] = 0u;
    CALL(LIB_AM_STREAM_SET_VOL);

    b7_snd_stream_start_with_pan(c, *VIEW(uint32_t, slot3_addr + 0x0Cu));

    c->r[4] = *VIEW(uint32_t, slot3_addr + 0x0Cu);
    c->r[5] = CB_STREAM_LOOP_3;
    CALL(LIB_AM_STREAM_SET_USER_CB);
    return c->r[0];
}
PORT(8c0d3e00) { c->r[0] = sound_stream_cb_gold_next(c); }

/* 0x8C0D3FA0: loop callback for PCM slot 4 (silverloop.pcm) */
static uint32_t sound_stream_cb_loop4(kr_ctx *c) {
    ENTER(0x8c0d3fa0u);
    FRAME(12);
    return stream_rewind_and_restart(c, MRT_SND_PCM_SLOTS_ADDR + 4u * MRT_SND_PCM_SLOT_STRIDE + 0x0Cu);
}
PORT(8c0d3fa0) { c->r[0] = sound_stream_cb_loop4(c); }

/* 0x8C0D3FE0: transition callback from silver.pcm (slot 2) -> silverloop.pcm (slot 4) */
static uint32_t sound_stream_cb_silver_next(kr_ctx *c) {
    ENTER(0x8c0d3fe0u);
    FRAME(28);
    const float scale72 = b7_bits_to_float(0x3F3851ECu);
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    float music_scale = *VIEW(float, MRT_SND_MUSIC_SCALE_ADDR);
    float f_mus = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MUSIC_VOL));
    uint32_t v1 = b7_call_fixunssfsi(c, (f_mus * scale72) * music_scale);

    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    float f_master = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MASTER_VOL)) / 127.0f;
    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    float f_mus2 = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MUSIC_VOL));
    int32_t v2 = kr_ftrc_f(((f_master * f_mus2) * scale72) * music_scale);
    uint32_t vol = b7_snd_log_volume(c, v1, (uint32_t)v2);

    uint32_t slot2_stream = *VIEW(uint32_t, MRT_SND_PCM_SLOTS_ADDR + 2u * MRT_SND_PCM_SLOT_STRIDE + 0x0Cu);
    if (slot2_stream != 0u) {
        b7_snd_stream_stop_and_free(c, slot2_stream);
        *EDIT(uint32_t, MRT_SND_PCM_SLOTS_ADDR + 2u * MRT_SND_PCM_SLOT_STRIDE + 0x0Cu) = 0u;
    }
    uint32_t slot4_addr = MRT_SND_PCM_SLOTS_ADDR + 4u * MRT_SND_PCM_SLOT_STRIDE;
    b7_snd_stream_stop_and_free(c, *VIEW(uint32_t, slot4_addr + 0x0Cu));

    uint32_t s;
    ON_STACK(20) {
        const mrt_pcm_slot *sl = VIEW(mrt_pcm_slot, slot4_addr);
        s = b7_snd_stream_open_buf(c, sl->ram_buf, sl->size, sl->aica_buf,
                                   127u, 64u, 0x5622u, 16u, 1u, 0u);
    }
    *EDIT(uint32_t, slot4_addr + 0x0Cu) = s;

    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    c->r[4] = s;
    c->r[5] = (*VIEW(int16_t, gt + GT_OFF_GAME_MODE) == 6) ? 0u : (vol & 0xFFu);
    c->r[6] = 0u;
    CALL(LIB_AM_STREAM_SET_VOL);

    b7_snd_stream_start_with_pan(c, *VIEW(uint32_t, slot4_addr + 0x0Cu));

    c->r[4] = *VIEW(uint32_t, slot4_addr + 0x0Cu);
    c->r[5] = CB_STREAM_LOOP_4;
    CALL(LIB_AM_STREAM_SET_USER_CB);
    return c->r[0];
}
PORT(8c0d3fe0) { c->r[0] = sound_stream_cb_silver_next(c); }

/* 0x8C0D4160: SOUND_StreamUserCallback — stop PCM slot 5 (intro22.pcm) on completion */
static uint32_t sound_stream_cb_stop5(kr_ctx *c) {
    ENTER(0x8c0d4160u);
    FRAME(8);
    uint32_t s = *VIEW(uint32_t, MRT_SND_PCM_SLOTS_ADDR + 5u * MRT_SND_PCM_SLOT_STRIDE + 0x0Cu);
    b7_snd_stream_stop_and_free(c, s);
    return c->r[0];
}
PORT(8c0d4160) { c->r[0] = sound_stream_cb_stop5(c); }

/* 0x8C0D41A0: start playback of preloaded PCM stream slot 0..9 */
static void sound_play_pcm_slot(kr_ctx *c, uint32_t slot_idx) {
    ENTER(0x8c0d41a0u);
    FRAME(40);
    const float scale72 = b7_bits_to_float(0x3F3851ECu);
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    float music_scale = *VIEW(float, MRT_SND_MUSIC_SCALE_ADDR);
    float f_mus = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MUSIC_VOL));
    int32_t v1 = kr_ftrc_f((f_mus * scale72) * music_scale);

    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    float f_master = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MASTER_VOL)) / 127.0f;
    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    float f_mus2 = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MUSIC_VOL));
    int32_t v2 = kr_ftrc_f(f_master * ((f_mus2 * scale72) * music_scale));
    uint32_t vol = b7_snd_log_volume(c, (uint32_t)v1, (uint32_t)v2);

    b7_snd_stream_set_chunk(c, 0x10000u);
    CALL(LIB_AC_G2_WAIT_FIFO);

    uint32_t slot_addr = MRT_SND_PCM_SLOTS_ADDR + slot_idx * MRT_SND_PCM_SLOT_STRIDE;
    c->r[4] = *VIEW(uint32_t, slot_addr + 0x0Cu);
    CALL(LIB_AM_STREAM_PLAYING);
    if (c->r[0] != 0u) {
        c->r[4] = *VIEW(uint32_t, slot_addr + 0x0Cu);
        CALL(LIB_AM_STREAM_STOP);
    }

    CALL(LIB_AC_G2_WAIT_FIFO);
    uint32_t s;
    ON_STACK(20) {
        const mrt_pcm_slot *sl = VIEW(mrt_pcm_slot, slot_addr);
        s = b7_snd_stream_open_buf(c, sl->ram_buf, sl->size, sl->aica_buf,
                                   127u, 64u, 0x5622u, 16u, 1u, 0u);
    }
    *EDIT(uint32_t, slot_addr + 0x0Cu) = s;

    c->r[4] = s;
    c->r[5] = vol & 0xFFu;
    c->r[6] = 0u;
    CALL(LIB_AM_STREAM_SET_VOL);

    if (slot_idx == 0u) {
        c->r[4] = *VIEW(uint32_t, MRT_SND_PCM_SLOTS_ADDR + 0u * MRT_SND_PCM_SLOT_STRIDE + 0x0Cu);
        c->r[5] = CB_STREAM_LOOP_0;
        CALL(LIB_AM_STREAM_SET_USER_CB);
    } else if (slot_idx == 1u) {
        c->r[4] = *VIEW(uint32_t, MRT_SND_PCM_SLOTS_ADDR + 1u * MRT_SND_PCM_SLOT_STRIDE + 0x0Cu);
        c->r[5] = CB_STREAM_NEXT_1;
        CALL(LIB_AM_STREAM_SET_USER_CB);
    } else if (slot_idx == 2u) {
        c->r[4] = *VIEW(uint32_t, MRT_SND_PCM_SLOTS_ADDR + 2u * MRT_SND_PCM_SLOT_STRIDE + 0x0Cu);
        c->r[5] = CB_STREAM_NEXT_2;
        CALL(LIB_AM_STREAM_SET_USER_CB);
    } else if (slot_idx == 5u) {
        c->r[4] = *VIEW(uint32_t, MRT_SND_PCM_SLOTS_ADDR + 5u * MRT_SND_PCM_SLOT_STRIDE + 0x0Cu);
        c->r[5] = CB_STREAM_STOP_5;
        CALL(LIB_AM_STREAM_SET_USER_CB);
    }

    b7_snd_stream_start_with_pan(c, *VIEW(uint32_t, slot_addr + 0x0Cu));

    c->r[4] = *VIEW(uint32_t, slot_addr + 0x0Cu);
    c->r[5] = (*VIEW(uint32_t, MRT_SND_STEREO_MODE_ADDR) == 0u) ? 127u : 64u;
    c->r[6] = 0u;
    CALL(LIB_AM_STREAM_SET_PAN);
}
PORT(8c0d41a0) { sound_play_pcm_slot(c, c->r[4]); }
