/* OpenMagicalRacingTour's port: core object-script registry and instance helpers (0x8C098000..0x8C0988FF).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "mrt_port.h"

#define ROT_MATRIX_FN           0x8C062800u
#define INST_CALC_LIST_IDX      0x8C086F40u
#define INST_BIRTH_OBJ_FN       0x8C087E00u
#define INST_DEACTIVATE_FN      0x8C088340u
#define OBTABLE_FIND_OBJ_FN     0x8C090C40u
#define SIGNAL_DISPATCH_MASK_FN 0x8C09CB80u
#define LIST_INSERT_FN          0x8C0B4F40u
#define LIST_REMOVE_FN          0x8C0B4F60u
#define SFX_STOP_INST_A         0x8C0D6EE0u
#define SFX_STOP_INST_B         0x8C0D7040u
#define STRCMP_FN               0x8C0E4A88u
#define CHUNKY_STR_ADDR         0x8C1183C4u
#define SCRIPT_TABLE_LOOKUP     0x8C13CF2Cu
#define OBJECT_SCRIPT_TABLE     0x8C1910A0u

static uint32_t gt_ptr(kr_ctx *c) {
    (void)c;
    return *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
}

/* 0x8C097BC0: apply 4.12 fixed-point damping to velocity r4 (returning 0 on zero-crossing) */
PORT(8c097bc0) {
    ENTER(0x8c097bc0u);
    int32_t val = (int32_t)c->r[4];
    int32_t damp = (int32_t)c->r[5];
    int32_t delta = (val * damp) >> 12;
    if ((damp != 0 && delta == 0) || (val < 0 ? (delta < val) : (delta > val))) {
        c->r[0] = 0u;
    } else {
        c->r[0] = (uint32_t)(val - delta);
    }
}

/* 0x8C097D20: set instance flags |= r5 and re-bucket into active draw/update list */
PORT(8c097d20) {
    ENTER(0x8c097d20u);
    uint32_t inst = c->r[4];
    *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) | c->r[5];
    c->r[4] = inst;
    CALL(INST_CALC_LIST_IDX);
    uint32_t bucket = c->r[0];
    c->r[4] = inst;
    CALL(LIST_REMOVE_FN);
    uint32_t list_hdr = *VIEW(uint32_t, gt_ptr(c) + 0x68u) + (bucket << 3) + 12u;
    c->r[4] = list_hdr;
    c->r[5] = inst;
    CALL(LIST_INSERT_FN);
}

/* 0x8C097D80: clear instance flags &= ~r5 and re-bucket into active draw/update list */
PORT(8c097d80) {
    ENTER(0x8c097d80u);
    uint32_t inst = c->r[4];
    *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) & ~c->r[5];
    c->r[4] = inst;
    CALL(INST_CALC_LIST_IDX);
    uint32_t bucket = c->r[0];
    c->r[4] = inst;
    CALL(LIST_REMOVE_FN);
    uint32_t list_hdr = *VIEW(uint32_t, gt_ptr(c) + 0x68u) + (bucket << 3) + 12u;
    c->r[4] = list_hdr;
    c->r[5] = inst;
    CALL(LIST_INSERT_FN);
}

/* 0x8C097DE0: stop ambient/looping sounds owned by instance r4 */
PORT(8c097de0) {
    ENTER(0x8c097de0u);
    uint32_t inst = c->r[4];
    uint32_t obj = *VIEW(uint32_t, inst + 0x1Cu);
    if ((*VIEW(uint32_t, obj) & 0x00400000u) != 0u) {
        *EDIT(uint32_t, inst + 0x14u) = *VIEW(uint32_t, inst + 0x14u) | 0x2000u;
        uint32_t snd = *VIEW(uint32_t, obj + 0x2Cu);
        FRAME(8);
        *EDIT(uint32_t, c->r[15]) = inst + 0x14u;
        c->r[4] = snd; c->r[5] = inst + 0x40u; c->r[6] = inst + 0x58u; c->r[7] = 0u;
        CALL(SFX_STOP_INST_A);
        *EDIT(uint32_t, c->r[15]) = inst + 0x14u;
        c->r[4] = snd; c->r[5] = inst + 0x40u; c->r[6] = inst + 0x58u; c->r[7] = 0u;
        CALL(SFX_STOP_INST_A);
        c->r[4] = snd; c->r[5] = inst + 0x40u;
        CALL(SFX_STOP_INST_B);
    }
}

/* 0x8C097E60: dispatch instance destroy signal (bit 0x04000000) once */
PORT(8c097e60) {
    ENTER(0x8c097e60u);
    uint32_t inst = c->r[4];
    if ((*VIEW(uint32_t, inst + 0x14u) & 0x04000000u) == 0u) {
        c->r[4] = 0x04000000u;
        c->r[5] = inst;
        CALL(SIGNAL_DISPATCH_MASK_FN);
        *EDIT(uint32_t, inst + 0x14u) = *VIEW(uint32_t, inst + 0x14u) | 0x04000000u;
    }
}

