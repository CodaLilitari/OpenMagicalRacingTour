/* OpenMagicalRacingTour: native Maple peripheral / controller library (US V1.001).
 *
 * Replaces Shinobi 1.43 pdInitPeripheral / pdExecPeripheralServer / pdGetPeripheral /
 * pdGetPeripheralInfo / pdExitPeripheral and the LCD/Vibration queries with direct
 * host readings via kr_maple_port_read (ports A..D), retiring Maple DMA polling.
 *
 * Also drives Shinobi's 32-slot peripheral service table (0x8C240114, registered by
 * buInit via 0x8C05139E) once per virtual frame so native backup works seamlessly
 * without Maple DMA interrupts.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "kr/kr_lib.h"
#include "kr/kr_maple.h"
#include "kr/kr_state.h"

#include <string.h>

#define PERIPHERAL_TABLE 0x8C22FDA0u    /* 24 * 52 bytes (PDS_PERIPHERAL) */
#define ERROR_TABLE      0x8C230280u    /* 24 * 4 bytes (pdGetPeripheralError status, 0 = OK) */
#define LOGIC_ADDR       0x8C2302E0u    /* 0 = active-high, nonzero = active-low */
#define SERVICE_TABLE    0x8C240114u    /* 32 * 4 bytes of per-frame peripheral services */
#define CALL_ON_EVENT    0x8C0489E8u    /* syChainAddHandler(event, fn, priority, arg) */
#define CALL_NO_MORE     0x8C048CF0u    /* syChainDeleteHandler(handle) */
#define EVERY_FRAME      0x900u
#define ON_VBLANK        0x8C05065Eu    /* mrt_maple_vblank, by native/maple-us-v1.001.csv */
#define PERIPH_COUNT     24u
#define PERIPH_SIZE      52u
#define INFO_SIZE        112u
#define CTRL_SUPPORT     0x000F06FEu    /* standard Dreamcast controller capability mask */
#define TRIG_HIGH        0xC0u          /* Shinobi default trigger digital threshold */
#define TRIG_LOW         0xA0u

static struct {
    uint32_t info_base;                 /* guest RAM address for 24 PDS_PERIPHERALINFO structs */
    uint32_t logic;
    uint32_t vblank_handle;             /* syChainAddHandler handle for 0x900 VBLANK */
    uint64_t last_poll_frame;           /* last virtual frame polled from host */
    uint64_t last_serve_frame;          /* last virtual frame committed to PDS_PERIPHERAL */
    uint8_t connected[4];
    uint16_t buttons[4];
    uint8_t sx[4], sy[4], lt[4], rt[4];
    uint8_t trig_l[4], trig_r[4];       /* digital hysteresis latches per port */
    int initialized;
} maple;

static int state_registered;

static void register_state(void) {
    if (!state_registered) {
        kr_state_block("mrt-maple", &maple, sizeof maple, KR_STATE_GAME);
        state_registered = 1;
    }
}

__attribute__((constructor))
static void init_maple_state(void) {
    register_state();
}

static void write_bytes(kr_ctx *c, uint32_t addr, const char *text, size_t len) {
    size_t n = strlen(text);
    for (size_t i = 0; i < len; i++) {
        kr_write8(c, addr + (uint32_t)i, i < n ? (uint8_t)text[i] : (uint8_t)' ');
    }
}

static void init_info_struct(kr_ctx *c, uint32_t addr, int connected) {
    for (uint32_t i = 0; i < INFO_SIZE; i += 4u) kr_write32(c, addr + i, 0);
    if (!connected) return;
    kr_write32(c, addr + 0x00u, 1u);    /* PDD_DEVTYPE_CONTROLLER */
    kr_write8(c, addr + 0x10u, 1u);     /* is_root */
    kr_write8(c, addr + 0x11u, 0xFFu);  /* area_code */
    write_bytes(c, addr + 0x14u, "Dreamcast Controller", 30u);
    write_bytes(c, addr + 0x32u, "Produced By or Under License From SEGA ENTERPRISES,LTD.", 60u);
    kr_write16(c, addr + 0x6Cu, 430u);  /* standby_power */
    kr_write16(c, addr + 0x6Eu, 500u);  /* max_power */
}

