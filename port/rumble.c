/* OpenMagicalRacingTour's port: Dreamcast Puru Puru rumble pack controller (0x8C0974C0..0x8C097B80).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "mrt_port.h"

#define PD_VIB_IS_READY     0x8C046ED4u
#define PD_VIB_START        0x8C046F3Eu
#define PD_VIB_STOP         0x8C046F6Cu
#define GET_PORT_FOR_PAD    0x8C05FE80u

#define RUMBLE_STATE_BASE   0x8C196A00u     /* 4 slots * 32 bytes */

static uint32_t vib_ready_slot(kr_ctx *c, uint32_t base_port) {
    c->r[4] = base_port;
    CALL(PD_VIB_IS_READY);
    if (c->r[0] != 0u) return base_port;
    c->r[4] = base_port + 1u;
    CALL(PD_VIB_IS_READY);
    if (c->r[0] != 0u) return base_port + 1u;
    return 0u;
}

/* 0x8C0974C0: initialize rumble slots and stop any active Puru Puru motors */
PORT(8c0974c0) {
    ENTER(0x8c0974c0u);
    for (uint32_t i = 0; i < 4u; i++) {
        if (i > 0u) SPEND(31);
        uint32_t slot = RUMBLE_STATE_BASE + (i << 5);
        *EDIT(uint32_t, slot + 0x0Cu) = 0u;
        *EDIT(uint32_t, slot + 0x18u) = 0u;
        *EDIT(uint32_t, slot + 0x1Cu) = 0u;
        uint32_t port = vib_ready_slot(c, i * 6u + 1u);
        if (port != 0u) {
            c->r[4] = port;
            CALL(PD_VIB_STOP);
        }
    }
    c->r[0] = 1u;
}

/* 0x8C097560: rumble shutdown no-op */
PORT(8c097560) {
    ENTER(0x8c097560u);
}

/* 0x8C097580: RUMBLE_Process — per-frame update across all 4 controller ports */
PORT(8c097580) {
    ENTER(0x8c097580u);
    for (uint32_t i = 0; i < 4u; i++) {
        if (i > 0u) SPEND(156);
        uint32_t slot = RUMBLE_STATE_BASE + (i << 5);
        if (*VIEW(uint32_t, slot + 0x0Cu) == 0u) {
            *EDIT(uint32_t, slot + 0x0Cu) = 1u;
            *EDIT(uint32_t, slot + 0x00u) = 0u;
            *EDIT(uint32_t, slot + 0x04u) = 0u;
        }
        if (*VIEW(uint32_t, slot + 0x14u) != 0u || *VIEW(uint32_t, slot + 0x18u) != 0u) {
            *EDIT(uint32_t, slot + 0x00u) = 0u;
            *EDIT(uint32_t, slot + 0x04u) = 0u;
        } else if (*VIEW(uint32_t, slot + 0x1Cu) != 0u) {
            c->r[4] = i;
            CALL(GET_PORT_FOR_PAD);
            uint32_t port = vib_ready_slot(c, c->r[0] * 6u + 1u);
            if (port != 0u) {
                c->r[4] = port;
                CALL(PD_VIB_STOP);
            }
        } else if (*VIEW(uint32_t, slot + 0x10u) != 0u) {
            c->r[4] = i;
            CALL(GET_PORT_FOR_PAD);
            uint32_t port = vib_ready_slot(c, c->r[0] * 6u + 1u);
            if (port != 0u) {
                c->r[4] = port;
                c->r[5] = slot;
                CALL(PD_VIB_START);
            }
            *EDIT(uint32_t, slot + 0x10u) = 0u;
        } else {
            int32_t rem = *VIEW(int32_t, slot + 0x08u);
            if (rem > 0) {
                rem--;
                *EDIT(int32_t, slot + 0x08u) = rem;
            }
            if (rem <= 0) {
                c->r[4] = i;
                CALL(GET_PORT_FOR_PAD);
                *EDIT(int32_t, slot + 0x08u) = 0;
                uint32_t port = vib_ready_slot(c, c->r[0] * 6u + 1u);
                if (port != 0u) {
                    c->r[4] = port;
                    CALL(PD_VIB_STOP);
                }
            }
        }
    }
}

