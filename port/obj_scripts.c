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

/* ---- Batch 7: Magic weapons & effects (0x8C0CB1E0..0x8C0CE8C0) ------------------------------- */

/* Forward declarations for Magic script helpers */
static void magic_init(kr_ctx *c, uint32_t inst);
static void magic_update(kr_ctx *c, uint32_t inst);
static int32_t magic_ai_eval(kr_ctx *c, uint32_t car);
static void magic_step_motion(kr_ctx *c, uint32_t inst, uint32_t data, uint32_t extra);
static void magic_collide_world(kr_ctx *c, uint32_t inst, uint32_t col);
static void magic_collide_inst(kr_ctx *c, uint32_t inst, uint32_t col);
static void magic_shield_homing_step(kr_ctx *c, uint32_t inst, uint32_t data);
static void magic_guided_post_step(kr_ctx *c, uint32_t inst, uint32_t data);

/* 0x8C0CB1E0: SCRIPT_Magic main weapon/powerup script dispatcher */
static uint32_t script_magic(kr_ctx *c, uint32_t inst, int32_t msg, uint32_t arg) {
    ENTER(0x8c0cb1e0u);
    FRAME(40);
    if (msg == 10 || msg == 11) {
        *EDIT(uint32_t, B7_MAGIC_LAST_TIME_ADDR) = 0u;
        return 1u;
    }
    switch (msg) {
    case 1:
        magic_init(c, inst);
        return 1u;
    case 2:
        magic_update(c, inst);
        return 1u;
    case 3:
        magic_collide_inst(c, inst, arg);
        return 1u;
    case 4: {
        uint32_t obj = *VIEW(uint32_t, inst + 0x1Cu);
        if ((*VIEW(uint32_t, obj) & 0x400000u) == 0u) {
            SPEND(17);
            return 1u;
        }
        c->r[4] = *VIEW(uint32_t, obj + 0x2Cu);
        c->r[5] = inst + 64u;
        CALL(0x8C0D7040u);
        return 1u;
    }
    case 17:
        magic_collide_world(c, inst, arg);
        return 1u;
    case 2009:
        return (uint32_t)magic_ai_eval(c, arg);
    case 2010: {
        c->r[4] = inst;
        CALL(0x8C0ADB60u);
        uint32_t car = c->r[0];
        if (car == 0u) {
            SPEND(48);
            return 1u;
        }
        c->r[4] = *VIEW(uint32_t, *VIEW(uint32_t, arg + 0x10u) + 0x28u);
        CALL(0x8C0CFDC0u);
        if ((uint32_t)(c->r[0] - 2u) > 1u) return 1u;

        *EDIT(int16_t, arg + 0x26u) = 0;
        c->r[4] = car; c->r[5] = 7u;
        CALL(0x8C0A34C0u);
        if (c->r[0] != 0u) *EDIT(int16_t, arg + 0x1Au) = 3;

        int32_t i = (int32_t)*VIEW(int16_t, arg + 0x1Au) - 1;
        if (i == -1) return 1u;
        int32_t phase = i * 1600;
        for (;;) {
            c->r[4] = inst;
            c->r[5] = *VIEW(uint32_t, arg + 0x10u);
            CALL(B7_FN_INSTANCE_BIRTH_OBJECT);
            uint32_t orb = c->r[0];
            if (orb != 0u) {
                *EDIT(int16_t, orb + 0x150u) = (int16_t)i;
                *EDIT(int16_t, orb + 0x14Cu) = (int16_t)phase;
                *EDIT(int16_t, orb + 0x14Eu) = (i == 2) ? -150 : 150;
                uint32_t odata = orb + 268u;
                *EDIT(uint32_t, odata + 0x20u) = 0x8C0CD140u;
                *EDIT(int16_t, *VIEW(uint32_t, odata + 0x38u) + 0x8Au) = 1;
                *EDIT(uint32_t, orb + 0x10u) = *VIEW(uint32_t, orb + 0x10u) | 0xE800u;
            }
            i--;
            phase -= 1600;
            if (i == -1) break;
            SPEND(44);
        }
        return 1u;
    }
    case 2011:
        if (arg != 0u) {
            uint32_t data = inst + 268u;
            int32_t v0 = *VIEW(int16_t, arg + 0u);
            if (v0 >= 0) *EDIT(int32_t, data + 0x40u) = v0;
            int32_t v1 = *VIEW(int16_t, arg + 2u);
            if (v1 >= 0) *EDIT(int32_t, data + 0x44u) = v1;
        }
        return 1u;
    case 2012: {
        uint32_t bp = *VIEW(uint32_t, arg + 0x100u);
        uint32_t slot = *VIEW(uint32_t, bp + 8u);
        if (slot == 0u) {
            SPEND(32);
            return 1u;
        }
        int16_t rem = (int16_t)(*VIEW(int16_t, slot + 0x1Au) - 1);
        *EDIT(int16_t, slot + 0x1Au) = rem;
        if (rem > 0) {
            SPEND(39);
            return 1u;
        }
        *EDIT(int16_t, arg + 0x8Au) = 0;
        c->r[4] = bp; c->r[5] = *VIEW(uint32_t, bp + 8u);
        CALL(0x8C06EE60u);
        c->r[4] = *VIEW(uint32_t, arg + 0u); c->r[5] = 0xFFFFFFFFu;
        CALL(0x8C0899E0u);
        return 1u;
    }
    default:
        return 0u;
    }
}
PORT(8c0cb1e0) { c->r[0] = script_magic(c, c->r[4], (int32_t)c->r[6], c->r[7]); }

/* 0x8C0CB560: initialize a newly spawned Magic weapon/effect instance */
static void magic_init(kr_ctx *c, uint32_t inst) {
    ENTER(0x8c0cb560u);
    FRAME(108);
    int32_t launch_dir = 0;
    uint32_t parent = *VIEW(uint32_t, inst + 0x2Cu);
    uint32_t extra = *VIEW(uint32_t, inst + 0x24u);
    uint32_t data = inst + 268u;

    if (parent == 0u) CALL(B7_FN_GAMEPAD_CLEAR);
    if (extra == 0u) CALL(B7_FN_GAMEPAD_CLEAR);

    c->r[4] = parent;
    CALL(0x8C0ADB60u);
    uint32_t car = c->r[0];
    *EDIT(uint32_t, data + 0x38u) = car;

    *EDIT(uint32_t, data + 0x00u) = 0u;
    *EDIT(uint32_t, data + 0x08u) = 0u;
    *EDIT(uint32_t, data + 0x0Cu) = 0u;
    *EDIT(uint32_t, data + 0x10u) = 0u;
    *EDIT(uint32_t, data + 0x04u) = 1u;

    c->r[4] = extra;
    CALL(0x8C0CFDC0u);
    int32_t kind = (int32_t)c->r[0];
    *EDIT(int32_t, data + 0x14u) = kind;
    if (kind == -1) CALL(B7_FN_GAMEPAD_CLEAR);

    *EDIT(uint32_t, data + 0x34u) = 0u;
    *EDIT(int16_t, data + 0x3Cu) = 140;
    *EDIT(int16_t, data + 0x3Eu) = 0x1000;
    uint32_t ifl = *VIEW(uint32_t, inst + 0x10u) | 1024u;
    *EDIT(uint32_t, inst + 0x10u) = ifl;
    if ((uint32_t)(kind - 4) > 1u) {
        *EDIT(uint32_t, inst + 0x10u) = ifl & ~0x200000u;
    }

    int32_t m10 = 0, m11 = 0, m12 = 0;
    int32_t m20 = 0, m21 = 0, m22 = 0;
    uint32_t pmat = *VIEW(uint32_t, parent + 0x30u);
    if (pmat != 0u) {
        m10 = *VIEW(int16_t, pmat + 2u);
        m11 = *VIEW(int16_t, pmat + 8u);
        m12 = *VIEW(int16_t, pmat + 14u);
        m20 = *VIEW(int16_t, pmat + 4u);
        m21 = *VIEW(int16_t, pmat + 10u);
        m22 = *VIEW(int16_t, pmat + 16u);
    }

    switch (kind) {
    case 0: /* Turbo boost */
        *EDIT(int16_t, data + 0x3Cu) = 86;
        *EDIT(uint32_t, data + 0x1Cu) = 0x8C0CE320u;
        *EDIT(uint32_t, data + 0x20u) = 0x8C0CE360u;
        *EDIT(uint32_t, data + 0x28u) = 0x8C0CE400u;
        *EDIT(int32_t, data + 0x40u) = 40;
        *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) | 2048u;
        car = *VIEW(uint32_t, data + 0x38u);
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
        break;

    case 1: { /* Acorn / dropped mine */
        launch_dir = (*VIEW(int16_t, car + 0x7Cu) > -32) ? -1 : 1;
        int32_t fwd_s = (launch_dir <= 0) ? -8 : 48;
        int32_t up_s = (launch_dir > 0) ? 48 : 8;
        *EDIT(int32_t, data + 0x08u) = *VIEW(int32_t, car + 0x14u) + m10 * fwd_s + m20 * up_s;
        *EDIT(int32_t, data + 0x0Cu) = *VIEW(int32_t, car + 0x18u) + m11 * fwd_s + m21 * up_s;
        *EDIT(int32_t, data + 0x10u) = *VIEW(int32_t, car + 0x1Cu) + m12 * fwd_s + m22 * up_s;
        *EDIT(int32_t, data + 0x18u) = -20480; /* 0xFFFFB000 */
        *EDIT(uint32_t, data + 0x20u) = 0x8C0CD820u;
        *EDIT(uint32_t, data + 0x28u) = 0x8C0CE260u;
        *EDIT(uint32_t, data + 0x30u) = 0x8C0CDF20u;
        *EDIT(uint32_t, data + 0x2Cu) = 0x8C0CDD20u;
        *EDIT(uint32_t, data + 0x40u) = 0u;
        *EDIT(uint32_t, data + 0x44u) = 0u;
        *EDIT(uint32_t, data + 0x48u) = 0u;
        break;
    }

    case 2:
    case 3:
    case 4: { /* Straight / homing / remote-guided projectile */
        launch_dir = 1;
        if (kind == 2) {
            launch_dir = ((*VIEW(int16_t, car + 0x7Cu) - 32) > 0) ? -1 : 1;
        }
        *EDIT(int32_t, data + 0x08u) = *VIEW(int32_t, car + 0x14u) + (launch_dir * m10) * 200;
        *EDIT(int32_t, data + 0x0Cu) = *VIEW(int32_t, car + 0x18u) + (launch_dir * m11) * 200;
        *EDIT(int32_t, data + 0x10u) = 0;
        *EDIT(uint32_t, data + 0x2Cu) = 0x8C0CC620u;
        *EDIT(uint32_t, data + 0x34u) = 2007u;
        *EDIT(uint32_t, data + 0x20u) = 0x8C0CCAC0u;
        *EDIT(uint32_t, data + 0x30u) = 0x8C0CC6A0u;
        *EDIT(int16_t, inst + 0x68u) = 768;
        *EDIT(int16_t, inst + 0x6Au) = 768;
        *EDIT(int16_t, inst + 0x6Cu) = 768;

        if (kind == 3 || (kind == 4 && *VIEW(int32_t, car + 4u) < 0)) {
            c->r[4] = car;
            CALL(0x8C0A5080u);
            uint32_t route_pt = c->r[0];
            *EDIT(int16_t, data + 0x44u) = *VIEW(int16_t, route_pt + 0u);
            *EDIT(int16_t, data + 0x46u) = *VIEW(int16_t, route_pt + 2u);
            *EDIT(int16_t, data + 0x42u) = *VIEW(int16_t, car + 0xC0u);
            *EDIT(int16_t, data + 0x40u) = 0;
            *EDIT(uint32_t, data + 0x50u) = 0u;
            *EDIT(int32_t, data + 0x18u) = 0;
            *EDIT(int16_t, data + 0x3Eu) = 0x2000;
            *EDIT(int32_t, data + 0x14u) = 3;
            *EDIT(int32_t, data + 0x10u) = 0;

            int16_t px = (int16_t)(*VIEW(int16_t, inst + 0x58u) + (((int32_t)*VIEW(int16_t, car + 0x4Cu) << 11) >> 12));
            int16_t py = (int16_t)(*VIEW(int16_t, inst + 0x5Au) + (((int32_t)*VIEW(int16_t, car + 0x4Eu) << 11) >> 12));
            int16_t pz = (int16_t)(*VIEW(int16_t, inst + 0x5Cu) + (((int32_t)*VIEW(int16_t, car + 0x50u) << 11) >> 12));
            *EDIT(int16_t, data + 0x48u) = px;
            *EDIT(int16_t, data + 0x4Au) = py;
            *EDIT(int16_t, data + 0x4Cu) = pz;

            c->r[4] = (uint32_t)(int32_t)*VIEW(int16_t, data + 0x42u);
            CALL(0x8C0A52E0u);
            uint32_t spl = c->r[0];

            uint32_t key_out = IN_FRAME(0);
            uint32_t pt_out = IN_FRAME(40);
            ON_STACK(8) {
                uint32_t *sp = EDIT(uint32_t, c->r[15]);
                sp[0] = 0u;
                sp[1] = 0u;
                c->r[4] = spl; c->r[5] = data + 68u; c->r[6] = 4u; c->r[7] = key_out;
                CALL(0x8C0A4A00u);
            }
            c->r[4] = spl; c->r[5] = key_out; c->r[6] = pt_out;
            CALL(0x8C09EE60u);

            uint32_t cinst = *VIEW(uint32_t, car + 8u);
            int16_t ax = (int16_t)(*VIEW(int16_t, pt_out + 0u) - *VIEW(int16_t, cinst + 0x58u));
            int16_t ay = (int16_t)(*VIEW(int16_t, pt_out + 2u) - *VIEW(int16_t, cinst + 0x5Au));
            int16_t az = (int16_t)(*VIEW(int16_t, pt_out + 4u) - *VIEW(int16_t, cinst + 0x5Cu));
            int16_t bx = (int16_t)(*VIEW(int16_t, data + 0x48u) - *VIEW(int16_t, cinst + 0x58u));
            int16_t by = (int16_t)(*VIEW(int16_t, data + 0x4Au) - *VIEW(int16_t, cinst + 0x5Au));
            int16_t bz = (int16_t)(*VIEW(int16_t, data + 0x4Cu) - *VIEW(int16_t, cinst + 0x5Cu));

            int16_t step = (ax * bx + ay * by + az * bz > 0) ? 12 : -12;
            if (*VIEW(int32_t, car + 4u) < 0) step = 8;
            *EDIT(int16_t, data + 0x4Eu) = step;
        } else if (kind == 2) {
            *EDIT(int32_t, data + 0x18u) = -40960; /* 0xFFFF6000 */
        } else if (kind == 4) {
            *EDIT(int32_t, data + 0x18u) = -40960;
            *EDIT(uint32_t, data + 0x20u) = 0x8C0CCB40u;
            *EDIT(uint32_t, data + 0x30u) = 0x8C0CCEE0u;
            *EDIT(uint32_t, data + 0x24u) = 0x8C0CCF00u;
            *EDIT(uint32_t, data + 0x28u) = 0x8C0CD100u;
            if (*VIEW(int32_t, car + 0x64u) > *VIEW(int32_t, car + 0x68u) / 4) {
                c->r[4] = car; c->r[5] = 0x1000u;
                CALL(0x8C0A3D20u);
            }
            *EDIT(uint32_t, data + 0x4Cu) = 0u;
            *EDIT(int32_t, data + 0x40u) = -1;
            *EDIT(int16_t, data + 0x3Cu) = 150;
            int32_t pnum = *VIEW(int32_t, car + 4u);
            if (pnum >= 0) {
                uint32_t f2 = *VIEW(uint32_t, inst + 0x18u) | 0x2000u;
                *EDIT(uint32_t, inst + 0x18u) = f2 | (0x4000u << pnum) | 0x40000u;
            } else {
                SPEND(67);
            }
        } else {
            SPEND(29);
        }
        break;
    }

    case 5: { /* Storm cloud / global attack */
        uint32_t obj = *VIEW(uint32_t, inst + 0x1Cu);
        uint32_t anim_tbl = *VIEW(uint32_t, obj + 0x14u);
        int32_t nframes = *VIEW(int16_t, *VIEW(uint32_t, anim_tbl + ((uint32_t)*VIEW(uint16_t, inst + 0x6Eu) << 2)) + 2u);
        uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        *EDIT(uint32_t, B7_MAGIC_LAST_TIME_ADDR) = *VIEW(uint32_t, gt + 0x17DCCu);

        uint32_t bp = *VIEW(uint32_t, car + 0x100u);
        uint32_t slot = (bp != 0u) ? *VIEW(uint32_t, bp + 8u) : 0u;
        if (slot != 0u && *VIEW(uint32_t, slot + 0x10u) == obj && *VIEW(int16_t, slot + 0x2Cu) == 4) {
            c->r[4] = car; c->r[5] = 1u;
            CALL(0x8C0D0F20u);
            if (c->r[0] != 0u) {
                CALL(0x8C0ADD00u);
                uint32_t cars = c->r[0];
                for (int32_t i = 0; i < 8; i++) {
                    uint32_t c_i = *VIEW(uint32_t, cars + ((uint32_t)i << 2));
                    if (i != *VIEW(int32_t, car + 0u) && c_i != 0u &&
                        *VIEW(int16_t, c_i + 0x88u) == 0) {
                        uint32_t rstate = B7_RACER_STATE_BASE_ADDR + (uint32_t)(*VIEW(int32_t, c_i) * 332);
                        if (*VIEW(uint32_t, rstate + 0x10u) == 0u && *VIEW(uint32_t, rstate + 0x12Cu) == 0u) {
                            c->r[4] = *VIEW(uint32_t, c_i + 8u);
                            c->r[5] = *VIEW(uint32_t, inst + 0x1Cu);
                            CALL(B7_FN_INSTANCE_BIRTH_OBJECT);
                            uint32_t ci_inst = *VIEW(uint32_t, *VIEW(uint32_t, cars + ((uint32_t)i << 2)) + 8u);
                            if ((*VIEW(uint32_t, ci_inst + 0x10u) & 512u) != 0u) {
                                ON_STACK(8) {
                                    uint32_t *sp = EDIT(uint32_t, c->r[15]);
                                    sp[0] = 0x4000u;
                                    sp[1] = 32u;
                                    c->r[4] = ci_inst;
                                    c->r[5] = 4u;
                                    c->r[6] = *VIEW(uint32_t, B7_OBJ_SPARK_ALT_ADDR);
                                    c->r[7] = 4u;
                                    CALL(0x8C0D0D80u);
                                }
                            }
                        }
                    }
                    if (i + 1 < 8) SPEND(52);
                }
            }
            *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) | 2048u;
            *EDIT(uint32_t, data + 0x00u) = 3u;
            *EDIT(uint32_t, data + 0x04u) = 0u;
        } else {
            *EDIT(uint32_t, car + 0x8Cu) = 1u;
            int32_t r = b7_rand(c);
            int32_t q = b7_sdiv(c, r, nframes);
            *EDIT(int16_t, inst + 0x5Eu) = (int16_t)(r - q * nframes);
            uint32_t rstate = B7_RACER_STATE_BASE_ADDR + (uint32_t)(*VIEW(int32_t, car) * 332);
            *EDIT(uint32_t, rstate + 0x10u) = inst;
            if (*VIEW(int16_t, car + 0x82u) <= 3) {
                *EDIT(uint32_t, car + 0x6Cu) = 0u;
            }
            int32_t cam = *VIEW(int32_t, car + 0x0Cu);
            if (cam >= 0) {
                c->r[4] = (uint32_t)cam;
                CALL(0x8C0A77C0u);
                *EDIT(uint32_t, data + 0x40u) = c->r[0];
                if (c->r[0] == 0u) {
                    c->r[4] = *VIEW(uint32_t, car + 0x0Cu);
                    CALL(0x8C0A7760u);
                }
            }
            *EDIT(uint32_t, parent + 0x10u) = *VIEW(uint32_t, parent + 0x10u) | 2048u;
            *EDIT(uint32_t, data + 0x20u) = 0x8C0CE440u;
            *EDIT(uint32_t, data + 0x28u) = 0x8C0CE840u;
            *EDIT(int16_t, data + 0x3Cu) = 120;
            c->r[4] = *VIEW(uint32_t, car + 0u);
            c->r[5] = *VIEW(uint32_t, car + 8u);
            CALL(0x8C08D180u);
        }
        break;
    }

    case 6: /* Invulnerability shield */
        *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) | 2048u;
        *EDIT(uint32_t, data + 0x20u) = 0x8C0CE8C0u;
        *EDIT(uint32_t, data + 0x28u) = 0x8C0CEAA0u;
        *EDIT(int16_t, car + 0xB4u) = 24;
        *EDIT(int16_t, car + 0x88u) = 1;
        if (*VIEW(int32_t, car + 4u) != -1) {
            c->r[4] = 2133u;
            CALL(0x8C0D5D80u);
            *EDIT(uint32_t, B7_MAGIC_SHIELD_SND_ADDR) = c->r[0];
        }
        break;

    default:
        CALL(B7_FN_GAMEPAD_CLEAR);
        break;
    }

    if (launch_dir != 0) {
        car = *VIEW(uint32_t, data + 0x38u);
        int16_t x = *VIEW(int16_t, parent + 0x58u);
        int16_t y = *VIEW(int16_t, parent + 0x5Au);
        int16_t z = *VIEW(int16_t, parent + 0x5Cu);
        x = (int16_t)(x + (((launch_dir * *VIEW(int16_t, car + 0x4Cu)) << 7) >> 12));
        y = (int16_t)(y + (((launch_dir * *VIEW(int16_t, car + 0x4Eu)) << 7) >> 12));
        z = (int16_t)(z + (((launch_dir * *VIEW(int16_t, car + 0x50u)) << 7) >> 12));
        x = (int16_t)(x + (*VIEW(int32_t, car + 0x14u) >> 12));
        y = (int16_t)(y + (*VIEW(int32_t, car + 0x18u) >> 12));
        z = (int16_t)(z + (*VIEW(int32_t, car + 0x1Cu) >> 12));
        x = (int16_t)(x + (((int32_t)*VIEW(int16_t, car + 0x5Cu) << 6) >> 12));
        y = (int16_t)(y + (((int32_t)*VIEW(int16_t, car + 0x5Eu) << 6) >> 12));
        z = (int16_t)(z + (((int32_t)*VIEW(int16_t, car + 0x60u) << 6) >> 12));
        *EDIT(int16_t, inst + 0x58u) = x;
        *EDIT(int16_t, inst + 0x5Au) = y;
        *EDIT(int16_t, inst + 0x5Cu) = z;
    }
    *EDIT(uint32_t, inst + 0x14u) = *VIEW(uint32_t, inst + 0x14u) | 0x1000u;
}
PORT(8c0cb560) { magic_init(c, c->r[4]); }

/* 0x8C0CBE00: per-frame state machine for active Magic instances */
static void magic_update(kr_ctx *c, uint32_t inst) {
    ENTER(0x8c0cbe00u);
    FRAME(20);
    uint32_t data = inst + 268u;
    uint32_t extra = *VIEW(uint32_t, inst + 0x24u);
    uint32_t state = *VIEW(uint32_t, data);

    switch (state) {
    case 0u: {
        int32_t t = *VIEW(int32_t, data + 4u) - 1;
        *EDIT(int32_t, data + 4u) = t;
        if (t == -1) {
            *EDIT(uint32_t, data + 0u) = 1u;
            *EDIT(int32_t, data + 4u) = (int32_t)*VIEW(int16_t, data + 0x3Cu);
            return;
        }
        uint32_t cb = *VIEW(uint32_t, data + 0x1Cu);
        if (cb != 0u) {
            c->r[4] = inst; c->r[5] = data; c->r[6] = extra;
            CALL(cb);
        }
        return;
    }
    case 1u: {
        int32_t t = *VIEW(int32_t, data + 4u) - 1;
        *EDIT(int32_t, data + 4u) = t;
        if (t == -1) {
            *EDIT(uint32_t, inst + 0x18u) = *VIEW(uint32_t, inst + 0x18u) | 512u;
            c->r[4] = inst;
            CALL(0x8C097DE0u);
            *EDIT(uint32_t, data + 0u) = 2u;
            *EDIT(uint32_t, data + 4u) = 0u;
            return;
        }
        magic_step_motion(c, inst, data, extra);
        return;
    }
    case 2u: {
        uint32_t cb = *VIEW(uint32_t, data + 0x24u);
        if (cb != 0u) {
            c->r[4] = inst; c->r[5] = data; c->r[6] = extra;
            CALL(cb);
        }
        int32_t t = *VIEW(int32_t, data + 4u) - 1;
        *EDIT(int32_t, data + 4u) = t;
        if (t == -1) {
            *EDIT(uint32_t, data + 0u) = 3u;
            *EDIT(uint32_t, data + 4u) = 0u;
            uint32_t obj = *VIEW(uint32_t, inst + 0x1Cu);
            if ((*VIEW(uint32_t, obj) & 0x400000u) != 0u) {
                c->r[4] = *VIEW(uint32_t, obj + 0x2Cu);
                c->r[5] = inst + 64u;
                CALL(0x8C0D7040u);
            }
        }
        return;
    }
    case 3u: {
        c->r[4] = *VIEW(uint32_t, data + 0x14u);
        CALL(0x8C0D0CE0u);
        uint32_t cb = *VIEW(uint32_t, data + 0x28u);
        if (cb != 0u) {
            c->r[4] = inst; c->r[5] = data; c->r[6] = extra;
            CALL(cb);
        }
        c->r[4] = inst;
        CALL(0x8C088340u);
        return;
    }
    default:
        return;
    }
}
PORT(8c0cbe00) { magic_update(c, c->r[4]); }

