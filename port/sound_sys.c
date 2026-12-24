/* OpenMagicalRacingTour's port: high-level sound system, bank/stream loaders, mixer, and 3D SFX.
 *
 * Covers PCM/KAT/SNC bank loading, stereo/mono pan routing, logarithmic volume mixing,
 * per-frame sound update, voice stealing, commentary streams, CDDA control, ambient sound
 * channels, and 3D spatialized SFX (0x8C0D4480..0x8C0D8B00).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "b7_sound.h"

/* Rodata asset filenames and paths in 1ST_READ.BIN */
#define STR_PCM_SMALLLOOP       0x8C11CDD0u
#define STR_PCM_GOLD            0x8C11CDE0u
#define STR_PCM_SILVER          0x8C11CDECu
#define STR_PCM_GOLDLOOP        0x8C11CDF8u
#define STR_PCM_SILVERLOOP      0x8C11CE08u
#define STR_PCM_INTRO22         0x8C11CE18u
#define STR_PCM_JMC027          0x8C11CE24u
#define STR_DIR_ROOT            0x8C11CE30u /* "\\" */
#define STR_PCM_JMC031          0x8C11CE34u
#define STR_PCM_JMC032          0x8C11CE40u
#define STR_PCM_JMC033          0x8C11CE4Cu
#define STR_PCM_JMC034          0x8C11CE58u
#define STR_PCM_JMC035          0x8C11CE64u
#define STR_KAT_AMDSP           0x8C11CE70u
#define STR_KAT_GENERAL         0x8C11CE7Cu
#define STR_SNC_GENERAL         0x8C11CE88u
#define STR_EXT_KAT             0x8C11CE94u /* ".kat" */
#define STR_EXT_SNC             0x8C11CE9Cu /* ".snc" */
#define STR_MAIN01              0x8C11CEA4u /* "main01" */
#define STR_VOICE_CUE_PREFIX    0x8C11CEACu /* "USJMC" */
#define STR_ASSERT_SND_FILE     0x8C11CEB4u

#define CB_VOICE_STREAM_DONE    0x8C0D53E0u
#define FN_PLAY_CDDA_TRACK      0x8C0D66E0u

/* ---- Stream & bank loading helpers (0x8C0D4480..0x8C0D4FA4) ---------------------------------- */

/* 0x8C0D4480: allocate streaming buffers (32 KB AICA + 64 KB RAM) for voice commentary */
static void sound_alloc_voice_stream_bufs(kr_ctx *c, uint32_t out_ram_addr,
                                          uint32_t out_size_addr, uint32_t out_aica_addr) {
    ENTER(0x8c0d4480u);
    FRAME(24);
    b7_snd_stream_set_chunk(c, 0x8000u);
    *EDIT(uint32_t, out_size_addr) = 0x10000u;

    uint32_t ok;
    ON_STACK(4) {
        *EDIT(uint32_t, c->r[15]) = 0u;
        c->r[4] = out_aica_addr;
        c->r[5] = 0x8000u;
        c->r[6] = 32u;
        c->r[7] = 2u;
        CALL(LIB_AM_HEAP_ALLOC);
        ok = c->r[0];
    }
    if (ok != 0u) {
        c->r[4] = *VIEW(uint32_t, out_size_addr);
        CALL(LIB_SY_MALLOC);
        *EDIT(uint32_t, out_ram_addr) = c->r[0];
    }
}
PORT(8c0d4480) { sound_alloc_voice_stream_bufs(c, c->r[5], c->r[6], c->r[7]); }

/* 0x8C0D4500: load a PCM file into 32 KB-aligned RAM and allocate a 64 KB AICA stream buffer */
static void sound_load_pcm_file(kr_ctx *c, uint32_t filename, uint32_t out_ram_addr,
                                uint32_t out_size_addr, uint32_t out_aica_addr) {
    ENTER(0x8c0d4500u);
    FRAME(40);
    b7_snd_stream_set_chunk(c, 0x10000u);
    c->r[4] = filename;
    c->r[5] = out_size_addr;
    CALL(LIB_AM_FILE_GET_SIZE);
    if (c->r[0] == 0u) return;

    uint32_t sz = *VIEW(uint32_t, out_size_addr);
    uint32_t q = b7_call_udivsi3(c, sz, 0x8000u);
    uint32_t rem = sz - q * 0x8000u;
    if (rem != 0u) {
        sz += 0x8000u - rem;
        *EDIT(uint32_t, out_size_addr) = sz;
    }

    c->r[4] = *VIEW(uint32_t, out_size_addr);
    CALL(LIB_SY_MALLOC);
    uint32_t ram = c->r[0];
    *EDIT(uint32_t, out_ram_addr) = ram;
    if (ram == 0u) return;

    b7_call_memset(c, ram, 0u, *VIEW(uint32_t, out_size_addr));

    c->r[4] = filename;
    c->r[5] = *VIEW(uint32_t, out_ram_addr);
    CALL(LIB_AM_FILE_LOAD);
    if (c->r[0] == 0u) return;

    ON_STACK(4) {
        *EDIT(uint32_t, c->r[15]) = 0u;
        c->r[4] = out_aica_addr;
        c->r[5] = 0x10000u;
        c->r[6] = 32u;
        c->r[7] = 2u;
        CALL(LIB_AM_HEAP_ALLOC);
    }
}
PORT(8c0d4500) { sound_load_pcm_file(c, c->r[4], c->r[5], c->r[6], c->r[7]); }

/* 0x8C0D45E0: allocate a 64 KB AICA stream buffer for a preloaded PCM slot */
static void sound_alloc_pcm_aica_buf(kr_ctx *c, uint32_t out_aica_addr) {
    ENTER(0x8c0d45e0u);
    FRAME(16);
    b7_snd_stream_set_chunk(c, 0x10000u);
    ON_STACK(4) {
        *EDIT(uint32_t, c->r[15]) = 0u;
        c->r[4] = out_aica_addr;
        c->r[5] = 0x10000u;
        c->r[6] = 32u;
        c->r[7] = 2u;
        CALL(LIB_AM_HEAP_ALLOC);
    }
}
PORT(8c0d45e0) { sound_alloc_pcm_aica_buf(c, c->r[7]); }

/* 0x8C0D4640: preload resident menu/trophy/intro PCM streams (slots 0..6) */
static void sound_preload_pcm_streams(kr_ctx *c) {
    ENTER(0x8c0d4640u);
    FRAME(32);
    c->r[4] = 0x186A0u;
    CALL(LIB_SY_MALLOC);
    *EDIT(uint32_t, MRT_SND_TMP_ALLOC_ADDR) = c->r[0];

    c->r[4] = 1u;
    CALL(LIB_SY_MALLOC);
    *EDIT(uint32_t, MRT_SND_DUMMY_ALLOC_ADDR) = c->r[0];

    static const uint32_t files[6] = {
        STR_PCM_SMALLLOOP, STR_PCM_GOLD, STR_PCM_SILVER,
        STR_PCM_GOLDLOOP, STR_PCM_SILVERLOOP, STR_PCM_INTRO22
    };
    ON_STACK(12) {
        for (uint32_t i = 0u; i < 6u; i++) {
            uint32_t base = MRT_SND_PCM_SLOTS_ADDR + i * MRT_SND_PCM_SLOT_STRIDE;
            sound_load_pcm_file(c, files[i], base, base + 4u, base + 8u);
        }

        CALL(FN_GET_LANGUAGE);
        uint32_t lang = c->r[0];
        c->r[4] = *VIEW(uint32_t, MRT_SND_LANG_DIRS_ADDR + (lang << 2));
        CALL(LIB_GDFS_CHANGE_DIR);

        uint32_t slot6 = MRT_SND_PCM_SLOTS_ADDR + 6u * MRT_SND_PCM_SLOT_STRIDE;
        sound_load_pcm_file(c, STR_PCM_JMC027, slot6, slot6 + 4u, slot6 + 8u);

        c->r[4] = STR_DIR_ROOT;
        CALL(LIB_GDFS_CHANGE_DIR);
    }

    uint32_t tmp = *VIEW(uint32_t, MRT_SND_TMP_ALLOC_ADDR);
    if (tmp != 0u) {
        c->r[4] = tmp;
        CALL(LIB_SY_FREE);
    }
    *EDIT(uint32_t, MRT_SND_TMP_ALLOC_ADDR) = 0u;
}
PORT(8c0d4640) { sound_preload_pcm_streams(c); }

/* 0x8C0D4920: free dynamic voice PCM slot 7 */
static void sound_free_slot7(kr_ctx *c) {
    ENTER(0x8c0d4920u);
    FRAME(12);
    uint32_t slot7 = MRT_SND_PCM_SLOTS_ADDR + 7u * MRT_SND_PCM_SLOT_STRIDE;
    uint32_t ram = *VIEW(uint32_t, slot7 + 0x00u);
    if (ram != 0u) {
        c->r[4] = ram;
        CALL(LIB_SY_FREE);
        *EDIT(uint32_t, slot7 + 0x00u) = 0u;
    }
    uint32_t aica = *VIEW(uint32_t, slot7 + 0x08u);
    if (aica != 0u) {
        c->r[4] = aica;
        CALL(LIB_AM_HEAP_FREE);
        *EDIT(uint32_t, slot7 + 0x08u) = 0u;
    }
    uint32_t stream = *VIEW(uint32_t, slot7 + 0x0Cu);
    if (stream != 0u) {
        b7_snd_stream_stop_and_free(c, stream);
        *EDIT(uint32_t, slot7 + 0x0Cu) = 0u;
    }
    *EDIT(uint32_t, slot7 + 0x04u) = 0u;
}
PORT(8c0d4920) { sound_free_slot7(c); }

/* 0x8C0D47C0: load a localized PCM clip into slot 7 */
static void sound_load_slot7_localized(kr_ctx *c, uint32_t filename) {
    ENTER(0x8c0d47c0u);
    FRAME(20);
    sound_free_slot7(c);

    CALL(FN_GET_LANGUAGE);
    c->r[4] = *VIEW(uint32_t, MRT_SND_LANG_DIRS_ADDR + (c->r[0] << 2));
    CALL(LIB_GDFS_CHANGE_DIR);

    uint32_t slot7 = MRT_SND_PCM_SLOTS_ADDR + 7u * MRT_SND_PCM_SLOT_STRIDE;
    ON_STACK(12) {
        sound_load_pcm_file(c, filename, slot7, slot7 + 4u, slot7 + 8u);
        c->r[4] = STR_DIR_ROOT;
        CALL(LIB_GDFS_CHANGE_DIR);
    }
}
PORT(8c0d47c0) { sound_load_slot7_localized(c, c->r[4]); }

/* 0x8C0D4840: load one of 5 random localized Jiminy victory clips (jmc031..035) into slot 7 */
static void sound_load_slot7_random_victory(kr_ctx *c) {
    ENTER(0x8c0d4840u);
    FRAME(44);
    static const uint32_t clips[5] = {
        STR_PCM_JMC031, STR_PCM_JMC032, STR_PCM_JMC033, STR_PCM_JMC034, STR_PCM_JMC035
    };
    sound_free_slot7(c);

    CALL(FN_GET_LANGUAGE);
    c->r[4] = *VIEW(uint32_t, MRT_SND_LANG_DIRS_ADDR + (c->r[0] << 2));
    CALL(LIB_GDFS_CHANGE_DIR);

    CALL(FN_MRT_RAND);
    int32_t r = (int32_t)c->r[0];
    int32_t pick = r - (r / 5) * 5;

    uint32_t slot7 = MRT_SND_PCM_SLOTS_ADDR + 7u * MRT_SND_PCM_SLOT_STRIDE;
    ON_STACK(12) {
        sound_load_pcm_file(c, clips[pick], slot7, slot7 + 4u, slot7 + 8u);
        c->r[4] = STR_DIR_ROOT;
        CALL(LIB_GDFS_CHANGE_DIR);
    }
}
PORT(8c0d4840) { sound_load_slot7_random_victory(c); }

/* 0x8C0D4980: reallocate AICA stream buffers for resident PCM slots 0..4 */
static void sound_realloc_pcm_aica_bufs(kr_ctx *c) {
    ENTER(0x8c0d4980u);
    FRAME(28);
    ON_STACK(12) {
        for (uint32_t i = 0u; i < 5u; i++) {
            uint32_t base = MRT_SND_PCM_SLOTS_ADDR + i * MRT_SND_PCM_SLOT_STRIDE;
            sound_alloc_pcm_aica_buf(c, base + 8u);
        }
    }
}
PORT(8c0d4980) { sound_realloc_pcm_aica_bufs(c); }

/* 0x8C0D4A60: free all 10 PCM stream slots (RAM, AICA, and active stream handles) */
static void sound_free_all_pcm_slots(kr_ctx *c) {
    ENTER(0x8c0d4a60u);
    FRAME(32);
    uint32_t slot = MRT_SND_PCM_SLOTS_ADDR;
    for (uint32_t i = 0u; i < MRT_SND_PCM_SLOT_COUNT; i++) {
        uint32_t ram = *VIEW(uint32_t, slot + 0x00u);
        if (ram != 0u) {
            c->r[4] = ram;
            CALL(LIB_SY_FREE);
            *EDIT(uint32_t, slot + 0x00u) = 0u;
        }
        uint32_t aica = *VIEW(uint32_t, slot + 0x08u);
        if (aica != 0u) {
            c->r[4] = aica;
            CALL(LIB_AM_HEAP_FREE);
            *EDIT(uint32_t, slot + 0x08u) = 0u;
        }
        uint32_t stream = *VIEW(uint32_t, slot + 0x0Cu);
        if (stream != 0u) {
            CALL(LIB_AC_G2_WAIT_FIFO);
            b7_snd_stream_stop_and_free(c, stream);
            *EDIT(uint32_t, slot + 0x0Cu) = 0u;
        }
        *EDIT(uint32_t, slot + 0x04u) = 0u;
        slot += MRT_SND_PCM_SLOT_STRIDE;
        if (i + 1u < MRT_SND_PCM_SLOT_COUNT) SPEND(35);
    }
}
PORT(8c0d4a60) { sound_free_all_pcm_slots(c); }

