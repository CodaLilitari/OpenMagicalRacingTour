/* Tests of cleanroom/sight.c on made-up cameras and levels, without a game. Every number here comes from the written
 * description of the ten routines (cleanroom/sight.md), above all from its section 8. tests/test_cleanroom.py runs it.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kr/kr_port.h"
#include "sight.h"

/* ---- as much of a console as the ten need ------------------------------------------------------- */

static uint8_t memory[1u << 24];
uint8_t *kr_ram = memory;
uint8_t kr_ocram[8192], *kr_p4;
uint8_t kr_ram_pages[4096];
uint64_t kr_cycles, kr_next_event = UINT64_MAX;
kr_port_holder kr_port_held[4096];
uint32_t kr_port_running[KR_PORT_DEEPEST], kr_port_outermost, kr_port_stack, kr_port_entry;
unsigned kr_port_depth;
int kr_port_off;
void (*kr_port_saver)(kr_ctx *c);
float (*kr_port_given)(int n, float otherwise);
void (*kr_port_given_room)(uint32_t at, uint32_t bytes);
void kr_port_event(kr_ctx *c, uint32_t entry) { (void)c; (void)entry; }
void kr_port_save_here(kr_ctx *c, uint32_t pc) { (void)c; (void)pc; }
_Noreturn void kr_port_nothing_at(uint32_t a) { printf("nothing at %08x\n", a); exit(1); }
_Noreturn void kr_port_too_deep(uint32_t a) { printf("too deep at %08x\n", a); exit(1); }

#define TEN(X) X(8c06d2a0) X(8c06d3e0) X(8c06d660) X(8c0852e0) X(8c06fcc0) X(8c070040) X(8c0703e0) X(8c070580) X(8c0706a0) X(8c070900)
#define OURS(a) void f_##a(kr_ctx *c); void f_##a(kr_ctx *c) { (void)c; } void port_##a(kr_ctx *c);
TEN(OURS)

static int extra_left, extra_right;
int sight_extra(int *left, int *right) {
    *left = extra_left;
    *right = extra_right;
    return extra_left > 0 || extra_right > 0;
}

/* What the ten call: ours goes to ours, and everything else is noted down. */
static struct { uint32_t address, r4, r5; uint64_t at; int in_sight; } called[4096];
static unsigned calls;
static uint64_t began;
static void (*on_call)(kr_ctx *c, uint32_t address);
static int watch_inner;                          /* also note calls of the ten by the ten */
void kr_port_call(kr_ctx *c, uint32_t address) {
    int ours = 0;
#define IS(a) if (address == 0x##a##u) ours = 1;
    TEN(IS)
    if ((!ours || watch_inner) && calls < 4096) {
        called[calls].address = address;
        called[calls].r4 = c->r[4];
        called[calls].r5 = c->r[5];
        called[calls++].at = kr_cycles - began;
    }
#define GO(a) if (address == 0x##a##u) port_##a(c);
    TEN(GO)
    if (!ours && on_call) on_call(c, address);
}

/* ---- small helpers -------------------------------------------------------------------------------- */

static int failed, checked;
static void is(const char *what, long long got, long long want) {
    checked++;
    if (got == want) return;
    if (failed++ < 40) printf("%s: %lld, not %lld\n", what, got, want);
}
static void put16(uint32_t a, int v) { int16_t s = (int16_t)v; memcpy(memory + (a & 0xFFFFFF), &s, 2); }
static void put32(uint32_t a, uint32_t v) { memcpy(memory + (a & 0xFFFFFF), &v, 4); }
static void put8(uint32_t a, unsigned v) { memory[a & 0xFFFFFF] = (uint8_t)v; }
static int get16(uint32_t a) { int16_t s; memcpy(&s, memory + (a & 0xFFFFFF), 2); return s; }
static uint32_t get32(uint32_t a) { uint32_t v; memcpy(&v, memory + (a & 0xFFFFFF), 4); return v; }
static float getf(uint32_t a) { float v; memcpy(&v, memory + (a & 0xFFFFFF), 4); return v; }
static void put3(uint32_t a, int x, int y, int z) { put16(a, x); put16(a + 2, y); put16(a + 4, z); }
static void is3(const char *what, uint32_t a, int x, int y, int z) {
    char name[96];
    snprintf(name, sizeof name, "%s x", what); is(name, get16(a), x);
    snprintf(name, sizeof name, "%s y", what); is(name, get16(a + 2), y);
    snprintf(name, sizeof name, "%s z", what); is(name, get16(a + 4), z);
}

static kr_ctx context;
static uint64_t run(void (*routine)(kr_ctx *), uint32_t r4, uint32_t r5, uint32_t r6, uint32_t r7) {
    kr_ctx *c = &context;
    c->r[4] = r4; c->r[5] = r5; c->r[6] = r6; c->r[7] = r7;
    c->r[15] = 0x8CFF0000u;
    calls = 0;
    began = kr_cycles;
    routine(c);
    is("the stack pointer comes back", c->r[15], 0x8CFF0000u);
    is("nothing is left running", kr_port_depth, 0);
    return kr_cycles - began;
}

