/*
 * screen_home.c - what the device wakes on, and the top of the task scroller
 * (scroll for the tasks; see screen_log.c).
 *
 * These stay put while the tasks scroll underneath, so they're built on the
 * Home tile itself:
 *   - the status bar across the top: time, date and battery, with no background
 *   - the level bar up the left side, with the star and level number below it
 *   - the timeline down the right side (built in screen_log.c)
 * Home's own page scrolls with the tasks: Mochi's message bubble, the big time,
 * and the patch for petting Mochi.
 *
 * Big time: whenever Mochi has no message for you, Home shows the time big, and
 * the status bar steps aside. Scroll to a task and the status bar comes back.
 *
 * Mochi's message bubble: when a task is due, Mochi says so, and tapping the
 * bubble goes to the next task. Other messages from Mochi can use it later.
 */
#include "screens.h"
#include "parts.h"
#include "theme.h"
#include "sprites.h"
#include "mochi.h"
#include "haptics.h"
#include "ui.h"
#include "battery.h"
#include "pet/pet_config.h"
#include <stdio.h>

#define HEART_RISE_PX 40
#define HEART_MS    800

#define LEVEL_X     8
#define LEVEL_BAR_W 14
#define LEVEL_TAG_H 24
#define LEVEL_TAG_Y (SCREEN_H - LEVEL_TAG_H - 6)
#define LEVEL_BAR_Y TIMELINE_TOP                        /* the same height as the timeline's top icon */
#define LEVEL_BAR_H (LEVEL_TAG_Y - LEVEL_BAR_Y - 6)
#define LEFT_SPACE  44

#define MSG_TOP     (STATUS_H + 6)                  /* where the task bubbles sit too */
#define MSG_HT      (TIMELINE_TOP - MSG_TOP - 6)

static level_bar_t s_level;
static lv_obj_t *s_level_col, *s_clock;
static lv_obj_t *s_status, *s_time, *s_date, *s_msg, *s_batt, *s_batt_num, *s_batt_low, *s_batt_pct_icon;
static lv_obj_t *s_msg_tail;
static lv_obj_t *s_big_batt;
static int s_page;
static bool s_running, s_dark;     /* a timer or experience is running; the background is dark */
static int s_last_minute = -1, s_batt_pct = -1;

static void on_msg(lv_event_t *e) { (void)e; log_show_page(1, true); }   /* to the next task */

static void heart_y(void *o, int32_t v)   { lv_obj_set_y(o, v); }
static void heart_opa(void *o, int32_t v) { lv_obj_set_style_opa(o, v, 0); }
static void heart_done(lv_anim_t *a)       { lv_obj_delete(a->var); }

/* A heart floats up from Mochi's head and fades out. */
void home_heart(void)
{
    lv_obj_t *heart = part_icon(ui_stage(), ICON_HEART, 4);
    int32_t x = MOCHI_X + (MOCHI_SIZE - 28) / 2, y = MOCHI_Y - 6;
    lv_obj_set_pos(heart, x, y);

    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, heart);
    lv_anim_set_duration(&a, HEART_MS);
    lv_anim_set_values(&a, y, y - HEART_RISE_PX);
    lv_anim_set_exec_cb(&a, heart_y);
    lv_anim_set_completed_cb(&a, heart_done);
    lv_anim_start(&a);
    lv_anim_set_values(&a, LV_OPA_COVER, LV_OPA_TRANSP);
    lv_anim_set_exec_cb(&a, heart_opa);
    lv_anim_set_completed_cb(&a, NULL);
    lv_anim_start(&a);
}

/* Petting: just for fun. */
static void on_pet(lv_event_t *e)
{
    (void)e;
    if (ui_quiet()) return;
    home_heart();
    haptic_play(HAPTIC_PURR);
}

