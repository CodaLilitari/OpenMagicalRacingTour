/* OpenMagicalRacingTour's port: object gameplay scripts (Band 7).
 *
 * Covers Zippa, Car, Chunky, Gate, Generic, tagged-data parser, Magic, Powerup,
 * spline followers, dynamic LOD, Flyover, Fxgen, Gengen, Jiminyb, Night, Winner,
 * and Firwrk scripts (0x8C0C7680..0x8C0D1EC0 and 0x8C0D8D80..0x8C0DAC60).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "b7_scripts.h"

/* ---- Batch 6: Zippa, Car, Chunky, Gate, Generic, Sparks (0x8C0C7680..0x8C0CB020) ------------- */

/* 0x8C0C7680: SCRIPT_Zippa boost pad script handler */
static uint32_t script_zippa(kr_ctx *c, uint32_t inst, uint32_t gt, uint32_t msg, uint32_t arg) {
    ENTER(0x8c0c7680u);
    FRAME(164);
    uint32_t data = inst + 268u;

    switch (msg) {
    case 1u: { /* Init: project onto track surface and bind route spline */
        uint32_t level = *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x60u));
        for (uint32_t off = 0u; off <= 0x34u; off += 4u) {
            *EDIT(uint32_t, data + off) = 0u;
        }
        uint32_t p_lo = IN_FRAME(0);
        uint32_t p_hi = IN_FRAME(8);
        uint32_t norm = IN_FRAME(16);
        uint32_t tmp = IN_FRAME(24);

        int16_t ix = *VIEW(int16_t, inst + 0x58u);
        int16_t iy = *VIEW(int16_t, inst + 0x5Au);
        int16_t iz = *VIEW(int16_t, inst + 0x5Cu);
        *EDIT(int16_t, p_lo + 0u) = ix;
        *EDIT(int16_t, p_lo + 2u) = iy;
        *EDIT(int16_t, p_lo + 4u) = (int16_t)(iz - 256);
        *EDIT(int16_t, p_hi + 0u) = ix;
        *EDIT(int16_t, p_hi + 2u) = iy;
        *EDIT(int16_t, p_hi + 4u) = (int16_t)(iz + 256);

        c->r[4] = level; c->r[5] = p_lo; c->r[6] = p_hi; c->r[7] = inst;
        CALL(0x8C0C1300u);
        uint32_t hit_tri = c->r[0];

        c->r[4] = (uint32_t)(int32_t)*VIEW(int16_t, hit_tri + 8u);
        c->r[5] = *VIEW(uint32_t, level + 0x40u);
        c->r[6] = norm;
        CALL(0x8C0BF000u);

        *EDIT(int16_t, inst + 0x58u) = *VIEW(int16_t, p_lo + 0u);
        *EDIT(int16_t, inst + 0x5Au) = *VIEW(int16_t, p_lo + 2u);
        *EDIT(int16_t, inst + 0x5Cu) = *VIEW(int16_t, p_lo + 4u);

        c->r[4] = (uint32_t)(int32_t)*VIEW(int16_t, norm + 2u);
        c->r[5] = (uint32_t)(int32_t)*VIEW(int16_t, norm + 4u);
        CALL(0x8C08E9A0u);
        *EDIT(int16_t, inst + 0x60u) = (int16_t)(-(int32_t)c->r[0]);

        int32_t nx = *VIEW(int16_t, norm + 0u);
        c->r[4] = (uint32_t)((0x1000000 - nx * nx) >> 12);
        CALL(0x8C08EDE0u);
        c->r[4] = (uint32_t)nx;
        c->r[5] = c->r[0];
        CALL(0x8C08E9A0u);
        *EDIT(int16_t, inst + 0x62u) = (int16_t)c->r[0];

        c->r[4] = inst + 88u; c->r[5] = data; c->r[6] = tmp; c->r[7] = data + 48u;
        CALL(0x8C0A4D40u);
        *EDIT(uint32_t, data + 4u) = c->r[0];
        *EDIT(uint32_t, data + 8u) = 32u;
        return 1u;
    }

    case 12u: { /* Route hint registration */
        uint32_t seg = IN_FRAME(88);
        uint32_t t1 = IN_FRAME(36);
        uint32_t t2 = IN_FRAME(28);
        c->r[4] = arg + 16u; c->r[5] = seg; c->r[6] = t1; c->r[7] = t2;
        CALL(0x8C0A4D40u);
        *EDIT(int16_t, arg + 0x2Eu) = (int16_t)c->r[0];
        *EDIT(int16_t, arg + 0x2Cu) = *VIEW(int16_t, seg);
        ON_STACK(4) {
            *EDIT(uint32_t, c->r[15]) = 0u;
            c->r[4] = (uint32_t)(int32_t)*VIEW(int16_t, arg + 0x2Cu);
            c->r[5] = (uint32_t)(int32_t)*VIEW(int16_t, arg + 0x2Eu);
            c->r[6] = 1u;
            c->r[7] = 0u;
            CALL(0x8C0A4FC0u);
        }
        return 1u;
    }

    case 2u: /* Per-frame update */
        c->r[4] = inst; c->r[5] = data; c->r[6] = 32u; c->r[7] = 5u;
        CALL(0x8C0A2C60u);
        return 1u;

    case 3u: { /* Car collision: align velocity and trigger speed boost */
        uint32_t other = *VIEW(uint32_t, arg + 0x10u);
        if (other == inst) other = *VIEW(uint32_t, arg + 0x14u);
        if (other == 0u) {
            SPEND(19);
            return 1u;
        }
        c->r[4] = other;
        CALL(0x8C0ADB60u);
        uint32_t car = c->r[0];
        if (car == 0u) return 1u;

        uint32_t mat = *VIEW(uint32_t, inst + 0x30u);
        int16_t c0x = *VIEW(int16_t, mat + 0u);
        int16_t c0y = *VIEW(int16_t, mat + 6u);
        int16_t c0z = *VIEW(int16_t, mat + 12u);
        int16_t c1x = *VIEW(int16_t, mat + 2u);
        int16_t c1y = *VIEW(int16_t, mat + 8u);
        int16_t c1z = *VIEW(int16_t, mat + 14u);

        uint32_t pad_fwd = IN_FRAME(56); /* s_6C */
        *EDIT(int16_t, pad_fwd + 0u) = c1x;
        *EDIT(int16_t, pad_fwd + 2u) = c1y;
        *EDIT(int16_t, pad_fwd + 4u) = c1z;

        uint32_t car_mat = *VIEW(uint32_t, *VIEW(uint32_t, car + 8u) + 0x30u);
        int32_t cf_x = *VIEW(int16_t, car_mat + 2u);
        int32_t cf_y = *VIEW(int16_t, car_mat + 8u);
        int32_t cf_z = *VIEW(int16_t, car_mat + 14u);

        int32_t fwd_dot = cf_x * c1x + cf_y * c1y + cf_z * c1z;
        int32_t push = (fwd_dot > 0) ? 16 : -16;
        *EDIT(int32_t, car + 0x14u) = *VIEW(int32_t, car + 0x14u) + c1x * push;
        *EDIT(int32_t, car + 0x18u) = *VIEW(int32_t, car + 0x18u) + c1y * push;
        *EDIT(int32_t, car + 0x1Cu) = *VIEW(int32_t, car + 0x1Cu) + c1z * push;

        uint32_t vel_buf = IN_FRAME(80); /* s_54 */
        int16_t vx = (int16_t)(*VIEW(int32_t, car + 0x14u) >> 12);
        int16_t vy = (int16_t)(*VIEW(int32_t, car + 0x18u) >> 12);
        int16_t vz = (int16_t)(*VIEW(int32_t, car + 0x1Cu) >> 12);
        int32_t lat = ((vx * c0x + vy * c0y + vz * c0z + 2048) >> 12) / 16;

        int32_t nvx = *VIEW(int32_t, car + 0x14u) - lat * c0x;
        int32_t nvy = *VIEW(int32_t, car + 0x18u) - lat * c0y;
        int32_t nvz = *VIEW(int32_t, car + 0x1Cu) - lat * c0z;
        *EDIT(int32_t, car + 0x14u) = nvx;
        *EDIT(int32_t, car + 0x18u) = nvy;
        *EDIT(int32_t, car + 0x1Cu) = nvz;

        *EDIT(int16_t, vel_buf + 0u) = (int16_t)(nvx >> 12);
        *EDIT(int16_t, vel_buf + 2u) = (int16_t)(nvy >> 12);
        *EDIT(int16_t, vel_buf + 4u) = (int16_t)(nvz >> 12);

        c->r[4] = vel_buf;
        CALL(0x8C0905C0u);
        c->r[4] = vel_buf;
        c->r[5] = pad_fwd;
        CALL(0x8C08EF80u);
        int32_t ang = (int32_t)c->r[0];
        if (ang > 2048) ang -= 4096;
        if (ang < -2048) ang += 4096;
        if (*VIEW(int16_t, car + 0x84u) != 0) ang -= 2048;
        ang = (ang * 3) / 4;
        if (ang < -128) ang = -128;
        if (ang > 128) ang = 128;

        int32_t cross = (int32_t)*VIEW(int16_t, vel_buf + 0u) * (int32_t)*VIEW(int16_t, car + 0x4Eu) -
                        (int32_t)*VIEW(int16_t, vel_buf + 2u) * (int32_t)*VIEW(int16_t, car + 0x4Cu);
        if (cross > 0) ang = -ang;
        uint32_t car_inst = *VIEW(uint32_t, car + 8u);
        *EDIT(int16_t, car_inst + 0x64u) = (int16_t)(ang + *VIEW(int16_t, car_inst + 0x64u));

        if (*VIEW(int16_t, car + 0xB6u) == 0) {
            int32_t boost = 10;
            uint32_t intro = *VIEW(uint32_t, inst + 0x20u);
            uint32_t bptr = (intro != 0u) ? *VIEW(uint32_t, intro + 0x1Cu) : 0u;
            if (bptr == 0u) bptr = *VIEW(uint32_t, inst + 0x24u);
            if (bptr != 0u) boost = *VIEW(int32_t, bptr);
            if (*VIEW(uint32_t, car + 0x70u) == 0u) boost += 20;

            c->r[4] = other;
            c->r[5] = *VIEW(uint32_t, B7_OBJ_BOOST_ADDR);
            CALL(B7_FN_INSTANCE_BIRTH_OBJECT); /* INSTANCE_BirthObject */
            uint32_t fx_inst = c->r[0];

            *EDIT(int16_t, vel_buf + 0u) = (int16_t)boost;
            *EDIT(int16_t, vel_buf + 2u) = 120;
            if (fx_inst != 0u) {
                uint32_t cb = *VIEW(uint32_t, fx_inst + 0xF8u);
                if (cb != 0u) {
                    c->r[4] = fx_inst;
                    c->r[5] = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
                    c->r[6] = 2011u;
                    c->r[7] = vel_buf;
                    CALL(cb);
                }
                *EDIT(int16_t, car + 0xB6u) = 4;
            }
            if (*VIEW(int32_t, car + 4u) >= 0) {
                ON_STACK(8) {
                    uint32_t *sp = EDIT(uint32_t, c->r[15]);
                    sp[0] = 5u;
                    sp[1] = 0u;
                    c->r[4] = (uint32_t)(int32_t)*VIEW(int16_t, car + 4u);
                    c->r[5] = 0u;
                    c->r[6] = 0xFFFFFFFFu;
                    c->r[7] = 0x1000u;
                    CALL(0x8C097740u);
                }
            }
        }
        return 1u;
    }

    default:
        return 0u;
    }
}
PORT(8c0c7680) { c->r[0] = script_zippa(c, c->r[4], c->r[5], c->r[6], c->r[7]); }

