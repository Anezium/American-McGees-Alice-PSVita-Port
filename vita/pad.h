// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <math.h>

typedef enum { VITA_OTHER, VITA_CROSS, VITA_TRIANGLE, VITA_START } VitaPadButton;
typedef enum { VITA_DEFAULT, VITA_ESCAPE, VITA_SKIP, VITA_CENTER } VitaPadAction;

static inline VitaPadAction vita_pad_action(VitaPadButton button, int roqCut, int engineCut, int game) {
    if (button == VITA_START) return VITA_ESCAPE;
    if (button == VITA_CROSS || button == VITA_TRIANGLE) {
        if (engineCut) return VITA_SKIP;
        if (roqCut) return VITA_ESCAPE;
    }
    return game && button == VITA_TRIANGLE ? VITA_CENTER : VITA_DEFAULT;
}

typedef enum { VITA_HOLD, VITA_PULL, VITA_DROP, VITA_SHIMMY_LEFT, VITA_SHIMMY_RIGHT } VitaHang;

static inline VitaHang vita_hang(int forward, int right, int up) {
    int x = right < 0 ? -right : right;
    int y = forward < 0 ? -forward : forward;
    if (up > 0) return VITA_PULL;
    if (y >= x && y > 32) return forward > 0 ? VITA_PULL : VITA_DROP;
    if (x > 32) return right < 0 ? VITA_SHIMMY_LEFT : VITA_SHIMMY_RIGHT;
    return VITA_HOLD;
}

// CL_JoystickMove multiplies the movement axes by 256/32768. Its two look
// axes use the full signed range. Keep a circular gate in both cases.
static inline float vita_stick(unsigned char x, unsigned char y, int full, int out[2]) {
    float dx = (int)x - 128, dy = (int)y - 128;
    float radius = sqrtf(dx * dx + dy * dy);
    if (radius <= 24) {
        out[0] = out[1] = 0;
        return 0;
    }
    float amount = radius >= 127 ? 1 : (radius - 24) / 103;
    float scale = amount * full / radius;
    out[0] = (int)roundf(dx * scale);
    out[1] = (int)roundf(dy * scale);
    return amount;
}

// Smooth progressive aiming curve for the right stick: fine precision nea
// center (0.153 at 30% deflection) while preserving full 1.0 turn speed at
// the rim, strictly monotonic on [0, 1] with non-zero initial slope.
static inline float vita_stick_curve(float amount) {
    if (amount <= 0.0f) return 0.0f;
    if (amount >= 1.0f) return 1.0f;
    return amount * (0.30f + 0.70f * amount);
}

static inline float vita_stick_look(unsigned char x, unsigned char y, int full, int out[2]) {
    float dx = (int)x - 128, dy = (int)y - 128;
    float radius = sqrtf(dx * dx + dy * dy);
    if (radius <= 24) {
        out[0] = out[1] = 0;
        return 0;
    }
    float amount = radius >= 127 ? 1.0f : (radius - 24.0f) / 103.0f;
    float curved = vita_stick_curve(amount);
    float scale = curved * full / radius;
    out[0] = (int)roundf(dx * scale);
    out[1] = (int)roundf(dy * scale);
    return curved;
}

// Digital menu navigation from the left stick with ~50% enter / ~35% exit
// hysteresis to prevent direction chatter near the threshold.
enum {
    VITA_NAV_UP    = 1u << 0,
    VITA_NAV_DOWN  = 1u << 1,
    VITA_NAV_LEFT  = 1u << 2,
    VITA_NAV_RIGHT = 1u << 3,
    VITA_NAV_ENTER_THRESHOLD = 64,
    VITA_NAV_EXIT_THRESHOLD  = 45,
    VITA_REPEAT_INITIAL_MS   = 360,
    VITA_REPEAT_PERIOD_MS    = 75,
    VITA_TOUCH_DEFAULT_MAX_X = 1919,
    VITA_TOUCH_DEFAULT_MAX_Y = 1087,
    VITA_CURSOR_MAX_DT_MS    = 100
};