static void reset_peripheral(kr_ctx *c, uint32_t p, uint32_t logic) {
    kr_write32(c, p + 0u, 0);
    kr_write32(c, p + 4u, 0);
    if (logic == 0) {
        kr_write32(c, p + 8u, 0u);
        kr_write32(c, p + 12u, 0xFFFFFFFFu);
        kr_write32(c, p + 16u, 0u);
        kr_write32(c, p + 20u, 0u);
    } else {
        kr_write32(c, p + 8u, 0xFFFFFFFFu);
        kr_write32(c, p + 12u, 0u);
        kr_write32(c, p + 16u, 0xFFFFFFFFu);
        kr_write32(c, p + 20u, 0xFFFFFFFFu);
    }
    for (uint32_t off = 24u; off < 36u; off += 2u) kr_write16(c, p + off, 0);
    kr_write32(c, p + 40u, 0);
}

static void poll_ports(void) {
    uint64_t frame = kr_cycles / KR_FRAME_CYCLES;
    if (frame == maple.last_poll_frame) return;
    maple.last_poll_frame = frame;
    for (unsigned port = 0; port < 4u; port++) {
        uint16_t buttons = 0;
        uint8_t sx = 128, sy = 128, lt = 0, rt = 0;
        maple.connected[port] = (uint8_t)(kr_maple_port_read(port, &buttons, &sx, &sy, &lt, &rt) ? 1 : 0);
        maple.buttons[port] = buttons;
        maple.sx[port] = sx;
        maple.sy[port] = sy;
        maple.lt[port] = lt;
        maple.rt[port] = rt;
    }
}

static void update_port(kr_ctx *c, unsigned port) {
    uint32_t idx = port * 6u;
    uint32_t p = PERIPHERAL_TABLE + idx * PERIPH_SIZE;
    uint32_t info = maple.info_base ? maple.info_base + idx * INFO_SIZE : 0u;
    uint32_t old_on = kr_read32(c, p + 8u);
    kr_write32(c, p + 44u, old_on);
    kr_write32(c, p + 48u, info);
    kr_write32(c, ERROR_TABLE + idx * 4u, 0u);

    int connected = maple.connected[port];
    uint16_t buttons = maple.buttons[port];
    uint8_t sx = maple.sx[port], sy = maple.sy[port], lt = maple.lt[port], rt = maple.rt[port];
    if (info) kr_write32(c, info + 0u, connected ? 1u : 0u);

    if (!connected) {
        maple.trig_l[port] = maple.trig_r[port] = 0;
        reset_peripheral(c, p, maple.logic);
        return;
    }

    kr_write32(c, p + 0u, CTRL_SUPPORT);
    kr_write32(c, p + 4u, CTRL_SUPPORT);
    kr_write32(c, p + 36u, info ? info + 0x14u : 0u);
    kr_write32(c, p + 40u, 0u);

    /* Match Shinobi's active-low packing + trigger digital hysteresis (0x8C04699C). */
    uint32_t raw = 0xFFFF0000u | ((uint32_t)(~buttons) & 0xFFFFu);
    if (lt >= TRIG_HIGH) maple.trig_l[port] = 1;
    else if (lt <= TRIG_LOW) maple.trig_l[port] = 0;
    if (maple.trig_l[port]) raw &= ~0x00020000u;

    if (rt >= TRIG_HIGH) maple.trig_r[port] = 1;
    else if (rt <= TRIG_LOW) maple.trig_r[port] = 0;
    if (maple.trig_r[port]) raw &= ~0x00010000u;

    uint32_t on = maple.logic == 0 ? ~raw : raw;
    uint32_t off = ~on;
    uint32_t changed = old_on ^ on;
    uint32_t press = maple.logic == 0 ? (changed & on) : (~changed | on);
    uint32_t release = maple.logic == 0 ? (changed & off) : (~changed | off);

    kr_write32(c, p + 8u, on);
    kr_write32(c, p + 12u, off);
    kr_write32(c, p + 16u, press);
    kr_write32(c, p + 20u, release);
    kr_write16(c, p + 24u, (uint16_t)rt);
    kr_write16(c, p + 26u, (uint16_t)lt);
    kr_write16(c, p + 28u, (uint16_t)(int16_t)((int)sx - 128));
    kr_write16(c, p + 30u, (uint16_t)(int16_t)((int)sy - 128));
    kr_write16(c, p + 32u, 0);
    kr_write16(c, p + 34u, 0);
}

