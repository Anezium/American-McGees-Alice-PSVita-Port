// SPDX-License-Identifier: GPL-2.0-only
#include <assert.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>

#include "pad.h"
#include "gxm/pacing.h"

static void test_stick_and_aim_curve(void) {
    int axis[2];

    // 1. Existing vita_stick invariants (must match vita/probe.c exactly).
    assert(vita_stick(128, 104, 16256, axis) == 0.0f && axis[0] == 0 && axis[1] == 0);
    assert(vita_stick(128, 0, 16256, axis) == 1.0f && axis[0] == 0 && axis[1] == -16256);
    assert(vita_stick(255, 255, 32767, axis) == 1.0f && axis[0] == axis[1] && axis[0] == 23170);
    assert(vita_stick(192, 128, 16256, axis) < 0.65f && axis[0] > 0 && axis[1] == 0);

    // 2. Progressive right-stick curve: zero everywhere inside radial deadzone (r <= 24).
    for (int y = 100; y <= 156; ++y) {
        for (int x = 100; x <= 156; ++x) {
            int dx = x - 128, dy = y - 128;
            float r = sqrtf((float)(dx * dx + dy * dy));
            float m = vita_stick_look((unsigned char)x, (unsigned char)y, 32767, axis);
            if (r <= 24.0f) {
                assert(m == 0.0f && axis[0] == 0 && axis[1] == 0);
            } else {
                assert(m > 0.0f);
            }
        }
    }

    // 3. Strict monotonicity along +X, -X, +Y, -Y from deadzone edge to rim.
    float prev = 0.0f;
    int prev_out = 0;
    for (int x = 153; x <= 255; ++x) {
        float m = vita_stick_look((unsigned char)x, 128, 32767, axis);
        assert(m > prev);
        assert(axis[0] > prev_out && axis[1] == 0);
        prev = m;
        prev_out = axis[0];
    }
    assert(fabsf(prev - 1.0f) < 1e-6f);
    assert(prev_out == 32767);

    prev = 0.0f;
    prev_out = 0;
    for (int x = 103; x >= 0; --x) {
        float m = vita_stick_look((unsigned char)x, 128, 32767, axis);
        if (x > 1) {
            assert(m > prev);
            assert(axis[0] < prev_out && axis[1] == 0);
        } else {
            // x == 1 is r == 127 (full), x == 0 is r == 128 (clamped to 1.0).
            assert(m >= prev && fabsf(m - 1.0f) < 1e-6f);
            assert(axis[0] == -32767 && axis[1] == 0);
        }
        prev = m;
        prev_out = axis[0];
    }

    // 4. Diagonal rim still hits exact 1.0 magnitude and circular gate (23170).
    assert(fabsf(vita_stick_look(255, 255, 32767, axis) - 1.0f) < 1e-6f);
    assert(axis[0] == 23170 && axis[1] == 23170);

    // 5. Fine precision around 30% deflection: curved(0.30) == 0.153 (much finer than linear 0.30).
    // radius = 24 + 0.30 * 103 = 54.9 -> x = 128 + 55 = 183 (amount = 31/103 ~= 0.301).
    float linear30 = vita_stick(183, 128, 32767, axis);
    int lin_x = axis[0];
    float curved30 = vita_stick_look(183, 128, 32767, axis);
    int cur_x = axis[0];
    assert(linear30 > 0.29f && linear30 < 0.31f);
    assert(curved30 > 0.14f && curved30 < 0.17f);
    assert(cur_x < lin_x * 6 / 10);

    // Direct curve boundary checks.
    assert(vita_stick_curve(-0.5f) == 0.0f);
    assert(vita_stick_curve(0.0f) == 0.0f);
    assert(fabsf(vita_stick_curve(0.30f) - 0.153f) < 1e-5f);
    assert(vita_stick_curve(1.0f) == 1.0f);
    assert(vita_stick_curve(2.0f) == 1.0f);

    puts("[PASS] test_stick_and_aim_curve");
}

