/* What the camera can see: which scenery blocks, ground blocks, placed objects and lights of a
 * level are in a view. Ten routines of the game, in C.
 *
 * The one idea: a camera has a "view volume", five directions with an offset each and a view
 * range. A sphere is judged against it (judge), and every routine that asks "can this be seen?"
 * asks that one function. The rest is who is asked about, in which order, and what it costs.
 *
 * From top to bottom: numbers and memory, the view volume, the things of the world, the camera
 * (directions and screen), the walks through the level, the ten routines, the testers' report.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "kr/kr_port.h"
#include "sight.h"

/* ---- places in the game's memory ------------------------------------------------------------ */

#define GAME_RECORD_WORD   0x8C12380Cu
#define VIEW_COUNT         0x8C13D094u
#define VIEW_DRAWN         0x8C13D09Cu
#define ZOOM_INT           0x8C1A9578u
#define ZOOM_FLOAT         0x8C0100A0u
#define HALF_ZOOM_INT      0x8C1A89C8u
#define HALF_ZOOM_FLOAT    0x8C0100C4u
#define CENTRE_X_INT       0x8C1A9574u
#define CENTRE_X_FLOAT     0x8C0100A4u
#define CENTRE_Y_INT       0x8C1A8CF0u
#define CENTRE_Y_FLOAT     0x8C0100A8u
#define LIMIT_LEFT         0x8C0100ACu
#define LIMIT_RIGHT        0x8C0100B0u
#define LIMIT_TOP          0x8C0100B4u
#define LIMIT_BOTTOM       0x8C0100B8u
#define LIGHT_RECORD_WORD  0x8C1CE0F0u
#define CAMERA_WORD        0x8C1CE0F4u
#define VIEW_TABLE         0x8C1CEEA0u
#define LEFTOVER_BYTES     0x8C1A8170u   /* 28 bytes of the camera, read when models are drawn */
#define LEFTOVER_RIGHT     0x8C1A8134u   /* read when objects collide */

#define BLOCK_LIST_ROOM    1024
#define DEEPEST_TREE       512
#define SCREEN_WIDTH       640

/* ---- numbers and memory --------------------------------------------------------------------- */

/* value / divisor rounded toward minus infinity; the divisor is positive */
static int32_t floor_div(int64_t value, int32_t divisor) {
    int64_t quotient = value / divisor;
    if (value % divisor != 0 && value < 0) quotient -= 1;
    return (int32_t)quotient;
}

/* the low 16 bits of a number, taken as signed */
static int32_t low_half(int32_t value) {
    int32_t low = (int32_t)((uint32_t)value & 0xFFFFu);
    return low >= 0x8000 ? low - 0x10000 : low;
}

static uint32_t read_u8(uint32_t at) { return *VIEW(uint8_t, at); }
static int32_t read_s16(uint32_t at) { return *VIEW(int16_t, at); }
static uint32_t read_u16(uint32_t at) { return *VIEW(uint16_t, at); }
static int32_t read_s32(uint32_t at) { return *VIEW(int32_t, at); }
static uint32_t read_word(uint32_t at) { return *VIEW(uint32_t, at); }

static void write_u8(uint32_t at, uint32_t value) { *EDIT(uint8_t, at) = (uint8_t)value; }
static void write_s16(uint32_t at, int32_t value) { *EDIT(int16_t, at) = (int16_t)value; }
static void write_u16(uint32_t at, uint32_t value) { *EDIT(uint16_t, at) = (uint16_t)value; }
static void write_s32(uint32_t at, int32_t value) { *EDIT(int32_t, at) = value; }
static void write_word(uint32_t at, uint32_t value) { *EDIT(uint32_t, at) = value; }
static void write_float(uint32_t at, float value) { *EDIT(float, at) = value; }

/* A position or a direction: three int16 in memory. */
typedef struct { int32_t x, y, z; } vec3;

static vec3 read_vec3(uint32_t at) {
    vec3 v = { read_s16(at), read_s16(at + 2u), read_s16(at + 4u) };
    return v;
}

static void write_vec3(uint32_t at, vec3 v) {
    write_s16(at, v.x);
    write_s16(at + 2u, v.y);
    write_s16(at + 4u, v.z);
}

/* D(n, p): a direction (4096 is 1.0) times a position */
static int32_t along(vec3 n, vec3 p) {
    int64_t sum = (int64_t)n.x * p.x + (int64_t)n.y * p.y + (int64_t)n.z * p.z;
    return floor_div(sum, 4096);
}

/* Charges virtual time that is due in one place, in steps of 24 at most. */
static void charge(kr_ctx *c, unsigned cycles) {
    while (cycles > 24u) {
        SPEND(24u);
        cycles -= 24u;
    }
    if (cycles) SPEND(cycles);
}

