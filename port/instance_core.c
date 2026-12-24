/* OpenMagicalRacingTour's port: Instance list, pool, lifecycle, and animation core.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "mrt_port.h"

#define INSTANCE_POOL_CAPACITY  250u
#define INSTANCE_STRIDE         352u    /* 0x160 bytes per Instance */
#define INSTANCE_GROUP_COUNT    128u

#define POOL_FREE_LIST_OFF      0x157C4u
#define POOL_LAST_INST_OFF      (4u + (INSTANCE_POOL_CAPACITY - 1u) * INSTANCE_STRIDE)
#define POOL_PREV_LAST_OFF      (4u + (INSTANCE_POOL_CAPACITY - 2u) * INSTANCE_STRIDE)

#define MRT_INST_DELTA_X_ADDR   0x8C1A812Cu
#define MRT_INST_DELTA_Y_ADDR   0x8C1A812Eu
#define MRT_INST_DELTA_Z_ADDR   0x8C1A8130u
#define MRT_SNAP_AXES_ADDR      0x8C13D0A4u
#define MRT_OBJECT_FMT_ADDR     0x8C118084u     /* "Object %s\n" */

static inline uint32_t shld32(uint32_t val, int32_t shift) {
    if (shift >= 0) return val << (shift & 31);
    uint32_t r = (uint32_t)shift & 31u;
    return r ? (val >> (32u - r)) : 0u;
}

static inline int32_t abs32_bits(int32_t v) {
    uint32_t mask = (uint32_t)(v >> 31);
    return (int32_t)(((uint32_t)v ^ mask) - mask);
}

/* 0x8C086E00: INSTANCE_InitInstanceList(list, pool) */
static void instance_init_instance_list(kr_ctx *c, uint32_t list, uint32_t pool) {
    ENTER(0x8c086e00u);
    FRAME(16);

    *EDIT(uint32_t, pool) = INSTANCE_POOL_CAPACITY;

    /* Link pool->instance[1..248] doubly into the free list */
    for (uint32_t i = 1u; i <= 248u; i++) {
        uint32_t prev_inst = pool + 4u + (i - 1u) * INSTANCE_STRIDE;
        uint32_t cur_inst  = prev_inst + INSTANCE_STRIDE;
        uint32_t next_inst = cur_inst + INSTANCE_STRIDE;
        *EDIT(uint32_t, cur_inst + 0x08u) = next_inst;
        *EDIT(uint32_t, cur_inst + 0x0Cu) = prev_inst;
        if (i < 248u) SPEND(9);
    }

    /* Boundary nodes: instance[0] and instance[249] */
    *EDIT(uint32_t, pool + 0x0Cu) = pool + 4u + INSTANCE_STRIDE;
    *EDIT(uint32_t, pool + 0x10u) = 0u;
    *EDIT(uint32_t, pool + POOL_LAST_INST_OFF + 0x0Cu) = pool + POOL_PREV_LAST_OFF;
    *EDIT(uint32_t, pool + POOL_LAST_INST_OFF + 0x08u) = 0u;
    *EDIT(uint32_t, pool + POOL_FREE_LIST_OFF) = pool + 4u;

    *EDIT(uint32_t, list + 0x08u) = pool;
    *EDIT(uint32_t, list + 0x00u) = 0u;
    *EDIT(uint32_t, list + 0x04u) = 0u;

    for (uint32_t i = 0u; i < INSTANCE_GROUP_COUNT; i++) {
        uint32_t grp = list + 0x0Cu + i * 8u;
        *EDIT(uint32_t, grp + 4u) = 0u;
        *EDIT(uint32_t, grp + 0u) = 0u;
        if (i + 1u < INSTANCE_GROUP_COUNT) SPEND(6);
    }

    c->r[4] = 0u;
    CALL(0x8C06C9C0u);
}
PORT(8c086e00) {
    instance_init_instance_list(c, c->r[4], c->r[5]);
}

/* 0x8C086EC0: INSTANCE_NewInstance(list) -> Instance* or 0 */
static uint32_t instance_new_instance(kr_ctx *c, uint32_t list) {
    ENTER(0x8c086ec0u);
    FRAME(12);

    uint32_t pool = *VIEW(uint32_t, list + 0x08u);
    if (*VIEW(uint32_t, pool) == 0u) return 0u;

    c->r[4] = 0u;
    c->r[5] = 1u;
    CALL(0x8C06C980u);

    pool = *VIEW(uint32_t, list + 0x08u);
    *EDIT(uint32_t, pool) -= 1u;

    uint32_t inst = *VIEW(uint32_t, pool + POOL_FREE_LIST_OFF);
    *EDIT(uint32_t, pool + POOL_FREE_LIST_OFF) = *VIEW(uint32_t, inst + 0x08u);

    uint32_t old_first = *VIEW(uint32_t, list + 0x04u);
    *EDIT(uint32_t, list + 0x04u) = inst;
    *EDIT(uint32_t, inst + 0x08u) = old_first;
    if (old_first) {
        *EDIT(uint32_t, old_first + 0x0Cu) = inst;
    }
    *EDIT(uint32_t, inst + 0x0Cu) = 0u;
    *EDIT(uint32_t, list + 0x00u) += 1u;
    return inst;
}
PORT(8c086ec0) {
    c->r[0] = instance_new_instance(c, c->r[4]);
}