/* 0x8C0CBF60: AI firing heuristic returning confidence score for held Magic item */
static int32_t magic_ai_eval(kr_ctx *c, uint32_t car) {
    ENTER(0x8c0cbf60u);
    FRAME(72);
    uint32_t slot = *VIEW(uint32_t, *VIEW(uint32_t, car + 0x100u) + 8u);
    c->r[4] = *VIEW(uint32_t, *VIEW(uint32_t, slot + 0x10u) + 0x28u);
    CALL(0x8C0CFDC0u);
    int32_t kind = (int32_t)c->r[0];

    switch (kind) {
    case 0: { /* Turbo: fire when steering straight */
        int32_t steer = *VIEW(int32_t, car + 0x78u);
        if (steer < 0) steer = -steer;
        return (steer <= 16) ? 2048 : 0;
    }
    case 1: { /* Acorn: fire if a rival is close behind on same route */
        uint32_t behind = *VIEW(uint32_t, car + 0xE4u);
        if (behind == 0u) { SPEND(11); return 0; }
        if (*VIEW(uint32_t, behind + 0xC0u) != *VIEW(uint32_t, car + 0xC0u)) { SPEND(17); return 0; }
        int32_t d_car = *VIEW(int32_t, car + 0xD0u);
        int32_t d_beh = *VIEW(int32_t, behind + 0xD0u);
        if (d_beh > d_car) { SPEND(21); return 0; }
        if (d_beh < d_car - 64) { SPEND(24); return 0; }
        return 3072;
    }
    case 2: { /* Straight projectile: aim forward or backward */
        uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        if (*VIEW(uint32_t, gt + 0x17DC4u) < *VIEW(uint32_t, slot + 0x28u) + 32u) return 0;

        int32_t dir = 1;
        uint32_t tgt = 0u;
        uint32_t ahead = *VIEW(uint32_t, car + 0xE0u);
        if (ahead != 0u &&
            *VIEW(uint32_t, ahead + 0xC0u) == *VIEW(uint32_t, car + 0xC0u) &&
            *VIEW(int32_t, ahead + 0xD0u) >= *VIEW(int32_t, car + 0xD0u) &&
            *VIEW(int32_t, ahead + 0xD0u) <= *VIEW(int32_t, car + 0xD0u) + 64) {
            tgt = ahead;
        } else {
            uint32_t behind = *VIEW(uint32_t, car + 0xE4u);
            if (behind != 0u &&
                *VIEW(uint32_t, behind + 0xC0u) == *VIEW(uint32_t, car + 0xC0u) &&
                *VIEW(int32_t, behind + 0xD0u) <= *VIEW(int32_t, car + 0xD0u) &&
                *VIEW(int32_t, behind + 0xD0u) >= *VIEW(int32_t, car + 0xD0u) - 64) {
                dir = -1;
                tgt = behind;
            }
        }
        if (tgt == 0u) { SPEND(73); return 0; }

        uint32_t lead_v = IN_FRAME(0);  /* s_48 */
        uint32_t fwd_v = IN_FRAME(8);   /* s_40 */
        uint32_t diff_v = IN_FRAME(16); /* s_38 */

        uint32_t t_inst = *VIEW(uint32_t, tgt + 8u);
        uint32_t c_inst = *VIEW(uint32_t, car + 8u);
        *EDIT(int16_t, diff_v + 0u) = (int16_t)(*VIEW(int16_t, t_inst + 0x58u) - *VIEW(int16_t, c_inst + 0x58u));
        *EDIT(int16_t, diff_v + 2u) = (int16_t)(*VIEW(int16_t, t_inst + 0x5Au) - *VIEW(int16_t, c_inst + 0x5Au));
        *EDIT(int16_t, diff_v + 4u) = (int16_t)(*VIEW(int16_t, t_inst + 0x5Cu) - *VIEW(int16_t, c_inst + 0x5Cu));
        c->r[4] = diff_v;
        CALL(0x8C0901C0u);
        int32_t lead_t = ((int32_t)c->r[0] / 200) + 1;

        int16_t lx = (int16_t)((*VIEW(int16_t, t_inst + 0x58u) + ((*VIEW(int32_t, tgt + 0x14u) * lead_t) >> 12)) - *VIEW(int16_t, c_inst + 0x58u));
        int16_t ly = (int16_t)((*VIEW(int16_t, t_inst + 0x5Au) + ((*VIEW(int32_t, tgt + 0x18u) * lead_t) >> 12)) - *VIEW(int16_t, c_inst + 0x5Au));
        int16_t lz = (int16_t)((*VIEW(int16_t, t_inst + 0x5Cu) + ((*VIEW(int32_t, tgt + 0x1Cu) * lead_t) >> 12)) - *VIEW(int16_t, c_inst + 0x5Cu));
        *EDIT(int16_t, lead_v + 0u) = lx;
        *EDIT(int16_t, lead_v + 2u) = ly;
        *EDIT(int16_t, lead_v + 4u) = lz;

        if (dir < 0) {
            *EDIT(int16_t, fwd_v + 0u) = (int16_t)(-*VIEW(int16_t, car + 0x4Cu));
            *EDIT(int16_t, fwd_v + 2u) = (int16_t)(-*VIEW(int16_t, car + 0x4Eu));
            *EDIT(int16_t, fwd_v + 4u) = (int16_t)(-*VIEW(int16_t, car + 0x50u));
        } else {
            *EDIT(int16_t, fwd_v + 0u) = *VIEW(int16_t, car + 0x4Cu);
            *EDIT(int16_t, fwd_v + 2u) = *VIEW(int16_t, car + 0x4Eu);
            *EDIT(int16_t, fwd_v + 4u) = *VIEW(int16_t, car + 0x50u);
        }

        c->r[4] = lead_v;
        CALL(0x8C0905C0u);
        int32_t dot = ((int32_t)*VIEW(int16_t, lead_v + 0u) * (int32_t)*VIEW(int16_t, fwd_v + 0u) +
                       (int32_t)*VIEW(int16_t, lead_v + 2u) * (int32_t)*VIEW(int16_t, fwd_v + 2u) +
                       (int32_t)*VIEW(int16_t, lead_v + 4u) * (int32_t)*VIEW(int16_t, fwd_v + 4u)) >> 12;

        int32_t tol = 4;
        int32_t spread = *VIEW(int16_t, slot + 0x24u);
        if (spread != 0) {
            int32_t r = b7_rand(c);
            tol = r - b7_sdiv(c, r, spread) * spread;
        }
        int32_t score = (dot >= 0x1000 - tol) ? dot : 0;
        if (dir < 0) score = -score;
        return score;
    }
    case 3:
    case 4: { /* Homing / guided: fire if rival is ahead on same route */
        uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        if (*VIEW(uint32_t, gt + 0x17DC4u) < *VIEW(uint32_t, slot + 0x28u) + 32u) return 0;
        uint32_t ahead = *VIEW(uint32_t, car + 0xE0u);
        if (ahead == 0u) return 0;
        if (*VIEW(uint32_t, ahead + 0xC0u) != *VIEW(uint32_t, car + 0xC0u)) return 0;
        int32_t d_car = *VIEW(int32_t, car + 0xD0u);
        int32_t d_ah = *VIEW(int32_t, ahead + 0xD0u);
        if (d_ah < d_car + 2 || d_ah > d_car + 144) return 0;
        return 3072;
    }
    case 5: { /* Storm cloud: throttle global cooldown */
        uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        return ((*VIEW(uint32_t, gt + 0x17DCCu) - *VIEW(uint32_t, B7_MAGIC_LAST_TIME_ADDR)) > 899u) ? 3584 : 0;
    }
    case 6: /* Shield */
        return 3584;
    default:
        return 0;
    }
}
PORT(8c0cbf60) { c->r[0] = (uint32_t)magic_ai_eval(c, c->r[4]); }

/* 0x8C0CC340: integrate Magic velocity/gravity and invoke per-type update callback (dynamically entered) */
static void magic_step_motion(kr_ctx *c, uint32_t inst, uint32_t data, uint32_t extra) {
    ENTER(0x8c0cc340u);
    FRAME(8);
    *EDIT(int16_t, inst + 0x58u) = (int16_t)(((*VIEW(int32_t, data + 0x08u) + 2048) >> 12) + *VIEW(int16_t, inst + 0x58u));
    *EDIT(int16_t, inst + 0x5Au) = (int16_t)(((*VIEW(int32_t, data + 0x0Cu) + 2048) >> 12) + *VIEW(int16_t, inst + 0x5Au));
    *EDIT(int16_t, inst + 0x5Cu) = (int16_t)(((*VIEW(int32_t, data + 0x10u) + 2048) >> 12) + *VIEW(int16_t, inst + 0x5Cu));
    *EDIT(int32_t, data + 0x10u) = *VIEW(int32_t, data + 0x10u) + *VIEW(int32_t, data + 0x18u);

    uint32_t cb = *VIEW(uint32_t, data + 0x20u);
    if (cb != 0u) {
        c->r[4] = inst; c->r[5] = data; c->r[6] = extra;
        CALL(cb);
    }
}
PORT(8c0cc340) { magic_step_motion(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0CC3A0: resolve Magic world-geometry collision and invoke bounce callback */
static void magic_collide_world(kr_ctx *c, uint32_t inst, uint32_t col) {
    ENTER(0x8c0cc3a0u);
    FRAME(64);
    int16_t nx = *VIEW(int16_t, col + 0x4Cu);
    int16_t ny = *VIEW(int16_t, col + 0x4Eu);
    int16_t nz = *VIEW(int16_t, col + 0x50u);
    uint32_t extra = *VIEW(uint32_t, inst + 0x24u);
    uint32_t data = inst + 268u;
    int16_t vx = (int16_t)(*VIEW(int32_t, data + 0x08u) >> 12);
    int16_t vy = (int16_t)(*VIEW(int32_t, data + 0x0Cu) >> 12);
    int16_t vz = (int16_t)(*VIEW(int32_t, data + 0x10u) >> 12);

    int32_t pen = (*VIEW(int32_t, col + 0x44u) * 0x1004) / 4096;
    int16_t px = (int16_t)((nx * pen + 2048) >> 12);
    int16_t py = (int16_t)((ny * pen + 2048) >> 12);
    int16_t pz = (int16_t)((nz * pen + 2048) >> 12);
    *EDIT(int16_t, col + 0x54u) = px;
    *EDIT(int16_t, col + 0x56u) = py;
    *EDIT(int16_t, col + 0x58u) = pz;

    int32_t vn = (int32_t)nx * vx + (int32_t)ny * vy + (int32_t)nz * vz + 2;
    if (vn < 0) {
        *EDIT(int32_t, data + 0x08u) = *VIEW(int32_t, data + 0x08u) - ((nx * vn) >> 12);
        *EDIT(int32_t, data + 0x0Cu) = *VIEW(int32_t, data + 0x0Cu) - ((ny * vn) >> 12);
        *EDIT(int32_t, data + 0x10u) = *VIEW(int32_t, data + 0x10u) - ((nz * vn) >> 12);
    }
    if (nz <= 2999) {
        *EDIT(int32_t, data + 0x08u) = *VIEW(int32_t, data + 0x08u) + ((int32_t)nx << 5);
        *EDIT(int32_t, data + 0x0Cu) = *VIEW(int32_t, data + 0x0Cu) + ((int32_t)ny << 5);
        *EDIT(int32_t, data + 0x10u) = *VIEW(int32_t, data + 0x10u) + ((int32_t)nz << 5);
    }

    *EDIT(int16_t, inst + 0x58u) = (int16_t)(*VIEW(int16_t, inst + 0x58u) + px);
    *EDIT(int16_t, inst + 0x5Au) = (int16_t)(*VIEW(int16_t, inst + 0x5Au) + py);
    *EDIT(int16_t, inst + 0x5Cu) = (int16_t)(*VIEW(int16_t, inst + 0x5Cu) + pz);
    c->r[4] = inst; c->r[5] = col + 84u;
    CALL(0x8C0BF080u);

    uint32_t cb = *VIEW(uint32_t, data + 0x2Cu);
    if (cb != 0u) {
        c->r[4] = inst; c->r[5] = data; c->r[6] = extra; c->r[7] = col;
        CALL(cb);
    }
}
PORT(8c0cc3a0) { magic_collide_world(c, c->r[4], c->r[5]); }

/* 0x8C0CC540: resolve Magic-to-car instance impact and notify hit car */
static void magic_collide_inst(kr_ctx *c, uint32_t inst, uint32_t col) {
    ENTER(0x8c0cc540u);
    FRAME(32);
    uint32_t other = *VIEW(uint32_t, col + 0x10u);
    if (other == inst) other = *VIEW(uint32_t, col + 0x14u);
    if (other == 0u) CALL(B7_FN_GAMEPAD_CLEAR);

    uint32_t data = inst + 268u;
    if (other == *VIEW(uint32_t, inst + 0x2Cu) && *VIEW(int32_t, data + 0x14u) != 1) return;

    c->r[4] = other;
    CALL(0x8C0ADB60u);
    uint32_t car = c->r[0];
    if (car == 0u) return;

    *EDIT(uint32_t, data + 0x00u) = 2u;
    *EDIT(uint32_t, data + 0x04u) = 7u;
    *EDIT(int16_t, inst + 0xA2u) = 1;
    *EDIT(int16_t, inst + 0x9Eu) = 0;

    uint32_t cb = *VIEW(uint32_t, data + 0x30u);
    if (cb != 0u) {
        ON_STACK(4) {
            *EDIT(uint32_t, c->r[15]) = col;
            c->r[4] = inst;
            c->r[5] = car;
            c->r[6] = data;
            c->r[7] = *VIEW(uint32_t, inst + 0x24u);
            CALL(cb);
        }
    }

    uint32_t hit_msg = *VIEW(uint32_t, data + 0x34u);
    if (hit_msg != 0u) {
        uint32_t ocb = *VIEW(uint32_t, other + 0xF8u);
        if (ocb != 0u) {
            c->r[4] = other;
            c->r[5] = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
            c->r[6] = hit_msg;
            c->r[7] = inst;
            CALL(ocb);
        }
    }
}
PORT(8c0cc540) { magic_collide_inst(c, c->r[4], c->r[5]); }

/* 0x8C0CC620: projectile wall-hit callback (burst into sparks on steep walls) */
static void magic_proj_hit_world(kr_ctx *c, uint32_t inst, uint32_t data, uint32_t col) {
    ENTER(0x8c0cc620u);
    FRAME(12);
    int32_t kind = *VIEW(int32_t, data + 0x14u);
    if ((kind == 2 || kind == 4) && *VIEW(int16_t, col + 0x50u) <= 2999) {
        *EDIT(uint32_t, data + 0x00u) = 2u;
        *EDIT(uint32_t, data + 0x04u) = 7u;
        *EDIT(int16_t, inst + 0xA2u) = 1;
        *EDIT(int16_t, inst + 0x9Eu) = 0;
        ON_STACK(8) {
            uint32_t *sp = EDIT(uint32_t, c->r[15]);
            sp[0] = 0x1000u;
            sp[1] = 96u;
            c->r[4] = inst; c->r[5] = 8u; c->r[6] = 0u; c->r[7] = 32u;
            CALL(0x8C0D0D80u);
        }
        *EDIT(uint32_t, data + 0x08u) = 0u;
        *EDIT(uint32_t, data + 0x0Cu) = 0u;
        *EDIT(uint32_t, data + 0x10u) = 0u;
    }
}
PORT(8c0cc620) { magic_proj_hit_world(c, c->r[4], c->r[5], c->r[7]); }

/* 0x8C0CC6A0: projectile car-hit callback (emit spark burst) */
static void magic_proj_hit_car(kr_ctx *c, uint32_t inst) {
    ENTER(0x8c0cc6a0u);
    FRAME(8);
    ON_STACK(8) {
        uint32_t *sp = EDIT(uint32_t, c->r[15]);
        sp[0] = 0x1000u;
        sp[1] = 96u;
        c->r[4] = inst; c->r[5] = 12u; c->r[6] = 0u; c->r[7] = 32u;
        CALL(0x8C0D0D80u);
    }
}
PORT(8c0cc6a0) { magic_proj_hit_car(c, c->r[4]); }

/* 0x8C0CC6E0: route spline branch filter callback returning 0 */
static uint32_t magic_route_filter_zero(kr_ctx *c) {
    ENTER(0x8c0cc6e0u);
    return 0u;
}
PORT(8c0cc6e0) { c->r[0] = magic_route_filter_zero(c); }

/* 0x8C0CC700: homing projectile route tracking and target lock-on steering */
static void magic_shield_homing_step(kr_ctx *c, uint32_t inst, uint32_t data) {
    ENTER(0x8c0cc700u);
    FRAME(128);
    c->r[4] = (uint32_t)(int32_t)*VIEW(int16_t, data + 0x42u);
    CALL(0x8C0A52E0u);
    uint32_t spl = c->r[0];

    uint32_t next_key = IN_FRAME(0); /* s_80 */
    uint32_t cur_pt = IN_FRAME(4);   /* s_7C */
    uint32_t steer_v = IN_FRAME(12); /* s_74 */
    uint32_t next_pt = IN_FRAME(20); /* s_6C */

    uint32_t next_spl;
    ON_STACK(8) {
        uint32_t *sp = EDIT(uint32_t, c->r[15]);
        sp[0] = 0u;
        sp[1] = 0x8C0CC6E0u;
        c->r[4] = spl;
        c->r[5] = data + 68u;
        c->r[6] = (uint32_t)(int32_t)*VIEW(int16_t, data + 0x4Eu);
        c->r[7] = next_key;
        CALL(0x8C0A4A00u);
        next_spl = c->r[0];
    }

    c->r[4] = spl; c->r[5] = data + 68u; c->r[6] = cur_pt;
    CALL(0x8C09EE60u);
    c->r[4] = next_spl; c->r[5] = next_key; c->r[6] = next_pt;
    CALL(0x8C09EE60u);

    int16_t dx0 = (int16_t)(*VIEW(int16_t, cur_pt + 0u) - *VIEW(int16_t, inst + 0x58u));
    int16_t dy0 = (int16_t)(*VIEW(int16_t, cur_pt + 2u) - *VIEW(int16_t, inst + 0x5Au));
    int16_t dx1 = (int16_t)(*VIEW(int16_t, next_pt + 0u) - *VIEW(int16_t, inst + 0x58u));
    int16_t dy1 = (int16_t)(*VIEW(int16_t, next_pt + 2u) - *VIEW(int16_t, inst + 0x5Au));

    if ((int32_t)dx0 * dx0 + (int32_t)dy0 * dy0 > (int32_t)dx1 * dx1 + (int32_t)dy1 * dy1) {
        *EDIT(int16_t, data + 0x44u) = *VIEW(int16_t, next_key + 0u);
        *EDIT(int16_t, data + 0x46u) = *VIEW(int16_t, next_key + 2u);
        c->r[4] = next_spl;
        CALL(0x8C0A5980u);
        *EDIT(int16_t, data + 0x42u) = (int16_t)c->r[0];

        uint32_t ahead_spl;
        ON_STACK(8) {
            uint32_t *sp = EDIT(uint32_t, c->r[15]);
            sp[0] = 0u;
            sp[1] = 0x8C0CC6E0u;
            c->r[4] = spl;
            c->r[5] = next_key;
            c->r[6] = (uint32_t)(int32_t)*VIEW(int16_t, data + 0x4Eu);
            c->r[7] = next_key;
            CALL(0x8C0A4A00u);
            ahead_spl = c->r[0];
        }
        c->r[4] = ahead_spl; c->r[5] = next_key; c->r[6] = data + 72u;
        CALL(0x8C09EE60u);
    }

    uint32_t owner_ahead = *VIEW(uint32_t, *VIEW(uint32_t, data + 0x38u) + 0xE0u);
    c->r[4] = (uint32_t)(int32_t)*VIEW(int16_t, data + 0x42u);
    c->r[5] = data + 68u;
    CALL(0x8C0A53A0u);
    int32_t prog = (int32_t)c->r[0];

    uint32_t scan = owner_ahead;
    if (*VIEW(int16_t, data + 0x40u) > 1 && scan != 0u && *VIEW(uint32_t, data + 0x50u) == 0u) {
        for (;;) {
            uint32_t rstate = B7_RACER_STATE_BASE_ADDR + (uint32_t)(*VIEW(int32_t, scan) * 332);
            if (*VIEW(uint32_t, rstate) != 6u && *VIEW(int16_t, data + 0x4Eu) > 0) {
                int32_t sp = *VIEW(int32_t, scan + 0xD0u);
                if (sp >= prog && sp <= prog + 64) {
                    *EDIT(uint32_t, data + 0x50u) = scan;
                }
            }
            scan = *VIEW(uint32_t, scan + 0xE0u);
            if (scan == 0u || *VIEW(uint32_t, data + 0x50u) != 0u) break;
            SPEND(29);
        }
    }

    uint32_t locked = *VIEW(uint32_t, data + 0x50u);
    if (locked != 0u) {
        uint32_t li = *VIEW(uint32_t, locked + 8u);
        int16_t ix = *VIEW(int16_t, inst + 0x58u);
        int16_t iy = *VIEW(int16_t, inst + 0x5Au);
        int16_t iz = *VIEW(int16_t, inst + 0x5Cu);
        int16_t lx = *VIEW(int16_t, li + 0x58u);
        int16_t ly = *VIEW(int16_t, li + 0x5Au);
        int16_t lz = *VIEW(int16_t, li + 0x5Cu);

        *EDIT(int16_t, steer_v + 0u) = (int16_t)(lx - ix);
        *EDIT(int16_t, steer_v + 2u) = (int16_t)(ly - iy);
        *EDIT(int16_t, steer_v + 4u) = (int16_t)((lz - iz) + 32);

        int16_t bx = (int16_t)(ix - lx);
        int16_t by = (int16_t)(iy - ly);
        int16_t bz = (int16_t)(iz - lz);
        int drop = 0;
        if (scan != 0u) {
            uint32_t rstate = B7_RACER_STATE_BASE_ADDR + (uint32_t)(*VIEW(int32_t, scan) * 332);
            if (*VIEW(uint32_t, rstate) == 6u) drop = 1;
        }
        if (!drop) {
            int32_t dot = (int32_t)*VIEW(int16_t, locked + 0x4Cu) * bx +
                          (int32_t)*VIEW(int16_t, locked + 0x4Eu) * by +
                          (int32_t)*VIEW(int16_t, locked + 0x50u) * bz;
            if (dot < 0) drop = 1;
        }
        if (drop) *EDIT(uint32_t, data + 0x50u) = 0u;
    } else {
        *EDIT(int16_t, steer_v + 0u) = (int16_t)(*VIEW(int16_t, next_pt + 0u) - *VIEW(int16_t, inst + 0x58u));
        *EDIT(int16_t, steer_v + 2u) = (int16_t)(*VIEW(int16_t, next_pt + 2u) - *VIEW(int16_t, inst + 0x5Au));
        *EDIT(int16_t, steer_v + 4u) = (int16_t)((*VIEW(int16_t, next_pt + 4u) - *VIEW(int16_t, inst + 0x5Cu)) + 64);
    }

    int16_t ticks = *VIEW(int16_t, data + 0x40u);
    *EDIT(int16_t, data + 0x40u) = (int16_t)(ticks + 1);
    if (ticks <= 2) return;

    c->r[4] = steer_v;
    CALL(0x8C0905C0u);
    int32_t gain = (int32_t)c->r[0];
    if (gain > 256) gain = 256;

    int32_t vx = (*VIEW(int32_t, data + 0x08u) * 3 + gain * *VIEW(int16_t, steer_v + 0u)) / 4;
    int32_t vy = (*VIEW(int32_t, data + 0x0Cu) * 3 + gain * *VIEW(int16_t, steer_v + 2u)) / 4;
    int32_t vz = (*VIEW(int32_t, data + 0x10u) * 3 + gain * *VIEW(int16_t, steer_v + 4u)) / 4;
    *EDIT(int32_t, data + 0x08u) = vx;
    *EDIT(int32_t, data + 0x0Cu) = vy;
    *EDIT(int32_t, data + 0x10u) = vz;

    c->r[4] = (uint32_t)vx; c->r[5] = (uint32_t)vy; c->r[6] = (uint32_t)vz;
    CALL(0x8C0ADBA0u);
    int32_t spd = (int32_t)c->r[0] >> 12;
    if (spd > 320) {
        *EDIT(int32_t, data + 0x08u) = b7_sdiv(c, vx, spd) * 320;
        *EDIT(int32_t, data + 0x0Cu) = b7_sdiv(c, vy, spd) * 320;
        *EDIT(int32_t, data + 0x10u) = b7_sdiv(c, vz, spd) * 320;
    }
}
PORT(8c0cc700) { magic_shield_homing_step(c, c->r[4], c->r[5]); }

/* 0x8C0CCAC0: projectile growth, homing steering, and trail spark emission */
static void magic_proj_update(kr_ctx *c, uint32_t inst, uint32_t data) {
    ENTER(0x8c0ccac0u);
    FRAME(12);
    if (*VIEW(int16_t, inst + 0x68u) <= 4095) {
        *EDIT(int16_t, inst + 0x68u) = (int16_t)(*VIEW(int16_t, inst + 0x68u) + 256);
        *EDIT(int16_t, inst + 0x6Au) = (int16_t)(*VIEW(int16_t, inst + 0x6Au) + 256);
        *EDIT(int16_t, inst + 0x6Cu) = (int16_t)(*VIEW(int16_t, inst + 0x6Cu) + 256);
    }
    if (*VIEW(int32_t, data + 0x14u) == 3) {
        magic_shield_homing_step(c, inst, data);
        fx_spawn_spark(c, inst, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR), 0u);
    }
}
PORT(8c0ccac0) { magic_proj_update(c, c->r[4], c->r[5]); }

/* 0x8C0CCB40: remote-guided projectile player steering, camera handoff, and thrust */
static void magic_guided_update(kr_ctx *c, uint32_t inst, uint32_t data) {
    ENTER(0x8c0ccb40u);
    FRAME(84);
    uint32_t car = *VIEW(uint32_t, data + 0x38u);
    *EDIT(int32_t, car + 0x6Cu) = 200;

    if (*VIEW(int16_t, inst + 0x68u) <= 4095) {
        *EDIT(int16_t, inst + 0x68u) = (int16_t)(*VIEW(int16_t, inst + 0x68u) + 256);
        *EDIT(int16_t, inst + 0x6Au) = (int16_t)(*VIEW(int16_t, inst + 0x6Au) + 256);
        *EDIT(int16_t, inst + 0x6Cu) = (int16_t)(*VIEW(int16_t, inst + 0x6Cu) + 256);
    }

    c->r[4] = inst; c->r[5] = 0xFFFFFFFFu;
    CALL(0x8C087A80u);

    if (*VIEW(int32_t, data + 4u) == (int32_t)*VIEW(int16_t, data + 0x3Cu) - 4) {
        int32_t cam = *VIEW(int32_t, car + 0x0Cu);
        *EDIT(int32_t, data + 0x40u) = cam;
        *EDIT(int32_t, car + 0x0Cu) = -1;
        if (cam != -1) {
            c->r[4] = (uint32_t)cam;
            c->r[5] = (*VIEW(int32_t, B7_VIEWPORT_COUNT_ADDR) > 1) ? 1u : 4u;
            c->r[6] = inst;
            CALL(0x8C0A7840u);
        }
    }

    int32_t pnum = *VIEW(int32_t, car + 4u);
    if (pnum >= 0) {
        uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        uint32_t pad = gt + 0x17DE0u + (uint32_t)(pnum * 20);
        int16_t st = (int16_t)(*VIEW(int16_t, data + 0x44u) / 8);
        if (st >= -7 && st <= 7) st = 0;
        st = (int16_t)((st + *VIEW(int32_t, pad + 0x0Cu)) / 2);
        *EDIT(int16_t, data + 0x44u) = st;
        if ((*VIEW(uint32_t, pad + 4u) & 256u) != 0u) {
            *EDIT(uint32_t, data + 4u) = 0u;
        }
    }

    *EDIT(int16_t, inst + 0x60u) = (int16_t)(*VIEW(int16_t, inst + 0x60u) / 2);
    *EDIT(int16_t, inst + 0x62u) = (int16_t)(*VIEW(int16_t, inst + 0x62u) / 2);

    uint32_t gtri = *VIEW(uint32_t, inst + 0xB4u);
    if (gtri != 0u) {
        uint32_t norm = IN_FRAME(16); /* s_44 */
        uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        uint32_t level = *VIEW(uint32_t, *VIEW(uint32_t, gt + 0x60u));
        c->r[4] = (uint32_t)(int32_t)*VIEW(int16_t, gtri + 8u);
        c->r[5] = *VIEW(uint32_t, level + 0x40u);
        c->r[6] = norm;
        CALL(0x8C0BF000u);

        c->r[4] = (uint32_t)(-(int32_t)*VIEW(int16_t, norm + 2u));
        c->r[5] = (uint32_t)(int32_t)*VIEW(int16_t, norm + 4u);
        CALL(0x8C08EB40u);
        int32_t rx = (int32_t)c->r[0];

        c->r[4] = (uint32_t)(int32_t)*VIEW(int16_t, norm + 0u);
        c->r[5] = (uint32_t)(int32_t)*VIEW(int16_t, norm + 4u);
        CALL(0x8C08EB40u);
        int32_t ry = (int32_t)c->r[0];

        if (rx > 2048) rx -= 4096;
        if (rx < -2048) rx += 4096;
        if (ry > 2048) ry -= 4096;
        if (ry < -2048) ry += 4096;

        *EDIT(int16_t, inst + 0x60u) = (int16_t)((uint32_t)(*VIEW(int16_t, inst + 0x60u) * 3 + rx) >> 2);
        *EDIT(int16_t, inst + 0x62u) = (int16_t)((uint32_t)(*VIEW(int16_t, inst + 0x62u) * 3 + ry) >> 2);
    }

    uint32_t vel_v = IN_FRAME(0);  /* s_54 */
    uint32_t right_v = IN_FRAME(8); /* s_4C */
    uint32_t fwd_v = IN_FRAME(24); /* s_3C */

    uint32_t mat = *VIEW(uint32_t, inst + 0x30u);
    *EDIT(int16_t, fwd_v + 0u) = *VIEW(int16_t, mat + 2u);
    *EDIT(int16_t, fwd_v + 2u) = *VIEW(int16_t, mat + 8u);
    *EDIT(int16_t, fwd_v + 4u) = *VIEW(int16_t, mat + 14u);
    *EDIT(int16_t, right_v + 0u) = *VIEW(int16_t, mat + 0u);
    *EDIT(int16_t, right_v + 2u) = *VIEW(int16_t, mat + 6u);
    *EDIT(int16_t, right_v + 4u) = *VIEW(int16_t, mat + 12u);

    *EDIT(int16_t, vel_v + 0u) = (int16_t)(*VIEW(int32_t, data + 0x08u) >> 12);
    *EDIT(int16_t, vel_v + 2u) = (int16_t)(*VIEW(int32_t, data + 0x0Cu) >> 12);
    *EDIT(int16_t, vel_v + 4u) = (int16_t)(*VIEW(int32_t, data + 0x10u) >> 12);
    c->r[4] = vel_v;
    CALL(0x8C0905C0u);

    int32_t st_val = *VIEW(int16_t, data + 0x44u);
    int32_t abs_st = (st_val < 0) ? -st_val : st_val;
    c->r[4] = vel_v; c->r[5] = fwd_v;
    CALL(0x8C08EF80u);
    int32_t ang = (int32_t)c->r[0];
    if (ang > 2048) ang -= 4096;
    if (ang < -2048) ang += 4096;

    if (ang < abs_st + 740) {
        *EDIT(int16_t, inst + 0x64u) = (int16_t)(*VIEW(int16_t, inst + 0x64u) - (st_val * 12) / 16);
    }
    *EDIT(int16_t, inst + 0x64u) = (int16_t)(*VIEW(int16_t, inst + 0x64u) & 4095);

    int32_t thrust = (*VIEW(int32_t, data + 0x48u) * 15 + 40) / 16;
    *EDIT(int32_t, data + 0x48u) = thrust;
    int32_t vx = *VIEW(int32_t, data + 0x08u) + thrust * *VIEW(int16_t, fwd_v + 0u);
    int32_t vy = *VIEW(int32_t, data + 0x0Cu) + thrust * *VIEW(int16_t, fwd_v + 2u);
    int32_t vz = *VIEW(int32_t, data + 0x10u) + thrust * *VIEW(int16_t, fwd_v + 4u);
    *EDIT(int32_t, data + 0x08u) = vx;
    *EDIT(int32_t, data + 0x0Cu) = vy;
    *EDIT(int32_t, data + 0x10u) = vz;

    c->r[4] = (uint32_t)vx; c->r[5] = (uint32_t)vy; c->r[6] = (uint32_t)vz;
    CALL(0x8C0ADBA0u);
    int32_t spd = (int32_t)c->r[0] >> 12;
    if (spd > 200) {
        *EDIT(int32_t, data + 0x08u) = b7_sdiv(c, vx, spd) * 200;
        *EDIT(int32_t, data + 0x0Cu) = b7_sdiv(c, vy, spd) * 200;
        *EDIT(int32_t, data + 0x10u) = b7_sdiv(c, vz, spd) * 200;
        spd = 200;
    }

    int32_t cam = *VIEW(int32_t, data + 0x40u);
    if (cam != -1) {
        ON_STACK(16) {
            uint32_t *sp = EDIT(uint32_t, c->r[15]);
            sp[0] = (uint32_t)spd;
            sp[1] = 200u;
            sp[2] = 2048u;
            sp[3] = 2048u;
            c->r[4] = (uint32_t)cam;
            c->r[5] = inst;
            c->r[6] = fwd_v;
            c->r[7] = right_v;
            CALL(0x8C0A5F60u);
        }
    }
}
PORT(8c0ccb40) { magic_guided_update(c, c->r[4], c->r[5]); }

/* 0x8C0CCEE0: record target instance struck by a guided projectile */
static void magic_guided_hit_car(kr_ctx *c, uint32_t car, uint32_t data) {
    ENTER(0x8c0ccee0u);
    *EDIT(uint32_t, data + 0x4Cu) = *VIEW(uint32_t, car + 8u);
}
PORT(8c0ccee0) { magic_guided_hit_car(c, c->r[5], c->r[6]); }

/* 0x8C0CCF00: begin guided projectile post-detonation sequence */
static void magic_guided_post_start(kr_ctx *c, uint32_t inst, uint32_t data) {
    ENTER(0x8c0ccf00u);
    FRAME(20);
    c->r[4] = inst;
    CALL(0x8C097DE0u);
    *EDIT(uint32_t, data + 0x24u) = 0x8C0CCF40u;
    magic_guided_post_step(c, inst, data);
}
PORT(8c0ccf00) { magic_guided_post_start(c, c->r[4], c->r[5]); }

/* 0x8C0CCF40: step guided projectile post-detonation camera handback and smoke sparks */
static void magic_guided_post_step(kr_ctx *c, uint32_t inst, uint32_t data) {
    ENTER(0x8c0ccf40u);
    FRAME(32);
    *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) | 2048u;

    uint32_t car = *VIEW(uint32_t, data + 0x38u);
    if (*VIEW(int32_t, data + 0x40u) != -1) {
        int32_t pnum = *VIEW(int32_t, car + 4u);
        if (pnum >= 0) {
            uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
            if ((*VIEW(uint32_t, gt + 0x17DE4u + (uint32_t)(pnum * 20)) & 128u) != 0u) {
                *EDIT(int32_t, data + 4u) = 9;
            }
        }
        int32_t rem = *VIEW(int32_t, data + 4u);
        if (rem <= 7) {
            *EDIT(int32_t, data + 4u) = 38;
        } else if (rem == 9) {
            *EDIT(int32_t, data + 4u) = 60;
            int32_t cam = *VIEW(int32_t, data + 0x40u);
            *EDIT(int32_t, car + 0x0Cu) = cam;
            if (cam != -1) {
                c->r[4] = (uint32_t)cam;
                c->r[5] = 0xFFFFFFFFu;
                c->r[6] = *VIEW(uint32_t, car + 8u);
                CALL(0x8C0A7840u);
            }
            *EDIT(int32_t, data + 0x40u) = -1;
        }
    } else {
        uint32_t rstate = B7_RACER_STATE_BASE_ADDR + (uint32_t)(*VIEW(int32_t, car) * 332);
        int32_t val = (*VIEW(int32_t, rstate + 0x0Cu) * 3900) / 4096;
        c->r[4] = car; c->r[5] = (uint32_t)val;
        CALL(0x8C0A3D20u);
    }

    if (*VIEW(int16_t, inst + 0x9Eu) == 0) {
        *EDIT(int16_t, inst + 0x58u) = (int16_t)((b7_rand(c) % 16) + *VIEW(int16_t, inst + 0x58u));
        *EDIT(int16_t, inst + 0x5Au) = (int16_t)((b7_rand(c) % 16) + *VIEW(int16_t, inst + 0x5Au));
        *EDIT(int16_t, inst + 0x5Cu) = (int16_t)((b7_rand(c) % 16) + *VIEW(int16_t, inst + 0x5Cu));
    }

    uint32_t victim = *VIEW(uint32_t, data + 0x4Cu);
    if (victim != 0u) {
        *EDIT(int16_t, inst + 0x58u) = *VIEW(int16_t, victim + 0x58u);
        *EDIT(int16_t, inst + 0x5Au) = *VIEW(int16_t, victim + 0x5Au);
        *EDIT(int16_t, inst + 0x5Cu) = *VIEW(int16_t, victim + 0x5Cu);
    }

    if ((*VIEW(uint32_t, inst + 0x10u) & 512u) != 0u &&
        (victim != 0u || *VIEW(int32_t, data + 4u) > 24)) {
        ON_STACK(8) {
            uint32_t *sp = EDIT(uint32_t, c->r[15]);
            sp[0] = 0x1000u;
            sp[1] = 96u;
            c->r[4] = inst; c->r[5] = 1u; c->r[6] = 0u; c->r[7] = 32u;
            CALL(0x8C0D0D80u);
        }
    }
}
PORT(8c0ccf40) { magic_guided_post_step(c, c->r[4], c->r[5]); }

