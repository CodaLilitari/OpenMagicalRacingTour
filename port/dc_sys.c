/* OpenMagicalRacingTour's port: Dreamcast VMU backup wrappers, Maple controller
 * polling/mapping, debug font/console, and system init/shutdown.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "mrt_port.h"

/* Library and external game addresses */
#define FN_PD_GET_PERIPHERAL         0x8C046D06u
#define FN_PD_GET_PERIPH_INFO        0x8C046D78u
#define FN_SY_MALLOC                 0x8C0495EEu
#define FN_SY_FREE                   0x8C0496A0u
#define FN_BU_INIT                   0x8C049990u
#define FN_BU_SET_COMPLETE_CB        0x8C049C02u
#define FN_BU_SET_PROGRESS_CB        0x8C049C08u
#define FN_BU_IS_READY               0x8C049C1Au
#define FN_BU_UNMOUNT                0x8C049C9Cu
#define FN_BU_STAT_MOUNT             0x8C049CC4u
#define FN_BU_GET_DISK_INFO          0x8C049D84u
#define FN_BU_GET_DISK_FREE          0x8C049DB2u
#define FN_BU_IS_EXIST_FILE          0x8C04A1ACu
#define FN_BU_STAT                   0x8C04A20Cu
#define FN_BU_GET_FILE_SIZE          0x8C04A29Cu
#define FN_BU_LOAD_FILE              0x8C04A330u
#define FN_BU_SAVE_FILE              0x8C04A388u
#define FN_BU_INIT_WORK              0x8C04A584u
#define FN_BU_MAKE_VMS_HEADER        0x8C04EC08u
#define FN_BU_CALC_VMS_BLOCKS        0x8C04EE00u
#define FN_SY_RTC_GET_DATE           0x8C0E33D2u
#define FN_MEMCPY                    0x8C0E47B0u
#define FN_MEMSET                    0x8C0E4870u
#define FN_STRCPY                    0x8C0E4A9Cu

/* VMU backup manager globals */
#define BU_INIT_COUNT_ADDR           0x8C191D80u
#define BU_DRIVES_ADDR               0x8C191D84u  /* 8 entries * 96 bytes */
#define BU_MOUNTED_MASK_ADDR         0x8C1A8114u
#define BU_READY_MASK_ADDR           0x8C1A8118u
#define BU_ATTACH_MASK_ADDR          0x8C1A811Cu
#define BU_CHECK_MASK_ADDR           0x8C1A8120u
#define BU_INIT_WORK_MASK_ADDR       0x8C1A8124u
#define BU_HAS_SAVE_MASK_ADDR        0x8C1A8128u

/* Controller / pad globals */
#define PAD_PRIMARY_PORT_ADDR        0x8C13BCD0u
#define PAD_LAST_MENU_HASH_ADDR      0x8C13BCD4u
#define PAD_BUTTON_MAP_PTR_ADDR      0x8C13BD50u
#define PAD_GAME_MODE_ADDR           0x8C13CE78u
#define PAD_PREV_MERGED_ADDR         0x8C192084u  /* uint32_t[4] */
#define PAD_PREV_RAW_ADDR            0x8C192098u  /* uint32_t[4] */
#define PAD_PAUSE_STATE_ADDR         0x8C1920A8u  /* uint32_t[4] */
#define PAD_PORT_MAP_ADDR            0x8C1920B8u  /* int32_t[4] */
#define PAD_LAST_POLL_TIME_ADDR      0x8C1A892Cu
#define PAD_LAST_ACTIVE_TIME_ADDR    0x8C1A8930u

#define STR_VMS_SHORT_DESC           0x8C0F74D4u  /* "WDworldquest:MRT" */
#define STR_VMS_LONG_DESC            0x8C0F74E8u  /* "Walt Disney World Quest:MRT     " */
#define STR_VMS_SAVE_NAME            0x8C0F750Cu  /* "WDWORLDQ_MRT" */
#define PAD_TYPE_TABLE_ADDR          0x8C0F751Cu  /* { uint32_t type, mask }[4] */
#define VMS_ICON_DATA_ADDR           0x8C13BAA0u
#define VMS_ICON_PAL_ADDR            0x8C13BCA0u

static inline uint32_t bu_drive_slot(uint32_t drive) {
    return BU_DRIVES_ADDR + drive * 96u;
}

/* 0x8C05E380: initialize VMU backup subsystem (ref-counted) */
static void vmu_init(kr_ctx *c) {
    ENTER(0x8c05e380u);
    FRAME(8);
    uint32_t cnt = *VIEW(uint32_t, BU_INIT_COUNT_ADDR) + 1u;
    *EDIT(uint32_t, BU_INIT_COUNT_ADDR) = cnt;
    if (cnt == 1u) {
        c->r[4] = BU_DRIVES_ADDR;
        c->r[5] = 0u;
        c->r[6] = 0x300u;
        CALL(FN_MEMSET);

        c->r[4] = 122u;
        c->r[5] = 0xFFu;
        c->r[6] = 0u;
        c->r[7] = 0x8C05EDC0u;
        CALL(FN_BU_INIT);
    }
}
PORT(8c05e380) { vmu_init(c); }

/* 0x8C05E420: return bitmask of drives with slot[+76] ready flag set */
static uint32_t vmu_get_ready_mask(kr_ctx *c) {
    ENTER(0x8c05e420u);
    FRAME(4);
    uint32_t mask = 0u;
    for (int i = 0; i < 8; i++) {
        uint32_t flag = *VIEW(uint32_t, BU_DRIVES_ADDR + (uint32_t)i * 96u + 76u);
        mask |= (flag << (uint32_t)i);
        if (i < 7) SPEND(7);
    }
    return mask;
}
PORT(8c05e420) { c->r[0] = vmu_get_ready_mask(c); }

/* 0x8C05E460: poll VMU drive status and optionally report op/error */
static uint32_t vmu_poll_status(kr_ctx *c, uint32_t drive, uint32_t out_op, uint32_t out_err) {
    ENTER(0x8c05e460u);
    FRAME(12);
    uint32_t slot = bu_drive_slot(drive);
    uint32_t err = *VIEW(uint32_t, slot + 4u);
    uint32_t op = *VIEW(uint32_t, slot + 92u);
    if (out_err != 0u) *EDIT(uint32_t, out_err) = err;
    if (out_op != 0u) *EDIT(uint32_t, out_op) = op;
    c->r[4] = drive;
    CALL(FN_BU_STAT);
    return (c->r[0] == 0xFFFFFFFFu) ? 0u : 1u;
}
PORT(8c05e460) { c->r[0] = vmu_poll_status(c, c->r[4], c->r[6], c->r[7]); }

/* 0x8C05E4C0: allocate and initialize VMU backup work buffer for a drive */
static void vmu_mount_drive(kr_ctx *c, uint32_t drive) {
    ENTER(0x8c05e4c0u);
    FRAME(24);
    uint32_t slot = bu_drive_slot(drive);
    if (*VIEW(uint32_t, slot + 80u) != 0u) {
        *EDIT(uint32_t, slot + 4u) = 0u;
        return;
    }
    uint32_t work_size = *VIEW(uint32_t, slot + 84u);
    c->r[4] = work_size;
    CALL(FN_SY_MALLOC);
    uint32_t buf = c->r[0];
    *EDIT(uint32_t, slot + 80u) = buf;

    c->r[4] = drive;
    c->r[5] = buf;
    c->r[6] = *VIEW(uint32_t, slot + 84u);
    CALL(FN_BU_INIT_WORK);
    *EDIT(uint32_t, slot + 4u) = c->r[0];
}
PORT(8c05e4c0) { vmu_mount_drive(c, c->r[4]); }

/* 0x8C05E540: unmount a VMU drive and free its work buffer */
static void vmu_unmount_drive(kr_ctx *c, uint32_t drive) {
    ENTER(0x8c05e540u);
    FRAME(20);
    uint32_t slot = bu_drive_slot(drive);
    if (*VIEW(uint32_t, slot + 80u) != 0u) {
        c->r[4] = drive;
        CALL(FN_BU_UNMOUNT);
        if (c->r[0] == 0u) {
            c->r[4] = *VIEW(uint32_t, slot + 80u);
            CALL(FN_SY_FREE);
            c->r[4] = drive;
            CALL(0x8C05ECE0u);
        }
    }
}
PORT(8c05e540) { vmu_unmount_drive(c, c->r[4]); }

/* 0x8C05E5A0: no-op stub */
static void vmu_noop_e5a0(kr_ctx *c) {
    ENTER(0x8c05e5a0u);
    FRAME(4);
}
PORT(8c05e5a0) { vmu_noop_e5a0(c); }

/* 0x8C05E5C0: no-op stub */
static void vmu_noop_e5c0(kr_ctx *c) {
    ENTER(0x8c05e5c0u);
    FRAME(4);
}
PORT(8c05e5c0) { vmu_noop_e5c0(c); }

/* 0x8C05E5E0: check drive readiness and wait for mount status */
static uint32_t vmu_check_drive(kr_ctx *c, uint32_t drive) {
    ENTER(0x8c05e5e0u);
    FRAME(24);
    uint32_t slot = bu_drive_slot(drive);
    c->r[4] = drive;
    CALL(FN_BU_IS_READY);
    *EDIT(uint32_t, slot + 92u) = 1u;
    if (c->r[0] != 0u) {
        for (;;) {
            c->r[4] = drive;
            CALL(FN_BU_STAT_MOUNT);
            if (c->r[0] != 0xFFFFFFFFu) break;
            SPEND(5);
        }
        *EDIT(uint32_t, slot + 4u) = c->r[0];
    } else {
        *EDIT(uint32_t, slot + 4u) = 0xFFFFFF01u;
    }
    return 1u;
}
PORT(8c05e5e0) { c->r[0] = vmu_check_drive(c, c->r[4]); }

/* 0x8C05E660: probe VMU drive and record op code 2 */
static uint32_t vmu_probe_drive(kr_ctx *c, uint32_t drive) {
    ENTER(0x8c05e660u);
    FRAME(16);
    uint32_t slot = bu_drive_slot(drive);
    c->r[4] = drive;
    CALL(0x8C05E5E0u);
    *EDIT(uint32_t, slot + 92u) = 2u;
    return 1u;
}
PORT(8c05e660) { c->r[0] = vmu_probe_drive(c, c->r[4]); }

/* 0x8C05E6A0: load save file (or slice) from VMU drive */
static uint32_t vmu_load_file(kr_ctx *c, uint32_t drive, uint32_t fname, uint32_t dst, uint32_t offset) {
    uint32_t req_size = *VIEW(uint32_t, c->r[15]);
    ENTER(0x8c05e6a0u);
    FRAME(48);
    uint32_t slot = bu_drive_slot(drive);

    c->r[4] = drive;
    c->r[5] = fname;
    CALL(FN_BU_GET_FILE_SIZE);
    int32_t blocks = (int32_t)c->r[0];
    if (blocks < 0) {
        *EDIT(uint32_t, slot + 92u) = 3u;
        *EDIT(uint32_t, slot + 4u) = (uint32_t)blocks;
        return 1u;
    }

    uint32_t file_bytes = (uint32_t)blocks << 9;
    if (req_size < file_bytes) {
        c->r[4] = file_bytes;
        CALL(FN_SY_MALLOC);
        uint32_t tmp = c->r[0];
        for (;;) {
            c->r[4] = drive;
            c->r[5] = fname;
            c->r[6] = tmp;
            c->r[7] = (uint32_t)blocks;
            CALL(FN_BU_LOAD_FILE);
            if (c->r[0] != 0xFFFFFFFFu) break;
            SPEND(8);
        }
        *EDIT(uint32_t, slot + 4u) = c->r[0];
        if (c->r[0] == 0u) {
            for (;;) {
                c->r[4] = drive;
                c->r[5] = 0u;
                c->r[6] = 0u;
                c->r[7] = 0u;
                CALL(0x8C05E460u);
                if (c->r[0] != 0u) break;
                SPEND(8);
            }
            uint32_t hdr = 96u;
            uint32_t icon_cnt = *VIEW(uint16_t, tmp + 64u);
            if (icon_cnt != 0u) {
                hdr += 32u + (icon_cnt << 9);
            }
            c->r[4] = dst;
            c->r[5] = tmp + hdr + offset;
            c->r[6] = req_size;
            CALL(FN_MEMCPY);
        }
        c->r[4] = tmp;
        CALL(FN_SY_FREE);
    } else {
        for (;;) {
            c->r[4] = drive;
            c->r[5] = fname;
            c->r[6] = dst;
            c->r[7] = (uint32_t)blocks;
            CALL(FN_BU_LOAD_FILE);
            if (c->r[0] != 0xFFFFFFFFu) break;
            SPEND(8);
        }
        *EDIT(uint32_t, slot + 4u) = c->r[0];
    }
    *EDIT(uint32_t, slot + 92u) = 3u;
    return 1u;
}
PORT(8c05e6a0) { c->r[0] = vmu_load_file(c, c->r[4], c->r[5], c->r[6], c->r[7]); }

/* 0x8C05E7C0: write save file (update existing or create new) */
static uint32_t vmu_save_file(kr_ctx *c, uint32_t drive, uint32_t fname, uint32_t src, uint32_t offset) {
    uint32_t size = *VIEW(uint32_t, c->r[15]);
    ENTER(0x8c05e7c0u);
    FRAME(36);
    uint32_t slot = bu_drive_slot(drive);

    c->r[4] = drive;
    c->r[5] = fname;
    CALL(FN_BU_IS_EXIST_FILE);
    if (c->r[0] == 0u) {
        ON_STACK(4) {
            *EDIT(uint32_t, c->r[15]) = size;
            c->r[4] = drive;
            c->r[5] = fname;
            c->r[6] = src;
            c->r[7] = offset;
            CALL(0x8C05EA20u);
        }
    } else {
        c->r[4] = drive;
        c->r[5] = fname;
        c->r[6] = src;
        c->r[7] = size;
        CALL(0x8C05E860u);
    }
    *EDIT(uint32_t, slot + 92u) = 4u;
    return 1u;
}
PORT(8c05e7c0) { c->r[0] = vmu_save_file(c, c->r[4], c->r[5], c->r[6], c->r[7]); }