/* 0x8C0C7C00: allocate a free 432-byte Car slot and attach it to an instance */
static uint32_t car_alloc_slot(kr_ctx *c, uint32_t inst) {
    ENTER(0x8c0c7c00u);
    uint32_t slot = B7_CAR_POOL_ADDR;
    for (int32_t i = 0; i < 8; i++) {
        if (*VIEW(uint32_t, slot + 8u) == 0u) {
            *EDIT(uint32_t, slot + 8u) = inst;
            *EDIT(uint32_t, inst + 0x130u) = slot;
            return slot;
        }
        slot += 432u;
        if (i + 1 < 8) SPEND(14);
    }
    return 0u;
}
PORT(8c0c7c00) { c->r[0] = car_alloc_slot(c, c->r[4]); }

/* 0x8C0C7CE0: SCRIPT_Car message dispatcher */
static uint32_t script_car(kr_ctx *c, uint32_t inst, int32_t msg, uint32_t arg) {
    ENTER(0x8c0c7ce0u);
    FRAME(20);
    if (msg > 7) {
        if (msg == 17) {
            uint32_t car = *VIEW(uint32_t, inst + 0x130u);
            if (car == 0u) {
                SPEND(12);
                return 1u;
            }
            c->r[4] = car; c->r[5] = inst; c->r[6] = arg;
            CALL(0x8C0AAAC0u);
            return 1u;
        }
        if (msg > 17) {
            if (msg > 2008) { SPEND(26); return 0u; }
            if (msg < 2007) { SPEND(29); return 0u; }
            c->r[4] = *VIEW(uint32_t, inst + 0x130u);
            c->r[5] = inst;
            c->r[6] = (uint32_t)msg;
            CALL(0x8C0AB6E0u);
            return 1u;
        }
        if (msg > 11) { SPEND(16); return 0u; }
        if (msg < 10) { SPEND(19); return 0u; }
        b7_memset(c, B7_CAR_POOL_ADDR, 0u, 3456u);
        *EDIT(uint32_t, B7_CAR_COUNT_ADDR) = 0u;
        CALL(0x8C0A5CE0u);
        CALL(0x8C0ADB00u);
        CALL(0x8C089280u);
        return 1u;
    }

    switch (msg) {
    case 1: {
        uint32_t car = car_alloc_slot(c, inst);
        if (car != 0u) {
            uint32_t idx = *VIEW(uint32_t, B7_CAR_COUNT_ADDR);
            *EDIT(uint32_t, B7_CAR_COUNT_ADDR) = idx + 1u;
            c->r[4] = car; c->r[5] = inst; c->r[6] = idx;
            CALL(0x8C0AD8A0u);
        }
        return 1u;
    }
    case 2: {
        uint32_t car = *VIEW(uint32_t, inst + 0x130u);
        if (car == 0u) {
            SPEND(19);
            return 1u;
        }
        c->r[4] = car; c->r[5] = inst;
        CALL(0x8C0A7F60u);
        return 1u;
    }
    case 3: {
        uint32_t car = *VIEW(uint32_t, inst + 0x130u);
        if (car != 0u) {
            c->r[4] = car; c->r[5] = inst; c->r[6] = arg;
            CALL(0x8C0AB1C0u);
        }
        return 1u;
    }
    case 4:
    case 7: {
        uint32_t car = *VIEW(uint32_t, inst + 0x130u);
        if (car != 0u) {
            c->r[4] = car;
            CALL(0x8C0A8F40u);
            *EDIT(uint32_t, *VIEW(uint32_t, inst + 0x130u) + 8u) = 0u;
        }
        return 1u;
    }
    default:
        return 0u;
    }
}
PORT(8c0c7ce0) { c->r[0] = script_car(c, c->r[4], (int32_t)c->r[6], c->r[7]); }

/* Forward declarations for Chunky helpers */
static void chunky_init(kr_ctx *c, uint32_t inst);
static void chunky_launch_primary(kr_ctx *c, uint32_t inst);
static void chunky_launch_secondary(kr_ctx *c, uint32_t inst);
static void chunky_update(kr_ctx *c, uint32_t inst);
static void chunky_collide(kr_ctx *c, uint32_t inst);

/* 0x8C0C7F00: SCRIPT_Chunky debris piece dispatcher */
static uint32_t script_chunky(kr_ctx *c, uint32_t inst, int32_t msg) {
    ENTER(0x8c0c7f00u);
    FRAME(12);
    switch (msg) {
    case 1: chunky_init(c, inst);    return 1u;
    case 2: chunky_update(c, inst);  return 1u;
    case 3: chunky_collide(c, inst); return 1u;
    default: return 0u;
    }
}
PORT(8c0c7f00) { c->r[0] = script_chunky(c, c->r[4], (int32_t)c->r[6]); }

/* 0x8C0C7FC0: initialize a debris chunk from its parent object's geometry */
static void chunky_init(kr_ctx *c, uint32_t inst) {
    ENTER(0x8c0c7fc0u);
    FRAME(56);
    uint32_t self_obj = *VIEW(uint32_t, inst + 0x1Cu);
    uint32_t self_mdl = *VIEW(uint32_t, *VIEW(uint32_t, self_obj + 0x10u) +
                                        (uint32_t)((int32_t)*VIEW(int16_t, inst + 0xA2u) << 2));
    uint32_t parent = *VIEW(uint32_t, inst + 0x2Cu);
    uint32_t same_obj = (self_obj == *VIEW(uint32_t, parent + 0x1Cu)) ? 1u : 0u;
    *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) | 2048u;

    uint32_t src_obj, src_mdl, src_idx, light_grp = 0u;
    if (same_obj != 0u) {
        light_grp = *VIEW(uint32_t, parent + 0x148u);
        src_idx = *VIEW(uint32_t, parent + 0x140u);
        src_obj = *VIEW(uint32_t, parent + 0x138u);
        src_mdl = *VIEW(uint32_t, parent + 0x13Cu);
    } else {
        src_idx = 0u;
        src_obj = *VIEW(uint32_t, parent + 0x1Cu);
        src_mdl = 0u;
        if (src_obj != 0u) {
            light_grp = (uint32_t)(int32_t)*VIEW(int16_t, parent + 0x8Eu);
            src_idx = (uint32_t)(int32_t)*VIEW(int16_t, parent + 0xA2u);
            src_mdl = *VIEW(uint32_t, *VIEW(uint32_t, src_obj + 0x10u) + (src_idx << 2));
        }
    }

    if (src_mdl == 0u || *VIEW(int16_t, src_mdl + 4u) == 0) return;

    *EDIT(uint32_t, inst + 0x18u) = *VIEW(uint32_t, inst + 0x18u) | 1024u;
    *EDIT(uint32_t, inst + 0xFCu) = 0x8C0C8DA0u;

    int32_t r = b7_rand(c);
    int32_t nmodels = *VIEW(int16_t, *VIEW(uint32_t, inst + 0x1Cu) + 0x0Cu);
    int32_t q = b7_sdiv(c, r, nmodels);
    *EDIT(int16_t, inst + 0xA2u) = (int16_t)(r - q * nmodels);

    uint32_t data = inst + 0x130u;
    *EDIT(uint32_t, data + 0x10u) = src_idx;
    *EDIT(uint32_t, data + 0x08u) = src_obj;
    *EDIT(uint32_t, data + 0x0Cu) = src_mdl;
    *EDIT(uint32_t, data + 0x00u) = 128u;
    *EDIT(uint32_t, data + 0x04u) = (same_obj == 0u) ? 1u : 0u;

    int32_t r2 = b7_rand(c);
    int32_t nfaces = *VIEW(int16_t, src_mdl + 4u);
    int32_t q2 = b7_sdiv(c, r2, nfaces);
    *EDIT(int32_t, data + 0x14u) = r2 - q2 * nfaces;
    *EDIT(uint32_t, data + 0x18u) = light_grp;

    int32_t scale;
    if (same_obj != 0u) {
        scale = (int32_t)*VIEW(int16_t, *VIEW(uint32_t, inst + 0x2Cu) + 0x68u) / 2;
    } else {
        uint32_t p = *VIEW(uint32_t, inst + 0x2Cu);
        int32_t prod = (int32_t)*VIEW(int16_t, p + 0x68u) * (int32_t)*VIEW(int16_t, src_mdl + 0x26u);
        int32_t t = prod / 4096;
        if (t < 0) t += 3;
        scale = b7_sdiv(c, (t & ~3) << 10, (int32_t)*VIEW(int16_t, self_mdl + 0x26u));
        uint32_t oflags = *VIEW(uint32_t, *VIEW(uint32_t, p + 0x1Cu) + 4u);
        if ((oflags & 128u) != 0u) {
            scale = ((oflags & 64u) != 0u) ? (scale / 2) : ((scale * 3) / 4);
        } else if ((oflags & 64u) != 0u) {
            scale = scale / 4;
        }
        if (scale < 256) scale = 256;
    }
    if (scale > 0x4E20) scale = 0x4E20;

    *EDIT(int16_t, inst + 0x68u) = (int16_t)scale;
    *EDIT(int16_t, inst + 0x6Au) = (int16_t)scale;
    *EDIT(int16_t, inst + 0x6Cu) = (int16_t)scale;
    *EDIT(int32_t, inst + 0x118u) = 128;

    int32_t r3 = b7_rand(c);
    *EDIT(int32_t, inst + 0x11Cu) = r3 % 256;
    *EDIT(int32_t, inst + 0x120u) = -10;

    if (same_obj != 0u) chunky_launch_secondary(c, inst);
    else chunky_launch_primary(c, inst);
}
PORT(8c0c7fc0) { chunky_init(c, c->r[4]); }

/* 0x8C0C8200: set initial scatter position/velocity for a primary chunk */
static void chunky_launch_primary(kr_ctx *c, uint32_t inst) {
    ENTER(0x8c0c8200u);
    FRAME(44);
    int32_t spd = (int16_t)((b7_rand(c) % 32) + 12);
    int32_t ang = (int16_t)(b7_rand(c) % 4096);
    int16_t cs = (int16_t)b7_rcos(c, ang);
    int16_t sn = (int16_t)b7_rsin(c, ang);
    int32_t yaw = b7_rand(c) % 4096;

    uint32_t src_mdl = *VIEW(uint32_t, inst + 0x13Cu);
    int16_t rad = *VIEW(int16_t, src_mdl + 0x26u);

    *EDIT(int16_t, inst + 0x60u) = (int16_t)ang;
    *EDIT(int16_t, inst + 0x64u) = (int16_t)yaw;
    *EDIT(int16_t, inst + 0x58u) = (int16_t)(((cs * rad) >> 14) + *VIEW(int16_t, inst + 0x58u));
    *EDIT(int16_t, inst + 0x5Au) = (int16_t)(((sn * rad) >> 14) + *VIEW(int16_t, inst + 0x5Au));
    *EDIT(int16_t, inst + 0x5Cu) = (int16_t)((((int16_t)yaw * rad) >> 15) + *VIEW(int16_t, inst + 0x5Cu));
    *EDIT(int32_t, inst + 0x10Cu) = (cs * spd) >> 12;
    *EDIT(int32_t, inst + 0x110u) = (sn * spd) >> 12;
    *EDIT(int32_t, inst + 0x114u) = (b7_rand(c) % 64) + 32;
}
PORT(8c0c8200) { chunky_launch_primary(c, c->r[4]); }

