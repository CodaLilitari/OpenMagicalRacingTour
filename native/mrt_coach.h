/* Read-only observations for the US V1.001 native player. Included once, by mrt_graphics.c.
 * No writes to game memory, save state or VMU. The optional HUD has its own per-run history.
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef MRT_COACH_H
#define MRT_COACH_H

#include "kr/kr.h"
#include "kr/kr_overlay.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    int level, lap, speed, x, y, z, distance, length, coins, arena, humans, paused;
    int fwd_x, fwd_y, right_x, right_y, target, dx, dy;
    unsigned ticks, elapsed;
} mrt_sample;

/* Only direct, fully bounded main RAM views, with no bus reads or cycle accounting. */
static int mrt_range(uint32_t p, unsigned n) {
    return p >= 0x8c000000u && p < 0x8d000000u && n <= 0x8d000000u - p;
}
static const uint8_t *mrt_at(uint32_t p) { return kr_ram + (p & 0xffffffu); }
static uint32_t mrt_word(uint32_t p) {
    uint32_t v;
    memcpy(&v, mrt_at(p), sizeof v);
    return v;
}
static int mrt_short(uint32_t p) {
    int16_t v;
    memcpy(&v, mrt_at(p), sizeof v);
    return v;
}

/* The 30 pickups have 48-byte intro records. Disappearance is bit 4.
 * Hide the hint if the intro count disagrees with the game's own score. */
static void mrt_pickup(mrt_sample *s, uint32_t level) {
    if (!mrt_range(level, 0x80)) return;
    uint32_t terrain = mrt_word(level), n = mrt_word(level + 0x7c);
    if (!mrt_range(terrain, 0x18) || n > 1024) return;
    uint32_t head = mrt_word(terrain + 0x14);
    if (!mrt_range(head, n * 48u)) return;
    int count = 0, found = 0;
    int64_t best = INT64_MAX;
    for (uint32_t i = 0; i < n; ++i) {
        uint32_t slot = head + i * 48u, obj = mrt_word(slot);
        if (!mrt_range(obj, 0x2c)) continue;
        uint32_t name = mrt_word(obj + 0x28);
        if (!mrt_range(name, 8)) continue;
        if (memcmp(mrt_at(name), "coin", 4) && memcmp(mrt_at(name), "trophy", 6)) continue;
        ++count;
        if (mrt_word(slot + 0x18) & 16u) { ++found; continue; }
        int64_t dx = mrt_short(slot + 0x10) - s->x, dy = mrt_short(slot + 0x12) - s->y;
        int64_t dz = mrt_short(slot + 0x14) - s->z;
        int64_t dist = dx * dx + dy * dy + dz * dz;
        if (dist < best) {
            best = dist;
            s->dx = (int)dx;
            s->dy = (int)dy;
        }
    }
    s->target = count == 30 && found == s->coins && best < INT64_MAX;
}

static int mrt_sample_race(mrt_sample *s) {
    if (!kr_ram || mrt_word(0x8c13e6c0u) != 1) return 0;
    uint32_t gt = mrt_word(0x8c12380cu), kart = mrt_word(0x8c13d0bcu);
    uint32_t racer = mrt_word(0x8c13e758u);
    if (!mrt_range(gt, 0x18104) || !mrt_range(kart, 0x44c) || !mrt_range(racer, 0xfc)) return 0;
    uint32_t inst = mrt_word(racer + 8);
    if (!mrt_range(inst, 0x60) || mrt_word(racer) != 0 || mrt_word(kart + 0x448)) return 0;
    memset(s, 0, sizeof *s);
    s->humans = (int)mrt_word(kart);
    s->paused = mrt_short(kart + 0x436) == 4;
    s->level = mrt_short(gt + 0x18100);
    s->lap = (int)mrt_word(racer + 0xd4);
    s->ticks = mrt_word(gt + 0x17dcc);
    if (s->humans < 1 || s->humans > 4 || s->level < 0 || s->level > 12 ||
        s->lap < 0 || s->lap > 3 || mrt_short(kart + 0x438) != 0 || s->ticks > 360000) return 0;
    s->x = mrt_short(inst + 0x58);
    s->y = mrt_short(inst + 0x5a);
    s->z = mrt_short(inst + 0x5c);
    s->speed = (int)mrt_word(racer + 0x64);
    s->fwd_x = mrt_short(racer + 0x4c);
    s->fwd_y = mrt_short(racer + 0x4e);
    s->right_x = mrt_short(racer + 0x54);
    s->right_y = mrt_short(racer + 0x56);
    s->arena = s->level >= 10;
    if (s->arena) {
        s->coins = (int)mrt_word(kart + 0x68);
        if (s->coins < 0 || s->coins > 30) return 0;
        if (s->humans == 1) mrt_pickup(s, mrt_word(gt + 0x60));
    } else {
        s->length = (int)mrt_word(0x8c196ae4u + 20u);
        s->distance = (int)mrt_word(racer + 0xd0);
        unsigned start = mrt_word(racer + 0xe8);
        if (s->length <= 0 || s->length > 10000000 || start > s->ticks) return 0;
        s->elapsed = s->ticks - start;
    }
    return 1;
}

static const char *mrt_bearing(const mrt_sample *s) {
    if (!s->target) return "";
    int64_t f = (int64_t)s->dx * s->fwd_x + (int64_t)s->dy * s->fwd_y;
    int64_t r = (int64_t)s->dx * s->right_x + (int64_t)s->dy * s->right_y;
    int64_t af = f < 0 ? -f : f, ar = r < 0 ? -r : r;
    if (af + ar < 1) return "";
    if (ar * 5 < af * 2) return f >= 0 ? "AHEAD" : "BEHIND";
    if (af * 5 < ar * 2) return r > 0 ? "RIGHT" : "LEFT";
    if (f > 0) return r > 0 ? "AHEAD RIGHT" : "AHEAD LEFT";
    return r > 0 ? "BACK RIGHT" : "BACK LEFT";
}

