/* OpenMagicalRacingTour's port: OBTABLE level object initialization and script binding (0x8C090C00..0x8C090F80).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "mrt_port.h"

#define FONT_PRINT_FN           0x8C07D640u
#define OBTABLE_FIND_OBJ_FN     0x8C090C40u
#define OBTABLE_CLEAR_SCR_FN    0x8C090D60u
#define SCRIPT_FIND_BY_NAME_FN  0x8C098820u
#define PRINTF_FN               0x8C0E48D8u

#define STR_KEEP_OBJ_NAME       0x8C1182F0u
#define MSG_BAD_OBJECT          0x8C11835Cu
#define MSG_TOO_MANY_VERTS      0x8C118380u
#define OBTABLE_SAVED_VAL_SRC   0x8C1CED04u
#define OBTABLE_SAVED_VAL_DST   0x8C1CED08u

static uint32_t gt_ptr(kr_ctx *c) {
    (void)c;
    return *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
}

/* 0x8C090C00: send init message (1, 0) to instance script and mark initialized (0x200000) */
PORT(8c090c00) {
    ENTER(0x8c090c00u);
    uint32_t inst = c->r[4];
    uint32_t fn = *VIEW(uint32_t, inst + 0xF8u);
    if (fn != 0u) {
        c->r[4] = inst;
        c->r[5] = gt_ptr(c);
        c->r[6] = 1u;
        c->r[7] = 0u;
        CALL(fn);
        *EDIT(uint32_t, inst + 0x14u) = *VIEW(uint32_t, inst + 0x14u) | 0x00200000u;
    }
}

/* 0x8C090CA0: lowercase level name prefix, populate global object table, and bind scripts */
PORT(8c090ca0) {
    ENTER(0x8c090ca0u);
    uint32_t level = c->r[4];
    uint32_t obj_list = *VIEW(uint32_t, level + 0x3Cu);
    uint32_t name_ptr = *VIEW(uint32_t, level + 0x90u);
    for (uint32_t i = 0; *VIEW(int8_t, name_ptr + i) != '_'; i++) {
        if (i > 0u) SPEND(14);
        *EDIT(uint8_t, name_ptr + i) = (uint8_t)(*VIEW(uint8_t, name_ptr + i) | 32u);
    }

    uint32_t sym = MRT_SCRIPT_TABLE_ADDR;
    int first_sym = 1;
    while (*VIEW(uint32_t, sym) != 0u) {
        if (!first_sym) SPEND(9);
        first_sym = 0;
        c->r[4] = *VIEW(uint32_t, sym);
        CALL(OBTABLE_FIND_OBJ_FN);
        *EDIT(uint32_t, sym + 4u) = c->r[0];
        sym += 8u;
    }

    uint32_t cur = obj_list;
    int first_obj = 1;
    while (*VIEW(uint32_t, cur) != obj_list) {
        if (!first_obj) SPEND(21);
        first_obj = 0;
        uint32_t obj = *VIEW(uint32_t, cur);
        if (obj != 0u) {
            c->r[4] = *VIEW(uint32_t, obj + 0x24u);
            CALL(SCRIPT_FIND_BY_NAME_FN);
            uint32_t fn = c->r[0];
            *EDIT(uint32_t, obj + 0x34u) = fn;
            if (fn != 0u) {
                c->r[4] = 0u;
                c->r[5] = gt_ptr(c);
                c->r[6] = 15u;
                c->r[7] = obj;
                CALL(fn);
            }
        }
        cur += 4u;
    }
}