/* 0x8C0C86E0: set initial scatter position/velocity for a secondary split chunk */
static void chunky_launch_secondary(kr_ctx *c, uint32_t inst) {
    ENTER(0x8c0c86e0u);
    FRAME(44);
    UNSET_ROOM(IN_FRAME(4), 2); /* original copies uninitialized stack local s_28 to inst+0x62 */

    uint32_t mdl = *VIEW(uint32_t, *VIEW(uint32_t, *VIEW(uint32_t, inst + 0x1Cu) + 0x10u) +
                                   (uint32_t)((int32_t)*VIEW(int16_t, inst + 0xA2u) << 2));
    int32_t spd = (int16_t)((b7_rand(c) % 12) + 4);
    int32_t ang = (int16_t)(b7_rand(c) % 4096);
    int16_t cs = (int16_t)b7_rcos(c, ang);
    int16_t sn = (int16_t)b7_rsin(c, ang);
    int16_t rad = *VIEW(int16_t, mdl + 0x26u);

    *EDIT(int16_t, inst + 0x60u) = (int16_t)ang;
    *EDIT(int16_t, inst + 0x62u) = *VIEW(int16_t, IN_FRAME(4));
    *EDIT(int16_t, inst + 0x58u) = (int16_t)(((cs * rad) >> 14) + *VIEW(int16_t, inst + 0x58u));
    *EDIT(int16_t, inst + 0x5Au) = (int16_t)(((sn * rad) >> 14) + *VIEW(int16_t, inst + 0x5Au));
    *EDIT(int16_t, inst + 0x5Cu) = (int16_t)((*VIEW(int16_t, inst + 0x5Cu) + 16) + (b7_rand(c) % 64));
    *EDIT(int32_t, inst + 0x10Cu) = (cs * spd) >> 12;
    *EDIT(int32_t, inst + 0x110u) = (sn * spd) >> 12;
    *EDIT(int32_t, inst + 0x114u) = (b7_rand(c) % 32) + 24;
}
PORT(8c0c86e0) { chunky_launch_secondary(c, c->r[4]); }

/* 0x8C0C8BC0: step chunk physics and angular spin */
static void chunky_update(kr_ctx *c, uint32_t inst) {
    ENTER(0x8c0c8bc0u);
    FRAME(16);
    int32_t life = *VIEW(int32_t, inst + 0x130u) - 1;
    *EDIT(int32_t, inst + 0x130u) = life;
    if (life <= 0) {
        c->r[4] = inst; c->r[5] = 0u; c->r[6] = 0u;
        CALL(0x8C097F40u);
        return;
    }
    *EDIT(int16_t, inst + 0x58u) = (int16_t)(*VIEW(int16_t, inst + 0x58u) + *VIEW(int16_t, inst + 0x10Cu));
    *EDIT(int16_t, inst + 0x5Au) = (int16_t)(*VIEW(int16_t, inst + 0x5Au) + *VIEW(int16_t, inst + 0x110u));
    *EDIT(int16_t, inst + 0x5Cu) = (int16_t)(*VIEW(int16_t, inst + 0x5Cu) + *VIEW(int16_t, inst + 0x114u));
    *EDIT(int32_t, inst + 0x114u) = *VIEW(int32_t, inst + 0x114u) + *VIEW(int32_t, inst + 0x120u);
    *EDIT(int16_t, inst + 0x60u) = (int16_t)((*VIEW(int16_t, inst + 0x60u) + *VIEW(int32_t, inst + 0x118u)) % 4096);
    *EDIT(int16_t, inst + 0x62u) = (int16_t)((*VIEW(int16_t, inst + 0x62u) + *VIEW(int32_t, inst + 0x11Cu)) % 4096);
}
PORT(8c0c8bc0) { chunky_update(c, c->r[4]); }

/* 0x8C0C8CA0: mark chunk dead and release instance */
static void chunky_destroy(kr_ctx *c, uint32_t inst) {
    ENTER(0x8c0c8ca0u);
    FRAME(8);
    *EDIT(uint32_t, inst + 0x18u) = *VIEW(uint32_t, inst + 0x18u) & ~1024u;
    c->r[4] = inst; c->r[5] = 0u; c->r[6] = 0u;
    CALL(0x8C097F40u);
}
PORT(8c0c8ca0) { chunky_destroy(c, c->r[4]); }

/* 0x8C0C8CE0: spawn 1 or 2 smaller child chunks */
static void chunky_spawn_children(kr_ctx *c, uint32_t inst) {
    ENTER(0x8c0c8ce0u);
    FRAME(20);
    int32_t cnt = b7_rand(c) % 2;
    while (cnt != -1) {
        c->r[4] = inst;
        c->r[5] = *VIEW(uint32_t, inst + 0x1Cu);
        CALL(B7_FN_INSTANCE_BIRTH_OBJECT);
        cnt--;
        if (cnt != -1) SPEND(8);
    }
}
PORT(8c0c8ce0) { chunky_spawn_children(c, c->r[4]); }

/* 0x8C0C8D40: chunk impact handler */
static void chunky_collide(kr_ctx *c, uint32_t inst) {
    ENTER(0x8c0c8d40u);
    FRAME(12);
    if (*VIEW(uint32_t, inst + 0x134u) != 0u && *VIEW(int16_t, inst + 0x68u) > 2048) {
        chunky_spawn_children(c, inst);
    }
    chunky_destroy(c, inst);
}
PORT(8c0c8d40) { chunky_collide(c, c->r[4]); }

/* Forward declaration */
static uint32_t chunky_draw_segment(kr_ctx *c, uint32_t inst, uint32_t seg, uint32_t prim_pool,
                                    uint32_t model, uint32_t ot);

/* 0x8C0C8DA0: custom render callback for Chunky debris instances */
static uint32_t chunky_draw(kr_ctx *c, uint32_t view_mat, uint32_t inst, uint32_t prim_pool,
                            uint32_t ot) {
    ENTER(0x8c0c8da0u);
    FRAME(244);
    uint32_t data = inst + 0x130u;
    uint32_t model = *VIEW(uint32_t, *VIEW(uint32_t, *VIEW(uint32_t, inst + 0x1Cu) + 0x10u) +
                                     (uint32_t)((int32_t)*VIEW(int16_t, inst + 0xA2u) << 2));
    uint32_t mat = *VIEW(uint32_t, inst + 0x30u);
    if (mat == 0u) return 0u;
    if (*VIEW(uint32_t, prim_pool + 4u) + (uint32_t)((int32_t)*VIEW(int16_t, model + 4u) * 52) >=
        *VIEW(uint32_t, prim_pool + 8u)) {
        return 0u;
    }

    int32_t nsegs = *VIEW(int16_t, model + 6u);
    if (nsegs <= 0) return 0u;

    uint32_t lmat_buf = IN_FRAME(32); /* 3x3 int16 matrix for ScaleMatrix */
    uint32_t inv_vec = IN_FRAME(64);  /* int32_t[3] scale vector */

    uint32_t seg_off = 0u;
    for (int32_t s = 0; s < nsegs; s++) {
        uint32_t seg = *VIEW(uint32_t, model + 0x18u) + seg_off;
        if (*VIEW(int16_t, seg + 6u) != -1) {
            uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
            uint32_t lgrp = *VIEW(uint32_t, *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x60u) + 4u) + 8u) +
                            (*VIEW(uint32_t, data + 0x18u) << 6);

            b7_gte_load_mat(c, B7_GTE_RMAT_ADDR, lgrp);
            for (uint32_t col = 0u; col < 3u; col++) {
                *EDIT(int16_t, B7_GTE_VEC_ROT_ADDR + 0u) = *VIEW(int16_t, mat + (col << 1));
                *EDIT(int16_t, B7_GTE_VEC_ROT_ADDR + 2u) = *VIEW(int16_t, mat + (col << 1) + 6u);
                *EDIT(int16_t, B7_GTE_VEC_ROT_ADDR + 4u) = *VIEW(int16_t, mat + (col << 1) + 12u);
                CALL(0x8C05FF20u);
                *EDIT(int16_t, lmat_buf + (col << 1) + 0u) = *VIEW(int16_t, B7_GTE_VEC_ROT_ADDR + 0u);
                *EDIT(int16_t, lmat_buf + (col << 1) + 6u) = *VIEW(int16_t, B7_GTE_VEC_ROT_ADDR + 2u);
                *EDIT(int16_t, lmat_buf + (col << 1) + 12u) = *VIEW(int16_t, B7_GTE_VEC_ROT_ADDR + 4u);
            }

            int32_t inv_s = b7_sdiv(c, 0x1000000, (int32_t)*VIEW(int16_t, inst + 0x68u));
            *EDIT(int32_t, inv_vec + 0u) = inv_s;
            *EDIT(int32_t, inv_vec + 4u) = inv_s;
            *EDIT(int32_t, inv_vec + 8u) = inv_s;
            c->r[4] = lmat_buf;
            c->r[5] = inv_vec;
            CALL(0x8C062900u);

            b7_gte_load_mat(c, B7_GTE_LMAT_ADDR, lmat_buf);
            b7_gte_load_mat(c, B7_GTE_CMAT_ADDR, lgrp + 0x20u);

            int16_t mv[9];
            b7_gte_load_mat(c, B7_GTE_RMAT_ADDR, view_mat);
            for (uint32_t col = 0u; col < 3u; col++) {
                *EDIT(int16_t, B7_GTE_VEC_ROT_ADDR + 0u) = *VIEW(int16_t, mat + (col << 1));
                *EDIT(int16_t, B7_GTE_VEC_ROT_ADDR + 2u) = *VIEW(int16_t, mat + (col << 1) + 6u);
                *EDIT(int16_t, B7_GTE_VEC_ROT_ADDR + 4u) = *VIEW(int16_t, mat + (col << 1) + 12u);
                CALL(0x8C05FF20u);
                mv[col + 0u] = *VIEW(int16_t, B7_GTE_VEC_ROT_ADDR + 0u);
                mv[col + 3u] = *VIEW(int16_t, B7_GTE_VEC_ROT_ADDR + 2u);
                mv[col + 6u] = *VIEW(int16_t, B7_GTE_VEC_ROT_ADDR + 4u);
            }

            *EDIT(uint32_t, B7_GTE_TRX_ADDR + 0u) = *VIEW(uint32_t, view_mat + 0x14u);
            *EDIT(uint32_t, B7_GTE_TRX_ADDR + 4u) = *VIEW(uint32_t, view_mat + 0x18u);
            *EDIT(uint32_t, B7_GTE_TRX_ADDR + 8u) = *VIEW(uint32_t, view_mat + 0x1Cu);
            *EDIT(uint32_t, B7_GTE_TRANS_IN_ADDR + 0u) = *VIEW(uint32_t, mat + 0x14u);
            *EDIT(uint32_t, B7_GTE_TRANS_IN_ADDR + 4u) = *VIEW(uint32_t, mat + 0x18u);
            *EDIT(uint32_t, B7_GTE_TRANS_IN_ADDR + 8u) = *VIEW(uint32_t, mat + 0x1Cu);
            *EDIT(uint32_t, B7_GTE_TRANS_IN_ADDR + 12u) = *VIEW(uint32_t, mat + 0x20u);
            CALL(0x8C0600C0u);

            uint32_t tx = *VIEW(uint32_t, B7_GTE_TRANS_OUT_ADDR + 0u);
            uint32_t ty = *VIEW(uint32_t, B7_GTE_TRANS_OUT_ADDR + 4u);
            uint32_t tz = *VIEW(uint32_t, B7_GTE_TRANS_OUT_ADDR + 8u);
            for (uint32_t i = 0u; i < 9u; i++) {
                *EDIT(int16_t, B7_GTE_RMAT_ADDR + (i << 1)) = mv[i];
            }
            *EDIT(uint32_t, B7_GTE_TRX_ADDR + 0u) = tx;
            *EDIT(uint32_t, B7_GTE_TRX_ADDR + 4u) = ty;
            *EDIT(uint32_t, B7_GTE_TRX_ADDR + 8u) = tz;

            uint32_t next_pkt;
            ON_STACK(4) {
                *EDIT(uint32_t, c->r[15]) = ot;
                next_pkt = chunky_draw_segment(c, inst, seg, prim_pool, model, ot);
            }
            *EDIT(uint32_t, prim_pool + 4u) = next_pkt;
        }
        mat += 32u;
        seg_off += 24u;
        if (s + 1 < nsegs) SPEND(665);
    }
    return 0u;
}
PORT(8c0c8da0) {
    uint32_t ot = *VIEW(uint32_t, c->r[15]);
    c->r[0] = chunky_draw(c, c->r[4], c->r[5], c->r[7], ot);
}