/* 0x8C05E860: create a brand-new VMS save file with header + icon */
static void vmu_create_save(kr_ctx *c, uint32_t drive, uint32_t fname, uint32_t src, uint32_t size) {
    ENTER(0x8c05e860u);
    FRAME(164);
    uint32_t slot = bu_drive_slot(drive);

    c->r[4] = size;
    CALL(0x8C05ED80u);
    int32_t blocks = (int32_t)c->r[0];
    if (blocks < 0) return;

    *EDIT(uint32_t, BU_CHECK_MASK_ADDR) |= (1u << drive);
    c->r[4] = drive;
    CALL(0x8C05EC80u);
    if ((int32_t)c->r[0] < blocks) {
        *EDIT(uint32_t, slot + 4u) = 0xFFFFFF04u;
        return;
    }

    c->r[4] = (uint32_t)blocks << 9;
    CALL(FN_SY_MALLOC);
    uint32_t buf = c->r[0];
    if (buf == 0u) {
        *EDIT(uint32_t, slot + 4u) = 0xFFFF0000u;
        return;
    }

    uint32_t date_addr = IN_FRAME(96);
    c->r[4] = date_addr;
    CALL(FN_SY_RTC_GET_DATE);

    c->r[4] = IN_FRAME(0);
    c->r[5] = 0u;
    c->r[6] = 96u;
    CALL(FN_MEMSET);

    for (uint32_t i = 0u; i < 4u; i++) {
        *EDIT(uint32_t, IN_FRAME(i * 4u)) = *VIEW(uint32_t, STR_VMS_SHORT_DESC + i * 4u);
    }
    *EDIT(uint8_t, IN_FRAME(16)) = *VIEW(uint8_t, STR_VMS_SHORT_DESC + 16u);

    c->r[4] = IN_FRAME(18);
    c->r[5] = STR_VMS_LONG_DESC;
    c->r[6] = 33u;
    CALL(FN_MEMCPY);

    c->r[4] = IN_FRAME(52);
    c->r[5] = fname;
    CALL(FN_STRCPY);

    *EDIT(uint32_t, IN_FRAME(68)) = VMS_ICON_PAL_ADDR;
    *EDIT(uint32_t, IN_FRAME(72)) = VMS_ICON_DATA_ADDR;
    *EDIT(uint16_t, IN_FRAME(76)) = 1u;
    *EDIT(uint16_t, IN_FRAME(78)) = 1u;
    *EDIT(uint32_t, IN_FRAME(80)) = 0u;
    *EDIT(uint16_t, IN_FRAME(84)) = 0u;
    *EDIT(uint32_t, IN_FRAME(88)) = src;
    *EDIT(uint32_t, IN_FRAME(92)) = size;

    c->r[4] = buf;
    c->r[5] = IN_FRAME(0);
    CALL(FN_BU_MAKE_VMS_HEADER);
    int32_t hdr_blocks = (int32_t)c->r[0];
    if (hdr_blocks < 0) {
        c->r[4] = buf;
        CALL(FN_SY_FREE);
        return;
    }

    uint32_t res;
    for (;;) {
        ON_STACK(8) {
            *EDIT(uint32_t, c->r[15]) = date_addr;
            *EDIT(uint32_t, c->r[15] + 4u) = 0x80000000u;
            c->r[4] = drive;
            c->r[5] = fname;
            c->r[6] = buf;
            c->r[7] = (uint32_t)hdr_blocks;
            CALL(FN_BU_SAVE_FILE);
            res = c->r[0];
        }
        if (res != 0xFFFFFFFFu) break;
        SPEND(17);
    }
    *EDIT(uint32_t, slot + 4u) = res;
    c->r[4] = buf;
    CALL(FN_SY_FREE);
}
PORT(8c05e860) { vmu_create_save(c, c->r[4], c->r[5], c->r[6], c->r[7]); }

/* 0x8C05EA20: read-modify-write an existing VMS save file */
static void vmu_update_save(kr_ctx *c, uint32_t drive, uint32_t fname, uint32_t src, uint32_t offset) {
    uint32_t size = *VIEW(uint32_t, c->r[15]);
    ENTER(0x8c05ea20u);
    FRAME(60);
    uint32_t slot = bu_drive_slot(drive);

    c->r[4] = drive;
    c->r[5] = fname;
    CALL(FN_BU_GET_FILE_SIZE);
    int32_t blocks = (int32_t)c->r[0];
    *EDIT(uint32_t, BU_CHECK_MASK_ADDR) |= (1u << drive);
    if (blocks < 0) {
        *EDIT(uint32_t, slot + 4u) = (uint32_t)blocks;
        return;
    }

    uint32_t file_bytes = (uint32_t)blocks << 9;
    c->r[4] = file_bytes;
    CALL(FN_SY_MALLOC);
    uint32_t buf = c->r[0];

    ON_STACK(4) {
        *EDIT(uint32_t, c->r[15]) = file_bytes;
        c->r[4] = drive;
        c->r[5] = fname;
        c->r[6] = buf;
        c->r[7] = 0u;
        CALL(0x8C05E6A0u);
    }
    if (*VIEW(uint32_t, slot + 4u) != 0u) {
        c->r[4] = buf;
        CALL(FN_SY_FREE);
        return;
    }

    for (;;) {
        c->r[4] = drive;
        c->r[5] = 0u;
        c->r[6] = 0u;
        c->r[7] = 0u;
        CALL(0x8C05E460u);
        if (c->r[0] != 0u) break;
        SPEND(9);
    }

    uint32_t hdr = 96u;
    uint32_t icon_cnt = *VIEW(uint16_t, buf + 64u);
    if (icon_cnt != 0u) {
        hdr += 32u + (icon_cnt << 9);
    }
    c->r[4] = buf + hdr + offset;
    c->r[5] = src;
    c->r[6] = size;
    CALL(FN_MEMCPY);

    uint32_t date_addr = IN_FRAME(0);
    c->r[4] = date_addr;
    CALL(FN_SY_RTC_GET_DATE);

    uint32_t res;
    for (;;) {
        ON_STACK(8) {
            *EDIT(uint32_t, c->r[15]) = date_addr;
            *EDIT(uint32_t, c->r[15] + 4u) = 0x80000000u;
            c->r[4] = drive;
            c->r[5] = fname;
            c->r[6] = buf;
            c->r[7] = (uint32_t)blocks;
            CALL(FN_BU_SAVE_FILE);
            res = c->r[0];
        }
        if (res != 0xFFFFFFFFu) break;
        SPEND(13);
    }
    *EDIT(uint32_t, slot + 4u) = res;
    c->r[4] = buf;
    CALL(FN_SY_FREE);
}
PORT(8c05ea20) { vmu_update_save(c, c->r[4], c->r[5], c->r[6], c->r[7]); }

/* 0x8C05EB60: set drive op=5, err=0 */
static uint32_t vmu_stub_op5(kr_ctx *c, uint32_t drive) {
    ENTER(0x8c05eb60u);
    FRAME(8);
    uint32_t slot = bu_drive_slot(drive);
    *EDIT(uint32_t, slot + 92u) = 5u;
    *EDIT(uint32_t, slot + 4u) = 0u;
    return 0u;
}
PORT(8c05eb60) { c->r[0] = vmu_stub_op5(c, c->r[4]); }

/* 0x8C05EBA0: return 1 if save file exists on VMU drive, else 0 */
static uint32_t vmu_file_exists(kr_ctx *c, uint32_t drive, uint32_t fname) {
    ENTER(0x8c05eba0u);
    FRAME(8);
    c->r[4] = drive;
    c->r[5] = fname;
    CALL(FN_BU_GET_FILE_SIZE);
    return (~c->r[0]) >> 31;
}
PORT(8c05eba0) { c->r[0] = vmu_file_exists(c, c->r[4], c->r[5]); }

/* 0x8C05EBC0: set drive op=7, err=0 */
static uint32_t vmu_stub_op7(kr_ctx *c, uint32_t drive) {
    ENTER(0x8c05ebc0u);
    FRAME(8);
    uint32_t slot = bu_drive_slot(drive);
    *EDIT(uint32_t, slot + 92u) = 7u;
    *EDIT(uint32_t, slot + 4u) = 0u;
    return 0u;
}
PORT(8c05ebc0) { c->r[0] = vmu_stub_op7(c, c->r[4]); }

/* 0x8C05EC00: set drive op=8, err=0 */
static uint32_t vmu_stub_op8(kr_ctx *c, uint32_t drive) {
    ENTER(0x8c05ec00u);
    FRAME(8);
    uint32_t slot = bu_drive_slot(drive);
    *EDIT(uint32_t, slot + 92u) = 8u;
    *EDIT(uint32_t, slot + 4u) = 0u;
    return 0u;
}
PORT(8c05ec00) { c->r[0] = vmu_stub_op8(c, c->r[4]); }

/* 0x8C05EC40: set drive op=6, err=0 */
static uint32_t vmu_stub_op6(kr_ctx *c, uint32_t drive) {
    ENTER(0x8c05ec40u);
    FRAME(8);
    uint32_t slot = bu_drive_slot(drive);
    *EDIT(uint32_t, slot + 92u) = 6u;
    *EDIT(uint32_t, slot + 4u) = 0u;
    return 0u;
}
PORT(8c05ec40) { c->r[0] = vmu_stub_op6(c, c->r[4]); }

/* 0x8C05EC80: query free blocks on VMU drive */
static uint32_t vmu_get_free_blocks(kr_ctx *c, uint32_t drive) {
    ENTER(0x8c05ec80u);
    FRAME(16);
    uint32_t slot = bu_drive_slot(drive);
    c->r[4] = drive;
    c->r[5] = 0u;
    CALL(FN_BU_GET_DISK_FREE);
    int32_t free_blks = (int32_t)c->r[0];
    *EDIT(uint32_t, slot + 92u) = 10u;
    *EDIT(uint32_t, slot + 4u) = (free_blks > 0) ? 0u : (uint32_t)free_blks;
    return (uint32_t)free_blks;
}
PORT(8c05ec80) { c->r[0] = vmu_get_free_blocks(c, c->r[4]); }

/* 0x8C05ECE0: clear per-drive info fields after unmount */
static void vmu_clear_slot(kr_ctx *c, uint32_t drive) {
    ENTER(0x8c05ece0u);
    FRAME(8);
    uint32_t slot = bu_drive_slot(drive);
    *EDIT(uint16_t, slot + 0u) = 0u;
    *EDIT(uint16_t, slot + 2u) = 0u;
    for (uint32_t off = 8u; off <= 72u; off += 4u) {
        *EDIT(uint32_t, slot + off) = 0u;
    }
    *EDIT(uint32_t, slot + 80u) = 0u;
}
PORT(8c05ece0) { vmu_clear_slot(c, c->r[4]); }

/* 0x8C05ED80: compute required VMU blocks for payload size */
static uint32_t vmu_calc_blocks(kr_ctx *c, uint32_t size) {
    ENTER(0x8c05ed80u);
    FRAME(8);
    c->r[4] = 1u;
    c->r[5] = 0u;
    c->r[6] = size;
    CALL(FN_BU_CALC_VMS_BLOCKS);
    return (c->r[0] == 0xFFFFFF00u) ? 0xFFFFFFFFu : c->r[0];
}
PORT(8c05ed80) { c->r[0] = vmu_calc_blocks(c, c->r[4]); }

/* 0x8C05EDC0: buInit ready callback — register complete & progress callbacks */
static void vmu_init_callback(kr_ctx *c) {
    ENTER(0x8c05edc0u);
    FRAME(8);
    c->r[4] = 0x8C05EE00u;
    CALL(FN_BU_SET_COMPLETE_CB);
    c->r[4] = 0x8C05EF80u;
    CALL(FN_BU_SET_PROGRESS_CB);
}
PORT(8c05edc0) { vmu_init_callback(c); }