static void test_stick_nav_and_autorepeat(void) {
    // 1. Left-stick digital navigation deadzone + hysteresis.
    unsigned m = 0;
    m = vita_stick_nav(128, 128, m);
    assert(m == 0);
    // Just below enter threshold (63): still 0.
    m = vita_stick_nav(128 + 63, 128, m);
    assert(m == 0);
    // Cross enter threshold (64): activates RIGHT.
    m = vita_stick_nav(128 + 64, 128, m);
    assert(m == VITA_NAV_RIGHT);
    // Inside hysteresis band (45..63): stays RIGHT.
    m = vita_stick_nav(128 + 50, 128, m);
    assert(m == VITA_NAV_RIGHT);
    m = vita_stick_nav(128 + 45, 128, m);
    assert(m == VITA_NAV_RIGHT);
    // Below exit threshold (44): releases.
    m = vita_stick_nav(128 + 44, 128, m);
    assert(m == 0);
    // Re-entering at 55 from released state must NOT activate (must reach 64).
    m = vita_stick_nav(128 + 55, 128, m);
    assert(m == 0);
    // Instant reversal from LEFT to RIGHT never sets both.
    m = vita_stick_nav(128 - 80, 128, 0);
    assert(m == VITA_NAV_LEFT);
    m = vita_stick_nav(128 + 80, 128, m);
    assert(m == VITA_NAV_RIGHT);
    // Diagonal UP + LEFT.
    m = vita_stick_nav(128 - 90, 128 - 90, 0);
    assert(m == (VITA_NAV_UP | VITA_NAV_LEFT));

    // 2. Menu auto-repeat: immediate press, 360 ms initial delay, 75 ms repeat cadence.
    VitaNavRepeat rep;
    vita_nav_repeat_reset(&rep);

    int t = 1000;
    assert(vita_nav_repeat_update(&rep, VITA_NAV_RIGHT, t) == VITA_NAV_RIGHT);
    // No repeat before 360 ms.
    assert(vita_nav_repeat_update(&rep, VITA_NAV_RIGHT, t + 100) == 0);
    assert(vita_nav_repeat_update(&rep, VITA_NAV_RIGHT, t + 359) == 0);
    // Exact 360 ms initial repeat.
    assert(vita_nav_repeat_update(&rep, VITA_NAV_RIGHT, t + 360) == VITA_NAV_RIGHT);
    // Subsequent 75 ms cadence.
    for (int k = 1; k <= 10; ++k) {
        int due = t + VITA_REPEAT_INITIAL_MS + k * VITA_REPEAT_PERIOD_MS;
        assert(vita_nav_repeat_update(&rep, VITA_NAV_RIGHT, due - 1) == 0);
        assert(vita_nav_repeat_update(&rep, VITA_NAV_RIGHT, due) == VITA_NAV_RIGHT);
    }

    // 3. Release resets immediately; fresh press fires immediately with fresh 360 ms delay.
    assert(vita_nav_repeat_update(&rep, 0, 5000) == 0);
    assert(vita_nav_repeat_update(&rep, VITA_NAV_RIGHT, 5016) == VITA_NAV_RIGHT);
    assert(vita_nav_repeat_update(&rep, VITA_NAV_RIGHT, 5016 + 359) == 0);
    assert(vita_nav_repeat_update(&rep, VITA_NAV_RIGHT, 5016 + 360) == VITA_NAV_RIGHT);

    // 4. Direction change: RIGHT -> LEFT fires LEFT immediately and waits 360 ms.
    assert(vita_nav_repeat_update(&rep, VITA_NAV_LEFT, 6000) == VITA_NAV_LEFT);
    assert(vita_nav_repeat_update(&rep, VITA_NAV_LEFT, 6359) == 0);
    assert(vita_nav_repeat_update(&rep, VITA_NAV_LEFT, 6360) == VITA_NAV_LEFT);

    // 5. Transition to gameplay (reset) clears state cleanly.
    vita_nav_repeat_reset(&rep);
    assert(vita_nav_repeat_update(&rep, VITA_NAV_UP, 7000) == VITA_NAV_UP);
    assert(vita_nav_repeat_update(&rep, VITA_NAV_UP, 7200) == 0);

    // 6. Long stall / suspend gap while held fires at most once (no multi-frame burst).
    assert(vita_nav_repeat_update(&rep, VITA_NAV_UP, 12000) == VITA_NAV_UP);
    assert(vita_nav_repeat_update(&rep, VITA_NAV_UP, 12016) == 0);
    assert(vita_nav_repeat_update(&rep, VITA_NAV_UP, 12074) == 0);
    assert(vita_nav_repeat_update(&rep, VITA_NAV_UP, 12075) == VITA_NAV_UP);

    // 7. Signed 32-bit millisecond wraparound near INT_MAX.
    vita_nav_repeat_reset(&rep);
    int near_wrap = INT_MAX - 100;
    assert(vita_nav_repeat_update(&rep, VITA_NAV_DOWN, near_wrap) == VITA_NAV_DOWN);
    assert(vita_nav_repeat_update(&rep, VITA_NAV_DOWN, (int)((unsigned)near_wrap + 359u)) == 0);
    assert(vita_nav_repeat_update(&rep, VITA_NAV_DOWN, (int)((unsigned)near_wrap + 360u)) == VITA_NAV_DOWN);

    puts("[PASS] test_stick_nav_and_autorepeat");
}

