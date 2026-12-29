/* When does native/mrt_sight.c let the camera look further to the sides? tests/test_cleanroom.py asks.
 *
 *     sight_margin PLAYER MARGIN CLASSIC ONLINE FEATURES   prints the margin, what the player offers online and how
 *                                                          many drawing routines go by the height of the picture alone
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include <stdio.h>
#include <stdlib.h>

#include "kr/kr.h"
#include "kr/kr_overlay.h"
#include "../cleanroom/sight.h"

static uint8_t memory[0x1000000];
uint8_t *kr_ram = memory, kr_ram_pages[sizeof memory >> 12];
uint32_t kr_read32_slow(kr_ctx *c, uint32_t a) { (void)c; (void)a; exit(1); }
void kr_write32_slow(kr_ctx *c, uint32_t a, uint32_t v) { (void)c; (void)a; (void)v; exit(1); }

static int player, margin, classic, online, features;
static uint8_t (*own_offer)(void);

int kr_overlay_margin(void);                    /* patch 0012 has it, the submodule alone does not */
int kr_overlay_is_player(void) { return player; }
int kr_overlay_margin(void) { return margin; }
int kr_overlay_classic_mode(void) { return classic; }
int kr_overlay_is_online(void) { return online; }
uint8_t kr_overlay_net_features(void) { return (uint8_t)features; }
void kr_overlay_register_net_features(uint64_t revision, uint8_t (*probe)(void)) { own_offer = revision == 1 ? probe : NULL; }

#include "../native/mrt_sight.c"

int (*mrt_sight_report)(struct kr_ctx *c, char *out, unsigned room);
void (*mrt_before_scene)(struct kr_ctx *c);
int sight_report(struct kr_ctx *c, char *out, unsigned room) {
    (void)c;
    (void)out;
    return (int)room;
}

int main(int argc, char **argv) {
    int left = -1, right = -1;
    if (argc != 6 || !own_offer || mrt_sight_report != sight_report) return 1;
    player = atoi(argv[1]);
    margin = atoi(argv[2]);
    classic = atoi(argv[3]);
    online = atoi(argv[4]);
    features = atoi(argv[5]);
    int more = sight_extra(&left, &right);
    margin = 640;                               /* the first answer holds for the whole run */
    int again = -1, more_again = sight_extra(&again, &again);
    margin = atoi(argv[2]);
    if (left != right || more != (left > 0) || again != left || more_again != more) return 1;

    enum { MASKS = sizeof masks / sizeof *masks };
    int only_y = 0;
    for (int round = 0; round < 2; round++) {   /* as the disc has them, then as a quick state from the other kind of run has them */
        for (int i = 0; i < MASKS; i++) kr_write32(NULL, masks[i], round && !more ? 0x80000000u : 0x80008000u);
        kr_write32(NULL, masks[3], 0x12345678u);                    /* anything else is left alone */
        mrt_before_scene(NULL);
        only_y = 0;
        for (int i = 0; i < MASKS; i++) {
            uint32_t now = kr_read32(NULL, masks[i]);
            if (now != (i == 3 ? 0x12345678u : more ? 0x80000000u : 0x80008000u)) return 1;
            only_y += now == 0x80000000u;
        }
    }
    printf("%d %d %d\n", left, own_offer(), only_y);
    return 0;
}