/* 0x8C0CD100: clean up guided projectile autopilot override */
static void magic_guided_end(kr_ctx *c, uint32_t data) {
    ENTER(0x8c0cd100u);
    FRAME(12);
    uint32_t car = *VIEW(uint32_t, data + 0x38u);
    c->r[4] = car; c->r[5] = 0u;
    CALL(0x8C0A3D20u);
    *EDIT(int32_t, car + 0x6Cu) = -1;
}
PORT(8c0cd100) { magic_guided_end(c, c->r[5]); }

/* 0x8C0CD140: orbiting held-projectile update (orbits around owner car until fired) */
static void magic_orbit_update(kr_ctx *c, uint32_t inst, uint32_t data) {
    ENTER(0x8c0cd140u);
    FRAME(60);
    uint32_t car = *VIEW(uint32_t, data + 0x38u);
    uint32_t bp = *VIEW(uint32_t, car + 0x100u);
    uint32_t rstate = B7_RACER_STATE_BASE_ADDR + (uint32_t)(*VIEW(int32_t, car) * 332);

    if ((*VIEW(uint32_t, *VIEW(uint32_t, car + 8u) + 0x10u) & 512u) == 0u ||
        *VIEW(uint32_t, rstate + 0x10u) != 0u ||
        *VIEW(uint32_t, rstate + 0x12Cu) != 0u) {
        *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) | 2048u | 0x80000000u;
    } else {
        int skip = 0;
        if (*VIEW(int32_t, car + 4u) >= 0) {
            c->r[4] = *VIEW(uint32_t, car + 0u);
            CALL(0x8C089AC0u);
            if (c->r[0] != 0u) skip = 1;
        }
        if (!skip) {
            uint32_t ifl = *VIEW(uint32_t, inst + 0x10u);
            if ((ifl & 2048u) != 0u) {
                *EDIT(uint32_t, inst + 0x10u) = ifl & ~2048u & ~0x80000000u;
                *EDIT(int32_t, data + 0x48u) = 32;
            } else {
                int32_t rad = *VIEW(int32_t, data + 0x48u);
                if (rad <= 95) {
                    *EDIT(int32_t, data + 0x48u) = (rad * 3 + 96) / 4;
                }
            }
        }
    }

    if ((*VIEW(uint32_t, inst + 0x10u) & 2048u) == 0u) {
        uint32_t parent = *VIEW(uint32_t, inst + 0x2Cu);
        int16_t px = *VIEW(int16_t, parent + 0x58u);
        int16_t py = *VIEW(int16_t, parent + 0x5Au);
        int16_t pz = (int16_t)(*VIEW(int16_t, parent + 0x5Cu) + 96);

        int32_t ang = *VIEW(int16_t, data + 0x40u);
        int32_t rad = *VIEW(int32_t, data + 0x48u);
        int16_t ox = (int16_t)(((b7_rsin(c, ang) * rad) >> 12) + (*VIEW(int32_t, car + 0x14u) >> 12));
        int16_t oy = (int16_t)(((b7_rcos(c, ang) * rad) >> 12) + (*VIEW(int32_t, car + 0x18u) >> 12));

        *EDIT(int16_t, inst + 0x58u) = (int16_t)(px + ox);
        *EDIT(int16_t, inst + 0x5Au) = (int16_t)(py + oy);
        *EDIT(int16_t, inst + 0x5Cu) = pz;
        *EDIT(int16_t, inst + 0x68u) = 768;
        *EDIT(int16_t, inst + 0x6Au) = 768;
        *EDIT(int16_t, inst + 0x6Cu) = 768;
        *EDIT(int16_t, data + 0x40u) = (int16_t)((*VIEW(int16_t, data + 0x40u) + *VIEW(int16_t, data + 0x42u)) & 4095);
    }

    uint32_t slot = *VIEW(uint32_t, bp + 8u);
    if (slot == 0u ||
        *VIEW(uint32_t, slot + 0x10u) != *VIEW(uint32_t, inst + 0x1Cu) ||
        *VIEW(int16_t, data + 0x44u) >= *VIEW(int16_t, slot + 0x1Au)) {
        ON_STACK(8) {
            uint32_t *sp = EDIT(uint32_t, c->r[15]);
            sp[0] = 0x1000u;
            sp[1] = 0u;
            c->r[4] = inst;
            c->r[5] = 4u;
            c->r[6] = *VIEW(uint32_t, B7_OBJ_SPARK_ALT_ADDR);
            c->r[7] = 2u;
            CALL(0x8C0D0D80u);
        }
        *EDIT(uint32_t, data + 4u) = 0u;
        *EDIT(uint32_t, data + 0u) = 3u;
        slot = *VIEW(uint32_t, bp + 8u);
        if (slot == 0u || *VIEW(uint32_t, slot + 0x10u) != *VIEW(uint32_t, inst + 0x1Cu)) {
            *EDIT(int16_t, car + 0x8Au) = 0;
        }
    } else {
        uint32_t ahead = *VIEW(uint32_t, car + 0xE0u);
        if (ahead != 0u && (*VIEW(int32_t, ahead + 0xD0u) - *VIEW(int32_t, car + 0xD0u)) > 64) {
            int16_t bonus = (int16_t)(*VIEW(int16_t, slot + 0x1Au) << 2);
            if (*VIEW(int16_t, car + 0xB4u) < bonus) {
                *EDIT(int16_t, car + 0xB4u) = bonus;
            }
        }
    }

    int32_t t = *VIEW(int32_t, data + 4u);
    *EDIT(int32_t, data + 4u) = (t > 0) ? (t + 1) : 42;
}
PORT(8c0cd140) { magic_orbit_update(c, c->r[4], c->r[5]); }

/* 0x8C0CD820: acorn/mine hazard update (falls until landed, or wobbles victim car when attached) */
static void magic_acorn_update(kr_ctx *c, uint32_t inst, uint32_t data) {
    ENTER(0x8c0cd820u);
    int32_t age = *VIEW(int32_t, data + 0x48u);
    *EDIT(int32_t, data + 0x48u) = age + 1;
    if (age > 16) *EDIT(uint32_t, data + 0x44u) = 1u;

    uint32_t victim = *VIEW(uint32_t, data + 0x40u);
    if (victim == 0u) {
        *EDIT(int32_t, data + 4u) = 42;
        if (*VIEW(int32_t, data + 0x48u) > 128 && *VIEW(int32_t, data + 0x10u) < -0x80000) {
            *EDIT(uint32_t, data + 4u) = 0u;
            *EDIT(uint32_t, data + 0u) = 2u;
        }
        return;
    }

    if (*VIEW(uint32_t, victim + 0x70u) == 0u) {
        *EDIT(uint32_t, victim + 0x70u) = 6u;
    }
    if (*VIEW(int32_t, data + 4u) <= 8 && *VIEW(int16_t, victim + 0x30u) == 0) {
        *EDIT(uint32_t, data + 0u) = 2u;
        *EDIT(uint32_t, data + 4u) = 0u;
        uint32_t owner_inst = *VIEW(uint32_t, *VIEW(uint32_t, data + 0x38u) + 8u);
        *EDIT(uint32_t, owner_inst + 0x10u) = *VIEW(uint32_t, owner_inst + 0x10u) & ~2048u;
        uint32_t rstate = B7_RACER_STATE_BASE_ADDR + (uint32_t)(*VIEW(int32_t, victim) * 332);
        *EDIT(int32_t, rstate + 0x12Cu) = *VIEW(int32_t, rstate + 0x12Cu) - 1;
        *EDIT(uint32_t, inst + 0xFCu) = 0u;
    }

    uint32_t vinst = *VIEW(uint32_t, victim + 8u);
    *EDIT(int16_t, inst + 0x58u) = *VIEW(int16_t, vinst + 0x58u);
    *EDIT(int16_t, inst + 0x5Au) = *VIEW(int16_t, vinst + 0x5Au);
    *EDIT(int16_t, inst + 0x5Cu) = *VIEW(int16_t, vinst + 0x5Cu);

    int32_t phase = *VIEW(int32_t, data + 0x50u);
    *EDIT(int16_t, inst + 0x60u) = (int16_t)(*VIEW(int16_t, vinst + 0x60u) + b7_rsin(c, phase) / 32);
    *EDIT(int16_t, inst + 0x62u) = (int16_t)(*VIEW(int16_t, vinst + 0x62u) + b7_rcos(c, phase) / 32);
    *EDIT(int32_t, data + 0x50u) = phase + 128;
    *EDIT(int16_t, inst + 0x64u) = (int16_t)(*VIEW(int16_t, inst + 0x64u) + 192);
}
PORT(8c0cd820) { magic_acorn_update(c, c->r[4], c->r[5]); }

/* 0x8C0CDD20: acorn/mine world-geometry collision callback */
static void magic_acorn_hit_world(kr_ctx *c, uint32_t inst, uint32_t data, uint32_t col) {
    ENTER(0x8c0cdd20u);
    FRAME(40);
    int16_t nx = *VIEW(int16_t, col + 0x4Cu);
    int16_t ny = *VIEW(int16_t, col + 0x4Eu);
    int16_t nz = *VIEW(int16_t, col + 0x50u);

    if (nz <= 2999) {
        *EDIT(int32_t, data + 0x08u) = *VIEW(int32_t, data + 0x08u) + ((int32_t)nx << 5);
        *EDIT(int32_t, data + 0x0Cu) = *VIEW(int32_t, data + 0x0Cu) + ((int32_t)ny << 5);
        *EDIT(int32_t, data + 0x10u) = *VIEW(int32_t, data + 0x10u) + ((int32_t)nz << 5);
        return;
    }

    uint32_t tri = *VIEW(uint32_t, col + 0x20u);
    if ((*VIEW(int16_t, tri + 6u) & 15) == 2) {
        int16_t ax = (nx < 0) ? (int16_t)-nx : nx;
        int16_t ay = (ny < 0) ? (int16_t)-ny : ny;
        int16_t hi = (ax >= ay) ? ax : ay;
        int16_t mid = (ax >= ay) ? ay : ax;
        int32_t norm = (30 * (int32_t)hi + 12 * (int32_t)mid) / 8;
        int16_t sx = nx, sy = ny;
        if (norm != 0) {
            sx = (int16_t)b7_sdiv(c, (int32_t)nx << 14, norm);
            sy = (int16_t)b7_sdiv(c, (int32_t)ny << 14, norm);
            (void)b7_sdiv(c, 0, norm);
        }
        *EDIT(int32_t, data + 0x08u) = *VIEW(int32_t, data + 0x08u) + ((int32_t)sx << 3);
        *EDIT(int32_t, data + 0x0Cu) = *VIEW(int32_t, data + 0x0Cu) + ((int32_t)sy << 3);
        return;
    }

    int32_t vx = *VIEW(int32_t, data + 0x08u) / 8;
    int32_t vy = *VIEW(int32_t, data + 0x0Cu) / 8;
    int32_t vz = *VIEW(int32_t, data + 0x10u) / 8;
    *EDIT(int32_t, data + 0x08u) = vx;
    *EDIT(int32_t, data + 0x0Cu) = vy;
    *EDIT(int32_t, data + 0x10u) = vz;
    if (vx <= 0x7FFF && vy <= 0x7FFF) {
        *EDIT(uint32_t, data + 0x08u) = 0u;
        *EDIT(uint32_t, data + 0x0Cu) = 0u;
        *EDIT(uint32_t, data + 0x10u) = 0u;
        *EDIT(uint32_t, data + 0x18u) = 0u;
        *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) | 0x8000u;
    }
}
PORT(8c0cdd20) { magic_acorn_hit_world(c, c->r[4], c->r[5], c->r[7]); }

/* 0x8C0CDF20: acorn/mine car-hit callback (traps victim car, knocks loose coins) */
static void magic_acorn_hit_car(kr_ctx *c, uint32_t inst, uint32_t car, uint32_t data, uint32_t col) {
    ENTER(0x8c0cdf20u);
    FRAME(60);
    *EDIT(uint32_t, data + 0x00u) = 1u;
    *EDIT(int32_t, data + 0x04u) = 160;

    if (*VIEW(uint32_t, data + 0x44u) == 0u && car == *VIEW(uint32_t, data + 0x38u)) {
        *EDIT(int16_t, inst + 0xA2u) = 0;
        return;
    }

    uint32_t rstate = B7_RACER_STATE_BASE_ADDR + (uint32_t)(*VIEW(int32_t, car) * 332);
    if (*VIEW(uint32_t, rstate + 0x10u) != 0u) {
        *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) & ~0x8000u;
        uint32_t ci = *VIEW(uint32_t, car + 8u);
        int32_t dx = *VIEW(int16_t, ci + 0x58u) - *VIEW(int16_t, inst + 0x58u);
        int32_t dy = *VIEW(int16_t, ci + 0x5Au) - *VIEW(int16_t, inst + 0x5Au);
        int32_t dz = *VIEW(int16_t, ci + 0x5Cu) - *VIEW(int16_t, inst + 0x5Cu);
        int32_t vx = *VIEW(int32_t, car + 0x14u);
        int32_t vy = *VIEW(int32_t, car + 0x18u);
        int32_t vz = *VIEW(int32_t, car + 0x1Cu);
        if ((vx >> 12) * dx + (vy >> 12) * dy + (vz >> 12) * dz < 0) {
            *EDIT(int32_t, car + 0x14u) = (-vx) / 2;
            *EDIT(int32_t, car + 0x18u) = (-vy) / 2;
            *EDIT(int32_t, car + 0x1Cu) = (-vz) / 2;
        }
        *EDIT(int16_t, ci + 0x58u) = (int16_t)(*VIEW(int16_t, ci + 0x58u) - (((int32_t)*VIEW(int16_t, col + 0x20u) * 0x1068) >> 12));
        *EDIT(int16_t, ci + 0x5Au) = (int16_t)(*VIEW(int16_t, ci + 0x5Au) - (((int32_t)*VIEW(int16_t, col + 0x22u) * 0x1068) >> 12));
        *EDIT(int16_t, ci + 0x5Cu) = (int16_t)(*VIEW(int16_t, ci + 0x5Cu) - (((int32_t)*VIEW(int16_t, col + 0x24u) * 0x1068) >> 12));
        c->r[4] = ci; c->r[5] = col + 32u;
        CALL(0x8C0BF080u);
        *EDIT(int16_t, inst + 0xA2u) = 0;
        return;
    }

    if (*VIEW(uint32_t, rstate + 0x12Cu) != 0u || *VIEW(uint32_t, car + 0x88u) != 0u) {
        *EDIT(uint32_t, data + 0x04u) = 0u;
        *EDIT(uint32_t, data + 0x00u) = 2u;
        uint32_t cb = *VIEW(uint32_t, inst + 0xF8u);
        if (cb == 0u) {
            SPEND(29);
            return;
        }
        c->r[4] = inst;
        c->r[5] = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        c->r[6] = 2012u;
        c->r[7] = car;
        CALL(cb);
        return;
    }

    if (*VIEW(uint32_t, data + 0x40u) != 0u) {
        SPEND(28);
        return;
    }

    *EDIT(uint32_t, inst + 0xFCu) = 0x8C0CE2E0u;
    uint32_t car_extra_inst = *VIEW(uint32_t, car + 0x15Cu);
    if (car_extra_inst != 0u) {
        *EDIT(uint32_t, inst + 0xA4u) = *VIEW(uint32_t, car_extra_inst + 0xA4u);
    }
    *EDIT(int32_t, rstate + 0x12Cu) = *VIEW(int32_t, rstate + 0x12Cu) + 1;
    *EDIT(uint32_t, data + 0x40u) = car;
    *EDIT(int16_t, car + 0x30u) = 0;
    *EDIT(int32_t, car + 0x6Cu) = (*VIEW(int32_t, car + 0xA8u) * 3) / 4;
    *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) | 0xE000u;

    uint32_t ci = *VIEW(uint32_t, car + 8u);
    *EDIT(uint32_t, ci + 0x10u) = *VIEW(uint32_t, ci + 0x10u) | 2048u;
    if ((*VIEW(uint32_t, ci + 0x10u) & 512u) != 0u) {
        ON_STACK(8) {
            uint32_t *sp = EDIT(uint32_t, c->r[15]);
            sp[0] = 0x6000u;
            sp[1] = 128u;
            c->r[4] = ci;
            c->r[5] = 4u;
            c->r[6] = *VIEW(uint32_t, B7_OBJ_SPARK_ALT_ADDR);
            c->r[7] = 10u;
            CALL(0x8C0D0D80u);
        }
    }

    uint32_t ce = *VIEW(uint32_t, car + 0x15Cu);
    if (ce != 0u) {
        uint32_t cdata = *VIEW(uint32_t, ce + 0x24u);
        if (cdata != 0u) {
            int16_t sc = (int16_t)((*VIEW(int32_t, cdata + 4u) << 12) / 100);
            *EDIT(int16_t, inst + 0x68u) = sc;
            *EDIT(int16_t, inst + 0x6Au) = sc;
            *EDIT(int16_t, inst + 0x6Cu) = sc;
        }
    }

    uint32_t coins = *VIEW(uint32_t, car + 0x104u);
    if (coins != 0u && *VIEW(int16_t, coins + 0x1Au) > 1) {
        int32_t drop = 1;
        c->r[4] = car; c->r[5] = 7u;
        CALL(0x8C0A34C0u);
        if (c->r[0] == 0u) {
            drop = (b7_rand(c) % 4) + 2;
        }
        int32_t cur = *VIEW(int16_t, coins + 0x1Au);
        if (drop > cur) drop = cur;
        int16_t rem = (int16_t)(cur - drop);
        *EDIT(int16_t, coins + 0x1Au) = rem;
        c->r[4] = *VIEW(uint32_t, car + 0u);
        c->r[5] = (uint32_t)(int32_t)rem;
        CALL(0x8C08BC40u);
        for (int32_t i = drop - 1; i >= 0; i--) {
            c->r[4] = *VIEW(uint32_t, car + 8u);
            c->r[5] = *VIEW(uint32_t, B7_OBJ_COIN_ADDR);
            CALL(B7_FN_INSTANCE_BIRTH_OBJECT);
            if (i > 0) SPEND(8);
        }
    }
    c->r[4] = *VIEW(uint32_t, car + 0u);
    c->r[5] = *VIEW(uint32_t, car + 8u);
    CALL(0x8C08D180u);
}
PORT(8c0cdf20) {
    uint32_t col = *VIEW(uint32_t, c->r[15]);
    magic_acorn_hit_car(c, c->r[4], c->r[5], c->r[6], col);
}

/* 0x8C0CE260: acorn/mine cleanup callback (restores trapped victim car visibility) */
static void magic_acorn_end(kr_ctx *c, uint32_t inst, uint32_t data) {
    ENTER(0x8c0ce260u);
    FRAME(16);
    *EDIT(uint32_t, inst + 0xFCu) = 0u;
    c->r[4] = inst;
    CALL(0x8C097EC0u);
    uint32_t victim = *VIEW(uint32_t, data + 0x40u);
    if (victim != 0u) {
        uint32_t vi = *VIEW(uint32_t, victim + 8u);
        *EDIT(uint32_t, vi + 0x10u) = *VIEW(uint32_t, vi + 0x10u) & ~2048u;
        *EDIT(int32_t, victim + 0x6Cu) = -1;
        uint32_t rstate = B7_RACER_STATE_BASE_ADDR + (uint32_t)(*VIEW(int32_t, victim) * 332);
        *EDIT(int32_t, rstate + 0x12Cu) = *VIEW(int32_t, rstate + 0x12Cu) - 1;
    }
}
PORT(8c0ce260) { magic_acorn_end(c, c->r[4], c->r[5]); }

/* 0x8C0CE2E0: custom draw callback for a car trapped inside an acorn */
static uint32_t magic_acorn_draw(kr_ctx *c, uint32_t view_mat, uint32_t inst, uint32_t r6,
                                 uint32_t r7, uint32_t ot) {
    ENTER(0x8c0ce2e0u);
    FRAME(8);
    uint32_t victim = *VIEW(uint32_t, inst + 0x14Cu);
    uint32_t car_extra = *VIEW(uint32_t, victim + 0x15Cu);
    uint32_t pal = *VIEW(uint32_t, *VIEW(uint32_t, car_extra + 0x24u) + 8u);
    ON_STACK(16) {
        uint32_t *sp = EDIT(uint32_t, c->r[15]);
        sp[0] = r6;
        sp[1] = r7;
        sp[2] = ot;
        sp[3] = pal;
        c->r[4] = inst;
        c->r[5] = car_extra;
        c->r[6] = 0u;
        c->r[7] = view_mat;
        CALL(0x8C0AC680u);
    }
    return c->r[0];
}
PORT(8c0ce2e0) {
    uint32_t ot = *VIEW(uint32_t, c->r[15]);
    c->r[0] = magic_acorn_draw(c, c->r[4], c->r[5], c->r[6], c->r[7], ot);
}