/* 0x8C05EE00: buSetCompleteCallback handler */
static uint32_t vmu_complete_callback(kr_ctx *c, uint32_t drive, uint32_t op, uint32_t stat) {
    ENTER(0x8c05ee00u);
    FRAME(28);
    uint32_t slot = bu_drive_slot(drive);
    uint32_t bit = 1u << drive;

    if (op == 2u) {
        uint32_t work = *VIEW(uint32_t, slot + 80u);
        if (work != 0u) {
            c->r[4] = work;
            CALL(FN_SY_FREE);
        }
        c->r[4] = drive;
        CALL(0x8C05ECE0u);
        *EDIT(uint32_t, slot + 76u) = 0u;
        uint32_t inv = ~bit;
        *EDIT(uint32_t, BU_ATTACH_MASK_ADDR) &= inv;
        *EDIT(uint32_t, BU_INIT_WORK_MASK_ADDR) &= inv;
        *EDIT(uint32_t, BU_READY_MASK_ADDR) &= inv;
        *EDIT(uint32_t, BU_CHECK_MASK_ADDR) &= inv;
        *EDIT(uint32_t, BU_HAS_SAVE_MASK_ADDR) &= inv;
        *EDIT(uint32_t, BU_MOUNTED_MASK_ADDR) &= inv;
    } else if (op == 18u) {
        *EDIT(uint32_t, slot + 76u) = 1u;
        *EDIT(uint32_t, slot + 88u) = stat;
        *EDIT(uint32_t, slot + 84u) = (stat << 9) + 32u;
        *EDIT(uint32_t, BU_ATTACH_MASK_ADDR) |= bit;
        *EDIT(uint32_t, BU_INIT_WORK_MASK_ADDR) |= bit;
    } else if (op == 1u) {
        if (stat == 0u) {
            *EDIT(uint16_t, slot) = 1u;
            c->r[4] = drive;
            c->r[5] = slot + 20u;
            CALL(FN_BU_GET_DISK_INFO);
            if (c->r[0] == 0u) {
                *EDIT(uint16_t, slot + 2u) = 1u;
                if ((*VIEW(uint32_t, BU_READY_MASK_ADDR) & bit) == 0u) {
                    *EDIT(uint32_t, BU_CHECK_MASK_ADDR) |= bit;
                }
            }
            *EDIT(uint32_t, slot + 4u) = 0u;
            *EDIT(uint32_t, BU_READY_MASK_ADDR) |= bit;
        }
    } else {
        *EDIT(uint32_t, slot + 4u) = stat;
        c->r[4] = drive;
        c->r[5] = slot + 20u;
        CALL(FN_BU_GET_DISK_INFO);
    }

    *EDIT(uint32_t, slot + 16u) = 0u;
    return 0u;
}
PORT(8c05ee00) { c->r[0] = vmu_complete_callback(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C05EF80: buSetProgressCallback handler */
static uint32_t vmu_progress_callback(kr_ctx *c, uint32_t drive, uint32_t op, uint32_t count, uint32_t max) {
    ENTER(0x8c05ef80u);
    FRAME(8);
    uint32_t slot = bu_drive_slot(drive);
    *EDIT(uint32_t, slot + 8u) = count;
    *EDIT(uint32_t, slot + 12u) = max;
    *EDIT(uint32_t, slot + 16u) = op;
    return 0u;
}
PORT(8c05ef80) { c->r[0] = vmu_progress_callback(c, c->r[4], c->r[5], c->r[6], c->r[7]); }

/* 0x8C05EFC0: per-frame VMU mount and save-presence maintenance */
static void vmu_update(kr_ctx *c) {
    ENTER(0x8c05efc0u);
    FRAME(36);
    if (*VIEW(uint32_t, BU_INIT_WORK_MASK_ADDR) != 0u) {
        uint32_t bit = 1u;
        for (int i = 0; i < 8; i++, bit <<= 1) {
            if ((*VIEW(uint32_t, BU_INIT_WORK_MASK_ADDR) & bit) != 0u) {
                *EDIT(uint32_t, BU_INIT_WORK_MASK_ADDR) &= ~bit;
                c->r[4] = (uint32_t)i;
                CALL(0x8C05E4C0u);
            }
            if (i < 7) SPEND(16);
        }
    }

    if (*VIEW(uint32_t, BU_CHECK_MASK_ADDR) != 0u) {
        uint32_t bit = 1u;
        for (int i = 0; i < 8; i++, bit <<= 1) {
            if ((*VIEW(uint32_t, BU_CHECK_MASK_ADDR) & bit) != 0u) {
                c->r[4] = (uint32_t)i;
                CALL(FN_BU_STAT);
                if (c->r[0] != 0xFFFFFFFFu) {
                    *EDIT(uint32_t, BU_CHECK_MASK_ADDR) &= ~bit;
                    c->r[4] = (uint32_t)i;
                    c->r[5] = STR_VMS_SAVE_NAME;
                    CALL(0x8C05EBA0u);
                    if (c->r[0] != 0u) {
                        *EDIT(uint32_t, BU_HAS_SAVE_MASK_ADDR) |= bit;
                        *EDIT(uint32_t, BU_MOUNTED_MASK_ADDR) |= bit;
                    } else {
                        c->r[4] = (uint32_t)i;
                        CALL(0x8C05EC80u);
                        if (c->r[0] != 0u) {
                            *EDIT(uint32_t, BU_HAS_SAVE_MASK_ADDR) &= ~bit;
                            *EDIT(uint32_t, BU_MOUNTED_MASK_ADDR) |= bit;
                        } else {
                            *EDIT(uint32_t, BU_HAS_SAVE_MASK_ADDR) &= ~bit;
                            *EDIT(uint32_t, BU_MOUNTED_MASK_ADDR) &= ~bit;
                        }
                    }
                }
            }
            if (i < 7) SPEND(51);
        }
    }
}
PORT(8c05efc0) { vmu_update(c); }

/* 0x8C05F0E0: classify a Maple peripheral snapshot into controller type ID */
static uint32_t pad_classify_device(kr_ctx *c, uint32_t periph) {
    ENTER(0x8c05f0e0u);
    FRAME(4);
    uint32_t info = *VIEW(uint32_t, periph + 48u);
    uint32_t type = *VIEW(uint32_t, info);
    if (type == 0u) return 0u;
    if ((type & 0x40u) != 0u) return 5u;
    if ((type & 0x80u) != 0u) return 4u;
    if ((type & 1u) != 0u) {
        uint32_t support = *VIEW(uint32_t, periph + 4u);
        for (int i = 0; i < 4; i++) {
            uint32_t entry = PAD_TYPE_TABLE_ADDR + (uint32_t)i * 8u;
            uint32_t req = *VIEW(uint32_t, entry + 4u);
            if ((support & req) == req) {
                SPEND(29);
                return *VIEW(uint32_t, entry);
            }
            if (i < 3) SPEND(10);
        }
    }
    return 7u;
}
PORT(8c05f0e0) { c->r[0] = pad_classify_device(c, c->r[4]); }

/* 0x8C05F180: reset per-pad pause-button state machine */
static void pad_reset_pause_state(kr_ctx *c) {
    ENTER(0x8c05f180u);
    FRAME(4);
    for (int i = 0; i < 4; i++) {
        *EDIT(uint32_t, PAD_PAUSE_STATE_ADDR + (uint32_t)i * 4u) = 0u;
        if (i < 3) SPEND(4);
    }
}
PORT(8c05f180) { pad_reset_pause_state(c); }

/* 0x8C05F1A0: remap raw Dreamcast buttons through active button-map table */
static void pad_remap_buttons(kr_ctx *c, uint32_t dst, uint32_t port, uint32_t cur, uint32_t trig) {
    uint32_t rel = *VIEW(uint32_t, c->r[15]);
    uint32_t map = *VIEW(uint32_t, c->r[15] + 4u);
    ENTER(0x8c05f1a0u);
    FRAME(32);

    /* Apply bit mapping: dst[0] |= out_bit if cur & mask; dst[1] |= out_bit if (trig | rel) & mask */
    uint32_t m;
    m = *VIEW(uint32_t, map + 0u);
    if (m & cur) *EDIT(uint32_t, dst) |= 0x0001u;
    if (m & trig) *EDIT(uint32_t, dst + 4u) |= 0x0001u;
    if (m & rel) *EDIT(uint32_t, dst + 4u) |= 0x0001u;

    m = *VIEW(uint32_t, map + 8u);
    if (m & cur) *EDIT(uint32_t, dst) |= 0x0004u;
    if (m & trig) *EDIT(uint32_t, dst + 4u) |= 0x0004u;
    if (m & rel) *EDIT(uint32_t, dst + 4u) |= 0x0004u;

    m = *VIEW(uint32_t, map + 12u);
    if (m & cur) *EDIT(uint32_t, dst) |= 0x0008u;
    if (m & trig) *EDIT(uint32_t, dst + 4u) |= 0x0008u;
    if (m & rel) *EDIT(uint32_t, dst + 4u) |= 0x0008u;

    m = *VIEW(uint32_t, map + 4u);
    if (m & cur) *EDIT(uint32_t, dst) |= 0x0002u;
    if (m & trig) *EDIT(uint32_t, dst + 4u) |= 0x0002u;
    if (m & rel) *EDIT(uint32_t, dst + 4u) |= 0x0002u;

    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    int16_t mode104 = *VIEW(int16_t, gt + 0x18104u);
    int16_t level100 = *VIEW(int16_t, gt + 0x18100u);
    if (mode104 == 6 || (uint32_t)(int32_t)level100 > 12u) {
        if (level100 == 13) {
            *EDIT(uint32_t, PAD_PAUSE_STATE_ADDR + port * 4u) = 0u;
        }
        m = *VIEW(uint32_t, map + 16u);
        if (m & cur) *EDIT(uint32_t, dst) |= 0x0010u;
        if (m & trig) *EDIT(uint32_t, dst + 4u) |= 0x0010u;
        if (m & rel) *EDIT(uint32_t, dst + 4u) |= 0x0010u;
    } else {
        uint32_t pstate_addr = PAD_PAUSE_STATE_ADDR + port * 4u;
        uint32_t pstate = *VIEW(uint32_t, pstate_addr);
        m = *VIEW(uint32_t, map + 16u);
        if (pstate == 0u) {
            if (m & cur) *EDIT(uint32_t, dst) |= 0x0010u;
            if (m & trig) *EDIT(uint32_t, dst + 4u) |= 0x0010u;
            if (m & rel) *EDIT(uint32_t, dst + 4u) |= 0x0010u;
            if (m & trig) {
                *EDIT(uint32_t, pstate_addr) = *VIEW(uint32_t, pstate_addr) + 1u;
            }
        } else if (pstate == 1u) {
            if (m & trig) {
                *EDIT(uint32_t, pstate_addr) = 2u;
            }
        } else if (pstate == 2u) {
            if (m & trig) {
                if (m & cur) *EDIT(uint32_t, dst) |= 0x0010u;
                if (m & trig) *EDIT(uint32_t, dst + 4u) |= 0x0010u;
                if (m & rel) *EDIT(uint32_t, dst + 4u) |= 0x0010u;
                *EDIT(uint32_t, pstate_addr) = 0u;
            } else {
                cur |= m;
                if (m & cur) *EDIT(uint32_t, dst) |= 0x0800u;
                if (m & trig) *EDIT(uint32_t, dst + 4u) |= 0x0800u;
                if (m & rel) *EDIT(uint32_t, dst + 4u) |= 0x0800u;
            }
        }
    }

    m = *VIEW(uint32_t, map + 20u);
    if (m & cur) *EDIT(uint32_t, dst) |= 0x0020u;
    if (m & trig) *EDIT(uint32_t, dst + 4u) |= 0x0020u;
    if (m & rel) *EDIT(uint32_t, dst + 4u) |= 0x0020u;

    m = *VIEW(uint32_t, map + 24u);
    if (m & cur) *EDIT(uint32_t, dst) |= 0x0040u;
    if (m & trig) *EDIT(uint32_t, dst + 4u) |= 0x0040u;
    if (m & rel) *EDIT(uint32_t, dst + 4u) |= 0x0040u;

    m = *VIEW(uint32_t, map + 28u);
    if (m & cur) *EDIT(uint32_t, dst) |= 0x0080u;
    if (m & trig) *EDIT(uint32_t, dst + 4u) |= 0x0080u;
    if (m & rel) *EDIT(uint32_t, dst + 4u) |= 0x0080u;

    m = *VIEW(uint32_t, map + 32u);
    if (m & cur) *EDIT(uint32_t, dst) |= 0x0100u;
    if (m & trig) *EDIT(uint32_t, dst + 4u) |= 0x0100u;
    if (m & rel) *EDIT(uint32_t, dst + 4u) |= 0x0100u;

    m = *VIEW(uint32_t, map + 40u);
    if (m & cur) *EDIT(uint32_t, dst) |= 0x0200u;
    if (m & trig) *EDIT(uint32_t, dst + 4u) |= 0x0200u;
    if (m & rel) *EDIT(uint32_t, dst + 4u) |= 0x0200u;

    m = *VIEW(uint32_t, map + 36u);
    if (m & cur) *EDIT(uint32_t, dst) |= 0x0400u;
    if (m & trig) *EDIT(uint32_t, dst + 4u) |= 0x0400u;
    if (m & rel) *EDIT(uint32_t, dst + 4u) |= 0x0400u;

    if ((uint32_t)(int32_t)*VIEW(int16_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x18100u) <= 12u) {
        CALL(0x8C089640u);
        int allow_extra = 0;
        if (c->r[0] == 1u && *VIEW(uint32_t, PAD_GAME_MODE_ADDR) != 2u) {
            int32_t primary = *VIEW(int32_t, PAD_PRIMARY_PORT_ADDR);
            allow_extra = (primary >= 0 && primary <= 3);
        }
        if (allow_extra) {
            m = *VIEW(uint32_t, map + 44u);
            if (m & cur) *EDIT(uint32_t, dst) |= 0x0800u;
            if (m & trig) *EDIT(uint32_t, dst + 4u) |= 0x0800u;
            if (m & rel) *EDIT(uint32_t, dst + 4u) |= 0x0800u;
        }
    }

    m = *VIEW(uint32_t, map + 48u);
    if (m & cur) *EDIT(uint32_t, dst) |= 0x4000u;
    if (m & trig) *EDIT(uint32_t, dst + 4u) |= 0x4000u;
    if (m & rel) *EDIT(uint32_t, dst + 4u) |= 0x4000u;

    m = *VIEW(uint32_t, map + 52u);
    if (m & cur) *EDIT(uint32_t, dst) |= 0x8000u;
    if (m & trig) *EDIT(uint32_t, dst + 4u) |= 0x8000u;
    if (m & rel) *EDIT(uint32_t, dst + 4u) |= 0x8000u;

    if ((cur & 0x00030010u) == 0x00030010u && ((trig & 8u) != 0u || (cur & 8u) != 0u)) {
        *EDIT(uint32_t, dst + 4u) = 0u;
        *EDIT(uint32_t, dst) = 0u;
        m = *VIEW(uint32_t, map + 48u);
        if (m & cur) *EDIT(uint32_t, dst) = 0x8000u;
        if (m & trig) *EDIT(uint32_t, dst + 4u) |= 0x8000u;
        if (m & rel) *EDIT(uint32_t, dst + 4u) |= 0x8000u;
    }
}
PORT(8c05f1a0) { pad_remap_buttons(c, c->r[4], c->r[5], c->r[6], c->r[7]); }

/* 0x8C05F5E0: poll all 4 Maple controller ports into gameTracker */
static void pad_poll_all(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c05f5e0u);
    FRAME(340);

    CALL(0x8C09FB80u);
    uint32_t now = c->r[0];
    int clear_triggers = 0;

    CALL(0x8C0AECE0u);
    if (c->r[0] != 0u) {
        c->r[4] = IN_FRAME(0xD0);
        c->r[5] = IN_FRAME(0);
        CALL(0x8C05FC60u);
        for (int i = 0; i < 4; i++) {
            if ((*VIEW(uint32_t, IN_FRAME((uint32_t)i * 52u + 16u)) & 0x0003FFFFu) != 0u) {
                clear_triggers = 1;
            }
            if (i < 3) SPEND(10);
        }
    }

    c->r[4] = gt + 0x17E30u;
    c->r[5] = IN_FRAME(0);
    CALL(0x8C05FC60u);

    int active_count = 0;
    if ((uint32_t)(int32_t)*VIEW(int16_t, gt + 0x18100u) <= 12u) {
        int remap_primary = 0;
        if (*VIEW(int16_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x18100u) == 13) {
            remap_primary = 1;
        } else {
            CALL(0x8C089640u);
            if (c->r[0] == 1u && *VIEW(uint32_t, PAD_GAME_MODE_ADDR) != 2u) {
                int32_t p = *VIEW(int32_t, PAD_PRIMARY_PORT_ADDR);
                if (p >= 0 && p <= 3) remap_primary = 1;
            }
        }
        uint32_t wheel_flag_ptr = gt + 0x17DDCu;
        for (int i = 0; i < 4; i++) {
            int32_t src_port;
            if (remap_primary) {
                int32_t p = *VIEW(int32_t, PAD_PRIMARY_PORT_ADDR);
                src_port = (i == 0) ? p : (i - (p >= i ? 1 : 0));
            } else {
                src_port = i;
            }
            uint32_t periph = IN_FRAME((uint32_t)src_port * 52u);
            c->r[4] = periph;
            CALL(0x8C05F0E0u);
            uint32_t dev_type = c->r[0];
            if (dev_type != 3u) {
                c->r[4] = periph;
                CALL(0x8C05F0E0u);
                dev_type = c->r[0];
            }
            if (dev_type == 3u || dev_type == 1u) {
                c->r[4] = gt + 0x17DE0u;
                c->r[5] = gt + 0x17E30u;
                c->r[6] = (uint32_t)active_count;
                c->r[7] = (uint32_t)src_port;
                CALL(0x8C05FB00u);

                c->r[4] = periph;
                CALL(0x8C05F0E0u);
                *EDIT(uint8_t, wheel_flag_ptr) = (uint8_t)(c->r[0] == 3u ? 1u : 0u);
                if (*VIEW(uint32_t, gt + 0x17E30u + (uint32_t)src_port * 20u) != 0u) {
                    *EDIT(uint32_t, PAD_LAST_ACTIVE_TIME_ADDR) = now;
                }
                *EDIT(int32_t, PAD_PORT_MAP_ADDR + (uint32_t)active_count * 4u) = src_port;
                wheel_flag_ptr += 1u;
                active_count++;
            }
            if (i < 3) SPEND(91);
        }
    } else {
        int remap_primary = 0;
        CALL(0x8C089640u);
        int cond = (c->r[0] == 1u && *VIEW(uint32_t, PAD_GAME_MODE_ADDR) != 2u)
            || (*VIEW(int16_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x18100u) == 13);
        if (cond) {
            int32_t p = *VIEW(int32_t, PAD_PRIMARY_PORT_ADDR);
            if (p >= 0 && p <= 3) remap_primary = 1;
        }
        uint32_t wheel_flag_ptr = gt + 0x17DDCu;
        for (int i = 0; i < 4; i++) {
            int32_t src_port;
            if (remap_primary) {
                int32_t p = *VIEW(int32_t, PAD_PRIMARY_PORT_ADDR);
                src_port = (i == 0) ? p : (i - (p >= i ? 1 : 0));
            } else {
                src_port = i;
            }
            uint32_t periph = IN_FRAME((uint32_t)src_port * 52u);
            c->r[4] = periph;
            CALL(0x8C05F0E0u);
            uint32_t dev_type = c->r[0];
            if (dev_type != 3u) {
                c->r[4] = periph;
                CALL(0x8C05F0E0u);
                dev_type = c->r[0];
            }
            if (dev_type == 3u || dev_type == 1u) {
                c->r[4] = gt + 0x17DE0u;
                c->r[5] = gt + 0x17E30u;
                c->r[6] = (uint32_t)active_count;
                c->r[7] = (uint32_t)src_port;
                CALL(0x8C05FB00u);

                c->r[4] = periph;
                CALL(0x8C05F0E0u);
                *EDIT(uint8_t, wheel_flag_ptr) = (uint8_t)(c->r[0] == 3u ? 1u : 0u);
                if (*VIEW(uint32_t, gt + 0x17E30u + (uint32_t)src_port * 20u) != 0u) {
                    *EDIT(uint32_t, PAD_LAST_ACTIVE_TIME_ADDR) = now;
                }
                *EDIT(int32_t, PAD_PORT_MAP_ADDR + (uint32_t)active_count * 4u) = src_port;
                wheel_flag_ptr += 1u;
                active_count++;
            }
            if (i < 3) SPEND(89);
        }
    }

    *EDIT(uint32_t, PAD_LAST_POLL_TIME_ADDR) = now;
    for (int i = active_count; i < 4; i++) {
        *EDIT(int32_t, PAD_PORT_MAP_ADDR + (uint32_t)i * 4u) = -1;
        *EDIT(uint8_t, gt + 0x17DDCu + (uint32_t)i) = 0u;
        if (i < 3) SPEND(7);
    }

    if (clear_triggers) {
        for (int i = 0; i < 4; i++) {
            int32_t port = *VIEW(int32_t, PAD_PORT_MAP_ADDR + (uint32_t)i * 4u);
            if (port >= 0) {
                *EDIT(uint32_t, gt + 0x17DE4u + (uint32_t)port * 20u) = 0u;
            }
            if (i < 3) SPEND(9);
        }
        c->r[4] = 0u;
        CALL(0x8C0AED00u);
        *EDIT(uint32_t, PAD_LAST_ACTIVE_TIME_ADDR) = now;
    }
}
PORT(8c05f5e0) { pad_poll_all(c, c->r[4]); }

/* 0x8C05F9A0: pad init no-op stub */
static void pad_init_noop(kr_ctx *c) {
    ENTER(0x8c05f9a0u);
    FRAME(4);
}
PORT(8c05f9a0) { pad_init_noop(c); }

/* 0x8C05FA00: return last user-input timestamp for attract-mode timeout */
static uint32_t pad_last_active_time(kr_ctx *c) {
    ENTER(0x8c05fa00u);
    FRAME(16);
    CALL(0x8C09FB80u);
    uint32_t now = c->r[0];
    if (*VIEW(uint32_t, PAD_LAST_ACTIVE_TIME_ADDR) == 0u) {
        *EDIT(uint32_t, PAD_LAST_ACTIVE_TIME_ADDR) = now;
    }
    CALL(0x8C06BDC0u);
    if (c->r[0] != *VIEW(uint32_t, PAD_LAST_MENU_HASH_ADDR)) {
        *EDIT(uint32_t, PAD_LAST_ACTIVE_TIME_ADDR) = now;
        *EDIT(uint32_t, PAD_LAST_MENU_HASH_ADDR) = c->r[0];
    }
    if (*VIEW(uint32_t, PAD_LAST_POLL_TIME_ADDR) + 4u > now) {
        return *VIEW(uint32_t, PAD_LAST_ACTIVE_TIME_ADDR);
    }
    return now;
}
PORT(8c05fa00) { c->r[0] = pad_last_active_time(c); }

/* 0x8C05FA80: decode player 1 analog stick into exclusive 4-way digital flags */
static void pad_analog_to_4way(kr_ctx *c, uint32_t gt, uint32_t up_p, uint32_t down_p, uint32_t left_p) {
    uint32_t right_p = *VIEW(uint32_t, c->r[15]);
    ENTER(0x8c05fa80u);
    FRAME(12);
    *EDIT(uint32_t, right_p) = 0u;
    *EDIT(uint32_t, left_p) = 0u;
    *EDIT(uint32_t, down_p) = 0u;
    *EDIT(uint32_t, up_p) = 0u;

    uint32_t base = gt + 0x17DBCu;
    if ((*VIEW(uint32_t, base + 36u) & 0x0C00u) == 0u) {
        int32_t y = *VIEW(int32_t, base + 52u);
        int32_t x = *VIEW(int32_t, base + 48u);
        uint32_t u = (y < -64) ? 1u : 0u;
        uint32_t d = (y > 64) ? 1u : 0u;
        uint32_t l = (x < -64) ? 1u : 0u;
        uint32_t r = (x > 64) ? 1u : 0u;
        *EDIT(uint32_t, up_p) = u;
        *EDIT(uint32_t, down_p) = d;
        *EDIT(uint32_t, left_p) = l;
        *EDIT(uint32_t, right_p) = r;
        if ((int32_t)(u + d + l + r) > 1) {
            *EDIT(uint32_t, right_p) = 0u;
            *EDIT(uint32_t, left_p) = 0u;
            *EDIT(uint32_t, down_p) = 0u;
            *EDIT(uint32_t, up_p) = 0u;
        }
    }
}
PORT(8c05fa80) { pad_analog_to_4way(c, c->r[4], c->r[5], c->r[6], c->r[7]); }

/* 0x8C05FB00: merge analog/d-pad directions and compute edge-triggered buttons */
static void pad_merge_and_copy(kr_ctx *c, uint32_t dst_arr, uint32_t src_arr, uint32_t dst_idx, uint32_t src_idx) {
    ENTER(0x8c05fb00u);
    FRAME(24);
    uint32_t src = src_arr + src_idx * 20u;
    int32_t ay = *VIEW(int32_t, src + 16u);
    int32_t ax = *VIEW(int32_t, src + 12u);

    if (ay < -96) {
        *EDIT(uint32_t, src) |= 0x1u;
    } else if (ay > 96) {
        *EDIT(uint32_t, src) |= 0x2u;
    }

    if (ax < -96) {
        *EDIT(uint32_t, src) |= 0x4u;
    } else if (ax > 96) {
        *EDIT(uint32_t, src) |= 0x8u;
    }

    uint32_t cur = *VIEW(uint32_t, src);
    uint32_t prev_addr = PAD_PREV_MERGED_ADDR + src_idx * 4u;
    uint32_t prev = *VIEW(uint32_t, prev_addr);
    *EDIT(uint32_t, src + 4u) = cur & ~prev;
    *EDIT(uint32_t, prev_addr) = cur;

    int32_t out_y = ay;
    if (out_y == 0) {
        if ((cur & 1u) != 0u) out_y = -127;
        else if ((cur & 2u) != 0u) out_y = 127;
    }
    int32_t out_x = ax;
    if (out_x == 0) {
        if ((cur & 4u) != 0u) out_x = -127;
        else if ((cur & 8u) != 0u) out_x = 127;
    }

    uint32_t dst = dst_arr + dst_idx * 20u;
    *EDIT(int32_t, dst + 12u) = out_x;
    *EDIT(int32_t, dst + 16u) = out_y;
    uint32_t dst_prev = *VIEW(uint32_t, dst);
    *EDIT(uint32_t, dst + 4u) = cur & ~dst_prev;
    *EDIT(uint32_t, dst) = cur;

    int32_t dpad_y = 0;
    if ((cur & 1u) != 0u) dpad_y = -127;
    else if ((cur & 2u) != 0u) dpad_y = 127;

    if ((cur & 4u) == 0u) {
        int32_t dpad_x = ((cur & 8u) != 0u) ? 127 : 0;
        if (dpad_x != 0 || dpad_y != 0) {
            *EDIT(int32_t, src + 12u) = dpad_x;
            *EDIT(int32_t, src + 16u) = dpad_y;
        }
    }
}
PORT(8c05fb00) { pad_merge_and_copy(c, c->r[4], c->r[5], c->r[6], c->r[7]); }

/* 0x8C05FC60: sample all 4 Maple ports and remap into pad_out[4] + periph_out[4] */
static void pad_sample_ports(kr_ctx *c, uint32_t pad_out, uint32_t periph_out) {
    ENTER(0x8c05fc60u);
    FRAME(68);
    c->r[4] = pad_out;
    c->r[5] = 0u;
    c->r[6] = 80u;
    CALL(FN_MEMSET);

    for (uint32_t i = 0u; i < 4u; i++) {
        uint32_t dst_pad = pad_out + i * 20u;
        uint32_t dst_periph = periph_out + i * 52u;
        uint32_t port = i * 6u;

        c->r[4] = port;
        CALL(FN_PD_GET_PERIPHERAL);
        uint32_t src_periph = c->r[0];
        for (uint32_t w = 0u; w < 13u; w++) {
            *EDIT(uint32_t, dst_periph + w * 4u) = *VIEW(uint32_t, src_periph + w * 4u);
        }

        c->r[4] = port;
        CALL(FN_PD_GET_PERIPH_INFO);
        if ((int32_t)c->r[0] >= 0) {
            c->r[4] = dst_periph;
            CALL(0x8C05F0E0u);
            uint32_t dev_type = c->r[0];
            if (dev_type != 3u) {
                c->r[4] = dst_periph;
                CALL(0x8C05F0E0u);
                dev_type = c->r[0];
            }
            if (dev_type == 3u || dev_type == 1u) {
                uint32_t prev_addr = PAD_PREV_RAW_ADDR + i * 4u;
                uint32_t prev = *VIEW(uint32_t, prev_addr);
                uint32_t cur = *VIEW(uint32_t, dst_periph + 8u);
                uint32_t trig = cur & ~prev;
                uint32_t rel = prev & ~cur;
                *EDIT(uint32_t, dst_periph + 16u) = trig;
                *EDIT(uint32_t, dst_periph + 20u) = rel;
                *EDIT(uint32_t, prev_addr) = cur;

                c->r[4] = dst_periph;
                CALL(0x8C05F0E0u);
                uint32_t map_tbl = *VIEW(uint32_t, PAD_BUTTON_MAP_PTR_ADDR);
                uint32_t map = (c->r[0] == 3u)
                    ? *VIEW(uint32_t, map_tbl)
                    : *VIEW(uint32_t, map_tbl + 4u);

                ON_STACK(8) {
                    *EDIT(uint32_t, c->r[15]) = *VIEW(uint32_t, dst_periph + 20u);
                    *EDIT(uint32_t, c->r[15] + 4u) = map;
                    c->r[4] = dst_pad;
                    c->r[5] = i;
                    c->r[6] = *VIEW(uint32_t, dst_periph + 8u);
                    c->r[7] = *VIEW(uint32_t, dst_periph + 16u);
                    CALL(0x8C05F1A0u);
                }

                int32_t ax = *VIEW(int16_t, dst_periph + 28u);
                int32_t ay = *VIEW(int16_t, dst_periph + 30u);
                *EDIT(int32_t, dst_pad + 12u) = (ax == -128) ? -127 : ax;
                *EDIT(int32_t, dst_pad + 16u) = (ay == -128) ? -127 : ay;
            }
        }
        if (i < 3u) SPEND(157);
    }
}
PORT(8c05fc60) { pad_sample_ports(c, c->r[4], c->r[5]); }

/* 0x8C05FE40: return highest connected player count (0..4) */
static uint32_t pad_get_count(kr_ctx *c) {
    ENTER(0x8c05fe40u);
    FRAME(4);
    for (int i = 3; i >= 0; i--) {
        if (*VIEW(int32_t, PAD_PORT_MAP_ADDR + (uint32_t)i * 4u) >= 0) {
            return (uint32_t)(i + 1);
        }
        if (i > 0) SPEND(7);
    }
    return 0u;
}
PORT(8c05fe40) { c->r[0] = pad_get_count(c); }

/* 0x8C05FE80: map logical player index (0..3) to physical Maple port (or -1) */
static uint32_t pad_get_port(kr_ctx *c, uint32_t idx) {
    ENTER(0x8c05fe80u);
    FRAME(4);
    if (idx > 3u) return 0xFFFFFFFFu;
    return *VIEW(uint32_t, PAD_PORT_MAP_ADDR + idx * 4u);
}
PORT(8c05fe80) { c->r[0] = pad_get_port(c, c->r[4]); }

/* 0x8C05FEC0: no-op stub */
static void pad_noop_fec0(kr_ctx *c) {
    ENTER(0x8c05fec0u);
    FRAME(4);
}
PORT(8c05fec0) { pad_noop_fec0(c); }

/* 0x8C05FEE0: copy 4-element logical-to-physical pad port map */
static void pad_copy_port_map(kr_ctx *c, uint32_t dst) {
    ENTER(0x8c05fee0u);
    FRAME(4);
    for (uint32_t i = 0u; i < 4u; i++) {
        *EDIT(uint32_t, dst + i * 4u) = *VIEW(uint32_t, PAD_PORT_MAP_ADDR + i * 4u);
        if (i < 3u) SPEND(5);
    }
}
PORT(8c05fee0) { pad_copy_port_map(c, c->r[4]); }

/* 0x8C05FF00: set primary controller port index */
static void pad_set_primary_port(kr_ctx *c, uint32_t port) {
    ENTER(0x8c05ff00u);
    FRAME(4);
    *EDIT(uint32_t, PAD_PRIMARY_PORT_ADDR) = port;
}
PORT(8c05ff00) { pad_set_primary_port(c, c->r[4]); }
/* ---- Debug font, console, Dreamcast system init/shutdown, cheats, debug menu ---- */

#define FN_KM_SET_WAIT_VSYNC         0x8C010840u
#define FN_KM_CHANGE_STRIP_BLENDING  0x8C010CC0u
#define FN_KM_CHANGE_STRIP_COLOR     0x8C010DA0u
#define FN_KM_CREATE_TEX_SURF        0x8C010EA0u
#define FN_KM_PROCESS_VTX            0x8C011160u
#define FN_KM_GEN_STRIP_HEAD_03      0x8C0135E0u
#define FN_KM_MEMCPY                 0x8C014600u
#define FN_KM_INIT_DEVICE            0x8C0146E0u
#define FN_KM_LOAD_TEXTURE           0x8C014840u
#define FN_KM_SET_DISPLAY_MODE       0x8C016120u
#define FN_KM_UNLOAD_ALL             0x8C016D20u
#define FN_GDFS_FINISH               0x8C044BF2u
#define FN_GDFS_ENTRY_ERR_ALL        0x8C044D06u
#define FN_GDFS_INIT                 0x8C04548Eu
#define FN_PD_INIT_PERIPH            0x8C0467E0u
#define FN_PD_EXIT_PERIPH            0x8C046D30u
#define FN_SY_BT_EXIT                0x8C047454u
#define FN_SY_HW_INIT                0x8C048E5Cu
#define FN_SY_HW_INIT2               0x8C048E86u
#define FN_SY_HW_FINISH              0x8C048E96u
#define FN_SY_MALLOC_INIT            0x8C049540u
#define FN_SY_MALLOC_FINISH          0x8C049576u
#define FN_SY_RTC_INIT               0x8C0E3370u
#define FN_SY_RTC_FINISH             0x8C0E339Au
#define FN_PRINTF                    0x8C0E48D8u
#define FN_VSPRINTF                  0x8C0E4B4Cu

#define DBG_CURSOR_COL_ADDR          0x8C13BD74u
#define DBG_CURSOR_ROW_ADDR          0x8C13BD78u
#define DBG_FONT_READY_ADDR          0x8C13BD7Cu
#define DBG_COLOR_R_ADDR             0x8C13BD80u
#define DBG_COLOR_G_ADDR             0x8C13BD81u
#define DBG_COLOR_B_ADDR             0x8C13BD82u
#define DBG_INVERSE_ADDR             0x8C13BD84u
#define DBG_BLINK_FLAG_ADDR          0x8C13BD88u
#define DBG_BLINK_TIMER_ADDR         0x8C13BD8Cu
#define DBG_BLINK_PERIOD_ADDR        0x8C13BD90u
#define DBG_SCALE_X_ADDR             0x8C13BD94u
#define DBG_SCALE_Y_ADDR             0x8C13BD98u
#define DBG_MENU_SEL_ADDR            0x8C13BDA8u
#define DBG_CHEAT_PREV_BTN_ADDR      0x8C13BDACu
#define DBG_MENU_PTR_ADDR            0x8C13BDB0u
#define DBG_CHEAT_TABLE_ADDR         0x8C13C7D0u  /* 5 entries * 20 bytes */
#define DBG_TEXT_CHARS_ADDR          0x8C1924CCu  /* 21 rows * 64 cols */
#define DBG_TEXT_ATTRS_ADDR          0x8C192A0Cu  /* 21 rows * 64 cols * 12 bytes */
#define DBG_FONT_TEX_DESC_ADDR       0x8C19690Cu
#define DBG_FONT_STRIP_CTX_ADDR      0x8C19692Cu
#define DBG_FONT_STRIP_HEAD_ADDR     0x8C1969BCu
#define DBG_PROFILE_SLOT_ADDR        0x8C1CED1Au  /* 0x8C1CE0FC + 0xC1E */

#define SQ_QACR0_ADDR                0xFF000038u
#define SQ_QACR1_ADDR                0xFF00003Cu

static inline uint32_t dbg_f32_bits(float v) {
    uint32_t u;
    memcpy(&u, &v, sizeof u);
    return u;
}

/* 0x8C0668C0: clear debug console character and attribute cells */
static void dbg_clear_console(kr_ctx *c, int32_t start_row, int32_t start_col) {
    ENTER(0x8c0668c0u);
    FRAME(52);
    if (start_row < 0) start_row = 0;
    else if (start_row > 63) return;
    if (start_col < 0) start_col = 0;
    else if (start_col > 20) return;
    if (start_row > 20) return;

    for (int32_t row = start_row; row <= 20; row++) {
        for (int32_t col = start_col; col <= 63; col++) {
            *EDIT(uint8_t, DBG_TEXT_CHARS_ADDR + (uint32_t)(row * 64 + col)) = 0u;
            uint32_t attr = DBG_TEXT_ATTRS_ADDR + (uint32_t)row * 0x300u + (uint32_t)col * 12u;
            *EDIT(uint8_t, attr + 0u) = 0xFFu;
            *EDIT(uint8_t, attr + 1u) = 0xFFu;
            *EDIT(uint8_t, attr + 2u) = 0xFFu;
            *EDIT(uint32_t, attr + 4u) = 0u;
            *EDIT(uint32_t, attr + 8u) = 0u;
            if (col < 63) SPEND(15);
        }
        if (row < 20) SPEND(45);
    }
}
PORT(8c0668c0) { dbg_clear_console(c, (int32_t)c->r[4], (int32_t)c->r[5]); }

/* 0x8C0669C0: create Kamui texture and strip head for debug font */
static void dbg_init_font(kr_ctx *c) {
    ENTER(0x8c0669c0u);
    FRAME(24);
    c->r[4] = DBG_FONT_TEX_DESC_ADDR;
    c->r[5] = 0x100u;
    c->r[6] = 0x100u;
    c->r[7] = 0x102u;
    CALL(FN_KM_CREATE_TEX_SURF);
    if (c->r[0] != 0u) return;

    c->r[4] = DBG_FONT_TEX_DESC_ADDR;
    c->r[5] = 0x8C0F7550u;
    CALL(FN_KM_LOAD_TEXTURE);
    if (c->r[0] != 0u) return;

    c->r[4] = DBG_FONT_STRIP_CTX_ADDR;
    c->r[5] = 0u;
    c->r[6] = 0x90u;
    CALL(FN_MEMSET);

    uint32_t ctx = DBG_FONT_STRIP_CTX_ADDR;
    *EDIT(uint32_t, ctx + 0u) = 0x90u;
    *EDIT(uint32_t, ctx + 4u) = 2u;
    *EDIT(uint32_t, ctx + 8u) = 0u;
    *EDIT(uint32_t, ctx + 12u) = 0u;
    *EDIT(uint32_t, ctx + 20u) = 0u;
    *EDIT(uint32_t, ctx + 24u) = 1u;
    *EDIT(uint32_t, ctx + 28u) = 7u;
    *EDIT(uint32_t, ctx + 32u) = 0u;
    *EDIT(uint32_t, ctx + 36u) = 0u;
    *EDIT(uint32_t, ctx + 40u) = 0u;
    *EDIT(uint32_t, ctx + 48u) = 0xFFFFFFFFu;

    *EDIT(uint32_t, ctx + 80u) = 8u;
    *EDIT(uint32_t, ctx + 84u) = 6u;
    *EDIT(uint32_t, ctx + 88u) = 0u;
    *EDIT(uint32_t, ctx + 92u) = 0u;
    *EDIT(uint32_t, ctx + 96u) = 2u;
    *EDIT(uint32_t, ctx + 100u) = 1u;
    *EDIT(uint32_t, ctx + 104u) = 1u;
    *EDIT(uint32_t, ctx + 108u) = 0u;
    *EDIT(uint32_t, ctx + 112u) = 0u;
    *EDIT(uint32_t, ctx + 116u) = 3u;
    *EDIT(uint32_t, ctx + 120u) = 1u;
    *EDIT(uint32_t, ctx + 124u) = 0u;
    *EDIT(uint32_t, ctx + 128u) = 4u;
    *EDIT(uint32_t, ctx + 132u) = 1u;
    *EDIT(uint32_t, ctx + 140u) = DBG_FONT_TEX_DESC_ADDR;

    c->r[4] = DBG_FONT_STRIP_HEAD_ADDR;
    c->r[5] = DBG_FONT_STRIP_CTX_ADDR;
    CALL(FN_KM_GEN_STRIP_HEAD_03);
    *EDIT(uint32_t, DBG_FONT_READY_ADDR) = 1u;
}
PORT(8c0669c0) { dbg_init_font(c); }

/* 0x8C066AA0: formatted printf into the 64x21 debug text grid */
static void dbg_printf(kr_ctx *c) {
    uint32_t entry_sp = c->r[15];
    uint32_t fmt = *VIEW(uint32_t, entry_sp);
    uint32_t va = entry_sp + 4u;
    if ((va & 3u) != 0u) va = entry_sp + 8u;

    ENTER(0x8c066aa0u);
    FRAME(4132);
    c->r[4] = IN_FRAME(0);
    c->r[5] = fmt;
    c->r[6] = va;
    CALL(FN_VSPRINTF);

    uint32_t idx = 0u;
    for (;;) {
        int32_t ch = *VIEW(int8_t, IN_FRAME(idx));
        if (ch == 10) {
            int32_t col = *VIEW(int32_t, DBG_CURSOR_COL_ADDR);
            idx++;
            if (col <= 63) {
                int32_t row = *VIEW(int32_t, DBG_CURSOR_ROW_ADDR);
                for (int32_t k = col; k <= 63; k++) {
                    *EDIT(uint8_t, DBG_TEXT_CHARS_ADDR + (uint32_t)(row * 64 + k)) = 0u;
                    if (k < 63) SPEND(6);
                }
            }
            *EDIT(uint32_t, DBG_CURSOR_COL_ADDR) = 0u;
            uint32_t row = *VIEW(uint32_t, DBG_CURSOR_ROW_ADDR) + 1u;
            *EDIT(uint32_t, DBG_CURSOR_ROW_ADDR) = row;
            if (row > 20u) {
                c->r[4] = DBG_TEXT_CHARS_ADDR;
                c->r[5] = DBG_TEXT_CHARS_ADDR + 64u;
                c->r[6] = 0x500u;
                CALL(FN_KM_MEMCPY);

                c->r[4] = DBG_TEXT_ATTRS_ADDR;
                c->r[5] = DBG_TEXT_ATTRS_ADDR + 0x300u;
                c->r[6] = 0x3C00u;
                CALL(FN_KM_MEMCPY);

                *EDIT(uint32_t, DBG_CURSOR_ROW_ADDR) = 20u;
                uint32_t cur_row = *VIEW(uint32_t, DBG_CURSOR_ROW_ADDR);
                for (int32_t k = 0; k <= 63; k++) {
                    *EDIT(uint8_t, DBG_TEXT_CHARS_ADDR + cur_row * 64u + (uint32_t)k) = 0u;
                    uint32_t attr = DBG_TEXT_ATTRS_ADDR + cur_row * 0x300u + (uint32_t)k * 12u;
                    *EDIT(uint8_t, attr + 0u) = 0xFFu;
                    *EDIT(uint8_t, attr + 1u) = 0xFFu;
                    *EDIT(uint8_t, attr + 2u) = 0xFFu;
                    *EDIT(uint32_t, attr + 4u) = 0u;
                    *EDIT(uint32_t, attr + 8u) = 0u;
                    if (k < 63) SPEND(18);
                }
            }
        } else if (ch == 8) {
            uint32_t col = *VIEW(uint32_t, DBG_CURSOR_COL_ADDR);
            idx++;
            if (col <= 1u) {
                SPEND(21);
            } else {
                uint32_t row = *VIEW(uint32_t, DBG_CURSOR_ROW_ADDR);
                *EDIT(uint8_t, DBG_TEXT_CHARS_ADDR + row * 64u + col) = 32u;
                *EDIT(uint32_t, DBG_CURSOR_COL_ADDR) = col - 1u;
            }
        } else if (ch > 31) {
            uint32_t row = *VIEW(uint32_t, DBG_CURSOR_ROW_ADDR);
            uint32_t col = *VIEW(uint32_t, DBG_CURSOR_COL_ADDR);
            *EDIT(uint8_t, DBG_TEXT_CHARS_ADDR + row * 64u + col) = (uint8_t)ch;
            uint32_t attr = DBG_TEXT_ATTRS_ADDR + row * 0x300u + col * 12u;
            *EDIT(uint8_t, attr + 0u) = *VIEW(uint8_t, DBG_COLOR_R_ADDR);
            *EDIT(uint8_t, attr + 1u) = *VIEW(uint8_t, DBG_COLOR_G_ADDR);
            *EDIT(uint8_t, attr + 2u) = *VIEW(uint8_t, DBG_COLOR_B_ADDR);
            *EDIT(uint32_t, attr + 4u) = *VIEW(uint32_t, DBG_INVERSE_ADDR);
            *EDIT(uint32_t, attr + 8u) = *VIEW(uint32_t, DBG_BLINK_FLAG_ADDR);
            idx++;
            col++;
            *EDIT(uint32_t, DBG_CURSOR_COL_ADDR) = col;
            if (col > 63u) {
                *EDIT(uint32_t, DBG_CURSOR_COL_ADDR) = 0u;
                row++;
                *EDIT(uint32_t, DBG_CURSOR_ROW_ADDR) = row;
                if (row > 20u) *EDIT(uint32_t, DBG_CURSOR_ROW_ADDR) = 0u;
            }
        } else {
            uint32_t row = *VIEW(uint32_t, DBG_CURSOR_ROW_ADDR);
            uint32_t col = *VIEW(uint32_t, DBG_CURSOR_COL_ADDR);
            *EDIT(uint8_t, DBG_TEXT_CHARS_ADDR + row * 64u + col) = 0u;
            idx++;
            col++;
            *EDIT(uint32_t, DBG_CURSOR_COL_ADDR) = col;
            if (col > 63u) {
                *EDIT(uint32_t, DBG_CURSOR_COL_ADDR) = 0u;
                row++;
                *EDIT(uint32_t, DBG_CURSOR_ROW_ADDR) = row;
                if (row > 20u) *EDIT(uint32_t, DBG_CURSOR_ROW_ADDR) = 0u;
            }
        }

        if (*VIEW(uint8_t, IN_FRAME(idx)) == 0u) break;
        SPEND(255);
    }
}
PORT(8c066aa0) { dbg_printf(c); }

/* Helper for 0x8C066D00: open store queue for strip head and emit 32/64-byte header */
static uint32_t dbg_emit_strip_head(kr_ctx *c, uint32_t vbuf_desc, uint32_t *out_list_slot, uint32_t *out_sq_base) {
    uint32_t list_idx = (*VIEW(uint32_t, DBG_FONT_STRIP_HEAD_ADDR) >> 24) & 7u;
    *EDIT(uint32_t, *VIEW(uint32_t, vbuf_desc + 8u)) = list_idx;
    uint32_t list_slot = *VIEW(uint32_t, vbuf_desc) + list_idx * 4u;
    uint32_t ta_ptr = *VIEW(uint32_t, list_slot);
    uint32_t sq = 0xE0000000u | (ta_ptr & 0x03FFFFFFu);
    uint32_t hi = ta_ptr >> 24;
    kr_write32(c, SQ_QACR1_ADDR, hi);
    kr_write32(c, SQ_QACR0_ADDR, hi);

    *out_list_slot = list_slot;
    *out_sq_base = sq;

    if ((*VIEW(uint32_t, DBG_FONT_STRIP_HEAD_ADDR) & 0x1400u) != 0u) {
        c->r[4] = sq;
        c->r[5] = DBG_FONT_STRIP_HEAD_ADDR;
        c->r[6] = 64u;
        CALL(FN_KM_MEMCPY);
        SEND(sq);
        sq += 32u;
        SEND(sq);
    } else {
        c->r[4] = sq;
        c->r[5] = DBG_FONT_STRIP_HEAD_ADDR;
        c->r[6] = 32u;
        CALL(FN_KM_MEMCPY);
        SEND(sq);
    }
    return sq + 32u;
}

/* 0x8C066D00: submit debug text console quads to Kamui via SH-4 store queues */
static void dbg_render_console(kr_ctx *c, uint32_t vbuf_desc) {
    ENTER(0x8c066d00u);
    FRAME(112);
    if (*VIEW(uint32_t, DBG_FONT_READY_ADDR) == 0u) return;

    int32_t dirty = 0;
    uint32_t cur_inv = 0u;
    uint32_t cur_col_word = 0xFFFFFFFFu;

    float sx = *VIEW(float, DBG_SCALE_X_ADDR);
    float sy = *VIEW(float, DBG_SCALE_Y_ADDR);
    float step_x = 10.0f * sx;
    float step_y = 22.0f * sy;
    float glyph_w = 16.0f * sx;
    float glyph_h = 32.0f * sy;

    /* Initial QACR setup matching original */
    {
        uint32_t cur_idx = *VIEW(uint32_t, *VIEW(uint32_t, vbuf_desc + 8u));
        uint32_t hi = *VIEW(uint32_t, *VIEW(uint32_t, vbuf_desc) + cur_idx * 4u) >> 24;
        kr_write32(c, SQ_QACR1_ADDR, hi);
        kr_write32(c, SQ_QACR0_ADDR, hi);
    }

    uint32_t list_slot = 0u;
    uint32_t sq_base = 0u;
    uint32_t sq = dbg_emit_strip_head(c, vbuf_desc, &list_slot, &sq_base);

    for (int32_t row = 0; row <= 20; row++) {
        uint32_t attr_off = (uint32_t)row * 0x300u;
        for (int32_t col = 0; col <= 63; col++) {
            uint32_t attr = DBG_TEXT_ATTRS_ADDR + attr_off;
            int32_t ch = (int32_t)*VIEW(uint8_t, DBG_TEXT_CHARS_ADDR + ((uint32_t)row << 6) + (uint32_t)col);
            if (ch > 31) {
                uint32_t inv = *VIEW(uint32_t, attr + 4u);
                if (inv != cur_inv) {
                    cur_inv = inv;
                    c->r[4] = DBG_FONT_STRIP_HEAD_ADDR;
                    c->r[5] = 0u;
                    c->r[6] = (inv == 0u) ? 8u : 6u;
                    c->r[7] = (inv == 0u) ? 6u : 8u;
                    CALL(FN_KM_CHANGE_STRIP_BLENDING);
                    dirty = 1;
                }
                uint32_t col_word = *VIEW(uint32_t, attr);
                if (col_word != cur_col_word) {
                    cur_col_word = col_word;
                    ON_STACK(4) {
                        *EDIT(uint32_t, c->r[15]) = col_word;
                        c->r[4] = DBG_FONT_STRIP_HEAD_ADDR;
                        CALL(FN_KM_CHANGE_STRIP_COLOR);
                    }
                    dirty = 1;
                }
                if (*VIEW(uint32_t, attr + 8u) == 0u || *VIEW(int32_t, DBG_BLINK_TIMER_ADDR) > 0) {
                    int32_t code = ch - 32;
                    int32_t grow = code / 16;
                    int32_t gcol = code - (grow << 4);
                    float u0 = (float)gcol * 0.0625f;
                    float v0 = (float)(7 - grow) * 0.125f;
                    float x0 = (float)col * step_x;
                    float y0 = (float)row * step_y;

                    if (dirty) {
                        *EDIT(uint32_t, list_slot) += (sq - sq_base);
                        sq = dbg_emit_strip_head(c, vbuf_desc, &list_slot, &sq_base);
                    }

                    float u1 = 0.0625f + u0;
                    float v1 = 0.125f + v0;
                    uint32_t uv0 = (dbg_f32_bits(u0) & 0xFFFF0000u) | (dbg_f32_bits(v1) >> 16);
                    uint32_t uv1 = (dbg_f32_bits(u1) & 0xFFFF0000u) | (dbg_f32_bits(v1) >> 16);
                    uint32_t uv2 = (dbg_f32_bits(u1) & 0xFFFF0000u) | (dbg_f32_bits(v0) >> 16);
                    float x1 = glyph_w + x0;
                    float y1 = glyph_h + y0;

                    uint32_t *q0 = QUEUE(uint32_t, sq);
                    q0[0] = 0xF0000000u;
                    q0[1] = dbg_f32_bits(x0);
                    q0[2] = dbg_f32_bits(y0);
                    q0[3] = dbg_f32_bits(256.0f);
                    q0[4] = dbg_f32_bits(x1);
                    q0[5] = dbg_f32_bits(y0);
                    q0[6] = dbg_f32_bits(256.0f);
                    q0[7] = dbg_f32_bits(x1);
                    SEND(sq + 28u);

                    uint32_t *q1 = QUEUE(uint32_t, sq + 32u);
                    q1[0] = dbg_f32_bits(y1);
                    q1[1] = dbg_f32_bits(256.0f);
                    q1[2] = dbg_f32_bits(x0);
                    q1[3] = dbg_f32_bits(y1);
                    q1[5] = uv0;
                    q1[6] = uv1;
                    q1[7] = uv2;
                    SEND(sq + 60u);
                    sq += 64u;

                    c->r[4] = vbuf_desc;
                    CALL(FN_KM_PROCESS_VTX);
                }
            }
            attr_off += 12u;
            if (col < 63) SPEND(295);
        }
        if (row < 20) SPEND(318);
    }

    *EDIT(uint32_t, list_slot) += (sq - sq_base);
    int32_t blink = *VIEW(int32_t, DBG_BLINK_TIMER_ADDR) - 1;
    *EDIT(int32_t, DBG_BLINK_TIMER_ADDR) = blink;
    int32_t period = *VIEW(int32_t, DBG_BLINK_PERIOD_ADDR);
    if (blink < -period) {
        *EDIT(int32_t, DBG_BLINK_TIMER_ADDR) = period;
    }
}
PORT(8c066d00) { dbg_render_console(c, c->r[4]); }

/* 0x8C0670E0: DC_InitSystem — hardware, heap, Kamui, Maple, RTC, GD-ROM */
static void dc_init_system(kr_ctx *c, uint32_t disp_mode, uint32_t bpp, uint32_t vsync_cnt) {
    ENTER(0x8c0670e0u);
    FRAME(32);
    *EDIT(uint32_t, 0x8C04631Cu) |= 0xA0000000u;
    kr_set_sr(c, kr_get_sr(c) | 0xF0u);

    CALL(FN_SY_HW_INIT);

    {
        uint32_t end = *VIEW(uint32_t, 0x8C056CCCu);
        uint32_t aligned = (end | 0x80000000u) & 0xFFFFFFE0u;
        uint32_t top = ((end & 0xE0000000u) | 0x0D000000u) - 32u;
        c->r[4] = aligned + 32u;
        c->r[5] = top - aligned;
        CALL(FN_SY_MALLOC_INIT);
    }

    c->r[4] = 0u;
    CALL(FN_KM_INIT_DEVICE);

    c->r[4] = disp_mode;
    c->r[5] = bpp;
    c->r[6] = 1u;
    c->r[7] = 0u;
    CALL(FN_KM_SET_DISPLAY_MODE);

    c->r[4] = vsync_cnt;
    CALL(FN_KM_SET_WAIT_VSYNC);

    CALL(FN_SY_HW_INIT2);

    c->r[4] = 0u;
    c->r[5] = 0x8C1B6A00u;
    c->r[6] = 0x8C1A9640u;
    CALL(FN_PD_INIT_PERIPH);

    CALL(FN_SY_RTC_INIT);
    kr_set_sr(c, kr_get_sr(c) & 0xFFFFFF0Fu);

    uint32_t gdfs_work = (0x8C1B5660u & 0xFFFFFFE0u) + 32u;
    uint32_t gdfs_dir = (0x8C1C2A20u & 0xFFFFFFE0u) + 32u;
    int tries = 8;
    for (;;) {
        c->r[4] = 8u;
        c->r[5] = gdfs_work;
        c->r[6] = 0x400u;
        c->r[7] = gdfs_dir;
        CALL(FN_GDFS_INIT);
        int32_t res = (int32_t)c->r[0];
        if (res == -23 || res == -33) {
            CALL(0x8C067260u);
            CALL(FN_SY_BT_EXIT);
        } else if (res == 0) {
            break;
        }
        tries--;
        if (tries <= 0) break;
        SPEND(38);
    }
    if (tries == 0) {
        CALL(0x8C067260u);
        CALL(FN_SY_BT_EXIT);
    }

    c->r[4] = 0x8C05CFE0u;
    c->r[5] = 0u;
    CALL(FN_GDFS_ENTRY_ERR_ALL);
}
PORT(8c0670e0) { dc_init_system(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C067260: DC_ShutdownSystem — tear down GD-ROM, RTC, Maple, Kamui, heap, HW */
static void dc_shutdown_system(kr_ctx *c) {
    ENTER(0x8c067260u);
    FRAME(8);
    CALL(FN_GDFS_FINISH);
    CALL(FN_SY_RTC_FINISH);
    CALL(FN_PD_EXIT_PERIPH);
    CALL(FN_KM_UNLOAD_ALL);
    CALL(FN_SY_MALLOC_FINISH);
    CALL(FN_SY_HW_FINISH);
    kr_set_sr(c, kr_get_sr(c) | 0xF0u);
}
PORT(8c067260) { dc_shutdown_system(c); }

/* 0x8C0672C0: apply a cheat code effect by index (0..5) */
static void dbg_apply_cheat(kr_ctx *c, uint32_t idx) {
    ENTER(0x8c0672c0u);
    FRAME(16);
    uint32_t entry = DBG_CHEAT_TABLE_ADDR + idx * 20u;
    uint32_t flag_ptr = *VIEW(uint32_t, entry + 4u);
    *EDIT(uint32_t, flag_ptr) ^= *VIEW(uint32_t, entry + 8u);

    ON_STACK(8) {
        *EDIT(uint32_t, c->r[15]) = 0x8C117B78u;
        *EDIT(uint32_t, c->r[15] + 4u) = idx;
        CALL(FN_PRINTF);
    }

    switch (idx) {
    case 0u:
        *EDIT(uint32_t, DBG_MENU_PTR_ADDR) = 0x8C13C9E4u;
        break;
    case 1u:
        c->r[4] = *VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x17D90u);
        CALL(0x8C0B82A0u);
        break;
    case 2u:
        *EDIT(uint32_t, DBG_MENU_PTR_ADDR) = 0x8C13C834u;
        break;
    case 3u:
        c->r[4] = 20u;
        CALL(0x8C088F00u);
        break;
    case 4u:
        c->r[4] = 21u;
        CALL(0x8C088F00u);
        break;
    case 5u:
        c->r[4] = 22u;
        CALL(0x8C088F00u);
        break;
    default:
        break;
    }
}
PORT(8c0672c0) { dbg_apply_cheat(c, c->r[4]); }

/* 0x8C0673E0: mark cheat entry as pending activation */
static void dbg_trigger_cheat(kr_ctx *c, uint32_t idx) {
    ENTER(0x8c0673e0u);
    FRAME(8);
    *EDIT(uint8_t, DBG_CHEAT_TABLE_ADDR + idx * 20u + 15u) = 1u;
}
PORT(8c0673e0) { dbg_trigger_cheat(c, c->r[4]); }

/* 0x8C067400: scan pause-menu cheat button sequences and fire triggered cheats */
static void dbg_update_cheats(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c067400u);
    FRAME(36);
    if (*VIEW(int16_t, gt + 0x18104u) == 6) {
        CALL(0x8C0B86E0u);
        uint32_t pad = gt + 0x17DE0u + c->r[0] * 20u;
        if ((*VIEW(uint32_t, pad) & 0x100u) != 0u) {
            uint32_t btn = (uint32_t)(int32_t)*VIEW(int16_t, pad + 4u) & 0xFFFFFEFFu;
            if (*VIEW(uint32_t, DBG_CHEAT_PREV_BTN_ADDR) == 0u && btn != 0u) {
                for (uint32_t i = 0u; i <= 4u; i++) {
                    uint32_t entry = DBG_CHEAT_TABLE_ADDR + i * 20u;
                    uint32_t seq = *VIEW(uint32_t, entry);
                    if (seq != 0u) {
                        uint8_t pos = *VIEW(uint8_t, entry + 14u);
                        uint32_t want = (uint32_t)(int32_t)*VIEW(int16_t, seq + (uint32_t)pos * 2u);
                        uint8_t next_pos = ((btn & want) != 0u) ? (uint8_t)(pos + 1u) : 0u;
                        *EDIT(uint8_t, entry + 14u) = next_pos;
                        if ((int32_t)(uint32_t)next_pos == (int32_t)*VIEW(int16_t, entry + 12u)) {
                            c->r[4] = i;
                            CALL(0x8C0673E0u);
                        }
                    }
                    if (i < 4u) SPEND(31);
                }
            }
            *EDIT(uint32_t, DBG_CHEAT_PREV_BTN_ADDR) = btn;
        }
    }

    for (uint32_t i = 0u; i <= 4u; i++) {
        uint32_t entry = DBG_CHEAT_TABLE_ADDR + i * 20u;
        if (*VIEW(uint8_t, entry + 15u) != 0u) {
            *EDIT(uint8_t, entry + 15u) = 0u;
            *EDIT(uint8_t, entry + 14u) = 0u;
            int skip = 0;
            if (i == 1u) {
                if (*VIEW(int16_t, gt + 0x18104u) != 6
                    || (uint32_t)(int32_t)*VIEW(int16_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x18100u) > 12u) {
                    skip = 1;
                }
            }
            if (!skip && !(i == 1u && *VIEW(uint32_t, PAD_GAME_MODE_ADDR) != 1u)) {
                for (uint32_t j = 0u; j <= 4u; j++) {
                    *EDIT(uint8_t, DBG_CHEAT_TABLE_ADDR + j * 20u + 14u) = 0u;
                    if (j < 4u) SPEND(5);
                }
                c->r[4] = *VIEW(uint32_t, entry + 16u);
                c->r[5] = 93u;
                c->r[6] = 64u;
                c->r[7] = 100u;
                CALL(0x8C0D5F80u);

                c->r[4] = i;
                CALL(0x8C0672C0u);
                if (i == 1u) {
                    *EDIT(int16_t, gt + 0x18108u) = 1;
                }
            }
        }
        if (i < 4u) SPEND(74);
    }
}
PORT(8c067400) { dbg_update_cheats(c, c->r[4]); }

/* 0x8C0675C0: DEBUG_Process — per-frame debug/menu/cheat dispatcher */
static void dbg_process(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c0675c0u);
    FRAME(32);
    uint32_t prev_flags = *VIEW(uint32_t, gt + 0x18034u);
    *EDIT(int16_t, DBG_PROFILE_SLOT_ADDR) = -3;

    int16_t mode = *VIEW(int16_t, gt + 0x18104u);
    if (mode == 0) {
        if ((*VIEW(uint32_t, gt + 0x18034u) & 8u) != 0u) {
            c->r[4] = gt;
            CALL(0x8C067D20u);
        }
    } else if (mode == 4) {
        c->r[4] = gt;
        CALL(0x8C0678C0u);
        if ((*VIEW(uint32_t, gt + 0x18034u) & 8u) != 0u && (prev_flags & 8u) == 0u) {
            c->r[4] = *VIEW(uint32_t, gt + 0x64u);
            CALL(0x8C06DC00u);
        }
    } else if (mode == 6) {
        *EDIT(int16_t, DBG_PROFILE_SLOT_ADDR) = 0;
        c->r[4] = gt;
        CALL(0x8C06C3C0u);
        *EDIT(int16_t, DBG_PROFILE_SLOT_ADDR) = -3;
        if (*VIEW(int16_t, gt + 0x18108u) == 1) {
            c->r[4] = gt;
            CALL(0x8C067D00u);
        }
    } else if (mode == 7) {
        c->r[4] = gt;
        CALL(0x8C06BCA0u);
    }

    if ((*VIEW(uint32_t, gt + 0x18034u) & 0x4000u) != 0u
        && (*VIEW(uint32_t, gt + 0x17DE4u) & 0x400u) != 0u) {
        c->r[4] = gt;
        CALL(0x8C06BCC0u);
    }

    c->r[4] = gt;
    CALL(0x8C067400u);

    if (*VIEW(int16_t, gt + 0x18104u) == 0
        && (*VIEW(uint32_t, gt + 0x18034u) & 0x00200000u) != 0u) {
        for (int i = 0; i < 9; i++) SPEND(2);
    }

    *EDIT(int16_t, DBG_PROFILE_SLOT_ADDR) = 0;
}
PORT(8c0675c0) { dbg_process(c, c->r[4]); }