/* Not an enum: with Microsoft's rules that is a signed 32-bit number, and these would be negative. */
#define GAME 0x8C200000u
#define LEVEL 0x8C220000u
#define GROUND 0x8C221000u
#define MATRIX 0x8C222000u
#define SPHERE 0x8C222100u
#define LIGHTS 0x8C222800u
#define LIST 0x8C223000u
#define NODES 0x8C230000u
#define THINGS 0x8C260000u
#define CAMERA 0x8C1CDE84u
static const uint32_t CAMERAS[4] = { 0x8C1CDE84u, 0x8C1CDFB8u, 0x8C1CDB9Cu, 0x8C1CDCD0u };

static void fresh(int views) {
    memset(memory, 0, sizeof memory);
    extra_left = extra_right = 0;
    on_call = NULL;
    watch_inner = 0;
    put32(0x8C12380C, GAME);
    put32(0x8C13D094, (uint32_t)views);
    put32(GAME + 0x60, LEVEL);
    put32(LEVEL, GROUND);
    for (int v = 0; v < 4; v++) put32(CAMERAS[v] + 0x7C, (uint32_t)v);
}
static void set_camera(uint32_t camera, const int m[9], int x, int y, int z, int zoom, int range) {
    for (int i = 0; i < 9; i++) put16(MATRIX + 2u * (unsigned)i, m[i]);
    put32(camera + 0x70, MATRIX);
    put3(camera, x, y, z);
    put32(camera + 0x74, (uint32_t)range);
    put32(camera + 0x78, (uint32_t)zoom);
    run(port_8c06d2a0, camera, 0, 0, 0);
    run(port_8c06d660, camera, 0, 0, 0);
}
static const int A[9] = { 4096, 0, 0, 0, 0, 4096, 0, -4096, 0 };
static const int B[9] = { 3547, 356, -2017, 2048, -616, 3493, 0, -4034, -711 };
static void camera_a(void) { fresh(1); set_camera(CAMERA, A, 100, -200, 50, 190, 12200); }
static void camera_b(void) { fresh(2); set_camera(CAMERA, B, -1234, 567, 89, 145, 6000); }

static int in_sight(int x, int y, int z, int radius) {
    put3(SPHERE, x, y, z);
    put16(SPHERE + 6, radius);
    run(port_8c0703e0, SPHERE, CAMERA, 0, 0);
    return (int)context.r[0];
}

/* ---- the camera ------------------------------------------------------------------------------------ */

static void directions(void) {
    static const int want[][6] = {              /* views, zoom, left x and z, top y and z */
        { 1, 140, 2697, 3082, 3109, 2665 }, { 1, 145, 2750, 3035, 3155, 2611 }, { 1, 150, 2801, 2987, 3198, 2558 },
        { 1, 190, 3133, 2638, 3463, 2187 }, { 1, 195, 3166, 2597, 3488, 2146 }, { 1, 200, 3198, 2558, 3512, 2107 },
        { 1, 320, 3663, 1831, 3835, 1438 }, { 2, 140, 2697, 3082, 3556, 2032 }, { 2, 145, 2750, 3035, 3586, 1978 },
        { 2, 150, 2801, 2988, 3614, 1927 }, { 2, 320, 3663, 1831, 3973, 993 }, { 3, 190, 3133, 2638, 3463, 2187 },
        { 4, 190, 3133, 2638, 3463, 2187 },
    };
    for (unsigned i = 0; i < sizeof want / sizeof want[0]; i++) {
        fresh(want[i][0]);
        put32(CAMERA + 0x78, (uint32_t)want[i][1]);
        run(port_8c06d2a0, CAMERA, 0, 0, 0);
        is3("ahead", CAMERA + 0x80, 0, 0, 4096);
        is3("left", CAMERA + 0x88, want[i][2], 0, want[i][3]);
        is3("right", CAMERA + 0x90, -want[i][2], 0, want[i][3]);
        is3("top", CAMERA + 0x98, 0, want[i][4], want[i][5]);
        is3("bottom", CAMERA + 0xA0, 0, -want[i][4], want[i][5]);
    }
    fresh(1);
    run(port_8c06d2a0, CAMERA, 0, 0, 0);
    for (unsigned d = 0x80; d <= 0xA0; d += 8) is3("zoom 0", CAMERA + d, 0, 0, 4096);
}

static void prices(void) {
    static const int one[][3] = { { 0, 81, 1948 }, { 82, 108, 1940 }, { 109, 165, 1932 }, { 166, 221, 1966 }, { 222, 263, 2000 },
                                  { 264, 351, 1992 }, { 352, 391, 1984 }, { 392, 522, 2018 }, { 523, 810, 2052 } };
    static const int two[][3] = { { 0, 63, 1880 }, { 64, 120, 1914 }, { 121, 127, 1906 }, { 128, 188, 1940 }, { 189, 241, 1974 },
                                  { 242, 278, 1966 }, { 279, 377, 1958 }, { 378, 401, 1992 }, { 402, 556, 2026 }, { 557, 803, 2018 },
                                  { 804, 815, 2052 } };
    for (int views = 1; views <= 4; views++) {
        fresh(views);
        const int (*table)[3] = views == 2 ? two : one;
        for (unsigned i = 0; i < (views == 2 ? 11u : 9u); i++)
            for (int zoom = table[i][0]; zoom <= table[i][1]; zoom++)
                for (int sign = -1; sign <= 1; sign += 2) {
                    put32(CAMERA + 0x78, (uint32_t)(sign * zoom));
                    is("the price of the directions", (long long)run(port_8c06d2a0, CAMERA, 0, 0, 0), table[i][2]);
                }
    }
}

