/* OpenMagicalRacingTour: native VMU backup library glue (US V1.001).
 *
 * Katana's runtime/lib/kr_backup.c implements the Shinobi 1.43 backup operations
 * directly against the Maple memory-unit images without crossing the Maple bus.
 * This file provides the game-specific service registration (buInit/buExit) and
 * the four synchronous query routines MRT calls that kr_backup.h does not expose
 * directly (buIsReady, buIsFormat, buGetFreeBlk, buGetFileSize).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "kr/kr_backup.h"
#include "kr/kr_lib.h"
#include "kr/kr_maple.h"
#include "kr/kr_state.h"

#include <string.h>

#define SET_SERVICE  0x8C05139Eu    /* peripheral service table setter: R4 slot, R5 fn */
#define SERVICE_SLOT 0x8C05A144u    /* backup library's service slot number */
#define SERVICE      0x8C049AE0u    /* mrt_backup_serve, by native/backup-us-v1.001.csv */

#define DRIVES       8u
#define BLOCK        512u
#define ROOT_BLOCK   255u
#define FAT_BLOCK    254u
#define DIR_BLOCK    253u
#define USER_BLOCKS  200u
#define GAME_AREA    128u
#define FAT_FREE     0xFFFCu

static uint8_t mrt_mounted[DRIVES];
static int state_registered;

static uint8_t *unit_of(unsigned d) {
    return d < DRIVES ? kr_maple_memory_image(d / 2u, d % 2u + 1u) : NULL;
}

static unsigned get16(const uint8_t *p) {
    return (unsigned)p[0] | ((unsigned)p[1] << 8);
}

static int drive_busy(unsigned d) {
    kr_ctx probe = {0};
    probe.r[4] = d;
    kr_backup_stat(&probe);
    return probe.r[0] != 0;
}

/* Probe kr_backup's internal mounted flag without reading guest RAM (r5 = 0). */
static int probe_mounted(unsigned d) {
    kr_ctx probe = {0};
    probe.r[4] = d;
    probe.r[5] = 0;
    kr_backup_exists(&probe);
    return probe.r[0] != KR_BACKUP_NOT_READY && probe.r[0] != KR_BACKUP_BUSY;
}

static uint32_t check_ready_and_formatted(unsigned d, uint8_t **out_unit) {
    uint8_t *u = unit_of(d);
    *out_unit = u;
    if (!u || !mrt_mounted[d]) {
        if (d < DRIVES && !u) mrt_mounted[d] = 0;
        return KR_BACKUP_NOT_READY;
    }
    for (unsigned i = 0; i < 16u; i++) {
        if (u[ROOT_BLOCK * BLOCK + i] != 0x55u) return KR_BACKUP_UNFORMATTED;
    }
    return 0;
}

/* 0x8C049990: buInit(poll, drives, mount_on_insert, complete_cb) -> 0 */
void mrt_backup_start(kr_ctx *c) {
    uint32_t drives = c->r[5], mount = c->r[6], started = c->r[7];
    memset(mrt_mounted, 0, sizeof mrt_mounted);
    if (!state_registered) {
        kr_state_block("mrt-backup-mounted", mrt_mounted, sizeof mrt_mounted, KR_STATE_GAME);
        state_registered = 1;
    }
    kr_backup_start(drives, mount != 0);
    kr_lib_call(c, SET_SERVICE, kr_read32(c, SERVICE_SLOT), SERVICE, 0, 0);
    if (started) kr_lib_call(c, started, 0, 0, 0, 0);
    c->r[0] = 0;
}

/* 0x8C049A72: buExit() -> -1 if busy, else 0 */
void mrt_backup_stop(kr_ctx *c) {
    if (kr_backup_busy()) {
        c->r[0] = 0xFFFFFFFFu;
        return;
    }
    kr_lib_call(c, SET_SERVICE, kr_read32(c, SERVICE_SLOT), 0, 0, 0);
    kr_backup_finish();
    memset(mrt_mounted, 0, sizeof mrt_mounted);
    c->r[0] = 0;
}