/* ---- the view volume ------------------------------------------------------------------------ */

/* the five directions of a camera */
enum face { AHEAD, LEFT, RIGHT, TOP, BOTTOM, FACES };

/* where the camera record keeps them */
static const uint32_t IN_CAMERA_SPACE[FACES] = { 0x80u, 0x88u, 0x90u, 0x98u, 0xA0u };
static const uint32_t IN_WORLD[FACES] = { 0x10u, 0x16u, 0x1Cu, 0x30u, 0x36u };
static const uint32_t STORED_OFFSET[FACES] = { 0x50u, 0x54u, 0x58u, 0x5Cu, 0x60u };

typedef struct {
    vec3 inward[FACES];      /* in the world, pointing into the volume */
    int32_t offset[FACES];   /* D(inward, eye) */
    int has_range;
    int32_t range;
} view_volume;

/* What becomes of a thing. The order is that in which the reasons count. */
enum verdict {
    SWITCHED_OFF, BEHIND_EYE, TOO_FAR, PAST_LEFT, PAST_RIGHT, ABOVE_TOP, BELOW_BOTTOM, IN_SIGHT,
    VERDICTS
};

/* The volume as the camera record has it, offsets included. */
static view_volume stored_volume(uint32_t camera) {
    view_volume v;
    for (int f = 0; f < FACES; f++) {
        v.inward[f] = read_vec3(camera + IN_WORLD[f]);
        v.offset[f] = read_s32(camera + STORED_OFFSET[f]);
    }
    v.has_range = 1;
    v.range = read_s32(camera + 0x74u);
    return v;
}

/* The volume with offsets worked out now, from the eye in units of `unit` world units. */
static view_volume volume_from_eye(uint32_t camera, int32_t unit) {
    view_volume v = stored_volume(camera);
    vec3 eye = read_vec3(camera);
    eye.x = floor_div(eye.x, unit);
    eye.y = floor_div(eye.y, unit);
    eye.z = floor_div(eye.z, unit);
    for (int f = 0; f < FACES; f++) v.offset[f] = along(v.inward[f], eye);
    return v;
}

/* The distant scenery is in units of 16 and has no view range. */
static view_volume scenery_volume(uint32_t camera) {
    view_volume v = volume_from_eye(camera, 16);
    v.has_range = 0;
    return v;
}

static int64_t distance_from(const view_volume *v, enum face f, vec3 point) {
    return (int64_t)along(v->inward[f], point) - v->offset[f];
}

/* A sphere is in sight unless it lies wholly outside; touching from outside is outside. */
static enum verdict judge(const view_volume *v, vec3 centre, int32_t radius) {
    int64_t outside = -(int64_t)radius;
    int64_t ahead = distance_from(v, AHEAD, centre);
    if (ahead <= outside) return BEHIND_EYE;
    if (v->has_range && ahead >= (int64_t)v->range + radius) return TOO_FAR;
    if (distance_from(v, LEFT, centre) <= outside) return PAST_LEFT;
    if (distance_from(v, RIGHT, centre) <= outside) return PAST_RIGHT;
    if (distance_from(v, TOP, centre) <= outside) return ABOVE_TOP;
    if (distance_from(v, BOTTOM, centre) <= outside) return BELOW_BOTTOM;
    return IN_SIGHT;
}

/* what a test costs, by how it ended */
static unsigned test_price(enum verdict verdict, int scenery) {
    switch (verdict) {
    case SWITCHED_OFF: return 0u;
    case BEHIND_EYE:
    case TOO_FAR: return 24u;
    case PAST_LEFT:
    case PAST_RIGHT: return scenery ? 48u : 24u;
    default: return 48u;
    }
}

/* ---- the things of the world ---------------------------------------------------------------- */

/* the bit for a view, where `first` is the one for view 0 */
static uint32_t view_bit(uint32_t first, int32_t view) { return first << ((uint32_t)view & 3u); }

/* ground node: the middle of its box */
static vec3 box_middle(uint32_t node) {
    vec3 low = read_vec3(node), high = read_vec3(node + 6u);
    vec3 middle = { floor_div(low.x + high.x, 2), floor_div(low.y + high.y, 2),
                    floor_div(low.z + high.z, 2) };
    return middle;
}

static int is_ground_block(uint32_t node) { return (read_u8(node + 0x0Cu) & 0x02u) != 0; }

static enum verdict judge_ground_node(const view_volume *v, uint32_t node, int32_t view) {
    if (read_u8(node + 0x0Cu) & view_bit(0x04u, view)) return SWITCHED_OFF;
    return judge(v, box_middle(node), (int32_t)read_u16(node + 0x0Eu));
}