static void pyramids(void) {
    camera_a();
    is3("A ahead", CAMERA + 0x10, 0, 4096, 0);
    is3("A left", CAMERA + 0x16, 3133, 2638, 0);
    is3("A right", CAMERA + 0x1C, -3133, 2638, 0);
    is3("A top", CAMERA + 0x30, 0, 2187, -3463);
    is3("A bottom", CAMERA + 0x36, 0, 2187, 3463);
    static const int offsets_a[] = { -200, -53, -206, -150, -65, 0 }, offsets_b[] = { 1075, 270, 1324, 274, 764, 0 };
    for (unsigned i = 0; i < 6; i++) is("A offset", (int32_t)get32(CAMERA + 0x50 + 4 * i), offsets_a[i]);
    camera_b();
    is3("B ahead", CAMERA + 0x10, -2017, 3493, -711);
    is3("B left", CAMERA + 0x16, 886, 3963, -527);
    is3("B right", CAMERA + 0x1C, -3876, 1213, -527);
    is3("B top", CAMERA + 0x30, -663, 1147, -3876);
    is3("B bottom", CAMERA + 0x36, -1286, 2226, 3188);
    for (unsigned i = 0; i < 6; i++) is("B offset", (int32_t)get32(CAMERA + 0x50 + 4 * i), offsets_b[i]);
    is("the price of the pyramid", (long long)run(port_8c06d660, CAMERA, 0, 0, 0), 192);

    /* It follows the zoom a frame late, but not in a wider picture. */
    camera_a();
    put32(CAMERA + 0x78, 200);
    run(port_8c06d2a0, CAMERA, 0, 0, 0);
    put32(CAMERA + 0x78, 190);
    run(port_8c06d660, CAMERA, 0, 0, 0);
    is3("the zoom of the frame before", CAMERA + 0x16, 3198, 2558, 0);
    extra_left = extra_right = 107;
    is("the same price", (long long)run(port_8c06d660, CAMERA, 0, 0, 0), 192);
    is3("the zoom of this frame", CAMERA + 0x16, 2694, 3084, 0);
}

static void spheres(void) {
    static const int a[][4] = { { 100, -450, 50, 250 }, { -2900, 1800, 50, 1006 }, { 3100, 1800, 50, 1006 }, { 100, 1300, 2550, 1312 },
                                { 100, 1300, -2450, 1313 }, { 100, 12400, 50, 400 } };
    static const int b[][4] = { { -1234, 317, 89, 242 }, { 1766, 2567, 89, 2247 }, { -1234, 2067, 2589, 1946 }, { -1234, 2067, -2411, 1130 } };
    camera_a();
    is("straight ahead", in_sight(100, 800, 50, 0), 1);
    for (unsigned i = 0; i < 6; i++)
        for (int more = 0; more < 2; more++) is("a sphere for A", in_sight(a[i][0], a[i][1], a[i][2], a[i][3] + more), more);
    is("a radius has no sign", in_sight(100, -20000, 50, 0xFFFF), 1);
    static const int cost[][5] = { { 100, 800, 50, 0, 72 }, { 100, 12400, 50, 400, 48 }, { 100, 1300, -2450, 1313, 72 }, { -2900, 1800, 50, 1006, 48 } };
    for (unsigned i = 0; i < 4; i++) {
        in_sight(cost[i][0], cost[i][1], cost[i][2], cost[i][3]);
        is("the price of a sphere", (long long)(kr_cycles - began), cost[i][4]);
    }
    camera_b();
    is("straight ahead", in_sight(-1234, 1567, 89, 0), 1);
    for (unsigned i = 0; i < 4; i++)
        for (int more = 0; more < 2; more++) is("a sphere for B", in_sight(b[i][0], b[i][1], b[i][2], b[i][3] + more), more);
}

/* ---- the level -------------------------------------------------------------------------------------- */