/* 0x8C067740: draw HUD & debug overlay elements */
static void dbg_draw_overlay(kr_ctx *c, uint32_t gt, uint32_t arg) {
    ENTER(0x8c067740u);
    FRAME(20);
    int16_t mode = *VIEW(int16_t, gt + 0x18104u);
    if (mode == 0 || *VIEW(int16_t, gt + 0x18108u) == 1 || mode == 4) {
        static const uint32_t hud_fns[8] = {
            0x8C06B1A0u, 0x8C069D20u, 0x8C068920u, 0x8C068D60u,
            0x8C069AA0u, 0x8C069940u, 0x8C06C520u, 0x8C06C720u,
        };
        for (int i = 0; i < 8; i++) {
            c->r[4] = gt;
            c->r[5] = arg;
            CALL(hud_fns[i]);
        }
    }

    mode = *VIEW(int16_t, gt + 0x18104u);
    if (mode == 0 || *VIEW(int16_t, gt + 0x18108u) == 1 || mode == 6 || mode == 4) {
        *EDIT(int16_t, DBG_PROFILE_SLOT_ADDR) = -3;
        c->r[4] = gt;
        CALL(0x8C067F00u);
        *EDIT(int16_t, DBG_PROFILE_SLOT_ADDR) = 0;
    }
}
PORT(8c067740) { dbg_draw_overlay(c, c->r[4], c->r[5]); }

