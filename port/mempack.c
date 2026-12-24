/* OpenMagicalRacingTour's port: MEMPACK bump allocator and OBTABLE object/script lookup.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "mrt_port.h"

#define SY_MALLOC_FN            0x8C0495EEu
#define PRINTF_FN               0x8C0E48D8u
#define MEMPACK_BASE_ADDR       0x8C1CED50u
#define MEMPACK_SIZE_ADDR       0x8C1CED54u
#define MSG_MEMPACK_INIT        0x8C118174u
#define MSG_MEMPACK_PUSH_ERR    0x8C118194u
#define MSG_MEMPACK_POP_ERR     0x8C1181BCu

typedef struct {
    uint32_t cur;
    uint32_t left;
} mrt_mempack_pool;

/* 0x8C090A40: MEMPACK_Init — allocate 4 MiB (+slack) bump arena via syMalloc */
PORT(8c090a40) {
    ENTER(0x8c090a40u);
    c->r[4] = 0x00433333u;
    CALL(SY_MALLOC_FN);
    uint32_t base = c->r[0];
    *EDIT(uint32_t, MEMPACK_BASE_ADDR) = base;
    *EDIT(uint32_t, MRT_MEMPACK_INDEX_ADDR) = 0u;
    *EDIT(uint32_t, MRT_MEMPACK_POOLS_ADDR + 0u) = base;
    *EDIT(uint32_t, MEMPACK_SIZE_ADDR) = 0x00400000u;
    *EDIT(uint32_t, MRT_MEMPACK_POOLS_ADDR + 4u) = 0x00400000u;
    FRAME(8);
    *EDIT(uint32_t, c->r[15] + 0u) = MSG_MEMPACK_INIT;
    *EDIT(uint32_t, c->r[15] + 4u) = 0x00400000u;
    CALL(PRINTF_FN);
}

/* 0x8C090B20: MEMPACK_Push — save current pool cursor onto allocator stack (max depth 32) */
PORT(8c090b20) {
    ENTER(0x8c090b20u);
    uint32_t idx = *VIEW(uint32_t, MRT_MEMPACK_INDEX_ADDR);
    if (idx <= 31u) {
        uint32_t cur = *VIEW(uint32_t, MRT_MEMPACK_POOLS_ADDR + idx * 8u);
        uint32_t left = *VIEW(uint32_t, MRT_MEMPACK_POOLS_ADDR + idx * 8u + 4u);
        *EDIT(uint32_t, MRT_MEMPACK_POOLS_ADDR + (idx + 1u) * 8u) = cur;
        *EDIT(uint32_t, MRT_MEMPACK_POOLS_ADDR + (idx + 1u) * 8u + 4u) = left;
        *EDIT(uint32_t, MRT_MEMPACK_INDEX_ADDR) = idx + 1u;
    } else {
        FRAME(4);
        *EDIT(uint32_t, c->r[15]) = MSG_MEMPACK_PUSH_ERR;
        CALL(PRINTF_FN);
    }
}

/* 0x8C090BC0: MEMPACK_Pop — restore previous allocator stack mark */
PORT(8c090bc0) {
    ENTER(0x8c090bc0u);
    uint32_t idx = *VIEW(uint32_t, MRT_MEMPACK_INDEX_ADDR);
    if (idx != 0u) {
        *EDIT(uint32_t, MRT_MEMPACK_INDEX_ADDR) = idx - 1u;
    } else {
        FRAME(4);
        *EDIT(uint32_t, c->r[15]) = MSG_MEMPACK_POP_ERR;
        CALL(PRINTF_FN);
    }
}