static void scenery_block(int i, int kind, int x, int y, int z, int radius) {
    uint32_t at = THINGS + 24u * (unsigned)i;
    put16(at, kind);
    put3(at + 0x0C, x, y, z);
    put16(at + 0x12, radius);
    put32(LEVEL + 0x24, THINGS);
    put32(LEVEL + 0x20, (uint32_t)i + 1);
}
static unsigned scenery(void) {
    run(port_8c06fcc0, LEVEL, CAMERA, 0x11, 0x22);
    return calls;
}
static void distant(void) {
    fresh(1);
    set_camera(CAMERA, A, 0, 0, 0, 190, 100);
    is("no scenery", scenery(), 0);
    static const struct { int fog, kind, y, radius; unsigned painter; } fogs[] = {
        { 4000, 2, 230, 20, 0 }, { 4000, 2, 231, 20, 0x8C06F1A0 }, { 40000, 2, 2480, 20, 0 }, { 40000, 2, 2481, 20, 0x8C06F1A0 },
        { 4000, 6, 230, 20, 0 }, { 4000, 6, 231, 20, 0x8C06F1A0 }, { 4000, 5, 10, 20, 0x8C06F5E0 }, { 4000, 1, 10, 20, 0x8C06F9C0 },
        { 4000, 0, 10, 20, 0x8C064CC0 }, { 4000, 8, 10, 20, 0 }, { 4000, 16, 10, 20, 0x8C064CC0 },
    };
    for (unsigned i = 0; i < sizeof fogs / sizeof fogs[0]; i++) {
        put16(LEVEL + 0x4E, fogs[i].fog);
        scenery_block(0, fogs[i].kind, 0, fogs[i].y, 0, fogs[i].radius);
        is("drawn or not", scenery(), fogs[i].painter != 0);
        if (fogs[i].painter) is("by which routine", called[0].address, fogs[i].painter);
    }
    scenery_block(0, 0, 20000, 1, 0, -1);
    is("a radius has a sign here", scenery(), 0);
    scenery_block(0, 8, 0, 100, 0, 5);
    scenery_block(1, 0, 0, 100, 0, 5);
    is("the second of two", scenery(), 1);
    is("is drawn after", (long long)called[0].at, 345);
    is("and is this one", called[0].r5, THINGS + 24);
    static const int eyes[] = { 0, -5, -16, -17, -32 };     /* in units of 16 these are 0, -1, -1, -2, -2 */
    int first[5];
    for (int e = 0; e < 5; e++) {
        set_camera(CAMERA, A, eyes[e], 0, 0, 190, 100);
        for (first[e] = 0; scenery_block(0, 0, first[e], 100, 0, 1), scenery(); first[e]--) { }
    }
    is("an eye at -5 is where one at -16 is", first[1], first[2]);
    is("an eye at -17 is where one at -32 is", first[3], first[4]);
    is("and those are three different places", (first[1] < first[0]) + (first[3] < first[1]), 2);
}

static uint32_t next_node;
static uint32_t ground_node(int flags, int x, int y, int z, int radius, uint32_t first, uint32_t second) {
    uint32_t at = NODES + 24u * next_node++;
    put3(at, x, y, z);
    put3(at + 6, x, y, z);
    put8(at + 0x0C, (unsigned)flags);
    put16(at + 0x0E, radius);
    put32(at + 0x10, first);
    put32(at + 0x14, second);
    return at;
}
static uint64_t ground(uint32_t root) {
    put32(GROUND, root);
    return run(port_8c070040, GROUND, CAMERA, LIST, 0);
}
static void ground_walks(void) {
    camera_a();
    next_node = 0;
    uint32_t b[4];
    for (int i = 0; i < 4; i++) b[i] = ground_node(2, 100, 800 + i, 50, 10, 0, 0);
    uint32_t left = ground_node(0, 100, 800, 50, 100, b[0], b[1]), right = ground_node(0, 100, 800, 50, 100, b[2], b[3]);
    uint32_t root = ground_node(0, 100, 800, 50, 200, left, right);
    is("the price of seven nodes", (long long)ground(root), 72 + 7 * 48 + 6 * 209);
    is("four blocks", get32(LIST), 4);
    for (unsigned i = 0; i < 4; i++) is("in order", get32(LIST + 4 + 4 * i), b[i]);
    for (unsigned i = 0; i < 28; i++) is("the 28 bytes", memory[0x1A8170 + i], memory[(CAMERA & 0xFFFFFF) + 0x1C + i]);
    put8(left + 0x0C, 4);
    ground(root);
    is("two are switched off in view 0", get32(LIST), 2);
    is("the third is the first", get32(LIST + 4), b[2]);
    put32(CAMERA + 0x7C, 1);
    ground(root);
    is("but not in view 1", get32(LIST), 4);
    put32(CAMERA + 0x7C, 0);
    put8(left + 0x0C, 0);
    put16(left + 0x0E, 1);
    put3(left, 9000, 800, 50);
    put3(left + 6, 9000, 800, 50);
    ground(root);
    is("what is below a node out of sight is not looked at", get32(LIST), 2);

    camera_a();
    next_node = 0;
    uint32_t one = ground_node(2, 100, 800, 50, 0, 0, 0);
    is("one block", (long long)ground(one), 120);
    is("one block", get32(LIST), 1);
    put3(one, -2900, 1800, 50);
    put3(one + 6, -2900, 1800, 50);
    is("refused by left", (long long)ground(one), 96);
    is("nothing", get32(LIST), 0);
    put32(0x8C1A8134, 77);
    put8(one + 0x0C, 6);
    is("switched off", (long long)ground(one), 72);
    is("no node was tested", get32(0x8C1A8134), 77);
    put8(one + 0x0C, 2);
    put3(one, 3100, 1800, 50);
    put3(one + 6, 3100, 1800, 50);
    ground(one);
    is("the last distance to the right", (int32_t)get32(0x8C1A8134), -1212);

    camera_a();                                         /* the middle of -3 and 0 is -2 */
    next_node = 0;
    one = ground_node(2, 0, 800, 50, 0, 0, 0);
    int edge = 0;
    for (;; edge--) {                                   /* the first place to the left that is out of sight */
        put16(one, edge);
        put16(one + 6, edge);
        ground(one);
        if (!get32(LIST)) break;
    }
    put16(one + 6, edge + 1);                           /* half a unit to the right of it, which is rounded down to it */
    ground(one);
    is("halves are rounded down", get32(LIST), 0);
    put16(one, edge + 1);
    ground(one);
    is("a whole unit is in sight", get32(LIST), 1);

    camera_a();                                         /* 1,100 blocks and room for 1,024 */
    next_node = 0;
    uint32_t top = ground_node(2, 100, 800, 50, 10, 0, 0), last = top;
    for (int i = 1; i < 300; i++) top = ground_node(0, 100, 800, 50, 10, top, last = ground_node(2, 100, 800, 50, 10, 0, 0));
    put32(LIST + 4 + 4 * 1024, 0x12345678);
    uint32_t bunch = top;
    for (int i = 0; i < 3; i++) bunch = ground_node(0, 100, 800, 50, 10, bunch, top);
    ground(bunch);
    is("the list is full", get32(LIST), 1024);
    is("and what follows is left alone", get32(LIST + 4 + 4 * 1024), 0x12345678);
    (void)last;
}