static void test_touch_and_menu_cursor(void) {
    int x = -1, y = -1;

    // 1. Default 1920x1088 front touch panel -> 960x544 UI coordinates.
    vita_touch_to_ui(0, 0, NULL, 960, 544, &x, &y);
    assert(x == 0 && y == 0);

    vita_touch_to_ui(960, 544, NULL, 960, 544, &x, &y);
    assert(x == 480 && y == 272);

    vita_touch_to_ui(1919, 1087, NULL, 960, 544, &x, &y);
    assert(x == 959 && y == 543);

    // Out-of-bounds raw touch samples clamp cleanly.
    vita_touch_to_ui(-50, -10, NULL, 960, 544, &x, &y);
    assert(x == 0 && y == 0);
    vita_touch_to_ui(2500, 1500, NULL, 960, 544, &x, &y);
    assert(x == 959 && y == 543);

    // Degenerate panelInfo falls back safely to default 1920x1088.
    VitaTouchPanel badPanel = { 100, 100, 50, 20 };
    vita_touch_to_ui(1919, 1087, &badPanel, 960, 544, &x, &y);
    assert(x == 959 && y == 543);

    // Custom panelInfo calibration (minDisp..maxDisp).
    VitaTouchPanel custom = { 10, 1910, 20, 1060 };
    vita_touch_to_ui(10, 20, &custom, 960, 544, &x, &y);
    assert(x == 0 && y == 0);
    vita_touch_to_ui(960, 540, &custom, 960, 544, &x, &y);
    assert(x == 480 && y == 272);
    vita_touch_to_ui(1910, 1060, &custom, 960, 544, &x, &y);
    assert(x == 959 && y == 543);

    // 2. Right-stick menu cursor: deadzone, dt scaling, fractional accumulation, clamping.
    VitaMenuCursor cur = { 0 };
    int dx = 0, dy = 0;

    // Inside deadzone -> returns 0, stays uninitialized.
    assert(vita_cursor_step_stick(&cur, 140, 120, 16, 960, 544, 117, 843, &dx, &dy) == 0);
    assert(!cur.initialized && dx == 0 && dy == 0);

    // First deflection initializes at center (480, 272) and moves right.
    assert(vita_cursor_step_stick(&cur, 255, 128, 16, 960, 544, 117, 843, &dx, &dy) == 1);
    assert(cur.initialized && dx > 0 && dy == 0);

    // Consistent speed at 60 FPS (16 ms) vs 30 FPS (32 ms) over 320 ms.
    VitaMenuCursor c60 = { 0 }, c30 = { 0 };
    vita_cursor_set(&c60, 480, 272, 117, 843, 0, 543);
    vita_cursor_set(&c30, 480, 272, 117, 843, 0, 543);
    for (int i = 0; i < 20; ++i)
        vita_cursor_step_stick(&c60, 255, 128, 16, 960, 544, 117, 843, &dx, &dy);
    for (int i = 0; i < 10; ++i)
        vita_cursor_step_stick(&c30, 255, 128, 32, 960, 544, 117, 843, &dx, &dy);
    assert(fabsf(c60.x - c30.x) < 1.0f);
    assert(c60.x > 640.0f && c60.x < 670.0f); // ~544 * 0.32 = 174 px -> ~654

    // Slow fine movement (~30% stick at 60 FPS) accumulates fractional pixels smoothly.
    VitaMenuCursor fine = { 0 };
    vita_cursor_set(&fine, 480, 272, 117, 843, 0, 543);
    int total_dx = 0;
    for (int i = 0; i < 60; ++i) {
        assert(vita_cursor_step_stick(&fine, 183, 128, 16, 960, 544, 117, 843, &dx, &dy) == 1);
        total_dx += dx;
    }
    assert(total_dx > 60 && total_dx < 110); // ~80 px/s

    // Clamping to 4:3 pillarbox bounds [117..843] x [0..543].
    for (int i = 0; i < 200; ++i)
        vita_cursor_step_stick(&fine, 255, 255, 33, 960, 544, 117, 843, &dx, &dy);
    assert(fine.x == 843.0f && fine.y == 543.0f);
    for (int i = 0; i < 200; ++i)
        vita_cursor_step_stick(&fine, 0, 0, 33, 960, 544, 117, 843, &dx, &dy);
    assert(fine.x == 117.0f && fine.y == 0.0f);

    // 3. Cursor dt protection against suspend/resume spikes & clock regression.
    int last_ms = 0;
    assert(vita_cursor_dt_ms(1000, &last_ms) == 0 && last_ms == 1000);
    assert(vita_cursor_dt_ms(1016, &last_ms) == 16 && last_ms == 1016);
    assert(vita_cursor_dt_ms(1049, &last_ms) == 33 && last_ms == 1049);
    assert(vita_cursor_dt_ms(60000, &last_ms) == 0 && last_ms == 60000); // suspend gap -> 0
    assert(vita_cursor_dt_ms(59900, &last_ms) == 0 && last_ms == 59900); // backward -> 0
    assert(vita_cursor_dt_ms(59916, &last_ms) == 16);

    puts("[PASS] test_touch_and_menu_cursor");
}