/* 0x8C0C93E0: transform and emit triangles for one Chunky debris segment */
static uint32_t chunky_draw_segment(kr_ctx *c, uint32_t inst, uint32_t seg, uint32_t prim_pool,
                                    uint32_t model, uint32_t ot) {
    ENTER(0x8c0c93e0u);
    FRAME(80);
    uint32_t data = inst + 0x130u;
    uint32_t face = *VIEW(uint32_t, model + 0x14u) + (uint32_t)((int32_t)*VIEW(int16_t, seg + 4u) * 12);
    uint32_t face_end = *VIEW(uint32_t, model + 0x14u) + (uint32_t)((int32_t)*VIEW(int16_t, seg + 6u) * 12);
    int32_t tex_face_idx = *VIEW(int32_t, data + 0x14u);
    uint32_t pkt = *VIEW(uint32_t, prim_pool + 4u);
    uint32_t verts = *VIEW(uint32_t, model + 8u);

    while (face <= face_end) {
        if (pkt > *VIEW(uint32_t, prim_pool + 8u) - 52u) break;

        uint32_t v0 = verts + ((uint32_t)*VIEW(uint16_t, face + 0u) << 3);
        uint32_t v1 = verts + ((uint32_t)*VIEW(uint16_t, face + 2u) << 3);
        uint32_t v2 = verts + ((uint32_t)*VIEW(uint16_t, face + 4u) << 3);
        *EDIT(int16_t, B7_GTE_V0_ADDR + 0u) = *VIEW(int16_t, v0 + 0u);
        *EDIT(int16_t, B7_GTE_V0_ADDR + 2u) = *VIEW(int16_t, v0 + 2u);
        *EDIT(int16_t, B7_GTE_V0_ADDR + 4u) = *VIEW(int16_t, v0 + 4u);
        *EDIT(int16_t, B7_GTE_V1_ADDR + 0u) = *VIEW(int16_t, v1 + 0u);
        *EDIT(int16_t, B7_GTE_V1_ADDR + 2u) = *VIEW(int16_t, v1 + 2u);
        *EDIT(int16_t, B7_GTE_V1_ADDR + 4u) = *VIEW(int16_t, v1 + 4u);
        *EDIT(int16_t, B7_GTE_V2_ADDR + 0u) = *VIEW(int16_t, v2 + 0u);
        *EDIT(int16_t, B7_GTE_V2_ADDR + 2u) = *VIEW(int16_t, v2 + 2u);
        *EDIT(int16_t, B7_GTE_V2_ADDR + 4u) = *VIEW(int16_t, v2 + 4u);
        CALL(0x8C060540u); /* RTPT */

        uint32_t src_mdl = *VIEW(uint32_t, data + 0x0Cu);
        uint32_t src_face = *VIEW(uint32_t, src_mdl + 0x14u) + (uint32_t)(tex_face_idx * 12);
        tex_face_idx++;
        if (tex_face_idx >= *VIEW(int16_t, src_mdl + 4u)) tex_face_idx = 0;

        if ((*VIEW(uint32_t, B7_GTE_FLAG_ADDR) & 0x60000u) == 0u) {
            CALL(0x8C0614E0u); /* NCLIP */
            uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
            uint32_t flip = *VIEW(uint32_t, gt);
            int32_t mac0 = *VIEW(int32_t, B7_GTE_MAC0_ADDR);
            int visible = (flip == 0u) ? (mac0 < 0) : (mac0 > 0);
            if (visible) {
                int32_t sz = *VIEW(int32_t, B7_GTE_SZ3_ADDR);
                int32_t sz1 = *VIEW(int32_t, B7_GTE_SZ1_ADDR);
                int32_t sz2 = *VIEW(int32_t, B7_GTE_SZ2_ADDR);
                int32_t max12 = (sz1 > sz2) ? sz1 : sz2;
                if (sz < max12) sz = max12;
                uint32_t ir0 = *VIEW(uint32_t, B7_GTE_IR0_ADDR);
                int32_t otz = sz >> *VIEW(int32_t, gt + 0x2Cu);
                if (otz >= 0 && otz < *VIEW(int32_t, gt + 0x28u)) {
                    uint32_t n_idx = (uint32_t)*VIEW(uint8_t, face + 6u) << 3;
                    uint32_t pkt_sz;
                    if ((*VIEW(int8_t, src_face + 7u) & 2) != 0) {
                        uint32_t tpage_info = *VIEW(uint32_t, src_face + 8u);
                        *EDIT(uint32_t, pkt + 0x0Cu) = *VIEW(uint32_t, B7_GTE_SXY0_ADDR);
                        *EDIT(uint32_t, pkt + 0x14u) = *VIEW(uint32_t, B7_GTE_SXY1_ADDR);
                        *EDIT(uint32_t, pkt + 0x1Cu) = *VIEW(uint32_t, B7_GTE_SXY2_ADDR);
                        *EDIT(int16_t, B7_GTE_V0_ADDR + 0u) = *VIEW(int16_t, B7_NORMAL_LUT_ADDR + n_idx + 0u);
                        *EDIT(int16_t, B7_GTE_V0_ADDR + 2u) = *VIEW(int16_t, B7_NORMAL_LUT_ADDR + n_idx + 2u);
                        *EDIT(int16_t, B7_GTE_V0_ADDR + 4u) = *VIEW(int16_t, B7_NORMAL_LUT_ADDR + n_idx + 4u);
                        *EDIT(uint32_t, B7_GTE_RGBC_ADDR) = *VIEW(uint32_t, tpage_info + 0x0Cu);
                        *EDIT(uint32_t, B7_GTE_IR0_ADDR) = ir0;
                        CALL(0x8C060B40u); /* NCDS */
                        *EDIT(uint32_t, pkt + 0x08u) = *VIEW(uint32_t, B7_GTE_RGBC_ADDR);
                        *EDIT(uint32_t, pkt + 0x10u) = *VIEW(uint32_t, tpage_info + 0u);
                        *EDIT(uint32_t, pkt + 0x18u) = *VIEW(uint32_t, tpage_info + 4u);
                        *EDIT(uint32_t, pkt + 0x20u) = *VIEW(uint32_t, tpage_info + 8u);
                        *EDIT(uint32_t, pkt + 0x00u) = 8u;
                        *EDIT(uint8_t, pkt + 0x0Bu) = 36u;
                        if (*VIEW(uint32_t, B7_REN_SKIP_SUBMIT_ADDR) != 0u) {
                            c->r[4] = pkt;
                            CALL(0x8C0C2740u);
                        }
                        pkt_sz = 36u;
                    } else {
                        *EDIT(uint32_t, pkt + 0x0Cu) = *VIEW(uint32_t, B7_GTE_SXY0_ADDR);
                        *EDIT(uint32_t, pkt + 0x10u) = *VIEW(uint32_t, B7_GTE_SXY1_ADDR);
                        *EDIT(uint32_t, pkt + 0x14u) = *VIEW(uint32_t, B7_GTE_SXY2_ADDR);
                        *EDIT(int16_t, B7_GTE_V0_ADDR + 0u) = *VIEW(int16_t, B7_NORMAL_LUT_ADDR + n_idx + 0u);
                        *EDIT(int16_t, B7_GTE_V0_ADDR + 2u) = *VIEW(int16_t, B7_NORMAL_LUT_ADDR + n_idx + 2u);
                        *EDIT(int16_t, B7_GTE_V0_ADDR + 4u) = *VIEW(int16_t, B7_NORMAL_LUT_ADDR + n_idx + 4u);
                        *EDIT(uint32_t, B7_GTE_RGBC_ADDR) = *VIEW(uint32_t, src_face + 8u);
                        *EDIT(uint32_t, B7_GTE_IR0_ADDR) = ir0;
                        CALL(0x8C060B40u);
                        *EDIT(uint32_t, pkt + 0x08u) = *VIEW(uint32_t, B7_GTE_RGBC_ADDR);
                        *EDIT(uint32_t, pkt + 0x00u) = 5u;
                        *EDIT(uint8_t, pkt + 0x0Bu) = 32u;
                        if (*VIEW(uint32_t, B7_REN_SKIP_SUBMIT_ADDR) != 0u) {
                            c->r[4] = pkt;
                            CALL(0x8C0C2740u);
                        }
                        pkt_sz = 24u;
                    }
                    uint32_t ot_slot = ot + ((uint32_t)otz << 3);
                    *EDIT(uint32_t, pkt + 4u) = *VIEW(uint32_t, ot_slot + 4u);
                    *EDIT(uint32_t, pkt + 0u) = pkt_sz;
                    *EDIT(uint32_t, ot_slot + 4u) = pkt;
                    *EDIT(uint32_t, prim_pool + 0u) = *VIEW(uint32_t, prim_pool + 0u) + 1u;
                    pkt += pkt_sz;
                }
            }
        }
        face += 12u;
        if (face <= face_end) SPEND(419);
    }
    return pkt;
}
PORT(8c0c93e0) {
    uint32_t ot = *VIEW(uint32_t, c->r[15]);
    c->r[0] = chunky_draw_segment(c, c->r[4], c->r[5], c->r[6], c->r[7], ot);
}

/* 0x8C0C9B20: check whether a Gate instance's intro has already been collected */
static uint32_t gate_is_collected(kr_ctx *c, uint32_t inst) {
    ENTER(0x8c0c9b20u);
    FRAME(12);
    c->r[4] = 0u;
    CALL(0x8C0ADCC0u);
    uint32_t p0 = c->r[0];
    int32_t count = *VIEW(int32_t, p0 + 0x170u);
    if (count <= 0) return 0u;

    uint32_t target = *VIEW(uint32_t, inst + 0x20u);
    uint32_t found = 0u;
    uint32_t ptr = p0 + 0x174u;
    for (int32_t rem = count; rem > 0; rem--) {
        if (*VIEW(uint32_t, ptr) == target) found = 1u;
        ptr += 4u;
        if (rem - 1 > 0) SPEND(6);
    }
    return found;
}
PORT(8c0c9b20) { c->r[0] = gate_is_collected(c, c->r[4]); }