/* ---- placed objects and lights ----------------------------------------------------------------------- */

static uint32_t object(int i, int x, int y, int z, int radius, uint32_t flags) {
    uint32_t at = THINGS + 0x100u * (unsigned)i, definition = at + 0x20, list = at + 0x40, model = at + 0x50;
    put32(at, definition);
    put32(definition + 0x10, list);
    put32(list, model);
    put16(model + 0x26, radius);
    put3(at + 0x10, x, y, z);
    put32(at + 0x18, flags);
    return at;
}
static uint32_t compartment(int n, int objects, int lights) {
    uint32_t at = NODES + 0x4000u + 0x1000u * (unsigned)n;
    put3(at, 100, 800, 50);
    put16(at + 6, 500);
    put16(at + 0x0E, 0);
    put32(at + 8, at + 0x100);
    put16(at + 0x0C, objects);
    put32(at + 0x10, at + 0x400);
    put16(at + 0x14, lights);
    return at;
}
static void marks_the_third(kr_ctx *c, uint32_t address) {
    (void)c;
    if (address == 0x8C0883A0 && calls == 1) put32(THINGS + 0x200 + 0x18, 8);
}
static void shortens_the_range(kr_ctx *c, uint32_t address) {
    (void)c;
    if (address == 0x8C0883A0) put32(CAMERA + 0x74, 10);
}
static void into_a_list(kr_ctx *c, uint32_t address) {
    if (address != 0x8C0B4F40) return;
    uint32_t head = c->r[4], light = c->r[5];
    put32(light + 4, get32(head + 4));
    put32(light, head);
    put32(head + 4, light);
}
static void objects_and_lights(void) {
    camera_a();
    put32(0x8C1CE0F0, 5);
    put32(0x8C1CE0F4, 6);
    is("no object tree", (long long)run(port_8c070900, GROUND, CAMERA, LIGHTS, 0), 24);
    is("the light record is left alone", get32(0x8C1CE0F0), 5);
    is("and the camera", get32(0x8C1CE0F4), 6);

    uint32_t room = compartment(0, 5, 0);
    static const uint32_t flags[] = { 8, 0x10, 0x8000, 0x10000, 0 };
    for (int i = 0; i < 5; i++) put32(room + 0x100 + 4u * (unsigned)i, object(i, 100, 800, 50, 10, flags[i]));
    put32(THINGS + 0x400, 0);                           /* the last has no definition */
    put32(GROUND + 0x4C, room);
    is("the price of five objects and one test", (long long)run(port_8c070900, GROUND, CAMERA, LIGHTS, 0), 24 + 72 + 24 + 4 * 48 + 72);
    is("one of five is created", calls, 1);
    is("the one that is switched off elsewhere", called[0].r4, THINGS + 0x300);
    is("with its camera", called[0].r5, CAMERA);

    for (int i = 0; i < 3; i++) object(i, 100, 800, 50, 10, 0);
    put16(room + 0x0C, 3);
    on_call = marks_the_third;
    run(port_8c070900, GROUND, CAMERA, LIGHTS, 0);
    is("creating the first settles the third", calls, 2);
    for (int i = 0; i < 3; i++) object(i, 100, 800, 50, 10, 0);
    on_call = shortens_the_range;
    run(port_8c070900, GROUND, CAMERA, LIGHTS, 0);
    is("creating the first shortens the range", calls, 1);

    camera_a();
    room = compartment(0, 0, 6);
    static const unsigned kinds[] = { 0x40, 0x40, 0x40, 0xC0, 0, 0x50 };
    uint32_t light[6];
    for (unsigned i = 0; i < 6; i++) {
        put32(room + 0x400 + 4 * i, light[i] = THINGS + 0x40 * i);
        put8(light[i] + 0x0B, kinds[i]);
    }
    put32(LIGHTS + 0x294 + 4, LIGHTS + 0x294);
    put32(LIGHTS + 0x3D0 + 4, LIGHTS + 0x3D0);
    put32(GROUND + 0x4C, room);
    on_call = into_a_list;
    is("the price of six lights", (long long)run(port_8c070900, GROUND, CAMERA, LIGHTS, 0), 24 + 72 + 24 + 5 * 31);
    is("four lights are put to use", calls, 4);
    uint32_t at = get32(LIGHTS + 0x294 + 4);
    for (int i = 3; i >= 0; i--, at = get32(at + 4)) is("the last one first", at, light[i]);
    is("none in the other list", get32(LIGHTS + 0x3D0 + 4), LIGHTS + 0x3D0);
    static const unsigned after[] = { 0x50, 0x50, 0x50, 0xD0, 0, 0x50 };
    for (unsigned i = 0; i < 6; i++) is("the mark", memory[(light[i] + 0x0B) & 0xFFFFFF], after[i]);

    camera_a();                                         /* a root and two compartments */
    uint32_t root = NODES, one = compartment(1, 0, 0), two = compartment(2, 0, 0);
    put3(root, 100, 800, 50);
    put16(root + 6, 900);
    put16(root + 0x0E, 1);
    put32(root + 0x14, one);
    put32(root + 0x18, two);
    watch_inner = 1;
    run(port_8c0706a0, root, CAMERA, 0, 0);
    is("two compartments", calls, 2);
    is("the first of them", called[0].r4, one);
    is("is looked after at", (long long)called[0].at, 357);
}