/* 0x8C086F40: INSTANCE_InstanceGroupNumber(inst) -> collision/render group bitmask */
static uint32_t instance_group_number(kr_ctx *c, uint32_t inst) {
    ENTER(0x8c086f40u);
    FRAME(28);

    uint32_t obj = *VIEW(uint32_t, inst + 0x1Cu);
    uint32_t oflags = *VIEW(uint32_t, obj);
    uint32_t group = 0u;

    if (oflags & 0x10u) {
        group = (*VIEW(uint32_t, inst + 0x10u) & 0x8000u) == 0u ? 1u : 0u;
    }
    if ((oflags & 0x04u) && !(*VIEW(uint32_t, inst + 0x10u) & 0x2000u)) {
        group |= 2u;
    }
    if ((oflags & 0x08u) && !(*VIEW(uint32_t, inst + 0x10u) & 0x4000u)) {
        group |= 4u;
    }
    if ((oflags & 0x02u) && !(*VIEW(uint32_t, inst + 0x10u) & 0x1000u)) {
        group |= 64u;
        return group;
    }
    if (oflags & 0x01u) {
        group |= 16u;
        return group;
    }

    uint32_t low_bits = group & 3u;
    if (low_bits) {
        CALL(0x8C085B60u);
        *EDIT(uint32_t, IN_FRAME(0)) = MRT_OBJECT_FMT_ADDR;
        *EDIT(uint32_t, IN_FRAME(4)) = *VIEW(uint32_t, *VIEW(uint32_t, inst + 0x1Cu) + 0x28u);
        CALL(0x8C0E48D8u);  /* printf */
        *EDIT(uint32_t, IN_FRAME(0)) = MRT_OBJECT_FMT_ADDR;
        *EDIT(uint32_t, IN_FRAME(4)) = *VIEW(uint32_t, *VIEW(uint32_t, inst + 0x1Cu) + 0x28u);
        CALL(0x8C07D640u);
    }
    return group & ~3u;
}
PORT(8c086f40) {
    c->r[0] = instance_group_number(c, c->r[4]);
}

/* 0x8C087040: INSTANCE_InsertInstanceGroup(list, inst) */
static void instance_insert_instance_group(kr_ctx *c, uint32_t list, uint32_t inst) {
    ENTER(0x8c087040u);
    FRAME(16);

    uint32_t grp = instance_group_number(c, inst);
    c->r[4] = list + 0x0Cu + grp * 8u;
    c->r[5] = inst;
    CALL(0x8C0B4F40u);
}
PORT(8c087040) {
    instance_insert_instance_group(c, c->r[4], c->r[5]);
}

/* 0x8C0870A0: INSTANCE_MarkForRemoval(unused_list, inst) */
static void instance_mark_for_removal(kr_ctx *c, uint32_t inst) {
    ENTER(0x8c0870a0u);
    *EDIT(uint32_t, inst + 0x10u) |= 0x20u;
}
PORT(8c0870a0) {
    instance_mark_for_removal(c, c->r[5]);
}

/* 0x8C0870C0: INSTANCE_UnlinkAndReturnToPool(list, inst) */
static void instance_unlink_and_free(kr_ctx *c, uint32_t list, uint32_t inst) {
    ENTER(0x8c0870c0u);
    FRAME(16);

    uint32_t prev = *VIEW(uint32_t, inst + 0x0Cu);
    uint32_t next = *VIEW(uint32_t, inst + 0x08u);
    if (prev) {
        *EDIT(uint32_t, prev + 0x08u) = next;
    } else {
        *EDIT(uint32_t, list + 0x04u) = next;
    }
    if (next) {
        *EDIT(uint32_t, next + 0x0Cu) = prev;
    }
    *EDIT(uint32_t, list + 0x00u) -= 1u;

    c->r[4] = 0u;
    c->r[5] = 0xFFFFFFFFu;
    CALL(0x8C06C980u);

    uint32_t pool = *VIEW(uint32_t, list + 0x08u);
    *EDIT(uint32_t, pool) += 1u;
    uint32_t old_free = *VIEW(uint32_t, pool + POOL_FREE_LIST_OFF);
    *EDIT(uint32_t, pool + POOL_FREE_LIST_OFF) = inst;
    *EDIT(uint32_t, inst + 0x08u) = old_free;
    *EDIT(uint32_t, inst + 0x0Cu) = 0u;
    if (old_free) {
        *EDIT(uint32_t, old_free + 0x0Cu) = inst;
    }
}
PORT(8c0870c0) {
    instance_unlink_and_free(c, c->r[4], c->r[5]);
}

