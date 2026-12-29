/* What the camera can see: the ten routines of the game that decide it are in sight.c, and
 * stand in for the game's own by their PORT lines. This is all that other files use of them.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SIGHT_H
#define SIGHT_H

struct kr_ctx;

/* DEFINED BY THE HOST. Returns 0 if the picture is the game's own 4:3. Otherwise returns 1 and
 * says how many extra pixels, in a picture 640 wide, are shown on the left and on the right.
 * The answer never changes during a run. */
int sight_extra(int *left, int *right);

/* The report for testers, as one line of JSON, worked out afresh from the game's memory. It
 * writes nothing there and takes no virtual time. Puts at most `room` bytes into `out`, the
 * closing 0 included, and returns the length of the whole line, as snprintf does: a result of
 * `room` or more means that the line was cut short. */
int sight_report(struct kr_ctx *c, char *out, unsigned room);

#endif