/* ---- views, the zoom, the wider picture --------------------------------------------------------------- */

static void view_table(int views) {
    static const int parts[3][4][4] = { { { 0, 0, 640, 480 } }, { { 0, 0, 640, 240 }, { 0, 240, 640, 240 } },
                                        { { 0, 0, 320, 240 }, { 320, 0, 320, 240 }, { 0, 240, 320, 240 }, { 320, 240, 320, 240 } } };
    for (int v = 0; v < views; v++) {
        const int *p = parts[views > 2 ? 2 : views - 1][v];
        uint32_t at = 0x8C1CEEA0u + 208u * (unsigned)v + 0xC0u;
        for (unsigned i = 0; i < 4; i++) put16(at + 2 * i, p[i]);
        put16(at + 8, p[2] / 2);
        put16(at + 10, p[3] / 2);
    }
}
static void limits(const char *what, int left, int right, int top, int bottom) {
    is(what, (long long)getf(0x8C0100AC), left);
    is(what, (long long)getf(0x8C0100B0), right);
    is(what, (long long)getf(0x8C0100B4), top);
    is(what, (long long)getf(0x8C0100B8), bottom);
}
static void views_and_zoom(void) {
    fresh(2);
    view_table(2);
    put32(GAME + 0x28, 1024);
    put32(GAME + 0x3C, 0x8C400000);
    put32(GAME + 0x17DC0, 1);
    is("the price of a view", (long long)run(port_8c0852e0, 1, 0, 0, 0), 24);
    is("its depth table", get32(GAME + 0x38), 0x8C400000 + 28672);
    is("its number", get32(0x8C13D09C), 1);
    is("its centre", get32(0x8C1A9574), 320);
    is("its centre", get32(0x8C1A8CF0), 360);
    is("its centre", (long long)getf(0x8C0100A4), 320);
    is("its centre", (long long)getf(0x8C0100A8), 360);
    limits("the limits of the second of two", 0, 639, 240, 479);
    put32(0x8C1A9574, 9);
    run(port_8c0852e0, 1, 0, 0, 0);
    is("the centre is set again", get32(0x8C1A9574), 320);
    fresh(4);
    view_table(4);
    run(port_8c0852e0, 3, 0, 0, 0);
    limits("the limits of the last of four", 320, 639, 240, 479);
    extra_left = extra_right = 107;
    run(port_8c0852e0, 3, 0, 0, 0);
    limits("the last of four, wider", 320, 754, 240, 480);
    run(port_8c0852e0, 0, 0, 0, 0);
    limits("the first of four, wider", -115, 320, 0, 240);

    fresh(1);
    set_camera(CAMERA, A, 0, 0, 0, 190, 1000);
    run(port_8c06d3e0, CAMERA, 145, 0, 0);
    is("the zoom", get32(0x8C1A9578), 145);
    is("the zoom", (long long)getf(0x8C0100A0), 145);
    is("half of it", get32(0x8C1A89C8), 72);
    is("half of it", (long long)getf(0x8C0100C4), 72);
    is("the fog table is made again", called[0].address, 0x8C08E700);
    is("for this level", called[0].r4, LEVEL);
    is3("with new directions", CAMERA + 0x88, 2750, 0, 3035);
    run(port_8c06d3e0, CAMERA, (uint32_t)-3, 0, 0);
    is("half of -3", (int32_t)get32(0x8C1A89C8), -1);
}

static double chance(void) { return rand() / (RAND_MAX + 1.0); }
static void any_matrix(int m[9]) {
    double q[4], n = 0;
    for (int i = 0; i < 4; i++) q[i] = 2 * chance() - 1, n += q[i] * q[i];
    n = sqrt(n);
    for (int i = 0; i < 4; i++) q[i] /= n;
    double w = q[0], x = q[1], y = q[2], z = q[3];
    double r[9] = { 1 - 2 * (y * y + z * z), 2 * (x * y - w * z), 2 * (x * z + w * y), 2 * (x * y + w * z), 1 - 2 * (x * x + z * z),
                    2 * (y * z - w * x), 2 * (x * z - w * y), 2 * (y * z + w * x), 1 - 2 * (x * x + y * y) };
    for (int i = 0; i < 9; i++) m[i] = (int)lrint(r[i] * 4096);
}