/* a sphere record: a light's reach, or one handed to 0x8C0703E0; object nodes begin alike */
static enum verdict judge_sphere(const view_volume *v, uint32_t sphere) {
    return judge(v, read_vec3(sphere), (int32_t)read_u16(sphere + 6u));
}

static enum verdict judge_scenery(const view_volume *v, uint32_t block, int32_t view) {
    if ((uint32_t)read_s16(block) & view_bit(0x08u, view)) return SWITCHED_OFF;
    return judge(v, read_vec3(block + 0x0Cu), read_s16(block + 0x12u));
}

/* Blocks of kind 0x02 are left out where they are nearer than the fog. */
static int nearer_than_fog(const view_volume *v, uint32_t block, uint32_t level) {
    if (!((uint32_t)read_s16(block) & 0x02u)) return 0;
    int32_t fog = (int32_t)(read_u16(level + 0x4Eu) / 16u);
    int32_t radius = read_s16(block + 0x12u);
    return distance_from(v, AHEAD, read_vec3(block + 0x0Cu)) <= (int64_t)fog - radius;
}

/* the routine of the game that draws a scenery block of this kind */
static uint32_t scenery_painter(uint32_t block) {
    uint32_t kind = (uint32_t)read_s16(block);
    if (kind & 0x02u) return 0x8C06F1A0u;
    if (kind & 0x04u) return 0x8C06F5E0u;
    if (kind & 0x01u) return 0x8C06F9C0u;
    return 0x8C064CC0u;
}

/* what stands in the way of a placed object before its sphere is looked at */
enum placed_state { PLACED_SPENT, PLACED_UNDEFINED, PLACED_OFF, PLACED_WAITING };

static enum placed_state state_of_placed(uint32_t object, int32_t view) {
    uint32_t flags = read_word(object + 0x18u);
    if (flags & 0x18u) return PLACED_SPENT;              /* exists already, or done with */
    if (!read_word(object)) return PLACED_UNDEFINED;
    if (flags & view_bit(0x8000u, view)) return PLACED_OFF;
    return PLACED_WAITING;
}

/* definition, its list of addresses, the first model on it, that model's radius */
static uint32_t placed_radius(uint32_t object) {
    uint32_t definition = read_word(object);
    uint32_t list = read_word(definition + 0x10u);
    uint32_t model = read_word(list);
    return read_u16(model + 0x26u);
}

/* ---- the camera: its directions and its part of the screen ---------------------------------- */

/* how far each side of the picture moves out, in pixels; 0 and 0 for the game's own 4:3 */
typedef struct { int32_t left, right; } margins;

static margins picture_margins(void) {
    int left = 0, right = 0;
    if (!sight_extra(&left, &right)) left = right = 0;
    /* 8 more make up for the rounding of the directions */
    margins m = { left > 0 ? left + 8 : 0, right > 0 ? right + 8 : 0 };
    return m;
}

static int is_widened(margins m) { return m.left > 0 || m.right > 0; }

/* the whole part of a square root */
static int64_t whole_root(int64_t n) {
    int64_t root = 0, bit = (int64_t)1 << 62;
    while (bit > n) bit >>= 2;
    while (bit) {
        if (n >= root + bit) {
            n -= root + bit;
            root = (root >> 1) + bit;
        } else {
            root >>= 1;
        }
        bit >>= 2;
    }
    return root;
}

/* (x, y, z) brought to length 4096, each component cut toward zero; z is not 0 */
static vec3 unit_length(int64_t x, int64_t y, int64_t z) {
    int64_t square = x * x + y * y + z * z;
    int64_t length = whole_root(square);
    if (square - length * length > length) length += 1;  /* to the nearest */
    vec3 v = { (int32_t)(x * 4096 / length), (int32_t)(y * 4096 / length),
               (int32_t)(z * 4096 / length) };
    return v;
}

/* Writes the five directions in camera space, for the zoom the record has now. */
static void aim_in_camera_space(uint32_t camera) {
    int two_views = read_s32(VIEW_COUNT) == 2;
    int64_t zoom = low_half(read_s32(camera + 0x78u));
    int64_t side = two_views ? 10 : 15;                  /* K */
    int64_t depth = two_views ? 1600 : 2400;             /* S */
    margins m = picture_margins();
    int64_t upright_depth = depth + (is_widened(m) ? 80 : 0);
    vec3 ahead = { 0, 0, 4096 };

    write_vec3(camera + IN_CAMERA_SPACE[AHEAD], ahead);
    write_vec3(camera + IN_CAMERA_SPACE[LEFT],
               unit_length(side * zoom, 0, depth + side * m.left / 2));
    write_vec3(camera + IN_CAMERA_SPACE[RIGHT],
               unit_length(-side * zoom, 0, depth + side * m.right / 2));
    write_vec3(camera + IN_CAMERA_SPACE[TOP], unit_length(0, 20 * zoom, upright_depth));
    write_vec3(camera + IN_CAMERA_SPACE[BOTTOM], unit_length(0, -20 * zoom, upright_depth));
}

