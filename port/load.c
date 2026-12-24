/* OpenMagicalRacingTour's port: disc file loading and texture pack loaders.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "mrt_port.h"

#define GDFS_CLOSE_FN       0x8C04439Cu
#define GDFS_GET_SIZE_FN    0x8C0443D4u
#define GDFS_READ_FN        0x8C0444C6u
#define GDFS_OPEN_FN        0x8C044C7Eu
#define SY_MALLOC_FN        0x8C0495EEu
#define SY_FREE_FN          0x8C0496A0u
#define DEBUG_PRINT_FN      0x8C05CFC0u
#define GAMEPAD_CLEAR_FN    0x8C085B40u
#define MEMPACK_MALLOC_FN   0x8C090AA0u
#define MEMPACK_FREELAST_FN 0x8C090AE0u
#define RELOC_FIXUP_FN      0x8C097480u
#define TEX_CLEAR_FN        0x8C0AE500u
#define TEX_ALLOC_TABLE_FN  0x8C0AE5E0u
#define TEX_LOAD_ONE_FN     0x8C0AE6A0u

#define LEVEL_SCRIPTS_TABLE 0x8C191360u
#define TEX_TABLE_PTR_ADDR  0x8C14B700u
#define MSG_OPEN_FAIL       0x8C118B34u
#define MSG_READ_FAIL       0x8C118B4Cu
#define MSG_PACK_FAIL       0x8C118B64u
#define MSG_TEX_FAIL        0x8C118B80u

/* 0x8C08E8C0: LOAD_LoadScriptCode — attach statically linked level script table */
PORT(8c08e8c0) {
    ENTER(0x8c08e8c0u);
    *EDIT(uint32_t, c->r[4] + 0xECu) = LEVEL_SCRIPTS_TABLE;
}

/* 0x8C08E8E0: LOAD_LoadRelocBinary — load, relocate, compact, and trim a relocatable .bin file */
PORT(8c08e8e0) {
    ENTER(0x8c08e8e0u);
    CALL(0x8c09f720u);
    uint32_t base = c->r[0];
    if (base == 0u) CALL(GAMEPAD_CLEAR_FN);

    int32_t count = *VIEW(int32_t, base);
    int32_t hdr_words = count + 512;
    if (hdr_words < 0) hdr_words += 511;
    uint32_t pad_words = (uint32_t)(hdr_words & ~511);

    FRAME(8);
    uint32_t hdr = c->r[15];
    *EDIT(int32_t,  hdr + 0u) = count;
    *EDIT(uint32_t, hdr + 4u) = base + 4u;
    uint32_t payload = base + (pad_words << 2);
    c->r[4] = hdr;
    c->r[5] = payload;
    c->r[6] = base;
    CALL(RELOC_FIXUP_FN);

    uint32_t total_words = *VIEW(uint32_t, MRT_MEMPACK_LAST_ADDR) >> 2;
    uint32_t copy_end = base + ((total_words - pad_words) << 2);
    uint32_t dst = base, src = payload;
    for (; dst < copy_end; dst += 4u, src += 4u) {
        if (dst > base) SPEND(5);
        *EDIT(uint32_t, dst) = *VIEW(uint32_t, src);
    }
    c->r[4] = pad_words << 2;
    CALL(MEMPACK_FREELAST_FN);
    c->r[0] = base;
}