/* 0x8C0D4B80: stop all 10 PCM streams without freeing their buffers */
static void sound_stop_all_pcm_streams(kr_ctx *c) {
    ENTER(0x8c0d4b80u);
    FRAME(32);
    *EDIT(uint32_t, MRT_SND_STREAMS_LIVE_ADDR) = 0u;
    uint32_t slot = MRT_SND_PCM_SLOTS_ADDR;
    for (uint32_t i = 0u; i < MRT_SND_PCM_SLOT_COUNT; i++) {
        uint32_t stream = *VIEW(uint32_t, slot + 0x0Cu);
        if (stream != 0u) {
            CALL(LIB_AC_G2_WAIT_FIFO);
            b7_snd_stream_stop_and_free(c, stream);
            *EDIT(uint32_t, slot + 0x0Cu) = 0u;
        }
        slot += MRT_SND_PCM_SLOT_STRIDE;
        if (i + 1u < MRT_SND_PCM_SLOT_COUNT) SPEND(13);
    }
}
PORT(8c0d4b80) { sound_stop_all_pcm_streams(c); }

/* 0x8C0D4C00: query stereo mode flag (0=mono, 1=stereo) */
static uint32_t sound_get_stereo_mode(kr_ctx *c) {
    ENTER(0x8c0d4c00u);
    return *VIEW(uint32_t, MRT_SND_STEREO_MODE_ADDR);
}
PORT(8c0d4c00) { c->r[0] = sound_get_stereo_mode(c); }

/* 0x8C0D4C20: set stereo/mono mode and update CDDA + stream pan */
static void sound_set_stereo_mode(kr_ctx *c, uint32_t stereo) {
    ENTER(0x8c0d4c20u);
    FRAME(32);
    *EDIT(uint32_t, MRT_SND_STEREO_MODE_ADDR) = stereo;
    if (stereo == 0u) {
        c->r[4] = 0u;
        c->r[5] = 0u;
        CALL(LIB_AC_CD_SET_PAN);

        uint32_t slot = MRT_SND_PCM_SLOTS_ADDR;
        for (uint32_t i = 0u; i < MRT_SND_PCM_SLOT_COUNT; i++) {
            uint32_t stream = *VIEW(uint32_t, slot + 0x0Cu);
            if (stream != 0u) {
                CALL(LIB_AC_G2_WAIT_FIFO);
                c->r[4] = stream;
                c->r[5] = 127u;
                c->r[6] = 0u;
                CALL(LIB_AM_STREAM_SET_PAN);
            }
            slot += MRT_SND_PCM_SLOT_STRIDE;
            if (i + 1u < MRT_SND_PCM_SLOT_COUNT) SPEND(14);
        }

        uint32_t vs = *VIEW(uint32_t, MRT_SND_VSTREAM_HDL_ADDR);
        if (vs != 0u) {
            c->r[4] = vs;
            c->r[5] = 127u;
            c->r[6] = 0u;
            CALL(LIB_AM_STREAM_SET_PAN);
            c->r[4] = *VIEW(uint32_t, MRT_SND_VSTREAM_HDL_ADDR);
            c->r[5] = 127u;
            c->r[6] = 1u;
            CALL(LIB_AM_STREAM_SET_PAN);
        }
    } else {
        uint32_t slot = MRT_SND_PCM_SLOTS_ADDR;
        for (uint32_t i = 0u; i < MRT_SND_PCM_SLOT_COUNT; i++) {
            uint32_t stream = *VIEW(uint32_t, slot + 0x0Cu);
            if (stream != 0u) {
                CALL(LIB_AC_G2_WAIT_FIFO);
                c->r[4] = stream;
                c->r[5] = 64u;
                c->r[6] = 0u;
                CALL(LIB_AM_STREAM_SET_PAN);
            }
            slot += MRT_SND_PCM_SLOT_STRIDE;
            if (i + 1u < MRT_SND_PCM_SLOT_COUNT) SPEND(14);
        }

        c->r[4] = 0u;
        c->r[5] = 127u;
        CALL(LIB_AC_CD_SET_PAN);

        uint32_t vs = *VIEW(uint32_t, MRT_SND_VSTREAM_HDL_ADDR);
        if (vs != 0u) {
            c->r[4] = vs;
            c->r[5] = 64u;
            c->r[6] = 0u;
            CALL(LIB_AM_STREAM_SET_PAN);
            c->r[4] = *VIEW(uint32_t, MRT_SND_VSTREAM_HDL_ADDR);
            c->r[5] = 64u;
            c->r[6] = 1u;
            CALL(LIB_AM_STREAM_SET_PAN);
        }
    }
}
PORT(8c0d4c20) { sound_set_stereo_mode(c, c->r[4]); }

/* 0x8C0D4D20: load a .kat sound bank from disc and transfer to AICA RAM */
static void sound_load_kat_bank(kr_ctx *c, uint32_t filename, uint32_t out_aica_addr, uint32_t heap_kind) {
    ENTER(0x8c0d4d20u);
    FRAME(32);
    uint32_t size_var = IN_FRAME(0);
    *EDIT(uint32_t, size_var) = 0u;

    c->r[4] = filename;
    c->r[5] = size_var;
    CALL(LIB_AM_BANK_GET_SIZE);
    if (c->r[0] == 0u) return;

    c->r[4] = *VIEW(uint32_t, size_var);
    CALL(LIB_SY_MALLOC);
    uint32_t tmp = c->r[0];
    if (tmp == 0u) return;

    c->r[4] = filename;
    c->r[5] = tmp;
    CALL(LIB_AM_BANK_LOAD);
    if (c->r[0] == 0u) return;

    uint32_t alloc_ok;
    ON_STACK(4) {
        *EDIT(uint32_t, c->r[15]) = 0u;
        c->r[4] = out_aica_addr;
        c->r[5] = *VIEW(uint32_t, size_var);
        c->r[6] = 32u;
        c->r[7] = (heap_kind == 0u) ? 1u : 2u;
        CALL(LIB_AM_HEAP_ALLOC);
        alloc_ok = c->r[0];
    }
    if (alloc_ok == 0u) return;

    c->r[4] = *VIEW(uint32_t, out_aica_addr);
    c->r[5] = tmp;
    c->r[6] = *VIEW(uint32_t, size_var);
    CALL(LIB_AM_BANK_TRANSFER);
    if (c->r[0] != 0u) {
        c->r[4] = tmp;
        CALL(LIB_SY_FREE);
    } else {
        c->r[4] = *VIEW(uint32_t, out_aica_addr);
        CALL(LIB_AM_HEAP_FREE);
        *EDIT(uint32_t, out_aica_addr) = 0u;
    }
}
PORT(8c0d4d20) { sound_load_kat_bank(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0D4E00: logarithmic volume combiner: min(127, (log10(v1+1)/2.1072) * ((log10(v2+1)/2.1072) * 127)) */
uint32_t b7_snd_log_volume(kr_ctx *c, uint32_t v1, uint32_t v2) {
    ENTER(0x8c0d4e00u);
    FRAME(20);
    const float log128 = b7_bits_to_float(0x4006DC5Du);

    kr_setf(c, 4, b7_u32_to_float(v1) + 1.0f);
    CALL(LIB_LOG10F);
    float l1 = kr_f(c, 0);

    kr_setf(c, 4, b7_u32_to_float(v2) + 1.0f);
    CALL(LIB_LOG10F);
    float l2 = kr_f(c, 0);

    float res = (l1 / log128) * ((l2 / log128) * 127.0f);
    if (res > 127.0f) res = 127.0f;
    return b7_call_fixunssfsi(c, res);
}
PORT(8c0d4e00) { c->r[0] = b7_snd_log_volume(c, c->r[4], c->r[5]); }

/* 0x8C0D4EA0: fetch DSP program bank and output mixer bank */
static void sound_init_dsp_banks(kr_ctx *c, uint32_t bank, uint32_t prog_idx, uint32_t out_idx) {
    ENTER(0x8c0d4ea0u);
    FRAME(16);
    c->r[4] = bank;
    c->r[5] = prog_idx;
    c->r[6] = out_idx;
    CALL(LIB_AM_DSP_FETCH_PROG);
    if (c->r[0] == 0u) return;
    c->r[4] = bank;
    c->r[5] = out_idx;
    CALL(LIB_AM_DSP_FETCH_OUT);
}
PORT(8c0d4ea0) { sound_init_dsp_banks(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0D4F00: SOUND_LoadSNC(filename, dst) — read 12 sectors of .snc metadata */
static void sound_load_snc(kr_ctx *c, uint32_t filename, uint32_t dst) {
    ENTER(0x8c0d4f00u);
    FRAME(16);
    c->r[4] = filename;
    c->r[5] = 0u;
    CALL(LIB_GDFS_OPEN);
    uint32_t fd = c->r[0];
    c->r[4] = fd;
    c->r[5] = 12u;
    c->r[6] = dst;
    CALL(LIB_GDFS_READ);
    c->r[4] = fd;
    CALL(LIB_GDFS_CLOSE);
}
PORT(8c0d4f00) { sound_load_snc(c, c->r[4], c->r[5]); }

/* 0x8C0D4F60: SOUND_LoadDspBank() — load amdsp.kat and general.kat/.snc if not yet loaded */
static void sound_load_dsp_bank(kr_ctx *c) {
    ENTER(0x8c0d4f60u);
    FRAME(12);
    if (*VIEW(uint32_t, MRT_SND_DSP_BANK_ADDR) == 0u) {
        sound_load_kat_bank(c, STR_KAT_AMDSP, MRT_SND_DSP_BANK_ADDR, 0u);
        sound_init_dsp_banks(c, *VIEW(uint32_t, MRT_SND_DSP_BANK_ADDR), 5u, 4u);
    }
    if (*VIEW(uint32_t, MRT_SND_GEN_BANK_ADDR) == 0u) {
        sound_load_kat_bank(c, STR_KAT_GENERAL, MRT_SND_GEN_BANK_ADDR, 0u);
        sound_load_snc(c, STR_SNC_GENERAL, MRT_SND_GEN_SNC_ADDR);
    }
}
PORT(8c0d4f60) { sound_load_dsp_bank(c); }

/* ---- Per-frame mixer, voice stealing, and voice commentary streams (0x8C0D4FE0..0x8C0D56A0) -- */

/* 0x8C0D4FE0: per-frame sound update (stream/CDDA volume mixing, stream service, voice queues) */
void b7_snd_update(kr_ctx *c) {
    ENTER(0x8c0d4fe0u);
    FRAME(36);
    /* Mask interrupts (IMASK=15) while updating stream/CDDA mixer state */
    kr_set_sr(c, kr_get_sr(c) | 0xF0u);

    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    if (*VIEW(int16_t, gt + GT_OFF_GAME_MODE) != 6) {
        const float scale72 = b7_bits_to_float(0x3F3851ECu);
        uint32_t slot = MRT_SND_PCM_SLOTS_ADDR;
        for (uint32_t i = 0u; i < MRT_SND_PCM_SLOT_COUNT; i++) {
            uint32_t stream = *VIEW(uint32_t, slot + 0x0Cu);
            if (stream != 0u) {
                uint32_t vol = 0u;
                gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
                if (*VIEW(int16_t, gt + GT_OFF_GAME_MODE) != 6) {
                    if ((i - 6u) > 1u) {
                        float music_scale = *VIEW(float, MRT_SND_MUSIC_SCALE_ADDR);
                        float f_mus = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MUSIC_VOL));
                        int32_t v1 = kr_ftrc_f((f_mus * scale72) * music_scale);
                        gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
                        float f_master = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MASTER_VOL)) / 127.0f;
                        gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
                        float f_mus2 = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MUSIC_VOL));
                        int32_t v2 = kr_ftrc_f(f_master * ((f_mus2 * scale72) * music_scale));
                        vol = b7_snd_log_volume(c, (uint32_t)v1, (uint32_t)v2);
                    } else {
                        float f_vox = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_VOICE_VOL));
                        int32_t v1 = kr_ftrc_f(f_vox * scale72);
                        gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
                        float f_master = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MASTER_VOL)) / 127.0f;
                        gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
                        float f_vox2 = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_VOICE_VOL));
                        int32_t v2 = kr_ftrc_f(f_master * (f_vox2 * scale72));
                        vol = b7_snd_log_volume(c, (uint32_t)v1, (uint32_t)v2);
                    }
                }
                CALL(LIB_AC_G2_WAIT_FIFO);
                c->r[4] = *VIEW(uint32_t, slot + 0x0Cu);
                c->r[5] = vol & 0xFFu;
                c->r[6] = 0u;
                CALL(LIB_AM_STREAM_SET_VOL);
            }
            slot += MRT_SND_PCM_SLOT_STRIDE;
            if (i + 1u < MRT_SND_PCM_SLOT_COUNT) SPEND(193);
        }

        gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        float music_scale = *VIEW(float, MRT_SND_MUSIC_SCALE_ADDR);
        float f_mus = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MUSIC_VOL));
        int32_t v1 = kr_ftrc_f((f_mus * scale72) * music_scale);
        gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        float f_master = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MASTER_VOL)) / 127.0f;
        gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        float f_mus2 = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MUSIC_VOL));
        int32_t v2 = kr_ftrc_f(f_master * ((f_mus2 * scale72) * music_scale));
        uint32_t cd_vol = b7_snd_log_volume(c, (uint32_t)v1, (uint32_t)v2);
        c->r[4] = cd_vol;
        c->r[5] = cd_vol;
        CALL(LIB_AC_CD_SET_VOLUME);
    }

    b7_snd_stream_update_all(c);

    /* Match original SH-4 SR restore quirk: (sr & ~0xF0) | (sr << 4) after b7_snd_stream_update_all */
    uint32_t cur_sr = kr_get_sr(c);
    kr_set_sr(c, (cur_sr & 0xFFFFFF0Fu) | (cur_sr << 4));

    b7_snd_process_voice_queues(c);

    if (*VIEW(uint32_t, MRT_SND_FLUSH_FLAG_ADDR) != 0u) {
        *EDIT(uint32_t, MRT_SND_FLUSH_FLAG_ADDR) = 0u;
    }
}
PORT(8c0d4fe0) { b7_snd_update(c); }