/* 0x8C067840: count entries in a debug menu array terminated by type == 4 */
static uint32_t dbg_menu_count(kr_ctx *c, uint32_t menu) {
    ENTER(0x8c067840u);
    FRAME(4);
    uint32_t cnt = 0u;
    if (menu != 0u) {
        for (;;) {
            if (*VIEW(uint32_t, menu) == 4u) break;
            menu += 24u;
            cnt++;
            if (menu == 0u) break;
            SPEND(7);
        }
    }
    return cnt;
}
PORT(8c067840) { c->r[0] = dbg_menu_count(c, c->r[4]); }

/* 0x8C067880: save current debug menu cursor index in the terminator entry */
static void dbg_menu_save_cursor(kr_ctx *c) {
    ENTER(0x8c067880u);
    FRAME(16);
    c->r[4] = *VIEW(uint32_t, DBG_MENU_PTR_ADDR);
    CALL(0x8C067840u);
    uint32_t menu = *VIEW(uint32_t, DBG_MENU_PTR_ADDR);
    *EDIT(uint32_t, menu + c->r[0] * 24u + 4u) = *VIEW(uint32_t, DBG_MENU_SEL_ADDR);
}
PORT(8c067880) { dbg_menu_save_cursor(c); }

/* 0x8C0678C0: render and process interactive debug menu */
static void dbg_menu_update(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c0678c0u);
    FRAME(56);
    uint32_t pad = gt + 0x17DE0u;
    int32_t step = 1;
    uint32_t menu = *VIEW(uint32_t, DBG_MENU_PTR_ADDR);

    c->r[4] = menu;
    CALL(0x8C067840u);
    int32_t count = (int32_t)c->r[0];
    int32_t last = count - 1;

    ON_STACK(4) {
        *EDIT(uint32_t, c->r[15]) = 0x8C117B90u;
        CALL(0x8C07D640u);
    }

    for (uint32_t i = 0u; *VIEW(uint32_t, menu + i * 24u) != 4u; i++) {
        SPEND(39);
        ON_STACK(4) {
            *EDIT(uint32_t, c->r[15]) = 0x8C117B94u;
            CALL(0x8C07D640u);
        }
        ON_STACK(4) {
            *EDIT(uint32_t, c->r[15]) = (*VIEW(uint32_t, DBG_MENU_SEL_ADDR) == i) ? 0x8C117B98u : 0x8C117BA0u;
            CALL(0x8C07D640u);
        }
        ON_STACK(4) {
            *EDIT(uint32_t, c->r[15]) = *VIEW(uint32_t, menu + i * 24u + 12u);
            CALL(0x8C07D640u);
            *EDIT(uint32_t, c->r[15]) = 0x8C117BA4u;
            CALL(0x8C07D640u);
        }
    }

    ON_STACK(4) {
        *EDIT(uint32_t, c->r[15]) = 0x8C117BA8u;
        CALL(0x8C07D640u);
    }

    for (uint32_t off = 0u; *VIEW(uint32_t, menu + off) != 4u; off += 24u) {
        SPEND(57);
        ON_STACK(4) {
            *EDIT(uint32_t, c->r[15]) = 0x8C117B94u;
            CALL(0x8C07D640u);
        }
        uint32_t entry = menu + off;
        uint32_t type = *VIEW(uint32_t, entry);
        if (type == 0u) {
            uint32_t val = *VIEW(uint32_t, *VIEW(uint32_t, entry + 16u));
            uint32_t mask = *VIEW(uint32_t, entry + 20u);
            ON_STACK(4) {
                *EDIT(uint32_t, c->r[15]) = ((val & mask) == mask) ? 0x8C117BB0u : 0x8C117BC0u;
                CALL(0x8C07D640u);
            }
        } else if (type == 1u) {
            ON_STACK(8) {
                *EDIT(uint32_t, c->r[15]) = 0x8C117BD0u;
                *EDIT(uint32_t, c->r[15] + 4u) = *VIEW(uint32_t, *VIEW(uint32_t, entry + 16u));
                CALL(0x8C07D640u);
            }
        }
        ON_STACK(4) {
            *EDIT(uint32_t, c->r[15]) = 0x8C117BA4u;
            CALL(0x8C07D640u);
        }
    }

    uint32_t sel = *VIEW(uint32_t, DBG_MENU_SEL_ADDR);
    if (*VIEW(uint32_t, menu + sel * 24u) == 1u) {
        uint32_t held = *VIEW(uint32_t, pad);
        if ((held & 0x200u) != 0u) step = 10;
        else if ((held & 0x400u) != 0u) step = 100;
        else if ((held & 0x800u) != 0u) step = 1000;
    }

    uint32_t trig = *VIEW(uint32_t, pad + 4u);
    int jumped_submenu = 0;
    if ((trig & 1u) != 0u) {
        int32_t s = *VIEW(int32_t, DBG_MENU_SEL_ADDR);
        *EDIT(int32_t, DBG_MENU_SEL_ADDR) = (s > 0) ? (s - 1) : last;
    } else if ((trig & 2u) != 0u) {
        int32_t s = *VIEW(int32_t, DBG_MENU_SEL_ADDR);
        *EDIT(int32_t, DBG_MENU_SEL_ADDR) = (s < last) ? (s + 1) : 0;
    } else if ((trig & 4u) != 0u || (*VIEW(uint32_t, gt + 0x17E34u) & 0x80u) != 0u) {
        uint32_t cur = *VIEW(uint32_t, DBG_MENU_SEL_ADDR);
        uint32_t entry = menu + cur * 24u;
        uint32_t type = *VIEW(uint32_t, entry);
        if (type == 0u) {
            uint32_t p = *VIEW(uint32_t, entry + 16u);
            *EDIT(uint32_t, p) |= *VIEW(uint32_t, entry + 20u);
        } else if (type == 2u && (*VIEW(uint32_t, gt + 0x17E34u) & 0x80u) != 0u) {
            CALL(*VIEW(uint32_t, entry + 16u));
        } else {
            uint32_t cur2 = *VIEW(uint32_t, DBG_MENU_SEL_ADDR);
            uint32_t entry2 = menu + cur2 * 24u;
            uint32_t type2 = *VIEW(uint32_t, entry2);
            if (type2 == 1u) {
                uint32_t p = *VIEW(uint32_t, entry2 + 16u);
                *EDIT(int32_t, p) -= step;
            } else if (type2 == 3u) {
                *EDIT(uint32_t, menu + (uint32_t)count * 24u + 4u) = cur2;
                uint32_t sub = *VIEW(uint32_t, entry2 + 16u);
                *EDIT(uint32_t, DBG_MENU_PTR_ADDR) = sub;
                c->r[4] = sub;
                CALL(0x8C067840u);
                uint32_t sub_cur = *VIEW(uint32_t, *VIEW(uint32_t, DBG_MENU_PTR_ADDR) + c->r[0] * 24u + 4u);
                *EDIT(uint32_t, DBG_MENU_SEL_ADDR) = sub_cur;
                jumped_submenu = 1;
            }
        }
    } else if ((trig & 8u) != 0u) {
        uint32_t cur = *VIEW(uint32_t, DBG_MENU_SEL_ADDR);
        uint32_t entry = menu + cur * 24u;
        uint32_t type = *VIEW(uint32_t, entry);
        if (type == 0u) {
            uint32_t p = *VIEW(uint32_t, entry + 16u);
            *EDIT(uint32_t, p) &= ~*VIEW(uint32_t, entry + 20u);
        } else if (type == 1u) {
            uint32_t p = *VIEW(uint32_t, entry + 16u);
            *EDIT(int32_t, p) += step;
        }
    }

    if (!jumped_submenu) {
        uint32_t cur = *VIEW(uint32_t, DBG_MENU_SEL_ADDR);
        uint32_t entry = menu + cur * 24u;
        if (*VIEW(uint32_t, entry) == 1u) {
            uint32_t p = *VIEW(uint32_t, entry + 16u);
            int32_t val = *VIEW(int32_t, p);
            int32_t lo = *VIEW(int32_t, entry + 4u);
            if (val < lo) *EDIT(int32_t, p) = lo;

            uint32_t entry2 = menu + *VIEW(uint32_t, DBG_MENU_SEL_ADDR) * 24u;
            uint32_t p2 = *VIEW(uint32_t, entry2 + 16u);
            int32_t hi = *VIEW(int32_t, entry2 + 8u);
            if (*VIEW(int32_t, p2) > hi) *EDIT(int32_t, p2) = hi;
        }

        if (*VIEW(uint32_t, DBG_MENU_PTR_ADDR) == 0x8C13C174u) {
            c->r[4] = 0xFFFFFFFFu;
            CALL(0x8C0D6AA0u);
            c->r[4] = 0xFFFFFFFFu;
            CALL(0x8C0D5C00u);
            c->r[4] = 0xFFFFFFFFu;
            CALL(0x8C0D5C20u);

            *EDIT(uint8_t, gt + 0x17DAAu) = ((*VIEW(uint32_t, gt + 0x18034u) & 0x00080000u) != 0u) ? 1u : 0u;
            if ((*VIEW(uint32_t, gt + 0x18038u) & 0x00040000u) != 0u) {
                *EDIT(uint8_t, gt + 0x17DA9u) = 1u;
                CALL(0x8C0D5740u);
            } else {
                *EDIT(uint8_t, gt + 0x17DA9u) = 0u;
                CALL(0x8C0D5780u);
            }
            if ((*VIEW(uint32_t, gt + 0x18038u) & 0x1000u) != 0u) {
                *EDIT(uint8_t, gt + 0x17DA8u) = 1u;
                CALL(0x8C0D5B40u);
            } else {
                *EDIT(uint8_t, gt + 0x17DA8u) = 0u;
                CALL(0x8C0D5B80u);
            }
        }
    }
}
PORT(8c0678c0) { dbg_menu_update(c, c->r[4]); }