/* 0x8C0CE320: turbo boost start callback */
static void magic_boost_start(kr_ctx *c, uint32_t data) {
    ENTER(0x8c0ce320u);
    *EDIT(int16_t, data + 0x3Cu) = 64;
    uint32_t car = *VIEW(uint32_t, data + 0x38u);
    *EDIT(int16_t, car + 0xB4u) = *VIEW(int16_t, data + 0x40u);
    *EDIT(uint32_t, car + 0x70u) = 6u;
    int16_t cnt = (int16_t)(*VIEW(int16_t, car + 0x80u) + 1);
    *EDIT(int16_t, car + 0x80u) = cnt;
    *EDIT(int32_t, data + 0x48u) = (int32_t)cnt;
}
PORT(8c0ce320) { magic_boost_start(c, c->r[5]); }

/* 0x8C0CE360: turbo boost per-frame update callback */
static void magic_boost_update(kr_ctx *c, uint32_t data) {
    ENTER(0x8c0ce360u);
    uint32_t car = *VIEW(uint32_t, data + 0x38u);
    if (*VIEW(int32_t, data + 4u) <= 16) {
        if (*VIEW(int16_t, car + 0x80u) == 1) {
            *EDIT(int16_t, car + 0x2Cu) = (int16_t)(((int32_t)*VIEW(int16_t, car + 0x2Cu) * 3000) / 4096);
        }
    } else {
        *EDIT(int16_t, car + 0x2Cu) = (int16_t)((*VIEW(int16_t, car + 0x2Cu) + 256) / 2);
    }
    *EDIT(int16_t, car + 0xB4u) = *VIEW(int16_t, data + 0x40u);
    if (*VIEW(int16_t, car + 0x80u) == 0) {
        *EDIT(int16_t, car + 0xB4u) = 0;
        *EDIT(uint32_t, data + 4u) = 0u;
        *EDIT(uint32_t, data + 0u) = 2u;
    }
}
PORT(8c0ce360) { magic_boost_update(c, c->r[5]); }

/* 0x8C0CE400: turbo boost end callback */
static void magic_boost_end(kr_ctx *c, uint32_t data) {
    ENTER(0x8c0ce400u);
    uint32_t car = *VIEW(uint32_t, data + 0x38u);
    if (*VIEW(int16_t, car + 0x80u) == 1) {
        *EDIT(int16_t, car + 0x2Cu) = 0;
    }
    int16_t cnt = *VIEW(int16_t, car + 0x80u);
    if (cnt != 0) *EDIT(int16_t, car + 0x80u) = (int16_t)(cnt - 1);
}
PORT(8c0ce400) { magic_boost_end(c, c->r[5]); }

/* 0x8C0CE440: storm cloud / rain-on-car update callback */
static void magic_cloud_update(kr_ctx *c, uint32_t inst, uint32_t data) {
    ENTER(0x8c0ce440u);
    FRAME(84);
    uint32_t parent = *VIEW(uint32_t, inst + 0x2Cu);
    uint32_t gtri = *VIEW(uint32_t, parent + 0xB4u);
    int on_water = (gtri != 0u && (*VIEW(int16_t, gtri + 6u) & 14) == 6);

    uint32_t cur_anim = *VIEW(uint16_t, inst + 0x6Eu);
    uint32_t obj = *VIEW(uint32_t, inst + 0x1Cu);
    int32_t nframes = *VIEW(int16_t, *VIEW(uint32_t, *VIEW(uint32_t, obj + 0x14u) + (cur_anim << 2)) + 2u);

    uint32_t vel_buf = IN_FRAME(0);  /* s_54 */
    uint32_t acc_buf = IN_FRAME(8);  /* s_4C */
    uint32_t pos_buf = IN_FRAME(16); /* s_44 */
    *EDIT(int16_t, vel_buf + 0u) = 0;
    *EDIT(int16_t, vel_buf + 2u) = 0;
    *EDIT(int16_t, vel_buf + 4u) = 1;
    *EDIT(int16_t, vel_buf + 6u) = 0;
    *EDIT(int16_t, acc_buf + 0u) = 0;
    *EDIT(int16_t, acc_buf + 2u) = 0;
    *EDIT(int16_t, acc_buf + 4u) = 0;
    *EDIT(int16_t, acc_buf + 6u) = 0;

    if (cur_anim == 0u && on_water && *VIEW(int16_t, inst + 0x5Eu) > 3) {
        *EDIT(int16_t, inst + 0x6Eu) = 1;
        *EDIT(int16_t, inst + 0x5Eu) = 0;
    } else if (!on_water && *VIEW(int16_t, inst + 0x6Eu) == 1 && *VIEW(int16_t, inst + 0x5Eu) == 0) {
        *EDIT(int16_t, inst + 0x6Eu) = 0;
        *EDIT(int16_t, inst + 0x5Eu) = 0;
    }

    *EDIT(uint32_t, parent + 0x10u) = *VIEW(uint32_t, parent + 0x10u) | 2048u;
    *EDIT(int16_t, inst + 0x58u) = *VIEW(int16_t, parent + 0x58u);
    *EDIT(int16_t, inst + 0x5Au) = *VIEW(int16_t, parent + 0x5Au);
    *EDIT(int16_t, inst + 0x5Cu) = *VIEW(int16_t, parent + 0x5Cu);
    *EDIT(int16_t, inst + 0x60u) = *VIEW(int16_t, parent + 0x60u);
    *EDIT(int16_t, inst + 0x62u) = *VIEW(int16_t, parent + 0x62u);
    *EDIT(int16_t, inst + 0x64u) = *VIEW(int16_t, parent + 0x64u);
    *EDIT(int16_t, inst + 0x66u) = *VIEW(int16_t, parent + 0x66u);

    uint32_t car = *VIEW(uint32_t, data + 0x38u);
    int16_t frame = *VIEW(int16_t, inst + 0x5Eu);
    if (frame == 0) {
        uint32_t rstate = B7_RACER_STATE_BASE_ADDR + (uint32_t)(*VIEW(int32_t, car) * 332);
        if (*VIEW(uint32_t, car + 0x70u) != 0u && *VIEW(uint32_t, rstate) != 6u) {
            *EDIT(int32_t, car + 0x6Cu) = 80;
            c->r[4] = inst; c->r[5] = 0xFFFFFFFFu;
            CALL(0x8C087A80u);
        } else if (!on_water && *VIEW(int16_t, car + 0x82u) <= 3) {
            *EDIT(uint32_t, car + 0x6Cu) = 0u;
        }
    } else {
        if (frame > nframes - 4 && !on_water && *VIEW(int16_t, car + 0x82u) <= 3) {
            *EDIT(uint32_t, car + 0x6Cu) = 0u;
        }
        c->r[4] = inst; c->r[5] = 0xFFFFFFFFu;
        CALL(0x8C087A80u);
    }

    if (!on_water) {
        *EDIT(uint32_t, inst + 0x14u) = *VIEW(uint32_t, inst + 0x14u) | 64u;
        return;
    }

    *EDIT(uint32_t, inst + 0x14u) = *VIEW(uint32_t, inst + 0x14u) & ~64u;
    int32_t count = (*VIEW(int32_t, car + 0x64u) > 16) ? 1 : 4;
    for (int32_t i = count - 1; i >= 0; i--) {
        uint32_t p = *VIEW(uint32_t, inst + 0x2Cu);
        int16_t rx = (int16_t)((*VIEW(int16_t, p + 0x58u) - 32) + (b7_rand(c) % 64));
        int16_t ry = (int16_t)((*VIEW(int16_t, p + 0x5Au) - 32) + (b7_rand(c) % 64));
        int16_t rz = (int16_t)(*VIEW(int16_t, p + 0x5Cu) - 2);
        *EDIT(int16_t, pos_buf + 0u) = rx;
        *EDIT(int16_t, pos_buf + 2u) = ry;
        *EDIT(int16_t, pos_buf + 4u) = rz;
        c->r[4] = pos_buf;
        c->r[5] = vel_buf;
        c->r[6] = acc_buf;
        c->r[7] = (uint32_t)(int32_t)*VIEW(int16_t, p + 0x5Cu);
        CALL(0x8C0821C0u);
        if (i > 0) SPEND(60);
    }

    if (*VIEW(int32_t, car + 0x64u) > 16 && *VIEW(int32_t, car + 4u) < 0) {
        uint32_t p = *VIEW(uint32_t, inst + 0x2Cu);
        *EDIT(int16_t, pos_buf + 0u) = (int16_t)((*VIEW(int16_t, p + 0x58u) - 32) + (b7_rand(c) % 64));
        *EDIT(int16_t, pos_buf + 2u) = (int16_t)((*VIEW(int16_t, p + 0x5Au) - 32) + (b7_rand(c) % 64));
        *EDIT(int16_t, pos_buf + 4u) = (int16_t)(*VIEW(int16_t, p + 0x5Cu) - 2);

        int16_t vx = (int16_t)((*VIEW(int32_t, car + 0x14u) >> 12) + (((int32_t)*VIEW(int16_t, car + 0x4Cu) * 20) >> 12));
        int16_t vy = (int16_t)((*VIEW(int32_t, car + 0x18u) >> 12) + (((int32_t)*VIEW(int16_t, car + 0x4Eu) * 20) >> 12));
        int16_t vz = (int16_t)((*VIEW(int32_t, car + 0x1Cu) >> 12) + (((int32_t)*VIEW(int16_t, car + 0x50u) * 20) >> 12));
        int32_t jit = (b7_rand(c) % 20) - 10;
        *EDIT(int16_t, vel_buf + 0u) = (int16_t)(vx + (((int32_t)*VIEW(int16_t, car + 0x54u) * jit) >> 12));
        *EDIT(int16_t, vel_buf + 2u) = (int16_t)(vy + (((int32_t)*VIEW(int16_t, car + 0x56u) * jit) >> 12));
        *EDIT(int16_t, vel_buf + 4u) = (int16_t)(vz + (((int32_t)*VIEW(int16_t, car + 0x58u) * jit) >> 12));

        ON_STACK(4) {
            *EDIT(uint32_t, c->r[15]) = 0u;
            c->r[4] = pos_buf;
            c->r[5] = vel_buf;
            c->r[6] = 1u;
            c->r[7] = 10u;
            CALL(0x8C0823E0u);
        }
    }
}
PORT(8c0ce440) { magic_cloud_update(c, c->r[4], c->r[5]); }

/* 0x8C0CE840: storm cloud cleanup callback */
static void magic_cloud_end(kr_ctx *c, uint32_t data) {
    ENTER(0x8c0ce840u);
    FRAME(12);
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    *EDIT(uint32_t, B7_MAGIC_LAST_TIME_ADDR) = *VIEW(uint32_t, gt + 0x17DCCu);
    uint32_t car = *VIEW(uint32_t, data + 0x38u);
    *EDIT(uint32_t, car + 0x8Cu) = 0u;
    *EDIT(int32_t, car + 0x6Cu) = -1;
    uint32_t rstate = B7_RACER_STATE_BASE_ADDR + (uint32_t)(*VIEW(int32_t, car) * 332);
    *EDIT(uint32_t, rstate + 0x10u) = 0u;
    uint32_t ci = *VIEW(uint32_t, car + 8u);
    *EDIT(uint32_t, ci + 0x10u) = *VIEW(uint32_t, ci + 0x10u) & ~2048u;
    int32_t cam = *VIEW(int32_t, car + 0x0Cu);
    if (cam >= 0 && *VIEW(uint32_t, data + 0x40u) == 0u) {
        c->r[4] = (uint32_t)cam;
        CALL(0x8C0A7760u);
    }
}
PORT(8c0ce840) { magic_cloud_end(c, c->r[5]); }

/* 0x8C0CE8C0: shield per-frame sparkle emission callback */
static void magic_shield_update(kr_ctx *c, uint32_t inst, uint32_t data) {
    ENTER(0x8c0ce8c0u);
    FRAME(56);
    uint32_t car = *VIEW(uint32_t, data + 0x38u);
    int32_t scale = 0x1000;
    if (*VIEW(int32_t, car + 0x0Cu) >= 0) {
        scale = ((256 - *VIEW(int32_t, car + 0x64u)) << 4) + 128;
    }
    int32_t vx = *VIEW(int32_t, car + 0x14u) >> 12;
    int32_t vy = *VIEW(int32_t, car + 0x18u) >> 12;
    int32_t vz = *VIEW(int32_t, car + 0x1Cu) >> 12;

    for (int32_t i = 2; i >= 0; i--) {
        uint32_t fx = fx_spawn_spark(c, *VIEW(uint32_t, car + 8u), *VIEW(uint32_t, MRT_GAME_TRACKER_PTR), 0u);
        if (fx != 0u) {
            *EDIT(int16_t, fx + 0x20u) = (int16_t)(*VIEW(int16_t, fx + 0x20u) + 32);
            *EDIT(int16_t, fx + 0x1Cu) = (int16_t)((((int32_t)*VIEW(int16_t, car + 0x4Cu) * 96) >> 12) + *VIEW(int16_t, fx + 0x1Cu));
            *EDIT(int16_t, fx + 0x1Eu) = (int16_t)((((int32_t)*VIEW(int16_t, car + 0x4Eu) * 96) >> 12) + *VIEW(int16_t, fx + 0x1Eu));
            *EDIT(int16_t, fx + 0x20u) = (int16_t)((((int32_t)*VIEW(int16_t, car + 0x50u) * 96) >> 12) + *VIEW(int16_t, fx + 0x20u));
            *EDIT(uint32_t, fx + 0x10u) = 0x8C0D0D20u;

            int32_t sx = vx + (b7_rand(c) % 16) - 8;
            int32_t sy = vy + (b7_rand(c) % 16) - 8;
            int32_t sz = vz + (b7_rand(c) % 16);
            c->r[4] = fx; c->r[5] = (uint32_t)sx; c->r[6] = (uint32_t)sy; c->r[7] = (uint32_t)sz;
            CALL(0x8C081640u);

            for (uint32_t off = 0x24u; off <= 0x40u; off += 4u) {
                *EDIT(int16_t, fx + off) = (int16_t)(((int32_t)*VIEW(int16_t, fx + off) * scale) >> 12);
            }
            *EDIT(uint32_t, fx + 0x5Cu) = inst;
        }
        if (i > 0) SPEND(157);
    }
    *EDIT(int16_t, car + 0xB4u) = 24;
}
PORT(8c0ce8c0) { magic_shield_update(c, c->r[4], c->r[5]); }

/* ---- Batch 8: Powerup, Fairy, Multi-spline & Tag Skipper (0x8C0CEAA0..0x8C0D1EC0) ------------ */

/* 0x8C0CEAA0: invulnerability shield end callback (clears flag and stops shield SFX) */
static void magic_shield_end(kr_ctx *c, uint32_t data) {
    ENTER(0x8c0ceaa0u);
    FRAME(8);
    uint32_t car = *VIEW(uint32_t, data + 0x38u);
    *EDIT(int16_t, car + 0x88u) = 0;
    if (*VIEW(int32_t, car + 4u) != -1) {
        c->r[4] = *VIEW(uint32_t, B7_MAGIC_SHIELD_SND_ADDR);
        CALL(0x8C0D6400u);
    }
}
PORT(8c0ceaa0) { magic_shield_end(c, c->r[5]); }

/* Forward declarations for Powerup & Multi-spline helpers */
static void powerup_init(kr_ctx *c, uint32_t inst);
static void powerup_update(kr_ctx *c, uint32_t inst);
static void powerup_pickup(kr_ctx *c, uint32_t inst, uint32_t other);
static void powerup_collide_world(kr_ctx *c, uint32_t inst, uint32_t col);
static int32_t powerup_give_item(kr_ctx *c, uint32_t car, int32_t item_id);
static int32_t powerup_roll_item(kr_ctx *c, uint32_t car, uint32_t slot);
static void fairy_update(kr_ctx *c, uint32_t inst);
static void powerup_burst_sparks(kr_ctx *c, uint32_t inst);
static void fx_spawn_spark_burst(kr_ctx *c, uint32_t inst, int32_t count, uint32_t obj,
                                 int32_t spread, int32_t scale, int32_t z_off);
static uint32_t magic_gate_wave_check(kr_ctx *c, uint32_t car, uint32_t record);
static void mspl_apply_local_rot(kr_ctx *c, uint32_t inst);
static void mspl_apply_local_pos(kr_ctx *c, uint32_t inst, uint32_t pos);
static uint32_t mspl_find(kr_ctx *c, uint32_t inst, uint32_t out_parent, uint32_t out_model);
static uint32_t mspl_get_state(kr_ctx *c, uint32_t inst, uint32_t is_parent, uint32_t is_model);
static int16_t mspl_get_duration(kr_ctx *c, uint32_t inst);

/* 0x8C0CEAE0: SCRIPT_Powerup collectible (magic, coin, fairy, trophy) dispatcher */
static uint32_t script_powerup(kr_ctx *c, uint32_t inst, uint32_t gt, int32_t msg, uint32_t arg) {
    ENTER(0x8c0ceae0u);
    FRAME(48);
    if ((uint16_t)(*VIEW(int16_t, gt + 0x18100u) - 13) <= 3u) {
        if (inst != 0u) {
            *EDIT(int16_t, inst + 0x64u) = (int16_t)(*VIEW(int16_t, inst + 0x64u) + 16);
        }
        return 0u;
    }

    if (msg == 10 || msg == 11) {
        uint32_t cfg = *VIEW(uint32_t, B7_OBJ_POWERUP_CFG_ADDR);
        if (cfg != 0u) {
            c->r[4] = B7_POWERUP_WEIGHTS_ADDR;
            c->r[5] = *VIEW(uint32_t, *VIEW(uint32_t, cfg + 0x20u) + 8u);
            c->r[6] = 43u;
            CALL(B7_LIB_MOVSTRSI12_I4);
        }
        *EDIT(uint32_t, B7_POWERUP_CNT5_ADDR) = 0u;
        *EDIT(uint32_t, B7_POWERUP_CNT1_ADDR) = 0u;
        return 1u;
    }

    switch (msg) {
    case 1:
        powerup_init(c, inst);
        return 1u;
    case 2:
        powerup_update(c, inst);
        return 1u;
    case 4: {
        uint32_t obj = *VIEW(uint32_t, inst + 0x1Cu);
        if ((*VIEW(uint32_t, obj) & 0x400000u) != 0u) {
            c->r[4] = *VIEW(uint32_t, obj + 0x2Cu);
            c->r[5] = inst + 64u;
            CALL(0x8C0D7040u);
        }
        return 1u;
    }
    case 12: {
        uint32_t tag = *VIEW(uint32_t, *VIEW(uint32_t, arg) + 0x20u);
        uint32_t seg = IN_FRAME(12);
        uint32_t t1 = IN_FRAME(8);
        uint32_t t2 = IN_FRAME(0);
        c->r[4] = arg + 16u; c->r[5] = seg; c->r[6] = t1; c->r[7] = t2;
        CALL(0x8C0A4D40u);
        *EDIT(int16_t, arg + 0x2Eu) = (int16_t)c->r[0];
        *EDIT(int16_t, arg + 0x2Cu) = *VIEW(int16_t, seg);

        uint32_t is_magic = 0u, is_coin = 0u;
        if (b7_tag_eq8(c, tag, 0x8C11C97Cu)) { /* "magic___" */
            is_magic = 1u;
        } else if (b7_tag_eq8(c, tag, 0x8C11C988u)) { /* "coin____" */
            is_coin = 1u;
        }

        ON_STACK(4) {
            *EDIT(uint32_t, c->r[15]) = is_magic;
            c->r[4] = (uint32_t)(int32_t)*VIEW(int16_t, arg + 0x2Cu);
            c->r[5] = (uint32_t)(int32_t)*VIEW(int16_t, arg + 0x2Eu);
            c->r[6] = 0u;
            c->r[7] = is_coin;
            CALL(0x8C0A4FC0u);
        }

        uint32_t coin_tag = b7_tag_eq8(c, tag, 0x8C11C988u) ? 1u : 0u;
        int hide = 0;
        CALL(0x8C08CDE0u);
        if (c->r[0] != 0u && *VIEW(uint32_t, B7_OBJ_COIN_DEF_ADDR) != *VIEW(uint32_t, arg) && coin_tag == 0u) {
            hide = 1;
        }
        if (!hide) {
            CALL(0x8C08CDE0u);
            if (c->r[0] == 0u && *VIEW(uint32_t, B7_OBJ_COIN_DEF_ADDR) == *VIEW(uint32_t, arg)) {
                hide = 1;
            }
        }
        if (!hide) {
            uint32_t gt_cur = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
            if ((uint16_t)(*VIEW(int16_t, gt_cur + 0x18100u) - 10) <= 2u) {
                CALL(0x8C089640u);
                if (c->r[0] == 1u && coin_tag == 0u) hide = 1;
            }
        }
        if (!hide) {
            CALL(0x8C0889E0u);
            if (c->r[0] != 0u) {
                CALL(0x8C0889E0u);
                if (*VIEW(uint32_t, c->r[0] + 0x288u) == 3u && coin_tag == 0u) hide = 1;
            }
        }
        if (hide) {
            *EDIT(uint32_t, arg + 0x18u) = *VIEW(uint32_t, arg + 0x18u) | 16u;
        }
        return 1u;
    }
    case 17:
        powerup_collide_world(c, inst, arg);
        return 1u;
    case 2003:
        if (arg == 0u) return 0u;
        powerup_pickup(c, inst, arg);
        return 1u;
    default:
        return 0u;
    }
}
PORT(8c0ceae0) { c->r[0] = script_powerup(c, c->r[4], c->r[5], (int32_t)c->r[6], c->r[7]); }

/* 0x8C0CEE40: initialize a Powerup collectible instance */
static void powerup_init(kr_ctx *c, uint32_t inst) {
    ENTER(0x8c0cee40u);
    FRAME(28);
    uint32_t data = inst + 268u;
    uint32_t extra = *VIEW(uint32_t, inst + 0x24u);
    if (extra == 0u) CALL(B7_FN_GAMEPAD_CLEAR);

    *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) | 0x8000u;
    *EDIT(uint32_t, data + 0u) = 0u;
    *EDIT(int16_t, data + 4u) = 0;
    if (*VIEW(int32_t, extra + 8u) <= 0) *EDIT(int32_t, extra + 8u) = 120;

    if (b7_tag_eq8(c, extra, 0x8C11C97Cu)) { /* "magic___" */
        *EDIT(int16_t, data + 6u) = 4;
        *EDIT(uint32_t, data + 0x18u) = 0u;
    } else if (b7_tag_eq8(c, extra, 0x8C11C988u)) { /* "coin____" */
        *EDIT(int16_t, data + 6u) = 3;
        *EDIT(uint32_t, data + 0x18u) = 1u;
    } else if (b7_tag_eq8(c, extra, 0x8C11C994u)) { /* "fairy___" */
        *EDIT(uint32_t, data + 0x18u) = 3u;
        *EDIT(uint32_t, data + 0x1Cu) = 0u;
        *EDIT(int32_t, data + 0x30u) = -1;
        *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) | 0x4C00u;
    } else if (b7_tag_eq8(c, extra, 0x8C11C9A0u)) { /* "trophy__" */
        *EDIT(uint32_t, data + 0x18u) = 2u;
    }

    if (*VIEW(uint32_t, data + 0x18u) != 3u) {
        *EDIT(uint32_t, data + 0x24u) = 0u;
        c->r[4] = inst + 88u; c->r[5] = data + 28u; c->r[6] = IN_FRAME(0); c->r[7] = data + 76u;
        CALL(0x8C0A4D40u);
        *EDIT(uint32_t, data + 0x20u) = c->r[0];
    }

    if (*VIEW(uint32_t, inst + 0x2Cu) != 0u) {
        *EDIT(uint32_t, data + 0u) = 4u;
        *EDIT(int16_t, data + 4u) = -1;
        *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) & ~0x8000u;
    }
}
PORT(8c0cee40) { powerup_init(c, c->r[4]); }

/* 0x8C0CEFA0: per-frame Powerup state machine (idle, sparkle burst, cooldown, respawn, dropped bounce) */
static void powerup_update(kr_ctx *c, uint32_t inst) {
    ENTER(0x8c0cefa0u);
    FRAME(64);
    uint32_t data = inst + 268u;
    uint32_t extra = *VIEW(uint32_t, inst + 0x24u);
    uint32_t state = *VIEW(uint32_t, data);

    switch (state) {
    case 0u: {
        uint32_t ptype = *VIEW(uint32_t, data + 0x18u);
        if (ptype == 3u) {
            fairy_update(c, inst);
        } else if (ptype == 2u) {
            int16_t yaw = (int16_t)(*VIEW(int16_t, inst + 0x64u) + 128);
            *EDIT(int16_t, inst + 0x64u) = yaw;
            int16_t wob = (int16_t)((b7_rsin(c, yaw) << 7) >> 12);
            *EDIT(int16_t, inst + 0x60u) = wob;
            *EDIT(int16_t, inst + 0x62u) = wob;
        } else {
            c->r[4] = inst;
            c->r[5] = data + 28u;
            c->r[6] = 32u;
            c->r[7] = (uint32_t)(int32_t)*VIEW(int16_t, data + 6u);
            CALL(0x8C0A2C60u);
        }
        int16_t t = *VIEW(int16_t, data + 4u);
        if (t != 0) {
            t = (int16_t)(t - 1);
            *EDIT(int16_t, data + 4u) = t;
            if (t == 0) {
                *EDIT(uint32_t, data + 0u) = 1u;
                *EDIT(int16_t, data + 4u) = -1;
            }
        }
        return;
    }

    case 1u: {
        if (*VIEW(int16_t, data + 4u) < 0) {
            *EDIT(int16_t, data + 4u) = 16;
            *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) | 2048u;
        }
        int16_t ox = *VIEW(int16_t, inst + 0x58u);
        int16_t oy = *VIEW(int16_t, inst + 0x5Au);
        int16_t oz = *VIEW(int16_t, inst + 0x5Cu);
        *EDIT(int16_t, inst + 0x58u) = (int16_t)((ox - 16) + (b7_rand(c) % 32));
        *EDIT(int16_t, inst + 0x5Au) = (int16_t)((oy - 16) + (b7_rand(c) % 32));
        *EDIT(int16_t, inst + 0x5Cu) = (int16_t)((oz + 64) + (b7_rand(c) % 64));
        fx_spawn_spark(c, inst, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR), 0u);
        *EDIT(int16_t, inst + 0x58u) = ox;
        *EDIT(int16_t, inst + 0x5Au) = oy;
        *EDIT(int16_t, inst + 0x5Cu) = oz;

        int16_t rem = (int16_t)(*VIEW(int16_t, data + 4u) - 1);
        *EDIT(int16_t, data + 4u) = rem;
        if (rem == 0) {
            *EDIT(uint32_t, data + 0u) = 2u;
            *EDIT(int16_t, data + 4u) = *VIEW(int16_t, extra + 8u);
            *EDIT(int16_t, inst + 0x6Cu) = 0x1000;
            *EDIT(int16_t, inst + 0x6Au) = 0x1000;
            *EDIT(int16_t, inst + 0x68u) = 0x1000;
        }
        return;
    }

    case 2u: {
        int16_t rem = *VIEW(int16_t, data + 4u);
        if (rem > 0) {
            rem = (int16_t)(rem - 1);
            *EDIT(int16_t, data + 4u) = rem;
            if (rem == 0) {
                *EDIT(uint32_t, data + 0u) = 3u;
                *EDIT(int16_t, data + 4u) = 16;
                *EDIT(int16_t, inst + 0x6Cu) = 0;
                *EDIT(int16_t, inst + 0x6Au) = 0;
                *EDIT(int16_t, inst + 0x68u) = 0;
                *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) & ~2048u;
            }
        }
        return;
    }

    case 3u: {
        int16_t rem = (int16_t)(*VIEW(int16_t, data + 4u) - 1);
        *EDIT(int16_t, data + 4u) = rem;
        if (rem == 0) {
            *EDIT(uint32_t, data + 0u) = 0u;
            *EDIT(int16_t, data + 4u) = 0;
            *EDIT(int16_t, inst + 0x6Cu) = 0x1000;
            *EDIT(int16_t, inst + 0x6Au) = 0x1000;
            *EDIT(int16_t, inst + 0x68u) = 0x1000;
            return;
        }
        if (*VIEW(int16_t, inst + 0x68u) <= 4095) {
            *EDIT(int16_t, inst + 0x68u) = (int16_t)(*VIEW(int16_t, inst + 0x68u) + 256);
            *EDIT(int16_t, inst + 0x6Au) = (int16_t)(*VIEW(int16_t, inst + 0x6Au) + 256);
            *EDIT(int16_t, inst + 0x6Cu) = (int16_t)(*VIEW(int16_t, inst + 0x6Cu) + 256);
        } else {
            SPEND(8);
        }
        return;
    }

    case 4u: {
        if (*VIEW(int16_t, data + 4u) < 0) {
            *EDIT(int16_t, data + 4u) = 1;
            int32_t vx = (b7_rand(c) % 8) + 8;
            if ((vx & 1) != 0) vx = -vx;
            int32_t vy = (b7_rand(c) % 8) + 8;
            if ((vy & 1) != 0) vy = -vy;
            *EDIT(int32_t, data + 0x08u) = vx << 12;
            *EDIT(int32_t, data + 0x0Cu) = vy << 12;
            *EDIT(int32_t, data + 0x10u) = 0x32000;
            *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) | 1024u;
            *EDIT(uint32_t, data + 0x14u) = 0u;
        }
        *EDIT(int16_t, inst + 0x58u) = (int16_t)(((*VIEW(int32_t, data + 0x08u) + 2048) >> 12) + *VIEW(int16_t, inst + 0x58u));
        *EDIT(int16_t, inst + 0x5Au) = (int16_t)(((*VIEW(int32_t, data + 0x0Cu) + 2048) >> 12) + *VIEW(int16_t, inst + 0x5Au));
        *EDIT(int16_t, inst + 0x5Cu) = (int16_t)(((*VIEW(int32_t, data + 0x10u) + 2048) >> 12) + *VIEW(int16_t, inst + 0x5Cu));
        *EDIT(int32_t, data + 0x10u) = *VIEW(int32_t, data + 0x10u) - 20480;
        return;
    }

    default:
        return;
    }
}
PORT(8c0cefa0) { powerup_update(c, c->r[4]); }