/* 0x8C0C9940: SCRIPT_Gate collectible gate handler */
static uint32_t script_gate(kr_ctx *c, uint32_t inst, uint32_t gt, int32_t msg) {
    ENTER(0x8c0c9940u);
    FRAME(40);
    switch (msg) {
    case 1:
        if (gate_is_collected(c, inst) != 0u) {
            *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) | 2048u;
        }
        return 1u;

    case 2:
        if (gate_is_collected(c, inst) == 0u) {
            *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) & ~2048u;
        }
        if (*VIEW(uint32_t, inst + 0x130u) != 0u) {
            uint32_t t = *VIEW(uint32_t, inst + 0x130u) - 1u;
            *EDIT(uint32_t, inst + 0x130u) = t;
            if (t == 0u) {
                *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) | 2048u;
            }
        }
        c->r[4] = inst; c->r[5] = 0xFFFFFFFFu;
        CALL(0x8C087A80u);
        return 1u;

    case 3: {
        uint32_t col = *VIEW(uint32_t, inst + 0xBCu);
        c->r[4] = *VIEW(uint32_t, col + 0x14u);
        CALL(0x8C0ADB60u);
        uint32_t car = c->r[0];
        c->r[4] = 0u;
        CALL(0x8C0ADCC0u);
        uint32_t p0 = c->r[0];
        if (car == 0u || *VIEW(int32_t, car + 4u) == -1) return 1u;
        if (gate_is_collected(c, inst) != 0u) return 1u;

        int32_t idx = *VIEW(int32_t, p0 + 0x170u);
        *EDIT(uint32_t, p0 + 0x174u + ((uint32_t)idx << 2)) = *VIEW(uint32_t, inst + 0x20u);
        *EDIT(int32_t, p0 + 0x170u) = idx + 1;
        *EDIT(uint32_t, inst + 0x130u) = 15u;
        *EDIT(int16_t, inst + 0x6Eu) = 1;
        *EDIT(int16_t, inst + 0x5Eu) = 0;

        uint32_t group = *VIEW(uint32_t, *VIEW(uint32_t, inst + 0x24u));
        int32_t gcnt = *VIEW(int32_t, p0 + 0x198u + (group << 2)) + 1;
        *EDIT(int32_t, p0 + 0x198u + (group << 2)) = gcnt;
        if (gcnt == 3) {
            *EDIT(uint32_t, car + 0x1A4u + (group << 2)) =
                *VIEW(uint32_t, *VIEW(uint32_t, inst + 0x24u) + 4u);
            if (group == 0u) {
                uint32_t sig = *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x60u) + 0xC0u);
                if (sig != 0u) {
                    c->r[4] = 0u; c->r[5] = sig + 4u;
                    CALL(0x8C09C6A0u); /* SIGNAL_HandleSignal */
                }
            }
        }
        c->r[4] = 2091u; c->r[5] = 93u; c->r[6] = 64u; c->r[7] = 0u;
        CALL(0x8C0D5F80u);
        return 1u;
    }

    default:
        return 0u;
    }
}
PORT(8c0c9940) { c->r[0] = script_gate(c, c->r[4], c->r[5], (int32_t)c->r[6]); }

/* Forward declarations for Generic & Spark helpers */
static void generic_init(kr_ctx *c, uint32_t inst);
static void generic_update(kr_ctx *c, uint32_t inst, uint32_t gt);
static void generic_hit(kr_ctx *c, uint32_t inst, uint32_t hit_info);
static void generic_collide_wrap(kr_ctx *c, uint32_t inst, uint32_t gt);
static void script_parse_tagged_data(kr_ctx *c, uint32_t inst, uint32_t tag_ptr);
static void generic_parse_extra(kr_ctx *c, uint32_t inst, uint32_t tag_ptr);
static void generic_set_spline_pos(kr_ctx *c, uint32_t inst, uint32_t key);
static void generic_collide(kr_ctx *c, uint32_t inst, uint32_t gt);
static void generic_update_spline(kr_ctx *c, uint32_t inst, uint32_t data);
static uint32_t generic_apply_damage(kr_ctx *c, uint32_t hp_ptr, uint32_t hit_info);
static void generic_translate_if_unsplined(kr_ctx *c, uint32_t inst, uint32_t delta);
static void generic_clear_intro_flag(kr_ctx *c, uint32_t intro);
static uint32_t fx_spawn_spark(kr_ctx *c, uint32_t inst, uint32_t gt, uint32_t obj);

/* 0x8C0C9B80: SCRIPT_Generic animated/splined prop dispatcher */
static uint32_t script_generic(kr_ctx *c, uint32_t inst, uint32_t gt, int32_t msg, uint32_t arg) {
    ENTER(0x8c0c9b80u);
    FRAME(20);
    switch (msg) {
    case 1:
        generic_init(c, inst);
        return 1u;
    case 2:
        generic_update(c, inst, gt);
        if ((*VIEW(uint32_t, *VIEW(uint32_t, inst + 0x1Cu) + 4u) & 2048u) != 0u) {
            fx_spawn_spark(c, inst, gt, 0u);
        }
        return 1u;
    case 3:
        generic_collide_wrap(c, inst, gt);
        return 1u;
    case 4: {
        uint32_t obj = *VIEW(uint32_t, inst + 0x1Cu);
        if ((*VIEW(uint32_t, obj) & 0x400000u) == 0u) {
            SPEND(21);
            return 1u;
        }
        c->r[4] = *VIEW(uint32_t, obj + 0x2Cu);
        c->r[5] = inst + 64u;
        CALL(0x8C0D7040u);
        return 1u;
    }
    case 5:
        generic_clear_intro_flag(c, arg);
        return 1u;
    case 8:
        generic_hit(c, inst, arg);
        return 1u;
    case 9:
        generic_parse_extra(c, inst, arg);
        return 1u;
    case 2001:
        generic_set_spline_pos(c, inst, arg);
        return 1u;
    case 2002:
        generic_translate_if_unsplined(c, inst, arg);
        return 1u;
    case 2003:
        c->r[4] = inst; c->r[5] = 0u; c->r[6] = 0u;
        CALL(0x8C097F40u);
        return 1u;
    case 2006:
        c->r[4] = 1u; c->r[5] = inst;
        CALL(0x8C09CB80u);
        return 1u;
    default:
        return 0u;
    }
}
PORT(8c0c9b80) { c->r[0] = script_generic(c, c->r[4], c->r[5], (int32_t)c->r[6], c->r[7]); }

/* 0x8C0C9E20: clamp and set animated texture frame index on an instance */
static void generic_set_tex_frame(kr_ctx *c, uint32_t inst, int16_t frame) {
    ENTER(0x8c0c9e20u);
    uint32_t mdl = *VIEW(uint32_t, *VIEW(uint32_t, *VIEW(uint32_t, inst + 0x1Cu) + 0x10u) +
                                   (uint32_t)((int32_t)*VIEW(int16_t, inst + 0xA2u) << 2));
    uint32_t tex = *VIEW(uint32_t, mdl + 0x1Cu);
    if (tex == 0u) return;

    int32_t max_f = *VIEW(int32_t, tex + 8u) - 1;
    int32_t idx;
    if ((int32_t)frame > 0) {
        idx = ((int32_t)frame < max_f) ? (int32_t)frame : ((int32_t)*VIEW(int16_t, tex + 8u) - 1);
    } else {
        idx = (max_f > 0) ? 0 : ((int32_t)*VIEW(int16_t, tex + 8u) - 1);
    }
    *EDIT(int16_t, inst + 0x9Eu) = (int16_t)((int16_t)idx * *VIEW(int32_t, tex + 0x0Cu));
}
PORT(8c0c9e20) { generic_set_tex_frame(c, c->r[4], (int16_t)c->r[5]); }

/* 0x8C0C9EA0: return current animated texture frame index */
static int32_t generic_get_tex_frame(kr_ctx *c, uint32_t inst) {
    ENTER(0x8c0c9ea0u);
    FRAME(8);
    uint32_t mdl = *VIEW(uint32_t, *VIEW(uint32_t, *VIEW(uint32_t, inst + 0x1Cu) + 0x10u) +
                                   (uint32_t)((int32_t)*VIEW(int16_t, inst + 0xA2u) << 2));
    uint32_t tex = *VIEW(uint32_t, mdl + 0x1Cu);
    int32_t cur = *VIEW(int16_t, inst + 0x9Eu);
    if (tex == 0u) return cur;
    return (int32_t)(int16_t)b7_sdiv(c, cur, *VIEW(int32_t, tex + 0x0Cu));
}
PORT(8c0c9ea0) { c->r[0] = (uint32_t)generic_get_tex_frame(c, c->r[4]); }

/* 0x8C0C9EE0: initialize Generic script instance state and parse tagged data */
static void generic_init(kr_ctx *c, uint32_t inst) {
    ENTER(0x8c0c9ee0u);
    FRAME(20);
    uint32_t mdl = *VIEW(uint32_t, *VIEW(uint32_t, *VIEW(uint32_t, inst + 0x1Cu) + 0x10u) +
                                   (uint32_t)((int32_t)*VIEW(int16_t, inst + 0xA2u) << 2));
    uint32_t tex = *VIEW(uint32_t, mdl + 0x1Cu);
    uint32_t data = inst + 268u;

    *EDIT(int8_t, inst + 0x11Cu) = 1;
    *EDIT(int8_t, inst + 0x11Du) = 1;
    *EDIT(int16_t, inst + 0x11Eu) = 1;
    *EDIT(int32_t, inst + 0x130u) = -1;
    if (tex != 0u) {
        *EDIT(int8_t, data + 0x1Au) = *VIEW(int8_t, tex + 0x0Cu);
        *EDIT(int8_t, data + 0x19u) = (int8_t)(*VIEW(int8_t, tex + 8u) - 1);
    }

    uint32_t tune_data = *VIEW(uint32_t, inst + 0x24u);
    if (tune_data != 0u) {
        script_parse_tagged_data(c, inst, tune_data);
        CALL(0x8C0D1E00u);
        if (c->r[0] != 0u) {
            ON_STACK(8) {
                uint32_t *sp = EDIT(uint32_t, c->r[15]);
                sp[0] = 0x8C11C794u; /* "%s tune file has bogus tagged data\n" */
                sp[1] = *VIEW(uint32_t, *VIEW(uint32_t, inst + 0x1Cu) + 0x28u);
                CALL(0x8C07D640u);
                sp[0] = 0x8C11C794u;
                sp[1] = *VIEW(uint32_t, *VIEW(uint32_t, inst + 0x1Cu) + 0x28u);
                CALL(B7_LIB_PRINTF);
            }
        }
    }

    uint32_t intro_data = *VIEW(uint32_t, inst + 0x28u);
    if (intro_data != 0u) {
        script_parse_tagged_data(c, inst, intro_data);
        CALL(0x8C0D1E00u);
        if (c->r[0] != 0u) {
            ON_STACK(8) {
                uint32_t *sp = EDIT(uint32_t, c->r[15]);
                sp[0] = 0x8C11C7B8u; /* "%s introdata has bogus tagged data\n" */
                sp[1] = *VIEW(uint32_t, *VIEW(uint32_t, inst + 0x1Cu) + 0x28u);
                CALL(0x8C07D640u);
                sp[0] = 0x8C11C7B8u;
                sp[1] = *VIEW(uint32_t, *VIEW(uint32_t, inst + 0x1Cu) + 0x28u);
                CALL(B7_LIB_PRINTF);
            }
        }
    }

    uint32_t intro = *VIEW(uint32_t, inst + 0x20u);
    if (intro != 0u && (*VIEW(uint32_t, intro + 0x18u) & 2048u) != 0u) {
        c->r[4] = inst;
        CALL(0x8C0D1D20u);
        c->r[4] = inst; c->r[5] = c->r[0]; c->r[6] = data;
        CALL(0x8C0D18E0u);
        *EDIT(uint32_t, inst + 0x10u) = (*VIEW(uint32_t, inst + 0x10u) ^ 0x1000000u) | 0x100000u;
    } else {
        c->r[4] = inst; c->r[5] = data;
        CALL(0x8C0D1160u);
    }

    if ((*VIEW(uint32_t, *VIEW(uint32_t, inst + 0x1Cu)) & 0x20000000u) != 0u) {
        *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) | 8u;
    }
}
PORT(8c0c9ee0) { generic_init(c, c->r[4]); }