/* 0x8C0D52E0: allocate (or steal lowest-priority) voice and queue sample playback */
static uint32_t sound_play_voice_slot(kr_ctx *c, uint32_t bank, uint32_t entry_idx, uint32_t vol,
                                      uint32_t pan, uint32_t pitch, uint32_t prio, uint32_t fx_level) {
    ENTER(0x8c0d52e0u);
    FRAME(32);
    if (*VIEW(uint32_t, MRT_SND_STEREO_MODE_ADDR) == 0u) {
        pan = 127u;
    }
    uint32_t voice = b7_snd_voice_alloc(c);
    if (voice == 0u) {
        uint32_t best_prio = 0x7FFFFFFFu;
        uint32_t addr = MRT_SND_VOICES_ADDR;
        for (uint32_t i = 0u; i < 44u; i++) {
            if (*VIEW(uint32_t, addr + 0x08u) == 0u && *VIEW(uint32_t, addr + 0x3Cu) == 0u) {
                uint32_t cur_prio = *VIEW(uint32_t, addr + 0x30u);
                if (cur_prio < best_prio && prio > cur_prio) {
                    voice = addr;
                    best_prio = cur_prio;
                }
            }
            addr += 128u;
            if (i + 1u < 44u) SPEND(17);
        }
    }
    if (voice == 0u) return 0u;

    uint32_t handle;
    ON_STACK(16) {
        handle = b7_snd_voice_queue_start(c, voice, bank, entry_idx, vol, pan, pitch, prio, fx_level);
    }
    return handle;
}
PORT(8c0d52e0) {
    const uint32_t *args = VIEW(uint32_t, c->r[15]);
    c->r[0] = sound_play_voice_slot(c, c->r[4], c->r[5], c->r[6], c->r[7],
                                    args[0], args[1], args[2]);
}

/* 0x8C0D53E0: voice commentary stream completion callback — free buffers and resume CDDA */
static uint32_t sound_voice_stream_done_cb(kr_ctx *c) {
    ENTER(0x8c0d53e0u);
    FRAME(20);
    CALL(LIB_AC_G2_WAIT_FIFO);
    uint32_t stream = *VIEW(uint32_t, MRT_SND_VSTREAM_HDL_ADDR);
    if (stream != 0u) {
        b7_snd_stream_close_and_free(c, stream);
    }
    CALL(LIB_AC_G2_WAIT_FIFO);
    uint32_t ram = *VIEW(uint32_t, MRT_SND_VSTREAM_RAM_ADDR);
    if (ram != 0u) {
        c->r[4] = ram;
        CALL(LIB_SY_FREE);
    }
    uint32_t aica = *VIEW(uint32_t, MRT_SND_VSTREAM_AICA_ADDR);
    if (aica != 0u) {
        c->r[4] = aica;
        CALL(LIB_AM_HEAP_FREE);
    }
    *EDIT(uint32_t, MRT_SND_VSTREAM_AICA_ADDR) = 0u;
    *EDIT(uint32_t, MRT_SND_VSTREAM_RAM_ADDR) = 0u;
    *EDIT(uint32_t, MRT_SND_VSTREAM_HDL_ADDR) = 0u;

    c->r[4] = *VIEW(uint32_t, MRT_MUSIC_TRACK_ADDR);
    CALL(FN_PLAY_CDDA_TRACK);
    return c->r[0];
}
PORT(8c0d53e0) { c->r[0] = sound_voice_stream_done_cb(c); }

/* 0x8C0D54A0: start a localized streaming voice commentary clip by index */
static void sound_play_voice_stream(kr_ctx *c, uint32_t clip_idx) {
    ENTER(0x8c0d54a0u);
    FRAME(36);
    CALL(LIB_AC_G2_WAIT_FIFO);

    const float scale72 = b7_bits_to_float(0x3F3851ECu);
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    float f_vox = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_VOICE_VOL));
    int32_t v1 = kr_ftrc_f(f_vox * scale72);
    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    float f_master = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MASTER_VOL)) / 127.0f;
    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    float f_vox2 = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_VOICE_VOL));
    int32_t v2 = kr_ftrc_f(f_master * (f_vox2 * scale72));
    uint32_t vol = b7_snd_log_volume(c, (uint32_t)v1, (uint32_t)v2);

    if (*VIEW(uint32_t, MRT_SND_VOICE_STREAM_EN) == 0u) return;

    c->r[4] = *VIEW(uint32_t, MRT_SND_VSTREAM_HDL_ADDR);
    CALL(LIB_AM_STREAM_PLAYING);
    if (c->r[0] != 0u) return;

    CALL(LIB_AC_G2_WAIT_FIFO);
    uint32_t prev = *VIEW(uint32_t, MRT_SND_VSTREAM_HDL_ADDR);
    if (prev != 0u) {
        b7_snd_stream_close_and_free(c, prev);
    }

    CALL(LIB_AC_G2_WAIT_FIFO);
    b7_snd_update(c);

    CALL(FN_GET_LANGUAGE);
    c->r[4] = *VIEW(uint32_t, MRT_SND_LANG_DIRS_ADDR + (c->r[0] << 2));
    CALL(LIB_GDFS_CHANGE_DIR);

    sound_alloc_voice_stream_bufs(c, MRT_SND_VSTREAM_RAM_ADDR,
                                  MRT_SND_VSTREAM_SIZE_ADDR, MRT_SND_VSTREAM_AICA_ADDR);
    b7_snd_update(c);

    uint32_t filename = *VIEW(uint32_t, MRT_SND_VOICE_FILES_ADDR + (clip_idx << 2));
    uint32_t stream;
    ON_STACK(12) {
        stream = b7_snd_stream_open_file(c, filename, vol, 64u,
                                         *VIEW(uint32_t, MRT_SND_VSTREAM_RAM_ADDR),
                                         *VIEW(uint32_t, MRT_SND_VSTREAM_AICA_ADDR), 0u);
    }
    *EDIT(uint32_t, MRT_SND_VSTREAM_HDL_ADDR) = stream;

    c->r[4] = stream;
    c->r[5] = CB_VOICE_STREAM_DONE;
    CALL(LIB_AM_STREAM_SET_USER_CB);

    c->r[4] = *VIEW(uint32_t, MRT_SND_VSTREAM_HDL_ADDR);
    c->r[5] = vol & 0xFFu;
    c->r[6] = 0u;
    CALL(LIB_AM_STREAM_SET_VOL);

    b7_snd_stream_set_chunk(c, 0x8000u);
    b7_snd_stream_start_with_pan(c, *VIEW(uint32_t, MRT_SND_VSTREAM_HDL_ADDR));

    c->r[4] = STR_DIR_ROOT;
    CALL(LIB_GDFS_CHANGE_DIR);
}
PORT(8c0d54a0) { sound_play_voice_stream(c, c->r[4]); }

/* 0x8C0D56A0: stop and free any active voice commentary stream */
static void sound_stop_voice_stream(kr_ctx *c) {
    ENTER(0x8c0d56a0u);
    FRAME(24);
    *EDIT(uint32_t, MRT_SND_CDDA_ACTIVE_ADDR) = 0u;
    CALL(LIB_AC_G2_WAIT_FIFO);
    uint32_t stream = *VIEW(uint32_t, MRT_SND_VSTREAM_HDL_ADDR);
    if (stream != 0u) {
        b7_snd_stream_close_and_free(c, stream);
    }
    CALL(LIB_AC_G2_WAIT_FIFO);
    uint32_t ram = *VIEW(uint32_t, MRT_SND_VSTREAM_RAM_ADDR);
    if (ram != 0u) {
        c->r[4] = ram;
        CALL(LIB_SY_FREE);
    }
    uint32_t aica = *VIEW(uint32_t, MRT_SND_VSTREAM_AICA_ADDR);
    if (aica != 0u) {
        c->r[4] = aica;
        CALL(LIB_AM_HEAP_FREE);
    }
    *EDIT(uint32_t, MRT_SND_VSTREAM_AICA_ADDR) = 0u;
    *EDIT(uint32_t, MRT_SND_VSTREAM_RAM_ADDR) = 0u;
    *EDIT(uint32_t, MRT_SND_VSTREAM_HDL_ADDR) = 0u;
}
PORT(8c0d56a0) { sound_stop_voice_stream(c); }

/* ---- Forward declarations for Batch 3 sound system & 3D SFX ---------------------------------- */

static void     sound_stop_all(kr_ctx *c);
static void     sound_wrapper_stop_all(kr_ctx *c);
static void     sound_set_music_volume(kr_ctx *c, uint32_t vol);
static void     sound_mute_music_and_cdda(kr_ctx *c);
static void     sound_pause_cdda(kr_ctx *c);
static void     sound_continue_cdda(kr_ctx *c);
static void     sound_amb_chan_free(kr_ctx *c, int32_t idx);
static uint32_t sound_amb_chan_get(kr_ctx *c, int32_t idx);
static uint32_t sound_play_3d(kr_ctx *c, uint32_t pos_addr, uint32_t sfx_id,
                              int32_t pitch, int32_t vol, int32_t max_dist);
static uint32_t sound_update_3d(kr_ctx *c, uint32_t pos_addr, uint32_t handle,
                                int32_t pitch, int32_t vol, int32_t max_dist);

/* ---- System init/shutdown, level banks, SFX & CDDA control (0x8C0D5740..0x8C0D6D60) ---------- */

/* 0x8C0D5740: disable music flag and CDDA active flag */
static void sound_disable_music(kr_ctx *c) {
    ENTER(0x8c0d5740u);
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    *EDIT(uint8_t, gt + GT_OFF_MUSIC_EN) = 0u;
    *EDIT(uint32_t, MRT_SND_CDDA_ACTIVE_ADDR) = 0u;
}
PORT(8c0d5740) { sound_disable_music(c); }

/* 0x8C0D5780: disable music and stop any active voice commentary stream */
static void sound_disable_music_and_stop_vstream(kr_ctx *c) {
    ENTER(0x8c0d5780u);
    FRAME(8);
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    *EDIT(uint8_t, gt + GT_OFF_MUSIC_EN) = 0u;
    *EDIT(uint32_t, MRT_SND_CDDA_ACTIVE_ADDR) = 0u;
    sound_stop_voice_stream(c);
}
PORT(8c0d5780) { sound_disable_music_and_stop_vstream(c); }

/* 0x8C0D57E0: initialize Audio64, sound mode from Dreamcast flash cfg, voice pool, and PCM slots */
static void sound_init(kr_ctx *c) {
    ENTER(0x8c0d57e0u);
    FRAME(24);
    uint32_t mode_var = IN_FRAME(0);

    b7_snd_init_audio64(c, 0u);

    if (*VIEW(uint32_t, MRT_SND_CFG_INITED_ADDR) == 0u) {
        c->r[4] = 0x4000u;
        CALL(LIB_SY_MALLOC);
        uint32_t cfg_buf = c->r[0];

        c->r[4] = cfg_buf;
        CALL(LIB_SY_CFG_INIT);

        c->r[4] = mode_var;
        CALL(LIB_SY_CFG_GET_SOUND_MODE);

        uint32_t sound_mode = *VIEW(uint32_t, mode_var);
        sound_set_stereo_mode(c, (sound_mode == 1u) ? 0u : 1u);

        CALL(LIB_SY_CFG_EXIT);
        c->r[4] = cfg_buf;
        CALL(LIB_SY_FREE);

        *EDIT(uint32_t, MRT_SND_CFG_INITED_ADDR) = 1u;
        uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        *EDIT(uint32_t, gt + GT_OFF_SFX_VOL) = 100u;
        *EDIT(uint32_t, gt + GT_OFF_VOICE_VOL) = 80u;
        sound_set_music_volume(c, 60u);
        gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        *EDIT(uint32_t, gt + GT_OFF_MASTER_VOL) = 127u;
    }

    b7_snd_voice_pool_init(c);

    uint32_t slot = MRT_SND_PCM_SLOTS_ADDR;
    for (uint32_t i = 0u; i < MRT_SND_PCM_SLOT_COUNT; i++) {
        *EDIT(uint32_t, slot + 0x00u) = 0u;
        *EDIT(uint32_t, slot + 0x04u) = 0u;
        *EDIT(uint32_t, slot + 0x08u) = 0u;
        *EDIT(uint32_t, slot + 0x0Cu) = 0u;
        slot += MRT_SND_PCM_SLOT_STRIDE;
        if (i + 1u < MRT_SND_PCM_SLOT_COUNT) SPEND(11);
    }

    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    *EDIT(uint8_t, gt + GT_OFF_SFX_EN) = 1u;
    *EDIT(uint8_t, gt + GT_OFF_MUSIC_EN) = 1u;
    *EDIT(uint8_t, gt + GT_OFF_VOICE_EN) = 1u;

    *EDIT(uint32_t, MRT_SND_GEN_BANK_ADDR) = 0u;
    *EDIT(uint32_t, MRT_SND_DSP_BANK_ADDR) = 0u;
    *EDIT(uint32_t, MRT_SND_STREAMS_LIVE_ADDR) = 1u;
    sound_preload_pcm_streams(c);
}
PORT(8c0d57e0) { sound_init(c); }