/* 0x8C087140: INSTANCE_ReallyRemoveInstance(list, inst) */
static void instance_really_remove(kr_ctx *c, uint32_t list, uint32_t inst) {
    ENTER(0x8c087140u);
    FRAME(16);

    instance_unlink_and_free(c, list, inst);

    c->r[4] = inst;
    CALL(0x8C0B4F60u);

    uint32_t intro = *VIEW(uint32_t, inst + 0x20u);
    *EDIT(uint32_t, inst + 0x38u) = 0xFFFFFFFFu;
    if (intro) {
        *EDIT(uint32_t, intro + 0x18u) &= ~8u;
        *EDIT(uint32_t, *VIEW(uint32_t, inst + 0x20u) + 0x20u) = 0u;
    }

    uint32_t proc = *VIEW(uint32_t, inst + 0xF8u);
    if (proc) {
        c->r[4] = inst;
        c->r[5] = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        c->r[6] = 4u;
        c->r[7] = 0u;
        CALL(proc);
    }

    if (*VIEW(uint32_t, inst + 0xF8u) == 0u) {
        uint32_t obj = *VIEW(uint32_t, inst + 0x1Cu);
        if (*VIEW(uint32_t, obj) & 0x400000u) {
            c->r[4] = *VIEW(uint32_t, obj + 0x2Cu);
            c->r[5] = inst + 0x40u;
            CALL(0x8C0D7040u);
        }
    }

    if (*VIEW(uint32_t, inst + 0x10u) & 2u) {
        uint32_t parent = *VIEW(uint32_t, inst + 0x2Cu);
        if (parent && *VIEW(uint32_t, inst + 0x3Cu) == *VIEW(uint32_t, parent + 0x38u)) {
            uint32_t pproc = *VIEW(uint32_t, parent + 0xF8u);
            if (pproc) {
                c->r[4] = parent;
                c->r[5] = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
                c->r[6] = 16u;
                c->r[7] = inst;
                CALL(pproc);
            }
        }
    }

    uint32_t slot0 = *VIEW(uint32_t, inst + 0xF0u);
    if (slot0) {
        *EDIT(int16_t, slot0 + 0x22u) = 0;
    }
    uint32_t slot1 = *VIEW(uint32_t, inst + 0xF4u);
    if (slot1) {
        *EDIT(int16_t, slot1 + 0x22u) = 0;
    }

    if (*VIEW(uint32_t, *VIEW(uint32_t, inst + 0x1Cu) + 4u) & 0x8000u) {
        c->r[4] = inst;
        CALL(0x8C097E60u);
    }
    if (*VIEW(uint32_t, *VIEW(uint32_t, inst + 0x1Cu) + 0x14u) != 0u) {
        c->r[4] = inst;
        CALL(0x8C06DF60u);
    }
}
PORT(8c087140) {
    instance_really_remove(c, c->r[4], c->r[5]);
}

/* 0x8C087260: INSTANCE_CheckLinkedGroupKill(unused_list, inst) */
static void instance_check_linked_group_kill(kr_ctx *c, uint32_t inst) {
    ENTER(0x8c087260u);
    FRAME(12);

    uint32_t flags = *VIEW(uint32_t, inst + 0x10u);
    if ((flags & 2u) == 0u) {
        uint32_t intro = *VIEW(uint32_t, inst + 0x20u);
        uint32_t multi = *VIEW(uint32_t, intro + 4u);
        if (multi != 0u && (flags & 0x10u) == 0u) {
            uint32_t count = *VIEW(uint32_t, multi);
            uint32_t ready = 0u;
            if (count != 0u) {
                for (uint32_t i = 0u; i < count; i++) {
                    uint32_t entry = *VIEW(uint32_t, multi + 4u + i * 4u);
                    if (!entry) {
                        ready++;
                    } else {
                        uint32_t e_inst = *VIEW(uint32_t, entry + 0x20u);
                        if (!e_inst) {
                            ready++;
                        } else if ((*VIEW(uint32_t, e_inst + 0x10u) & 0x420u) == 0x20u) {
                            ready++;
                        }
                    }
                    if (i + 1u < count) SPEND(17);
                }
            }

            multi = *VIEW(uint32_t, intro + 4u);
            count = *VIEW(uint32_t, multi);
            if (count != ready && count != 0u) {
                for (uint32_t i = 0u; i < count; i++) {
                    uint32_t entry = *VIEW(uint32_t, multi + 4u + i * 4u);
                    if (entry) {
                        uint32_t e_inst = *VIEW(uint32_t, entry + 0x20u);
                        if (e_inst) {
                            *EDIT(uint32_t, e_inst + 0x10u) &= ~0x20u;
                        }
                    }
                    if (i + 1u < count) SPEND(12);
                }
            }
            return;
        }
    }

    instance_mark_for_removal(c, inst);
}
PORT(8c087260) {
    instance_check_linked_group_kill(c, c->r[5]);
}

/* 0x8C087300: INSTANCE_CleanUpInstanceList(list, mark_intro_dead) */
static void instance_cleanup_list(kr_ctx *c, uint32_t list, uint32_t mark_intro_dead) {
    ENTER(0x8c087300u);
    FRAME(32);

    uint32_t inst = *VIEW(uint32_t, list + 0x04u);
    while (inst) {
        uint32_t next = *VIEW(uint32_t, inst + 0x08u);
        uint32_t flags = *VIEW(uint32_t, inst + 0x10u);
        if ((flags & 0x400u) == 0u) {
            if (flags & 0x20u) {
                instance_check_linked_group_kill(c, inst);
            }
        } else if (flags & 0x20u) {
            *EDIT(uint32_t, inst + 0x10u) = flags & ~0x20u;
        }
        inst = next;
        if (inst) SPEND(24);
    }

    inst = *VIEW(uint32_t, list + 0x04u);
    while (inst) {
        uint32_t next = *VIEW(uint32_t, inst + 0x08u);
        if (*VIEW(uint32_t, inst + 0x10u) & 0x20u) {
            uint32_t intro = *VIEW(uint32_t, inst + 0x20u);
            if (intro && mark_intro_dead) {
                *EDIT(uint32_t, intro + 0x18u) |= 0x10u;
            }
            instance_really_remove(c, list, inst);
        }
        inst = next;
        if (inst) SPEND(21);
    }
}
PORT(8c087300) {
    instance_cleanup_list(c, c->r[4], c->r[5]);
}