/* Any point that falls on the wider picture must be in sight, with a radius of 1, or of 3 for the distant scenery. */
static void wider(void) {
    static const int want[][8] = {              /* views, zoom, then x and z of left for 99, 107, 232 and 240 more */
        { 1, 140, 2246, 3425, 2216, 3443 }, { 1, 190, 2723, 3059, 2694, 3084 }, { 1, 200, 2800, 2988, 2772, 3014 },
        { 1, 320, 3407, 2273, 3387, 2302 }, { 2, 140, 2246, 3425, 2216, 3443 }, { 2, 150, 2354, 3351, 2325, 3371 },
    };
    static const int top[][2] = { { 3066, 2716 }, { 3429, 2238 }, { 3481, 2158 }, { 3819, 1479 }, { 3512, 2107 }, { 3574, 2001 } };
    for (unsigned i = 0; i < 6; i++)
        for (int more = 0; more < 2; more++) {
            fresh(want[i][0]);
            put32(CAMERA + 0x78, (uint32_t)want[i][1]);
            extra_left = extra_right = more ? 107 : 99;
            run(port_8c06d2a0, CAMERA, 0, 0, 0);
            is3("left of a wider picture", CAMERA + 0x88, want[i][2 + 2 * more], 0, want[i][3 + 2 * more]);
            is3("right of it", CAMERA + 0x90, -want[i][2 + 2 * more], 0, want[i][3 + 2 * more]);
            is3("top of it", CAMERA + 0x98, 0, top[i][0], top[i][1]);
            is3("bottom of it", CAMERA + 0xA0, 0, -top[i][0], top[i][1]);
        }
    camera_a();
    extra_left = 107;
    run(port_8c06d2a0, CAMERA, 0, 0, 0);
    is3("only the left side moves", CAMERA + 0x90, -3133, 0, 2638);
    view_table(1);
    run(port_8c0852e0, 0, 0, 0, 0);
    limits("only the left side moves", -115, 639, 0, 480);
    extra_right = 107;
    run(port_8c0852e0, 0, 0, 0, 0);
    limits("16:9", -115, 754, 0, 480);

    static const int widths[] = { 107, 240, 384, 1 };
    long points = 0, lost = 0, narrow = 0, lost_scenery = 0;
    srand(1);
    for (int camera = 0; camera < 4000; camera++) {
        int m[9], zoom = 140 + rand() % 181, range = 3000 + rand() % 9001, width = widths[camera % 4], views = 1 + camera % 2;
        any_matrix(m);
        int ex = rand() % 16001 - 8000, ey = rand() % 16001 - 8000, ez = rand() % 4001 - 2000;
        fresh(views);
        extra_left = extra_right = width;
        set_camera(CAMERA, m, ex, ey, ez, zoom, range);
        double high = views == 2 ? 120 : 240;
        for (int p = 0; p < 60; p++) {
            double sx = chance() * (640 + 2 * width) - width - 320, sy = (2 * chance() - 1) * high;
            if (p % 3 == 0) sx = (rand() & 1 ? 1 : -1) * (320 + width - chance());             /* close to an edge */
            double d = 5 + chance() * (range - 40), cx = sx * d / (2.0 * zoom), cy = sy * d / (2.0 * zoom), at[3];
            for (int i = 0; i < 3; i++) at[i] = (m[3 * i] * cx + m[3 * i + 1] * cy + m[3 * i + 2] * d) / 4096;
            int w[3] = { ex + (int)lrint(at[0]), ey + (int)lrint(at[1]), ez + (int)lrint(at[2]) };
            if (abs(w[0]) > 32767 || abs(w[1]) > 32767 || abs(w[2]) > 32767) continue;
            double v[3] = { w[0] - ex, w[1] - ey, w[2] - ez }, k[3];                            /* where it really is */
            for (int i = 0; i < 3; i++) k[i] = (m[i] * v[0] + m[3 + i] * v[1] + m[6 + i] * v[2]) / 4096;
            if (k[2] < 1 || k[2] > range - 8) continue;
            double px = 2.0 * zoom * k[0] / k[2], py = 2.0 * zoom * k[1] / k[2];
            if (fabs(px) > 320 + width || fabs(py) > high) continue;
            points++;
            narrow += fabs(px) > 320;
            lost += !in_sight(w[0], w[1], w[2], 1);
        }
        for (int p = 0; p < 20; p++) {                  /* the same for scenery, which is far away and in units of 16 */
            double sx = chance() * (640 + 2 * width) - width - 320, sy = (2 * chance() - 1) * high;
            double d = 400 + chance() * 20000, cx = sx * d / (2.0 * zoom), cy = sy * d / (2.0 * zoom), at[3];
            for (int i = 0; i < 3; i++) at[i] = (m[3 * i] * cx + m[3 * i + 1] * cy + m[3 * i + 2] * d) / 4096;
            int w[3] = { (int)lrint((ex + at[0]) / 16), (int)lrint((ey + at[1]) / 16), (int)lrint((ez + at[2]) / 16) };
            double v[3] = { 16.0 * w[0] - ex, 16.0 * w[1] - ey, 16.0 * w[2] - ez }, k[3];
            for (int i = 0; i < 3; i++) k[i] = (m[i] * v[0] + m[3 + i] * v[1] + m[6 + i] * v[2]) / 4096;
            if (k[2] < 1) continue;
            double px = 2.0 * zoom * k[0] / k[2], py = 2.0 * zoom * k[1] / k[2];
            if (fabs(px) > 320 + width || fabs(py) > high) continue;
            points++;
            scenery_block(0, 0, w[0], w[1], w[2], 3);
            lost_scenery += scenery() != 1;
        }
    }
    is("points of the wider picture that are out of sight", lost, 0);
    is("scenery of the wider picture that is out of sight", lost_scenery, 0);
    is("enough points", points > 150000 && narrow > 40000, 1);
    printf("%ld points of wider pictures, %ld of them beyond 4:3\n", points, narrow);
}

