/* The host's side of cleanroom/sight.c: how much of the track is looked at.
 *
 * The game leaves out what a 4:3 camera cannot see. In a 16:9 picture that is missing at the sides,
 * so the camera has to know how wide the picture is. What is in sight also changes the race a little,
 * because the game creates many things only when they come into sight. So online the wider sight is on
 * only if every player shows 16:9, and recordings ask for the original one (OMRT_SIGHT=original).
 * Classic mode is for the game as it was, so it has the original one too.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include <stdlib.h>
#include <string.h>

#include "kr/kr.h"
#include "kr/kr_overlay.h"
#include "../cleanroom/sight.h"

extern int (*mrt_sight_report)(struct kr_ctx *c, char *out, unsigned room);     /* mrt_coach.h */
extern void (*mrt_before_scene)(struct kr_ctx *c);                              /* mrt_graphics.c */

enum { WIDER_SIGHT = 1 };                       /* the one thing that online players agree on */

static int margin_here(void) {
    const char *sight = getenv("OMRT_SIGHT");
    int original = sight && !strcmp(sight, "original");
    if (kr_overlay_is_player() && kr_overlay_classic_mode()) original = 1;      /* headless always says classic */
    return original ? 0 : kr_overlay_margin();
}
static uint8_t offer(void) { return margin_here() > 0 ? WIDER_SIGHT : 0; }

int sight_extra(int *left, int *right) {
    static int margin = -1;                     /* the same for the whole run */
    if (margin < 0) {
        margin = margin_here();
        if (kr_overlay_is_online() && !(kr_overlay_net_features() & WIDER_SIGHT)) margin = 0;
    }
    *left = *right = margin;
    return margin > 0;
}

/* Thirteen of the game's drawing routines throw away a triangle that lies wholly left or right of a picture 640
 * wide, or wholly above or below it. For that each has a mask with the sign bits of x and y beside its code
 * (wide-us-v1.001.csv). In a wider picture only y may count: the starry sky over Pirates of the Caribbean ended
 * at the old edges. Looked at before every scene, because loading a quick state brings its own numbers. */
static const uint32_t masks[] = {
    0x8c063640u, 0x8c064f5cu, 0x8c06f584u, 0x8c06f978u, 0x8c06fc90u, 0x8c071380u, 0x8c07203cu,
    0x8c073a04u, 0x8c074850u, 0x8c074b40u, 0x8c074eccu, 0x8c0756d8u, 0x8c07ffb4u,
};
static void widen_drawing(struct kr_ctx *c) {
    int left, right;
    const uint32_t both = 0x80008000u, only_y = 0x80000000u, mask = sight_extra(&left, &right) ? only_y : both;
    for (unsigned i = 0; i < sizeof masks / sizeof *masks; i++) {
        uint32_t now = kr_read32(c, masks[i]);
        if (now != mask && (now == both || now == only_y)) kr_write32(c, masks[i], mask);
    }
}

__attribute__((constructor)) static void set_up(void) {
    mrt_before_scene = widen_drawing;
    mrt_sight_report = sight_report;
    kr_overlay_register_net_features(1, offer);
}