/* The price of 0x8C06D2A0: `cycles` for a zoom of at most `up_to`, either sign. */
typedef struct { int32_t up_to; unsigned cycles; } price_step;

static const price_step AIM_PRICE[] = {                  /* 1, 3 or 4 views */
    { 81, 1948u }, { 108, 1940u }, { 165, 1932u }, { 221, 1966u }, { 263, 2000u },
    { 351, 1992u }, { 391, 1984u }, { 522, 2018u }, { INT32_MAX, 2052u }
};
static const price_step AIM_PRICE_TWO[] = {              /* 2 views */
    { 63, 1880u }, { 120, 1914u }, { 127, 1906u }, { 188, 1940u }, { 241, 1974u },
    { 278, 1966u }, { 377, 1958u }, { 401, 1992u }, { 556, 2026u }, { 803, 2018u },
    { INT32_MAX, 2052u }
};

static unsigned aim_price(uint32_t camera) {
    const price_step *step = read_s32(VIEW_COUNT) == 2 ? AIM_PRICE_TWO : AIM_PRICE;
    int32_t zoom = low_half(read_s32(camera + 0x78u));
    if (zoom < 0) zoom = -zoom;
    while (zoom > step->up_to) step++;
    return step->cycles;
}

/* Turns the camera-space directions into the world and notes their offsets. */
static void aim_in_world(uint32_t camera) {
    uint32_t matrix = read_word(camera + 0x70u);
    vec3 eye = read_vec3(camera);
    for (int f = 0; f < FACES; f++) {
        vec3 seen = read_vec3(camera + IN_CAMERA_SPACE[f]);
        vec3 world;
        world.x = low_half(along(read_vec3(matrix), seen));
        world.y = low_half(along(read_vec3(matrix + 6u), seen));
        world.z = low_half(along(read_vec3(matrix + 12u), seen));
        write_vec3(camera + IN_WORLD[f], world);
        write_s32(camera + STORED_OFFSET[f], along(world, eye));
    }
    write_s32(camera + 0x64u, 0);
}

/* a view's rectangle, from the view table */
typedef struct { int32_t left, top, width, height, half_width, half_height; } screen_part;

static screen_part screen_part_of(int32_t view) {
    uint32_t entry = VIEW_TABLE + 208u * (uint32_t)view;
    screen_part part = { read_s16(entry + 0xC0u), read_s16(entry + 0xC2u),
                         read_s16(entry + 0xC4u), read_s16(entry + 0xC6u),
                         read_s16(entry + 0xC8u), read_s16(entry + 0xCAu) };
    return part;
}

static void set_centre(screen_part part) {
    int32_t x = part.left + part.half_width;
    int32_t y = part.top + part.half_height;
    write_s32(CENTRE_X_INT, x);
    write_float(CENTRE_X_FLOAT, (float)x);
    write_s32(CENTRE_Y_INT, y);
    write_float(CENTRE_Y_FLOAT, (float)y);
}

/* the limits beyond which single triangles are thrown away */
static void set_limits(screen_part part) {
    margins m = picture_margins();
    int32_t left = part.left, top = part.top;
    int32_t right = part.left + part.width - 1;
    int32_t bottom = part.top + part.height - 1;
    if (is_widened(m)) {
        if (part.left == 0) left -= m.left;
        if (part.left + part.width == SCREEN_WIDTH) right += m.right;
        else right += 1;
        bottom += 1;
    }
    write_float(LIMIT_LEFT, (float)left);
    write_float(LIMIT_RIGHT, (float)right);
    write_float(LIMIT_TOP, (float)top);
    write_float(LIMIT_BOTTOM, (float)bottom);
}

/* where the depth tables of this view begin, among those of all views and both sets */
static void set_depth_table(int32_t view) {
    uint32_t game = read_word(GAME_RECORD_WORD);
    uint32_t slots = (uint32_t)read_s32(game + 0x28u) + 128u;
    uint32_t set = (uint32_t)read_s32(game + 0x17DC0u);
    uint32_t index = set * (uint32_t)read_s32(VIEW_COUNT) + (uint32_t)view;
    write_word(game + 0x38u, read_word(game + 0x3Cu) + 8u * slots * index + 1024u);
}

/* ---- the walks through the level ------------------------------------------------------------ */

/* one going through the ground tree, filling the block list */
typedef struct {
    view_volume volume;
    int32_t view;
    uint32_t list;
    int32_t listed;
    uint32_t reached;
} ground_walk;