/* ---- the report ------------------------------------------------------------------------------------------ */

static long number_after(const char *text, const char *name) {
    const char *at = strstr(text, name);
    return at ? strtol(at + strlen(name), NULL, 10) : -1;
}
static void report(void) {
    static uint8_t before[sizeof memory];
    char line[8192], part[1024];
    fresh(1);
    memset(line, 'x', sizeof line);
    int length = sight_report(&context, line, sizeof line);
    is("the report without a level", (long long)strlen(line), length);

    camera_a();
    next_node = 0;
    uint32_t in = ground_node(2, 100, 800, 50, 10, 0, 0), out = ground_node(2, -2900, 1800, 50, 1006, 0, 0);
    uint32_t off = ground_node(6, 100, 800, 50, 10, 0, 0), below = ground_node(2, 100, 800, 50, 10, 0, 0);
    uint32_t closed = ground_node(0, 100, 12400, 50, 400, below, below);
    put32(GROUND, ground_node(0, 100, 800, 50, 5000, ground_node(0, 100, 800, 50, 5000, in, out), ground_node(0, 100, 800, 50, 5000, off, closed)));
    scenery_block(0, 0, 6, 100, 3, 5);
    scenery_block(1, 8, 6, 100, 3, 5);
    uint32_t room = compartment(0, 5, 0);
    static const uint32_t flags[] = { 8, 0x10, 0x8000, 0x10000, 0 };
    for (int i = 0; i < 5; i++) put32(room + 0x100 + 4u * (unsigned)i, object(i + 8, 100, 800, 50, 10, flags[i]));
    put32(GROUND + 0x4C, room);
    put32(0x8C1CE0F0, LIGHTS);
    put32(LIGHTS + 0x294 + 4, LIGHTS + 0x294);
    put32(LIGHTS + 0x3D0 + 4, LIGHTS + 0x3D0);
    memcpy(before, memory, sizeof memory);
    uint64_t at = kr_cycles;
    length = sight_report(&context, line, sizeof line);
    is("the report takes no time", (long long)(kr_cycles - at), 0);
    is("and writes nothing", memcmp(before, memory, sizeof memory), 0);
    is("its length", (long long)strlen(line), length);
    static const struct { const char *name, *what; int want; } wants[] = {
        { "\"ground_blocks\"", "\"reached\":", 3 }, { "\"ground_blocks\"", "\"listed\":", 1 }, { "\"ground_blocks\"", "\"left\":", 1 },
        { "\"ground_blocks\"", "\"off\":", 1 }, { "\"ground_nodes\"", "\"reached\":", 4 }, { "\"ground_nodes\"", "\"passed\":", 3 },
        { "\"ground_nodes\"", "\"far\":", 1 }, { "\"scenery\"", "\"reached\":", 2 }, { "\"scenery\"", "\"drawn\":", 1 },
        { "\"scenery\"", "\"off\":", 1 }, { "\"compartments\"", "\"passed\":", 1 }, { "\"placed_objects\"", "\"reached\":", 5 },
        { "\"placed_objects\"", "\"in_sight\":", 2 }, { "\"placed_objects\"", "\"exists_or_done\":", 2 },
        { "\"placed_objects\"", "\"off\":", 1 }, { "", "\"blocks_in_tree\":", 5 },
    };
    for (unsigned i = 0; i < sizeof wants / sizeof wants[0]; i++) {
        const char *from = strstr(line, wants[i].name);
        snprintf(part, sizeof part, "report %s %s", wants[i].name, wants[i].what);
        is(part, from ? number_after(from, wants[i].what) : -2, wants[i].want);
    }
    char little[40];
    is("a short buffer: the whole length", sight_report(&context, little, sizeof little), length);
    is("a short buffer: the end", (long long)strlen(little), sizeof little - 1);
}

int main(void) {
    directions();
    prices();
    pyramids();
    spheres();
    distant();
    ground_walks();
    objects_and_lights();
    views_and_zoom();
    wider();
    report();
    printf("%d of %d checks failed\n", failed, checked);
    return failed != 0;
}