/* 0x8C067D00: pause-cheat overlay stub */
static void dbg_pause_stub(kr_ctx *c) {
    ENTER(0x8c067d00u);
    FRAME(4);
}
PORT(8c067d00) { dbg_pause_stub(c); }

/* 0x8C067D20: debug free-camera controller on pad 2 */
static void dbg_free_camera(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c067d20u);
    FRAME(96);
    uint32_t cam = *VIEW(uint32_t, gt + 0x64u);
    uint32_t pad2 = gt + 0x17DF4u;
    uint32_t btn = *VIEW(uint32_t, pad2);

    int32_t angle = 0;
    if ((btn & 5u) == 5u) angle = 0x0A00;
    else if ((btn & 9u) == 9u) angle = 0x0600;
    else if ((btn & 6u) == 6u) angle = 0x0E00;
    else if ((btn & 10u) == 10u) angle = 0x0200;
    else if ((btn & 2u) != 0u) angle = 0x1000;
    else if ((btn & 4u) != 0u) angle = 0x0C00;
    else if ((btn & 8u) != 0u) angle = 0x0400;
    else if ((btn & 1u) != 0u) angle = 0x0800;

    if (angle != 0) {
        *EDIT(int16_t, IN_FRAME(0)) = 0;
        *EDIT(int16_t, IN_FRAME(2)) = -20;
        *EDIT(int16_t, IN_FRAME(4)) = 0;
        *EDIT(int16_t, IN_FRAME(6)) = 0;
        *EDIT(uint32_t, IN_FRAME(8)) = 0u;
        *EDIT(uint32_t, IN_FRAME(12)) = 0u;
        *EDIT(uint32_t, IN_FRAME(16)) = 0u;
        *EDIT(uint32_t, IN_FRAME(20)) = 0u;

        c->r[4] = IN_FRAME(24);
        CALL(0x8C08F4E0u);

        c->r[4] = cam;
        c->r[5] = IN_FRAME(56);
        CALL(0x8C06DC40u);

        int32_t yaw = angle + *VIEW(int16_t, IN_FRAME(60));
        c->r[4] = (uint32_t)(int32_t)(int16_t)yaw;
        c->r[5] = IN_FRAME(24);
        CALL(0x8C0622C0u);

        for (uint32_t i = 0u; i < 9u; i++) {
            *EDIT(int16_t, 0x8C1A89A0u + i * 2u) = *VIEW(int16_t, IN_FRAME(24u + i * 2u));
        }
        *EDIT(int16_t, 0x8C1A89F8u) = *VIEW(int16_t, IN_FRAME(0));
        *EDIT(int16_t, 0x8C1A89FAu) = *VIEW(int16_t, IN_FRAME(2));
        *EDIT(int16_t, 0x8C1A89FCu) = *VIEW(int16_t, IN_FRAME(4));
        CALL(0x8C05FFC0u);

        *EDIT(uint32_t, IN_FRAME(8)) = *VIEW(uint32_t, 0x8C1A8C90u);
        *EDIT(uint32_t, IN_FRAME(12)) = *VIEW(uint32_t, 0x8C1A8C94u);
        *EDIT(uint32_t, IN_FRAME(16)) = *VIEW(uint32_t, 0x8C1A8C98u);

        c->r[4] = cam;
        c->r[5] = IN_FRAME(8);
        CALL(0x8C06DC80u);
    }

    c->r[4] = cam;
    c->r[5] = pad2;
    CALL(0x8C06DCC0u);
}
PORT(8c067d20) { dbg_free_camera(c, c->r[4]); }