/* 0x8C0873C0: INSTANCE_CleanupAll(gameTracker) */
static void instance_cleanup_all(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c0873c0u);
    FRAME(8);
    instance_cleanup_list(c, *VIEW(uint32_t, gt + 0x68u), 1u);
}
PORT(8c0873c0) {
    instance_cleanup_all(c, c->r[4]);
}

/* 0x8C0873E0: INSTANCE_DeactivateFarInstances(gameTracker, ref1, ref2) */
static void instance_deactivate_far(kr_ctx *c, uint32_t gt, uint32_t ref1, uint32_t ref2) {
    ENTER(0x8c0873e0u);
    FRAME(60);

    uint32_t list = *VIEW(uint32_t, gt + 0x68u);
    uint32_t inst = *VIEW(uint32_t, list + 0x04u);
    int32_t best_dist2 = 0x7FFFFFFF;

    while (inst) {
        int kill_now = 0;
        uint32_t intro = *VIEW(uint32_t, inst + 0x20u);
        if (intro) {
            uint32_t iflags = *VIEW(uint32_t, intro + 0x18u);
            uint32_t mask1 = shld32(0x8000u, *VIEW(int32_t, ref1 + 0x7Cu));
            if (iflags & mask1) {
                int match = 1;
                if (ref2) {
                    uint32_t mask2 = shld32(0x8000u, *VIEW(int32_t, ref2 + 0x7Cu));
                    if ((iflags & mask2) == 0u) match = 0;
                }
                if (match && (*VIEW(uint32_t, inst + 0x10u) & 2u) == 0u) {
                    kill_now = 1;
                }
            }
        }

        if (!kill_now) {
            if (ref1) {
                int16_t dx = (int16_t)(*VIEW(int16_t, inst + 0x58u) - *VIEW(int16_t, ref1 + 0u));
                int16_t dy = (int16_t)(*VIEW(int16_t, inst + 0x5Au) - *VIEW(int16_t, ref1 + 2u));
                int16_t dz = (int16_t)(*VIEW(int16_t, inst + 0x5Cu) - *VIEW(int16_t, ref1 + 4u));
                *EDIT(int16_t, MRT_INST_DELTA_X_ADDR) = dx;
                *EDIT(int16_t, MRT_INST_DELTA_Y_ADDR) = dy;
                *EDIT(int16_t, MRT_INST_DELTA_Z_ADDR) = dz;
                best_dist2 = (int32_t)((uint32_t)((int32_t)dx * dx) +
                                       (uint32_t)((int32_t)dy * dy) +
                                       (uint32_t)((int32_t)dz * dz));
            } else {
                int32_t players = *VIEW(int32_t, MRT_GFX_PLAYERS_ADDR);
                for (int32_t p = 0; p < players; p++) {
                    c->r[4] = (uint32_t)p;
                    CALL(0x8C06D260u);  /* CAMERA_Get */
                    uint32_t cam = c->r[0];
                    ref2 = cam;
                    int16_t dx = (int16_t)(*VIEW(int16_t, inst + 0x58u) - *VIEW(int16_t, cam + 0u));
                    int16_t dy = (int16_t)(*VIEW(int16_t, inst + 0x5Au) - *VIEW(int16_t, cam + 2u));
                    int16_t dz = (int16_t)(*VIEW(int16_t, inst + 0x5Cu) - *VIEW(int16_t, cam + 4u));
                    *EDIT(int16_t, MRT_INST_DELTA_X_ADDR) = dx;
                    *EDIT(int16_t, MRT_INST_DELTA_Y_ADDR) = dy;
                    *EDIT(int16_t, MRT_INST_DELTA_Z_ADDR) = dz;
                    int32_t d2 = (int32_t)((uint32_t)((int32_t)dx * dx) +
                                           (uint32_t)((int32_t)dy * dy) +
                                           (uint32_t)((int32_t)dz * dz));
                    if (d2 < best_dist2) best_dist2 = d2;
                    players = *VIEW(int32_t, MRT_GFX_PLAYERS_ADDR);
                    if (p + 1 < players) SPEND(46);
                }
            }

            int32_t max_dist2;
            if (*VIEW(uint32_t, inst + 0x10u) & 0x200u) {
                int32_t r = *VIEW(int16_t, *VIEW(uint32_t, inst + 0x1Cu) + 0x1Eu);
                max_dist2 = (int32_t)((uint32_t)r * (uint32_t)r);
            } else if ((*VIEW(uint32_t, inst + 0x14u) & 0x80000u) == 0u) {
                int32_t r = *VIEW(int16_t, *VIEW(uint32_t, inst + 0x1Cu) + 0x1Cu);
                max_dist2 = (int32_t)((uint32_t)r * (uint32_t)r);
            } else {
                uint32_t r = *VIEW(uint32_t, gt + 0x18150u);
                max_dist2 = (int32_t)(r * r);
            }

            if (best_dist2 > max_dist2) kill_now = 1;
        }

        if (kill_now) {
            instance_mark_for_removal(c, inst);
        }

        inst = *VIEW(uint32_t, inst + 0x08u);
        if (inst) SPEND(167);
    }

    instance_cleanup_list(c, *VIEW(uint32_t, gt + 0x68u), 0u);
}
PORT(8c0873e0) {
    instance_deactivate_far(c, c->r[4], c->r[5], c->r[6]);
}

