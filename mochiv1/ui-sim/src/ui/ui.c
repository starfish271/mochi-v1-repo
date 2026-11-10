/*
 * ui.c - the four screens, plus what covers them: the celebration, full sleep,
 * the morning alarm, the watch view, and the "Power off?" popup.
 *
 * Layout, left to right:   [ Agenda ]  [ Home ]  [ Mochi ]
 * The tasks sit under Home: scroll up from Home to see the next one.
 * The arrow buttons move between them (PWR left, BOOT right); swiping doesn't.
 * The screens sit side by side in an LVGL "tileview", one tile per screen.
 *
 * Home (with its tasks) and Mochi share one Mochi, on a "stage" in front of the tiles. It
 * doesn't take touches, so they reach the tiles behind it. Moving between them,
 * or scrolling through the tasks, moves only what's around Mochi. Agenda has no Mochi, so the stage slides away with
 * Home on the way there.
 */
#include "ui.h"
#include "screens.h"
#include "parts.h"
#include "theme.h"
#include "pet/pet_config.h"
#include "sprites.h"
#include "mochi.h"
#include "haptics.h"
#include "power.h"
#include "gear.h"
#include <stdio.h>

#define CELEBRATE_MS        2200
#define CELEBRATE_QUIET_MS  1200
#define ALARM_REPEAT_MS     1800

/* Sparkles at take-off */
#define SPARKLE_DELAY_MS 300
#define SPARKLE_MS       500
#define SPARKLE_COUNT    8
#define SPARKLE_START_R  50
#define SPARKLE_END_R    86
#define SPARKLE_CX       (SCREEN_W / 2)
#define SPARKLE_CY       (MOCHI_Y + 56)

static pet_state_t *s_pet;
static lv_obj_t *s_scr, *s_tv, *s_tile[UI_SCREEN_COUNT];
static lv_obj_t *s_stage, *s_overlay, *s_ov_items;
static mochi_view_t *s_mochi;
static mochi_pose_t s_mochi_pose;
static mochi_view_t *s_ov_mochi;
static lv_obj_t *s_watch, *s_watch_time, *s_popup, *s_pair, *s_pair_code;
static void (*s_power_off_cb)(void);
static int s_watch_minute = -1;
static bool s_right_fill, s_right_woke;     /* BOOT is filling a bubble; BOOT's press woke the screen */
static uint32_t s_rev;
static bool s_prev_due;
static float s_scale = 1.0f;

static pet_log_t s_log;
static bool s_celebrating, s_can_undo;
static lv_timer_t *s_cel_timer, *s_alarm_timer, *s_sparkle_timer;

static void show_sleep(void);

pet_state_t *ui_pet(void) { return s_pet; }
bool ui_quiet(void) { return s_pet->mode == PET_MODE_SCHOOL; }
void ui_set_time_scale(float scale) { s_scale = scale; }
float ui_time_scale(void) { return s_scale; }

lv_obj_t *ui_stage(void) { return s_stage; }

bool ui_keep_awake(void)
{
    return ui_pair_code_shown() || s_pet->mode == PET_MODE_ALARM || (log_running() && !log_running_timer());
}

static void watch_show(void);
static void watch_hide(void);
static void popup_close(void);

/* A touch wakes to the watch view. Anything else (an arrow, a timer finishing)
 * wakes to Home, or to the task page if a timer is still running. */
void ui_woke(bool by_touch)
{
    if (by_touch) { watch_show(); return; }
    watch_hide();
    if (!log_running()) ui_show_home(false);
}

void ui_slept(void) { popup_close(); }

int32_t ui_mochi_screen_x(void) { return lv_obj_get_x(s_stage) + MOCHI_X; }

/* There is one Mochi across three screens, so how it looks depends on what's
 * happening, not on which screen is showing. */
static void update_mochi(void)
{
    bool school = s_pet->mode == PET_MODE_SCHOOL;
    bool reading = school || log_running_timer();
    mochi_pose_t pose = reading ? POSE_SLEEPY
                      : pet_task_count(s_pet) > 0 && pet_done_count(s_pet) == pet_task_count(s_pet) ? POSE_HAPPY : POSE_IDLE;
    mochi_set_wear(s_mochi, s_pet);
    mochi_set_book(s_mochi, reading);
    mochi_set_dim(s_mochi, school);
    if (pose != s_mochi_pose) {     /* setting a pose restarts its animation */
        s_mochi_pose = pose;
        mochi_set_pose(s_mochi, pose);
    }
}