/* 0x8C097740: queue a rumble pulse on pad r4 (mode r5, intensity r7, duration stack arg 0) */
PORT(8c097740) {
    ENTER(0x8c097740u);
    int32_t pad = (int16_t)c->r[4];
    int32_t mode = (int16_t)c->r[5];
    int32_t power = (int16_t)c->r[7];
    int32_t dur = *VIEW(int16_t, c->r[15]);

    c->r[4] = (uint32_t)pad;
    CALL(GET_PORT_FOR_PAD);
    if (vib_ready_slot(c, c->r[0] * 6u + 1u) == 0u) return;
    if (dur < 0) return;

    uint32_t slot = RUMBLE_STATE_BASE + ((uint32_t)pad << 5);
    if (mode == 1 && *VIEW(int32_t, slot + 0x08u) != 0) return;

    *EDIT(uint32_t, slot + 0x10u) = 1u;
    *EDIT(uint8_t,  slot + 0x00u) = 1u;
    *EDIT(uint8_t,  slot + 0x02u) = (power != 0) ? 7u : 0u;
    if (mode == 1) {
        *EDIT(uint8_t, slot + 0x01u) = 0u;
        *EDIT(uint8_t, slot + 0x04u) = 0u;
        *EDIT(uint8_t, slot + 0x03u) = 15u;
        *EDIT(int32_t, slot + 0x08u) = 2;
    } else if (mode == 2) {
        *EDIT(uint8_t, slot + 0x01u) = 1u;
        *EDIT(uint8_t, slot + 0x04u) = 0u;
        *EDIT(uint8_t, slot + 0x03u) = 7u;
        *EDIT(int32_t, slot + 0x08u) = dur;
    } else {
        *EDIT(uint8_t, slot + 0x01u) = 1u;
        *EDIT(uint8_t, slot + 0x04u) = 0u;
        *EDIT(uint8_t, slot + 0x03u) = 15u;
        *EDIT(int32_t, slot + 0x08u) = dur;
    }
}

/* 0x8C0978A0: set pause-disable flag (+0x18) on all 4 slots */
PORT(8c0978a0) {
    ENTER(0x8c0978a0u);
    for (uint32_t i = 0; i < 4u; i++) {
        if (i > 0u) SPEND(5);
        *EDIT(uint32_t, RUMBLE_STATE_BASE + (i << 5) + 0x18u) = 1u;
    }
}

/* 0x8C0978E0: immediately stop rumble on pad r4 */
PORT(8c0978e0) {
    ENTER(0x8c0978e0u);
    int32_t pad = (int16_t)c->r[4];
    c->r[4] = (uint32_t)pad;
    CALL(GET_PORT_FOR_PAD);
    *EDIT(uint32_t, RUMBLE_STATE_BASE + ((uint32_t)pad << 5) + 0x08u) = 0u;
    uint32_t port = vib_ready_slot(c, c->r[0] * 6u + 1u);
    if (port != 0u) {
        c->r[4] = port;
        CALL(PD_VIB_STOP);
    }
}

/* 0x8C097960: rumble volume setter no-op */
PORT(8c097960) {
    ENTER(0x8c097960u);
}

/* 0x8C0979A0: return 1 if any Puru Puru vibration pack is connected on ports A..D */
PORT(8c0979a0) {
    ENTER(0x8c0979a0u);
    static const uint32_t ports[8] = { 1u, 2u, 7u, 8u, 13u, 14u, 19u, 20u };
    for (uint32_t i = 0; i < 8u; i++) {
        c->r[4] = ports[i];
        CALL(PD_VIB_IS_READY);
        if (c->r[0] != 0u) {
            c->r[0] = 1u;
            return;
        }
    }
    c->r[0] = 0u;
}

/* 0x8C097A20: disable rumble globally (+0x14 = 1) */
PORT(8c097a20) {
    ENTER(0x8c097a20u);
    for (uint32_t i = 0; i < 4u; i++) {
        if (i > 0u) SPEND(5);
        *EDIT(uint32_t, RUMBLE_STATE_BASE + (i << 5) + 0x14u) = 1u;
    }
}

/* 0x8C097A60: enable rumble globally (+0x14 = 0) */
PORT(8c097a60) {
    ENTER(0x8c097a60u);
    for (uint32_t i = 0; i < 4u; i++) {
        if (i > 0u) SPEND(5);
        *EDIT(uint32_t, RUMBLE_STATE_BASE + (i << 5) + 0x14u) = 0u;
    }
}

/* 0x8C097AA0: return 4-bit mask of ports where rumble is currently enabled (+0x14 == 0) */
PORT(8c097aa0) {
    ENTER(0x8c097aa0u);
    uint32_t mask = 0u;
    for (uint32_t i = 0; i < 4u; i++) {
        if (i > 0u) SPEND(10);
        if (*VIEW(uint32_t, RUMBLE_STATE_BASE + (i << 5) + 0x14u) == 0u) {
            mask |= (1u << i);
        }
    }
    c->r[0] = mask;
}

/* 0x8C097AE0: mute rumble (+0x1C = 1) */
PORT(8c097ae0) {
    ENTER(0x8c097ae0u);
    for (uint32_t i = 0; i < 4u; i++) {
        if (i > 0u) SPEND(5);
        *EDIT(uint32_t, RUMBLE_STATE_BASE + (i << 5) + 0x1Cu) = 1u;
    }
}

/* 0x8C097B20: unmute rumble (+0x1C = 0) */
PORT(8c097b20) {
    ENTER(0x8c097b20u);
    for (uint32_t i = 0; i < 4u; i++) {
        if (i > 0u) SPEND(5);
        *EDIT(uint32_t, RUMBLE_STATE_BASE + (i << 5) + 0x1Cu) = 0u;
    }
}

/* 0x8C097B80: rumble support probe (always returns 1) */
PORT(8c097b80) {
    ENTER(0x8c097b80u);
    c->r[0] = 1u;
}