/* 0x8C090AA0: MEMPACK_Malloc(bytes) -> 4-byte aligned pointer from active pool */
static uint32_t mempack_malloc(kr_ctx *c, uint32_t bytes) {
    ENTER(0x8c090aa0u);
    uint32_t idx = *VIEW(uint32_t, MRT_MEMPACK_INDEX_ADDR);
    mrt_mempack_pool *pool = EDIT(mrt_mempack_pool, MRT_MEMPACK_POOLS_ADDR + idx * 8u);
    uint32_t aligned = (bytes + 3u) & ~3u;
    uint32_t ptr = pool->cur;
    pool->cur = ptr + aligned;
    pool->left -= aligned;
    *EDIT(uint32_t, MRT_MEMPACK_LAST_ADDR) = aligned;
    return ptr;
}
PORT(8c090aa0) {
    c->r[0] = mempack_malloc(c, c->r[4]);
}

/* 0x8C090AE0: MEMPACK_FreeLast(bytes) — rewinds active pool by 4-byte aligned size */
static void mempack_free_last(kr_ctx *c, uint32_t bytes) {
    ENTER(0x8c090ae0u);
    uint32_t idx = *VIEW(uint32_t, MRT_MEMPACK_INDEX_ADDR);
    mrt_mempack_pool *pool = EDIT(mrt_mempack_pool, MRT_MEMPACK_POOLS_ADDR + idx * 8u);
    uint32_t aligned = bytes & ~3u;
    pool->cur -= aligned;
    pool->left += aligned;
}
PORT(8c090ae0) {
    mempack_free_last(c, c->r[4]);
}

/* 0x8C090C40: OBTABLE_FindObject(name8_ptr) -> Object* matching 8-byte name or 0 */
static uint32_t obtable_find_object(kr_ctx *c, uint32_t name_addr) {
    ENTER(0x8c090c40u);
    if (!name_addr) return 0u;
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    uint32_t level = *VIEW(uint32_t, gt + 0x60u);
    uint32_t table = *VIEW(uint32_t, level + 0x3Cu);
    if (*VIEW(uint32_t, table) == table) return 0u;

    uint32_t want0 = *VIEW(uint32_t, name_addr);
    uint32_t want1 = *VIEW(uint32_t, name_addr + 4u);
    uint32_t entry = table;
    for (;;) {
        uint32_t obj = *VIEW(uint32_t, entry);
        if (obj) {
            uint32_t obj_name = *VIEW(uint32_t, obj + 0x28u);
            if (*VIEW(uint32_t, obj_name) == want0 &&
                *VIEW(uint32_t, obj_name + 4u) == want1) {
                return obj;
            }
        }
        entry += 4u;
        if (*VIEW(uint32_t, entry) == table) return 0u;
        SPEND(16);
    }
}
PORT(8c090c40) {
    c->r[0] = obtable_find_object(c, c->r[4]);
}

/* 0x8C090D60: OBTABLE_ClearObjectTablePointers() */
static void obtable_clear_scripts(kr_ctx *c) {
    ENTER(0x8c090d60u);
    uint32_t entry = MRT_SCRIPT_TABLE_ADDR;
    if (!*VIEW(uint32_t, entry)) return;
    for (;;) {
        *EDIT(uint32_t, entry + 4u) = 0u;
        entry += 8u;
        if (!*VIEW(uint32_t, entry)) return;
        SPEND(6);
    }
}
PORT(8c090d60) {
    obtable_clear_scripts(c);
}

/* 0x8C090FC0: OBTABLE_RegisterScript(name8_ptr, fn_ptr) */
static void obtable_register_script(kr_ctx *c, uint32_t name_addr, uint32_t fn_ptr) {
    ENTER(0x8c090fc0u);
    if (!fn_ptr) return;
    uint32_t entry = MRT_SCRIPT_TABLE_ADDR;
    if (!*VIEW(uint32_t, entry)) return;
    uint32_t want0 = *VIEW(uint32_t, name_addr);
    uint32_t want1 = *VIEW(uint32_t, name_addr + 4u);
    for (;;) {
        uint32_t sym = *VIEW(uint32_t, entry);
        if (*VIEW(uint32_t, sym) == want0 && *VIEW(uint32_t, sym + 4u) == want1) {
            *EDIT(uint32_t, entry + 4u) = fn_ptr;
            return;
        }
        entry += 8u;
        if (!*VIEW(uint32_t, entry)) return;
        SPEND(17);
    }
}
PORT(8c090fc0) {
    obtable_register_script(c, c->r[4], c->r[5]);
}