static void test_vita_fps_logic(void) {
    // 1. Standard cvar values without R boot override.
    assert(vita_resolve_fps(60, 0) == 60);
    assert(vita_resolve_fps(30, 0) == 30);

    // 2. Clamping of non-standard cvar values.
    assert(vita_resolve_fps(120, 0) == 60);
    assert(vita_resolve_fps(59, 0) == 60);
    assert(vita_resolve_fps(46, 0) == 60);
    assert(vita_resolve_fps(45, 0) == 30);
    assert(vita_resolve_fps(31, 0) == 30);
    assert(vita_resolve_fps(15, 0) == 30);
    assert(vita_resolve_fps(1, 0) == 30);
    assert(vita_resolve_fps(0, 0) == 60);
    assert(vita_resolve_fps(-30, 0) == 60);

    // 3. One-shot R boot override forces 30 Hz regardless of cvar.
    assert(vita_resolve_fps(60, 1) == 30);
    assert(vita_resolve_fps(30, 1) == 30);
    assert(vita_resolve_fps(120, 1) == 30);

    // 4. Integration with pace_game_rate (hot switch 60 <-> 30 and custom com_maxfps).
    assert(pace_game_rate(30, vita_resolve_fps(60, 0) == 30) == 60);
    assert(pace_game_rate(30, vita_resolve_fps(30, 0) == 30) == 30);
    assert(pace_game_rate(60, vita_resolve_fps(30, 0) == 30) == 30);
    assert(pace_game_rate(60, vita_resolve_fps(60, 0) == 30) == 60);
    assert(pace_game_rate(30, vita_resolve_fps(60, 1) == 30) == 30);
    // Custom engine rates (e.g. movie/menu) remain untouched.
    assert(pace_game_rate(24, vita_resolve_fps(60, 0) == 30) == 24);
    assert(pace_game_rate(24, vita_resolve_fps(30, 1) == 30) == 24);

    puts("[PASS] test_vita_fps_logic");
}

static void test_cutscene_buttons(void) {
    const VitaPadButton buttons[] = { VITA_CROSS, VITA_TRIANGLE, VITA_START };
    for (unsigned i = 0; i < 3; ++i) {
        VitaPadButton b = buttons[i];
        VitaPadAction normal = b == VITA_START ? VITA_ESCAPE : VITA_DEFAULT;
        assert(vita_pad_action(b, 0, 0, 1) == (b == VITA_TRIANGLE ? VITA_CENTER : normal));
        assert(vita_pad_action(b, 0, 0, 0) == normal); // menu
        assert(vita_pad_action(b, 1, 0, 0) == VITA_ESCAPE);
        assert(vita_pad_action(b, 0, 1, 0) == (b == VITA_START ? VITA_ESCAPE : VITA_SKIP));
    }
    puts("[PASS] test_cutscene_buttons");
}

static void test_hanging(void) {
    assert(vita_hang(0, 0, 127) == VITA_PULL);
    assert(vita_hang(-90, 110, 1) == VITA_PULL);
    assert(vita_hang(90, -3, 0) == VITA_PULL);
    assert(vita_hang(33, 33, 0) == VITA_PULL);
    assert(vita_hang(-5, -90, 0) == VITA_SHIMMY_LEFT);
    assert(vita_hang(5, 90, 0) == VITA_SHIMMY_RIGHT);
    assert(vita_hang(-90, 90, 0) == VITA_DROP);
    assert(vita_hang(-127, 0, 0) == VITA_DROP);
    assert(vita_hang(32, -32, 0) == VITA_HOLD);
    assert(vita_hang(0, 0, -1) == VITA_HOLD);
    puts("[PASS] test_hanging");
}

int main(void) {
    test_cutscene_buttons();
    test_hanging();
    test_stick_and_aim_curve();
    test_stick_nav_and_autorepeat();
    test_touch_and_menu_cursor();
    test_vita_fps_logic();
    puts("ALL VITA CONTROLS UNIT TESTS PASSED!");
    return 0;
}