/* 0x8C0CF7A0: give a Magic item to the car owning an instance */
static int32_t powerup_give_item_inst(kr_ctx *c, uint32_t inst, int32_t item_id) {
    ENTER(0x8c0cf7a0u);
    FRAME(12);
    c->r[4] = inst;
    CALL(0x8C0ADB60u);
    if (c->r[0] == 0u) return -1;
    return powerup_give_item(c, c->r[0], item_id);
}
PORT(8c0cf7a0) { c->r[0] = (uint32_t)powerup_give_item_inst(c, c->r[4], (int32_t)c->r[5]); }

/* 0x8C0CF7E0: assign a random or specific Magic item into a car's backpack */
static int32_t powerup_give_item(kr_ctx *c, uint32_t car, int32_t item_id) {
    ENTER(0x8c0cf7e0u);
    FRAME(32);
    uint32_t bp = *VIEW(uint32_t, car + 0x100u);
    if (*VIEW(uint32_t, bp + 8u) != 0u) return -1;

    c->r[4] = 48u;
    c->r[5] = 0u;
    CALL(0x8C06F0C0u);
    uint32_t slot = c->r[0];
    if (slot == 0u || bp == 0u) CALL(B7_FN_GAMEPAD_CLEAR);

    if (item_id == -1) {
        item_id = powerup_roll_item(c, car, slot);
    } else {
        if ((uint32_t)(item_id - 1) > 5u) CALL(B7_FN_GAMEPAD_CLEAR);
        *EDIT(uint32_t, slot + 8u) = *VIEW(uint32_t, B7_MAGIC_NAME_TABLE_ADDR + ((uint32_t)item_id << 3));
        *EDIT(uint32_t, slot + 0x0Cu) = *VIEW(uint32_t, B7_MAGIC_NAME_TABLE_ADDR + ((uint32_t)item_id << 3) + 4u);
    }

    if (item_id == 1) {
        *EDIT(uint32_t, B7_POWERUP_CNT1_ADDR) = *VIEW(uint32_t, B7_POWERUP_CNT1_ADDR) + 1u;
    } else if (item_id == 5) {
        *EDIT(uint32_t, B7_POWERUP_CNT5_ADDR) = *VIEW(uint32_t, B7_POWERUP_CNT5_ADDR) + 1u;
    }

    c->r[4] = slot + 8u;
    CALL(B7_FN_OBTABLE_FIND_OBJECT);
    uint32_t obj = c->r[0];
    *EDIT(uint32_t, slot + 0x10u) = obj;
    if (obj == 0u) CALL(B7_FN_GAMEPAD_CLEAR);
    if (*VIEW(uint32_t, slot + 0x10u) == 0u) {
        ON_STACK(8) {
            uint32_t *sp = EDIT(uint32_t, c->r[15]);
            sp[0] = 0x8C11C9ACu; /* "no object %s\n" */
            sp[1] = slot + 8u;
            CALL(B7_LIB_PRINTF);
        }
    }

    c->r[4] = bp; c->r[5] = slot; c->r[6] = 1u;
    CALL(0x8C06EF20u);
    c->r[4] = *VIEW(uint32_t, car + 0u); c->r[5] = (uint32_t)item_id;
    CALL(0x8C0899E0u);
    *EDIT(int16_t, slot + 0x1Au) = 1;

    uint32_t cb = *VIEW(uint32_t, *VIEW(uint32_t, slot + 0x10u) + 0x34u);
    if (cb != 0u) {
        c->r[4] = *VIEW(uint32_t, car + 8u);
        c->r[5] = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        c->r[6] = 2010u;
        c->r[7] = slot;
        CALL(cb);
    }

    c->r[4] = car; c->r[5] = 1u;
    CALL(0x8C0A34C0u);
    int16_t aim_spread = 0;
    if (c->r[0] == 0u) {
        uint32_t rstate = B7_RACER_STATE_BASE_ADDR + (uint32_t)(*VIEW(int32_t, car) * 332);
        aim_spread = (int16_t)(0x1000 - *VIEW(int16_t, rstate + 0x52u));
    }
    *EDIT(int16_t, slot + 0x24u) = aim_spread;
    return item_id;
}
PORT(8c0cf7e0) { c->r[0] = (uint32_t)powerup_give_item(c, c->r[4], (int32_t)c->r[5]); }

/* 0x8C0CF980: collect a Powerup (magic box, coin, trophy, fairy) on car contact */
static void powerup_pickup(kr_ctx *c, uint32_t inst, uint32_t other) {
    ENTER(0x8c0cf980u);
    FRAME(32);
    uint32_t data = inst + 268u;
    uint32_t state = *VIEW(uint32_t, data);
    uint32_t extra = *VIEW(uint32_t, inst + 0x24u);

    if (state == 4u && other == *VIEW(uint32_t, inst + 0x2Cu)) return;
    if (state == 1u) return;
    if (state == 3u && *VIEW(int16_t, inst + 0x68u) <= 2047) return;
    if (state == 2u) {
        *EDIT(int16_t, data + 4u) = *VIEW(int16_t, extra + 8u);
        return;
    }

    c->r[4] = other;
    CALL(0x8C0ADB60u);
    uint32_t car = c->r[0];
    if (car == 0u) {
        *EDIT(uint32_t, inst + 0x14u) = *VIEW(uint32_t, inst + 0x14u) | 0x8000u;
        *EDIT(uint32_t, data + 0u) = 1u;
        *EDIT(int16_t, data + 4u) = -16;
        return;
    }

    uint32_t bp = *VIEW(uint32_t, car + 0x100u);
    if (extra == 0u || bp == 0u) CALL(B7_FN_GAMEPAD_CLEAR);

    uint32_t ptype = *VIEW(uint32_t, data + 0x18u);
    if (ptype == 0u) {
        powerup_give_item(c, car, -1);
    } else if (ptype == 1u) {
        int destroy = 0;
        if (*VIEW(uint32_t, inst + 0x2Cu) != 0u) {
            destroy = 1;
        } else {
            uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
            if ((uint16_t)(*VIEW(int16_t, gt + 0x18100u) - 10) <= 2u) {
                CALL(0x8C089640u);
                if (c->r[0] == 1u) destroy = 1;
            }
        }
        if (destroy) {
            powerup_burst_sparks(c, inst);
            c->r[4] = inst;
            CALL(0x8C088340u);
        }
        c->r[4] = car;
        CALL(0x8C0ABFA0u);
    } else if (ptype == 2u || ptype == 3u) {
        uint32_t obj = *VIEW(uint32_t, inst + 0x1Cu);
        c->r[4] = bp; c->r[5] = *VIEW(uint32_t, obj + 0x28u);
        CALL(0x8C06EC40u);
        uint32_t slot = c->r[0];
        if (slot != 0u) {
            *EDIT(int16_t, slot + 0x1Au) = (int16_t)(*VIEW(int16_t, slot + 0x1Au) + 1);
        } else {
            c->r[4] = 48u;
            c->r[5] = 0u;
            CALL(0x8C06F0C0u);
            slot = c->r[0];
            if (slot == 0u) CALL(B7_FN_GAMEPAD_CLEAR);
            obj = *VIEW(uint32_t, inst + 0x1Cu);
            *EDIT(uint32_t, slot + 0x10u) = obj;
            uint32_t name = *VIEW(uint32_t, obj + 0x28u);
            *EDIT(uint32_t, slot + 8u) = *VIEW(uint32_t, name + 0u);
            *EDIT(uint32_t, slot + 0x0Cu) = *VIEW(uint32_t, name + 4u);
            *EDIT(int16_t, slot + 0x1Au) = 1;
            c->r[4] = bp; c->r[5] = slot; c->r[6] = 3u;
            CALL(0x8C06EF20u);
        }

        uint32_t cb = *VIEW(uint32_t, *VIEW(uint32_t, slot + 0x10u) + 0x34u);
        if (cb != 0u) {
            c->r[4] = *VIEW(uint32_t, car + 8u);
            c->r[5] = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
            c->r[6] = 2010u;
            c->r[7] = slot;
            CALL(cb);
        }

        if (*VIEW(uint32_t, data + 0x18u) == 2u) {
            c->r[4] = *VIEW(uint32_t, car + 0u);
            c->r[5] = (uint32_t)(int32_t)*VIEW(int16_t, slot + 0x1Au);
            CALL(0x8C08BCA0u);
            powerup_burst_sparks(c, inst);
            c->r[4] = inst;
            CALL(0x8C088340u);
        } else if (*VIEW(uint32_t, data + 0x18u) == 3u) {
            if (*VIEW(int32_t, car + 4u) < 0) return;
            CALL(0x8C08BD20u);
            powerup_burst_sparks(c, inst);
            c->r[4] = inst;
            CALL(0x8C088340u);
        }
    } else {
        CALL(0x8C085B80u);
        return;
    }

    if (*VIEW(uint32_t, data + 0x18u) != 1u) {
        c->r[4] = *VIEW(uint32_t, car + 0u);
        c->r[5] = *VIEW(uint32_t, car + 8u);
        CALL(0x8C08D140u);
    }
    *EDIT(uint32_t, inst + 0x14u) = *VIEW(uint32_t, inst + 0x14u) | 0x8000u;
    *EDIT(uint32_t, data + 0u) = 1u;
    *EDIT(int16_t, data + 4u) = -16;
}
PORT(8c0cf980) { powerup_pickup(c, c->r[4], c->r[5]); }

/* 0x8C0CFC60: roll a weighted random Magic item based on racer standing and player count */
static int32_t powerup_roll_item(kr_ctx *c, uint32_t car, uint32_t slot) {
    ENTER(0x8c0cfc60u);
    FRAME(44);
    int32_t rank = *VIEW(int32_t, car + 0xDCu);
    CALL(0x8C089640u);
    int32_t mode = (int32_t)c->r[0];
    int32_t col = rank - 1;
    if (mode == 2) col += 6;
    else if (mode > 2) col = rank + 2;

    uint32_t wptr = B7_POWERUP_WEIGHT_TOP_ADDR + ((uint32_t)col << 2);
    int32_t best_id = 2;
    int32_t best_score = -1;

    for (int32_t id = 6; id >= 0; id--) {
        int32_t base_w = *VIEW(int32_t, wptr);
        int32_t score = (b7_rand(c) % 128) + base_w;
        if (id == 1 && *VIEW(uint32_t, B7_POWERUP_CNT1_ADDR) == 10u) score = 0;
        if (id == 5 && *VIEW(uint32_t, B7_POWERUP_CNT5_ADDR) == 2u) score = 0;
        if (id == 5) {
            if (magic_gate_wave_check(c, car, 0u) == 0u) score = 0;
        }
        if (base_w > 0) {
            if (score > best_score || (score == best_score && (b7_rand(c) & 1) != 0)) {
                best_id = id;
                best_score = score;
            }
        }
        wptr -= 32u;
        if (id > 0) SPEND(69);
    }

    if ((uint32_t)best_id > 7u) CALL(B7_FN_GAMEPAD_CLEAR);
    *EDIT(uint32_t, slot + 8u) = *VIEW(uint32_t, B7_MAGIC_NAME_TABLE_ADDR + ((uint32_t)best_id << 3));
    *EDIT(uint32_t, slot + 0x0Cu) = *VIEW(uint32_t, B7_MAGIC_NAME_TABLE_ADDR + ((uint32_t)best_id << 3) + 4u);
    return best_id;
}
PORT(8c0cfc60) { c->r[0] = (uint32_t)powerup_roll_item(c, c->r[4], c->r[5]); }

/* 0x8C0CFDC0: look up an 8-byte Magic name in g_190E18[8], returning index 0..7 or -1 */
static int32_t powerup_find_magic_kind(kr_ctx *c, uint32_t name_ptr) {
    ENTER(0x8c0cfdc0u);
    uint32_t w0 = *VIEW(uint32_t, name_ptr + 0u);
    uint32_t w1 = *VIEW(uint32_t, name_ptr + 4u);
    for (int32_t i = 7; i >= 0; i--) {
        uint32_t entry = B7_MAGIC_NAME_TABLE_ADDR + ((uint32_t)i << 3);
        if (w0 == *VIEW(uint32_t, entry + 0u) && w1 == *VIEW(uint32_t, entry + 4u)) {
            return i;
        }
        if (i > 0) SPEND(12);
    }
    return -1;
}
PORT(8c0cfdc0) { c->r[0] = (uint32_t)powerup_find_magic_kind(c, c->r[4]); }

/* 0x8C0CFE00: dropped coin bounce physics on world collision */
static void powerup_collide_world(kr_ctx *c, uint32_t inst, uint32_t col) {
    ENTER(0x8c0cfe00u);
    FRAME(56);
    int16_t nx = *VIEW(int16_t, col + 0x4Cu);
    int16_t ny = *VIEW(int16_t, col + 0x4Eu);
    int16_t nz = *VIEW(int16_t, col + 0x50u);
    uint32_t data = inst + 268u;
    int16_t vx = (int16_t)(*VIEW(int32_t, data + 0x08u) >> 12);
    int16_t vy = (int16_t)(*VIEW(int32_t, data + 0x0Cu) >> 12);
    int16_t vz = (int16_t)(*VIEW(int32_t, data + 0x10u) >> 12);

    int32_t vn = ((int32_t)nx * vx + (int32_t)ny * vy + (int32_t)nz * vz) >> 12;
    int32_t pen = *VIEW(int32_t, col + 0x44u);
    int16_t px = (int16_t)((nx * pen + 2048) >> 12);
    int16_t py = (int16_t)((ny * pen + 2048) >> 12);
    int16_t pz = (int16_t)((nz * pen + 2048) >> 12);
    *EDIT(int16_t, col + 0x54u) = px;
    *EDIT(int16_t, col + 0x56u) = py;
    *EDIT(int16_t, col + 0x58u) = pz;

    if (vn < 0) {
        int32_t nvx = *VIEW(int32_t, data + 0x08u) - nx * vn;
        int32_t nvy = *VIEW(int32_t, data + 0x0Cu) - ny * vn;
        int32_t nz_vn = nz * vn;
        int32_t nvz = *VIEW(int32_t, data + 0x10u) - (nz_vn * 3) / 2;
        nvx = nvx / 2;
        nvy = nvy / 2;
        *EDIT(int32_t, data + 0x08u) = nvx;
        *EDIT(int32_t, data + 0x0Cu) = nvy;
        *EDIT(int32_t, data + 0x10u) = nvz;

        if (nz <= 2999) {
            *EDIT(int32_t, data + 0x08u) = nvx + ((int32_t)nx << 5);
            *EDIT(int32_t, data + 0x0Cu) = nvy + ((int32_t)ny << 5);
            *EDIT(int32_t, data + 0x10u) = nvz + ((int32_t)nz << 5);
        } else {
            int32_t bounces = *VIEW(int32_t, data + 0x14u);
            *EDIT(int32_t, data + 0x14u) = bounces + 1;
            if (bounces > 2) {
                *EDIT(uint32_t, data + 0u) = 0u;
                *EDIT(int16_t, data + 4u) = 128;
                *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) | 0x8000u;
            }
        }
    }

    *EDIT(int16_t, inst + 0x58u) = (int16_t)(*VIEW(int16_t, inst + 0x58u) + px);
    *EDIT(int16_t, inst + 0x5Au) = (int16_t)(*VIEW(int16_t, inst + 0x5Au) + py);
    *EDIT(int16_t, inst + 0x5Cu) = (int16_t)(*VIEW(int16_t, inst + 0x5Cu) + pz);
    c->r[4] = inst; c->r[5] = col + 84u;
    CALL(0x8C0BF080u);
}
PORT(8c0cfe00) { powerup_collide_world(c, c->r[4], c->r[5]); }

/* 0x8C0CFFC0: fairy collectible flight wanderer update */
static void fairy_update(kr_ctx *c, uint32_t inst) {
    ENTER(0x8c0cffc0u);
    FRAME(64);
    if ((*VIEW(uint32_t, inst + 0x10u) & 512u) == 0u) return;

    uint32_t data = inst + 268u;
    uint32_t fstate = *VIEW(uint32_t, data + 0x1Cu);
    if (fstate == 0u) {
        if (*VIEW(int32_t, data + 0x30u) == -1) {
            int32_t r = b7_rand(c);
            CALL(0x8C0889E0u);
            int32_t max_t = *VIEW(int16_t, c->r[0] + 0x434u);
            *EDIT(int32_t, data + 0x30u) = r - b7_sdiv(c, r, max_t) * max_t;
        }
        CALL(0x8C089780u);
        if ((int32_t)c->r[0] < *VIEW(int32_t, data + 0x30u)) {
            SPEND(49);
        } else {
            *EDIT(uint32_t, data + 0x1Cu) = 1u;
            int32_t ang = b7_rand(c) % 4096;
            int16_t ix = *VIEW(int16_t, inst + 0x58u);
            int16_t iy = *VIEW(int16_t, inst + 0x5Au);
            int16_t iz = *VIEW(int16_t, inst + 0x5Cu);
            *EDIT(int16_t, data + 0x20u) = ix;
            *EDIT(int16_t, data + 0x22u) = iy;
            *EDIT(int16_t, data + 0x24u) = iz;
            *EDIT(int16_t, data + 0x28u) = (int16_t)(ix + ((b7_rsin(c, ang) * 768) >> 12));
            *EDIT(int16_t, data + 0x2Au) = (int16_t)(iy + ((b7_rcos(c, ang) * 768) >> 12));
            *EDIT(int16_t, data + 0x2Cu) = iz;
            *EDIT(int32_t, data + 0x10u) = 0x20000;
            *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) & ~0x4800u;
        }
    } else if (fstate == 1u) {
        int16_t dx = (int16_t)(*VIEW(int16_t, data + 0x28u) - *VIEW(int16_t, inst + 0x58u));
        int16_t dy = (int16_t)(*VIEW(int16_t, data + 0x2Au) - *VIEW(int16_t, inst + 0x5Au));
        int16_t dz = (int16_t)(*VIEW(int16_t, data + 0x2Cu) - *VIEW(int16_t, inst + 0x5Cu));

        int32_t vx = *VIEW(int32_t, data + 0x08u) + ((int32_t)dx << 7);
        int32_t vy = *VIEW(int32_t, data + 0x0Cu) + ((int32_t)dy << 7);
        int32_t vz = *VIEW(int32_t, data + 0x10u) + ((int32_t)dz << 5);
        if (vx < -0x10000) vx = -0x10000; else if (vx > 0x10000) vx = 0x10000;
        if (vy < -0x10000) vy = -0x10000; else if (vy > 0x10000) vy = 0x10000;
        if (vz < -0x4000)  vz = -0x4000;  else if (vz > 0x4000)  vz = 0x4000;
        *EDIT(int32_t, data + 0x08u) = vx;
        *EDIT(int32_t, data + 0x0Cu) = vy;
        *EDIT(int32_t, data + 0x10u) = vz;

        if ((int32_t)dx * dx + (int32_t)dy * dy + (int32_t)dz * dz <= 0x10000) {
            int32_t ang = b7_rand(c) % 4096;
            *EDIT(int16_t, data + 0x28u) = (int16_t)(*VIEW(int16_t, data + 0x20u) + ((b7_rsin(c, ang) * 768) >> 12));
            *EDIT(int16_t, data + 0x2Au) = (int16_t)(*VIEW(int16_t, data + 0x22u) + ((b7_rcos(c, ang) * 768) >> 12));
            *EDIT(int16_t, data + 0x2Cu) = *VIEW(int16_t, data + 0x24u);
        }
        fx_spawn_spark(c, inst, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR), 0u);
    }

    *EDIT(int16_t, inst + 0x58u) = (int16_t)(((*VIEW(int32_t, data + 0x08u) + 2048) >> 12) + *VIEW(int16_t, inst + 0x58u));
    *EDIT(int16_t, inst + 0x5Au) = (int16_t)(((*VIEW(int32_t, data + 0x0Cu) + 2048) >> 12) + *VIEW(int16_t, inst + 0x5Au));
    *EDIT(int16_t, inst + 0x5Cu) = (int16_t)(((*VIEW(int32_t, data + 0x10u) + 2048) >> 12) + *VIEW(int16_t, inst + 0x5Cu));
}
PORT(8c0cffc0) { fairy_update(c, c->r[4]); }

/* 0x8C0D0CA0: emit a 12-spark pickup burst around an instance */
static void powerup_burst_sparks(kr_ctx *c, uint32_t inst) {
    ENTER(0x8c0d0ca0u);
    FRAME(8);
    ON_STACK(8) {
        uint32_t *sp = EDIT(uint32_t, c->r[15]);
        sp[0] = 0x1000u;
        sp[1] = 0u;
        fx_spawn_spark_burst(c, inst, 12, 0u, 28, 0x1000, 0);
    }
}
PORT(8c0d0ca0) { powerup_burst_sparks(c, c->r[4]); }

/* 0x8C0D0CE0: decrement active Magic item count for type 1 or 5 */
static void powerup_release_magic_count(kr_ctx *c, int32_t kind) {
    ENTER(0x8c0d0ce0u);
    if (kind == 5) {
        uint32_t n = *VIEW(uint32_t, B7_POWERUP_CNT5_ADDR);
        if (n != 0u) *EDIT(uint32_t, B7_POWERUP_CNT5_ADDR) = n - 1u;
    } else if (kind == 1) {
        uint32_t n = *VIEW(uint32_t, B7_POWERUP_CNT1_ADDR);
        if (n != 0u) *EDIT(uint32_t, B7_POWERUP_CNT1_ADDR) = n - 1u;
    }
}
PORT(8c0d0ce0) { powerup_release_magic_count(c, (int32_t)c->r[4]); }

/* 0x8C0D0D20: FX spark update callback following an attached instance transform */
static uint32_t fx_spark_attached_update(kr_ctx *c, uint32_t fx, uint32_t gt) {
    ENTER(0x8c0d0d20u);
    FRAME(12);
    uint32_t owner = *VIEW(uint32_t, fx + 0x5Cu);
    uint32_t mat = *VIEW(uint32_t, owner + 0x30u);
    if (mat != 0u) {
        uint32_t mhdr = *VIEW(uint32_t, fx + 0x14u);
        *EDIT(uint32_t, mhdr + 0x20u) = *VIEW(uint32_t, mat + 0x14u);
        *EDIT(uint32_t, mhdr + 0x24u) = *VIEW(uint32_t, *VIEW(uint32_t, *VIEW(uint32_t, fx + 0x5Cu) + 0x30u) + 0x18u);
        *EDIT(uint32_t, mhdr + 0x28u) = *VIEW(uint32_t, *VIEW(uint32_t, *VIEW(uint32_t, fx + 0x5Cu) + 0x30u) + 0x1Cu);
    }
    fx_spark_update(c, fx, gt);
    c->r[4] = fx;
    CALL(0x8C081780u);
    return c->r[0];
}
PORT(8c0d0d20) { c->r[0] = fx_spark_attached_update(c, c->r[4], c->r[5]); }

/* 0x8C0D0D80: spawn a burst of scaled spark particles with randomized velocity */
static void fx_spawn_spark_burst(kr_ctx *c, uint32_t inst, int32_t count, uint32_t obj,
                                 int32_t spread, int32_t scale, int32_t z_off) {
    ENTER(0x8c0d0d80u);
    FRAME(48);
    int32_t rem = count - 1;
    if (rem == -1) return;
    int32_t half = spread / 2;

    for (;;) {
        uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
        uint32_t parity = *VIEW(uint32_t, gt + 0x17DC4u) & 1u;
        if (parity != 0u) {
            *EDIT(uint32_t, gt + 0x17DC4u) = *VIEW(uint32_t, gt + 0x17DC4u) - 1u;
        }
        uint32_t fx = fx_spawn_spark(c, inst, gt, obj);
        if (parity != 0u) {
            gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
            *EDIT(uint32_t, gt + 0x17DC4u) = *VIEW(uint32_t, gt + 0x17DC4u) + 1u;
        }
        if (fx != 0u) {
            *EDIT(int16_t, fx + 0x20u) = (int16_t)(*VIEW(int16_t, fx + 0x20u) + z_off);
            *EDIT(uint32_t, fx + 0x10u) = 0x8C0D0D20u;

            int32_t r0 = b7_rand(c);
            int32_t vx = (r0 - b7_sdiv(c, r0, spread) * spread) - half;
            int32_t r1 = b7_rand(c);
            int32_t vy = (r1 - b7_sdiv(c, r1, spread) * spread) - half;
            int32_t r2 = b7_rand(c);
            int32_t vz = (r2 - b7_sdiv(c, r2, spread) * spread) - (half - 4);
            c->r[4] = fx; c->r[5] = (uint32_t)vx; c->r[6] = (uint32_t)vy; c->r[7] = (uint32_t)vz;
            CALL(0x8C081640u);

            for (uint32_t off = 0x24u; off <= 0x40u; off += 4u) {
                *EDIT(int16_t, fx + off) = (int16_t)(((int32_t)*VIEW(int16_t, fx + off) * scale) >> 12);
            }
            *EDIT(uint32_t, fx + 0x5Cu) = inst;
        }
        rem--;
        if (rem == -1) break;
        SPEND(150);
    }
}
PORT(8c0d0d80) {
    int32_t scale = *VIEW(int32_t, c->r[15]);
    int32_t z_off = *VIEW(int32_t, c->r[15] + 4u);
    fx_spawn_spark_burst(c, c->r[4], (int32_t)c->r[5], c->r[6], (int32_t)c->r[7], scale, z_off);
}

/* 0x8C0D0F20: rate-limit AI storm-cloud attacks to once per player lap */
static uint32_t magic_gate_wave_check(kr_ctx *c, uint32_t car, uint32_t record) {
    ENTER(0x8c0d0f20u);
    FRAME(20);
    c->r[4] = 0u;
    CALL(0x8C0ADCC0u);
    uint32_t p0 = c->r[0];
    if (car == 0u) return 0u;

    int32_t pnum = *VIEW(int32_t, car + 4u);
    uint32_t ok = 0u;
    if (pnum >= 0) {
        ok = 1u;
    } else if (p0 != 0u && *VIEW(uint32_t, B7_MAGIC_GATE_WAVE_ADDR) != *VIEW(uint32_t, p0 + 0xD4u)) {
        ok = 1u;
    }

    if (ok != 0u && record != 0u && pnum < 0) {
        *EDIT(uint32_t, B7_MAGIC_GATE_WAVE_ADDR) = *VIEW(uint32_t, p0 + 0xD4u);
    }
    return ok;
}
PORT(8c0d0f20) { c->r[0] = magic_gate_wave_check(c, c->r[4], c->r[5]); }

/* 0x8C0D0FA0: SCRIPT_Skew trivial message handler */
static uint32_t script_skew(kr_ctx *c, uint32_t msg) {
    ENTER(0x8c0d0fa0u);
    return (msg == 2u) ? 1u : 0u;
}
PORT(8c0d0fa0) { c->r[0] = script_skew(c, c->r[6]); }