/* 0x8C0D59E0: stop all audio, free PCM stream buffers, and shut down Audio64 */
static void sound_shutdown(kr_ctx *c) {
    ENTER(0x8c0d59e0u);
    FRAME(8);
    sound_wrapper_stop_all(c);
    sound_free_all_pcm_slots(c);
    b7_snd_shutdown_audio64(c);
}
PORT(8c0d59e0) { sound_shutdown(c); }

/* 0x8C0D5A20: SOUND_LoadLevelBank(base_name) — load <name>.kat and <name>.snc */
static void sound_load_level_bank(kr_ctx *c, uint32_t base_name) {
    ENTER(0x8c0d5a20u);
    FRAME(536);
    uint32_t kat_name = IN_FRAME(0);
    uint32_t snc_name = IN_FRAME(256);

    c->r[4] = kat_name;
    c->r[5] = base_name;
    CALL(LIB_STRCPY);
    c->r[4] = kat_name;
    c->r[5] = STR_EXT_KAT;
    CALL(LIB_STRCAT);

    c->r[4] = snc_name;
    c->r[5] = base_name;
    CALL(LIB_STRCPY);
    c->r[4] = snc_name;
    c->r[5] = STR_EXT_SNC;
    CALL(LIB_STRCAT);

    sound_stop_all(c);
    b7_snd_drain_all_voices(c);

    uint32_t cur_bank = *VIEW(uint32_t, MRT_SND_MAIN_BANK_ADDR);
    if (cur_bank != 0u) {
        c->r[4] = cur_bank;
        CALL(LIB_AM_HEAP_FREE);
        *EDIT(uint32_t, MRT_SND_MAIN_BANK_ADDR) = 0u;
    }

    sound_load_dsp_bank(c);

    c->r[4] = STR_MAIN01;
    c->r[5] = base_name;
    CALL(LIB_STRCMP);
    if (c->r[0] == 0u) {
        CALL(FN_GET_LANGUAGE);
        c->r[4] = *VIEW(uint32_t, MRT_SND_LANG_DIRS_ADDR + (c->r[0] << 2));
        CALL(LIB_GDFS_CHANGE_DIR);
        sound_load_kat_bank(c, kat_name, MRT_SND_MAIN_BANK_ADDR, 0u);
        c->r[4] = STR_DIR_ROOT;
        CALL(LIB_GDFS_CHANGE_DIR);
    } else {
        sound_load_kat_bank(c, kat_name, MRT_SND_MAIN_BANK_ADDR, 0u);
    }

    sound_load_snc(c, snc_name, MRT_SND_LEVEL_SNC_ADDR);
}
PORT(8c0d5a20) { sound_load_level_bank(c, c->r[4]); }

/* 0x8C0D5B40: enable sound effects */
static void sound_enable_sfx(kr_ctx *c) {
    ENTER(0x8c0d5b40u);
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    *EDIT(uint8_t, gt + GT_OFF_SFX_EN) = 1u;
    *EDIT(uint32_t, MRT_SND_SFX_ENABLED_ADDR) = 1u;
}
PORT(8c0d5b40) { sound_enable_sfx(c); }

/* 0x8C0D5B80: disable sound effects, stop all voices, and free all 24 ambient slots */
static void sound_disable_sfx(kr_ctx *c) {
    ENTER(0x8c0d5b80u);
    FRAME(20);
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    *EDIT(uint8_t, gt + GT_OFF_SFX_EN) = 0u;
    *EDIT(uint32_t, MRT_SND_SFX_ENABLED_ADDR) = 0u;
    b7_snd_stop_all_voices(c);
    for (int32_t i = 0; i < 24; i++) {
        sound_amb_chan_free(c, i);
        if (i + 1 < 24) SPEND(6);
    }
}
PORT(8c0d5b80) { sound_disable_sfx(c); }

/* 0x8C0D5BE0: reset active DSP FX send level */
static void sound_clear_fx_send(kr_ctx *c) {
    ENTER(0x8c0d5be0u);
    *EDIT(uint32_t, MRT_SND_FX_SEND_ADDR) = 0u;
}
PORT(8c0d5be0) { sound_clear_fx_send(c); }

/* 0x8C0D5C00: set GameTracker SFX volume */
static void sound_set_sfx_volume(kr_ctx *c, uint32_t vol) {
    ENTER(0x8c0d5c00u);
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    *EDIT(uint32_t, gt + GT_OFF_SFX_VOL) = vol;
}
PORT(8c0d5c00) { sound_set_sfx_volume(c, c->r[4]); }

/* 0x8C0D5C20: set GameTracker voice volume and update active voice stream volume */
static void sound_set_voice_volume(kr_ctx *c, uint32_t vol) {
    ENTER(0x8c0d5c20u);
    FRAME(8);
    const float scale72 = b7_bits_to_float(0x3F3851ECu);
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    *EDIT(uint32_t, gt + GT_OFF_VOICE_VOL) = vol;

    float f_vox = b7_u32_to_float(vol);
    int32_t v1 = kr_ftrc_f(f_vox * scale72);
    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    float f_master = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MASTER_VOL)) / 127.0f;
    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    float f_vox2 = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_VOICE_VOL));
    int32_t v2 = kr_ftrc_f(f_master * (f_vox2 * scale72));
    uint32_t log_vol = b7_snd_log_volume(c, (uint32_t)v1, (uint32_t)v2);

    uint32_t stream = *VIEW(uint32_t, MRT_SND_VSTREAM_HDL_ADDR);
    if (stream != 0u) {
        c->r[4] = stream;
        c->r[5] = log_vol & 0xFFu;
        c->r[6] = 0u;
        CALL(LIB_AM_STREAM_SET_VOL);
    }
}
PORT(8c0d5c20) { sound_set_voice_volume(c, c->r[4]); }

/* 0x8C0D5D00: SOUND_IsVoiceCue(name_addr) — check whether cue name begins with "USJMC" */
static uint32_t sound_is_voice_cue(kr_ctx *c, uint32_t name_addr) {
    ENTER(0x8c0d5d00u);
    uint8_t prefix[6];
    for (uint32_t k = 0u; k < 6u; k++) {
        prefix[k] = *VIEW(uint8_t, STR_VOICE_CUE_PREFIX + k);
    }
    uint32_t matched = 1u;
    for (uint32_t i = 0u; i < 5u; i++) {
        int8_t ch = *VIEW(int8_t, name_addr + i);
        matched = (ch == (int8_t)prefix[i]) ? 1u : 0u;
        if (matched == 0u || i + 1u > 4u) break;
        SPEND(12);
    }
    return matched;
}
PORT(8c0d5d00) { c->r[0] = sound_is_voice_cue(c, c->r[4]); }

/* Helper shared by 0x8C0D5D80 and 0x8C0D5F80: compute voice-cue volume using __fixunssfsi */
static uint32_t sound_compute_voice_cue_vol(kr_ctx *c) {
    const float scale72 = b7_bits_to_float(0x3F3851ECu);
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    float f_vox = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_VOICE_VOL));
    uint32_t v1 = b7_call_fixunssfsi(c, f_vox * scale72);
    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    float f_master = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MASTER_VOL)) / 127.0f;
    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    float f_vox2 = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_VOICE_VOL));
    int32_t v2 = kr_ftrc_f(f_master * (f_vox2 * scale72));
    return b7_snd_log_volume(c, v1, (uint32_t)v2);
}

/* 0x8C0D5D80: play SFX by bank:index ID at default center pan (64) and zero pitch */
static uint32_t sound_play_sfx_default(kr_ctx *c, uint32_t sfx_id) {
    ENTER(0x8c0d5d80u);
    FRAME(48);
    const float scale45 = b7_bits_to_float(0x3EE66666u);
    uint32_t entry_idx = sfx_id & 0xFFu;
    int32_t bank_id = (int32_t)sfx_id >> 8;

    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    float f_sfx = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_SFX_VOL));
    int32_t v1 = kr_ftrc_f(f_sfx * scale45);
    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    float f_master = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MASTER_VOL)) / 127.0f;
    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    float f_sfx2 = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_SFX_VOL));
    int32_t v2 = kr_ftrc_f(f_master * (f_sfx2 * scale45));
    uint32_t vol = b7_snd_log_volume(c, (uint32_t)v1, (uint32_t)v2);

    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    if (*VIEW(int8_t, gt + GT_OFF_SFX_EN) == 0) return 0u;

    uint32_t bank;
    if (bank_id == 8) {
        bank = *VIEW(uint32_t, MRT_SND_GEN_BANK_ADDR);
    } else {
        uint32_t cue_name = *VIEW(uint32_t, MRT_SND_BANK_TABLE1_ADDR) + entry_idx * 92u + 15u;
        if (sound_is_voice_cue(c, cue_name) != 0u) {
            vol = sound_compute_voice_cue_vol(c);
        }
        bank = *VIEW(uint32_t, MRT_SND_MAIN_BANK_ADDR);
    }

    uint32_t handle;
    ON_STACK(12) {
        handle = sound_play_voice_slot(c, bank, entry_idx, vol, 64u,
                                       0u, 0u, *VIEW(uint32_t, MRT_SND_FX_SEND_ADDR));
    }
    return handle;
}
PORT(8c0d5d80) { c->r[0] = sound_play_sfx_default(c, c->r[4]); }

/* 0x8C0D5F80: play SFX by bank:index ID with explicit volume, pan, and pitch */
static uint32_t sound_play_sfx_ex(kr_ctx *c, uint32_t sfx_id, int32_t req_vol,
                                  uint32_t pan, uint32_t pitch_arg) {
    ENTER(0x8c0d5f80u);
    FRAME(60);
    const float scale45 = b7_bits_to_float(0x3EE66666u);
    int32_t bank_id = (int32_t)sfx_id >> 8;
    uint32_t entry_idx = sfx_id & 0xFFu;

    int32_t v1 = kr_ftrc_f((float)req_vol * scale45);
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    float f_master = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MASTER_VOL)) / 127.0f;
    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    float f_sfx = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_SFX_VOL));
    int32_t v2 = kr_ftrc_f(f_master * (f_sfx * scale45));
    uint32_t vol = b7_snd_log_volume(c, (uint32_t)v1, (uint32_t)v2);

    uint32_t pitch = (sfx_id == 2051u) ? pitch_arg : 0u;
    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    if (*VIEW(int8_t, gt + GT_OFF_SFX_EN) == 0) return 0u;

    uint32_t bank;
    if (bank_id == 8) {
        bank = *VIEW(uint32_t, MRT_SND_GEN_BANK_ADDR);
    } else {
        uint32_t cue_name = *VIEW(uint32_t, MRT_SND_BANK_TABLE1_ADDR) + entry_idx * 92u + 15u;
        if (sound_is_voice_cue(c, cue_name) != 0u) {
            vol = sound_compute_voice_cue_vol(c);
        }
        bank = *VIEW(uint32_t, MRT_SND_MAIN_BANK_ADDR);
    }

    uint32_t handle;
    ON_STACK(12) {
        handle = sound_play_voice_slot(c, bank, entry_idx, vol, pan,
                                       pitch, 0u, *VIEW(uint32_t, MRT_SND_FX_SEND_ADDR));
    }
    return handle;
}
PORT(8c0d5f80) { c->r[0] = sound_play_sfx_ex(c, c->r[4], (int32_t)c->r[5], c->r[6], c->r[7]); }

/* 0x8C0D62A0: update volume/pan/pitch on an active voice handle, or refresh its TTL */
static uint32_t sound_update_voice_params(kr_ctx *c, uint32_t handle, int32_t req_vol,
                                          uint32_t pan, uint32_t pitch) {
    ENTER(0x8c0d62a0u);
    FRAME(24);
    uint32_t voice = b7_snd_voice_lookup(c, handle);
    if (voice == 0u) return 0u;

    if (*VIEW(uint32_t, MRT_SND_STEREO_MODE_ADDR) == 0u) {
        pan = 127u;
    }

    const float scale45 = b7_bits_to_float(0x3EE66666u);
    int32_t v1 = kr_ftrc_f((float)req_vol * scale45);
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    float f_master = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MASTER_VOL)) / 127.0f;
    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    float f_sfx = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_SFX_VOL));
    int32_t v2 = kr_ftrc_f(f_master * (f_sfx * scale45));
    uint32_t vol = b7_snd_log_volume(c, (uint32_t)v1, (uint32_t)v2);

    if (*VIEW(uint32_t, voice + 0x24u) != vol ||
        *VIEW(uint32_t, voice + 0x28u) != pan ||
        *VIEW(uint32_t, voice + 0x2Cu) != pitch) {
        *EDIT(uint32_t, voice + 0x24u) = vol;
        *EDIT(uint32_t, voice + 0x28u) = pan;
        *EDIT(uint32_t, voice + 0x2Cu) = pitch;
        return b7_snd_voice_queue_update(c, voice);
    }

    *EDIT(uint32_t, voice + 0x1Cu) =
        *VIEW(uint32_t, MRT_VBLANK_COUNT_ADDR) + *VIEW(uint32_t, MRT_SND_UPDATE_TTL_ADDR);
    return *VIEW(uint32_t, voice + 0x10u);
}
PORT(8c0d62a0) {
    c->r[0] = sound_update_voice_params(c, c->r[4], (int32_t)c->r[5], c->r[6], c->r[7]);
}