/* 0x8C09F640: load a whole file into syMalloc buffer (optional out_size in r5) */
PORT(8c09f640) {
    ENTER(0x8c09f640u);
    uint32_t filename = c->r[4];
    uint32_t out_size = c->r[5];
    FRAME(16);
    uint32_t size_slot = c->r[15] + 12u;

    c->r[4] = filename;
    c->r[5] = 0u;
    CALL(GDFS_OPEN_FN);
    uint32_t fh = c->r[0];
    if (fh == 0u) {
        *EDIT(uint32_t, c->r[15] + 0u) = MSG_OPEN_FAIL;
        *EDIT(uint32_t, c->r[15] + 4u) = filename;
        CALL(DEBUG_PRINT_FN);
        c->r[0] = 0u;
        return;
    }

    c->r[4] = fh;
    c->r[5] = size_slot;
    CALL(GDFS_GET_SIZE_FN);

    uint32_t fsize = *VIEW(uint32_t, size_slot);
    c->r[4] = (fsize + 2047u) & ~2047u;
    CALL(SY_MALLOC_FN);
    uint32_t buf = c->r[0];
    if (buf != 0u) {
        c->r[4] = fh;
        c->r[5] = *VIEW(uint32_t, size_slot);
        c->r[6] = buf;
        CALL(GDFS_READ_FN);
        if (c->r[0] != 0u) {
            *EDIT(uint32_t, c->r[15] + 0u) = MSG_READ_FAIL;
            *EDIT(uint32_t, c->r[15] + 4u) = filename;
            CALL(DEBUG_PRINT_FN);
        }
    }
    if (buf != 0u && out_size != 0u) {
        *EDIT(uint32_t, out_size) = *VIEW(uint32_t, size_slot);
    }
    c->r[4] = fh;
    CALL(GDFS_CLOSE_FN);
    c->r[0] = buf;
}

/* 0x8C09F720: load a whole file into MEMPACK_Malloc buffer (freeing via syFree on read failure) */
PORT(8c09f720) {
    ENTER(0x8c09f720u);
    uint32_t filename = c->r[4];
    FRAME(8);
    uint32_t size_slot = c->r[15];

    c->r[4] = filename;
    c->r[5] = 0u;
    CALL(GDFS_OPEN_FN);
    uint32_t fh = c->r[0];
    if (fh == 0u) {
        c->r[0] = 0u;
        return;
    }

    c->r[4] = fh;
    c->r[5] = size_slot;
    CALL(GDFS_GET_SIZE_FN);

    uint32_t fsize = *VIEW(uint32_t, size_slot);
    c->r[4] = (fsize + 2047u) & ~2047u;
    CALL(MEMPACK_MALLOC_FN);
    uint32_t buf = c->r[0];
    if (buf != 0u) {
        c->r[4] = fh;
        c->r[5] = *VIEW(uint32_t, size_slot);
        c->r[6] = buf;
        CALL(GDFS_READ_FN);
        if (c->r[0] != 0u) {
            c->r[4] = buf;
            CALL(SY_FREE_FN);
            buf = 0u;
        }
    }
    c->r[4] = fh;
    CALL(GDFS_CLOSE_FN);
    c->r[0] = buf;
}

/* 0x8C09F7C0: load packed texture archive into global texture table */
PORT(8c09f7c0) {
    ENTER(0x8c09f7c0u);
    uint32_t filename = c->r[4];
    FRAME(24);
    uint32_t cursor_slot = c->r[15] + 20u;

    CALL(TEX_CLEAR_FN);
    c->r[4] = filename;
    CALL(0x8c09f720u);
    uint32_t data = c->r[0];
    *EDIT(uint32_t, cursor_slot) = data;
    if (data == 0u) {
        *EDIT(uint32_t, c->r[15] + 0u) = MSG_PACK_FAIL;
        *EDIT(uint32_t, c->r[15] + 4u) = filename;
        CALL(DEBUG_PRINT_FN);
        return;
    }

    int32_t count = *VIEW(int32_t, data);
    c->r[4] = (uint32_t)count;
    CALL(TEX_ALLOC_TABLE_FN);
    *EDIT(uint32_t, cursor_slot) = *VIEW(uint32_t, cursor_slot) + 4u;
    for (int32_t i = 0; i < count; i++) {
        if (i > 0) SPEND(11);
        uint32_t tbl = *VIEW(uint32_t, TEX_TABLE_PTR_ADDR);
        c->r[4] = cursor_slot;
        c->r[5] = *VIEW(uint32_t, tbl + ((uint32_t)i << 2));
        CALL(TEX_LOAD_ONE_FN);
        if (c->r[0] != 0u) {
            *EDIT(uint32_t, c->r[15] + 0u) = MSG_TEX_FAIL;
            *EDIT(uint32_t, c->r[15] + 4u) = c->r[0];
            *EDIT(uint32_t, c->r[15] + 8u) = filename;
            *EDIT(uint32_t, c->r[15] + 12u) = (uint32_t)i;
            CALL(DEBUG_PRINT_FN);
            return;
        }
    }
}