/* 0x8C097EA0: wrapper forwarding to 0x8C097DE0 */
PORT(8c097ea0) {
    ENTER(0x8c097ea0u);
    CALL(0x8c097de0u);
}

/* 0x8C097EC0: spawn debris chunks ("chunky__") scaled by model radius */
PORT(8c097ec0) {
    ENTER(0x8c097ec0u);
    uint32_t inst = c->r[4];
    c->r[4] = CHUNKY_STR_ADDR;
    CALL(OBTABLE_FIND_OBJ_FN);
    uint32_t chunky_obj = c->r[0];
    uint32_t models = *VIEW(uint32_t, *VIEW(uint32_t, inst + 0x1Cu) + 0x10u);
    uint32_t model = *VIEW(uint32_t, models + ((uint32_t)(int32_t)*VIEW(int16_t, inst + 0xA2u) << 2));
    int32_t rad = *VIEW(int16_t, model + 0x26u);
    if (rad < 0) rad += 511;
    int32_t count = (int16_t)(rad >> 9) + 4;
    if (count > 8) count = 8;
    for (int32_t i = 0; i < count; i++) {
        if (i > 0) SPEND(8);
        c->r[4] = inst;
        c->r[5] = chunky_obj;
        CALL(INST_BIRTH_OBJ_FN);
    }
}

/* 0x8C097F40: destroy/deactivate instance r4 (stop sounds, fire destroy signal, spawn chunks) */
PORT(8c097f40) {
    ENTER(0x8c097f40u);
    uint32_t inst = c->r[4];
    *EDIT(uint32_t, inst + 0x18u) = *VIEW(uint32_t, inst + 0x18u) | 0x200u;
    uint32_t obj = *VIEW(uint32_t, inst + 0x1Cu);
    c->r[4] = inst;
    CALL(0x8c097de0u);
    c->r[4] = inst;
    CALL(0x8c097e60u);
    uint32_t intro = *VIEW(uint32_t, inst + 0x20u);
    if (intro != 0u) {
        *EDIT(uint32_t, intro + 0x18u) = *VIEW(uint32_t, intro + 0x18u) | 0x10u;
    }
    if ((*VIEW(uint32_t, obj + 4u) & 224u) != 0u) {
        c->r[4] = inst;
        CALL(0x8c097ec0u);
    }
    c->r[4] = inst;
    CALL(INST_DEACTIVATE_FN);
}

/* 0x8C0980C0: transform local offset (r5, r6, r7) by instance matrix into world out (stack arg 0) */
PORT(8c0980c0) {
    ENTER(0x8c0980c0u);
    uint32_t inst = c->r[4];
    int16_t lx = (int16_t)c->r[5];
    int16_t ly = (int16_t)c->r[6];
    int16_t lz = (int16_t)c->r[7];
    uint32_t out = *VIEW(uint32_t, c->r[15]);
    int16_t m[9];
    uint32_t mat_ptr = *VIEW(uint32_t, inst + 0x30u);
    if (mat_ptr) {
        for (uint32_t i = 0; i < 9u; i++) {
            m[i] = *VIEW(int16_t, mat_ptr + (i << 1));
        }
    } else {
        FRAME(32);
        c->r[4] = inst + 0x60u;
        c->r[5] = c->r[15];
        CALL(ROT_MATRIX_FN);
        for (uint32_t i = 0; i < 9u; i++) {
            m[i] = *VIEW(int16_t, c->r[15] + (i << 1));
        }
    }
    int16_t rx = (int16_t)((((int32_t)lx * m[0]) >> 12) + (((int32_t)ly * m[1]) >> 12) + (((int32_t)lz * m[2]) >> 12));
    int16_t ry = (int16_t)((((int32_t)lx * m[3]) >> 12) + (((int32_t)ly * m[4]) >> 12) + (((int32_t)lz * m[5]) >> 12));
    int16_t rz = (int16_t)((((int32_t)lx * m[6]) >> 12) + (((int32_t)ly * m[7]) >> 12) + (((int32_t)lz * m[8]) >> 12));
    *EDIT(int16_t, out + 0u) = (int16_t)(rx + *VIEW(int16_t, inst + 0x58u));
    *EDIT(int16_t, out + 2u) = (int16_t)(ry + *VIEW(int16_t, inst + 0x5Au));
    *EDIT(int16_t, out + 4u) = (int16_t)(rz + *VIEW(int16_t, inst + 0x5Cu));
}

/* 0x8C098480: look up script/object name index in 18-entry table at 0x8C13CF2C (stride 20) */
PORT(8c098480) {
    ENTER(0x8c098480u);
    uint32_t name = c->r[4];
    for (uint32_t i = 0; i < 18u; i++) {
        if (i > 0u) SPEND(13);
        c->r[4] = name;
        c->r[5] = *VIEW(uint32_t, SCRIPT_TABLE_LOOKUP + i * 20u);
        CALL(STRCMP_FN);
        if (c->r[0] == 0u) {
            c->r[0] = i;
            return;
        }
    }
    c->r[0] = 0xFFFFu;
}