/* 0x8C0D63C0: query whether voice handle is currently active/playing */
static uint32_t sound_is_handle_active(kr_ctx *c, uint32_t handle) {
    ENTER(0x8c0d63c0u);
    FRAME(8);
    uint32_t voice = b7_snd_voice_lookup(c, handle);
    if (voice == 0u) return 0u;
    return b7_snd_voice_is_active(c, voice);
}
PORT(8c0d63c0) { c->r[0] = sound_is_handle_active(c, c->r[4]); }

/* 0x8C0D6400: queue stop on a voice handle if valid */
static void sound_stop_handle(kr_ctx *c, uint32_t handle) {
    ENTER(0x8c0d6400u);
    FRAME(8);
    uint32_t voice = b7_snd_voice_lookup(c, handle);
    if (voice != 0u) {
        b7_snd_voice_queue_stop(c, voice);
    }
}
PORT(8c0d6400) { sound_stop_handle(c, c->r[4]); }

/* 0x8C0D6440: update active state of a voice handle and report whether it is still allocated */
static uint32_t sound_is_handle_allocated(kr_ctx *c, uint32_t handle) {
    ENTER(0x8c0d6440u);
    FRAME(12);
    uint32_t voice = b7_snd_voice_lookup(c, handle);
    if (voice == 0u) return 0u;
    b7_snd_voice_is_active(c, voice);
    return (*VIEW(uint32_t, voice + 0x08u) == 0u) ? 1u : 0u;
}
PORT(8c0d6440) { c->r[0] = sound_is_handle_allocated(c, c->r[4]); }

/* 0x8C0D64E0: check whether any allocated playing voice matches sample_idx */
static uint32_t sound_is_sample_playing(kr_ctx *c, uint32_t sample_idx) {
    ENTER(0x8c0d64e0u);
    uint32_t addr = MRT_SND_VOICES_ADDR;
    for (uint32_t i = 0u; i < 44u; i++) {
        if (*VIEW(uint32_t, addr + 0x08u) == 0u &&
            *VIEW(uint32_t, addr + 0x3Cu) != 0u &&
            *VIEW(uint32_t, addr + 0x18u) == sample_idx) {
            return 1u;
        }
        addr += 128u;
        if (i + 1u < 44u) SPEND(17);
    }
    return 0u;
}
PORT(8c0d64e0) { c->r[0] = sound_is_sample_playing(c, c->r[4]); }

/* 0x8C0D6540: check whether any allocated voice (playing or queued) matches sample_idx */
static uint32_t sound_is_sample_queued_or_playing(kr_ctx *c, uint32_t sample_idx) {
    ENTER(0x8c0d6540u);
    FRAME(12);
    if (sound_is_sample_playing(c, sample_idx) != 0u) return 1u;
    uint32_t addr = MRT_SND_VOICES_ADDR;
    for (uint32_t i = 0u; i < 44u; i++) {
        if (*VIEW(uint32_t, addr + 0x08u) == 0u &&
            *VIEW(uint32_t, addr + 0x18u) == sample_idx) {
            SPEND(17);
            return 1u;
        }
        addr += 128u;
        if (i + 1u < 44u) SPEND(11);
    }
    return 0u;
}
PORT(8c0d6540) { c->r[0] = sound_is_sample_queued_or_playing(c, c->r[4]); }

/* 0x8C0D65A0: pause CDDA, stop commentary stream, mute music streams, and stop all voices */
static void sound_pause_all(kr_ctx *c) {
    ENTER(0x8c0d65a0u);
    FRAME(8);
    sound_pause_cdda(c);
    sound_stop_voice_stream(c);
    sound_mute_music_and_cdda(c);
    b7_snd_stop_all_voices(c);
}
PORT(8c0d65a0) { sound_pause_all(c); }

/* 0x8C0D65E0: resume CDDA playback */
static void sound_resume_cdda(kr_ctx *c) {
    ENTER(0x8c0d65e0u);
    FRAME(8);
    sound_continue_cdda(c);
}
PORT(8c0d65e0) { sound_resume_cdda(c); }

/* 0x8C0D6640: stop all voices, PCM streams, ambient channels, and 63 AICA digi channels */
static void sound_stop_all(kr_ctx *c) {
    ENTER(0x8c0d6640u);
    FRAME(32);
    b7_snd_stop_all_voices(c);

    uint32_t slot = MRT_SND_PCM_SLOTS_ADDR;
    for (uint32_t i = 0u; i < MRT_SND_PCM_SLOT_COUNT; i++) {
        uint32_t stream = *VIEW(uint32_t, slot + 0x0Cu);
        if (stream != 0u) {
            CALL(LIB_AC_G2_WAIT_FIFO);
            b7_snd_stream_stop_and_free(c, stream);
            *EDIT(uint32_t, slot + 0x0Cu) = 0u;
        }
        slot += MRT_SND_PCM_SLOT_STRIDE;
        if (i + 1u < MRT_SND_PCM_SLOT_COUNT) SPEND(13);
    }

    for (int32_t i = 0; i < 24; i++) {
        sound_amb_chan_free(c, i);
        if (i + 1 < 24) SPEND(7);
    }

    for (uint32_t ch = 0u; ch < 63u; ch++) {
        c->r[4] = ch;
        CALL(LIB_AC_DIGI_CLOSE);
        if (ch + 1u < 63u) SPEND(7);
    }

    sound_clear_fx_send(c);
}
PORT(8c0d6640) { sound_stop_all(c); }

/* 0x8C0D66E0: start playing a CDDA track with current music/master volume scaling */
static void sound_play_cdda_track(kr_ctx *c, uint32_t track) {
    ENTER(0x8c0d66e0u);
    FRAME(20);
    const float scale72 = b7_bits_to_float(0x3F3851ECu);
    float music_scale = *VIEW(float, MRT_SND_MUSIC_SCALE_ADDR);

    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    float f_mus = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MUSIC_VOL));
    int32_t v1 = kr_ftrc_f((f_mus * scale72) * music_scale);
    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    float f_master = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MASTER_VOL)) / 127.0f;
    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    float f_mus2 = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MUSIC_VOL));
    /* Note: retail binary omits the 0.72f factor on v2 here. */
    int32_t v2 = kr_ftrc_f((f_master * f_mus2) * music_scale);
    uint32_t cd_vol = b7_snd_log_volume(c, (uint32_t)v1, (uint32_t)v2);

    *EDIT(uint32_t, MRT_SND_CUR_CDDA_TRACK_ADDR) = track;
    CALL(LIB_AC_G2_WAIT_FIFO);

    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    if (*VIEW(int8_t, gt + GT_OFF_MUSIC_EN) == 0) return;

    if (*VIEW(uint32_t, MRT_SND_STEREO_MODE_ADDR) == 0u) {
        c->r[4] = 0u;
        c->r[5] = 0u;
        CALL(LIB_AC_CD_SET_PAN);
    }

    *EDIT(uint32_t, MRT_SND_CDDA_ACTIVE_ADDR) = 1u;
    c->r[4] = cd_vol;
    c->r[5] = cd_vol;
    CALL(LIB_AC_CD_SET_VOLUME);

    c->r[4] = 0x30D40u;
    CALL(LIB_AC_SYSTEM_DELAY);

    c->r[4] = track;
    c->r[5] = track;
    c->r[6] = 15u;
    CALL(LIB_GDFS_DA_PLAY);

    c->r[4] = cd_vol;
    c->r[5] = cd_vol;
    CALL(LIB_AC_CD_SET_VOLUME);
}
PORT(8c0d66e0) { sound_play_cdda_track(c, c->r[4]); }

/* 0x8C0D6840: stop CDDA playback */
static void sound_stop_cdda(kr_ctx *c) {
    ENTER(0x8c0d6840u);
    FRAME(8);
    *EDIT(uint32_t, MRT_SND_CDDA_ACTIVE_ADDR) = 0u;
    CALL(LIB_AC_G2_WAIT_FIFO);
    CALL(LIB_GDFS_DA_STOP);
}
PORT(8c0d6840) { sound_stop_cdda(c); }

/* 0x8C0D6880: pause CDDA playback after a brief AICA delay */
static void sound_pause_cdda(kr_ctx *c) {
    ENTER(0x8c0d6880u);
    FRAME(8);
    CALL(LIB_AC_G2_WAIT_FIFO);
    c->r[4] = 0x30D40u;
    CALL(LIB_AC_SYSTEM_DELAY);
    CALL(LIB_GDFS_DA_PAUSE);
}
PORT(8c0d6880) { sound_pause_cdda(c); }

/* 0x8C0D68C0: resume paused CDDA playback with loop count 15 */
static void sound_continue_cdda(kr_ctx *c) {
    ENTER(0x8c0d68c0u);
    FRAME(8);
    c->r[4] = 15u;
    CALL(LIB_GDFS_DA_CONTINUE);
}
PORT(8c0d68c0) { sound_continue_cdda(c); }

/* 0x8C0D6940: stub returning 0 */
static uint32_t sound_stub_zero(kr_ctx *c) {
    ENTER(0x8c0d6940u);
    return 0u;
}
PORT(8c0d6940) { c->r[0] = sound_stub_zero(c); }

/* 0x8C0D6960: empty stub (signal op 25) */
static void sound_stub_nop(kr_ctx *c) {
    ENTER(0x8c0d6960u);
}
PORT(8c0d6960) { sound_stub_nop(c); }

/* 0x8C0D8B00: empty AAD compatibility stub */
static void sound_stub_nop_8b00(kr_ctx *c) {
    ENTER(0x8c0d8b00u);
}
PORT(8c0d8b00) { sound_stub_nop_8b00(c); }

/* 0x8C0D6980: thunk to 0x8C0D8B00 (signal op 86) */
static void sound_stub_call_8b00(kr_ctx *c) {
    ENTER(0x8c0d6980u);
    FRAME(8);
    sound_stub_nop_8b00(c);
}
PORT(8c0d6980) { sound_stub_call_8b00(c); }

/* 0x8C0D6A00: set global music volume scale multiplier */
static void sound_set_music_scale(kr_ctx *c, float scale) {
    ENTER(0x8c0d6a00u);
    *EDIT(float, MRT_SND_MUSIC_SCALE_ADDR) = scale;
}
PORT(8c0d6a00) { sound_set_music_scale(c, kr_f(c, 4)); }

/* 0x8C0D6A20: mute all non-voice PCM streams and CDDA */
static void sound_mute_music_and_cdda(kr_ctx *c) {
    ENTER(0x8c0d6a20u);
    FRAME(32);
    CALL(LIB_AC_G2_WAIT_FIFO);
    uint32_t slot = MRT_SND_PCM_SLOTS_ADDR;
    for (uint32_t i = 0u; i < MRT_SND_PCM_SLOT_COUNT; i++) {
        uint32_t stream = *VIEW(uint32_t, slot + 0x0Cu);
        slot += MRT_SND_PCM_SLOT_STRIDE;
        if (stream != 0u && (i - 6u) > 1u) {
            c->r[4] = stream;
            c->r[5] = 0u;
            c->r[6] = 0u;
            CALL(LIB_AM_STREAM_SET_VOL);
        }
        c->r[4] = 0u;
        c->r[5] = 0u;
        CALL(LIB_AC_CD_SET_VOLUME);
        if (i + 1u < MRT_SND_PCM_SLOT_COUNT) SPEND(19);
    }
}
PORT(8c0d6a20) { sound_mute_music_and_cdda(c); }