static void list_block(ground_walk *walk, uint32_t block) {
    if (walk->listed >= BLOCK_LIST_ROOM) return;         /* dropped without any sign */
    write_word(walk->list + 4u + 4u * (uint32_t)walk->listed, block);
    walk->listed++;
}

static void walk_ground(kr_ctx *c, ground_walk *walk, uint32_t node, int depth) {
    if (!node || depth >= DEEPEST_TREE) return;
    if (walk->reached++) SPEND(209u);

    enum verdict verdict = judge_ground_node(&walk->volume, node, walk->view);
    if (verdict == SWITCHED_OFF) return;
    charge(c, test_price(verdict, 0));
    write_s32(LEFTOVER_RIGHT, along(walk->volume.inward[RIGHT], box_middle(node)));
    if (verdict != IN_SIGHT) return;

    if (is_ground_block(node)) {
        list_block(walk, node);
        return;
    }
    walk_ground(c, walk, read_word(node + 0x10u), depth + 1);
    walk_ground(c, walk, read_word(node + 0x14u), depth + 1);
}

/* Goes through the object tree. The camera is read anew at every node, because looking after a
 * compartment runs scripts. */
static void walk_objects(kr_ctx *c, uint32_t camera, uint32_t node, uint32_t *reached, int depth) {
    if (!node || depth >= DEEPEST_TREE) return;
    if ((*reached)++) SPEND(237u);

    view_volume volume = stored_volume(camera);
    enum verdict verdict = judge_sphere(&volume, node);
    charge(c, test_price(verdict, 0));
    if (verdict != IN_SIGHT) return;

    if (!(read_s16(node + 0x0Eu) & 1)) {                 /* a compartment */
        c->r[4] = node;
        CALL(0x8C070580u);
        return;
    }
    walk_objects(c, camera, read_word(node + 0x14u), reached, depth + 1);
    walk_objects(c, camera, read_word(node + 0x18u), reached, depth + 1);
}

/* Creates a placed object if a camera has now seen its place. `room` is 8 bytes of the game's
 * stack, for the sphere that 0x8C0703E0 is asked about. */
static void look_after_object(kr_ctx *c, uint32_t object, uint32_t room) {
    uint32_t camera = read_word(CAMERA_WORD);
    if (state_of_placed(object, read_s32(camera + 0x7Cu)) != PLACED_WAITING) return;

    write_vec3(room, read_vec3(object + 0x10u));
    write_u16(room + 6u, placed_radius(object));
    c->r[4] = room;
    c->r[5] = camera;
    CALL(0x8C0703E0u);
    if (!c->r[0]) return;

    c->r[4] = object;
    c->r[5] = camera;
    CALL(0x8C0883A0u);                                   /* creates it, if the eye is near enough */
}

/* Puts a light that is not in use yet at the head of its list. */
static void put_light_to_use(kr_ctx *c, uint32_t light) {
    uint32_t flags = read_u8(light + 0x0Bu);
    if ((flags & 0x10u) || !(flags & 0xC0u)) return;

    uint32_t record = read_word(LIGHT_RECORD_WORD);
    c->r[4] = record + ((flags & 0x40u) ? 0x294u : 0x3D0u);
    c->r[5] = light;
    CALL(0x8C0B4F40u);
    write_u8(light + 0x0Bu, read_u8(light + 0x0Bu) | 0x10u);
}

/* ---- the ten routines ----------------------------------------------------------------------- */

/* the five directions in camera space: r4 = camera */
PORT(8c06d2a0) {
    ENTER(0x8C06D2A0u);
    FRAME(76);
    uint32_t camera = c->r[4];
    charge(c, aim_price(camera) - 24u);
    aim_in_camera_space(camera);
}

/* change the zoom: r4 = camera, r5 = zoom */
PORT(8c06d3e0) {
    ENTER(0x8C06D3E0u);
    FRAME(8);
    uint32_t camera = c->r[4];
    int32_t zoom = (int32_t)c->r[5];
    int32_t half = zoom / 2;

    write_s32(camera + 0x78u, zoom);
    write_s32(ZOOM_INT, zoom);
    write_float(ZOOM_FLOAT, (float)zoom);
    write_s32(HALF_ZOOM_INT, half);
    write_float(HALF_ZOOM_FLOAT, (float)half);

    c->r[4] = camera;
    CALL(0x8C06D2A0u);
    c->r[4] = read_word(read_word(GAME_RECORD_WORD) + 0x60u);
    CALL(0x8C08E700u);                                   /* the fog table */
}