/* 0x8C0CA060: per-frame update for Generic script (spline, keyframe signals, tex & model anim) */
static void generic_update(kr_ctx *c, uint32_t inst, uint32_t gt) {
    ENTER(0x8c0ca060u);
    FRAME(24);
    (void)gt;
    uint32_t data = inst + 268u;
    generic_update_spline(c, inst, data);

    if (*VIEW(uint32_t, inst + 0x120u) != 0u || (*VIEW(uint32_t, inst + 0x10u) & 8u) != 0u) {
        int16_t flags = *VIEW(int16_t, data + 0x12u);
        uint32_t key_ptr;
        int at_key;
        if ((flags & 32) != 0) {
            key_ptr = data + 8u;
            at_key = ((*VIEW(int16_t, data + 0x0Au) & 0xFFFE) == 0);
        } else if ((flags & 16) != 0) {
            key_ptr = data + 4u;
            at_key = ((*VIEW(int16_t, data + 6u) & 0xFFFE) == 0);
        } else {
            key_ptr = data;
            at_key = (*VIEW(int16_t, data + 2u) == 0);
        }

        if (at_key) {
            uint32_t sigs = *VIEW(uint32_t, data + 0x14u);
            if ((*VIEW(int16_t, data + 0x12u) & 4) != 0) {
                int32_t entry_k = *VIEW(int32_t, sigs);
                if (entry_k >= 0) {
                    int32_t cur_k = *VIEW(int16_t, key_ptr);
                    for (;;) {
                        if (entry_k == cur_k) {
                            c->r[4] = inst;
                            c->r[5] = *VIEW(uint32_t, sigs + 4u) + 4u;
                            CALL(0x8C09C6A0u);
                            break;
                        }
                        sigs += 8u;
                        entry_k = *VIEW(int32_t, sigs);
                        if (entry_k < 0) break;
                        SPEND(6);
                    }
                }
            } else {
                int trigger = 0;
                if (sigs == 0u) {
                    trigger = 1;
                } else {
                    int32_t entry_k = *VIEW(int32_t, sigs);
                    if (entry_k >= 0) {
                        int32_t cur_k = *VIEW(int16_t, key_ptr);
                        for (;;) {
                            if (entry_k == cur_k) {
                                SPEND(35);
                                trigger = 1;
                                break;
                            }
                            sigs += 4u;
                            entry_k = *VIEW(int32_t, sigs);
                            if (entry_k < 0) break;
                            SPEND(6);
                        }
                    }
                }
                if (trigger) {
                    c->r[4] = 0x20000000u;
                    c->r[5] = inst;
                    CALL(0x8C09CB80u);
                }
            }
        }
    }

    if ((*VIEW(uint32_t, inst + 0x10u) & 128u) != 0u && (*VIEW(int16_t, data + 0x12u) & 2) != 0) {
        int16_t cnt = (int16_t)(*VIEW(int16_t, data + 0x1Cu) + 1);
        *EDIT(int16_t, data + 0x1Cu) = cnt;
        if (cnt >= *VIEW(int8_t, data + 0x1Au)) {
            *EDIT(int16_t, data + 0x1Cu) = 0;
            int32_t next_frame;
            if (*VIEW(uint32_t, data + 0x20u) != 0u) {
                int16_t tidx = (int16_t)(*VIEW(int16_t, data + 0x1Eu) + 1);
                *EDIT(int16_t, data + 0x1Eu) = tidx;
                uint32_t tbl = *VIEW(uint32_t, data + 0x20u);
                next_frame = *VIEW(int32_t, tbl + (uint32_t)((int32_t)tidx << 2));
                if (next_frame < 0) {
                    *EDIT(int16_t, data + 0x1Eu) = 0;
                    next_frame = *VIEW(int32_t, tbl);
                    if ((*VIEW(int16_t, data + 0x12u) & 1024) != 0) {
                        c->r[4] = inst;
                        CALL(0x8C088340u);
                    }
                }
            } else {
                next_frame = generic_get_tex_frame(c, inst) + 1;
                if (next_frame > *VIEW(int8_t, data + 0x19u)) {
                    if ((*VIEW(int16_t, data + 0x12u) & 1024) != 0) {
                        c->r[4] = inst;
                        CALL(0x8C088340u);
                    } else {
                        next_frame = *VIEW(int8_t, data + 0x18u);
                    }
                }
            }
            generic_set_tex_frame(c, inst, (int16_t)next_frame);
        }
    }

    if ((*VIEW(int16_t, data + 0x12u) & 1) != 0 &&
        *VIEW(uint32_t, *VIEW(uint32_t, inst + 0x1Cu) + 0x14u) != 0u) {
        c->r[4] = inst; c->r[5] = 0xFFFFFFFFu;
        CALL(0x8C087A80u);
        if ((*VIEW(uint32_t, inst + 0x14u) & 16u) != 0u) {
            uint32_t msig = *VIEW(uint32_t, data + 0x28u);
            if (msig != 0u) {
                c->r[4] = inst; c->r[5] = msig + 4u;
                CALL(0x8C09C6A0u);
                *EDIT(uint32_t, data + 0x28u) = 0u;
            }
            *EDIT(uint32_t, inst + 0x14u) = *VIEW(uint32_t, inst + 0x14u) & ~16u;
            uint32_t mtab = *VIEW(uint32_t, data + 0x30u);
            if (mtab != 0u) {
                int16_t midx = (int16_t)(*VIEW(int16_t, data + 0x2Cu) + 1);
                *EDIT(int16_t, data + 0x2Cu) = midx;
                int16_t anim = *VIEW(int16_t, mtab + (uint32_t)((int32_t)midx << 3));
                if (anim < 0) {
                    *EDIT(int16_t, data + 0x2Cu) = 0;
                    anim = *VIEW(int16_t, mtab);
                }
                *EDIT(int16_t, inst + 0x6Eu) = anim;
            }
        }
    }
}
PORT(8c0ca060) { generic_update(c, c->r[4], c->r[5]); }

/* 0x8C0CA2E0: apply collision hit damage and destroy Generic instance if depleted */
static void generic_hit(kr_ctx *c, uint32_t inst, uint32_t hit_info) {
    ENTER(0x8c0ca2e0u);
    FRAME(16);
    uint32_t data = inst + 268u;
    if ((*VIEW(int16_t, data + 0x12u) & 8) == 0) {
        generic_apply_damage(c, data + 0x10u, hit_info);
    }
    if (*VIEW(int8_t, data + 0x10u) <= 0) {
        c->r[4] = inst;
        c->r[5] = (uint32_t)(int32_t)*VIEW(int8_t, data + 0x11u);
        c->r[6] = 0u;
        CALL(0x8C097F40u);
    }
}
PORT(8c0ca2e0) { generic_hit(c, c->r[4], c->r[6]); }

/* 0x8C0CA340: thin wrapper invoking generic_collide */
static void generic_collide_wrap(kr_ctx *c, uint32_t inst, uint32_t gt) {
    ENTER(0x8c0ca340u);
    FRAME(8);
    generic_collide(c, inst, gt);
}
PORT(8c0ca340) { generic_collide_wrap(c, c->r[4], c->r[5]); }