/* 0x8C049AE0: once-a-frame backup service */
void mrt_backup_serve(kr_ctx *c) {
    kr_backup_serve(c);
    for (unsigned d = 0; d < DRIVES; d++) {
        if (!unit_of(d)) {
            mrt_mounted[d] = 0;
        } else if (!drive_busy(d)) {
            mrt_mounted[d] = probe_mounted(d) ? 1u : 0u;
        }
    }
}

/* 0x8C04A584: buMount(drive, work, size) */
void mrt_backup_mount(kr_ctx *c) {
    unsigned d = c->r[4];
    kr_backup_mount(c);
    if (d < DRIVES && c->r[0] == 0) mrt_mounted[d] = 1;
}

/* 0x8C049C9C: buUnmount(drive) */
void mrt_backup_unmount(kr_ctx *c) {
    unsigned d = c->r[4];
    kr_backup_unmount(c);
    if (d < DRIVES && c->r[0] == 0) mrt_mounted[d] = 0;
}

/* 0x8C049C1A: buIsReady(drive) -> 1 if connected and mounted, else 0 */
void mrt_backup_is_ready(kr_ctx *c) {
    unsigned d = c->r[4];
    c->r[0] = (unit_of(d) != NULL && mrt_mounted[d]) ? 1u : 0u;
}

/* 0x8C049CC4: buIsFormat(drive) -> 0, NOT_READY, or UNFORMATTED */
void mrt_backup_is_format(kr_ctx *c) {
    uint8_t *u = NULL;
    c->r[0] = check_ready_and_formatted(c->r[4], &u);
}

/* 0x8C049DB2: buGetFreeBlk(drive, mode) -> free block count, or negative error */
void mrt_backup_free_blocks(kr_ctx *c) {
    unsigned d = c->r[4], mode = c->r[5];
    if (drive_busy(d)) {
        c->r[0] = KR_BACKUP_BUSY;
        return;
    }
    uint8_t *u = NULL;
    uint32_t err = check_ready_and_formatted(d, &u);
    if (err) {
        c->r[0] = err;
        return;
    }
    unsigned count = 0;
    if (mode == 1u) {
        while (count < GAME_AREA && get16(u + FAT_BLOCK * BLOCK + 2u * count) == FAT_FREE) count++;
    } else {
        for (unsigned b = 0; b < USER_BLOCKS; b++) {
            if (get16(u + FAT_BLOCK * BLOCK + 2u * b) == FAT_FREE) count++;
        }
    }
    c->r[0] = count;
}

/* 0x8C04A29C: buGetFileSize(drive, name) -> size in blocks, or negative error */
void mrt_backup_file_size(kr_ctx *c) {
    unsigned d = c->r[4];
    if (drive_busy(d)) {
        c->r[0] = KR_BACKUP_BUSY;
        return;
    }
    uint8_t *u = NULL;
    uint32_t err = check_ready_and_formatted(d, &u);
    if (err) {
        c->r[0] = err;
        return;
    }
    char name[13];
    unsigned len = 0;
    uint32_t addr = c->r[5];
    while (len < 12u && addr) {
        char ch = (char)kr_read8(c, addr + len);
        if (!ch) break;
        name[len++] = ch;
    }
    name[len] = 0;
    for (unsigned i = 0; i < USER_BLOCKS; i++) {
        const uint8_t *e = u + (DIR_BLOCK - i / 16u) * BLOCK + 32u * (i % 16u);
        if (e[0] != 0x33u && e[0] != 0xCCu) continue;
        unsigned elen = 0;
        while (elen < 12u && e[4u + elen]) elen++;
        if (elen == len && memcmp(e + 4u, name, len) == 0) {
            c->r[0] = get16(e + 24u);
            return;
        }
    }
    c->r[0] = KR_BACKUP_NOT_FOUND;
}