/* 0x8C0875C0: INSTANCE_BirthIntro(intro) -> Instance* or 0 */
static uint32_t instance_birth_intro(kr_ctx *c, uint32_t intro) {
    ENTER(0x8c0875c0u);
    FRAME(116);

    uint32_t obj = *VIEW(uint32_t, intro);
    if (*VIEW(uint32_t, intro + 0x18u) & 0x18u) {
        return *VIEW(uint32_t, intro + 0x20u);
    }
    if (!obj) return 0u;

    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    uint32_t inst = instance_new_instance(c, *VIEW(uint32_t, gt + 0x68u));
    if (!inst) {
        SPEND(13);
        return 0u;
    }

    c->r[4] = inst;
    c->r[5] = obj;
    CALL(0x8C088140u);

    if (*VIEW(uint32_t, obj + 0x14u) != 0u) {
        c->r[4] = inst;
        CALL(0x8C06DE00u);
        if (c->r[0] == 0u) {
            gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
            instance_unlink_and_free(c, *VIEW(uint32_t, gt + 0x68u), inst);
            SPEND(36);
            return 0u;
        }
    }

    *EDIT(uint32_t, intro + 0x20u) = inst;
    *EDIT(uint32_t, intro + 0x18u) |= 8u;
    *EDIT(uint32_t, inst + 0x20u) = intro;
    *EDIT(uint32_t, inst + 0x28u) = *VIEW(uint32_t, intro + 0x1Cu);

    int16_t px = *VIEW(int16_t, intro + 0x10u);
    int16_t py = *VIEW(int16_t, intro + 0x12u);
    int16_t pz = *VIEW(int16_t, intro + 0x14u);
    *EDIT(int16_t, inst + 0x58u) = px;
    *EDIT(int16_t, inst + 0x5Au) = py;
    *EDIT(int16_t, inst + 0x5Cu) = pz;

    *EDIT(int16_t, inst + 0x60u) = *VIEW(int16_t, intro + 0x08u);
    *EDIT(int16_t, inst + 0x62u) = *VIEW(int16_t, intro + 0x0Au);
    *EDIT(int16_t, inst + 0x64u) = *VIEW(int16_t, intro + 0x0Cu);
    *EDIT(int16_t, inst + 0x66u) = *VIEW(int16_t, intro + 0x0Eu);

    *EDIT(int16_t, inst + 0x7Cu) = 0;
    *EDIT(int16_t, inst + 0x7Au) = 0;
    *EDIT(int16_t, inst + 0x78u) = 0;
    *EDIT(int16_t, inst + 0x84u) = -1;
    *EDIT(int16_t, inst + 0x82u) = -1;
    *EDIT(int16_t, inst + 0x80u) = -1;

    *EDIT(int16_t, inst + 0x88u) = px;
    *EDIT(int16_t, inst + 0x8Au) = py;
    *EDIT(int16_t, inst + 0x8Cu) = pz;
    *EDIT(int16_t, inst + 0x70u) = px;
    *EDIT(int16_t, inst + 0x72u) = py;
    *EDIT(int16_t, inst + 0x74u) = pz;

    uint32_t inst_obj = *VIEW(uint32_t, inst + 0x1Cu);
    uint32_t model0 = *VIEW(uint32_t, *VIEW(uint32_t, inst_obj + 0x10u));
    *EDIT(int16_t, inst + 0xD4u) = *VIEW(int16_t, model0 + 0x28u);
    *EDIT(int16_t, inst + 0xD6u) = *VIEW(int16_t, model0 + 0x2Au);
    *EDIT(int16_t, inst + 0xD8u) = *VIEW(int16_t, model0 + 0x2Cu);

    if (*VIEW(uint32_t, inst_obj) & 0x100u) {
        c->r[4] = inst;
        CALL(0x8C0880C0u);
    }

    *EDIT(int16_t, inst + 0x68u) = 0x1000;
    *EDIT(int16_t, inst + 0x6Au) = 0x1000;
    *EDIT(int16_t, inst + 0x6Cu) = 0x1000;

    uint32_t intro_flags = *VIEW(uint32_t, intro + 0x18u);
    if (intro_flags & 0x200u)  *EDIT(uint32_t, inst + 0x10u) |= 0x20000000u;
    if (intro_flags & 0x2000u) *EDIT(uint32_t, inst + 0x10u) |= 0x00000400u;

    uint32_t intro_oflags = *VIEW(uint32_t, *VIEW(uint32_t, intro));
    if (intro_oflags & 0x80u)  *EDIT(uint32_t, inst + 0x14u) |= 8u;
    if (intro_oflags & 0x800u) *EDIT(uint32_t, inst + 0x10u) |= 0x800u;

    c->r[4] = inst;
    c->r[5] = 0u;
    c->r[6] = 0u;
    CALL(0x8C0D1B80u);
    if (c->r[0] == 0u) {
        uint32_t f = *VIEW(uint32_t, inst + 0x10u);
        *EDIT(uint32_t, inst + 0x10u) = (f & 0xFDFFFFFFu) | 0x100000u;
    }

    *EDIT(int16_t, inst + 0x8Eu) = *VIEW(int16_t, intro + 0x0Eu);

    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    instance_insert_instance_group(c, *VIEW(uint32_t, gt + 0x68u), inst);

    *EDIT(uint32_t, inst + 0xF8u) = *VIEW(uint32_t, obj + 0x34u);

    if (*VIEW(uint32_t, *VIEW(uint32_t, intro)) & 0x1000u) {
        gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        uint32_t terrain = *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x60u));
        uint32_t v_minus = IN_FRAME(0);     /* s_74 */
        uint32_t v_plus  = IN_FRAME(8);     /* s_6C */
        uint32_t v_copy  = IN_FRAME(16);    /* s_64 */
        *EDIT(int16_t, v_plus + 6u) = 0;

        for (int16_t axis = 0; axis <= 2; axis++) {
            uint32_t off_addr = MRT_SNAP_AXES_ADDR + (uint32_t)(int32_t)axis * 8u;
            int16_t ox = *VIEW(int16_t, off_addr + 0u);
            int16_t oy = *VIEW(int16_t, off_addr + 2u);
            int16_t oz = *VIEW(int16_t, off_addr + 4u);
            int16_t ix = *VIEW(int16_t, inst + 0x58u);
            int16_t iy = *VIEW(int16_t, inst + 0x5Au);
            int16_t iz = *VIEW(int16_t, inst + 0x5Cu);

            *EDIT(int16_t, v_minus + 0u) = (int16_t)(ix - ox);
            *EDIT(int16_t, v_minus + 2u) = (int16_t)(iy - oy);
            *EDIT(int16_t, v_minus + 4u) = (int16_t)(iz - oz);

            int16_t px2 = (int16_t)(ix + ox);
            int16_t py2 = (int16_t)(iy + oy);
            int16_t pz2 = (int16_t)(iz + oz);
            *EDIT(int16_t, v_plus + 0u) = px2;
            *EDIT(int16_t, v_plus + 2u) = py2;
            *EDIT(int16_t, v_plus + 4u) = pz2;

            *EDIT(int16_t, v_copy + 0u) = px2;
            *EDIT(int16_t, v_copy + 2u) = py2;
            *EDIT(int16_t, v_copy + 4u) = pz2;
            *EDIT(int16_t, v_copy + 6u) = *VIEW(int16_t, v_plus + 6u);

            c->r[4] = terrain;
            c->r[5] = v_plus;
            c->r[6] = v_minus;
            c->r[7] = inst;
            CALL(0x8C0C1300u);
            if (*VIEW(uint32_t, inst + 0x100u) != 0u) break;

            c->r[4] = terrain;
            c->r[5] = v_minus;
            c->r[6] = v_copy;
            c->r[7] = inst;
            CALL(0x8C0C1300u);
            if (*VIEW(uint32_t, inst + 0x100u) != 0u) break;

            if ((int16_t)(axis + 1) <= 2) SPEND(114);
        }
    }

    c->r[4] = inst;
    CALL(0x8C090C00u);

    c->r[4] = 2u;
    c->r[5] = inst;
    CALL(0x8C09CB80u);
    return inst;
}
PORT(8c0875c0) {
    c->r[0] = instance_birth_intro(c, c->r[4]);
}