/* ---- fixed-block free-list pool & pointer relocation (0x8C097360..0x8C097480) ----------------- */

/* 0x8C097360: initialize fixed-size pool (pool, count, item_size) */
PORT(8c097360) {
    ENTER(0x8c097360u);
    uint32_t pool = c->r[4], count = c->r[5], item_size = c->r[6];
    *EDIT(uint32_t, pool + 0x0Cu) = mempack_malloc(c, count * item_size);
    *EDIT(uint32_t, pool + 0x08u) = mempack_malloc(c, count + count);
    *EDIT(int16_t,  pool + 0x00u) = (int16_t)item_size;
    *EDIT(int16_t,  pool + 0x04u) = (int16_t)count;
    c->r[4] = pool;
    CALL(0x8c0973c0u);
}

/* 0x8C0973C0: reset fixed-size pool free-index table */
PORT(8c0973c0) {
    ENTER(0x8c0973c0u);
    uint32_t pool = c->r[4];
    *EDIT(int16_t, pool + 2u) = 0;
    int32_t count = (uint16_t)*VIEW(int16_t, pool + 4u);
    uint32_t table = *VIEW(uint32_t, pool + 8u);
    for (int32_t i = 0; i < count; i++) {
        if (i > 0) SPEND(9);
        *EDIT(int16_t, table + ((uint32_t)i << 1)) = (int16_t)i;
    }
}

/* 0x8C097400: allocate one block from fixed-size pool */
PORT(8c097400) {
    ENTER(0x8c097400u);
    uint32_t pool = c->r[4];
    int16_t top = *VIEW(int16_t, pool + 2u);
    uint32_t table = *VIEW(uint32_t, pool + 8u);
    uint16_t idx = (uint16_t)*VIEW(int16_t, table + ((uint32_t)(uint16_t)top << 1));
    *EDIT(int16_t, pool + 2u) = (int16_t)(top + 1);
    uint32_t item_size = (uint16_t)*VIEW(int16_t, pool + 0u);
    c->r[0] = *VIEW(uint32_t, pool + 0x0Cu) + item_size * idx;
}

/* 0x8C097440: return a block to fixed-size pool */
PORT(8c097440) {
    ENTER(0x8c097440u);
    uint32_t pool = c->r[4], ptr = c->r[5];
    uint32_t item_size = (uint16_t)*VIEW(int16_t, pool + 0u);
    int32_t idx = mrt_sdiv(c, (int32_t)(ptr - *VIEW(uint32_t, pool + 0x0Cu)), (int32_t)item_size);
    int16_t top = (int16_t)(*VIEW(int16_t, pool + 2u) - 1);
    *EDIT(int16_t, pool + 2u) = top;
    uint32_t table = *VIEW(uint32_t, pool + 8u);
    *EDIT(int16_t, table + ((uint32_t)(uint16_t)top << 1)) = (int16_t)idx;
}

/* 0x8C097480: apply pointer relocation list (reloc_hdr, base, delta) */
PORT(8c097480) {
    ENTER(0x8c097480u);
    uint32_t hdr = c->r[4], base = c->r[5], delta = c->r[6];
    uint32_t cur = *VIEW(uint32_t, hdr + 4u);
    uint32_t end = cur + (*VIEW(uint32_t, hdr) << 2);
    uint32_t start = cur;
    for (; cur < end; cur += 4u) {
        if (cur > start) SPEND(12);
        int32_t off = *VIEW(int32_t, cur);
        if (off < 0) off += 3;
        uint32_t addr = base + (uint32_t)(off & ~3);
        *EDIT(uint32_t, addr) = *VIEW(uint32_t, addr) + delta;
    }
}