/* the five directions in the world: r4 = camera */
PORT(8c06d660) {
    ENTER(0x8C06D660u);
    FRAME(36);
    charge(c, 192u - 24u);
    uint32_t camera = c->r[4];

    /* The game lets the pyramid follow the zoom a frame late. A wider picture cannot. */
    if (is_widened(picture_margins())) aim_in_camera_space(camera);
    aim_in_world(camera);
}

/* switch to a view: r4 = view number */
PORT(8c0852e0) {
    ENTER(0x8C0852E0u);
    int32_t view = (int32_t)c->r[4];
    screen_part part = screen_part_of(view);

    write_s32(VIEW_DRAWN, view);
    set_depth_table(view);
    set_centre(part);
    set_limits(part);
}

/* show the distant scenery: r4 = level, r5 = camera, r6 = drawing records, r7 = depth table */
PORT(8c06fcc0) {
    ENTER(0x8C06FCC0u);
    FRAME(76);
    charge(c, 72u - 24u);
    uint32_t level = c->r[4], camera = c->r[5], pool = c->r[6], depths = c->r[7];

    view_volume volume = scenery_volume(camera);
    int32_t view = read_s32(camera + 0x7Cu);
    int32_t count = read_s32(level + 0x20u);
    uint32_t first = read_word(level + 0x24u);

    for (int32_t i = 0; i < count; i++) {
        if (i) SPEND(225u);
        uint32_t block = first + 24u * (uint32_t)i;
        enum verdict verdict = judge_scenery(&volume, block, view);
        charge(c, test_price(verdict, 1));
        if (verdict != IN_SIGHT || nearer_than_fog(&volume, block, level)) continue;

        uint32_t painter = scenery_painter(block);
        c->r[4] = read_word(camera + 0x68u);
        c->r[5] = block;
        c->r[6] = pool;
        c->r[7] = depths;
        CALL(painter);
    }
}

/* list the ground blocks in sight: r4 = ground, r5 = camera, r6 = block list */
PORT(8c070040) {
    ENTER(0x8C070040u);
    FRAME(80);
    charge(c, 72u - 24u);
    uint32_t ground = c->r[4], camera = c->r[5];

    for (uint32_t at = 0; at < 28u; at += 4u)
        write_word(LEFTOVER_BYTES + at, read_word(camera + 0x1Cu + at));

    ground_walk walk;
    walk.volume = volume_from_eye(camera, 1);
    walk.view = read_s32(camera + 0x7Cu);
    walk.list = c->r[6];
    walk.listed = 0;
    walk.reached = 0;
    walk_ground(c, &walk, read_word(ground), 0);
    write_s32(walk.list, walk.listed);
}

/* is this sphere in sight? r4 = sphere, r5 = camera; answers in r0 */
PORT(8c0703e0) {
    ENTER(0x8C0703E0u);
    FRAME(76);
    view_volume volume = stored_volume(c->r[5]);
    enum verdict verdict = judge_sphere(&volume, c->r[4]);
    charge(c, test_price(verdict, 0));
    c->r[0] = verdict == IN_SIGHT;
}

/* look after one compartment: r4 = compartment */
PORT(8c070580) {
    ENTER(0x8C070580u);
    FRAME(44);
    uint32_t compartment = c->r[4];

    uint32_t objects = read_word(compartment + 0x08u);
    int32_t object_count = read_s16(compartment + 0x0Cu);
    for (int32_t i = 0; i < object_count; i++) {
        if (i) SPEND(48u);
        look_after_object(c, read_word(objects + 4u * (uint32_t)i), IN_FRAME(0));
    }

    uint32_t lights = read_word(compartment + 0x10u);
    int32_t light_count = read_s16(compartment + 0x14u);
    for (int32_t i = 0; i < light_count; i++) {
        if (i) SPEND(31u);
        put_light_to_use(c, read_word(lights + 4u * (uint32_t)i));
    }
}

/* go through the object tree: r4 = root, r5 = camera */
PORT(8c0706a0) {
    ENTER(0x8C0706A0u);
    FRAME(1104);
    uint32_t reached = 0;
    walk_objects(c, c->r[5], c->r[4], &reached, 0);
}

/* find placed objects and lights: r4 = ground, r5 = camera, r6 = light record */
PORT(8c070900) {
    ENTER(0x8C070900u);
    FRAME(8);
    uint32_t ground = c->r[4], camera = c->r[5], light_record = c->r[6];
    uint32_t root = read_word(ground + 0x4Cu);
    if (!root) return;

    write_word(CAMERA_WORD, camera);
    write_word(LIGHT_RECORD_WORD, light_record);
    c->r[4] = root;
    c->r[5] = camera;
    CALL(0x8C0706A0u);
}

/* ---- the report for testers ----------------------------------------------------------------- */