/* 0x8C087960: INSTANCE_ProcessAll(list) */
static void instance_process_all(kr_ctx *c, uint32_t list) {
    ENTER(0x8c087960u);
    FRAME(36);

    uint32_t inst = *VIEW(uint32_t, list + 0x04u);
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    if ((*VIEW(uint32_t, gt + 0x18034u) & 0x08000010u) != 0u || !inst) {
        return;
    }

    for (;;) {
        uint32_t intro = *VIEW(uint32_t, inst + 0x20u);
        int should_run = intro ? ((*VIEW(uint32_t, intro + 0x18u) & 0x100u) == 0u) : 1;

        if (intro && (*VIEW(uint32_t, inst + 0x10u) & 0x402u) == 0u) {
            c->r[4] = inst;
            CALL(0x8C0889A0u);
            uint32_t mask = c->r[0] << 15;
            if ((*VIEW(uint32_t, *VIEW(uint32_t, inst + 0x20u) + 0x18u) & mask) != 0u) {
                should_run = 0;
            }
        }

        if (should_run) {
            uint32_t proc = *VIEW(uint32_t, inst + 0xF8u);
            if (proc) {
                if ((*VIEW(uint32_t, inst + 0x14u) & 0x200000u) == 0u) {
                    CALL(0x8C085B60u);
                }
                c->r[4] = inst;
                c->r[5] = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
                c->r[6] = 2u;
                c->r[7] = 0u;
                CALL(proc);
            }
        }

        uint32_t obj = *VIEW(uint32_t, inst + 0x1Cu);
        if (*VIEW(uint32_t, obj) & 0x400000u) {
            ON_STACK(4) {
                *EDIT(uint32_t, c->r[15]) = inst + 0x14u;
                c->r[4] = *VIEW(uint32_t, obj + 0x2Cu);
                c->r[5] = inst + 0x40u;
                c->r[6] = inst + 0x58u;
                c->r[7] = *VIEW(uint32_t, inst + 0x10u) & 0x800u;
                CALL(0x8C0D6EE0u);
            }
        }

        if ((*VIEW(uint32_t, inst + 0x10u) & 0x80u) == 0u) {
            *EDIT(int16_t, inst + 0x9Eu) += 1;
        }

        inst = *VIEW(uint32_t, inst + 0x08u);
        if (!inst) break;
        SPEND(80);
    }
}
PORT(8c087960) {
    instance_process_all(c, c->r[4]);
}