/* 0x8C0467E0: pdInitPeripheral(logic, recv_buf, send_buf) */
void mrt_maple_init(kr_ctx *c) {
    uint32_t logic = c->r[4], recv_buf = c->r[5];
    memset(&maple, 0, sizeof maple);
    maple.logic = logic;
    maple.info_base = recv_buf;
    maple.last_poll_frame = UINT64_MAX;
    maple.last_serve_frame = UINT64_MAX;
    maple.initialized = 1;
    register_state();

    kr_write32(c, LOGIC_ADDR, logic);
    for (uint32_t i = 0; i < PERIPH_COUNT * PERIPH_SIZE; i += 4u)
        kr_write32(c, PERIPHERAL_TABLE + i, 0);
    for (uint32_t i = 0; i < PERIPH_COUNT; i++) {
        uint32_t p = PERIPHERAL_TABLE + i * PERIPH_SIZE;
        uint32_t info = recv_buf ? recv_buf + i * INFO_SIZE : 0u;
        reset_peripheral(c, p, logic);
        kr_write32(c, p + 44u, logic == 0 ? 0u : 0xFFFFFFFFu);
        if (info) init_info_struct(c, info, (i % 6u == 0u) && kr_maple_connected(i / 6u));
        kr_write32(c, p + 48u, info);
        kr_write32(c, ERROR_TABLE + i * 4u, 0u);
    }
    /* Clear the 32-slot peripheral service table until buInit populates its slot. */
    for (uint32_t s = 0; s < 32u; s++) kr_write32(c, SERVICE_TABLE + s * 4u, 0);
    /* Register VBLANK chain handler so peripheral polling & services run every VBLANK. */
    maple.vblank_handle = kr_lib_call(c, CALL_ON_EVENT, EVERY_FRAME, ON_VBLANK, 96u, 0u);
    c->r[0] = 0;
}

/* 0x8C046D30: pdExitPeripheral() */
void mrt_maple_exit(kr_ctx *c) {
    if (maple.vblank_handle) {
        kr_lib_call(c, CALL_NO_MORE, maple.vblank_handle, 0u, 0u, 0u);
        maple.vblank_handle = 0;
    }
    maple.initialized = 0;
    c->r[0] = 0;
}

/* 0x8C05065E: VBLANK peripheral handler — polls host controllers and runs buServe etc. */
void mrt_maple_vblank(kr_ctx *c) {
    if (!maple.initialized) return;
    poll_ports();
    for (uint32_t s = 0; s < 32u; s++) {
        uint32_t fn = kr_read32(c, SERVICE_TABLE + s * 4u);
        if (fn) kr_lib_call(c, fn, 0u, 0u, 0u, 0u);
    }
}

/* 0x8C046BD6: pdExecPeripheralServer() — commits latest polled state once per virtual frame. */
void mrt_maple_serve(kr_ctx *c) {
    if (!maple.initialized) return;
    poll_ports();
    uint64_t frame = kr_cycles / KR_FRAME_CYCLES;
    if (frame == maple.last_serve_frame) return;
    maple.last_serve_frame = frame;
    for (unsigned port = 0; port < 4u; port++) update_port(c, port);
}

/* 0x8C046D06: pdGetPeripheral(port) -> &PDS_PERIPHERAL[port] */
void mrt_maple_get_peripheral(kr_ctx *c) {
    c->r[0] = PERIPHERAL_TABLE + c->r[4] * PERIPH_SIZE;
}

/* 0x8C046D78: pdGetPeripheralError(port) -> 0 (OK) */
void mrt_maple_get_error(kr_ctx *c) {
    c->r[0] = c->r[4] < PERIPH_COUNT ? kr_read32(c, ERROR_TABLE + c->r[4] * 4u) : 0u;
}

void mrt_maple_zero(kr_ctx *c) { c->r[0] = 0; }
void mrt_maple_unsupported(kr_ctx *c) { c->r[0] = 0xFFFFFFFEu; }