/* Read-only and free of virtual time: the same judgements again, on memory as it is now. */

static const uint32_t CAMERA_OF_VIEW[4] = { 0x8C1CDE84u, 0x8C1CDFB8u, 0x8C1CDB9Cu, 0x8C1CDCD0u };

static const char *const REASON[IN_SIGHT] = {
    "off", "behind", "far", "left", "right", "above", "below"
};

/* reached is always the sum of the two skipped counters and all verdicts */
typedef struct {
    uint32_t reached;
    uint32_t verdicts[VERDICTS];
    uint32_t skipped[2];
} tally;

typedef struct {
    tally blocks, nodes, object_nodes, compartments, placed, scenery, lights;
} view_report;

/* what one view's walks share */
typedef struct {
    view_report *report;
    view_volume ground, stored;
    int32_t view;
    uint32_t budget;         /* nodes still to be walked, so that bad memory cannot hang us */
} report_walk;

static void count_verdict(tally *t, enum verdict verdict) {
    t->reached++;
    t->verdicts[verdict]++;
}

static void count_skip(tally *t, int which) {
    t->reached++;
    t->skipped[which]++;
}

static void report_ground(report_walk *walk, uint32_t node, int depth) {
    if (!kr_is_ram(node) || depth >= DEEPEST_TREE || !walk->budget) return;
    walk->budget--;

    enum verdict verdict = judge_ground_node(&walk->ground, node, walk->view);
    if (is_ground_block(node)) {
        tally *blocks = &walk->report->blocks;
        if (verdict == IN_SIGHT && blocks->verdicts[IN_SIGHT] >= BLOCK_LIST_ROOM)
            count_skip(blocks, 0);
        else
            count_verdict(blocks, verdict);
        return;
    }
    count_verdict(&walk->report->nodes, verdict);
    if (verdict != IN_SIGHT) return;
    report_ground(walk, read_word(node + 0x10u), depth + 1);
    report_ground(walk, read_word(node + 0x14u), depth + 1);
}

static void report_placed(report_walk *walk, uint32_t object) {
    if (!kr_is_ram(object)) return;
    tally *placed = &walk->report->placed;
    switch (state_of_placed(object, walk->view)) {
    case PLACED_SPENT: count_skip(placed, 0); break;
    case PLACED_UNDEFINED: count_skip(placed, 1); break;
    case PLACED_OFF: count_verdict(placed, SWITCHED_OFF); break;
    case PLACED_WAITING:
        count_verdict(placed, judge(&walk->stored, read_vec3(object + 0x10u),
                                    (int32_t)placed_radius(object)));
        break;
    }
}

static void report_objects(report_walk *walk, uint32_t node, int depth) {
    if (!kr_is_ram(node) || depth >= DEEPEST_TREE || !walk->budget) return;
    walk->budget--;

    int has_children = read_s16(node + 0x0Eu) & 1;
    enum verdict verdict = judge_sphere(&walk->stored, node);
    count_verdict(has_children ? &walk->report->object_nodes : &walk->report->compartments, verdict);
    if (verdict != IN_SIGHT) return;

    if (has_children) {
        report_objects(walk, read_word(node + 0x14u), depth + 1);
        report_objects(walk, read_word(node + 0x18u), depth + 1);
        return;
    }
    uint32_t objects = read_word(node + 0x08u);
    int32_t object_count = read_s16(node + 0x0Cu);
    for (int32_t i = 0; i < object_count; i++)
        report_placed(walk, read_word(objects + 4u * (uint32_t)i));
}

/* the lights in use, which the game asks 0x8C0703E0 about while it draws */
static void report_lights(report_walk *walk, uint32_t head) {
    uint32_t light = read_word(head + 4u);
    for (int n = 0; n < 1024 && light != head && kr_is_ram(light); n++) {
        if (read_u8(light + 0x0Bu) & 0x10u)
            count_verdict(&walk->report->lights, judge_sphere(&walk->stored, light + 0x0Cu));
        light = read_word(light + 4u);
    }
}

static void report_scenery(report_walk *walk, uint32_t camera, uint32_t level) {
    view_volume volume = scenery_volume(camera);
    int32_t count = read_s32(level + 0x20u);
    uint32_t first = read_word(level + 0x24u);
    if (count > 65536 || !kr_is_ram(first)) return;

    for (int32_t i = 0; i < count; i++) {
        uint32_t block = first + 24u * (uint32_t)i;
        enum verdict verdict = judge_scenery(&volume, block, walk->view);
        if (verdict == IN_SIGHT && nearer_than_fog(&volume, block, level))
            count_skip(&walk->report->scenery, 0);
        else
            count_verdict(&walk->report->scenery, verdict);
    }
}