/* What the camera leaves out of the picture, and why, for testers (mrt_sight.c sets it) */
int (*mrt_sight_report)(struct kr_ctx *c, char *out, unsigned room);

static void mrt_observe(kr_ctx *c, char *dst, unsigned cap) {
    if (!strcmp(kr_overlay_agent_question(), "sight")) {
        int length = mrt_sight_report ? mrt_sight_report(c, dst, cap) : -1;
        if (length < 0 || (unsigned)length >= cap) snprintf(dst, cap, "{}");
        return;
    }
    mrt_sample s;
    if (!mrt_sample_race(&s)) {
        snprintf(dst, cap, "{\"active\":false}");
        return;
    }
    int n = snprintf(dst, cap,
        "{\"active\":true,\"course\":%d,\"players\":%d,\"paused\":%s,\"race_ticks\":%u,"
        "\"position\":[%d,%d,%d],\"forward_xy\":[%d,%d],\"speed_raw\":%d,"
        "\"arena\":%s,\"coins\":%d,\"nearest\":\"%s\",\"laps_completed\":%d,"
        "\"lap_ticks\":%u,\"course_position\":%d,\"course_length\":%d}",
        s.level, s.humans, s.paused ? "true" : "false", s.ticks, s.x, s.y, s.z,
        s.fwd_x, s.fwd_y, s.speed, s.arena ? "true" : "false", s.coins, mrt_bearing(&s),
        s.lap, s.elapsed, s.distance, s.length);
    if (n < 0 || (unsigned)n >= cap) snprintf(dst, cap, "{}");
}

enum { MRT_SECTORS = 16 };
typedef struct {
    int valid, level, lap, sector, delta, comparison;
    unsigned ticks, marks[2][MRT_SECTORS];
} mrt_pace;

static int mrt_fraction(const mrt_sample *s) {
    if (s->distance < 0 || s->length <= 0) return 0;
    if (s->distance >= s->length) return 1000;
    return (int)((int64_t)s->distance * 1000 / s->length);
}

/* First crossings only. A rewind, skipped lap or race change forgets the comparison. */
static void mrt_update_pace(mrt_pace *p, const mrt_sample *s) {
    if (!p->valid || p->level != s->level || s->ticks < p->ticks ||
        s->lap < p->lap || s->lap > p->lap + 1) {
        memset(p, 0, sizeof *p);
        p->level = s->level;
        p->lap = s->lap;
        p->valid = 1;
    }
    p->ticks = s->ticks;
    if (p->lap != s->lap) {
        memcpy(p->marks[1], p->marks[0], sizeof p->marks[1]);
        memset(p->marks[0], 0, sizeof p->marks[0]);
        p->lap = s->lap;
        p->comparison = p->sector = 0;
    }
    int sector = mrt_fraction(s) * MRT_SECTORS / 1000;
    if (sector > p->sector && sector < MRT_SECTORS && s->elapsed) {
        p->sector = sector;
        p->marks[0][sector] = s->elapsed;
        p->comparison = p->marks[1][sector] > 0;
        p->delta = (int)s->elapsed - (int)p->marks[1][sector];
    }
}

static void mrt_draw_coach(void) {
    static mrt_pace pace;
    mrt_sample s;
    if (kr_overlay_is_online() || !mrt_sample_race(&s) || s.humans != 1) {
        pace.valid = 0;
        return;
    }
    if (s.paused) return;
    uint32_t accent = 0x76f0e3ffu;
    char left[36], right[36];
    int fraction;
    if (s.arena) {
        pace.valid = 0;
        snprintf(left, sizeof left, "%02d / 30", s.coins);
        snprintf(right, sizeof right, "%s", mrt_bearing(&s));
        fraction = s.coins * 1000 / 30;
        accent = 0xffd05dffu;
    } else {
        if (s.lap >= 3) return;
        mrt_update_pace(&pace, &s);
        fraction = mrt_fraction(&s);
        snprintf(left, sizeof left, "LAP  %d%%", fraction / 10);
        if (pace.comparison) {
            unsigned tenths = ((unsigned)abs(pace.delta) + 3u) / 6u;
            snprintf(right, sizeof right, "%c%u.%u S", tenths == 0 ? ' ' : pace.delta < 0 ? '-' : '+',
                     tenths / 10, tenths % 10);
            if (pace.delta > 0) accent = 0xffb997ffu;
        } else {
            snprintf(right, sizeof right, "%u:%02u.%u", s.elapsed / 3600, s.elapsed / 60 % 60, s.elapsed / 6 % 10);
        }
    }
    kr_overlay_rect(184, 418, 272, 38, 0x06112cdbu);
    kr_overlay_rect(184, 418, 3, 38, accent);
    kr_overlay_rect(198, 445, 244, 3, 0xa8c0e359u);
    kr_overlay_rect(198, 445, (float)fraction * 0.244f, 3, accent);
    kr_overlay_text(198, 426, 2, 0xf5f9ffffu, left);
    kr_overlay_text(441 - 12.0f * (float)strlen(right), 426, 2, accent, right);
}

static void mrt_coach_init(void) {
    if (!kr_overlay_is_player()) return;
    kr_overlay_agent_observer(mrt_observe);
    const char *opt = getenv("OMRT_COACH");
    if (!kr_overlay_classic_mode() && !kr_overlay_is_online() && opt && !strcmp(opt, "1"))
        kr_overlay_register(mrt_draw_coach, NULL, NULL);
}
#endif