/* 0x8C0D6AA0: set GameTracker music volume and refresh PCM stream & CDDA mixer levels */
static void sound_set_music_volume(kr_ctx *c, uint32_t vol) {
    ENTER(0x8c0d6aa0u);
    FRAME(36);
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    *EDIT(uint32_t, gt + GT_OFF_MUSIC_VOL) = vol;
    if (*VIEW(int16_t, gt + GT_OFF_GAME_MODE) == 6) return;

    CALL(LIB_AC_G2_WAIT_FIFO);
    const float scale72 = b7_bits_to_float(0x3F3851ECu);
    uint32_t slot = MRT_SND_PCM_SLOTS_ADDR;
    for (uint32_t i = 0u; i < MRT_SND_PCM_SLOT_COUNT; i++) {
        uint32_t stream = *VIEW(uint32_t, slot + 0x0Cu);
        if (stream != 0u) {
            int32_t v1, v2;
            if ((i - 6u) > 1u) {
                float music_scale = *VIEW(float, MRT_SND_MUSIC_SCALE_ADDR);
                gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
                float f_mus = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MUSIC_VOL));
                v1 = kr_ftrc_f((f_mus * scale72) * music_scale);
                gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
                float f_master = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MASTER_VOL)) / 127.0f;
                gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
                float f_mus2 = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MUSIC_VOL));
                v2 = kr_ftrc_f(f_master * ((f_mus2 * scale72) * music_scale));
            } else {
                gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
                float f_vox = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_VOICE_VOL));
                v1 = kr_ftrc_f(f_vox * scale72);
                gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
                float f_master = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MASTER_VOL)) / 127.0f;
                gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
                float f_vox2 = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_VOICE_VOL));
                v2 = kr_ftrc_f(f_master * (f_vox2 * scale72));
            }
            uint32_t log_vol = b7_snd_log_volume(c, (uint32_t)v1, (uint32_t)v2);
            c->r[4] = *VIEW(uint32_t, slot + 0x0Cu);
            c->r[5] = log_vol & 0xFFu;
            c->r[6] = 0u;
            CALL(LIB_AM_STREAM_SET_VOL);
        }
        slot += MRT_SND_PCM_SLOT_STRIDE;
        if (i + 1u < MRT_SND_PCM_SLOT_COUNT) SPEND(154);
    }

    float music_scale = *VIEW(float, MRT_SND_MUSIC_SCALE_ADDR);
    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    float f_mus = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MUSIC_VOL));
    int32_t v1 = kr_ftrc_f((f_mus * scale72) * music_scale);
    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    float f_master = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MASTER_VOL)) / 127.0f;
    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    float f_mus2 = b7_u32_to_float(*VIEW(uint32_t, gt + GT_OFF_MUSIC_VOL));
    int32_t v2 = kr_ftrc_f(f_master * ((f_mus2 * scale72) * music_scale));
    uint32_t cd_vol = b7_snd_log_volume(c, (uint32_t)v1, (uint32_t)v2);
    c->r[4] = cd_vol;
    c->r[5] = cd_vol;
    CALL(LIB_AC_CD_SET_VOLUME);
}
PORT(8c0d6aa0) { sound_set_music_volume(c, c->r[4]); }

/* 0x8C0D6D00: wrapper for sound_pause_all */
static void sound_wrapper_pause_all(kr_ctx *c) {
    ENTER(0x8c0d6d00u);
    FRAME(8);
    sound_pause_all(c);
}
PORT(8c0d6d00) { sound_wrapper_pause_all(c); }

/* 0x8C0D6D20: wrapper for sound_resume_cdda */
static void sound_wrapper_resume_cdda(kr_ctx *c) {
    ENTER(0x8c0d6d20u);
    FRAME(8);
    sound_resume_cdda(c);
}
PORT(8c0d6d20) { sound_wrapper_resume_cdda(c); }

/* 0x8C0D6D60: wrapper for sound_stop_all */
static void sound_wrapper_stop_all(kr_ctx *c) {
    ENTER(0x8c0d6d60u);
    FRAME(8);
    sound_stop_all(c);
}
PORT(8c0d6d60) { sound_wrapper_stop_all(c); }

/* ---- Ambient/object sound channels & 3D spatialized SFX (0x8C0D6E00..0x8C0D85C0) ------------- */

/* Random-jitter helpers matching original __sdivsi3 signed remainder arithmetic */
static int8_t sound_jitter_i8(kr_ctx *c, int8_t base, uint8_t range) {
    if (range == 0u) return base;
    CALL(FN_MRT_RAND);
    int32_t rnd = (int32_t)c->r[0];
    int32_t span = (int32_t)((uint32_t)range + (uint32_t)range);
    int32_t q = b7_call_sdivsi3(c, rnd, span);
    int32_t rem = rnd - q * span;
    return (int8_t)(((int32_t)(int8_t)range - rem) + (int32_t)base);
}

static int16_t sound_jitter_vol(kr_ctx *c, int16_t base, uint8_t range) {
    if (range == 0u) return base;
    CALL(FN_MRT_RAND);
    int32_t rnd = (int32_t)c->r[0];
    int32_t span = (int32_t)((uint32_t)range + (uint32_t)range);
    int32_t q = b7_call_sdivsi3(c, rnd, span);
    int32_t rem = rnd - q * span;
    return (int16_t)(((int32_t)(uint32_t)range - rem) + (int32_t)base);
}

static int16_t sound_jitter_pitch(kr_ctx *c, int16_t base, int16_t range) {
    if (range == 0) return base;
    CALL(FN_MRT_RAND);
    int32_t rnd = (int32_t)c->r[0];
    int32_t span = (int32_t)((uint32_t)(uint16_t)range + (uint32_t)(uint16_t)range);
    int32_t q = b7_call_sdivsi3(c, rnd, span);
    int32_t rem = rnd - q * span;
    return (int16_t)(((int32_t)range - rem) + (int32_t)base);
}

static int32_t sound_pick_random_idx(kr_ctx *c, uint8_t count) {
    CALL(FN_MRT_RAND);
    int32_t rnd = (int32_t)c->r[0];
    int32_t cnt = (int32_t)(uint32_t)count;
    int32_t q = b7_call_sdivsi3(c, rnd, cnt);
    return rnd - q * cnt;
}

/* 0x8C0D6E00: allocate one of the 24 ambient sound channel structs (36 bytes each) */
static uint32_t sound_amb_chan_alloc(kr_ctx *c, uint32_t out_idx_byte_addr) {
    ENTER(0x8c0d6e00u);
    uint32_t addr = MRT_SND_AMB_CHANNELS_ADDR;
    for (uint32_t i = 0u; i < 24u; i++) {
        if (*VIEW(uint32_t, addr) == 0u) {
            *EDIT(uint32_t, addr) = 1u;
            *EDIT(int16_t, addr + 0x18u) = 0;
            *EDIT(int16_t, addr + 0x0Au) = 0;
            *EDIT(uint8_t, out_idx_byte_addr) = (uint8_t)i;
            return addr;
        }
        addr += 36u;
        if (i + 1u < 24u) SPEND(17);
    }
    return 0u;
}
PORT(8c0d6e00) { c->r[0] = sound_amb_chan_alloc(c, c->r[4]); }

/* 0x8C0D6E60: free an ambient sound channel slot by index (0..23) */
static void sound_amb_chan_free(kr_ctx *c, int32_t idx) {
    ENTER(0x8c0d6e60u);
    if (idx <= 23) {
        *EDIT(uint32_t, MRT_SND_AMB_CHANNELS_ADDR + (uint32_t)(idx * 36)) = 0u;
    }
}
PORT(8c0d6e60) { sound_amb_chan_free(c, (int32_t)c->r[4]); }

/* 0x8C0D6EA0: look up ambient sound channel struct by index (0..23) */
static uint32_t sound_amb_chan_get(kr_ctx *c, int32_t idx) {
    ENTER(0x8c0d6ea0u);
    if (idx > 23) return 0u;
    return MRT_SND_AMB_CHANNELS_ADDR + (uint32_t)(idx * 36);
}
PORT(8c0d6ea0) { c->r[0] = sound_amb_chan_get(c, (int32_t)c->r[4]); }

/* 0x8C0D71C0: check whether an object sound trigger condition is active */
static uint32_t sound_can_trigger_flag(kr_ctx *c, uint32_t flags, uint32_t cond_flag) {
    ENTER(0x8c0d71c0u);
    if (cond_flag != 0u && (flags & 1u) != 0u) return 0u;
    return 1u;
}
PORT(8c0d71c0) { c->r[0] = sound_can_trigger_flag(c, c->r[4], c->r[5]); }

/* 0x8C0D7200: release ambient slot and transition periodic sound state to cooldown (state 3) */
static void sound_reset_periodic_slot(kr_ctx *c, uint32_t slot, uint32_t desc) {
    ENTER(0x8c0d7200u);
    FRAME(20);
    sound_amb_chan_free(c, (int32_t)*VIEW(uint8_t, slot));
    *EDIT(int8_t, slot) = -1;
    *EDIT(int8_t, slot + 1u) = 3;
    int8_t delay = *VIEW(int8_t, desc + 16u);
    *EDIT(int8_t, slot + 2u) = delay;
    uint8_t jitter = *VIEW(uint8_t, desc + 17u);
    if (jitter != 0u) {
        *EDIT(int8_t, slot + 2u) = sound_jitter_i8(c, delay, jitter);
    }
}
PORT(8c0d7200) { sound_reset_periodic_slot(c, c->r[4], c->r[5]); }

/* 0x8C0D7280: update periodic sound instance (type 0) */
static void sound_update_periodic(kr_ctx *c, uint32_t pos_addr, uint32_t cond_flag,
                                  uint32_t slot, uint32_t desc) {
    ENTER(0x8c0d7280u);
    FRAME(48);
    uint32_t state = (uint32_t)(*VIEW(int8_t, slot + 1u) & 15);
    if (state == 0u || state > 3u) {
        *EDIT(int8_t, slot) = -1;
        *EDIT(int8_t, slot + 1u) = 1;
        int8_t delay = *VIEW(int8_t, desc + 12u);
        *EDIT(int8_t, slot + 2u) = delay;
        uint8_t jitter = *VIEW(uint8_t, desc + 13u);
        if (jitter != 0u) {
            *EDIT(int8_t, slot + 2u) = sound_jitter_i8(c, delay, jitter);
        }
        return;
    }

    if (state == 1u || state == 3u) {
        if (sound_can_trigger_flag(c, *VIEW(uint8_t, desc + 3u), cond_flag) == 0u) {
            SPEND(24);
            return;
        }
        int8_t timer = *VIEW(int8_t, slot + 2u);
        if (timer != 0) {
            *EDIT(int8_t, slot + 2u) = (int8_t)(timer - 1);
            return;
        }
        uint32_t ch = sound_amb_chan_alloc(c, slot);
        if (ch == 0u) {
            SPEND(9);
            return;
        }
        int16_t vol = (int16_t)*VIEW(uint8_t, desc + 10u);
        *EDIT(int16_t, ch + 8u) = vol;
        uint8_t vol_jit = *VIEW(uint8_t, desc + 11u);
        if (vol_jit != 0u) {
            vol = sound_jitter_vol(c, vol, vol_jit);
            *EDIT(int16_t, ch + 8u) = vol;
        }
        int16_t pitch = *VIEW(int16_t, desc + 6u);
        *EDIT(int16_t, ch + 22u) = pitch;
        int16_t pitch_jit = *VIEW(int16_t, desc + 8u);
        if (pitch_jit != 0) {
            pitch = sound_jitter_pitch(c, pitch, pitch_jit);
            *EDIT(int16_t, ch + 22u) = pitch;
        }
        int32_t pick = 0;
        int8_t num_sfx = *VIEW(int8_t, desc + 1u);
        if ((uint32_t)(int32_t)num_sfx > 1u) {
            pick = sound_pick_random_idx(c, (uint8_t)num_sfx);
        }
        uint16_t sfx_id = *VIEW(uint16_t, desc + 18u + (uint32_t)(pick * 2));
        uint16_t max_dist = *VIEW(uint16_t, desc + 4u);
        uint32_t handle;
        ON_STACK(4) {
            handle = sound_play_3d(c, pos_addr, sfx_id, pitch, vol, max_dist);
        }
        *EDIT(uint32_t, ch + 4u) = handle;
        if (handle != 0u) {
            *EDIT(int8_t, slot + 1u) = 2;
            int8_t dur = *VIEW(int8_t, desc + 14u);
            *EDIT(int8_t, slot + 2u) = dur;
            uint8_t dur_jit = *VIEW(uint8_t, desc + 15u);
            if (dur_jit != 0u) {
                *EDIT(int8_t, slot + 2u) = sound_jitter_i8(c, dur, dur_jit);
            }
        } else {
            sound_amb_chan_free(c, (int32_t)*VIEW(uint8_t, slot));
            *EDIT(int8_t, slot) = -1;
        }
        return;
    }

    /* state == 2: active playback */
    uint32_t ch = sound_amb_chan_get(c, (int32_t)*VIEW(uint8_t, slot));
    if (ch == 0u) {
        SPEND(17);
        return;
    }
    if (sound_is_handle_allocated(c, *VIEW(uint32_t, ch + 4u)) == 0u) {
        sound_reset_periodic_slot(c, slot, desc);
        return;
    }
    if (sound_is_handle_active(c, *VIEW(uint32_t, ch + 4u)) == 0u) {
        SPEND(31);
        return;
    }
    if (sound_can_trigger_flag(c, *VIEW(uint8_t, desc + 3u), cond_flag) == 0u) {
        sound_stop_handle(c, *VIEW(uint32_t, ch + 4u));
        sound_reset_periodic_slot(c, slot, desc);
        return;
    }

    int8_t timer = *VIEW(int8_t, slot + 2u);
    if (timer != 0) {
        *EDIT(int8_t, slot + 2u) = (int8_t)(timer - 1);
    } else if (*VIEW(int8_t, desc + 16u) != 0) {
        sound_stop_handle(c, *VIEW(uint32_t, ch + 4u));
        sound_reset_periodic_slot(c, slot, desc);
    } else {
        uint8_t vol_jit = *VIEW(uint8_t, desc + 11u);
        if (vol_jit != 0u) {
            int16_t vol = (int16_t)*VIEW(uint8_t, desc + 10u);
            *EDIT(int16_t, ch + 8u) = sound_jitter_vol(c, vol, vol_jit);
        }
        int16_t pitch_jit = *VIEW(int16_t, desc + 8u);
        if (pitch_jit != 0) {
            int16_t pitch = *VIEW(int16_t, desc + 6u);
            *EDIT(int16_t, ch + 22u) = sound_jitter_pitch(c, pitch, pitch_jit);
        }
        int8_t dur = *VIEW(int8_t, desc + 14u);
        *EDIT(int8_t, slot + 2u) = dur;
        uint8_t dur_jit = *VIEW(uint8_t, desc + 15u);
        if (dur_jit != 0u) {
            *EDIT(int8_t, slot + 2u) = sound_jitter_i8(c, dur, dur_jit);
        }
    }

    int8_t flags = *VIEW(int8_t, slot + 1u);
    if ((flags & 16) != 0) {
        *EDIT(int8_t, slot + 1u) = (int8_t)(flags & ~16);
        uint16_t max_dist = *VIEW(uint16_t, desc + 4u);
        uint32_t ok;
        ON_STACK(4) {
            ok = sound_update_3d(c, pos_addr, *VIEW(uint32_t, ch + 4u),
                                 *VIEW(int16_t, ch + 22u), *VIEW(int16_t, ch + 8u), max_dist);
        }
        if (ok == 0u) {
            sound_stop_handle(c, *VIEW(uint32_t, ch + 4u));
            sound_reset_periodic_slot(c, slot, desc);
        }
    } else {
        *EDIT(int8_t, slot + 1u) = (int8_t)(flags | 16);
    }
}
PORT(8c0d7280) { sound_update_periodic(c, c->r[4], c->r[5], c->r[6], c->r[7]); }

