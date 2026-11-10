/*
 * power.c - see power.h.
 *
 * LVGL already tracks how long it has been since the last touch. While asleep,
 * an invisible shield on the top layer catches the touch that wakes the screen,
 * so it can't press whatever is underneath. Drawing stops too, since nobody can
 * see it.
 */
#include "power.h"
#include "parts.h"
#include "theme.h"
#include "ui.h"
#include <stdio.h>

#define POWER_TICK_MS 100

static power_backlight_cb_t s_backlight;
static power_state_t s_state = POWER_BRIGHT;
static lv_obj_t *s_shield;
static bool s_shield_pressed, s_by_touch;

static void set_state(power_state_t state)
{
    lv_display_t *disp = lv_display_get_default();
    power_state_t was = s_state;
    s_state = state;
    s_backlight(state == POWER_BRIGHT ? 100 : state == POWER_DIM ? POWER_DIM_PERCENT : 0);
    if (state == POWER_ASLEEP) {
        lv_obj_set_hidden(s_shield, false);
        ui_slept();
        lv_refr_now(disp);     /* the simulator's stand-in backlight has to draw before drawing stops */
        lv_display_enable_invalidation(disp, false);
    } else if (was == POWER_ASLEEP) {
        lv_display_enable_invalidation(disp, true);
        lv_obj_invalidate(lv_screen_active());
        if (!s_shield_pressed) lv_obj_set_hidden(s_shield, true);
        ui_woke(s_by_touch);
    }
    printf("[power] %s\n", state == POWER_BRIGHT ? "bright" : state == POWER_DIM ? "dim" : "asleep");
}

bool power_wake(void)
{
    bool was_asleep = s_state == POWER_ASLEEP;
    s_by_touch = false;
    lv_display_trigger_activity(lv_display_get_default());
    if (s_state != POWER_BRIGHT) set_state(POWER_BRIGHT);
    return was_asleep;
}

void power_screen_off(void)
{
    if (s_state != POWER_ASLEEP) set_state(POWER_ASLEEP);
}

static void on_shield(lv_event_t *e)
{
    switch (lv_event_get_code(e)) {
    case LV_EVENT_PRESSED:
        s_shield_pressed = true;
        if (s_state == POWER_ASLEEP) {
            s_by_touch = true;
            lv_display_trigger_activity(lv_display_get_default());
            set_state(POWER_BRIGHT);
        } else {
            power_wake();
        }
        break;
    case LV_EVENT_RELEASED:
    case LV_EVENT_PRESS_LOST:
        s_shield_pressed = false;       /* stays up until the finger lifts */
        lv_obj_set_hidden(s_shield, true);
        break;
    default:
        break;
    }
}

static void tick(lv_timer_t *t)
{
    (void)t;
    if (ui_keep_awake()) {
        if (s_state != POWER_BRIGHT) power_wake();
        else lv_display_trigger_activity(lv_display_get_default());
        return;
    }
    if (s_state == POWER_ASLEEP) return;
    uint32_t idle = lv_display_get_inactive_time(lv_display_get_default());
    if (idle >= POWER_DIM_AFTER_MS + POWER_DIM_FOR_MS) set_state(POWER_ASLEEP);
    else if (idle >= POWER_DIM_AFTER_MS) { if (s_state != POWER_DIM) set_state(POWER_DIM); }
    else if (s_state != POWER_BRIGHT) set_state(POWER_BRIGHT);
}

void power_init(power_backlight_cb_t backlight)
{
    s_backlight = backlight;
    s_shield = part_box(lv_layer_top(), 0, 0, SCREEN_W, SCREEN_H);
    lv_obj_set_clickable(s_shield, true);
    lv_obj_add_event_cb(s_shield, on_shield, LV_EVENT_ALL, NULL);
    lv_obj_set_hidden(s_shield, true);
    s_backlight(100);
    lv_timer_create(tick, POWER_TICK_MS, NULL);
}

power_state_t power_state(void) { return s_state; }
