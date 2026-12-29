/* What tools/cleanroom.py has to know when it compares cleanroom/sight.c with the original program.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include <stdint.h>
#include <stdlib.h>

#include "kr/kr_port.h"
#include "check.h"
#include "sight.h"

/* The original only knows 4:3. */
int sight_extra(int *left, int *right) {
    *left = *right = 0;
    return 0;
}

/* After a call these words may differ: the original's working room and the registers of its maths library. sight.c works in
 * C's own variables. Exactly these words, for exactly these routines, found by comparing 380,000 calls. */
static const struct { uint32_t routine, address; } SCRATCH[] = {
    {0x8c06d660u, 0x8c1a89a0u},
    {0x8c06d660u, 0x8c1a89a4u},
    {0x8c06d660u, 0x8c1a89a8u},
    {0x8c06d660u, 0x8c1a89acu},
    {0x8c06d660u, 0x8c1a89b0u},
    {0x8c06d660u, 0x8c1a89f8u},
    {0x8c06d660u, 0x8c1a89fcu},
    {0x8c06d660u, 0x8c1a8c90u},
    {0x8c06d660u, 0x8c1a8c94u},
    {0x8c06d660u, 0x8c1a8c98u},
    {0x8c06d660u, 0x8c1a957cu},
    {0x8c06d660u, 0x8c1a9580u},
    {0x8c06d660u, 0x8c1a9584u},
    {0x8c06fcc0u, 0x8c1a8194u},
    {0x8c06fcc0u, 0x8c1a8198u},
    {0x8c06fcc0u, 0x8c1a819cu},
    {0x8c06fcc0u, 0x8c1a81a4u},
    {0x8c06fcc0u, 0x8c1a81a8u},
    {0x8c06fcc0u, 0x8c1a81acu},
    {0x8c06fcc0u, 0x8c1a81c4u},
    {0x8c06fcc0u, 0x8c1a81c8u},
    {0x8c06fcc0u, 0x8c1a81ccu},
    {0x8c06fcc0u, 0x8c1a81d0u},
    {0x8c06fcc0u, 0x8c1a81d4u},
    {0x8c06fcc0u, 0x8c1a81d8u},
    {0x8c06fcc0u, 0x8c1a81dcu},
    {0x8c06fcc0u, 0x8c1a81e0u},
    {0x8c06fcc0u, 0x8c1a89a0u},
    {0x8c06fcc0u, 0x8c1a89a4u},
    {0x8c06fcc0u, 0x8c1a89a8u},
    {0x8c06fcc0u, 0x8c1a89acu},
    {0x8c06fcc0u, 0x8c1a89b0u},
    {0x8c06fcc0u, 0x8c1a89f8u},
    {0x8c06fcc0u, 0x8c1a89fcu},
    {0x8c06fcc0u, 0x8c1a8c90u},
    {0x8c06fcc0u, 0x8c1a8c94u},
    {0x8c06fcc0u, 0x8c1a8c98u},
    {0x8c06fcc0u, 0x8c1a957cu},
    {0x8c06fcc0u, 0x8c1a9580u},
    {0x8c06fcc0u, 0x8c1a9584u},
    {0x8c070040u, 0x8c1a812cu},
    {0x8c070040u, 0x8c1a8130u},
    {0x8c070040u, 0x8c1a813cu},
    {0x8c070040u, 0x8c1a8140u},
    {0x8c070040u, 0x8c1a8144u},
    {0x8c070040u, 0x8c1a814cu},
    {0x8c070040u, 0x8c1a8150u},
    {0x8c070040u, 0x8c1a8154u},
    {0x8c070040u, 0x8c1a8158u},
    {0x8c070040u, 0x8c1a815cu},
    {0x8c070040u, 0x8c1a8160u},
    {0x8c070040u, 0x8c1a8164u},
    {0x8c070040u, 0x8c1a8168u},
    {0x8c070040u, 0x8c1a816cu},
    {0x8c070040u, 0x8c1a818cu},
    {0x8c070040u, 0x8c1a8190u},
    {0x8c070040u, 0x8c1a8194u},
    {0x8c070040u, 0x8c1a8198u},
    {0x8c070040u, 0x8c1a819cu},
    {0x8c070040u, 0x8c1a81a0u},
    {0x8c070040u, 0x8c1a81a4u},
    {0x8c070040u, 0x8c1a81a8u},
    {0x8c070040u, 0x8c1a81acu},
    {0x8c070040u, 0x8c1a81b0u},
    {0x8c070040u, 0x8c1a81b4u},
    {0x8c070040u, 0x8c1a81b8u},
    {0x8c070040u, 0x8c1a81bcu},
    {0x8c070040u, 0x8c1a81c0u},
    {0x8c070040u, 0x8c1a81c4u},
    {0x8c070040u, 0x8c1a81c8u},
    {0x8c070040u, 0x8c1a81ccu},
    {0x8c070040u, 0x8c1a81d0u},
    {0x8c070040u, 0x8c1a81d4u},
    {0x8c070040u, 0x8c1a81d8u},
    {0x8c070040u, 0x8c1a81dcu},
    {0x8c070040u, 0x8c1a89a0u},
    {0x8c070040u, 0x8c1a89a4u},
    {0x8c070040u, 0x8c1a89a8u},
    {0x8c070040u, 0x8c1a89acu},
    {0x8c070040u, 0x8c1a89b0u},
    {0x8c070040u, 0x8c1a89f8u},
    {0x8c070040u, 0x8c1a89fcu},
    {0x8c070040u, 0x8c1a8c90u},
    {0x8c070040u, 0x8c1a8c94u},
    {0x8c070040u, 0x8c1a8c98u},
    {0x8c070040u, 0x8c1a957cu},
    {0x8c070040u, 0x8c1a9580u},
    {0x8c070040u, 0x8c1a9584u},
    {0x8c0703e0u, 0x8c1a89a0u},
    {0x8c0703e0u, 0x8c1a89a4u},
    {0x8c0703e0u, 0x8c1a89a8u},
    {0x8c0703e0u, 0x8c1a89acu},
    {0x8c0703e0u, 0x8c1a89b0u},
    {0x8c0703e0u, 0x8c1a89f8u},
    {0x8c0703e0u, 0x8c1a89fcu},
    {0x8c0703e0u, 0x8c1a8c90u},
    {0x8c0703e0u, 0x8c1a8c94u},
    {0x8c0703e0u, 0x8c1a8c98u},
    {0x8c0703e0u, 0x8c1a957cu},
    {0x8c0703e0u, 0x8c1a9580u},
    {0x8c0703e0u, 0x8c1a9584u},
    {0x8c070580u, 0x8c1a89a0u},
    {0x8c070580u, 0x8c1a89a4u},
    {0x8c070580u, 0x8c1a89a8u},
    {0x8c070580u, 0x8c1a89acu},
    {0x8c070580u, 0x8c1a89b0u},
    {0x8c070580u, 0x8c1a89f8u},
    {0x8c070580u, 0x8c1a89fcu},
    {0x8c070580u, 0x8c1a8c90u},
    {0x8c070580u, 0x8c1a8c94u},
    {0x8c070580u, 0x8c1a8c98u},
    {0x8c070580u, 0x8c1a957cu},
    {0x8c070580u, 0x8c1a9580u},
    {0x8c070580u, 0x8c1a9584u},
    {0x8c0706a0u, 0x8c1a812cu},
    {0x8c0706a0u, 0x8c1a8130u},
    {0x8c0706a0u, 0x8c1a8134u},
    {0x8c0706a0u, 0x8c1a8138u},
    {0x8c0706a0u, 0x8c1a813cu},
    {0x8c0706a0u, 0x8c1a8140u},
    {0x8c0706a0u, 0x8c1a815cu},
    {0x8c0706a0u, 0x8c1a89a0u},
    {0x8c0706a0u, 0x8c1a89a4u},
    {0x8c0706a0u, 0x8c1a89a8u},
    {0x8c0706a0u, 0x8c1a89acu},
    {0x8c0706a0u, 0x8c1a89b0u},
    {0x8c0706a0u, 0x8c1a89f8u},
    {0x8c0706a0u, 0x8c1a89fcu},
    {0x8c0706a0u, 0x8c1a8c90u},
    {0x8c0706a0u, 0x8c1a8c94u},
    {0x8c0706a0u, 0x8c1a8c98u},
    {0x8c0706a0u, 0x8c1a957cu},
    {0x8c0706a0u, 0x8c1a9580u},
    {0x8c0706a0u, 0x8c1a9584u},
    {0x8c070900u, 0x8c1a812cu},
    {0x8c070900u, 0x8c1a8130u},
    {0x8c070900u, 0x8c1a8134u},
    {0x8c070900u, 0x8c1a8138u},
    {0x8c070900u, 0x8c1a813cu},
    {0x8c070900u, 0x8c1a8140u},
    {0x8c070900u, 0x8c1a815cu},
    {0x8c070900u, 0x8c1a89a0u},
    {0x8c070900u, 0x8c1a89a4u},
    {0x8c070900u, 0x8c1a89a8u},
    {0x8c070900u, 0x8c1a89acu},
    {0x8c070900u, 0x8c1a89b0u},
    {0x8c070900u, 0x8c1a89f8u},
    {0x8c070900u, 0x8c1a89fcu},
    {0x8c070900u, 0x8c1a8c90u},
    {0x8c070900u, 0x8c1a8c94u},
    {0x8c070900u, 0x8c1a8c98u},
    {0x8c070900u, 0x8c1a957cu},
    {0x8c070900u, 0x8c1a9580u},
    {0x8c070900u, 0x8c1a9584u},
};

