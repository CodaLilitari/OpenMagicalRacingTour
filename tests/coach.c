/* Synthetic, fixed-layout observations. No disc or translated code required. */
#include <assert.h>
#include "../native/mrt_coach.h"

static uint8_t memory[0x1000000];
uint8_t *kr_ram = memory;
static int online, labels, registrations;
static kr_agent_observer observer;
static const char *question = "";
const char *kr_overlay_agent_question(void) { return question; }
int kr_overlay_is_player(void) { return 1; }
int kr_overlay_is_online(void) { return online; }
int kr_overlay_classic_mode(void) { return 0; }
int kr_overlay_agent_observer(kr_agent_observer callback) { observer = callback; return 1; }
void kr_overlay_register(void (*draw)(void), int (*event)(const kr_overlay_event *), int (*modal)(void)) {
    assert(draw && !event && !modal);
    registrations++;
}
void kr_overlay_rect(float x, float y, float w, float h, uint32_t colour) {
    (void)colour;
    assert(x >= 0 && y >= 0 && w >= 0 && x+w <= 640 && y+h <= 480);
}
void kr_overlay_text(float x, float y, float sz, uint32_t colour, const char *label) {
    (void)colour;
    assert(x >= 0 && y >= 0 && x + 6*sz*strlen(label) <= 640 && y + 8*sz <= 480);
    ++labels;
}

static int left_out(struct kr_ctx *c, char *out, unsigned room) {
    (void)c;
    return snprintf(out, room, "{\"views\":[]}");
}

static void write32(uint32_t addr, uint32_t val) { memcpy(memory + (addr & 0xffffff), &val, 4); }
int main(void) {
    assert(!mrt_range(0, 4) && !mrt_range(0x8d000000u, 0));
    assert(mrt_range(0x8cfffffcu, 4) && !mrt_range(0x8cfffffcu, 5));
    mrt_coach_init();
    assert(observer && registrations == 1);
    char line[1024];
    observer(NULL, line, sizeof line);
    assert(!strcmp(line, "{\"active\":false}"));
    question = "sight";                         /* what the camera leaves out: without a report, with one, and with no room */
    observer(NULL, line, sizeof line);
    assert(!strcmp(line, "{}"));
    mrt_sight_report = left_out;
    observer(NULL, line, sizeof line);
    assert(!strcmp(line, "{\"views\":[]}"));
    observer(NULL, line, 8);
    assert(!strcmp(line, "{}"));
    question = "";
    uint32_t gt = 0x8c200000, kart = 0x8c300000, racer = 0x8c310000, inst = 0x8c320000;
    write32(0x8c13e6c0, 1);
    write32(0x8c12380c, gt);
    write32(0x8c13d0bc, kart);
    write32(0x8c13e758, racer);
    write32(racer+8, inst);
    write32(0x8c196ae4+20, 10000000);
    write32(kart, 1);
    write32(gt+0x17dcc, 180);
    write32(racer+0xd0, 5000000);
    mrt_sample s;
    assert(mrt_sample_race(&s) && s.elapsed == 180 && mrt_fraction(&s) == 500);
    observer(NULL, line, sizeof line);
    assert(strstr(line, "\"active\":true") && strstr(line, "\"course_length\":10000000"));
    mrt_draw_coach();
    assert(labels == 2);
    online = 1;
    mrt_draw_coach();
    online = 0;
    write32(kart, 2);
    mrt_draw_coach();
    write32(kart, 1);
    write32(kart+0x448, 1);
    mrt_draw_coach();
    write32(kart+0x448, 0);
    write32(kart+0x436, 4);
    mrt_draw_coach();
    assert(labels == 2);
    write32(kart+0x436, 0);

    mrt_pace p = {0};
    mrt_update_pace(&p, &s);
    assert(!p.comparison && p.marks[0][8] == 180);
    ++s.elapsed;
    mrt_update_pace(&p, &s);
    assert(p.marks[0][8] == 180);
    s.lap = 1;
    s.ticks = 500;
    s.elapsed = 160;
    mrt_update_pace(&p, &s);
    assert(p.comparison && p.delta == -20);
    --s.ticks;
    mrt_update_pace(&p, &s);
    assert(!p.comparison && !p.marks[1][8]);
    s.distance = -1;
    assert(mrt_fraction(&s) == 0);
    s.distance = INT32_MAX;
    assert(mrt_fraction(&s) == 1000);

    const uint32_t level = 0x8c330000, terrain = 0x8c340000, head = 0x8c350000;
    write32(level, terrain);
    write32(level+0x7c, 30);
    write32(terrain+0x14, head);
    write32(0x8c360028, 0x8c370000);
    memcpy(memory+0x370000, "coin", 5);
    for (int i=0; i<30; i++) {
        write32(head+48*i, 0x8c360000);
        write32(head+48*i+0x10, 20+i);
    }
    s.fwd_x = s.right_y = 4096;
    mrt_pickup(&s, level);
    assert(s.target && s.dx == 20 && !strcmp(mrt_bearing(&s), "AHEAD"));
    write32(head+0x18, 16);
    mrt_pickup(&s, level);
    assert(!s.target && !*mrt_bearing(&s));
    s.coins = 1;
    mrt_pickup(&s, level);
    assert(s.target && s.dx == 21);
    s.dx = -64000;
    s.dy = 64000;
    assert(!strcmp(mrt_bearing(&s), "BACK RIGHT"));
    write32(racer+8, 0x8cfffffc);
    assert(!mrt_sample_race(&s));
    return 0;
}