static uint32_t blocks_in_tree(uint32_t node, int depth, uint32_t *budget) {
    if (!kr_is_ram(node) || depth >= DEEPEST_TREE || !*budget) return 0;
    (*budget)--;
    if (is_ground_block(node)) return 1;
    return blocks_in_tree(read_word(node + 0x10u), depth + 1, budget)
         + blocks_in_tree(read_word(node + 0x14u), depth + 1, budget);
}

/* a line of text being written; length goes on counting when the room is used up */
typedef struct {
    char *out;
    unsigned room, length;
} text_line;

static void put(text_line *line, const char *format, ...) {
    unsigned left = line->length < line->room ? line->room - line->length : 0;
    va_list args;
    va_start(args, format);
    int added = vsnprintf(left ? line->out + line->length : NULL, left, format, args);
    va_end(args);
    if (added > 0) line->length += (unsigned)added;
}

/* "name":{"reached":n, the skipped ones if it has any, "seen":n, the reasons} */
static void put_tally(text_line *line, const char *name, const tally *t, const char *reached,
                      const char *seen, const char *skipped0, const char *skipped1) {
    put(line, ",\"%s\":{\"%s\":%u", name, reached, (unsigned)t->reached);
    if (skipped0) put(line, ",\"%s\":%u", skipped0, (unsigned)t->skipped[0]);
    if (skipped1) put(line, ",\"%s\":%u", skipped1, (unsigned)t->skipped[1]);
    put(line, ",\"%s\":%u", seen, (unsigned)t->verdicts[IN_SIGHT]);
    for (int v = SWITCHED_OFF; v < IN_SIGHT; v++)
        put(line, ",\"%s\":%u", REASON[v], (unsigned)t->verdicts[v]);
    put(line, "}");
}

static void put_view(text_line *line, int32_t view, const view_report *r) {
    put(line, "{\"view\":%d", (int)view);
    put_tally(line, "ground_blocks", &r->blocks, "reached", "listed", "list_full", NULL);
    put_tally(line, "ground_nodes", &r->nodes, "reached", "passed", NULL, NULL);
    put_tally(line, "object_nodes", &r->object_nodes, "reached", "passed", NULL, NULL);
    put_tally(line, "compartments", &r->compartments, "reached", "passed", NULL, NULL);
    put_tally(line, "placed_objects", &r->placed, "reached", "in_sight",
              "exists_or_done", "no_definition");
    put_tally(line, "scenery", &r->scenery, "reached", "drawn", "nearer_than_fog", NULL);
    put_tally(line, "lights", &r->lights, "tested", "in_sight", NULL, NULL);
    put(line, ",\"moving_parts\":null}");                /* memory does not say which these are */
}

int sight_report(struct kr_ctx *c, char *out, unsigned room) {
    (void)c;
    uint32_t game = read_word(GAME_RECORD_WORD);
    uint32_t level = kr_is_ram(game) ? read_word(game + 0x60u) : 0;
    uint32_t ground = kr_is_ram(level) ? read_word(level) : 0;
    int32_t views = read_s32(VIEW_COUNT);
    if (views < 0 || views > 4) views = 0;

    text_line line = { out, room, 0 };
    if (room) out[0] = 0;
    put(&line, "{\"views\":[");
    for (int32_t v = 0; v < views; v++) {
        uint32_t camera = CAMERA_OF_VIEW[v];
        view_report report = { 0 };
        report_walk walk;
        walk.report = &report;
        walk.ground = volume_from_eye(camera, 1);
        walk.stored = stored_volume(camera);
        walk.view = read_s32(camera + 0x7Cu);

        if (kr_is_ram(ground)) {
            walk.budget = 100000u;
            report_ground(&walk, read_word(ground), 0);
            walk.budget = 100000u;
            report_objects(&walk, read_word(ground + 0x4Cu), 0);
            uint32_t record = read_word(LIGHT_RECORD_WORD);
            if (read_word(ground + 0x4Cu) && kr_is_ram(record)) {
                report_lights(&walk, record + 0x294u);
                report_lights(&walk, record + 0x3D0u);
            }
        }
        if (kr_is_ram(level) && read_s32(game + 0x180C0u) == 0)
            report_scenery(&walk, camera, level);

        if (v) put(&line, ",");
        put_view(&line, v, &report);
    }

    uint32_t budget = 100000u;
    uint32_t all_blocks = kr_is_ram(ground) ? blocks_in_tree(read_word(ground), 0, &budget) : 0;
    int32_t drawn = kr_is_ram(game) ? read_s32(game + 0x180ACu) : 0;
    put(&line, "],\"blocks_in_tree\":%u,\"objects_drawn\":%d}", (unsigned)all_blocks, (int)drawn);
    return (int)line.length;
}
