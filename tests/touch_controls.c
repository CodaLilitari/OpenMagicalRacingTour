/* Input-only regression. Compile against the patched runtime/play folder. */
#include <assert.h>
#include <stdio.h>
#include "kr_touch.c"

/* Rendering is outside this test. */
unsigned kr_gl_overlay_texture_linear(unsigned w, unsigned h, const uint32_t *p) { return 0; }
void kr_gl_screen_begin(int w, int h) {}
void kr_gl_screen_end(void) {}
void kr_gl_screen_sdf(float x, float y, float w, float h, float r, float px, uint32_t f, uint32_t b) {}
void kr_gl_screen_blit(unsigned tex, float x, float y, float w, float h, uint32_t tint) {}

static void down(int btn) {
    kr_touch_finger_down(11, t.btns[btn].cx / 3120.f, t.btns[btn].cy / 1440.f, 3120, 1440);
}
static void tap(int btn) { down(btn); kr_touch_finger_up(11); }
static unsigned buttons(unsigned physical) {
    kr_input_state st = {0};
    st.buttons = physical;
    kr_touch_merge(&st);
    return st.buttons;
}

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "failed: %s\n", #test); return 1; } } while (0)

int main(void) {
    kr_touch_init(1, 1);
    update_layout(3120, 1440);
    tap(BTN_AUTOGAS);
    CHECK(buttons(0) == DC_BTN_A);
    tap(BTN_B);
    CHECK(buttons(0) == DC_BTN_B);
    CHECK(buttons(0) == DC_BTN_A);
    CHECK(buttons(DC_BTN_B) == DC_BTN_B);
    CHECK(buttons(0) == DC_BTN_A);
    down(BTN_A);
    kr_touch_note_gamepad();
    CHECK(t.hidden_by_pad);
    CHECK(buttons(DC_BTN_B) == DC_BTN_B);
    CHECK(buttons(0) == 0);
    CHECK(buttons(DC_BTN_A | DC_BTN_B) == (DC_BTN_A | DC_BTN_B));
    kr_touch_finger_up(11);
    tap(BTN_AUTOGAS);
    CHECK(!t.hidden_by_pad);
    CHECK(buttons(0) == DC_BTN_A);
    tap(BTN_SAVE);
    kr_touch_release_all();
    CHECK(buttons(0) == 0);
    CHECK(kr_touch_take_actions() == 0);
    tap(BTN_A);
    CHECK(buttons(0) == DC_BTN_A);
    CHECK(buttons(0) == 0);
    /* Roll the thumb off a button, cross a gap and press the brake. */
    down(BTN_A);
    CHECK(buttons(0) == DC_BTN_A);
    kr_touch_finger_motion(11, .5f, .45f, 3120, 1440);
    CHECK(buttons(0) == 0);
    kr_touch_finger_motion(11, t.btns[BTN_B].cx / 3120.f, t.btns[BTN_B].cy / 1440.f, 3120, 1440);
    CHECK(buttons(0) == DC_BTN_B);
    kr_touch_finger_up(11);
    CHECK(buttons(0) == 0);

    /* Steering, a held shoulder, auto-gas and an action are all live at takeover. */
    const int sizes[][2] = {{3120, 1440}, {2340, 1080}, {1708, 960}};
    for (int i = 0; i < 3; i++) {
        int w = sizes[i][0], h = sizes[i][1];
        kr_touch_init(1, 1);
        update_layout(w, h);
        kr_touch_finger_down(43, t.btns[BTN_AUTOGAS].cx / w, t.btns[BTN_AUTOGAS].cy / h, w, h);
        kr_touch_finger_up(43);
        kr_touch_finger_down(30, t.stick_home_x / w, t.stick_home_y / h, w, h);
        kr_touch_finger_motion(30, (t.stick_home_x + t.stick_r) / w, t.stick_home_y / h, w, h);
        kr_touch_finger_down(31, t.btns[BTN_R].cx / w, t.btns[BTN_R].cy / h, w, h);
        kr_touch_finger_down(32, t.btns[BTN_SAVE].cx / w, t.btns[BTN_SAVE].cy / h, w, h);
        CHECK(t.actions & KR_TOUCH_ACT_SAVE);
        kr_touch_note_gamepad_axis(11999);
        kr_touch_note_gamepad_axis(-11999);
        kr_input_state live = {0};
        kr_touch_merge(&live);
        CHECK(!t.hidden_by_pad && live.x >= 250 && live.right == 255 && live.buttons == DC_BTN_A);
        kr_touch_note_gamepad_axis(i == 0 ? -12000 : i == 1 ? 12000 : 32767);
        CHECK(t.hidden_by_pad && !t.stick_held && !t.auto_gas && !kr_touch_take_actions());
        kr_input_state pad = {.buttons = DC_BTN_B, .x = 14, .y = 38, .left = 139, .right = 17};
        kr_touch_merge(&pad);
        CHECK(pad.buttons == DC_BTN_B && pad.x == 14 && pad.y == 38 && pad.left == 139 && pad.right == 17);
        kr_touch_finger_motion(30, .2f, .5f, w, h);
        kr_touch_finger_up(31);
        CHECK(t.hidden_by_pad);
        kr_touch_finger_down(90, t.btns[BTN_B].cx / w, t.btns[BTN_B].cy / h, w, h);
        CHECK(!t.hidden_by_pad && buttons(0) == DC_BTN_B);
        kr_touch_finger_up(90);
        CHECK(buttons(0) == 0);
    }
    puts("touch: brake, button roll, focus, two sticks, triggers and takeover at three sizes passed");
    return 0;
}