static void build_status(lv_obj_t *tile)
{
    s_status = part_box(tile, 0, 0, SCREEN_W, STATUS_H);    /* no background: just the words */

    s_time = part_label(s_status, &mico_16, THEME_WHITE, "");
    lv_obj_align(s_time, LV_ALIGN_LEFT_MID, 8, 0);
    s_date = part_label(s_status, &mico_16, THEME_WHITE, "");
    lv_obj_align_to(s_date, s_time, LV_ALIGN_OUT_RIGHT_MID, 10, 0);

    /* Battery: number and a drawn percent sign (the Mico font has none), plus a
     * small red battery when low. Hidden when there's no battery. */
    s_batt = part_box(s_status, 0, 0, LV_SIZE_CONTENT, STATUS_H);
    lv_obj_set_flex_flow(s_batt, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(s_batt, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(s_batt, 3, 0);
    s_batt_low = part_icon(s_batt, ICON_BATTERY_LOW, 1);
    s_batt_num = part_label(s_batt, &mico_16, THEME_WHITE, "");
    s_batt_pct_icon = part_icon(s_batt, ICON_PERCENT, 1);
    lv_obj_set_style_image_recolor_opa(s_batt_pct_icon, LV_OPA_COVER, 0);   /* drawn in the text color */
    lv_obj_align(s_batt, LV_ALIGN_RIGHT_MID, -8, 0);
    lv_obj_set_hidden(s_batt, true);
}

static void build_level(lv_obj_t *tile)
{
    /* A bar up the left side that fills from the bottom, with the star and level
     * number below it. One group, so school mode can hide it. */
    s_level_col = part_box(tile, 0, 0, LEFT_SPACE, SCREEN_H);
    s_level.bar = lv_bar_create(s_level_col);
    lv_obj_set_pos(s_level.bar, LEVEL_X + 6, LEVEL_BAR_Y);
    lv_obj_set_size(s_level.bar, LEVEL_BAR_W, LEVEL_BAR_H);    /* taller than wide: LVGL fills it upward */
    lv_bar_set_range(s_level.bar, 0, PET_XP_PER_LEVEL);
    lv_obj_set_style_bg_color(s_level.bar, THEME_WHITE, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(s_level.bar, LV_OPA_80, LV_PART_MAIN);
    lv_obj_set_style_border_color(s_level.bar, THEME_INK, LV_PART_MAIN);
    lv_obj_set_style_border_width(s_level.bar, 2, LV_PART_MAIN);
    lv_obj_set_style_radius(s_level.bar, 5, LV_PART_MAIN);
    lv_obj_set_style_radius(s_level.bar, 3, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(s_level.bar, THEME_PINK, LV_PART_INDICATOR);
    lv_obj_set_clickable(s_level.bar, false);

    lv_obj_t *tag = part_box(s_level_col, LEVEL_X - 2, LEVEL_TAG_Y, LV_SIZE_CONTENT, LEVEL_TAG_H);
    part_panel_style(tag, THEME_WHITE, THEME_GLASS_OPA, 7, 2);
    lv_obj_set_style_pad_hor(tag, 5, 0);
    lv_obj_set_flex_flow(tag, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(tag, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(tag, 3, 0);
    part_icon(tag, ICON_STAR, 1);
    s_level.num = part_label(tag, &mico_16, THEME_INK, "");
}

void home_build(lv_obj_t *tile, lv_obj_t *page)
{
    /* Home's own page (scrolls with the tasks) */

    /* Mochi lives on the stage and ignores touches, so this invisible patch takes the pets. */
    lv_obj_t *pet_spot = part_box(page, MOCHI_X, MOCHI_Y, MOCHI_SIZE, MOCHI_SIZE);
    lv_obj_set_clickable(pet_spot, true);
    lv_obj_add_event_cb(pet_spot, on_pet, LV_EVENT_CLICKED, NULL);

    /* Mochi's message bubble: shown when a task is due. Tap it for the next task. */
    s_msg = part_bubble(page, ICON_ALERT, "Time for a task!", TASK_PLAIN, MSG_TOP, MSG_HT, NULL, NULL);
    part_icon(s_msg, ICON_DOWN, 2);      /* the next task is further down the list */
    lv_obj_set_clickable(s_msg, true);
    lv_obj_add_event_cb(s_msg, on_msg, LV_EVENT_CLICKED, NULL);
    s_msg_tail = lv_obj_get_child(page, -1);   /* the bubble's tail, hidden with it */

    s_clock = part_label(page, &mico_40, THEME_INK, "");      /* the big time */
    lv_obj_align(s_clock, LV_ALIGN_TOP_MID, 0, BIG_TIME_Y);
    s_big_batt = part_icon(page, ICON_BATTERY_LOW, 2);         /* only when the battery is low */
    lv_obj_align_to(s_big_batt, s_clock, LV_ALIGN_OUT_BOTTOM_MID, 0, 6);
    lv_obj_set_hidden(s_big_batt, true);

    /* Fixed on the tile, in front of the scrolling pages */
    build_level(tile);
    build_status(tile);
}

/* With no background, the status words need ink on the daytime sky and a light
 * color on the dark school screen. */
static lv_color_t status_color(void)
{
    return ui_pet()->mode == PET_MODE_SCHOOL || s_dark ? THEME_CLOCK : THEME_INK;
}

void home_set_battery(int percent)
{
    s_batt_pct = percent;
    lv_obj_set_hidden(s_batt, percent < 0);
    if (percent >= 0) {
        lv_label_set_text_fmt(s_batt_num, "%d", percent);
        lv_obj_set_hidden(s_batt_low, percent > BATTERY_LOW_PERCENT);
    }
    home_refresh(ui_pet());
}

void home_set_page(int page)
{
    if (page == s_page) return;
    s_page = page;
    home_refresh(ui_pet());
}

void home_set_running(bool running, bool dark)
{
    s_running = running;
    s_dark = dark;
    home_refresh(ui_pet());
}

bool home_battery_shown(void) { return !lv_obj_is_hidden(s_batt); }
bool home_battery_low(void) { return home_battery_shown() && !lv_obj_is_hidden(s_batt_low); }

void home_update_clock(const pet_state_t *pet)
{
    int minute = pet_minute_of_day(pet);
    if (minute == s_last_minute) return;
    s_last_minute = minute;
    static const char *const DAYS[7] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
    pet_date_t d = pet_date(pet->now);
    lv_label_set_text_fmt(s_date, "%s %d", DAYS[d.wday], d.day);
    int h = (minute / 60) % 12;
    lv_label_set_text_fmt(s_clock, "%d:%02d", h ? h : 12, minute % 60);
    lv_label_set_text_fmt(s_time, "%d:%02d", h ? h : 12, minute % 60);
    lv_obj_align(s_clock, LV_ALIGN_TOP_MID, 0, BIG_TIME_Y);
    lv_obj_align_to(s_big_batt, s_clock, LV_ALIGN_OUT_BOTTOM_MID, 0, 6);
    lv_obj_align_to(s_date, s_time, LV_ALIGN_OUT_RIGHT_MID, 10, 0);
}

void home_refresh(const pet_state_t *pet)
{
    bool school = pet->mode == PET_MODE_SCHOOL;
    bool msg = !school && pet->due;
    bool big = !msg;                                   /* no message from Mochi: the time, big */
    bool low = s_batt_pct >= 0 && s_batt_pct <= BATTERY_LOW_PERCENT;
    lv_obj_set_hidden(s_level_col, school || s_running);   /* the timer ring takes that corner */
    lv_obj_set_hidden(s_msg, !msg);
    lv_obj_set_hidden(s_msg_tail, !msg);
    lv_obj_set_hidden(s_clock, !big);
    lv_obj_set_hidden(s_big_batt, !big || !low);
    lv_obj_set_hidden(s_status, big && s_page == 0);   /* back when you scroll to a task */
    lv_color_t c = status_color();
    lv_obj_set_style_text_color(s_clock, c, 0);
    lv_obj_set_style_text_color(s_time, c, 0);
    lv_obj_set_style_text_color(s_date, c, 0);
    lv_obj_set_style_image_recolor(s_batt_pct_icon, c, 0);
    lv_obj_set_style_text_color(s_batt_num, low ? THEME_NO : c, 0);
    home_update_clock(pet);
    part_level_bar_update(&s_level, pet);
}

bool home_big_time_shown(void) { return !lv_obj_is_hidden(s_clock); }
bool home_status_shown(void) { return !lv_obj_is_hidden(s_status); }