int check_may_differ(uint32_t routine, uint32_t address) {
    for (unsigned i = 0; i < sizeof SCRATCH / sizeof SCRATCH[0]; i++)
        if (SCRATCH[i].routine == routine && SCRATCH[i].address == address) return 1;
    return 0;
}

/* While whole runs are compared: six routines of the game read working memory that nobody has set for them. What is there
 * is chance: whatever ran last. SIGHT_ZERO=1 gives them 0 there, in both runs. Found by following every byte that the
 * original leaves behind (8C1A8134 and the 28 bytes from 8C1A8170 on are not among these: sight.c leaves them too). */
static const struct { uint32_t reader, address; } STALE[] = {
    { 0x8c07f920u, 0x8c1a89f8u }, { 0x8c07f920u, 0x8c1a89fcu },     /* effects: a vector register that is not loaded */
    { 0x8c091a40u, 0x8c1a81ccu },                                   /* models: the padding behind a matrix */
    { 0x8c0bf1a0u, 0x8c1a8138u }, { 0x8c0bf1a0u, 0x8c1a813cu },
    { 0x8c0bfb20u, 0x8c1a8164u }, { 0x8c0bfb20u, 0x8c1a8168u }, { 0x8c0bfb20u, 0x8c1a816cu },
    { 0x8c0c13a0u, 0x8c1a81a4u },
    { 0x8c0c1820u, 0x8c1a8150u }, { 0x8c0c1820u, 0x8c1a8194u }, { 0x8c0c1820u, 0x8c1a8198u },
};
void check_before(kr_ctx *c, uint32_t routine) {
    static int zero = -1;
    (void)c;
    if (zero < 0) zero = getenv("SIGHT_ZERO") != NULL;
    if (!zero) return;
    for (unsigned i = 0; i < sizeof STALE / sizeof STALE[0]; i++)
        if (STALE[i].reader == routine) *EDIT(uint32_t, STALE[i].address) = 0;
}