/* 0x8C067F00: print debug coordinates and timing counters */
static void dbg_print_stats(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c067f00u);
    FRAME(20);
    if ((*VIEW(uint32_t, gt + 0x18034u) & 0x04000004u) == 0u) return;

    ON_STACK(4) {
        *EDIT(uint32_t, c->r[15]) = 0x8C117BE0u;
        CALL(0x8C07D640u);
    }

    if ((*VIEW(uint32_t, gt + 0x18034u) & 0x04000000u) == 0u) return;

    if ((uint32_t)(int32_t)*VIEW(int16_t, gt + 0x18100u) <= 9u) {
        c->r[4] = 0u;
        CALL(0x8C0ADCC0u);
        uint32_t racer = c->r[0];
        ON_STACK(8) {
            uint32_t inst = *VIEW(uint32_t, racer + 8u);
            *EDIT(uint32_t, c->r[15]) = 0x8C117BE4u;
            *EDIT(int32_t, c->r[15] + 4u) = *VIEW(int16_t, inst + 88u);
            CALL(0x8C07D640u);

            inst = *VIEW(uint32_t, racer + 8u);
            *EDIT(uint32_t, c->r[15]) = 0x8C117BECu;
            *EDIT(int32_t, c->r[15] + 4u) = *VIEW(int16_t, inst + 90u);
            CALL(0x8C07D640u);

            inst = *VIEW(uint32_t, racer + 8u);
            *EDIT(uint32_t, c->r[15]) = 0x8C117BF4u;
            *EDIT(int32_t, c->r[15] + 4u) = *VIEW(int16_t, inst + 92u);
            CALL(0x8C07D640u);
        }
    }

    ON_STACK(8) {
        *EDIT(uint32_t, c->r[15]) = 0x8C117BFCu;
        *EDIT(uint32_t, c->r[15] + 4u) = *VIEW(uint32_t, 0x8C13B944u + 12u);
        CALL(0x8C07D640u);

        *EDIT(uint32_t, c->r[15]) = 0x8C117C08u;
        *EDIT(uint32_t, c->r[15] + 4u) = *VIEW(uint32_t, gt + 0x1804Cu);
        CALL(0x8C07D640u);

        *EDIT(uint32_t, c->r[15]) = 0x8C117C14u;
        *EDIT(uint32_t, c->r[15] + 4u) = *VIEW(uint32_t, gt + 0x180B4u);
        CALL(0x8C07D640u);
    }
}
PORT(8c067f00) { dbg_print_stats(c, c->r[4]); }