/* 0x8C0D0FC0: compose instance rotation with intro base orientation via GTE matrix multiply */
static void mspl_apply_local_rot(kr_ctx *c, uint32_t inst) {
    ENTER(0x8c0d0fc0u);
    FRAME(112);
    uint32_t intro = *VIEW(uint32_t, inst + 0x20u);
    if (intro == 0u) return;
    if (*VIEW(uint32_t, intro + 8u) == 0u && *VIEW(int16_t, intro + 0x0Cu) == 0) return;

    uint32_t m_inst = IN_FRAME(0);  /* s_70 */
    uint32_t m_base = IN_FRAME(32); /* s_50 */
    uint32_t euler = IN_FRAME(64);  /* s_30 */

    c->r[4] = inst + 96u; c->r[5] = m_inst;
    CALL(0x8C062800u);
    c->r[4] = intro + 8u; c->r[5] = m_base;
    CALL(0x8C062800u);

    b7_gte_load_mat(c, B7_GTE_RMAT_ADDR, m_base);
    for (uint32_t col = 0u; col < 3u; col++) {
        *EDIT(int16_t, B7_GTE_VEC_ROT_ADDR + 0u) = *VIEW(int16_t, m_inst + (col << 1) + 0u);
        *EDIT(int16_t, B7_GTE_VEC_ROT_ADDR + 2u) = *VIEW(int16_t, m_inst + (col << 1) + 6u);
        *EDIT(int16_t, B7_GTE_VEC_ROT_ADDR + 4u) = *VIEW(int16_t, m_inst + (col << 1) + 12u);
        CALL(0x8C05FF20u);
        *EDIT(int16_t, m_inst + (col << 1) + 0u) = *VIEW(int16_t, B7_GTE_VEC_ROT_ADDR + 0u);
        *EDIT(int16_t, m_inst + (col << 1) + 6u) = *VIEW(int16_t, B7_GTE_VEC_ROT_ADDR + 2u);
        *EDIT(int16_t, m_inst + (col << 1) + 12u) = *VIEW(int16_t, B7_GTE_VEC_ROT_ADDR + 4u);
    }

    c->r[4] = m_inst; c->r[5] = euler; c->r[6] = 21u;
    CALL(0x8C07CA80u);
    *EDIT(int16_t, inst + 0x60u) = *VIEW(int16_t, euler + 0u);
    *EDIT(int16_t, inst + 0x62u) = *VIEW(int16_t, euler + 2u);
    *EDIT(int16_t, inst + 0x64u) = *VIEW(int16_t, euler + 4u);
}
PORT(8c0d0fc0) { mspl_apply_local_rot(c, c->r[4]); }

/* 0x8C0D1160: reset an instance's multi-spline position, rotation, and scale to key 0 */
static void mspl_reset(kr_ctx *c, uint32_t inst, uint32_t state) {
    ENTER(0x8c0d1160u);
    FRAME(44);
    uint32_t euler = IN_FRAME(0);      /* s_2C */
    uint32_t is_parent = IN_FRAME(8);  /* s_24 */
    uint32_t is_model = IN_FRAME(12);  /* s_20 */

    uint32_t mspl = mspl_find(c, inst, is_parent, is_model);
    if (mspl == 0u) return;
    if (state == 0u) {
        state = mspl_get_state(c, inst, *VIEW(uint32_t, is_parent), *VIEW(uint32_t, is_model));
        if (state == 0u) return;
    }

    uint32_t spl_pos = *VIEW(uint32_t, mspl + 0u);
    uint32_t spl_rot = *VIEW(uint32_t, mspl + 4u);
    uint32_t spl_scl = *VIEW(uint32_t, mspl + 8u);

    if (spl_rot != 0u) {
        c->r[4] = spl_rot; c->r[5] = state + 4u;
        CALL(0x8C09D400u);
        c->r[4] = c->r[0]; c->r[5] = euler; c->r[6] = 0u;
        CALL(0x8C07CA40u);
        *EDIT(int16_t, inst + 0x60u) = *VIEW(int16_t, euler + 0u);
        *EDIT(int16_t, inst + 0x62u) = *VIEW(int16_t, euler + 2u);
        *EDIT(int16_t, inst + 0x64u) = *VIEW(int16_t, euler + 4u);
        if (*VIEW(uint32_t, is_model) != 0u) mspl_apply_local_rot(c, inst);
    }

    if (spl_pos != 0u) {
        c->r[4] = spl_pos; c->r[5] = state;
        CALL(0x8C09D440u);
        uint32_t pt = c->r[0];
        if (pt != 0u) {
            if (*VIEW(uint32_t, is_model) != 0u) {
                *EDIT(int16_t, inst + 0x58u) = (int16_t)(*VIEW(int16_t, inst + 0x88u) + *VIEW(int16_t, pt + 0u));
                *EDIT(int16_t, inst + 0x5Au) = (int16_t)(*VIEW(int16_t, inst + 0x8Au) + *VIEW(int16_t, pt + 2u));
                *EDIT(int16_t, inst + 0x5Cu) = (int16_t)(*VIEW(int16_t, inst + 0x8Cu) + *VIEW(int16_t, pt + 4u));
            } else {
                *EDIT(int16_t, inst + 0x58u) = *VIEW(int16_t, pt + 0u);
                *EDIT(int16_t, inst + 0x5Au) = *VIEW(int16_t, pt + 2u);
                *EDIT(int16_t, inst + 0x5Cu) = *VIEW(int16_t, pt + 4u);
            }
        }
    }

    if (spl_scl != 0u) {
        c->r[4] = spl_scl; c->r[5] = state + 8u;
        CALL(0x8C09D440u);
        uint32_t sc = c->r[0];
        if (sc != 0u) {
            *EDIT(int16_t, inst + 0x68u) = *VIEW(int16_t, sc + 0u);
            *EDIT(int16_t, inst + 0x6Au) = *VIEW(int16_t, sc + 2u);
            *EDIT(int16_t, inst + 0x6Cu) = *VIEW(int16_t, sc + 4u);
        }
    }
}
PORT(8c0d1160) { mspl_reset(c, c->r[4], c->r[5]); }

/* 0x8C0D12C0: step position spline by dir (-1/0/+1) and update instance position */
static int32_t mspl_step_pos(kr_ctx *c, uint32_t inst, uint32_t mspl, uint32_t state,
                             int32_t dir, uint32_t is_model) {
    ENTER(0x8c0d12c0u);
    FRAME(28);
    uint32_t spl = *VIEW(uint32_t, mspl + 0u);
    if (spl == 0u) return -1;

    uint32_t pt = 0u;
    if (dir > 0) {
        c->r[4] = spl; c->r[5] = state;
        CALL(0x8C09D540u);
        pt = c->r[0];
    } else if (dir < 0) {
        c->r[4] = spl; c->r[5] = state;
        CALL(0x8C09D5A0u);
        pt = c->r[0];
    } else {
        uint32_t tmp = IN_FRAME(0);
        c->r[4] = spl; c->r[5] = state; c->r[6] = tmp;
        CALL(0x8C09EE60u);
        if (c->r[0] != 0u) pt = tmp;
    }

    if (pt == 0u) return 1;
    if (is_model != 0u) {
        mspl_apply_local_pos(c, inst, pt);
    } else {
        *EDIT(int16_t, inst + 0x58u) = *VIEW(int16_t, pt + 0u);
        *EDIT(int16_t, inst + 0x5Au) = *VIEW(int16_t, pt + 2u);
        *EDIT(int16_t, inst + 0x5Cu) = *VIEW(int16_t, pt + 4u);
    }
    return 0;
}
PORT(8c0d12c0) {
    uint32_t is_model = *VIEW(uint32_t, c->r[15]);
    c->r[0] = (uint32_t)mspl_step_pos(c, c->r[4], c->r[5], c->r[6], (int32_t)c->r[7], is_model);
}

/* 0x8C0D13A0: step rotation spline (or auto-rotate toward movement) */
static int32_t mspl_step_rot(kr_ctx *c, uint32_t inst, uint32_t mspl, uint32_t state,
                             int32_t dir, uint32_t is_model) {
    ENTER(0x8c0d13a0u);
    FRAME(32);
    if ((*VIEW(uint32_t, inst + 0x18u) & 2u) != 0u) {
        c->r[4] = (uint32_t)((int32_t)*VIEW(int16_t, inst + 0x5Au) - (int32_t)*VIEW(int16_t, inst + 0x72u));
        c->r[5] = (uint32_t)((int32_t)*VIEW(int16_t, inst + 0x58u) - (int32_t)*VIEW(int16_t, inst + 0x70u));
        CALL(0x8C08EB40u);
        *EDIT(int16_t, inst + 0x64u) = (int16_t)(c->r[0] + 1024u);
        return -1;
    }

    uint32_t spl = *VIEW(uint32_t, mspl + 4u);
    if (spl == 0u) return -1;

    int32_t done = 0;
    if (dir > 0) {
        c->r[4] = spl; c->r[5] = state + 4u;
        CALL(0x8C09F200u);
        done = (c->r[0] == 0u) ? 1 : 0;
    } else if (dir < 0) {
        c->r[4] = spl; c->r[5] = state + 4u;
        CALL(0x8C09F320u);
        done = (c->r[0] == 0u) ? 1 : 0;
    }
    if (done != 0) return done;

    uint32_t euler = IN_FRAME(0);
    c->r[4] = spl; c->r[5] = state + 4u; c->r[6] = euler;
    CALL(0x8C09EE60u);
    if (c->r[0] == 0u) return 1;

    *EDIT(int16_t, inst + 0x60u) = *VIEW(int16_t, euler + 0u);
    *EDIT(int16_t, inst + 0x62u) = *VIEW(int16_t, euler + 2u);
    *EDIT(int16_t, inst + 0x64u) = *VIEW(int16_t, euler + 4u);
    if (is_model != 0u) mspl_apply_local_rot(c, inst);
    return 0;
}
PORT(8c0d13a0) {
    uint32_t is_model = *VIEW(uint32_t, c->r[15]);
    c->r[0] = (uint32_t)mspl_step_rot(c, c->r[4], c->r[5], c->r[6], (int32_t)c->r[7], is_model);
}

/* 0x8C0D14C0: step scale spline and update instance scale (note Y/Z swizzle) */
static int32_t mspl_step_scale(kr_ctx *c, uint32_t inst, uint32_t mspl, uint32_t state, int32_t dir) {
    ENTER(0x8c0d14c0u);
    FRAME(24);
    uint32_t spl = *VIEW(uint32_t, mspl + 8u);
    if (spl == 0u) return -1;

    uint32_t sc = 0u;
    if (dir > 0) {
        c->r[4] = spl; c->r[5] = state + 8u;
        CALL(0x8C09D540u);
        sc = c->r[0];
    } else if (dir < 0) {
        c->r[4] = spl; c->r[5] = state + 8u;
        CALL(0x8C09D5A0u);
        sc = c->r[0];
    } else {
        uint32_t tmp = IN_FRAME(0);
        c->r[4] = spl; c->r[5] = state + 8u; c->r[6] = tmp;
        CALL(0x8C09EE60u);
        if (c->r[0] != 0u) sc = tmp;
    }

    if (sc == 0u) return 1;
    *EDIT(int16_t, inst + 0x68u) = *VIEW(int16_t, sc + 0u);
    *EDIT(int16_t, inst + 0x6Au) = *VIEW(int16_t, sc + 4u);
    *EDIT(int16_t, inst + 0x6Cu) = *VIEW(int16_t, sc + 2u);
    return 0;
}
PORT(8c0d14c0) { c->r[0] = (uint32_t)mspl_step_scale(c, c->r[4], c->r[5], c->r[6], (int32_t)c->r[7]); }

/* 0x8C0D1560: step all active multi-spline channels and signal completion */
static int32_t mspl_step_all(kr_ctx *c, uint32_t inst, uint32_t state, int32_t dir) {
    ENTER(0x8c0d1560u);
    FRAME(44);
    uint32_t is_parent = IN_FRAME(0);
    uint32_t is_model = IN_FRAME(4);
    uint32_t mspl = mspl_find(c, inst, is_parent, is_model);
    if (mspl == 0u) return -1;

    if (state == 0u) {
        state = mspl_get_state(c, inst, *VIEW(uint32_t, is_parent), *VIEW(uint32_t, is_model));
        if (state == 0u) return -1;
    }

    int32_t r_pos, r_rot, r_scl;
    uint32_t mdl_flag = *VIEW(uint32_t, is_model);
    ON_STACK(4) {
        *EDIT(uint32_t, c->r[15]) = mdl_flag;
        r_pos = mspl_step_pos(c, inst, mspl, state, dir, mdl_flag);
        *EDIT(uint32_t, c->r[15]) = mdl_flag;
        r_rot = mspl_step_rot(c, inst, mspl, state, dir, mdl_flag);
        *EDIT(uint32_t, c->r[15]) = mdl_flag;
        r_scl = mspl_step_scale(c, inst, mspl, state, dir);
    }

    int32_t res = -1;
    if (r_pos != -1 || r_rot != -1 || r_scl != -1) {
        res = (r_pos != 0 && r_rot != 0 && r_scl != 0) ? 1 : 0;
    }
    if (res == 1) {
        c->r[4] = 0x1000000u; c->r[5] = inst;
        CALL(0x8C09CB80u);
    }
    return res;
}
PORT(8c0d1560) { c->r[0] = (uint32_t)mspl_step_all(c, c->r[4], c->r[5], (int32_t)c->r[6]); }

/* 0x8C0D1740: rotate a model-space spline offset by the intro orientation and add to base pos */
static void mspl_apply_local_pos(kr_ctx *c, uint32_t inst, uint32_t pos) {
    ENTER(0x8c0d1740u);
    FRAME(88);
    uint32_t intro = *VIEW(uint32_t, inst + 0x20u);
    if (intro == 0u || (*VIEW(uint32_t, intro + 8u) == 0u && *VIEW(int16_t, intro + 0x0Cu) == 0)) {
        *EDIT(int16_t, inst + 0x58u) = (int16_t)(*VIEW(int16_t, inst + 0x88u) + *VIEW(int16_t, pos + 0u));
        *EDIT(int16_t, inst + 0x5Au) = (int16_t)(*VIEW(int16_t, inst + 0x8Au) + *VIEW(int16_t, pos + 2u));
        *EDIT(int16_t, inst + 0x5Cu) = (int16_t)(*VIEW(int16_t, inst + 0x8Cu) + *VIEW(int16_t, pos + 4u));
        return;
    }

    int16_t px = *VIEW(int16_t, pos + 0u);
    int16_t py = *VIEW(int16_t, pos + 2u);
    int16_t pz = *VIEW(int16_t, pos + 4u);
    uint32_t mat = IN_FRAME(8);
    c->r[4] = intro + 8u; c->r[5] = mat;
    CALL(0x8C062800u);

    int16_t ox = (int16_t)((((int32_t)px * *VIEW(int16_t, mat + 0u)) >> 12) +
                           (((int32_t)py * *VIEW(int16_t, mat + 2u)) >> 12) +
                           (((int32_t)pz * *VIEW(int16_t, mat + 4u)) >> 12));
    int16_t oy = (int16_t)((((int32_t)px * *VIEW(int16_t, mat + 6u)) >> 12) +
                           (((int32_t)py * *VIEW(int16_t, mat + 8u)) >> 12) +
                           (((int32_t)pz * *VIEW(int16_t, mat + 10u)) >> 12));
    int16_t oz = (int16_t)((((int32_t)px * *VIEW(int16_t, mat + 12u)) >> 12) +
                           (((int32_t)py * *VIEW(int16_t, mat + 14u)) >> 12) +
                           (((int32_t)pz * *VIEW(int16_t, mat + 16u)) >> 12));
    *EDIT(int16_t, inst + 0x58u) = (int16_t)(ox + *VIEW(int16_t, inst + 0x88u));
    *EDIT(int16_t, inst + 0x5Au) = (int16_t)(oy + *VIEW(int16_t, inst + 0x8Au));
    *EDIT(int16_t, inst + 0x5Cu) = (int16_t)(oz + *VIEW(int16_t, inst + 0x8Cu));
}
PORT(8c0d1740) { mspl_apply_local_pos(c, c->r[4], c->r[5]); }

/* 0x8C0D18E0: seek an instance along its multi-spline to frame index `frame` (-1 = end) */
static void mspl_seek(kr_ctx *c, uint32_t inst, int16_t frame, uint32_t state) {
    ENTER(0x8c0d18e0u);
    FRAME(64);
    uint32_t pos_buf = IN_FRAME(0);    /* s_40 */
    uint32_t scl_buf = IN_FRAME(8);    /* s_38 */
    uint32_t is_parent = IN_FRAME(16); /* s_30 */
    uint32_t is_model = IN_FRAME(20);  /* s_2C */

    uint32_t mspl = mspl_find(c, inst, is_parent, is_model);
    if (mspl == 0u) return;
    if (state == 0u) {
        state = mspl_get_state(c, inst, *VIEW(uint32_t, is_parent), *VIEW(uint32_t, is_model));
        if (state == 0u) return;
    }

    if ((int32_t)frame == -1) {
        frame = mspl_get_duration(c, inst);
    }

    uint32_t spl_pos = *VIEW(uint32_t, mspl + 0u);
    uint32_t spl_rot = *VIEW(uint32_t, mspl + 4u);
    uint32_t spl_scl = *VIEW(uint32_t, mspl + 8u);
    uint32_t key = (uint32_t)(uint16_t)frame;

    if (state != 0u && spl_pos != 0u) {
        c->r[4] = spl_pos; c->r[5] = state; c->r[6] = key;
        CALL(0x8C09D180u);
        c->r[4] = spl_pos; c->r[5] = state; c->r[6] = pos_buf;
        CALL(0x8C09EE60u);
        if (*VIEW(uint32_t, is_model) != 0u) {
            mspl_apply_local_pos(c, inst, pos_buf);
        } else {
            *EDIT(int16_t, inst + 0x58u) = *VIEW(int16_t, pos_buf + 0u);
            *EDIT(int16_t, inst + 0x5Au) = *VIEW(int16_t, pos_buf + 2u);
            *EDIT(int16_t, inst + 0x5Cu) = *VIEW(int16_t, pos_buf + 4u);
        }
    }

    uint32_t rot_state = state + 4u;
    if (rot_state != 0u && spl_rot != 0u) {
        c->r[4] = spl_rot; c->r[5] = rot_state; c->r[6] = key;
        CALL(0x8C09D180u);
        c->r[4] = spl_rot; c->r[5] = rot_state; c->r[6] = inst + 96u;
        CALL(0x8C09EE60u);
        if (*VIEW(uint32_t, is_model) != 0u) mspl_apply_local_rot(c, inst);
    }

    uint32_t scl_state = state + 8u;
    if (scl_state != 0u && spl_scl != 0u) {
        c->r[4] = spl_scl; c->r[5] = scl_state; c->r[6] = key;
        CALL(0x8C09D180u);
        c->r[4] = spl_scl; c->r[5] = scl_state; c->r[6] = scl_buf;
        CALL(0x8C09EE60u);
        *EDIT(int16_t, inst + 0x68u) = *VIEW(int16_t, scl_buf + 0u);
        *EDIT(int16_t, inst + 0x6Au) = *VIEW(int16_t, scl_buf + 4u);
        *EDIT(int16_t, inst + 0x6Cu) = *VIEW(int16_t, scl_buf + 2u);
    }
}
PORT(8c0d18e0) { mspl_seek(c, c->r[4], (int16_t)c->r[5], c->r[6]); }

/* 0x8C0D1B80: locate the MultiSpline attached to an instance, its parent intro, or its model */
static uint32_t mspl_find(kr_ctx *c, uint32_t inst, uint32_t out_parent, uint32_t out_model) {
    ENTER(0x8c0d1b80u);
    if (out_parent != 0u) *EDIT(uint32_t, out_parent) = 0u;
    if (out_model != 0u) *EDIT(uint32_t, out_model) = 0u;

    uint32_t mspl = 0u;
    if (inst != 0u) {
        uint32_t intro = *VIEW(uint32_t, inst + 0x20u);
        if (intro != 0u) mspl = *VIEW(uint32_t, intro + 0x24u);
    }
    if (mspl == 0u) {
        uint32_t parent = *VIEW(uint32_t, inst + 0x2Cu);
        if (parent != 0u && (*VIEW(uint32_t, inst + 0x10u) & 0x100000u) == 0u) {
            uint32_t pintro = *VIEW(uint32_t, parent + 0x20u);
            if (pintro != 0u) {
                uint32_t pm = *VIEW(uint32_t, pintro + 0x24u);
                if (pm != 0u) {
                    mspl = pm;
                    if (out_parent != 0u) *EDIT(uint32_t, out_parent) = 1u;
                }
            }
        }
    }
    if (mspl == 0u) {
        uint32_t mdl = *VIEW(uint32_t, *VIEW(uint32_t, *VIEW(uint32_t, inst + 0x1Cu) + 0x10u));
        if (mdl != 0u) {
            uint32_t mm = *VIEW(uint32_t, mdl + 0x30u);
            if (mm != 0u) {
                mspl = mm;
                if (out_model != 0u) *EDIT(uint32_t, out_model) = 1u;
            }
        }
    }
    return mspl;
}
PORT(8c0d1b80) { c->r[0] = mspl_find(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0D1C00: return the default MultiSpline state block inside an instance's intro */
static uint32_t mspl_get_state(kr_ctx *c, uint32_t inst, uint32_t is_parent, uint32_t is_model) {
    ENTER(0x8c0d1c00u);
    if (is_parent != 0u || is_model != 0u) return 0u;
    return *VIEW(uint32_t, *VIEW(uint32_t, inst + 0x20u) + 0x24u) + 16u;
}
PORT(8c0d1c00) { c->r[0] = mspl_get_state(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0D1D20: sum keyframe counts across the first active channel of an instance's MultiSpline */
static int16_t mspl_get_duration(kr_ctx *c, uint32_t inst) {
    ENTER(0x8c0d1d20u);
    FRAME(16);
    uint32_t mspl = mspl_find(c, inst, 0u, 0u);
    if (mspl == 0u) return 0;

    uint32_t spl = *VIEW(uint32_t, mspl + 0u);
    uint32_t stride = 40u;
    if (spl == 0u) {
        spl = *VIEW(uint32_t, mspl + 4u);
        stride = 10u;
    }
    if (spl == 0u) {
        spl = *VIEW(uint32_t, mspl + 8u);
        stride = 40u;
    }
    if (spl == 0u) return 0;

    int32_t n = *VIEW(int16_t, spl + 4u);
    if (n <= 0) return 0;
    uint32_t key = *VIEW(uint32_t, spl + 0u);
    int16_t sum = 0;
    for (int16_t i = 0; i < n; ) {
        sum = (int16_t)(sum + *VIEW(int16_t, key));
        key += stride;
        i = (int16_t)(i + 1);
        if (i < n) SPEND(9);
    }
    return sum;
}
PORT(8c0d1d20) { c->r[0] = (uint32_t)(int32_t)mspl_get_duration(c, c->r[4]); }

/* 0x8C0D1E00: return tagged-data debug warning flag */
static uint32_t script_get_parse_debug_flag(kr_ctx *c) {
    ENTER(0x8c0d1e00u);
    return *VIEW(uint32_t, B7_PARSE_DEBUG_FLAG_ADDR);
}
PORT(8c0d1e00) { c->r[0] = script_get_parse_debug_flag(c); }

/* 0x8C0D1EC0: advance tagged-data cursor past an unrecognized command using g_190FB8 table */
static uint32_t script_skip_unknown_tag(kr_ctx *c, uint32_t cur_slot) {
    ENTER(0x8c0d1ec0u);
    uint32_t p = *VIEW(uint32_t, cur_slot);
    int16_t idx = 0;

    if (*VIEW(uint32_t, B7_TAG_SKIP_TABLE_ADDR + 8u) != 0u) {
        uint32_t w0 = *VIEW(uint32_t, p + 0u);
        for (;;) {
            uint32_t entry = B7_TAG_SKIP_TABLE_ADDR + (uint32_t)((int32_t)idx * 12);
            if (w0 == *VIEW(uint32_t, entry + 0u) &&
                *VIEW(uint32_t, p + 4u) == *VIEW(uint32_t, entry + 4u)) {
                p += *VIEW(uint32_t, entry + 8u) << 2;
                break;
            }
            if (w0 == *VIEW(uint32_t, 0x8C11C9ECu) || /* "val_" */
                w0 == *VIEW(uint32_t, 0x8C11C9FCu) || /* "ptr_" */
                w0 == *VIEW(uint32_t, 0x8C11CA04u)) { /* "vls_" */
                p += 12u;
                break;
            }
            if (w0 == *VIEW(uint32_t, 0x8C11C9F4u)) { /* "cmd_" */
                p += 8u;
                break;
            }
            idx = (int16_t)(idx + 1);
            if (*VIEW(uint32_t, B7_TAG_SKIP_TABLE_ADDR + (uint32_t)((int32_t)idx * 12) + 8u) == 0u) {
                break;
            }
            SPEND(47);
        }
    }

    *EDIT(uint32_t, cur_slot) = p;
    return (*VIEW(uint32_t, B7_TAG_SKIP_TABLE_ADDR + (uint32_t)((int32_t)idx * 12) + 8u) != 0u) ? 1u : 0u;
}
PORT(8c0d1ec0) { c->r[0] = script_skip_unknown_tag(c, c->r[4]); }

/* ---- Dynamic LOD, Flyover, FX/Generic Generators, Night, Winner, Fireworks (0x8C0D8D80..0x8C0DAC60) ---- */

/* 0x8C0D8E00: clamp dynamic LOD fog/clip bounds to the active level's fog range */
static void lod_apply_level_fog(kr_ctx *c) {
    ENTER(0x8c0d8e00u);
    if (*VIEW(int32_t, B7_VIEWPORT_COUNT_ADDR) < *VIEW(int32_t, B7_LOD_MIN_PLAYERS_ADDR)) {
        return;
    }

    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    uint32_t level = *VIEW(uint32_t, gt + 0x60u);
    int32_t far_d = (int32_t)(uint16_t)*VIEW(int16_t, level + 0x4Cu);
    int32_t near_d = (int32_t)(uint16_t)*VIEW(int16_t, level + 0x4Eu);
    *EDIT(int32_t, B7_LOD_BASE_FAR_ADDR) = far_d;
    *EDIT(int32_t, B7_LOD_BASE_NEAR_ADDR) = near_d;

    int32_t span = *VIEW(int32_t, B7_LOD_FOG_SPAN_ADDR);
    if (far_d - near_d < span) {
        near_d = far_d - span;
        *EDIT(int32_t, B7_LOD_BASE_NEAR_ADDR) = near_d;
    }
    if (far_d < *VIEW(int32_t, B7_LOD_CUR_FAR_ADDR)) {
        *EDIT(int32_t, B7_LOD_CUR_FAR_ADDR) = far_d;
    }
    if (near_d < *VIEW(int32_t, B7_LOD_CUR_NEAR_ADDR)) {
        *EDIT(int32_t, B7_LOD_CUR_NEAR_ADDR) = near_d;
    }
    int32_t cur_far = *VIEW(int32_t, B7_LOD_CUR_FAR_ADDR);
    if (cur_far - *VIEW(int32_t, B7_LOD_CUR_NEAR_ADDR) < span) {
        *EDIT(int32_t, B7_LOD_CUR_NEAR_ADDR) = cur_far - span;
    }

    *EDIT(int16_t, level + 0x4Cu) = (int16_t)*VIEW(int32_t, B7_LOD_CUR_FAR_ADDR);
    *EDIT(int16_t, level + 0x4Eu) = (int16_t)*VIEW(int32_t, B7_LOD_CUR_NEAR_ADDR);
}
PORT(8c0d8e00) { lod_apply_level_fog(c); }

/* 0x8C0D8D80: initialize dynamic LOD adaptive draw-distance state */
static void lod_init(kr_ctx *c) {
    ENTER(0x8c0d8d80u);
    FRAME(8);
    lod_apply_level_fog(c);
    *EDIT(int32_t, B7_LOD_TICK_SUM_ADDR) = 0;
    *EDIT(int32_t, B7_LOD_FRAME_CNT_ADDR) = 0;
    *EDIT(int32_t, B7_LOD_NEXT_VBL_ADDR) =
        *VIEW(int32_t, B7_VBLANK_COUNT_ADDR) + *VIEW(int32_t, B7_LOD_INIT_DELAY_ADDR);
    *EDIT(int32_t, B7_LOD_LAST_VBL_ADDR) = 0;
    *EDIT(int32_t, B7_LOD_CUR_FAR_ADDR) = 100000;
    *EDIT(int32_t, B7_LOD_CUR_NEAR_ADDR) = 100000;
}
PORT(8c0d8d80) { lod_init(c); }

/* 0x8C0D8EA0: adapt draw/fog clip distances to frame time in split-screen modes */
static void lod_update(kr_ctx *c) {
    ENTER(0x8c0d8ea0u);
    FRAME(36);
    if (*VIEW(int32_t, B7_VIEWPORT_COUNT_ADDR) < *VIEW(int32_t, B7_LOD_MIN_PLAYERS_ADDR)) {
        return;
    }

    int32_t tick_sum = *VIEW(int32_t, B7_LOD_TICK_SUM_ADDR) + *VIEW(int32_t, B7_FRAME_TICKS_ADDR);
    *EDIT(int32_t, B7_LOD_TICK_SUM_ADDR) = tick_sum;
    int32_t frame_cnt = *VIEW(int32_t, B7_LOD_FRAME_CNT_ADDR) + 1;
    *EDIT(int32_t, B7_LOD_FRAME_CNT_ADDR) = frame_cnt;

    int32_t vbl = *VIEW(int32_t, B7_VBLANK_COUNT_ADDR);
    if (vbl < *VIEW(int32_t, B7_LOD_NEXT_VBL_ADDR)) return;

    *EDIT(int32_t, B7_LOD_NEXT_VBL_ADDR) = *VIEW(int32_t, B7_LOD_INTERVAL_ADDR) + vbl;
    int32_t last_vbl = *VIEW(int32_t, B7_LOD_LAST_VBL_ADDR);
    if (last_vbl == 0) {
        *EDIT(int32_t, B7_LOD_LAST_VBL_ADDR) = vbl;
        *EDIT(int32_t, B7_LOD_TICK_SUM_ADDR) = 0;
        *EDIT(int32_t, B7_LOD_FRAME_CNT_ADDR) = 0;
        return;
    }

    int32_t avg = b7_sdiv(c, tick_sum, frame_cnt);
    if (avg < *VIEW(int32_t, B7_LOD_TICK_LO_ADDR)) {
        uint32_t level = *VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x60u);
        int32_t step = b7_sdiv(c, *VIEW(int32_t, B7_LOD_STEP_RATE_ADDR) * 60, vbl - last_vbl);
        int32_t cf = *VIEW(int32_t, B7_LOD_CUR_FAR_ADDR) - step;
        *EDIT(int32_t, B7_LOD_CUR_FAR_ADDR) = cf;
        int32_t min_far = *VIEW(int32_t, B7_LOD_MIN_FAR_ADDR);
        if (cf < min_far) {
            cf = min_far;
            *EDIT(int32_t, B7_LOD_CUR_FAR_ADDR) = cf;
        }
        int32_t cn = cf - (*VIEW(int32_t, B7_LOD_BASE_FAR_ADDR) - *VIEW(int32_t, B7_LOD_BASE_NEAR_ADDR));
        *EDIT(int32_t, B7_LOD_CUR_NEAR_ADDR) = cn;
        int32_t min_near = *VIEW(int32_t, B7_LOD_MIN_NEAR_ADDR);
        if (cn < min_near) {
            cn = min_near;
            *EDIT(int32_t, B7_LOD_CUR_NEAR_ADDR) = cn;
        }
        *EDIT(int16_t, level + 0x4Cu) = (int16_t)cf;
        *EDIT(int16_t, level + 0x4Eu) = (int16_t)cn;
        c->r[4] = level;
        CALL(0x8C08E700u);
    } else if (avg > *VIEW(int32_t, B7_LOD_TICK_HI_ADDR)) {
        uint32_t level = *VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x60u);
        int32_t step = b7_sdiv(c, *VIEW(int32_t, B7_LOD_STEP_RATE_ADDR) * 60, vbl - last_vbl);
        int32_t cf = *VIEW(int32_t, B7_LOD_CUR_FAR_ADDR) + step;
        *EDIT(int32_t, B7_LOD_CUR_FAR_ADDR) = cf;
        int32_t base_far = *VIEW(int32_t, B7_LOD_BASE_FAR_ADDR);
        if (cf > base_far) {
            cf = base_far;
            *EDIT(int32_t, B7_LOD_CUR_FAR_ADDR) = cf;
        }
        int32_t cn = cf - (base_far - *VIEW(int32_t, B7_LOD_BASE_NEAR_ADDR));
        *EDIT(int32_t, B7_LOD_CUR_NEAR_ADDR) = cn;
        int32_t min_near = *VIEW(int32_t, B7_LOD_MIN_NEAR_ADDR);
        if (cn < min_near) {
            cn = min_near;
            *EDIT(int32_t, B7_LOD_CUR_NEAR_ADDR) = cn;
        }
        *EDIT(int16_t, level + 0x4Cu) = (int16_t)cf;
        *EDIT(int16_t, level + 0x4Eu) = (int16_t)cn;
        c->r[4] = level;
        CALL(0x8C08E700u);
    }

    for (int32_t i = 0; i <= 3; i++) {
        c->r[4] = (uint32_t)i;
        CALL(B7_FN_CAMERA_GET);
        *EDIT(int32_t, c->r[0] + 0x74u) = *VIEW(int32_t, B7_LOD_CUR_FAR_ADDR);
        if (i < 3) SPEND(10);
    }
    *EDIT(int32_t, B7_LOD_LAST_VBL_ADDR) = vbl;
    *EDIT(int32_t, B7_LOD_TICK_SUM_ADDR) = 0;
    *EDIT(int32_t, B7_LOD_FRAME_CNT_ADDR) = 0;
}
PORT(8c0d8ea0) { lod_update(c); }

/* 0x8C0D9060: SCRIPT_Zrotate — spin an instance continuously around its Z axis */
static uint32_t script_zrotate(kr_ctx *c, uint32_t inst, uint32_t msg) {
    ENTER(0x8c0d9060u);
    if (msg == 1u) return 1u;
    if (msg == 2u) {
        *EDIT(int16_t, inst + 0x64u) = (int16_t)(*VIEW(int16_t, inst + 0x64u) + 32);
        return 1u;
    }
    return 0u;
}
PORT(8c0d9060) { c->r[0] = script_zrotate(c, c->r[4], c->r[6]); }

/* 0x8C0D9120: initialize the title/front-end flyover camera controller */
static void flyover_init(kr_ctx *c, uint32_t inst, uint32_t gt) {
    ENTER(0x8c0d9120u);
    FRAME(20);
    c->r[4] = *VIEW(uint32_t, gt + 0x17D90u);
    CALL(0x8C0B8160u);
    *EDIT(uint32_t, inst + 0x130u) = 0u;
    *EDIT(uint32_t, inst + 0x134u) = 0u;
    *EDIT(int16_t, inst + 0x13Eu) = 120;
    uint32_t f10 = *VIEW(uint32_t, inst + 0x10u) | 1024u;
    *EDIT(uint32_t, inst + 0x18u) = *VIEW(uint32_t, inst + 0x18u) | 1024u;
    *EDIT(uint32_t, inst + 0x10u) = f10;
    *EDIT(uint32_t, inst + 0xFCu) = 0x8C0D9280u;
    *EDIT(uint32_t, inst + 0x10u) = f10 | 0x20000000u | 2048u;
}
PORT(8c0d9120) { flyover_init(c, c->r[4], c->r[5]); }

/* 0x8C0D91A0: advance the front-end flyover attract-mode timer and menu handling */
static void flyover_update(kr_ctx *c, uint32_t inst) {
    ENTER(0x8c0d91a0u);
    FRAME(24);
    uint32_t data = inst + 0x130u;
    if (*VIEW(uint32_t, data) != 1u) return;

    c->r[4] = *VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x17D90u);
    CALL(0x8C0B81A0u);
    if (c->r[0] == 0u) *EDIT(uint32_t, data + 4u) = 0u;

    uint32_t timer = *VIEW(uint32_t, data + 4u) + 1u;
    *EDIT(uint32_t, data + 4u) = timer;
    if (timer == 181u) {
        *EDIT(uint32_t, data + 4u) = 0u;
        CALL(0x8C084CC0u);
        return;
    }

    CALL(0x8C06BDC0u);
    if ((int32_t)c->r[0] < 0) {
        c->r[4] = *VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x17D90u);
        CALL(0x8C0B81A0u);
        if (c->r[0] == 0u) return;
    }

    c->r[4] = *VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x17D90u);
    CALL(0x8C0B8720u);
    if (c->r[0] != 1u) *EDIT(uint32_t, data + 4u) = 0u;

    c->r[4] = *VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x17D90u);
    CALL(0x8C0B5780u);
}
PORT(8c0d91a0) { flyover_update(c, c->r[4]); }