/* 0x8C0CA360: SCRIPT_ParseTaggedData command stream interpreter */
static void script_parse_tagged_data(kr_ctx *c, uint32_t inst, uint32_t tag_ptr) {
    ENTER(0x8c0ca360u);
    FRAME(48);
    uint32_t data = inst + 268u;
    uint32_t cur_slot = IN_FRAME(0);
    *EDIT(uint32_t, cur_slot) = tag_ptr;

    if (tag_ptr == 0u) return;
    if (b7_tag_eq8(c, tag_ptr, 0x8C11C7DCu)) return; /* "end_____" */

    for (;;) {
        uint32_t p = *VIEW(uint32_t, cur_slot);
        uint32_t arg = p + 8u;
        int matched = 1;
        int32_t words = 2;
        int32_t set_tex = -1;

        if (b7_tag_eq8(c, p, 0x8C11C7E8u)) { /* "numcoll_" */
            *EDIT(int8_t, data + 0x11u) = *VIEW(int8_t, arg);
            words = 3;
        } else if (b7_tag_eq8(c, p, 0x8C11C7F4u)) { /* "val_scal" */
            int32_t pct = *VIEW(int16_t, arg);
            if (pct < 13) pct = 13;
            else if (pct > 799) pct = 800;
            int16_t sc = (int16_t)((pct << 12) / 100);
            *EDIT(int16_t, inst + 0x6Cu) = sc;
            *EDIT(int16_t, inst + 0x6Au) = sc;
            *EDIT(int16_t, inst + 0x68u) = sc;
            words = 3;
        } else if (b7_tag_eq8(c, p, 0x8C11C800u)) { /* "cmd_invl" */
            *EDIT(int16_t, data + 0x12u) = (int16_t)(*VIEW(int16_t, data + 0x12u) | 8);
        } else if (b7_tag_eq8(c, p, 0x8C11C80Cu)) { /* "cmd_once" */
            *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) | 128u;
            *EDIT(int16_t, data + 0x12u) = (int16_t)(*VIEW(int16_t, data + 0x12u) | 2 | 1024);
        } else if (b7_tag_eq8(c, p, 0x8C11C818u)) { /* "cmd_pinv" */
            *EDIT(int16_t, data + 0x12u) = (int16_t)(*VIEW(int16_t, data + 0x12u) | 64);
        } else if (b7_tag_eq8(c, p, 0x8C11C824u)) { /* "cmd_arot" */
            *EDIT(uint32_t, inst + 0x18u) = *VIEW(uint32_t, inst + 0x18u) | 2u;
        } else if (b7_tag_eq8(c, p, 0x8C11C830u)) { /* "cmd_clof" */
            c->r[4] = inst; c->r[5] = 0x1F000u;
            CALL(0x8C097D20u);
        } else if (b7_tag_eq8(c, p, 0x8C11C83Cu)) { /* "cmd_clon" */
            c->r[4] = inst; c->r[5] = 0x1F000u;
            CALL(0x8C097D80u);
        } else if (b7_tag_eq8(c, p, 0x8C11C848u)) { /* "cmd_die_" */
            c->r[4] = inst;
            c->r[5] = (uint32_t)(int32_t)*VIEW(int8_t, data + 0x11u);
            c->r[6] = 0u;
            CALL(0x8C097F40u);
            return;
        } else if (b7_tag_eq8(c, p, 0x8C11C854u)) { /* "cmd_move" */
            *EDIT(int16_t, inst + 0x58u) = (int16_t)(*VIEW(int16_t, inst + 0x58u) + *VIEW(int16_t, arg + 0u));
            *EDIT(int16_t, inst + 0x5Au) = (int16_t)(*VIEW(int16_t, inst + 0x5Au) + *VIEW(int16_t, arg + 2u));
            *EDIT(int16_t, inst + 0x5Cu) = (int16_t)(*VIEW(int16_t, inst + 0x5Cu) + *VIEW(int16_t, arg + 4u));
        } else if (b7_tag_eq8(c, p, 0x8C11C860u)) { /* "sigkeys_" */
            *EDIT(uint32_t, data + 0x14u) = *VIEW(uint32_t, arg);
            *EDIT(int16_t, data + 0x12u) = (int16_t)(*VIEW(int16_t, data + 0x12u) & ~4);
            words = 3;
        } else if (b7_tag_eq8(c, p, 0x8C11C86Cu)) { /* "sigkeys2" */
            *EDIT(uint32_t, data + 0x14u) = *VIEW(uint32_t, arg);
            *EDIT(int16_t, data + 0x12u) = (int16_t)(*VIEW(int16_t, data + 0x12u) | 4);
            words = 3;
        } else if (b7_tag_eq8(c, p, 0x8C11C878u)) { /* "cmd_sspl" */
            *EDIT(int16_t, data + 0x12u) = (int16_t)(*VIEW(int16_t, data + 0x12u) | 32);
        } else if (b7_tag_eq8(c, p, 0x8C11C884u)) { /* "cmd_rspl" */
            *EDIT(int16_t, data + 0x12u) = (int16_t)(*VIEW(int16_t, data + 0x12u) | 16);
        } else if (b7_tag_eq8(c, p, 0x8C11C890u)) { /* "antgofrm" */
            set_tex = *VIEW(int16_t, arg);
            words = 3;
        } else if (b7_tag_eq8(c, p, 0x8C11C89Cu)) { /* "val_tset" */
            set_tex = *VIEW(int16_t, arg);
            *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) | 128u;
            *EDIT(int16_t, data + 0x12u) = (int16_t)(*VIEW(int16_t, data + 0x12u) & ~2);
            words = 3;
            SPEND(86);
        } else if (b7_tag_eq8(c, p, 0x8C11C8A8u)) { /* "cmd_tgo_" */
            *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) | 128u;
            *EDIT(int16_t, data + 0x12u) = (int16_t)(*VIEW(int16_t, data + 0x12u) | 2);
        } else if (b7_tag_eq8(c, p, 0x8C11C8B4u)) { /* "cmd_tstp" */
            *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) | 128u;
            *EDIT(int16_t, data + 0x12u) = (int16_t)(*VIEW(int16_t, data + 0x12u) & ~2);
        } else if (b7_tag_eq8(c, p, 0x8C11C8C0u)) { /* "cmd_ttog" */
            *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) | 128u;
            *EDIT(int16_t, data + 0x12u) = (int16_t)(*VIEW(int16_t, data + 0x12u) ^ 2);
        } else if (b7_tag_eq8(c, p, 0x8C11C8CCu)) { /* "vls_tloo" */
            *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) | 128u;
            *EDIT(uint32_t, data + 0x20u) = 0u;
            *EDIT(int8_t, data + 0x18u) = *VIEW(int8_t, arg + 0u);
            *EDIT(int8_t, data + 0x19u) = *VIEW(int8_t, arg + 2u);
            set_tex = *VIEW(int8_t, data + 0x18u);
            *EDIT(int16_t, data + 0x12u) = (int16_t)(*VIEW(int16_t, data + 0x12u) | 2);
            words = 3;
        } else if (b7_tag_eq8(c, p, 0x8C11C8D8u)) { /* "ptr_ttab" */
            uint32_t ttab = *VIEW(uint32_t, arg);
            *EDIT(uint32_t, data + 0x20u) = ttab;
            words = 3;
            if (ttab == 0u) {
                SPEND(30);
            } else {
                *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) | 128u;
                *EDIT(int16_t, data + 0x1Eu) = 0;
                set_tex = *VIEW(int16_t, ttab);
                *EDIT(int16_t, data + 0x12u) = (int16_t)(*VIEW(int16_t, data + 0x12u) | 2);
            }
        } else if (b7_tag_eq8(c, p, 0x8C11C8E4u)) { /* "val_anim" */
            *EDIT(int16_t, inst + 0x6Eu) = (int16_t)*VIEW(uint8_t, arg);
            *EDIT(int16_t, inst + 0x5Eu) = 0;
            *EDIT(int16_t, data + 0x12u) = (int16_t)(*VIEW(int16_t, data + 0x12u) | 1);
            *EDIT(uint32_t, data + 0x30u) = 0u;
            words = 3;
        } else if (b7_tag_eq8(c, p, 0x8C11C8F0u)) { /* "val_mset" */
            *EDIT(int16_t, inst + 0x5Eu) = (int16_t)*VIEW(uint8_t, arg);
            *EDIT(int16_t, data + 0x12u) = (int16_t)(*VIEW(int16_t, data + 0x12u) & ~1);
            *EDIT(uint32_t, data + 0x30u) = 0u;
            words = 3;
            SPEND(26);
        } else if (b7_tag_eq8(c, p, 0x8C11C8FCu)) { /* "cmd_mstp" */
            *EDIT(int16_t, data + 0x12u) = (int16_t)(*VIEW(int16_t, data + 0x12u) & ~1);
        } else if (b7_tag_eq8(c, p, 0x8C11C908u)) { /* "cmd_mgo_" */
            *EDIT(int16_t, data + 0x12u) = (int16_t)(*VIEW(int16_t, data + 0x12u) | 1);
        } else if (b7_tag_eq8(c, p, 0x8C11C914u)) { /* "cmd_mtog" (original game bitwise &= 1) */
            *EDIT(int16_t, data + 0x12u) = (int16_t)(*VIEW(int16_t, data + 0x12u) & 1);
        } else if (b7_tag_eq8(c, p, 0x8C11C920u)) { /* "ptr_msig" */
            *EDIT(uint32_t, data + 0x28u) = *VIEW(uint32_t, arg);
            words = 3;
        } else if (b7_tag_eq8(c, p, 0x8C11C92Cu)) { /* "val_modl" */
            *EDIT(int16_t, inst + 0xA2u) = *VIEW(int16_t, arg);
            words = 3;
        } else if (b7_tag_eq8(c, p, 0x8C11C938u)) { /* "ptr_mtab" */
            uint32_t mtab = *VIEW(uint32_t, arg);
            *EDIT(uint32_t, data + 0x30u) = mtab;
            if (mtab != 0u) *EDIT(int16_t, data + 0x2Cu) = 0;
            words = 3;
        } else if (b7_tag_eq8(c, p, 0x8C11C944u)) { /* "cmd_tuch" */
            *EDIT(int16_t, data + 0x12u) = (int16_t)(*VIEW(int16_t, data + 0x12u) | 512);
        } else {
            matched = 0;
        }

        if (set_tex >= 0) {
            generic_set_tex_frame(c, inst, (int16_t)set_tex);
        }

        if (matched) {
            *EDIT(uint32_t, cur_slot) = *VIEW(uint32_t, cur_slot) + ((uint32_t)words << 2);
        } else {
            c->r[4] = cur_slot;
            CALL(0x8C0D1EC0u);
            if (c->r[0] == 0u) break;
        }

        if (b7_tag_eq8(c, *VIEW(uint32_t, cur_slot), 0x8C11C7DCu)) break;
        SPEND(789);
    }
}
PORT(8c0ca360) { script_parse_tagged_data(c, c->r[4], c->r[5]); }

/* 0x8C0CAA00: parse optional extra tagged data block */
static void generic_parse_extra(kr_ctx *c, uint32_t inst, uint32_t tag_ptr) {
    ENTER(0x8c0caa00u);
    FRAME(8);
    if (tag_ptr != 0u) script_parse_tagged_data(c, inst, tag_ptr);
}
PORT(8c0caa00) { generic_parse_extra(c, c->r[4], c->r[6]); }

/* 0x8C0CAA20: seek Generic instance along its spline to a given keyframe */
static void generic_set_spline_pos(kr_ctx *c, uint32_t inst, uint32_t key) {
    ENTER(0x8c0caa20u);
    FRAME(8);
    c->r[4] = inst;
    c->r[5] = (uint32_t)(int32_t)(int16_t)key;
    c->r[6] = inst + 268u;
    CALL(0x8C0D18E0u);
}
PORT(8c0caa20) { generic_set_spline_pos(c, c->r[4], c->r[5]); }

/* 0x8C0CAA60: extract collision primitive subtype bytes from both halves of a collision record */
static void generic_get_collide_types(kr_ctx *c, uint32_t col, uint32_t out_a, uint32_t out_b) {
    ENTER(0x8c0caa60u);
    *EDIT(int8_t, out_a) = -1;
    *EDIT(int8_t, out_b) = -1;

    int16_t t0 = *VIEW(int16_t, col + 4u);
    if (t0 == 5)      *EDIT(int8_t, out_a) = *VIEW(int8_t, *VIEW(uint32_t, col + 8u) + 3u);
    else if (t0 == 1) *EDIT(int8_t, out_a) = *VIEW(int8_t, *VIEW(uint32_t, col + 8u) + 5u);
    else if (t0 == 2) *EDIT(int8_t, out_a) = *VIEW(int8_t, *VIEW(uint32_t, col + 8u) + 11u);

    int16_t t1 = *VIEW(int16_t, col + 6u);
    if (t1 == 5)      *EDIT(int8_t, out_b) = *VIEW(int8_t, *VIEW(uint32_t, col + 0x0Cu) + 3u);
    else if (t1 == 1) *EDIT(int8_t, out_b) = *VIEW(int8_t, *VIEW(uint32_t, col + 0x0Cu) + 5u);
    else if (t1 == 2) *EDIT(int8_t, out_b) = *VIEW(int8_t, *VIEW(uint32_t, col + 0x0Cu) + 11u);
}
PORT(8c0caa60) { generic_get_collide_types(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0CAAE0: dispatch Generic collision hit message (msg 8) to target or self */
static void generic_collide(kr_ctx *c, uint32_t inst, uint32_t gt) {
    ENTER(0x8c0caae0u);
    FRAME(64);
    uint32_t col = *VIEW(uint32_t, inst + 0xBCu);
    uint32_t other = *VIEW(uint32_t, col + 0x14u);
    uint32_t hit_pkt = IN_FRAME(0);
    uint32_t type_a_addr = IN_FRAME(24);
    uint32_t type_b_addr = IN_FRAME(25);

    generic_get_collide_types(c, col, type_a_addr, type_b_addr);

    *EDIT(uint32_t, hit_pkt + 0u) = 1u;
    *EDIT(int16_t, hit_pkt + 16u) = 0;
    *EDIT(int16_t, hit_pkt + 18u) = 0;
    *EDIT(uint32_t, hit_pkt + 20u) = col;

    uint8_t ta = *VIEW(uint8_t, type_a_addr);
    uint8_t tb = *VIEW(uint8_t, type_b_addr);
    uint32_t data = inst + 268u;

    uint32_t target = 0u;
    if ((uint8_t)(ta - 6u) <= 3u &&
        ((tb == 9u || (uint8_t)(tb - 3u) <= 2u) || *VIEW(int16_t, col + 6u) == 4)) {
        target = other;
    } else if ((*VIEW(int16_t, data + 0x12u) & 512) != 0 &&
               (ta == 9u || (uint8_t)(ta - 3u) <= 2u) &&
               *VIEW(int16_t, col + 6u) != 3) {
        target = inst;
    }

    if (target != 0u) {
        uint32_t cb = *VIEW(uint32_t, target + 0xF8u);
        if (cb != 0u) {
            c->r[4] = target;
            c->r[5] = gt;
            c->r[6] = 8u;
            c->r[7] = hit_pkt;
            CALL(cb);
        }
    }
}
PORT(8c0caae0) { generic_collide(c, c->r[4], c->r[5]); }

/* 0x8C0CAC00: advance Generic instance along its active multi-spline */
static void generic_update_spline(kr_ctx *c, uint32_t inst, uint32_t data) {
    ENTER(0x8c0cac00u);
    FRAME(32);
    if ((*VIEW(uint32_t, inst + 0x10u) & 0x100000u) != 0u) return;

    uint32_t is_parent = IN_FRAME(0);
    uint32_t is_model = IN_FRAME(4);
    c->r[4] = inst; c->r[5] = is_parent; c->r[6] = is_model;
    CALL(0x8C0D1B80u);
    uint32_t mspl = c->r[0];
    if (mspl == 0u) return;

    if (data == 0u) {
        c->r[4] = inst;
        c->r[5] = *VIEW(uint32_t, is_parent);
        c->r[6] = *VIEW(uint32_t, is_model);
        CALL(0x8C0D1C00u);
        data = c->r[0];
        if (data == 0u) return;
    }

    uint32_t flags = *VIEW(uint32_t, inst + 0x10u);
    if ((flags & 0x2000000u) == 0u) return;

    int32_t dir = ((flags & 0x1000000u) != 0u) ? -1 : 1;
    uint32_t obj = *VIEW(uint32_t, inst + 0x1Cu);
    if ((*VIEW(uint32_t, obj) & 0x20000u) != 0u) {
        *EDIT(uint32_t, inst + 0x10u) = flags | 1024u;
        c->r[4] = data; c->r[5] = mspl;
        CALL(0x8C09D340u);
        if (c->r[0] != 0u) {
            uint32_t intro = *VIEW(uint32_t, inst + 0x20u);
            if (intro != 0u) {
                uint32_t ifl = *VIEW(uint32_t, intro + 0x18u);
                *EDIT(uint32_t, intro + 0x18u) = (dir > 0) ? (ifl | 2048u) : (ifl & ~2048u);
            }
        }
    }

    c->r[4] = inst; c->r[5] = data; c->r[6] = (uint32_t)dir;
    CALL(0x8C0D1560u);
    if ((int32_t)c->r[0] <= 0) return;

    obj = *VIEW(uint32_t, inst + 0x1Cu);
    if ((*VIEW(uint32_t, obj) & 0x400000u) != 0u) {
        c->r[4] = *VIEW(uint32_t, obj + 0x2Cu);
        c->r[5] = inst + 64u;
        CALL(0x8C0D7040u);
    }
    if ((*VIEW(uint32_t, *VIEW(uint32_t, inst + 0x1Cu)) & 0x20000u) != 0u) {
        *EDIT(uint32_t, inst + 0x10u) =
            (*VIEW(uint32_t, inst + 0x10u) & ~1024u & ~0x2000000u) | 0x100000u;
    }
    if ((*VIEW(uint32_t, inst + 0x14u) & 0x10000000u) != 0u) {
        *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) | 0x100010u;
        c->r[4] = inst; c->r[5] = 0u; c->r[6] = 0u;
        CALL(0x8C097F40u);
        return;
    }

    obj = *VIEW(uint32_t, inst + 0x1Cu);
    uint32_t oflags = *VIEW(uint32_t, obj);
    if ((oflags & 0x8000u) != 0u) {
        *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) & ~0x2000000u;
        if ((oflags & 0x40000u) != 0u) {
            c->r[4] = inst; c->r[5] = data;
            CALL(0x8C0D1160u);
        }
    } else if ((oflags & 0x80000u) != 0u) {
        *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) & ~0x2000000u;
    }

    uint32_t spl = *VIEW(uint32_t, mspl + 0u);
    if (spl == 0u) spl = *VIEW(uint32_t, mspl + 4u);
    if (spl != 0u && (*VIEW(int8_t, spl + 7u) & 4) == 0 &&
        (*VIEW(uint32_t, *VIEW(uint32_t, inst + 0x1Cu)) & 0x40000u) == 0u) {
        *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) ^ 0x1000000u;
    }
}
PORT(8c0cac00) { generic_update_spline(c, c->r[4], c->r[5]); }