static inline unsigned vita_stick_nav(unsigned char x, unsigned char y, unsigned prev_mask) {
    int dx = (int)x - 128;
    int dy = (int)y - 128;
    unsigned mask = 0;

    if (dy <= -VITA_NAV_ENTER_THRESHOLD) {
        mask |= VITA_NAV_UP;
    } else if (dy >= VITA_NAV_ENTER_THRESHOLD) {
        mask |= VITA_NAV_DOWN;
    } else if ((prev_mask & VITA_NAV_UP) && dy <= -VITA_NAV_EXIT_THRESHOLD) {
        mask |= VITA_NAV_UP;
    } else if ((prev_mask & VITA_NAV_DOWN) && dy >= VITA_NAV_EXIT_THRESHOLD) {
        mask |= VITA_NAV_DOWN;
    }

    if (dx <= -VITA_NAV_ENTER_THRESHOLD) {
        mask |= VITA_NAV_LEFT;
    } else if (dx >= VITA_NAV_ENTER_THRESHOLD) {
        mask |= VITA_NAV_RIGHT;
    } else if ((prev_mask & VITA_NAV_LEFT) && dx <= -VITA_NAV_EXIT_THRESHOLD) {
        mask |= VITA_NAV_LEFT;
    } else if ((prev_mask & VITA_NAV_RIGHT) && dx >= VITA_NAV_EXIT_THRESHOLD) {
        mask |= VITA_NAV_RIGHT;
    }

    return mask;
}

typedef struct {
    unsigned prev_mask;
    int next_time[4];
} VitaNavRepeat;

static inline void vita_nav_repeat_reset(VitaNavRepeat *r) {
    r->prev_mask = 0;
    for (int i = 0; i < 4; ++i)
        r->next_time[i] = 0;
}

// Returns a bitmask of directions (VITA_NAV_*) that should emit a menu key-down
// event at timestamp now_ms: immediate on press, then after VITA_REPEAT_INITIAL_MS,
// then every VITA_REPEAT_PERIOD_MS.
static inline unsigned vita_nav_repeat_update(VitaNavRepeat *r, unsigned mask, int now_ms) {
    unsigned fire = 0;
    for (int i = 0; i < 4; ++i) {
        unsigned bit = 1u << i;
        if (!(mask & bit)) {
            r->next_time[i] = 0;
            continue;
        }
        if (!(r->prev_mask & bit)) {
            fire |= bit;
            r->next_time[i] = now_ms + VITA_REPEAT_INITIAL_MS;
        } else if (now_ms - r->next_time[i] >= 0) {
            fire |= bit;
            int next = r->next_time[i] + VITA_REPEAT_PERIOD_MS;
            if (now_ms - next >= 0)
                next = now_ms + VITA_REPEAT_PERIOD_MS;
            r->next_time[i] = next;
        }
    }
    r->prev_mask = mask;
    return fire;
}

typedef struct {
    int min_x, max_x;
    int min_y, max_y;
} VitaTouchPanel;

static inline VitaTouchPanel vita_touch_panel_or_default(const VitaTouchPanel *panel) {
    if (panel && panel->max_x > panel->min_x && panel->max_y > panel->min_y)
        return *panel;
    return (VitaTouchPanel){ 0, VITA_TOUCH_DEFAULT_MAX_X, 0, VITA_TOUCH_DEFAULT_MAX_Y };
}

// Convert PS Vita front touch panel coordinates (e.g. 0..1919 x 0..1087) into
// UI screen pixel coordinates [0..vid_w-1, 0..vid_h-1].
static inline void vita_touch_to_ui(
    int raw_x, int raw_y, const VitaTouchPanel *panel,
    int vid_w, int vid_h, int *out_x, int *out_y) {
    VitaTouchPanel p = vita_touch_panel_or_default(panel);
    int max_ui_x = vid_w > 1 ? vid_w - 1 : 0;
    int max_ui_y = vid_h > 1 ? vid_h - 1 : 0;
    float nx = (float)(raw_x - p.min_x) / (float)(p.max_x - p.min_x);
    float ny = (float)(raw_y - p.min_y) / (float)(p.max_y - p.min_y);
    if (nx < 0.0f) nx = 0.0f;
    else if (nx > 1.0f) nx = 1.0f;
    if (ny < 0.0f) ny = 0.0f;
    else if (ny > 1.0f) ny = 1.0f;
    int x = (int)roundf(nx * (float)max_ui_x);
    int y = (int)roundf(ny * (float)max_ui_y);
    if (x < 0) x = 0;
    else if (x > max_ui_x) x = max_ui_x;
    if (y < 0) y = 0;
    else if (y > max_ui_y) y = max_ui_y;
    if (out_x) *out_x = x;
    if (out_y) *out_y = y;
}