/* 0x8C0D90A0: SCRIPT_Flyover dispatcher */
static uint32_t script_flyover(kr_ctx *c, uint32_t inst, uint32_t gt, uint32_t msg) {
    ENTER(0x8c0d90a0u);
    FRAME(12);
    if (msg == 1u) {
        flyover_init(c, inst, gt);
        return 1u;
    }
    if (msg == 2u) {
        flyover_update(c, inst);
        return 1u;
    }
    return 0u;
}
PORT(8c0d90a0) { c->r[0] = script_flyover(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0D9280: flyover custom draw callback — reveal title banners once camera settles */
static uint32_t flyover_draw_cb(kr_ctx *c, uint32_t inst) {
    ENTER(0x8c0d9280u);
    FRAME(32);
    uint32_t data = inst + 0x130u;
    uint32_t cam_pos = *VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x64u);

    if (*VIEW(uint32_t, data + 8u) == *VIEW(uint32_t, cam_pos) &&
        *VIEW(int16_t, data + 0xCu) == *VIEW(int16_t, cam_pos + 4u)) {
        int16_t cd = *VIEW(int16_t, data + 0xEu);
        if (cd == 0) {
            CALL(0x8C0B4BA0u);
            if (c->r[0] != 2u) {
                uint32_t menu = *VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x17D90u);
                int show = 1;
                if (menu != 0u) {
                    c->r[4] = menu;
                    CALL(0x8C0B5160u);
                    if ((int32_t)c->r[0] <= 24) show = 0;
                }
                if (show) {
                    c->r[4] = 2u; c->r[5] = 36u;  c->r[6] = 16u;  c->r[7] = 4u; CALL(0x8C0B0D60u);
                    c->r[4] = 3u; c->r[5] = 256u; c->r[6] = 16u;  c->r[7] = 4u; CALL(0x8C0B0D60u);
                    c->r[4] = 4u; c->r[5] = 39u;  c->r[6] = 210u; c->r[7] = 2u; CALL(0x8C0B0D60u);
                    c->r[4] = 5u; c->r[5] = 256u; c->r[6] = 210u; c->r[7] = 2u; CALL(0x8C0B0D60u);
                }
            }
            *EDIT(uint32_t, data) = 1u;
        } else {
            *EDIT(int16_t, data + 0xEu) = (int16_t)(cd - 1);
        }
        if (*VIEW(int16_t, data + 0xEu) == 90) {
            c->r[4] = 2305u; c->r[5] = 93u; c->r[6] = 64u; c->r[7] = 0u;
            CALL(0x8C0D5F80u);
        }
    }

    cam_pos = *VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x64u);
    *EDIT(int16_t, data + 8u) = *VIEW(int16_t, cam_pos + 0u);
    *EDIT(int16_t, data + 0xAu) = *VIEW(int16_t, cam_pos + 2u);
    *EDIT(int16_t, data + 0xCu) = *VIEW(int16_t, cam_pos + 4u);
    return 0u;
}
PORT(8c0d9280) { c->r[0] = flyover_draw_cb(c, c->r[5]); }

/* 0x8C0D9480: stop active FX generator 3D sound handle */
static void fxgen_stop_sound(kr_ctx *c, uint32_t inst) {
    ENTER(0x8c0d9480u);
    FRAME(12);
    uint32_t snd = *VIEW(uint32_t, inst + 0x13Cu);
    if (snd != 0u) {
        c->r[4] = snd;
        CALL(0x8C0D6400u);
        *EDIT(uint32_t, inst + 0x13Cu) = 0u;
    }
}
PORT(8c0d9480) { fxgen_stop_sound(c, c->r[4]); }

/* 0x8C0D94C0: initialize FX generator emitter configuration and particle object */
static void fxgen_init(kr_ctx *c, uint32_t inst) {
    ENTER(0x8c0d94c0u);
    FRAME(20);
    if (*VIEW(uint32_t, inst + 0x28u) == 0u) {
        *EDIT(uint32_t, inst + 0x28u) = B7_FXGEN_DEFAULT_CFG_ADDR;
    }
    c->r[4] = *VIEW(uint32_t, inst + 0x28u) + 12u;
    CALL(B7_FN_OBTABLE_FIND_OBJECT);
    *EDIT(uint32_t, inst + 0x130u) = c->r[0];
    *EDIT(uint32_t, inst + 0x13Cu) = 0u;
}
PORT(8c0d94c0) { fxgen_init(c, c->r[4]); }

/* 0x8C0D9520: oscillating particle FX update callback */
static uint32_t fxgen_osc_cb(kr_ctx *c, uint32_t fx, uint32_t gt) {
    ENTER(0x8c0d9520u);
    FRAME(24);
    int16_t phase = (int16_t)((*VIEW(int16_t, fx + 0x46u) + *VIEW(int16_t, fx + 0x44u)) & 0x0FFFu);
    *EDIT(int16_t, fx + 0x46u) = phase;
    int32_t amp = *VIEW(int16_t, fx + 0x48u);
    int32_t base = *VIEW(int16_t, fx + 0x20u);
    *EDIT(int16_t, fx + 0x20u) = (int16_t)(((b7_rcos(c, phase) * amp) >> 12) + base);

    c->r[4] = fx;
    c->r[5] = gt;
    CALL(0x8C07EDE0u);
    return c->r[0];
}
PORT(8c0d9520) { c->r[0] = fxgen_osc_cb(c, c->r[4], c->r[5]); }

/* 0x8C0D96C0: spawn one FX particle uniformly on a random emitter mesh face */
static void fxgen_spawn_particle(kr_ctx *c, uint32_t inst, uint32_t fx_obj) {
    ENTER(0x8c0d96c0u);
    FRAME(144);
    uint32_t cfg = *VIEW(uint32_t, inst + 0x28u);
    uint32_t obj = *VIEW(uint32_t, inst + 0x1Cu);
    int16_t mdl_idx = (int16_t)(*VIEW(int16_t, obj + 0xCu) - 1);
    uint32_t model = *VIEW(uint32_t, *VIEW(uint32_t, obj + 0x10u) + ((uint32_t)(int32_t)mdl_idx << 2));
    uint32_t fx_mdl = *VIEW(uint32_t, *VIEW(uint32_t, fx_obj + 0x10u));

    int32_t u = b7_rand(c) & 0x0FFF;
    int32_t v = b7_rand(c) & 0x0FFF;

    uint32_t faces = *VIEW(uint32_t, *VIEW(uint32_t, model + 0x18u) + 0x14u);
    if (faces == 0u) return;

    int32_t rf = b7_rand(c);
    int32_t fcnt = *VIEW(int32_t, faces);
    int32_t fi = rf - b7_sdiv(c, rf, fcnt) * fcnt;

    uint32_t mat = *VIEW(uint32_t, inst + 0x30u);
    if (mat == 0u) return;

    uint32_t face = *VIEW(uint32_t, faces + 4u) + (uint32_t)(fi * 12);
    uint32_t verts = *VIEW(uint32_t, model + 8u);
    uint32_t v0 = verts + (uint32_t)((int32_t)*VIEW(int16_t, face + 0u) << 3);
    uint32_t v1 = verts + (uint32_t)((int32_t)*VIEW(int16_t, face + 2u) << 3);
    uint32_t v2 = verts + (uint32_t)((int32_t)*VIEW(int16_t, face + 4u) << 3);

    if (u + v > 0x1000) {
        u = 0x1000 - u;
        v = 0x1000 - v;
    }

    int16_t e1x = (int16_t)(*VIEW(int16_t, v1 + 0u) - *VIEW(int16_t, v0 + 0u));
    int16_t e1y = (int16_t)(*VIEW(int16_t, v1 + 2u) - *VIEW(int16_t, v0 + 2u));
    int16_t e1z = (int16_t)(*VIEW(int16_t, v1 + 4u) - *VIEW(int16_t, v0 + 4u));
    int16_t e2x = (int16_t)(*VIEW(int16_t, v2 + 0u) - *VIEW(int16_t, v0 + 0u));
    int16_t e2y = (int16_t)(*VIEW(int16_t, v2 + 2u) - *VIEW(int16_t, v0 + 2u));
    int16_t e2z = (int16_t)(*VIEW(int16_t, v2 + 4u) - *VIEW(int16_t, v0 + 4u));

    int16_t px = (int16_t)(((e1x * u) >> 12) + *VIEW(int16_t, v0 + 0u) + ((e2x * v) >> 12));
    int16_t py = (int16_t)(((e1y * u) >> 12) + *VIEW(int16_t, v0 + 2u) + ((e2y * v) >> 12));
    int16_t pz = (int16_t)(((e1z * u) >> 12) + *VIEW(int16_t, v0 + 4u) + ((e2z * v) >> 12));

    b7_gte_load_mat(c, B7_GTE_RMAT_ADDR, mat);
    *EDIT(int32_t, B7_GTE_TRX_ADDR + 0u) = *VIEW(int32_t, mat + 0x14u);
    *EDIT(int32_t, B7_GTE_TRX_ADDR + 4u) = *VIEW(int32_t, mat + 0x18u);
    *EDIT(int32_t, B7_GTE_TRX_ADDR + 8u) = *VIEW(int32_t, mat + 0x1Cu);
    *EDIT(int16_t, B7_GTE_V0_ADDR + 0u) = px;
    *EDIT(int16_t, B7_GTE_V0_ADDR + 2u) = py;
    *EDIT(int16_t, B7_GTE_V0_ADDR + 4u) = pz;
    CALL(0x8C0600C0u);

    uint32_t pos_addr = IN_FRAME(24);
    *EDIT(int16_t, pos_addr + 0u) = (int16_t)*VIEW(int32_t, B7_GTE_OUT_ADDR + 0u);
    *EDIT(int16_t, pos_addr + 2u) = (int16_t)*VIEW(int32_t, B7_GTE_OUT_ADDR + 4u);
    *EDIT(int16_t, pos_addr + 4u) = (int16_t)*VIEW(int32_t, B7_GTE_OUT_ADDR + 8u);

    int16_t nx = (int16_t)((((int32_t)e1y * (int32_t)e2z) - ((int32_t)e1z * (int32_t)e2y)) >> 12);
    int16_t ny = (int16_t)(-(((((int32_t)e1x * (int32_t)e2z) - ((int32_t)e1z * (int32_t)e2x)) >> 12)));
    int16_t nz = (int16_t)((((int32_t)e1x * (int32_t)e2y) - ((int32_t)e1y * (int32_t)e2x)) >> 12);

    int32_t ax = nx < 0 ? -(int32_t)nx : (int32_t)nx;
    int32_t ay = ny < 0 ? -(int32_t)ny : (int32_t)ny;
    int32_t az = nz < 0 ? -(int32_t)nz : (int32_t)nz;
    int32_t hi = ax, mid = ay, lo = az;
    if (hi < mid) { int32_t t = hi; hi = mid; mid = t; }
    if (hi < lo)  { int32_t t = hi; hi = lo;  lo  = t; }
    if (mid < lo) { int32_t t = mid; mid = lo; lo = t; }
    int32_t norm = ((hi * 30) + (mid * 12) + (lo * 9)) >> 5;

    int32_t speed = *VIEW(int16_t, cfg + 2u);
    nx = (int16_t)b7_sdiv(c, (int32_t)nx * speed, norm);
    ny = (int16_t)b7_sdiv(c, (int32_t)ny * speed, norm);
    nz = (int16_t)b7_sdiv(c, (int32_t)nz * speed, norm);

    b7_gte_load_mat(c, B7_GTE_RMAT_ADDR, *VIEW(uint32_t, inst + 0x30u));
    *EDIT(int16_t, B7_GTE_V0_ADDR + 0u) = nx;
    *EDIT(int16_t, B7_GTE_V0_ADDR + 2u) = ny;
    *EDIT(int16_t, B7_GTE_V0_ADDR + 4u) = nz;
    CALL(0x8C05FFC0u);

    uint32_t vel_addr = IN_FRAME(32);
    *EDIT(int16_t, vel_addr + 0u) = (int16_t)*VIEW(int32_t, B7_GTE_OUT_ADDR + 0u);
    *EDIT(int16_t, vel_addr + 2u) = (int16_t)*VIEW(int32_t, B7_GTE_OUT_ADDR + 4u);
    *EDIT(int16_t, vel_addr + 4u) = (int16_t)*VIEW(int32_t, B7_GTE_OUT_ADDR + 8u);

    uint8_t mode = *VIEW(uint8_t, cfg);
    uint32_t fx;
    ON_STACK(20) {
        uint32_t *sp = EDIT(uint32_t, c->r[15]);
        sp[0] = 0u;
        sp[1] = *VIEW(uint32_t, B7_FX_POOL_PTR_ADDR);
        sp[2] = 0x8C0819A0u;
        sp[3] = (mode == 0u) ? 0x8C07EDE0u : 0x8C0D9520u;
        sp[4] = (uint32_t)(int32_t)*VIEW(int16_t, cfg + 8u);
        c->r[4] = fx_mdl;
        c->r[5] = *VIEW(uint32_t, fx_mdl + 0x14u);
        c->r[6] = pos_addr;
        c->r[7] = vel_addr;
        CALL(0x8C07F440u);
        fx = c->r[0];
    }
    if (mode != 0u && fx != 0u) {
        *EDIT(int16_t, fx + 0x44u) = *VIEW(int16_t, cfg + 4u);
        *EDIT(int16_t, fx + 0x48u) = *VIEW(int16_t, cfg + 0xAu);
    }

    uint32_t anim = *VIEW(uint32_t, fx_mdl + 0x1Cu);
    if (anim != 0u && fx != 0u) {
        uint32_t src = *VIEW(uint32_t, fx + 8u);
        *EDIT(uint32_t, fx + 0x0Cu) = *VIEW(uint32_t, fx + 0x0Cu) | 4u;
        *EDIT(uint32_t, fx + 0x60u) = *VIEW(uint32_t, src + 0u);
        *EDIT(uint32_t, fx + 0x64u) = *VIEW(uint32_t, src + 4u);
        *EDIT(uint32_t, fx + 0x68u) = *VIEW(uint32_t, src + 8u);
        *EDIT(uint32_t, fx + 0x6Cu) = *VIEW(uint32_t, src + 0x0Cu);
        *EDIT(uint32_t, fx + 0x70u) = anim + 4u;
        *EDIT(int16_t, fx + 0x74u) = 0;
    }
}
PORT(8c0d96c0) { fxgen_spawn_particle(c, c->r[4], c->r[5]); }

/* 0x8C0D9C80: per-frame FX generator update (particle emission rate & 3D emitter sound) */
static void fxgen_update(kr_ctx *c, uint32_t inst) {
    ENTER(0x8c0d9c80u);
    FRAME(40);
    uint32_t data = inst + 0x130u;
    uint32_t cfg = *VIEW(uint32_t, inst + 0x28u);

    if ((uint32_t)(int32_t)*VIEW(int8_t, cfg) > 1u && *VIEW(int16_t, data + 0x1Cu) == 0) {
        return;
    }
    *EDIT(int16_t, data + 0x1Cu) = 0;

    int32_t rate = *VIEW(int16_t, cfg + 6u);
    if (rate <= 29) {
        int32_t thresh = (rate << 12) / 30;
        int32_t r = b7_rand(c);
        if ((r % 4096) < thresh) {
            uint32_t obj = *VIEW(uint32_t, data);
            if (obj != 0u) fxgen_spawn_particle(c, inst, obj);
        }
    } else {
        int32_t step = (rate << 12) / 30;
        int32_t prev = *VIEW(int32_t, data + 4u);
        int32_t next = prev + step;
        *EDIT(int32_t, data + 8u) = next;
        int32_t count = (next >> 12) - (prev >> 12);
        for (int32_t i = 0; i < count; i++) {
            uint32_t obj = *VIEW(uint32_t, data);
            if (obj != 0u) fxgen_spawn_particle(c, inst, obj);
            if (i + 1 < count) SPEND(9);
        }
        *EDIT(int32_t, data + 4u) = *VIEW(int32_t, data + 8u);
    }

    if (*VIEW(int8_t, cfg + 1u) >= 0) return;

    uint32_t snd = *VIEW(uint32_t, data + 0x0Cu);
    if (snd != 0u) {
        c->r[4] = snd;
        CALL(0x8C0D6440u);
        if (c->r[0] == 0u) {
            ON_STACK(4) {
                *EDIT(uint32_t, c->r[15]) = (uint32_t)(int32_t)*VIEW(int16_t, data + 0x1Au);
                c->r[4] = inst + 0x58u;
                c->r[5] = (uint32_t)(int32_t)*VIEW(int16_t, data + 0x14u);
                c->r[6] = (uint32_t)(int32_t)*VIEW(int16_t, data + 0x18u);
                c->r[7] = (uint32_t)(int32_t)*VIEW(int16_t, data + 0x16u);
                CALL(0x8C0D8060u);
                *EDIT(uint32_t, data + 0x0Cu) = c->r[0];
            }
        } else {
            c->r[4] = *VIEW(uint32_t, data + 0x0Cu);
            CALL(0x8C0D63C0u);
            if (c->r[0] != 0u) {
                uint32_t active;
                ON_STACK(4) {
                    *EDIT(uint32_t, c->r[15]) = (uint32_t)(int32_t)*VIEW(int16_t, data + 0x1Au);
                    c->r[4] = inst + 0x58u;
                    c->r[5] = *VIEW(uint32_t, data + 0x0Cu);
                    c->r[6] = 0u;
                    c->r[7] = (uint32_t)(int32_t)*VIEW(int16_t, data + 0x16u);
                    CALL(0x8C0D82E0u);
                    active = c->r[0];
                }
                if (active == 0u) {
                    c->r[4] = *VIEW(uint32_t, data + 0x0Cu);
                    CALL(0x8C0D6400u);
                    *EDIT(uint32_t, data + 0x0Cu) = 0u;
                }
            }
        }
    } else {
        int16_t wait = *VIEW(int16_t, data + 0x12u);
        if (wait != 0) {
            *EDIT(int16_t, data + 0x12u) = (int16_t)(wait - 1);
        } else if ((*VIEW(uint32_t, *VIEW(uint32_t, inst + 0x20u) + 0x18u) & 0x78000u) == 0u) {
            ON_STACK(4) {
                *EDIT(uint32_t, c->r[15]) = (uint32_t)(int32_t)*VIEW(int16_t, data + 0x1Au);
                c->r[4] = inst + 0x58u;
                c->r[5] = (uint32_t)(int32_t)*VIEW(int16_t, data + 0x14u);
                c->r[6] = (uint32_t)(int32_t)*VIEW(int16_t, data + 0x18u);
                c->r[7] = (uint32_t)(int32_t)*VIEW(int16_t, data + 0x16u);
                CALL(0x8C0D8060u);
                *EDIT(uint32_t, data + 0x0Cu) = c->r[0];
                if (c->r[0] == 0u) {
                    *EDIT(int16_t, data + 0x12u) = *VIEW(int16_t, data + 0x10u);
                }
            }
        }
    }
}
PORT(8c0d9c80) { fxgen_update(c, c->r[4]); }

/* 0x8C0D9EA0: trigger a one-shot FX generator emission on signal 0 */
static void fxgen_signal(kr_ctx *c, uint32_t inst, uint32_t arg) {
    ENTER(0x8c0d9ea0u);
    if (arg == 0u) {
        *EDIT(int16_t, inst + 0x130u + 0x1Cu) = 1;
    }
}
PORT(8c0d9ea0) { fxgen_signal(c, c->r[4], c->r[6]); }