/* 0x8C087A80: INSTANCE_AdvanceModelAnimation(inst, speed) -> flags2 & 0x10 */
static uint32_t instance_advance_model_anim(kr_ctx *c, uint32_t inst, int32_t speed) {
    ENTER(0x8c087a80u);
    FRAME(68);

    int32_t dir = 1;
    uint32_t anim_list = *VIEW(uint32_t, *VIEW(uint32_t, inst + 0x1Cu) + 0x14u);
    if (!anim_list) {
        *EDIT(uint32_t, inst + 0x14u) |= 0x10u;
        return *VIEW(uint32_t, inst + 0x14u) & 0x10u;
    }

    if (abs32_bits(speed) > 1000) {
        speed = (speed > 0) ? (speed - 1000) : (speed + 1000);
        dir = -1;
    }

    uint16_t anim_idx = (uint16_t)*VIEW(int16_t, inst + 0x6Eu);
    uint32_t anim = *VIEW(uint32_t, anim_list + ((uint32_t)anim_idx << 2));
    int32_t num_frames = *VIEW(int16_t, anim + 2u);
    int32_t last_frame = (int16_t)(num_frames - 1);

    int32_t end_mark, wrap_limit, wrap_reset;
    if (dir < 0) {
        end_mark = 0;
        wrap_limit = -1;
        wrap_reset = last_frame;
    } else {
        end_mark = last_frame;
        wrap_limit = num_frames;
        wrap_reset = 0;
    }

    if (speed > 0) {
        int32_t dx = (int32_t)*VIEW(int16_t, inst + 0x58u) - (int32_t)*VIEW(int16_t, inst + 0x70u);
        int32_t dy = (int32_t)*VIEW(int16_t, inst + 0x5Au) - (int32_t)*VIEW(int16_t, inst + 0x72u);
        int32_t dz = (int32_t)*VIEW(int16_t, inst + 0x5Cu) - (int32_t)*VIEW(int16_t, inst + 0x74u);
        *EDIT(int32_t, IN_FRAME(0)) = dx;
        *EDIT(int32_t, IN_FRAME(4)) = dy;
        *EDIT(int32_t, IN_FRAME(8)) = dz;

        c->r[4] = IN_FRAME(0);
        CALL(0x8C090340u);  /* MATH3D_FastLengthVector */

        int16_t acc = (int16_t)((int32_t)c->r[0] + (int32_t)*VIEW(int16_t, inst + 0xA0u));
        *EDIT(int16_t, inst + 0xA0u) = acc;

        if ((int32_t)acc > speed) {
            for (;;) {
                if (*VIEW(uint32_t, *VIEW(uint32_t, inst + 0x1Cu)) & 0x800000u) {
                    c->r[4] = inst;
                    CALL(0x8C0D7F80u);
                }
                int16_t frame = (int16_t)((int32_t)*VIEW(int16_t, inst + 0x5Eu) + dir);
                *EDIT(int16_t, inst + 0x5Eu) = frame;
                if ((int32_t)frame == end_mark) {
                    *EDIT(uint32_t, inst + 0x14u) |= 0x10u;
                } else if ((int32_t)frame == wrap_limit) {
                    *EDIT(int16_t, inst + 0x5Eu) = (int16_t)wrap_reset;
                }
                int16_t rem = (int16_t)((int32_t)*VIEW(int16_t, inst + 0xA0u) - speed);
                *EDIT(int16_t, inst + 0xA0u) = rem;
                if ((int32_t)rem > speed) {
                    SPEND(32);
                } else {
                    break;
                }
            }
        }
    } else {
        int16_t acc = (int16_t)((int32_t)*VIEW(int16_t, inst + 0xA0u) - 1);
        *EDIT(int16_t, inst + 0xA0u) = acc;
        if ((int32_t)acc > 0) {
            *EDIT(int16_t, inst + 0xA0u) = 0;
        }
        if ((int32_t)*VIEW(int16_t, inst + 0xA0u) <= speed) {
            if (*VIEW(uint32_t, *VIEW(uint32_t, inst + 0x1Cu)) & 0x800000u) {
                c->r[4] = inst;
                CALL(0x8C0D7F80u);
            }
            int16_t frame = (int16_t)((int32_t)*VIEW(int16_t, inst + 0x5Eu) + dir);
            *EDIT(int16_t, inst + 0x5Eu) = frame;
            if ((int32_t)frame == end_mark) {
                *EDIT(uint32_t, inst + 0x14u) |= 0x10u;
            } else if ((int32_t)frame == wrap_limit) {
                *EDIT(int16_t, inst + 0x5Eu) = (int16_t)wrap_reset;
            }
            *EDIT(int16_t, inst + 0xA0u) = 0;
        }
    }

    return *VIEW(uint32_t, inst + 0x14u) & 0x10u;
}
PORT(8c087a80) {
    c->r[0] = instance_advance_model_anim(c, c->r[4], (int32_t)c->r[5]);
}