/* 0x8C0984E0: find object by 8-byte name in level->objectList (gt->level[0x3C]) */
PORT(8c0984e0) {
    ENTER(0x8c0984e0u);
    uint32_t name = c->r[4];
    uint32_t gt = c->r[5];
    uint32_t base = *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x60u) + 0x3Cu);
    uint32_t n0 = *VIEW(uint32_t, name);
    uint32_t n1 = *VIEW(uint32_t, name + 4u);
    uint32_t cur = base;
    int first = 1;
    while (*VIEW(uint32_t, cur) != base) {
        if (!first) SPEND(19);
        first = 0;
        uint32_t obj = *VIEW(uint32_t, cur);
        if (obj) {
            uint32_t oname = *VIEW(uint32_t, obj + 0x28u);
            if (*VIEW(uint32_t, oname) == n0 && *VIEW(uint32_t, oname + 4u) == n1) {
                c->r[0] = obj;
                return;
            }
        }
        cur += 4u;
    }
    c->r[0] = 0u;
}

/* 0x8C098580: link contiguous 24-byte script table entries via next pointer (+0x14) and return count */
PORT(8c098580) {
    ENTER(0x8c098580u);
    uint32_t cur = c->r[4];
    int16_t count = 0;
    while (*VIEW(uint32_t, cur + 0x0Cu) != 0u) {
        if (count > 0) SPEND(10);
        *EDIT(uint32_t, cur + 0x14u) = cur + 24u;
        count++;
        cur += 24u;
    }
    c->r[0] = (uint32_t)(int32_t)count;
}

/* 0x8C098720: SCRIPT_LevelInit — chain built-in object_script_table ahead of level scripts */
PORT(8c098720) {
    ENTER(0x8c098720u);
    uint32_t level = c->r[4];
    uint32_t level_scripts = *VIEW(uint32_t, level + 0xECu);
    c->r[4] = level_scripts;
    CALL(0x8c098580u);
    c->r[4] = OBJECT_SCRIPT_TABLE;
    CALL(0x8c098580u);
    int32_t count = (int32_t)c->r[0];
    *EDIT(uint32_t, OBJECT_SCRIPT_TABLE + (uint32_t)(count - 1) * 24u + 0x14u) = level_scripts;
    *EDIT(uint32_t, level + 0xECu) = OBJECT_SCRIPT_TABLE;
}

/* 0x8C098780: SCRIPT_SendLevelBeginMessage — broadcast message 10 to all registered object scripts */
PORT(8c098780) {
    ENTER(0x8c098780u);
    uint32_t level = c->r[4];
    uint32_t node = *VIEW(uint32_t, level + 0xECu);
    uint32_t gt = gt_ptr(c);
    if ((*VIEW(uint32_t, gt + 0x18034u) & 0x10u) != 0u) return;
    int first = 1;
    while (node != 0u) {
        if (!first) SPEND(12);
        first = 0;
        uint32_t fn = *VIEW(uint32_t, node + 0x0Cu);
        if (fn == 0u) break;
        c->r[4] = 0u;
        c->r[5] = gt_ptr(c);
        c->r[6] = 10u;
        c->r[7] = 0u;
        CALL(fn);
        node = *VIEW(uint32_t, node + 0x14u);
    }
}

/* 0x8C098820: find script function by 8-byte name in level->scriptList */
PORT(8c098820) {
    ENTER(0x8c098820u);
    uint32_t name = c->r[4];
    uint32_t n0 = *VIEW(uint32_t, name);
    uint32_t n1 = *VIEW(uint32_t, name + 4u);
    uint32_t level = *VIEW(uint32_t, gt_ptr(c) + 0x60u);
    uint32_t node = *VIEW(uint32_t, level + 0xECu);
    int first = 1;
    while (node != 0u) {
        if (!first) SPEND(14);
        first = 0;
        uint32_t fn = *VIEW(uint32_t, node + 0x0Cu);
        if (fn == 0u) break;
        if (*VIEW(uint32_t, node) == n0 && *VIEW(uint32_t, node + 4u) == n1) {
            c->r[0] = fn;
            return;
        }
        node = *VIEW(uint32_t, node + 0x14u);
    }
    c->r[0] = 0u;
}

/* 0x8C0988A0: initiate instance fade in/out over r5 frames (r6 == 0: fade out, else fade in) */
PORT(8c0988a0) {
    ENTER(0x8c0988a0u);
    uint32_t inst = c->r[4];
    int32_t frames = (int32_t)c->r[5];
    uint32_t mode = c->r[6];
    *EDIT(uint32_t, inst + 0x18u) = *VIEW(uint32_t, inst + 0x18u) | 0x1000u;
    *EDIT(uint8_t, inst + 0x90u) = (mode == 0u) ? 0xFFu : 0x00u;
    int32_t step = mrt_sdiv(c, 256, frames);
    *EDIT(uint8_t, inst + 0x91u) = (uint8_t)mode;
    *EDIT(uint8_t, inst + 0x92u) = (uint8_t)step;
    *EDIT(uint8_t, inst + 0x93u) = (uint8_t)frames;
}
