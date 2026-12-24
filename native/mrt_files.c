/* OpenMagicalRacingTour: native GD-ROM file & CDDA library glue (US V1.001).
 *
 * Katana's runtime/lib/kr_files.c replaces Shinobi 1.43 gdFs 1.07 directly over the
 * extracted track files / disc image, retiring GD-ROM BIOS drive commands. This glue
 * registers and unregisters the once-a-frame and drive-event chain handlers in MRT's
 * system chain table (syChainAddHandler 0x8C0489E8 / syChainDeleteHandler 0x8C048CF0).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "kr/kr_files.h"
#include "kr/kr_lib.h"

#include <stdlib.h>

#define CALL_ON_EVENT 0x8C0489E8u    /* syChainAddHandler(event, fn, priority, arg) */
#define CALL_NO_MORE  0x8C048CF0u    /* syChainDeleteHandler(handle) */
#define FRAME_CALL    0x8C05BBC0u    /* stored VBLANK chain handle */
#define DRIVE_CALL    0x8C05BBC4u    /* stored GD-ROM IRQ chain handle */
#define EVERY_FRAME   0x900u
#define DRIVE_EVENT   0xA40u
#define ON_FRAME      0x8C04514Cu    /* kr_files_frame, by native/files-us-v1.001.csv */
#define ON_DRIVE      0x8C045132u    /* kr_files_interrupt, by native/files-us-v1.001.csv */

/* 0x8C045494: gdFsInit_impl(files, work, entries, dir_buf) */
void mrt_files_start(kr_ctx *c) {
    uint32_t arg[4] = {c->r[4], c->r[5], c->r[6], c->r[7]};
    if (!kr_read32(c, FRAME_CALL))
        kr_write32(c, FRAME_CALL, kr_lib_call(c, CALL_ON_EVENT, EVERY_FRAME, ON_FRAME, 80, arg[1]));
    if (!kr_read32(c, DRIVE_CALL))
        kr_write32(c, DRIVE_CALL, kr_lib_call(c, CALL_ON_EVENT, DRIVE_EVENT, ON_DRIVE, 16, arg[1]));
    for (int i = 0; i < 4; i++) c->r[4 + i] = arg[i];
    kr_files_instant(getenv("MRT_INSTANT_FILES") != NULL);
    kr_files_start(c);
}

/* 0x8C04569C: gdFsFinish_impl() */
void mrt_files_finish(kr_ctx *c) {
    for (uint32_t at = FRAME_CALL; at <= DRIVE_CALL; at += 4) {
        uint32_t call = kr_read32(c, at);
        if (call) kr_lib_call(c, CALL_NO_MORE, call, 0, 0, 0);
        kr_write32(c, at, 0);
    }
    kr_files_finish(c);
}