/* 0x8C0CAE00: subtract hit damage from Generic HP byte if collision flags allow */
static uint32_t generic_apply_damage(kr_ctx *c, uint32_t hp_ptr, uint32_t hit_info) {
    ENTER(0x8c0cae00u);
    uint32_t col = *VIEW(uint32_t, hit_info + 0x14u);
    uint32_t col_flags = (*VIEW(int16_t, col + 6u) == 5)
        ? (uint32_t)(int32_t)*VIEW(int16_t, *VIEW(uint32_t, col + 8u))
        : *VIEW(uint32_t, *VIEW(uint32_t, col + 8u));
    if ((col_flags & 0x8000u) != 0u) return 0u;
    if (hp_ptr != 0u) {
        int8_t rem = (int8_t)(*VIEW(int8_t, hp_ptr) - *VIEW(int8_t, hit_info));
        *EDIT(int8_t, hp_ptr) = rem;
        if (rem <= 0) *EDIT(int8_t, hp_ptr) = 0;
    }
    return 1u;
}
PORT(8c0cae00) { c->r[0] = generic_apply_damage(c, c->r[5], c->r[6]); }

/* 0x8C0CAE60: offset Generic position if the instance is not bound to a spline */
static void generic_translate_if_unsplined(kr_ctx *c, uint32_t inst, uint32_t delta) {
    ENTER(0x8c0cae60u);
    FRAME(16);
    c->r[4] = inst; c->r[5] = 0u; c->r[6] = 0u;
    CALL(0x8C0D1B80u);
    if (c->r[0] == 0u) {
        *EDIT(int16_t, inst + 0x58u) = (int16_t)(*VIEW(int16_t, inst + 0x58u) + *VIEW(int16_t, delta + 0u));
        *EDIT(int16_t, inst + 0x5Au) = (int16_t)(*VIEW(int16_t, inst + 0x5Au) + *VIEW(int16_t, delta + 2u));
        *EDIT(int16_t, inst + 0x5Cu) = (int16_t)(*VIEW(int16_t, inst + 0x5Cu) + *VIEW(int16_t, delta + 4u));
    }
}
PORT(8c0cae60) { generic_translate_if_unsplined(c, c->r[4], c->r[6]); }

/* 0x8C0CAEC0: clear hidden/reversed intro flag on reset */
static void generic_clear_intro_flag(kr_ctx *c, uint32_t intro) {
    ENTER(0x8c0caec0u);
    if (intro == 0u) return;
    uint32_t obj = *VIEW(uint32_t, intro);
    if (obj != 0u && (*VIEW(uint32_t, obj) & 0x200000u) == 0u) {
        *EDIT(uint32_t, intro + 0x18u) = *VIEW(uint32_t, intro + 0x18u) & ~2048u;
    }
}
PORT(8c0caec0) { generic_clear_intro_flag(c, c->r[5]); }

/* 0x8C0CAF00: per-frame update callback for spark FX particles */
static void fx_spark_update(kr_ctx *c, uint32_t fx, uint32_t gt) {
    ENTER(0x8c0caf00u);
    FRAME(16);
    int16_t life = *VIEW(int16_t, fx + 0x22u);
    if (life > 0) {
        life = (int16_t)(life - 1);
        *EDIT(int16_t, fx + 0x22u) = life;
    }
    if (life == 0) {
        c->r[4] = fx; c->r[5] = gt;
        CALL(0x8C07E5E0u);
        return;
    }
    if ((*VIEW(uint32_t, fx + 0x0Cu) & 4u) != 0u) {
        c->r[4] = fx; c->r[5] = gt;
        CALL(0x8C07E900u);
    }
    uint32_t mat_hdr = *VIEW(uint32_t, fx + 0x14u);
    uint32_t mflags = *VIEW(uint32_t, mat_hdr + 8u);
    if ((mflags & 2u) == 0u) {
        *EDIT(uint32_t, mat_hdr + 8u) = mflags | 2u;
        c->r[4] = mat_hdr + 12u;
        c->r[5] = *VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x64u);
        c->r[6] = fx + 28u;
        c->r[7] = 0u;
        CALL(0x8C07ED00u);
    }
    *EDIT(int16_t, fx + 0x20u) = (int16_t)(*VIEW(int16_t, fx + 0x20u) - 3);
    for (uint32_t off = 0x24u; off <= 0x40u; off += 4u) {
        *EDIT(int16_t, fx + off) = (int16_t)(((int32_t)*VIEW(int16_t, fx + off) * 3800) >> 12);
    }
}
PORT(8c0caf00) { fx_spark_update(c, c->r[4], c->r[5]); }

/* 0x8C0CB020: allocate and emit a billboard spark FX around an instance */
static uint32_t fx_spawn_spark(kr_ctx *c, uint32_t inst, uint32_t gt, uint32_t obj) {
    ENTER(0x8c0cb020u);
    FRAME(44);
    if (obj == 0u) obj = *VIEW(uint32_t, B7_OBJ_SPARK_DEF_ADDR);
    if (obj == 0u || (*VIEW(uint32_t, gt + 0x17DC4u) & 1u) != 0u) return 0u;

    uint32_t mdl = *VIEW(uint32_t, *VIEW(uint32_t, obj + 0x10u));
    uint32_t pos = IN_FRAME(0);
    *EDIT(int16_t, pos + 0u) = (int16_t)((b7_rand(c) & 31) + *VIEW(int16_t, inst + 0x58u) - 15);
    *EDIT(int16_t, pos + 2u) = (int16_t)((b7_rand(c) & 31) + *VIEW(int16_t, inst + 0x5Au) - 15);
    *EDIT(int16_t, pos + 4u) = (int16_t)((b7_rand(c) & 31) + *VIEW(int16_t, inst + 0x5Cu) - 15);

    uint32_t fx_pool = *VIEW(uint32_t, B7_FX_POOL_PTR_ADDR);
    c->r[4] = fx_pool;
    CALL(0x8C07E6A0u);
    if (c->r[0] == 0u) return 0u;

    c->r[4] = *VIEW(uint32_t, B7_FX_POOL_PTR_ADDR);
    CALL(0x8C07E6C0u);
    uint32_t fx = c->r[0];
    if (fx == 0u) return 0u;

    c->r[4] = *VIEW(uint32_t, B7_FX_POOL_PTR_ADDR);
    CALL(0x8C07E640u);
    uint32_t mat_slot = c->r[0];

    ON_STACK(28) {
        uint32_t *sp = EDIT(uint32_t, c->r[15]);
        sp[0] = *VIEW(uint32_t, mdl + 0x14u);
        sp[1] = *VIEW(uint32_t, mdl + 0x08u);
        sp[2] = pos;
        sp[3] = 0u;
        sp[4] = 0u;
        sp[5] = *VIEW(uint32_t, B7_FX_POOL_PTR_ADDR);
        sp[6] = 28u;
        c->r[4] = fx;
        c->r[5] = 0x8C0CAF00u;
        c->r[6] = mat_slot;
        c->r[7] = inst;
        CALL(0x8C0817E0u);
    }

    uint32_t v = *VIEW(uint32_t, mdl + 8u);
    *EDIT(int16_t, fx + 0x24u) = *VIEW(int16_t, v + 0x08u);
    *EDIT(int16_t, fx + 0x26u) = *VIEW(int16_t, v + 0x0Au);
    *EDIT(int16_t, fx + 0x28u) = *VIEW(int16_t, v + 0x0Cu);
    *EDIT(int16_t, fx + 0x2Cu) = *VIEW(int16_t, v + 0x10u);
    *EDIT(int16_t, fx + 0x2Eu) = *VIEW(int16_t, v + 0x12u);
    *EDIT(int16_t, fx + 0x30u) = *VIEW(int16_t, v + 0x14u);
    *EDIT(int16_t, fx + 0x34u) = *VIEW(int16_t, v + 0x00u);
    *EDIT(int16_t, fx + 0x36u) = *VIEW(int16_t, v + 0x02u);
    *EDIT(int16_t, fx + 0x38u) = *VIEW(int16_t, v + 0x04u);
    *EDIT(int16_t, fx + 0x3Cu) = *VIEW(int16_t, v + 0x18u);
    *EDIT(int16_t, fx + 0x3Eu) = *VIEW(int16_t, v + 0x1Au);
    *EDIT(int16_t, fx + 0x40u) = *VIEW(int16_t, v + 0x1Cu);

    c->r[4] = fx;
    c->r[5] = *VIEW(uint32_t, mdl + 0x14u);
    c->r[6] = mdl;
    c->r[7] = *VIEW(uint32_t, B7_FX_POOL_PTR_ADDR);
    CALL(0x8C07E720u);

    *EDIT(uint32_t, fx + 0x18u) =
        (*VIEW(uint32_t, *VIEW(uint32_t, fx + 8u) + 0x0Cu) & 0x03FFFFFFu) | 0x2C000000u;
    *EDIT(uint32_t, *VIEW(uint32_t, fx + 0x70u) + 8u) = 1u;

    c->r[4] = *VIEW(uint32_t, fx + 0x14u) + 12u;
    c->r[5] = *VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x64u);
    c->r[6] = fx + 28u;
    c->r[7] = 0u;
    CALL(0x8C07ED00u);

    c->r[4] = *VIEW(uint32_t, B7_FX_POOL_PTR_ADDR) + 0x15010u;
    c->r[5] = fx;
    CALL(0x8C0B4F40u);
    return fx;
}
PORT(8c0cb020) { c->r[0] = fx_spawn_spark(c, c->r[4], c->r[5], c->r[6]); }