/* 0x8C0D76A0: update continuous looping sound instance (type 1) */
static void sound_update_continuous(kr_ctx *c, uint32_t pos_addr, uint32_t slot, uint32_t desc) {
    ENTER(0x8c0d76a0u);
    FRAME(48);
    uint32_t state = (uint32_t)(*VIEW(int8_t, slot + 1u) & 15);
    if (state == 1u) return;
    if (state != 2u) {
        *EDIT(int8_t, slot) = -1;
        *EDIT(int8_t, slot + 1u) = 1;
        *EDIT(int8_t, slot + 2u) = 0;
        return;
    }

    uint32_t ch = sound_amb_chan_get(c, (int32_t)*VIEW(uint8_t, slot));
    if (ch != 0u) {
        if (sound_is_handle_allocated(c, *VIEW(uint32_t, ch + 4u)) == 0u) {
            sound_amb_chan_free(c, (int32_t)*VIEW(uint8_t, slot));
            *EDIT(int8_t, slot) = -1;
            *EDIT(int8_t, slot + 1u) = 1;
            return;
        }
        if (sound_is_handle_active(c, *VIEW(uint32_t, ch + 4u)) == 0u) {
            SPEND(11);
            return;
        }
        /* Bresenham pitch ramp (ch + 0x16..0x22) */
        int16_t p_cnt = *VIEW(int16_t, ch + 0x18u);
        if (p_cnt != 0) {
            *EDIT(int16_t, ch + 0x16u) = (int16_t)(*VIEW(int16_t, ch + 0x16u) + *VIEW(int16_t, ch + 0x1Cu));
            int16_t acc = (int16_t)(*VIEW(int16_t, ch + 0x22u) + *VIEW(int16_t, ch + 0x20u));
            *EDIT(int16_t, ch + 0x22u) = acc;
            int16_t lim = *VIEW(int16_t, ch + 0x1Au);
            if (acc >= lim) {
                *EDIT(int16_t, ch + 0x16u) = (int16_t)(*VIEW(int16_t, ch + 0x16u) + *VIEW(int16_t, ch + 0x1Eu));
                *EDIT(int16_t, ch + 0x22u) = (int16_t)(acc - lim);
            }
            *EDIT(int16_t, ch + 0x18u) = (int16_t)(p_cnt - 1);
        }
        /* Bresenham volume ramp (ch + 0x08..0x14) */
        int16_t v_cnt = *VIEW(int16_t, ch + 0x0Au);
        if (v_cnt != 0) {
            *EDIT(int16_t, ch + 0x08u) = (int16_t)(*VIEW(int16_t, ch + 0x08u) + *VIEW(int16_t, ch + 0x0Eu));
            int16_t acc = (int16_t)(*VIEW(int16_t, ch + 0x14u) + *VIEW(int16_t, ch + 0x12u));
            *EDIT(int16_t, ch + 0x14u) = acc;
            int16_t lim = *VIEW(int16_t, ch + 0x0Cu);
            if (acc >= lim) {
                *EDIT(int16_t, ch + 0x08u) = (int16_t)(*VIEW(int16_t, ch + 0x08u) + *VIEW(int16_t, ch + 0x10u));
                *EDIT(int16_t, ch + 0x14u) = (int16_t)(acc - lim);
            }
            *EDIT(int16_t, ch + 0x0Au) = (int16_t)(v_cnt - 1);
        }

        int8_t flags = *VIEW(int8_t, slot + 1u);
        if ((flags & 16) != 0) {
            *EDIT(int8_t, slot + 1u) = (int8_t)(flags & ~16);
            uint16_t max_dist = *VIEW(uint16_t, desc + 4u);
            uint32_t ok;
            ON_STACK(4) {
                ok = sound_update_3d(c, pos_addr, *VIEW(uint32_t, ch + 4u),
                                     *VIEW(int16_t, ch + 22u), *VIEW(int16_t, ch + 8u), max_dist);
            }
            if (ok == 0u) {
                sound_stop_handle(c, *VIEW(uint32_t, ch + 4u));
                sound_amb_chan_free(c, (int32_t)*VIEW(uint8_t, slot));
                *EDIT(int8_t, slot) = -1;
            }
        } else {
            *EDIT(int8_t, slot + 1u) = (int8_t)(flags | 16);
        }

        if (sound_can_trigger_flag(c, *VIEW(uint8_t, desc + 3u), 0u) == 0u) {
            sound_stop_handle(c, *VIEW(uint32_t, ch + 4u));
            sound_amb_chan_free(c, (int32_t)*VIEW(uint8_t, slot));
            *EDIT(int8_t, slot) = -1;
        }
        return;
    }

    if (sound_can_trigger_flag(c, *VIEW(uint8_t, desc + 3u), 0u) == 0u) return;
    ch = sound_amb_chan_alloc(c, slot);
    if (ch == 0u) return;

    int16_t vol = (int16_t)*VIEW(uint8_t, desc + 10u);
    *EDIT(int16_t, ch + 8u) = vol;
    uint8_t vol_jit = *VIEW(uint8_t, desc + 11u);
    if (vol_jit != 0u) {
        vol = sound_jitter_vol(c, vol, vol_jit);
        *EDIT(int16_t, ch + 8u) = vol;
    }
    int16_t pitch = *VIEW(int16_t, desc + 6u);
    *EDIT(int16_t, ch + 22u) = pitch;
    int16_t pitch_jit = *VIEW(int16_t, desc + 8u);
    if (pitch_jit != 0) {
        pitch = sound_jitter_pitch(c, pitch, pitch_jit);
        *EDIT(int16_t, ch + 22u) = pitch;
    }
    int32_t pick = 0;
    uint8_t num_sfx = *VIEW(uint8_t, desc + 1u);
    if (num_sfx > 1u) {
        pick = sound_pick_random_idx(c, num_sfx);
    }
    uint16_t sfx_id = *VIEW(uint16_t, desc + 14u + (uint32_t)(pick * 2));
    uint16_t max_dist = *VIEW(uint16_t, desc + 4u);
    uint32_t handle;
    ON_STACK(4) {
        handle = sound_play_3d(c, pos_addr, sfx_id, pitch, vol, max_dist);
    }
    *EDIT(uint32_t, ch + 4u) = handle;
    if (handle == 0u) {
        sound_amb_chan_free(c, (int32_t)*VIEW(uint8_t, slot));
        *EDIT(int8_t, slot) = -1;
    }
}
PORT(8c0d76a0) { sound_update_continuous(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0D7C40: update event-triggered sound instance (types 2..8) */
static void sound_update_event_triggered(kr_ctx *c, uint32_t pos_addr, uint32_t cond_flag,
                                         uint32_t event_mask_addr, uint32_t slot, uint32_t desc) {
    ENTER(0x8c0d7c40u);
    FRAME(44);
    uint32_t type = *VIEW(uint8_t, desc);
    uint32_t mask_bit = *VIEW(uint32_t, MRT_SND_EVENT_BITS_ADDR + (type << 2));
    uint32_t state = (uint32_t)(*VIEW(int8_t, slot + 1u) & 15);

    switch (state) {
    case 1u:
        if ((*VIEW(uint32_t, event_mask_addr) & mask_bit) == 0u) return;
        if (sound_can_trigger_flag(c, *VIEW(uint8_t, desc + 3u), cond_flag) == 0u) {
            *EDIT(uint32_t, event_mask_addr) &= ~mask_bit;
            return;
        }
        {
            int8_t delay = *VIEW(int8_t, desc + 12u);
            *EDIT(int8_t, slot + 2u) = delay;
            uint8_t jitter = *VIEW(uint8_t, desc + 13u);
            if (jitter != 0u) {
                delay = sound_jitter_i8(c, delay, jitter);
                *EDIT(int8_t, slot + 2u) = delay;
            }
            *EDIT(int8_t, slot + 1u) = (delay != 0) ? 2 : 3;
        }
        return;

    case 2u:
        {
            int8_t timer = *VIEW(int8_t, slot + 2u);
            if (timer != 0) {
                *EDIT(int8_t, slot + 2u) = (int8_t)(timer - 1);
            } else {
                *EDIT(int8_t, slot + 1u) = 3;
            }
        }
        return;

    case 3u:
        {
            uint32_t ch = sound_amb_chan_get(c, (int32_t)*VIEW(uint8_t, slot));
            if (ch != 0u) {
                if (sound_is_handle_allocated(c, *VIEW(uint32_t, ch + 4u)) == 0u) {
                    sound_amb_chan_free(c, (int32_t)*VIEW(uint8_t, slot));
                    *EDIT(int8_t, slot) = -1;
                    *EDIT(int8_t, slot + 1u) = 1;
                    *EDIT(uint32_t, event_mask_addr) &= ~mask_bit;
                    return;
                }
                if (sound_is_handle_active(c, *VIEW(uint32_t, ch + 4u)) == 0u) {
                    SPEND(47);
                    return;
                }
                int8_t flags = *VIEW(int8_t, slot + 1u);
                if ((flags & 16) != 0) {
                    *EDIT(int8_t, slot + 1u) = (int8_t)(flags & ~16);
                    uint16_t max_dist = *VIEW(uint16_t, desc + 4u);
                    uint32_t ok;
                    ON_STACK(4) {
                        ok = sound_update_3d(c, pos_addr, *VIEW(uint32_t, ch + 4u),
                                             *VIEW(int16_t, ch + 22u), *VIEW(int16_t, ch + 8u), max_dist);
                    }
                    if (ok != 0u) {
                        SPEND(75);
                        return;
                    }
                    sound_stop_handle(c, *VIEW(uint32_t, ch + 4u));
                    sound_amb_chan_free(c, (int32_t)*VIEW(uint8_t, slot));
                    *EDIT(int8_t, slot) = -1;
                    *EDIT(int8_t, slot + 1u) = 1;
                    *EDIT(uint32_t, event_mask_addr) &= ~mask_bit;
                } else {
                    *EDIT(int8_t, slot + 1u) = (int8_t)(flags | 16);
                }
                return;
            }

            ch = sound_amb_chan_alloc(c, slot);
            if (ch == 0u) {
                SPEND(20);
                return;
            }
            int16_t vol = (int16_t)*VIEW(uint8_t, desc + 10u);
            *EDIT(int16_t, ch + 8u) = vol;
            uint8_t vol_jit = *VIEW(uint8_t, desc + 11u);
            if (vol_jit != 0u) {
                vol = sound_jitter_vol(c, vol, vol_jit);
                *EDIT(int16_t, ch + 8u) = vol;
            }
            int16_t pitch = *VIEW(int16_t, desc + 6u);
            *EDIT(int16_t, ch + 22u) = pitch;
            int16_t pitch_jit = *VIEW(int16_t, desc + 8u);
            if (pitch_jit != 0) {
                pitch = sound_jitter_pitch(c, pitch, pitch_jit);
                *EDIT(int16_t, ch + 22u) = pitch;
            }
            int32_t pick = 0;
            int8_t num_sfx = *VIEW(int8_t, desc + 1u);
            if ((uint32_t)(int32_t)num_sfx > 1u) {
                pick = sound_pick_random_idx(c, (uint8_t)num_sfx);
            }
            uint16_t sfx_id = *VIEW(uint16_t, desc + 14u + (uint32_t)(pick * 2));
            uint16_t max_dist = *VIEW(uint16_t, desc + 4u);
            uint32_t handle;
            ON_STACK(4) {
                handle = sound_play_3d(c, pos_addr, sfx_id, pitch, vol, max_dist);
            }
            *EDIT(uint32_t, ch + 4u) = handle;
            if (handle == 0u) {
                sound_amb_chan_free(c, (int32_t)*VIEW(uint8_t, slot));
                *EDIT(int8_t, slot) = -1;
            }
        }
        return;

    default:
        *EDIT(int8_t, slot) = -1;
        *EDIT(int8_t, slot + 1u) = 1;
        *EDIT(int8_t, slot + 2u) = 0;
        return;
    }
}
PORT(8c0d7c40) {
    uint32_t desc = *VIEW(uint32_t, c->r[15]);
    sound_update_event_triggered(c, c->r[4], c->r[5], c->r[6], c->r[7], desc);
}

/* 0x8C0D6EE0: process all sound descriptors (0xBE 0xEF table) attached to an instance */
static void sound_process_instance_sounds(kr_ctx *c, uint32_t data_addr, uint32_t slots_addr,
                                          uint32_t pos_addr, uint32_t cond_flag,
                                          uint32_t event_mask_addr) {
    ENTER(0x8c0d6ee0u);
    FRAME(44);
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    if (*VIEW(int16_t, gt + GT_OFF_GAME_MODE) == 6 || data_addr == 0u || slots_addr == 0u) {
        return;
    }
    if (*VIEW(uint8_t, data_addr) != 0xBEu || *VIEW(uint8_t, data_addr + 1u) != 0xEFu) {
        return;
    }
    int32_t count = (int32_t)*VIEW(uint8_t, data_addr + 2u);
    uint32_t ptr = data_addr + 4u;
    if (count > 4) {
        c->r[4] = STR_ASSERT_SND_FILE;
        c->r[5] = 0x81u;
        CALL(FN_GAMEPAD_CLEAR);
    }
    for (int32_t i = 0; i < count; i++) {
        uint32_t type = *VIEW(uint8_t, ptr);
        if (type <= 8u) {
            uint32_t slot = slots_addr + (uint32_t)(i * 6);
            uint32_t n = *VIEW(uint8_t, ptr + 1u);
            if (type == 0u) {
                sound_update_periodic(c, pos_addr, cond_flag, slot, ptr);
                ptr += n * 2u + 18u;
            } else if (type == 1u) {
                sound_update_continuous(c, pos_addr, slot, ptr);
                ptr += n * 2u + 14u;
            } else {
                ON_STACK(4) {
                    sound_update_event_triggered(c, pos_addr, cond_flag, event_mask_addr, slot, ptr);
                }
                ptr += n * 2u + 14u;
            }
        }
        if (i + 1 < count) SPEND(95);
    }
}
PORT(8c0d6ee0) {
    uint32_t event_mask_addr = *VIEW(uint32_t, c->r[15]);
    sound_process_instance_sounds(c, c->r[4], c->r[5], c->r[6], c->r[7], event_mask_addr);
}

/* 0x8C0D7040: stop and release all instance sounds described by a 0xBE 0xEF table */
static void sound_stop_instance_sounds(kr_ctx *c, uint32_t data_addr, uint32_t slots_addr) {
    ENTER(0x8c0d7040u);
    FRAME(32);
    if (data_addr == 0u || slots_addr == 0u) return;
    if (*VIEW(uint8_t, data_addr) != 0xBEu || *VIEW(uint8_t, data_addr + 1u) != 0xEFu) return;

    int32_t count = (int32_t)*VIEW(uint8_t, data_addr + 2u);
    uint32_t ptr = data_addr + 4u;
    if (count > 4) {
        c->r[4] = STR_ASSERT_SND_FILE;
        c->r[5] = 0xB9u;
        CALL(FN_GAMEPAD_CLEAR);
    }
    for (int32_t i = 0; i < count; i++) {
        uint32_t type = *VIEW(uint8_t, ptr);
        if (type <= 8u) {
            uint32_t slot = slots_addr + (uint32_t)(i * 6);
            uint32_t n = *VIEW(uint8_t, ptr + 1u);
            ptr += n * 2u + ((type == 0u) ? 18u : 14u);
            uint32_t ch = sound_amb_chan_get(c, (int32_t)*VIEW(uint8_t, slot));
            if (ch != 0u) {
                if (type <= 1u) {
                    sound_stop_handle(c, *VIEW(uint32_t, ch + 4u));
                }
                sound_amb_chan_free(c, (int32_t)*VIEW(uint8_t, slot));
                *EDIT(int8_t, slot) = -1;
                *EDIT(int8_t, slot + 1u) = 0;
            }
        }
        if (i + 1 < count) SPEND(126);
    }
}
PORT(8c0d7040) { sound_stop_instance_sounds(c, c->r[4], c->r[5]); }

/* 0x8C0D7F80: trigger animation-frame SFX attached to an instance */
static void sound_trigger_anim_frame_sfx(kr_ctx *c, uint32_t inst) {
    ENTER(0x8c0d7f80u);
    FRAME(48);
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    if ((*VIEW(uint32_t, gt + GT_OFF_DEBUG_FLAGS) & 64u) != 0u) return;
    if ((*VIEW(uint32_t, inst + 0x18u) & 2048u) != 0u) return;

    uint32_t obj = *VIEW(uint32_t, inst + 0x1Cu);
    uint32_t anim_snd_tbl = *VIEW(uint32_t, obj + 0x30u);
    if (anim_snd_tbl == 0u) return;

    uint16_t anim_idx = *VIEW(uint16_t, inst + 0x6Eu);
    uint32_t tbl = *VIEW(uint32_t, anim_snd_tbl + ((uint32_t)anim_idx << 2));
    if (tbl == 0u) return;

    int32_t count = (int32_t)*VIEW(uint8_t, tbl + 1u);
    uint32_t entry = tbl + 4u;
    for (int32_t i = 0; i < count; i++) {
        if ((int32_t)*VIEW(uint8_t, entry) == (int32_t)*VIEW(int16_t, inst + 94u)) {
            uint16_t max_dist = *VIEW(uint16_t, tbl + 2u);
            uint16_t sfx_id = *VIEW(uint16_t, entry + 2u);
            int16_t pitch = *VIEW(int16_t, entry + 4u);
            uint8_t vol = *VIEW(uint8_t, entry + 1u);
            ON_STACK(4) {
                sound_play_3d(c, inst + 88u, sfx_id, pitch, vol, max_dist);
            }
        }
        entry += 6u;
        if (i + 1 < count) SPEND(32);
    }
}
PORT(8c0d7f80) { sound_trigger_anim_frame_sfx(c, c->r[4]); }

/* Shared 3D spatialization helper for 0x8C0D8060 (play) and 0x8C0D82E0 (update) */
static int32_t sound_spatialize_3d(kr_ctx *c, uint32_t pos_addr, int32_t max_dist,
                                   int32_t base_vol, int32_t base_pitch,
                                   int32_t *out_vol, uint32_t *out_pan, int32_t *out_pitch) {
    c->r[4] = 0u;
    CALL(FN_CAMERA_GET);
    uint32_t cam = c->r[0];

    CALL(FN_GET_PLAYER_COUNT);
    int32_t num_players = (int32_t)c->r[0];

    int32_t dx = (int32_t)*VIEW(int16_t, pos_addr) - (int32_t)*VIEW(int16_t, cam);
    int32_t dy = (int32_t)*VIEW(int16_t, pos_addr + 2u) - (int32_t)*VIEW(int16_t, cam + 2u);
    int32_t dz = (int32_t)*VIEW(int16_t, pos_addr + 4u) - (int32_t)*VIEW(int16_t, cam + 4u);
    c->r[4] = (uint32_t)(dx * dx + dy * dy + dz * dz);
    c->r[5] = 0u;
    CALL(FN_MATH_ISQRT);
    int32_t best_dist = (int32_t)c->r[0];
    int32_t best_dx = dx;
    int32_t best_dy = dy;
    uint32_t best_cam = cam;

    if (num_players > 1) {
        for (int32_t i = 1; i < num_players; i++) {
            c->r[4] = (uint32_t)i;
            CALL(FN_CAMERA_GET);
            uint32_t ci = c->r[0];
            int32_t ix = (int32_t)*VIEW(int16_t, pos_addr) - (int32_t)*VIEW(int16_t, ci);
            int32_t iy = (int32_t)*VIEW(int16_t, pos_addr + 2u) - (int32_t)*VIEW(int16_t, ci + 2u);
            int32_t iz = (int32_t)*VIEW(int16_t, pos_addr + 4u) - (int32_t)*VIEW(int16_t, ci + 4u);
            c->r[4] = (uint32_t)(ix * ix + iy * iy + iz * iz);
            c->r[5] = 0u;
            CALL(FN_MATH_ISQRT);
            int32_t d = (int32_t)c->r[0];
            if (d < best_dist) {
                best_dist = d;
                best_dx = ix;
                best_dy = iy;
                best_cam = ci;
            }
            if (i + 1 < num_players) SPEND(44);
        }
    }

    if (best_dist > max_dist) return 0;

    c->r[4] = (uint32_t)best_dy;
    c->r[5] = (uint32_t)best_dx;
    CALL(FN_MATH_ATAN2);
    int32_t ang = (((int32_t)*VIEW(int16_t, best_cam + 0x0Cu) - ((int32_t)c->r[0] + 1024)) + 0x2000) & 4095;
    uint32_t quad = (uint32_t)ang >> 10;
    int32_t sub = ang & 1023;

    int32_t step = b7_call_sdivsi3(c, max_dist, base_vol);
    int32_t vol = b7_call_sdivsi3(c, max_dist - best_dist, step);
    if (vol > 127) vol = 127;

    int32_t pitch = base_pitch;
    int32_t pan;
    switch (quad) {
    case 0u:
        pitch = (pitch + (sub >> 6)) - 15;
        pan = -(int32_t)((uint32_t)sub >> 4) + 63;
        break;
    case 1u:
        pitch = pitch + (sub >> 6);
        pan = (int32_t)((uint32_t)sub >> 4);
        break;
    case 2u:
        pitch = (pitch + 15) - (sub >> 6);
        pan = (int32_t)((uint32_t)sub >> 4) + 64;
        break;
    default:
        pitch = pitch - (sub >> 6);
        pan = -(int32_t)((uint32_t)sub >> 4) + 127;
        break;
    }

    int32_t dist_frac = b7_call_sdivsi3(c, best_dist << 8, max_dist);
    if (pan <= 63) {
        pan = -(((63 - pan) * dist_frac) >> 8) + 63;
    } else {
        pan = (((pan - 64) * dist_frac) >> 8) + 64;
    }

    *out_vol = vol;
    *out_pan = (uint32_t)pan;
    *out_pitch = pitch;
    return 1;
}

/* 0x8C0D8060: play a 3D-attenuated and panned sound effect relative to nearest camera */
static uint32_t sound_play_3d(kr_ctx *c, uint32_t pos_addr, uint32_t sfx_id,
                              int32_t pitch, int32_t vol, int32_t max_dist) {
    ENTER(0x8c0d8060u);
    FRAME(76);
    if (vol == 0) {
        c->r[4] = 0u;
        CALL(FN_CAMERA_GET);
        CALL(FN_GET_PLAYER_COUNT);
        return 0u;
    }
    if (max_dist == 0) {
        c->r[4] = 0u;
        CALL(FN_CAMERA_GET);
        CALL(FN_GET_PLAYER_COUNT);
        return sound_play_sfx_ex(c, sfx_id, vol, 64u, (uint32_t)pitch);
    }

    int32_t out_vol, out_pitch;
    uint32_t out_pan;
    if (!sound_spatialize_3d(c, pos_addr, max_dist, vol, pitch, &out_vol, &out_pan, &out_pitch)) {
        return 0u;
    }
    return sound_play_sfx_ex(c, sfx_id, out_vol, out_pan, (uint32_t)out_pitch);
}
PORT(8c0d8060) {
    int32_t max_dist = *VIEW(int32_t, c->r[15]);
    c->r[0] = sound_play_3d(c, c->r[4], c->r[5], (int32_t)c->r[6], (int32_t)c->r[7], max_dist);
}

/* 0x8C0D82E0: update a playing 3D sound handle relative to nearest camera */
static uint32_t sound_update_3d(kr_ctx *c, uint32_t pos_addr, uint32_t handle,
                                int32_t pitch, int32_t vol, int32_t max_dist) {
    ENTER(0x8c0d82e0u);
    FRAME(76);
    if (vol == 0) {
        c->r[4] = 0u;
        CALL(FN_CAMERA_GET);
        CALL(FN_GET_PLAYER_COUNT);
        return 0u;
    }
    if (max_dist == 0) {
        c->r[4] = 0u;
        CALL(FN_CAMERA_GET);
        CALL(FN_GET_PLAYER_COUNT);
        return handle;
    }

    int32_t out_vol, out_pitch;
    uint32_t out_pan;
    if (!sound_spatialize_3d(c, pos_addr, max_dist, vol, pitch, &out_vol, &out_pan, &out_pitch)) {
        return 0u;
    }
    return sound_update_voice_params(c, handle, out_vol, out_pan, (uint32_t)out_pitch);
}
PORT(8c0d82e0) {
    int32_t max_dist = *VIEW(int32_t, c->r[15]);
    c->r[0] = sound_update_3d(c, c->r[4], c->r[5], (int32_t)c->r[6], (int32_t)c->r[7], max_dist);
}

/* 0x8C0D8540: dispatch sound signal op (25 or 86) and return next signal pointer */
static uint32_t sound_handle_signal_op(kr_ctx *c, uint32_t sig) {
    ENTER(0x8c0d8540u);
    FRAME(12);
    uint32_t op = *VIEW(uint32_t, sig + 4u);
    uint32_t words;
    if (op == 25u) {
        c->r[4] = *VIEW(uint32_t, sig + 8u);
        c->r[5] = *VIEW(uint32_t, sig + 12u);
        sound_stub_nop(c);
        words = 2u;
    } else if (op == 86u) {
        c->r[4] = *VIEW(uint32_t, sig + 8u);
        c->r[5] = *VIEW(uint32_t, sig + 12u);
        sound_stub_call_8b00(c);
        words = 2u;
    } else {
        words = 1u;
    }
    return sig + ((words + 2u) << 2);
}
PORT(8c0d8540) { c->r[0] = sound_handle_signal_op(c, c->r[4]); }

/* 0x8C0D85C0: callback no-op preserving r0 */
PORT(8c0d85c0) { ENTER(0x8c0d85c0u); }