typedef struct {
    float x, y;
    int initialized;
} VitaMenuCursor;

static inline int vita_cursor_dt_ms(int now_ms, int *last_ms) {
    if (!last_ms) return 0;
    int prev = *last_ms;
    *last_ms = now_ms;
    if (prev == 0) return 0;
    int dt = now_ms - prev;
    if (dt <= 0 || dt > VITA_CURSOR_MAX_DT_MS) return 0;
    return dt;
}

static inline void vita_cursor_clamp(VitaMenuCursor *c, int min_x, int max_x, int min_y, int max_y) {
    if (max_x < min_x) max_x = min_x;
    if (max_y < min_y) max_y = min_y;
    if (c->x < (float)min_x) c->x = (float)min_x;
    else if (c->x > (float)max_x) c->x = (float)max_x;
    if (c->y < (float)min_y) c->y = (float)min_y;
    else if (c->y > (float)max_y) c->y = (float)max_y;
}

static inline void vita_cursor_set(VitaMenuCursor *c, int x, int y, int min_x, int max_x, int min_y, int max_y) {
    c->x = (float)x;
    c->y = (float)y;
    c->initialized = 1;
    vita_cursor_clamp(c, min_x, max_x, min_y, max_y);
}

// Advance the menu cursor using the right stick with progressive response and
// real-time dt_ms scaling. Returns 1 if the stick is outside the deadzone.
static inline int vita_cursor_step_stick(
    VitaMenuCursor *c, unsigned char rx, unsigned char ry, int dt_ms,
    int vid_w, int vid_h, int min_x, int max_x, int *out_dx, int *out_dy) {
    int look[2] = { 0, 0 };
    float mag = vita_stick_look(rx, ry, 1000, look);
    if (out_dx) *out_dx = 0;
    if (out_dy) *out_dy = 0;
    if (mag <= 0.0f) return 0;

    int max_y = vid_h > 1 ? vid_h - 1 : 0;
    if (!c->initialized) {
        c->x = (float)(vid_w / 2);
        c->y = (float)(vid_h / 2);
        c->initialized = 1;
        vita_cursor_clamp(c, min_x, max_x, 0, max_y);
    }

    int prev_ix = (int)roundf(c->x);
    int prev_iy = (int)roundf(c->y);
    if (dt_ms > 0) {
        if (dt_ms > VITA_CURSOR_MAX_DT_MS) dt_ms = VITA_CURSOR_MAX_DT_MS;
        // Full deflection crosses the vertical height in ~1.0 second (~544 px/s on Vita).
        float speed = (float)(vid_h > 0 ? vid_h : 544);
        float dt_sec = (float)dt_ms * 0.001f;
        c->x += ((float)look[0] * 0.001f) * speed * dt_sec;
        c->y += ((float)look[1] * 0.001f) * speed * dt_sec;
        vita_cursor_clamp(c, min_x, max_x, 0, max_y);
    }
    int cur_ix = (int)roundf(c->x);
    int cur_iy = (int)roundf(c->y);
    if (out_dx) *out_dx = cur_ix - prev_ix;
    if (out_dy) *out_dy = cur_iy - prev_iy;
    return 1;
}

// Resolve gameplay FPS target from the archived vita_fps cvar and the one-shot
// R-trigger boot override. Only 60 and 30 are valid targets; R at boot forces
// 30 Hz for the current session without altering the saved cvar.
static inline int vita_resolve_fps(int cvar_fps, int boot_half_refresh) {
    if (boot_half_refresh) return 30;
    return (cvar_fps > 0 && cvar_fps <= 45) ? 30 : 60;
}