/* 0x8C0D93A0: SCRIPT_Fxgen dispatcher */
static uint32_t script_fxgen(kr_ctx *c, uint32_t inst, uint32_t msg, uint32_t arg) {
    ENTER(0x8c0d93a0u);
    FRAME(12);
    switch (msg) {
    case 1u: fxgen_init(c, inst);       return 1u;
    case 2u: fxgen_update(c, inst);     return 1u;
    case 4u:
    case 7u: fxgen_stop_sound(c, inst); return 1u;
    case 9u: fxgen_signal(c, inst, arg); return 1u;
    default: return 0u;
    }
}
PORT(8c0d93a0) { c->r[0] = script_fxgen(c, c->r[4], c->r[6], c->r[7]); }

/* 0x8C0D9FA0: initialize generic object/particle spawner (Gengen) */
static void gengen_init(kr_ctx *c, uint32_t inst) {
    ENTER(0x8c0d9fa0u);
    FRAME(12);
    uint32_t cfg = *VIEW(uint32_t, inst + 0x28u);
    *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) | 0x100000u | 2048u;
    *EDIT(uint32_t, inst + 0x118u) = 0u;
    *EDIT(uint32_t, inst + 0x110u) = 0u;
    *EDIT(uint32_t, inst + 0x11Cu) = 0u;

    if (cfg == 0u) return;

    int16_t flags = *VIEW(int16_t, cfg + 0x10u);
    if (*VIEW(uint32_t, cfg + 4u) == 0u || (flags & 4) != 0) {
        *EDIT(uint32_t, inst + 0x10Cu) = *VIEW(uint32_t, cfg + 0u);
    } else {
        *EDIT(uint32_t, inst + 0x118u) = 1u;
    }
    if ((flags & 1) != 0 && (flags & 2) != 0) {
        c->r[4] = *VIEW(uint32_t, B7_FX_POOL_PTR_ADDR);
        CALL(0x8C07E640u);
        *EDIT(uint32_t, inst + 0x110u) = c->r[0];
    }
}
PORT(8c0d9fa0) { gengen_init(c, c->r[4]); }

/* 0x8C0DA040: advance Gengen timer and spawn child instance or spline FX */
static void gengen_update(kr_ctx *c, uint32_t inst) {
    ENTER(0x8c0da040u);
    FRAME(28);
    uint32_t cfg = *VIEW(uint32_t, inst + 0x28u);
    c->r[4] = cfg + 8u;
    CALL(B7_FN_OBTABLE_FIND_OBJECT);
    uint32_t obj = c->r[0];

    if (cfg == 0u || obj == 0u) {
        c->r[4] = inst;
        c->r[5] = 0u;
        c->r[6] = 0u;
        CALL(0x8C097F40u);
        return;
    }

    uint32_t data = inst + 0x10Cu;
    if (*VIEW(uint32_t, data + 0xCu) == 1u) {
        uint32_t t = *VIEW(uint32_t, data) + 1u;
        *EDIT(uint32_t, data) = t;
        if (t == *VIEW(uint32_t, cfg + 4u)) {
            *EDIT(uint32_t, data) = *VIEW(uint32_t, cfg + 0u);
            *EDIT(uint32_t, data + 0xCu) = 0u;
        }
        return;
    }

    uint32_t t = *VIEW(uint32_t, data) + 1u;
    *EDIT(uint32_t, data) = t;
    if ((int32_t)t < *VIEW(int32_t, cfg + 0u)) return;

    *EDIT(uint32_t, data) = 0u;
    if (*VIEW(int8_t, cfg + 0x12u) != 0) {
        uint32_t sig = *VIEW(uint32_t, cfg + 0x14u);
        if (sig != 0u) {
            c->r[4] = inst;
            c->r[5] = sig + 4u;
            CALL(B7_FN_SIGNAL_HANDLE_SIGNAL);
        }
    }

    if ((*VIEW(int16_t, cfg + 0x10u) & 1) != 0) {
        c->r[4] = inst;
        c->r[5] = 0u;
        c->r[6] = 0u;
        CALL(0x8C0D1B80u);
        c->r[4] = c->r[0];
        c->r[5] = *VIEW(uint32_t, *VIEW(uint32_t, obj + 0x10u));
        c->r[6] = *VIEW(uint32_t, data + 4u);
        c->r[7] = *VIEW(uint32_t, B7_FX_POOL_PTR_ADDR);
        CALL(0x8C0811E0u);
        return;
    }

    c->r[4] = inst;
    c->r[5] = obj;
    CALL(B7_FN_INSTANCE_BIRTH_OBJECT);
    uint32_t child = c->r[0];
    if (child == 0u) return;

    *EDIT(uint32_t, child + 0x14u) = *VIEW(uint32_t, child + 0x14u) | 0x10000000u;
    c->r[4] = 0x8C11CEDCu; /* "generic_" */
    CALL(0x8C098820u);
    *EDIT(uint32_t, child + 0xF8u) = c->r[0];
    c->r[4] = child;
    CALL(0x8C090C00u);

    if ((*VIEW(int16_t, cfg + 0x10u) & 4) != 0 && *VIEW(uint32_t, data + 8u) == 0u) {
        *EDIT(uint32_t, data + 8u) = 1u;
    }
    *EDIT(uint32_t, data + 0x10u) = *VIEW(uint32_t, data + 0x10u) + 1u;
    *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) | 1024u;
}
PORT(8c0da040) { gengen_update(c, c->r[4]); }

/* 0x8C0DA1C0: remove Gengen instance on signal 0 */
static void gengen_signal(kr_ctx *c, uint32_t inst, uint32_t arg) {
    ENTER(0x8c0da1c0u);
    FRAME(8);
    if (arg == 0u) {
        c->r[4] = inst;
        CALL(0x8C088340u);
    }
}
PORT(8c0da1c0) { gengen_signal(c, c->r[4], c->r[6]); }

/* 0x8C0D9EC0: SCRIPT_Gengen dispatcher (returns 3 when handled) */
static uint32_t script_gengen(kr_ctx *c, uint32_t inst, uint32_t msg, uint32_t arg) {
    ENTER(0x8c0d9ec0u);
    FRAME(12);
    switch (msg) {
    case 1u: gengen_init(c, inst);       return 3u;
    case 2u: gengen_update(c, inst);     return 3u;
    case 9u: gengen_signal(c, inst, arg); return 3u;
    case 16u: {
        int32_t active = *VIEW(int32_t, inst + 0x11Cu) - 1;
        *EDIT(int32_t, inst + 0x11Cu) = active;
        if (active <= 0) {
            *EDIT(int32_t, inst + 0x11Cu) = 0;
            *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) & ~1024u;
        }
        return 3u;
    }
    default: return 0u;
    }
}
PORT(8c0d9ec0) { c->r[0] = script_gengen(c, c->r[4], c->r[6], c->r[7]); }

/* 0x8C0DA1E0: SCRIPT_Jiminyb — loop Jiminy's animation once its clip ends */
static uint32_t script_jiminyb(kr_ctx *c, uint32_t inst, uint32_t msg) {
    ENTER(0x8c0da1e0u);
    FRAME(16);
    if (msg == 1u) return 1u;
    if (msg == 2u) {
        c->r[4] = inst;
        c->r[5] = 0xFFFFFFFFu;
        CALL(0x8C087A80u);
        if (c->r[0] != 0u) *EDIT(int16_t, inst + 0x6Eu) = 1;
        return 1u;
    }
    return 0u;
}
PORT(8c0da1e0) { c->r[0] = script_jiminyb(c, c->r[4], c->r[6]); }

/* 0x8C0DA2C0: advance the Night/intro cutscene screen and start VO / level load */
static void night_update(kr_ctx *c, uint32_t inst, uint32_t gt) {
    ENTER(0x8c0da2c0u);
    FRAME(20);
    if (*VIEW(int16_t, gt + 0x18104u) != 0) return;

    uint32_t cam_pos = *VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x64u);
    if (*VIEW(int32_t, inst + 0x134u) == (int32_t)*VIEW(int16_t, cam_pos + 0u) &&
        *VIEW(int32_t, inst + 0x138u) == (int32_t)*VIEW(int16_t, cam_pos + 2u) &&
        *VIEW(int32_t, inst + 0x13Cu) == (int32_t)*VIEW(int16_t, cam_pos + 4u)) {
        c->r[4] = 89u;
        CALL(0x8C0B4E40u);
        c->r[4] = c->r[0];
        c->r[5] = 210u;
        CALL(0x8C07E060u);

        int skip = ((*VIEW(uint32_t, gt + 0x17DE4u) & 128u) != 0u);
        if (!skip) {
            uint32_t gtp = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
            if (*VIEW(int8_t, gtp + 0x17DDCu) != 0 &&
                (*VIEW(uint32_t, gtp + 0x17DE4u) & 256u) != 0u) {
                skip = 1;
            }
        }
        if (skip) {
            c->r[4] = *VIEW(uint32_t, B7_NEXT_LEVEL_ID_ADDR);
            c->r[5] = *VIEW(uint32_t, B7_NEXT_LEVEL_NAME_ADDR);
            c->r[6] = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
            CALL(0x8C084D20u);
        }
        if (*VIEW(uint32_t, inst + 0x130u) == 0u) {
            *EDIT(uint32_t, inst + 0x130u) = 1u;
            c->r[4] = 0u;
            CALL(0x8C0D54A0u);
        }
    }

    cam_pos = *VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x64u);
    *EDIT(int32_t, inst + 0x134u) = (int32_t)*VIEW(int16_t, cam_pos + 0u);
    *EDIT(int32_t, inst + 0x138u) = (int32_t)*VIEW(int16_t, cam_pos + 2u);
    *EDIT(int32_t, inst + 0x13Cu) = (int32_t)*VIEW(int16_t, cam_pos + 4u);
}
PORT(8c0da2c0) { night_update(c, c->r[4], c->r[5]); }

/* 0x8C0DA240: SCRIPT_Night dispatcher */
static uint32_t script_night(kr_ctx *c, uint32_t inst, uint32_t gt, uint32_t msg) {
    ENTER(0x8c0da240u);
    FRAME(12);
    if (msg == 1u) {
        *EDIT(uint32_t, inst + 0x10u) = *VIEW(uint32_t, inst + 0x10u) | 1024u | 2048u;
        *EDIT(uint32_t, inst + 0x130u) = 0u;
        return 1u;
    }
    if (msg == 2u) {
        night_update(c, inst, gt);
        return 1u;
    }
    return 0u;
}
PORT(8c0da240) { c->r[0] = script_night(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0DA440: uniformly scale a model's vertex array in 4.12 fixed point */
static void winner_scale_model_verts(kr_ctx *c, uint32_t model, int32_t scale) {
    ENTER(0x8c0da440u);
    int16_t count = *VIEW(int16_t, model);
    uint32_t v = *VIEW(uint32_t, model + 8u);
    for (int32_t i = 0; i < count; i++) {
        *EDIT(int16_t, v + 0u) = (int16_t)(((int32_t)*VIEW(int16_t, v + 0u) * scale) >> 12);
        *EDIT(int16_t, v + 2u) = (int16_t)(((int32_t)*VIEW(int16_t, v + 2u) * scale) >> 12);
        *EDIT(int16_t, v + 4u) = (int16_t)(((int32_t)*VIEW(int16_t, v + 4u) * scale) >> 12);
        v += 8u;
        if (i + 1 < *VIEW(int16_t, model)) SPEND(22);
    }
}
PORT(8c0da440) { winner_scale_model_verts(c, c->r[4], (int32_t)c->r[5]); }

/* 0x8C0DA4A0: initialize podium ceremony — spawn winners, awards, VO, and victory music */
static void winner_init(kr_ctx *c, uint32_t inst, uint32_t gt) {
    ENTER(0x8c0da4a0u);
    FRAME(56);
    static const uint32_t vo_second_place[3] = {
        0x8C11CEF4u, /* "jmc026.pcm" */
        0x8C11CF00u, /* "jmc0296.pcm" */
        0x8C11CF0Cu  /* "jmc030.pcm" */
    };

    *EDIT(int32_t, B7_WINNER_VO_STATE_ADDR) = -1;
    uint32_t f10 = *VIEW(uint32_t, inst + 0x10u);
    *EDIT(uint32_t, inst + 0x18u) = *VIEW(uint32_t, inst + 0x18u) | 1024u;
    *EDIT(uint32_t, inst + 0x10u) = f10 | 1024u | 2048u | 0x20000000u;

    if (*VIEW(uint32_t, B7_GAME_MODE_ADDR) == 1u) {
        uint16_t track = (uint16_t)*VIEW(int16_t, gt + 0x18102u);
        if (track != 6u && (uint16_t)(track - 10u) > 2u) {
            c->r[4] = track;
            CALL(0x8C08CE80u);
            uint32_t tier = c->r[0];
            if (tier == 1u) {
                c->r[4] = 0u;
                CALL(0x8C089740u);
                if (c->r[0] == 1u) {
                    c->r[4] = 6u;
                    CALL(0x8C088F00u);
                    if (c->r[0] == 0u) {
                        c->r[4] = 0x8C11CEE8u; /* "jmc016.pcm" */
                        CALL(0x8C0D47C0u);
                        *EDIT(uint32_t, B7_WINNER_VO_STATE_ADDR) = tier;
                    } else {
                        *EDIT(uint32_t, B7_WINNER_VO_STATE_ADDR) = tier;
                        uint16_t t = (uint16_t)*VIEW(int16_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x18102u);
                        c->r[4] = *VIEW(uint32_t, B7_LEVEL_INFO_TABLE_ADDR + (uint32_t)t * 20u);
                        CALL(0x8C0D47C0u);
                    }
                }
            } else if (tier == 2u) {
                c->r[4] = 0u;
                CALL(0x8C089740u);
                if (c->r[0] == 1u) {
                    *EDIT(uint32_t, B7_WINNER_VO_STATE_ADDR) = 1u;
                    int32_t r = b7_rand(c);
                    c->r[4] = vo_second_place[r % 3];
                    CALL(0x8C0D47C0u);
                }
            } else if (tier == 3u) {
                c->r[4] = 0u;
                CALL(0x8C089740u);
                if (c->r[0] == 1u) {
                    *EDIT(uint32_t, B7_WINNER_VO_STATE_ADDR) = 1u;
                    c->r[4] = 0x8C11CF18u; /* "jmc041.pcm" */
                    CALL(0x8C0D47C0u);
                }
            }
        }
    }

    if ((*VIEW(uint32_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x18130u) & 3u) != 0u) {
        c->r[4] = 0x8C11CF24u; /* "wipeclok" */
        CALL(B7_FN_OBTABLE_FIND_OBJECT);
        *EDIT(uint32_t, B7_OBJ_WIPE_ADDR) = c->r[0];
    }

    c->r[4] = 1u; CALL(0x8C089960u);
    c->r[4] = c->r[0]; CALL(0x8C089940u);
    uint32_t p1 = c->r[0];
    c->r[4] = 0u; CALL(0x8C089740u);
    if ((int32_t)c->r[0] > 3) {
        c->r[4] = 0u; CALL(0x8C089940u);
        p1 = c->r[0];
    }
    c->r[4] = 2u; CALL(0x8C089960u);
    c->r[4] = c->r[0]; CALL(0x8C089940u);
    uint32_t p2 = c->r[0];
    c->r[4] = 3u; CALL(0x8C089960u);
    c->r[4] = c->r[0]; CALL(0x8C089940u);
    uint32_t p3 = c->r[0];

    c->r[4] = *VIEW(uint32_t, B7_CHAR_OBJ_NAMES_ADDR + (p1 << 2));
    CALL(B7_FN_OBTABLE_FIND_OBJECT);
    c->r[4] = 0u; c->r[5] = c->r[0];
    CALL(B7_FN_INSTANCE_BIRTH_OBJECT);
    if (c->r[0] != 0u) {
        uint32_t w = c->r[0];
        *EDIT(int16_t, w + 0x58u) = 258;
        *EDIT(int16_t, w + 0x5Au) = 0x2DD2;
        *EDIT(int16_t, w + 0x5Cu) = 321;
        *EDIT(int16_t, w + 0x6Eu) = 0;
    }

    c->r[4] = 0u; CALL(0x8C089740u);
    if ((int32_t)c->r[0] <= 3) {
        if (*VIEW(int32_t, gt + 0x18134u) > 1) {
            c->r[4] = *VIEW(uint32_t, B7_CHAR_OBJ_NAMES_ADDR + (p2 << 2));
            CALL(B7_FN_OBTABLE_FIND_OBJECT);
            c->r[4] = 0u; c->r[5] = c->r[0];
            CALL(B7_FN_INSTANCE_BIRTH_OBJECT);
            if (c->r[0] != 0u) {
                uint32_t w = c->r[0];
                *EDIT(int16_t, w + 0x58u) = -136;
                *EDIT(int16_t, w + 0x5Au) = 0x2DD2;
                *EDIT(int16_t, w + 0x5Cu) = 255;
                *EDIT(int16_t, w + 0x6Eu) = 2;
            }
        }
        if (*VIEW(int32_t, gt + 0x18134u) > 2) {
            c->r[4] = *VIEW(uint32_t, B7_CHAR_OBJ_NAMES_ADDR + (p3 << 2));
            CALL(B7_FN_OBTABLE_FIND_OBJECT);
            c->r[4] = 0u; c->r[5] = c->r[0];
            CALL(B7_FN_INSTANCE_BIRTH_OBJECT);
            if (c->r[0] != 0u) {
                uint32_t w = c->r[0];
                *EDIT(int16_t, w + 0x58u) = 634;
                *EDIT(int16_t, w + 0x5Au) = 0x2DD2;
                *EDIT(int16_t, w + 0x5Cu) = 192;
                *EDIT(int16_t, w + 0x6Eu) = 1;
            }
        }
    }

    uint16_t track = (uint16_t)*VIEW(int16_t, gt + 0x18102u);
    if (track != 6u && (uint16_t)(track - 10u) > 2u && *VIEW(uint32_t, B7_GAME_MODE_ADDR) != 3u) {
        c->r[4] = track;
        CALL(0x8C08CE80u);
        uint32_t tier = c->r[0];
        if (tier == 1u) {
            c->r[4] = 0u; CALL(0x8C089740u);
            if (c->r[0] == 1u) {
                c->r[4] = 0x8C11CF30u; /* "mparts__" */
                CALL(B7_FN_OBTABLE_FIND_OBJECT);
                c->r[4] = 0u; c->r[5] = c->r[0];
                CALL(B7_FN_INSTANCE_BIRTH_OBJECT);
                uint32_t prize = c->r[0];
                c->r[4] = 0x8C11CF3Cu; /* "wipemach" */
                CALL(B7_FN_OBTABLE_FIND_OBJECT);
                *EDIT(uint32_t, B7_OBJ_WIPE_ADDR) = c->r[0];
                if (prize != 0u) {
                    *EDIT(int16_t, prize + 0x58u) = 258;
                    *EDIT(int16_t, prize + 0x5Au) = 0x2DD2;
                    *EDIT(int16_t, prize + 0x5Cu) = 850;
                    int16_t part = *VIEW(int16_t, gt + 0x18102u);
                    if (part > 5) part = (int16_t)(part - 1);
                    *EDIT(int16_t, prize + 0xA2u) = part;
                    uint32_t mdl = *VIEW(uint32_t, *VIEW(uint32_t, *VIEW(uint32_t, prize + 0x1Cu) + 0x10u) +
                                                   ((uint32_t)(int32_t)part << 2));
                    winner_scale_model_verts(c, mdl, 1024);
                }
            }
        } else if (tier == 2u) {
            c->r[4] = 0u; CALL(0x8C089740u);
            if (c->r[0] == 1u) {
                c->r[4] = 0x8C11CF48u; /* "pennant_" */
                CALL(B7_FN_OBTABLE_FIND_OBJECT);
                c->r[4] = 0u; c->r[5] = c->r[0];
                CALL(B7_FN_INSTANCE_BIRTH_OBJECT);
                uint32_t prize = c->r[0];
                c->r[4] = 0x8C11CF54u; /* "wipepen_" */
                CALL(B7_FN_OBTABLE_FIND_OBJECT);
                *EDIT(uint32_t, B7_OBJ_WIPE_ADDR) = c->r[0];
                if (prize != 0u) {
                    *EDIT(int16_t, prize + 0x58u) = 258;
                    *EDIT(int16_t, prize + 0x5Au) = 0x2DD2;
                    *EDIT(int16_t, prize + 0x5Cu) = 850;
                }
            }
        } else if (tier == 3u) {
            c->r[4] = 0u; CALL(0x8C089740u);
            if (c->r[0] == 1u) {
                c->r[4] = 0x8C11CF60u; /* "trophy__" */
                CALL(B7_FN_OBTABLE_FIND_OBJECT);
                c->r[4] = 0u; c->r[5] = c->r[0];
                CALL(B7_FN_INSTANCE_BIRTH_OBJECT);
                uint32_t prize = c->r[0];
                c->r[4] = 0x8C11CF6Cu; /* "wipetro_" */
                CALL(B7_FN_OBTABLE_FIND_OBJECT);
                *EDIT(uint32_t, B7_OBJ_WIPE_ADDR) = c->r[0];
                if (prize != 0u) {
                    *EDIT(int16_t, prize + 0x58u) = 258;
                    *EDIT(int16_t, prize + 0x5Au) = 0x2DD2;
                    *EDIT(int16_t, prize + 0x5Cu) = 850;
                    uint32_t mdl = *VIEW(uint32_t, *VIEW(uint32_t, *VIEW(uint32_t, prize + 0x1Cu) + 0x10u));
                    winner_scale_model_verts(c, mdl, 2048);
                    *EDIT(uint8_t, prize + 0xDAu) = 2u;
                }
            }
        }
    }

    if ((uint16_t)(*VIEW(int16_t, gt + 0x18102u) - 10) <= 2u) {
        c->r[4] = 0u; CALL(0x8C089740u);
        if (c->r[0] == 1u && *VIEW(uint32_t, B7_GAME_MODE_ADDR) == 1u) {
            uint32_t special_obj = 0u;
            if (*VIEW(int16_t, gt + 0x18102u) == 12) {
                c->r[4] = 2u; CALL(0x8C088F00u);
                if (c->r[0] == 0u) {
                    c->r[4] = 0x8C11CF78u; /* "clapper_" */
                    CALL(B7_FN_OBTABLE_FIND_OBJECT);
                    special_obj = c->r[0];
                    c->r[4] = 0x8C11CF84u; /* "wipemgm_" */
                    CALL(B7_FN_OBTABLE_FIND_OBJECT);
                    *EDIT(uint32_t, B7_OBJ_WIPE_ADDR) = c->r[0];
                }
            }
            if (*VIEW(int16_t, gt + 0x18102u) == 10) {
                c->r[4] = 3u; CALL(0x8C088F00u);
                if (c->r[0] == 0u) {
                    c->r[4] = 0x8C11CF90u; /* "tire____" */
                    CALL(B7_FN_OBTABLE_FIND_OBJECT);
                    special_obj = c->r[0];
                    c->r[4] = 0x8C11CF9Cu; /* "wipeep__" */
                    CALL(B7_FN_OBTABLE_FIND_OBJECT);
                    *EDIT(uint32_t, B7_OBJ_WIPE_ADDR) = c->r[0];
                }
            }
            if (*VIEW(int16_t, gt + 0x18102u) == 11) {
                c->r[4] = 4u; CALL(0x8C088F00u);
                if (c->r[0] == 0u) {
                    c->r[4] = 0x8C11CFA8u; /* "preserv_" */
                    CALL(B7_FN_OBTABLE_FIND_OBJECT);
                    special_obj = c->r[0];
                }
            }
            if (special_obj != 0u) {
                c->r[4] = 0u; c->r[5] = special_obj;
                CALL(B7_FN_INSTANCE_BIRTH_OBJECT);
                if (c->r[0] != 0u) {
                    *EDIT(int16_t, c->r[0] + 0x58u) = 258;
                    *EDIT(int16_t, c->r[0] + 0x5Au) = 0x2DD2;
                    *EDIT(int16_t, c->r[0] + 0x5Cu) = 850;
                }
            }
        }
    }

    *EDIT(uint32_t, B7_WINNER_END_VBL_ADDR) =
        *VIEW(uint32_t, B7_VBLANK_COUNT_ADDR) + *VIEW(uint32_t, B7_WINNER_DELAY_ADDR);

    c->r[4] = 1u; CALL(0x8C089960u);
    uint32_t slot_id = (c->r[0] == 0u) ? 1u : 2u;
    uint16_t cur_track = (uint16_t)*VIEW(int16_t, *VIEW(uint32_t, MRT_GAME_TRACKER_PTR) + 0x18100u);
    c->fr[4] = *VIEW(uint32_t, B7_LEVEL_MUSIC_TABLE_ADDR + (uint32_t)cur_track * 20u);
    CALL(0x8C0D6A00u);
    c->r[4] = slot_id;
    CALL(0x8C0D41A0u);
}
PORT(8c0da4a0) { winner_init(c, c->r[4], c->r[5]); }

/* 0x8C0DAB40: update podium ceremony — trigger VO after delay and exit on any player press */
static void winner_update(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c0dab40u);
    FRAME(16);
    if (*VIEW(int16_t, gt + 0x18104u) != 0) return;

    if (*VIEW(uint32_t, B7_VBLANK_COUNT_ADDR) > *VIEW(uint32_t, B7_WINNER_END_VBL_ADDR)) {
        c->r[4] = 89u;
        CALL(0x8C0B4E40u);
        c->r[4] = c->r[0];
        c->r[5] = 210u;
        CALL(0x8C07E060u);
        if (*VIEW(int32_t, B7_WINNER_VO_STATE_ADDR) >= 0) {
            c->r[4] = 7u;
            CALL(0x8C0D41A0u);
            *EDIT(int32_t, B7_WINNER_VO_STATE_ADDR) = -1;
        }
    }

    uint32_t gtp = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    static const uint32_t pad_off[4] = { 0x17E34u, 0x17E48u, 0x17E5Cu, 0x17E70u };
    for (uint32_t i = 0; i < 4u; i++) {
        uint32_t btns = *VIEW(uint32_t, gtp + pad_off[i]);
        if ((btns & 128u) != 0u || (*VIEW(int8_t, gtp + 0x17DDCu + i) != 0 && (btns & 256u) != 0u)) {
            *EDIT(uint32_t, gtp + 0x18138u) = 0x8C0B8200u;
            *EDIT(uint32_t, gt + 0x1813Cu) = 1u;
            return;
        }
    }
}
PORT(8c0dab40) { winner_update(c, c->r[5]); }

/* 0x8C0DA3C0: SCRIPT_Winner dispatcher */
static uint32_t script_winner(kr_ctx *c, uint32_t inst, uint32_t gt, uint32_t msg) {
    ENTER(0x8c0da3c0u);
    FRAME(12);
    if (msg == 1u) {
        winner_init(c, inst, gt);
        return 1u;
    }
    if (msg == 2u) {
        winner_update(c, gt);
        return 1u;
    }
    return 0u;
}
PORT(8c0da3c0) { c->r[0] = script_winner(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0DAC60: SCRIPT_Firwrk — deactivate firework instance once its sprite animation completes */
static uint32_t script_firwrk(kr_ctx *c, uint32_t inst, uint32_t msg) {
    ENTER(0x8c0dac60u);
    switch (msg) {
    case 1u:
    case 9u:
        return 1u;
    case 2u: {
        uint32_t mdl = *VIEW(uint32_t, *VIEW(uint32_t, *VIEW(uint32_t, inst + 0x1Cu) + 0x10u));
        uint32_t anim = *VIEW(uint32_t, mdl + 0x1Cu);
        uint32_t frames = *VIEW(uint32_t, anim + 8u) * *VIEW(uint32_t, anim + 0xCu);
        if ((uint32_t)(int32_t)*VIEW(int16_t, inst + 0x9Eu) == frames) {
            uint32_t intro = *VIEW(uint32_t, inst + 0x20u);
            *EDIT(uint32_t, intro + 0x18u) = *VIEW(uint32_t, intro + 0x18u) | 0x78000u;
            *EDIT(uint32_t, inst + 0x10u) = (*VIEW(uint32_t, inst + 0x10u) & ~1024u) | 48u;
        }
        return 1u;
    }
    case 4u:
    case 7u: {
        uint32_t intro = *VIEW(uint32_t, inst + 0x20u);
        *EDIT(uint32_t, intro + 0x18u) = *VIEW(uint32_t, intro + 0x18u) & ~16u;
        return 1u;
    }
    default:
        return 0u;
    }
}
PORT(8c0dac60) { c->r[0] = script_firwrk(c, c->r[4], c->r[6]); }