void ui_update_scene(void)
{
    update_mochi();
    const lv_image_dsc_t *img = NULL;
    switch (s_pet->mode) {
    case PET_MODE_DAY:    img = sprite_background(log_running_timer() && !s_celebrating ? BG_NIGHT : BG_DAY); break;
    case PET_MODE_SCHOOL: img = NULL; break;      /* black */
    case PET_MODE_SLEEP:  img = sprite_background(BG_NIGHT); break;
    case PET_MODE_ALARM:  img = sprite_background(BG_DUSK); break;
    }
    lv_obj_set_style_bg_image_src(s_scr, img, 0);
    lv_obj_set_style_bg_color(s_scr, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(s_scr, LV_OPA_COVER, 0);
}

static void overlay_open(void)
{
    lv_obj_clean(s_ov_items);
    lv_obj_set_hidden(s_tv, true);
    lv_obj_set_hidden(s_stage, true);
    lv_obj_set_hidden(s_overlay, false);
    lv_obj_set_hidden(mochi_obj(s_ov_mochi), false);
    mochi_set_dim(s_ov_mochi, false);
    mochi_set_wear(s_ov_mochi, s_pet);
}

static void overlay_close(void)
{
    lv_obj_clean(s_ov_items);
    lv_obj_set_hidden(s_overlay, true);
    lv_obj_set_hidden(s_tv, false);
    lv_obj_set_hidden(s_stage, false);
}

/* A small rounded tag, for short words on the full-screen moments. */
static lv_obj_t *add_tag(const char *text, int icon)
{
    lv_obj_t *t = part_box(s_ov_items, 0, 0, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    part_panel_style(t, THEME_WHITE, LV_OPA_90, 8, 2);
    lv_obj_set_style_pad_hor(t, 8, 0);
    lv_obj_set_style_pad_ver(t, 4, 0);
    lv_obj_set_flex_flow(t, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(t, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(t, 5, 0);
    if (icon >= 0) part_icon(t, icon, 2);
    if (icon == ICON_STAR) part_icon(t, ICON_PLUS, 2);     /* the Mico font has no plus sign */
    part_label(t, &mico_20, THEME_INK, text);
    return t;
}

/* ---------- celebration ---------- */

static void sp_x(void *o, int32_t v)   { lv_obj_set_x(o, v); }
static void sp_y(void *o, int32_t v)   { lv_obj_set_y(o, v); }
static void sp_opa(void *o, int32_t v) { lv_obj_set_style_opa(o, v, 0); }
static void sp_done(lv_anim_t *a)       { lv_obj_delete(a->var); }

static void spawn_sparkles(lv_timer_t *t)
{
    (void)t;
    s_sparkle_timer = NULL;      /* one-shot timer: LVGL deletes it */
    for (int i = 0; i < SPARKLE_COUNT; i++) {
        lv_obj_t *s = part_icon(s_ov_items, ICON_SPARK, 3);
        int32_t angle = i * 360 / SPARKLE_COUNT;
        int32_t cos = lv_trigo_cos(angle), sin = lv_trigo_sin(angle);
        int32_t x0 = SPARKLE_CX - 7 + cos * SPARKLE_START_R / LV_TRIGO_SIN_MAX;
        int32_t y0 = SPARKLE_CY - 7 + sin * SPARKLE_START_R / LV_TRIGO_SIN_MAX;
        int32_t dx = cos * (SPARKLE_END_R - SPARKLE_START_R) / LV_TRIGO_SIN_MAX;
        int32_t dy = sin * (SPARKLE_END_R - SPARKLE_START_R) / LV_TRIGO_SIN_MAX;
        lv_obj_set_pos(s, x0, y0);

        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, s);
        lv_anim_set_duration(&a, SPARKLE_MS);
        lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
        lv_anim_set_exec_cb(&a, sp_x);
        lv_anim_set_values(&a, x0, x0 + dx);
        lv_anim_start(&a);
        lv_anim_set_exec_cb(&a, sp_y);
        lv_anim_set_values(&a, y0, y0 + dy);
        lv_anim_start(&a);
        lv_anim_set_exec_cb(&a, sp_opa);
        lv_anim_set_values(&a, LV_OPA_COVER, LV_OPA_TRANSP);
        lv_anim_set_completed_cb(&a, sp_done);
        lv_anim_start(&a);
    }
}

static void end_celebration(void)
{
    if (s_cel_timer) { lv_timer_delete(s_cel_timer); s_cel_timer = NULL; }
    if (s_sparkle_timer) { lv_timer_delete(s_sparkle_timer); s_sparkle_timer = NULL; }
    s_celebrating = false;
    s_can_undo = false;
    overlay_close();
}

static void on_celebration_done(lv_timer_t *t)
{
    (void)t;
    s_cel_timer = NULL;          /* one-shot timer: LVGL deletes it */
    end_celebration();
    if ((pet_task(s_pet, s_log.task)->flags & PET_TASK_BEDTIME) && s_pet->done[s_log.task] && s_pet->mode == PET_MODE_DAY) {
        show_sleep();
        return;
    }
    ui_show_home(false);
    ui_update_scene();
}

static void undo(void)
{
    pet_undo_log(s_pet, &s_log);
    printf("[pet] undo: %s\n", pet_task(s_pet, s_log.task)->name);
    end_celebration();
    ui_show_home(false);
    ui_refresh();
    log_show_task(s_log.task);           /* back to that task's page */
    ui_update_scene();
}

static void on_oops(lv_event_t *e) { (void)e; if (s_can_undo) undo(); }

void ui_task_finished(int task)
{
    bool quiet = ui_quiet();
    s_log = pet_finish_task(s_pet, task);
    printf("[pet] finished: %s (level %d, %d/100)\n", pet_task(s_pet, task)->name, s_pet->level, s_pet->xp);

    s_celebrating = true;
    s_can_undo = true;
    overlay_open();
    ui_refresh();
    ui_update_scene();

    if (quiet) {
        mochi_set_pose(s_ov_mochi, POSE_HAPPY);
        mochi_set_book(s_ov_mochi, false);
        mochi_set_dim(s_ov_mochi, true);
        lv_obj_align(add_tag("1", ICON_STAR), LV_ALIGN_TOP_MID, 0, 30);
    } else {
        haptic_play(HAPTIC_HOP);
        mochi_set_book(s_ov_mochi, false);
        mochi_jump_once(s_ov_mochi, POSE_HAPPY);

        char msg[32];
        if (s_log.leveled_up) snprintf(msg, sizeof(msg), "Level %d! New hat!", s_pet->level);
        else snprintf(msg, sizeof(msg), "You did it!");
        lv_obj_t *top = add_tag(msg, -1);
        lv_obj_align(top, LV_ALIGN_TOP_MID, 0, 12);
        if (PET_PICTURES_ONLY) lv_obj_set_hidden(top, true);
        lv_obj_align(add_tag("1", ICON_STAR), LV_ALIGN_BOTTOM_LEFT, 10, -10);

        lv_obj_t *oops = add_tag("Oops", -1);
        lv_obj_align(oops, LV_ALIGN_BOTTOM_RIGHT, -10, -10);
        lv_obj_set_clickable(oops, true);
        lv_obj_add_event_cb(oops, on_oops, LV_EVENT_CLICKED, NULL);

        s_sparkle_timer = lv_timer_create(spawn_sparkles, SPARKLE_DELAY_MS, NULL);
        lv_timer_set_repeat_count(s_sparkle_timer, 1);
    }
    s_cel_timer = lv_timer_create(on_celebration_done, quiet ? CELEBRATE_QUIET_MS : CELEBRATE_MS, NULL);
    lv_timer_set_repeat_count(s_cel_timer, 1);
}

/* ---------- full sleep and the alarm ---------- */

static void show_sleep(void)
{
    if (log_running()) log_stop_running();
    pet_set_mode(s_pet, PET_MODE_SLEEP);
    haptic_set_silent(false);
    overlay_open();
    mochi_set_pose(s_ov_mochi, POSE_SLEEP);
    mochi_set_book(s_ov_mochi, false);

    lv_obj_t *moon = part_icon(s_ov_items, PET_ICON_MOON, 3);
    lv_obj_set_pos(moon, 24, 24);
    lv_obj_t *stars = part_box(s_ov_items, 0, 0, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(stars, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(stars, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(stars, 6, 0);
    part_icon(stars, ICON_STAR, 2);
    lv_obj_t *n = part_label(stars, &mico_20, THEME_MOON_TEXT, "");
    lv_label_set_text_fmt(n, "%d", pet_done_count(s_pet));
    lv_obj_align(stars, LV_ALIGN_TOP_RIGHT, -20, 30);
    lv_obj_t *night = part_words(s_ov_items, &mico_20, THEME_MOON_TEXT, "Good night!");
    lv_obj_align(night, LV_ALIGN_TOP_MID, 0, 78);
    ui_refresh();
    ui_update_scene();
    printf("[pet] full sleep: touch does nothing until the alarm\n");
}

static void alarm_buzz(lv_timer_t *t) { (void)t; haptic_play(HAPTIC_ALARM); }

static void on_morning(void *user)
{
    (void)user;
    lv_timer_delete(s_alarm_timer);
    s_alarm_timer = NULL;
    overlay_close();
    pet_new_day(s_pet);
    ui_show_home(false);
    ui_refresh();
    ui_update_scene();
    haptic_play(HAPTIC_KNOCK);
    printf("[pet] good morning\n");
}

static void show_alarm(void)
{
    pet_set_mode(s_pet, PET_MODE_ALARM);
    overlay_open();
    mochi_set_book(s_ov_mochi, false);
    mochi_set_pose(s_ov_mochi, POSE_JUMP);
    part_bubble(s_ov_items, ICON_HEART, "Wake up!", TASK_PLAIN, 0, 0, on_morning, NULL);
    ui_update_scene();
    haptic_play(HAPTIC_ALARM);
    s_alarm_timer = lv_timer_create(alarm_buzz, ALARM_REPEAT_MS, NULL);
    printf("[pet] alarm: hold the bubble to start the day\n");
}

static void enter_school(void)
{
    if (log_running()) log_stop_running();
    pet_set_mode(s_pet, PET_MODE_SCHOOL);
    haptic_set_silent(true);
    ui_show_home(false);
    lv_obj_set_hidden(s_tile[UI_SCREEN_MOCHI], true);   /* no dress-up at school */
    printf("[pet] school quiet time\n");
}

static void leave_school(void)
{
    pet_set_mode(s_pet, PET_MODE_DAY);
    haptic_set_silent(false);
    lv_obj_set_hidden(s_tile[UI_SCREEN_MOCHI], false);
    ui_show_home(false);
    printf("[pet] school's out\n");
}

/* The schedule's moments (pet.c decides when; this shows them). */
static void handle_events(uint32_t ev)
{
    if (s_celebrating) { s_pet->events |= ev; return; }   /* after the celebration */
    if ((ev & PET_EVENT_SCHOOL_END) && s_pet->mode == PET_MODE_SCHOOL) leave_school();
    if ((ev & PET_EVENT_SCHOOL_START) && s_pet->mode == PET_MODE_DAY) enter_school();
    if ((ev & PET_EVENT_BEDTIME) && (s_pet->mode == PET_MODE_DAY || s_pet->mode == PET_MODE_SCHOOL)) {
        lv_obj_set_hidden(s_tile[UI_SCREEN_MOCHI], false);
        watch_hide();
        popup_close();
        ui_show_home(false);
        show_sleep();
    }
    if ((ev & PET_EVENT_ALARM) && s_pet->mode == PET_MODE_SLEEP) {
        watch_hide();
        power_wake();
        show_alarm();
    }
    if (ev & PET_EVENT_NEW_DAY) printf("[pet] a new day: %d tasks today\n", pet_task_count(s_pet));
}

void ui_demo_next_mode(void)
{
    power_wake();
    watch_hide();
    popup_close();
    if (s_celebrating) end_celebration();
    switch (s_pet->mode) {
    case PET_MODE_DAY:
        enter_school();
        break;
    case PET_MODE_SCHOOL:
        lv_obj_set_hidden(s_tile[UI_SCREEN_MOCHI], false);
        ui_show_home(false);
        show_sleep();
        return;
    case PET_MODE_SLEEP:
        show_alarm();
        return;
    case PET_MODE_ALARM:
        return;      /* only holding the bubble ends the alarm */
    }
    ui_refresh();
    ui_update_scene();
}

void ui_set_battery(int percent) { home_set_battery(percent); }

/* ---------- the arrow buttons ---------- */

static void arrow(int dir)
{
    if (power_wake()) return;           /* a press that wakes the screen only wakes it (ui_woke) */
    if (ui_power_popup_open()) return;  /* answer the popup by touch */
    if (ui_watch_shown()) {
        watch_hide();
        if (s_pet->mode != PET_MODE_SLEEP && !log_running()) ui_show_home(false);
        return;
    }
    if (s_pet->mode == PET_MODE_SLEEP || s_pet->mode == PET_MODE_ALARM) return;
    if (s_celebrating) return;
    if (log_running()) { log_stop_running(); return; }   /* leave the timer without finishing */
    if (ui_current_screen() == UI_SCREEN_HOME && log_page() > 0) return;   /* Agenda and Mochi are reached from Home itself */
    int last = s_pet->mode == PET_MODE_SCHOOL ? UI_SCREEN_HOME : UI_SCREEN_MOCHI;   /* no dress-up at school */
    int next = (int)ui_current_screen() + dir;
    if (next < 0 || next > last) return;
    ui_show_screen((ui_screen_t)next, true);
}

void ui_press_left(void)  { arrow(-1); }

/* Mochi jumps for joy and a heart floats up. */
static void emote(void)
{
    mochi_jump_once(s_mochi, s_mochi_pose);
    home_heart();
    haptic_play(HAPTIC_HOP);
}

void ui_right_pressed(void)
{
    if (power_state() == POWER_ASLEEP) { s_right_woke = true; power_wake(); return; }   /* only wakes */
    power_wake();
    if (ui_power_popup_open() || s_celebrating || ui_watch_shown()) return;
    if (s_pet->mode == PET_MODE_SLEEP || s_pet->mode == PET_MODE_ALARM) return;
    if (ui_current_screen() == UI_SCREEN_HOME && log_page() > 0) s_right_fill = log_button_hold(true);
}

void ui_right_released(bool held)
{
    if (s_right_woke) { s_right_woke = false; return; }
    if (s_right_fill) { log_button_hold(false); s_right_fill = false; }
    if (!held) ui_press_right();
}

void ui_hold_right(void)
{
    if (s_right_woke || s_right_fill) return;   /* only woke the screen / the bubble's own fill decides */
    if (power_wake()) return;           /* a press that wakes the screen only wakes it */
    if (ui_power_popup_open() || s_celebrating) return;
    /* Full sleep can't reach Agenda (the arrows do nothing), so holding here is how
     * to get to the alarm until there's a real clock. */
    if (s_pet->mode == PET_MODE_SLEEP) { ui_demo_next_mode(); return; }
    if (s_pet->mode == PET_MODE_ALARM) return;       /* only holding the bubble ends the alarm */
    if (!ui_watch_shown()) {
        if (ui_current_screen() == UI_SCREEN_AGENDA) { ui_demo_next_mode(); return; }
        if (ui_current_screen() == UI_SCREEN_HOME && log_page() > 0) { log_hold_current(); return; }
    }
    if (s_pet->mode == PET_MODE_SCHOOL) return;      /* no emoting at school */
    emote();
}
void ui_press_right(void) { arrow(+1); }

/* ---------- the watch view ---------- */

bool ui_watch_shown(void) { return !lv_obj_is_hidden(s_watch); }

static void update_watch_clock(void)
{
    int minute = pet_minute_of_day(s_pet);
    if (minute == s_watch_minute) return;
    s_watch_minute = minute;
    int h = (minute / 60) % 12;
    lv_label_set_text_fmt(s_watch_time, "%d:%02d", h ? h : 12, minute % 60);
}

/* The time over Mochi. In full sleep the night words make room for it. */
static void watch_show(void)
{
    if (ui_watch_shown()) return;
    update_watch_clock();
    bool dark = !lv_obj_is_hidden(s_overlay) || s_pet->mode == PET_MODE_SCHOOL || log_running_timer();
    lv_obj_set_style_text_color(s_watch_time, dark ? THEME_CLOCK : THEME_INK, 0);
    lv_obj_set_hidden(s_tv, true);
    if (!lv_obj_is_hidden(s_overlay)) lv_obj_set_hidden(s_ov_items, true);
    lv_obj_set_hidden(s_watch, false);
}

static void watch_hide(void)
{
    if (!ui_watch_shown()) return;
    lv_obj_set_hidden(s_watch, true);
    if (!lv_obj_is_hidden(s_overlay)) lv_obj_set_hidden(s_ov_items, false);
    else lv_obj_set_hidden(s_tv, false);
}

/* Sliding a finger up the watch opens the device to Home. A tap does nothing. */
#define WATCH_SLIDE_PX 40
static int32_t s_watch_press_y;

static void on_watch_touch(lv_event_t *e)
{
    lv_point_t p;
    lv_indev_get_point(lv_indev_active(), &p);
    if (lv_event_get_code(e) == LV_EVENT_PRESSED) { s_watch_press_y = p.y; return; }
    if (s_watch_press_y - p.y < WATCH_SLIDE_PX) return;     /* not far enough up */
    watch_hide();
    if (s_pet->mode != PET_MODE_SLEEP && !log_running()) ui_show_home(false);
}

static void build_watch(void)
{
    s_watch = part_box(s_scr, 0, 0, SCREEN_W, SCREEN_H);
    lv_obj_set_clickable(s_watch, true);           /* taps do nothing here; a slide up opens Home */
    lv_obj_add_event_cb(s_watch, on_watch_touch, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(s_watch, on_watch_touch, LV_EVENT_RELEASED, NULL);
    s_watch_time = part_label(s_watch, &mico_40, THEME_INK, "");    /* the same big time as Home */
    lv_obj_align(s_watch_time, LV_ALIGN_TOP_MID, 0, BIG_TIME_Y);
    lv_obj_set_hidden(s_watch, true);
}

/* ---------- "Power off?" ---------- */

#define POPUP_W   220
#define POPUP_H   150
#define POPUP_BTN_W 76
#define POPUP_BTN_H 56

bool ui_power_popup_open(void) { return !lv_obj_is_hidden(s_popup); }
void ui_set_power_off_cb(void (*cb)(void)) { s_power_off_cb = cb; }

static void popup_close(void) { if (s_popup) lv_obj_set_hidden(s_popup, true); }

static void on_popup_no(lv_event_t *e)  { (void)e; popup_close(); haptic_play(HAPTIC_TICK); }

static void on_popup_yes(lv_event_t *e)
{
    (void)e;
    popup_close();
    printf("[pet] power off: saving level %d, %d/100\n", s_pet->level, s_pet->xp);
    if (s_power_off_cb) s_power_off_cb();
}

void ui_ask_power_off(void)
{
    power_wake();
    if (ui_power_popup_open()) return;
    lv_obj_set_hidden(s_popup, false);
    haptic_play(HAPTIC_HOLD);
}

static lv_obj_t *popup_button(lv_obj_t *card, int x, lv_color_t fill, int icon, lv_event_cb_t cb)
{
    lv_obj_t *b = lv_button_create(card);
    lv_obj_remove_style_all(b);
    part_panel_style(b, fill, LV_OPA_COVER, 14, 3);
    lv_obj_set_pos(b, x, POPUP_H - POPUP_BTN_H - 18);
    lv_obj_set_size(b, POPUP_BTN_W, POPUP_BTN_H);
    lv_obj_center(part_icon(b, icon, 3));
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, NULL);
    return b;
}

/* ---------- pairing code ---------- */

bool ui_pair_code_shown(void) { return s_pair && !lv_obj_is_hidden(s_pair); }

void ui_show_pair_code(uint32_t code)
{
    power_wake();
    watch_hide();
    lv_label_set_text_fmt(s_pair_code, "%06u", (unsigned)(code % 1000000));
    lv_obj_set_hidden(s_pair, false);
    haptic_play(HAPTIC_KNOCK);
    printf("[ble] pairing code on screen\n");
}

void ui_hide_pair_code(void) { if (s_pair) lv_obj_set_hidden(s_pair, true); }

static void build_pair(void)
{
    s_pair = part_box(s_scr, 0, 0, SCREEN_W, SCREEN_H);
    lv_obj_set_clickable(s_pair, true);               /* nothing behind it can be pressed */
    lv_obj_set_style_bg_color(s_pair, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(s_pair, LV_OPA_50, 0);
    lv_obj_t *card = part_box(s_pair, (SCREEN_W - POPUP_W) / 2, (SCREEN_H - POPUP_H) / 2, POPUP_W, POPUP_H);
    part_panel_style(card, THEME_WHITE, LV_OPA_COVER, 18, 3);
    lv_obj_t *q = part_label(card, &mico_20, THEME_INK, "Pairing code");
    lv_obj_align(q, LV_ALIGN_TOP_MID, 0, 18);
    s_pair_code = part_label(card, &mico_40, THEME_INK, "");
    lv_obj_align(s_pair_code, LV_ALIGN_CENTER, 0, 10);
    lv_obj_t *hint = part_label(card, &mico_16, THEME_INK, "Type it on the phone");
    lv_obj_align(hint, LV_ALIGN_BOTTOM_MID, 0, -12);
    lv_obj_set_hidden(s_pair, true);
}

static void build_popup(void)
{
    s_popup = part_box(s_scr, 0, 0, SCREEN_W, SCREEN_H);
    lv_obj_set_clickable(s_popup, true);           /* nothing behind it can be pressed */
    lv_obj_set_style_bg_color(s_popup, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(s_popup, LV_OPA_50, 0);
    lv_obj_t *card = part_box(s_popup, (SCREEN_W - POPUP_W) / 2, (SCREEN_H - POPUP_H) / 2, POPUP_W, POPUP_H);
    part_panel_style(card, THEME_WHITE, LV_OPA_COVER, 18, 3);
    lv_obj_t *q = part_words(card, &mico_20, THEME_INK, "Power off?");
    lv_obj_align(q, LV_ALIGN_TOP_MID, 0, 18);
    /* No on the left, yes on the right */
    popup_button(card, 24, THEME_NO, ICON_NONE, on_popup_no);
    popup_button(card, POPUP_W - 24 - POPUP_BTN_W, THEME_GREEN, ICON_CHECK, on_popup_yes);
    lv_obj_set_hidden(s_popup, true);
}

/* ---------- setup ---------- */

ui_screen_t ui_current_screen(void)
{
    return (ui_screen_t)lv_obj_get_index(lv_tileview_get_tile_active(s_tv));
}

void ui_show_screen(ui_screen_t screen, bool animate)
{
    lv_tileview_set_tile_by_index(s_tv, screen, 0, animate ? LV_ANIM_ON : LV_ANIM_OFF);
}

void ui_show_home(bool animate)
{
    ui_show_screen(UI_SCREEN_HOME, animate);
    log_show_page(0, animate);
}

static void on_tile_changed(lv_event_t *e)
{
    (void)e;
    haptic_play(HAPTIC_TICK);
}

/* Left of Home, the stage moves with Home. From Home rightward it stays put. */
static void on_tiles_scrolled(lv_event_t *e)
{
    (void)e;
    int32_t past_home = SCREEN_W * UI_SCREEN_HOME - lv_obj_get_scroll_x(s_tv);
    lv_obj_set_x(s_stage, past_home > 0 ? past_home : 0);
}

/* A full-screen tile with a transparent background. */
static lv_obj_t *add_tile(lv_obj_t *tv, int col, lv_dir_t dir)
{
    lv_obj_t *tile = lv_tileview_add_tile(tv, col, 0, dir);
    lv_obj_set_style_bg_opa(tile, LV_OPA_TRANSP, 0);
    lv_obj_set_style_pad_all(tile, 0, 0);
    lv_obj_set_scrollable(tile, false);
    return tile;
}

void ui_init(pet_state_t *pet)
{
    s_pet = pet;
    s_scr = lv_screen_active();
    lv_obj_set_style_text_font(s_scr, &mico_20, 0);
    lv_obj_set_style_text_color(s_scr, THEME_INK, 0);
    lv_obj_set_scrollable(s_scr, false);     /* the stage slides off the edge */

    s_tv = lv_tileview_create(s_scr);
    lv_obj_set_style_bg_opa(s_tv, LV_OPA_TRANSP, 0);
    lv_obj_set_scrollbar_mode(s_tv, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_scrollable(s_tv, false);      /* the arrow buttons change screens, not swipes */

    /* A saved outfit might name an item that no longer exists or isn't unlocked. */
    for (int c = 0; c < GEAR_CAT_COUNT; c++) {
        int w = pet->wear[c];
        if (w >= gear_item_count(c) || (w >= 0 && !gear_item_unlocked(pet, c, w))) pet->wear[c] = -1;
    }

    s_stage = part_box(s_scr, 0, 0, SCREEN_W, SCREEN_H);
    s_mochi = mochi_create(s_stage);
    s_mochi_pose = POSE_IDLE;

    /* dir = which way you're allowed to move *from* that tile. */
    s_tile[UI_SCREEN_AGENDA] = add_tile(s_tv, UI_SCREEN_AGENDA, LV_DIR_RIGHT);
    s_tile[UI_SCREEN_HOME]   = add_tile(s_tv, UI_SCREEN_HOME,   LV_DIR_LEFT | LV_DIR_RIGHT);
    s_tile[UI_SCREEN_MOCHI]  = add_tile(s_tv, UI_SCREEN_MOCHI,  LV_DIR_LEFT);

    agenda_build(s_tile[UI_SCREEN_AGENDA]);
    log_build(s_tile[UI_SCREEN_HOME]);         /* the vertical scroller: Home on top, tasks below */
    home_build(s_tile[UI_SCREEN_HOME], log_home_page());
    closet_build(s_tile[UI_SCREEN_MOCHI]);

    lv_tileview_set_tile_by_index(s_tv, UI_SCREEN_HOME, 0, LV_ANIM_OFF);
    lv_obj_add_event_cb(s_tv, on_tile_changed, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_add_event_cb(s_tv, on_tiles_scrolled, LV_EVENT_SCROLL, NULL);

    /* The full-screen moments: covers everything and swallows touches. */
    s_overlay = part_box(s_scr, 0, 0, SCREEN_W, SCREEN_H);
    lv_obj_set_clickable(s_overlay, true);
    s_ov_mochi = mochi_create(s_overlay);
    s_ov_items = part_box(s_overlay, 0, 0, SCREEN_W, SCREEN_H);
    lv_obj_set_hidden(s_overlay, true);

    build_watch();
    build_popup();
    build_pair();

    s_rev = 0;
    s_prev_due = pet->due;
    ui_refresh();
    ui_update_scene();

    /* Start in whatever the schedule says for this time of day */
    if (pet->mode == PET_MODE_SCHOOL) {
        haptic_set_silent(true);
        lv_obj_set_hidden(s_tile[UI_SCREEN_MOCHI], true);
    } else if (pet->mode == PET_MODE_SLEEP) {
        show_sleep();
    }
    if (pet->due && pet->mode == PET_MODE_DAY) haptic_play(HAPTIC_KNOCK);
}

void ui_refresh(void)
{
    uint32_t ev = pet_take_events(s_pet);
    if (ev) handle_events(ev);
    home_update_clock(s_pet);
    update_watch_clock();
    if (s_rev == s_pet->rev) return;
    s_rev = s_pet->rev;
    agenda_refresh(s_pet);
    home_refresh(s_pet);
    log_refresh(s_pet);
    closet_refresh(s_pet);
    update_mochi();
    if (s_pet->due && !s_prev_due && s_pet->mode == PET_MODE_DAY) haptic_play(HAPTIC_KNOCK);
    s_prev_due = s_pet->due;
}