/* 0x8C087E00: INSTANCE_BirthObject(parent, object) -> Instance* or 0 */
static uint32_t instance_birth_object(kr_ctx *c, uint32_t parent, uint32_t obj) {
    ENTER(0x8c087e00u);
    FRAME(24);

    if (!obj) return 0u;

    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    uint32_t inst = instance_new_instance(c, *VIEW(uint32_t, gt + 0x68u));
    if (!inst) return 0u;

    c->r[4] = inst;
    c->r[5] = obj;
    CALL(0x8C088140u);

    if (*VIEW(uint32_t, obj + 0x14u) != 0u) {
        c->r[4] = inst;
        CALL(0x8C06DE00u);
        if (c->r[0] == 0u) {
            gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
            instance_unlink_and_free(c, *VIEW(uint32_t, gt + 0x68u), inst);
            return 0u;
        }
    }

    *EDIT(uint32_t, inst + 0x10u) |= 2u;

    if (parent) {
        *EDIT(uint32_t, inst + 0x2Cu) = parent;

        int16_t px = *VIEW(int16_t, parent + 0x58u);
        int16_t py = *VIEW(int16_t, parent + 0x5Au);
        int16_t pz = *VIEW(int16_t, parent + 0x5Cu);
        *EDIT(int16_t, inst + 0x58u) = px;
        *EDIT(int16_t, inst + 0x5Au) = py;
        *EDIT(int16_t, inst + 0x5Cu) = pz;
        *EDIT(int16_t, inst + 0x88u) = px;
        *EDIT(int16_t, inst + 0x8Au) = py;
        *EDIT(int16_t, inst + 0x8Cu) = pz;
        *EDIT(int16_t, inst + 0x70u) = px;
        *EDIT(int16_t, inst + 0x72u) = py;
        *EDIT(int16_t, inst + 0x74u) = pz;

        *EDIT(int16_t, inst + 0x60u) = *VIEW(int16_t, parent + 0x60u);
        *EDIT(int16_t, inst + 0x62u) = *VIEW(int16_t, parent + 0x62u);
        *EDIT(int16_t, inst + 0x64u) = *VIEW(int16_t, parent + 0x64u);
        *EDIT(int16_t, inst + 0x66u) = *VIEW(int16_t, parent + 0x66u);

        *EDIT(int16_t, inst + 0x7Cu) = 0;
        *EDIT(int16_t, inst + 0x7Au) = 0;
        *EDIT(int16_t, inst + 0x78u) = 0;

        *EDIT(int16_t, inst + 0x68u) = *VIEW(int16_t, parent + 0x68u);
        *EDIT(int16_t, inst + 0x6Au) = *VIEW(int16_t, parent + 0x6Au);
        *EDIT(int16_t, inst + 0x6Cu) = *VIEW(int16_t, parent + 0x6Cu);

        *EDIT(int16_t, inst + 0x84u) = -1;
        *EDIT(int16_t, inst + 0x82u) = -1;
        *EDIT(int16_t, inst + 0x80u) = -1;

        *EDIT(int16_t, inst + 0x8Eu) = *VIEW(int16_t, parent + 0x8Eu);
        *EDIT(uint32_t, inst + 0x3Cu) = *VIEW(uint32_t, parent + 0x38u);
        if (*VIEW(uint32_t, parent + 0x10u) & 0x20000000u) {
            *EDIT(uint32_t, inst + 0x10u) |= 0x20000000u;
        }
    } else {
        *EDIT(int16_t, inst + 0x68u) = 0x1000;
        *EDIT(int16_t, inst + 0x6Au) = 0x1000;
        *EDIT(int16_t, inst + 0x6Cu) = 0x1000;
    }

    uint32_t inst_obj = *VIEW(uint32_t, inst + 0x1Cu);
    uint32_t model0 = *VIEW(uint32_t, *VIEW(uint32_t, inst_obj + 0x10u));
    *EDIT(int16_t, inst + 0xD4u) = *VIEW(int16_t, model0 + 0x28u);
    *EDIT(int16_t, inst + 0xD6u) = *VIEW(int16_t, model0 + 0x2Au);
    *EDIT(int16_t, inst + 0xD8u) = *VIEW(int16_t, model0 + 0x2Cu);

    if (*VIEW(uint32_t, inst_obj) & 0x100u) {
        c->r[4] = inst;
        CALL(0x8C0880C0u);
    }

    c->r[4] = inst;
    c->r[5] = 0u;
    c->r[6] = 0u;
    CALL(0x8C0D1B80u);
    if (c->r[0] == 0u) {
        *EDIT(uint32_t, inst + 0x10u) |= 0x100000u;
    }

    gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    instance_insert_instance_group(c, *VIEW(uint32_t, gt + 0x68u), inst);

    *EDIT(uint32_t, inst + 0xF8u) = *VIEW(uint32_t, obj + 0x34u);

    c->r[4] = inst;
    CALL(0x8C090C00u);

    c->r[4] = 2u;
    c->r[5] = inst;
    CALL(0x8C09CB80u);
    return inst;
}
PORT(8c087e00) {
    c->r[0] = instance_birth_object(c, c->r[4], c->r[5]);
}