/* 0x8C090DA0: validate level objects and tag animated face indices in each model */
PORT(8c090da0) {
    ENTER(0x8c090da0u);
    uint32_t level = c->r[4];
    uint32_t list_base = *VIEW(uint32_t, level + 0x3Cu);
    uint32_t cur = list_base;
    FRAME(24);
    int first_obj = 1;

    while (*VIEW(uint32_t, cur) != list_base) {
        if (!first_obj) SPEND(182);
        first_obj = 0;
        uint32_t obj = *VIEW(uint32_t, cur);
        if (obj != 0u) {
            if (*VIEW(int16_t, obj + 8u) != 4) {
                uint32_t oname = *VIEW(uint32_t, obj + 0x28u);
                if (*VIEW(uint32_t, oname) != *VIEW(uint32_t, STR_KEEP_OBJ_NAME) ||
                    *VIEW(uint32_t, oname + 4u) != *VIEW(uint32_t, STR_KEEP_OBJ_NAME + 4u)) {
                    *EDIT(uint32_t, cur) = 0u;
                }
                *EDIT(uint32_t, c->r[15] + 0u) = MSG_BAD_OBJECT;
                *EDIT(uint32_t, c->r[15] + 4u) = *VIEW(uint32_t, obj + 0x28u);
                CALL(FONT_PRINT_FN);
                *EDIT(uint32_t, c->r[15] + 0u) = MSG_BAD_OBJECT;
                *EDIT(uint32_t, c->r[15] + 4u) = *VIEW(uint32_t, obj + 0x28u);
                CALL(PRINTF_FN);

                uint32_t lv = *VIEW(uint32_t, gt_ptr(c) + 0x60u);
                uint32_t intro = *VIEW(uint32_t, *VIEW(uint32_t, lv) + 0x14u);
                uint32_t intro_end = intro + *VIEW(uint32_t, lv + 0x7Cu) * 48u;
                uint32_t intro_start = intro;
                for (; intro < intro_end; intro += 48u) {
                    if (intro > intro_start) SPEND(8);
                    if (*VIEW(uint32_t, intro) == obj) {
                        *EDIT(uint32_t, intro) = 0u;
                    }
                }
            } else {
                int32_t num_models = *VIEW(int16_t, obj + 0x0Cu);
                uint32_t extra = *VIEW(uint32_t, obj + 0x3Cu);
                if (extra != 0u) num_models += *VIEW(int16_t, extra);
                int32_t max_verts = *VIEW(int32_t, level + 0x10Cu);

                int32_t m = 0;
                while (m < num_models) {
                    uint32_t model = *VIEW(uint32_t, *VIEW(uint32_t, obj + 0x10u) + ((uint32_t)m << 2));
                    if (*VIEW(int16_t, model) > max_verts) {
                        *EDIT(uint32_t, c->r[15] + 0u) = MSG_TOO_MANY_VERTS;
                        *EDIT(uint32_t, c->r[15] + 4u) = *VIEW(uint32_t, obj + 0x28u);
                        *EDIT(int32_t,  c->r[15] + 8u) = m;
                        *EDIT(int32_t,  c->r[15] + 12u) = max_verts;
                        *EDIT(int32_t,  c->r[15] + 16u) = (int32_t)*VIEW(int16_t, model);
                        CALL(FONT_PRINT_FN);
                    }
                    int16_t nsegs = *VIEW(int16_t, model + 6u);
                    m++;
                    if (nsegs <= 0) {
                        SPEND(29);
                        continue;
                    }
                    uint32_t segs = *VIEW(uint32_t, model + 0x18u);
                    uint32_t faces = *VIEW(uint32_t, model + 0x14u);
                    for (int32_t s = 0; s < nsegs; s++) {
                        if (s > 0) SPEND(38);
                        uint32_t seg = segs + (uint32_t)(s * 24);
                        if ((*VIEW(uint32_t, seg) & 8u) != 0u) {
                            uint32_t fcur = faces + (uint32_t)((int32_t)*VIEW(int16_t, seg + 4u) * 12);
                            uint32_t fend = faces + (uint32_t)((int32_t)*VIEW(int16_t, seg + 6u) * 12);
                            if (fcur <= fend) {
                                uint8_t tag = (uint8_t)(s - 11);
                                uint32_t fstart = fcur;
                                for (; fcur <= fend; fcur += 12u) {
                                    if (fcur > fstart) SPEND(5);
                                    *EDIT(uint8_t, fcur + 6u) = tag;
                                }
                            }
                        }
                    }
                    SPEND(70);
                }
            }
        }
        cur += 4u;
    }
    *EDIT(uint32_t, OBTABLE_SAVED_VAL_DST) = *VIEW(uint32_t, OBTABLE_SAVED_VAL_SRC);
}

/* 0x8C090F80: OBTABLE_LevelInit */
PORT(8c090f80) {
    ENTER(0x8c090f80u);
    uint32_t level = c->r[4];
    c->r[4] = level;
    CALL(0x8c090da0u);
    CALL(OBTABLE_CLEAR_SCR_FN);
    c->r[4] = level;
    CALL(0x8c090ca0u);
}
