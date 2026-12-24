/* OpenMagicalRacingTour's port: MEMPACK bump allocator and OBTABLE object/script lookup.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "mrt_port.h"

typedef struct {
    uint32_t cur;
    uint32_t left;
} mrt_mempack_pool;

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
