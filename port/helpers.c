/* OpenMagicalRacingTour's port: PRNG, ordering-table helpers, and no-op stubs.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "mrt_port.h"

/* 0x8C084F40: step active ordering-table pointer back by 1024 bytes */
static void graphics_ot_rewind(kr_ctx *c) {
    ENTER(0x8c084f40u);
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    *EDIT(uint32_t, gt + 0x38u) -= 1024u;
}
PORT(8c084f40) { graphics_ot_rewind(c); }

/* 0x8C084F60: advance active ordering-table pointer by 1024 bytes */
static void graphics_ot_advance(kr_ctx *c) {
    ENTER(0x8c084f60u);
    uint32_t gt = *VIEW(uint32_t, MRT_GAME_TRACKER_PTR);
    *EDIT(uint32_t, gt + 0x38u) += 1024u;
}
PORT(8c084f60) { graphics_ot_advance(c); }

/* 0x8C084F80: PRNG seed (srand) */
static void mrt_srand(kr_ctx *c, uint32_t seed) {
    ENTER(0x8c084f80u);
    *EDIT(uint32_t, MRT_RAND_STATE_ADDR) = seed;
}
PORT(8c084f80) { mrt_srand(c, c->r[4]); }

/* 0x8C084FA0: PRNG next (rand, ANSI LCG returning 0..32767) */
static uint32_t mrt_rand(kr_ctx *c) {
    ENTER(0x8c084fa0u);
    uint32_t *state = EDIT(uint32_t, MRT_RAND_STATE_ADDR);
    uint32_t next = (*state) * 1103515245u + 12345u;
    *state = next;
    return (next >> 16) & 0x7FFFu;
}
PORT(8c084fa0) { c->r[0] = mrt_rand(c); }

/* 0x8C085400: query current graphics draw mode */
static uint32_t graphics_get_draw_mode(kr_ctx *c) {
    ENTER(0x8c085400u);
    return *VIEW(uint32_t, MRT_GFX_DRAW_MODE_ADDR);
}
PORT(8c085400) { c->r[0] = graphics_get_draw_mode(c); }

/* 0x8C0854A0: GRAPHICS_FinalizeOTag(gameTracker) */
static void graphics_finalize_otag(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c0854a0u);
    uint32_t base = *VIEW(uint32_t, gt + 0x3Cu);
    int32_t page = *VIEW(int32_t, gt + 0x17DC0u);
    int32_t players = *VIEW(int32_t, MRT_GFX_PLAYERS_ADDR);
    int32_t ot_len = *VIEW(int32_t, gt + 0x28u) + 128;
    uint32_t span = (uint32_t)(page * (players * ot_len));
    *EDIT(uint32_t, gt + 0x38u) = base + (span << 3) + 1024u;
}
PORT(8c0854a0) { graphics_finalize_otag(c, c->r[4]); }

/* 0x8C085980: GRAPHICS_FlipDrawPage(gameTracker) */
static void graphics_flip_draw_page(kr_ctx *c, uint32_t gt) {
    ENTER(0x8c085980u);
    int32_t *page = EDIT(int32_t, gt + 0x17DC0u);
    *page = 1 - *page;
}
PORT(8c085980) { graphics_flip_draw_page(c, c->r[4]); }

/* 0x8C085AC0: fixed-point camera scale constant (always 0x1000) */
static uint32_t graphics_camera_scale(kr_ctx *c) {
    ENTER(0x8c085ac0u);
    return 0x1000u;
}
PORT(8c085ac0) { c->r[0] = graphics_camera_scale(c); }

/* 0x8C085B40, 0x8C085B60, 0x8C085B80, 0x8C085BA0: legacy PS1 gamepad/draw stubs (no-ops on Dreamcast) */
PORT(8c085b40) { ENTER(0x8c085b40u); }
PORT(8c085b60) { ENTER(0x8c085b60u); }
PORT(8c085b80) { ENTER(0x8c085b80u); }
PORT(8c085ba0) { ENTER(0x8c085ba0u); }
