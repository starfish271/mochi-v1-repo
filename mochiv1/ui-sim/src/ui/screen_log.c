/*
 * screen_log.c - the task pages under Home. Mochi says what to do, and the
 * message bubble is the button.
 *
 *   White   hold to finish
 *   Yellow  hold to start its timer; hold again whenever the work is done
 *   Purple  hold to start its experience, which finishes by itself
 *
 * Home and the tasks share one vertical scroller: page 0 is Home, and the
 * unfinished tasks follow in order, so scrolling from Home shows the next task,
 * and again the one after. At school, holding any task logs it right away,
 * with no timer.
 *
 * The timeline down the right side shows Home (a house) and the day's tasks,
 * three at a time, at the bottom. The one on screen is outlined, and the column slides along
 * as you scroll, so a longer list (more tasks from the parent app) still fits.
 */
#include "screens.h"
#include "parts.h"
#include "theme.h"
#include "sprites.h"
#include "mochi.h"
#include "haptics.h"
#include "power.h"
#include "ui.h"
#include <string.h>

#define RING_SIZE   66
#define RUN_TICK_MS 200
#define BRUSH_X     (MOCHI_X + 40)
#define BRUSH_Y     (MOCHI_Y + 66)
#define BUBBLE_TOP  (STATUS_H + 6)                    /* below Home's status bar */
#define BUBBLE_HT   (TIMELINE_TOP - BUBBLE_TOP - 6)   /* and clear of the timeline */
#define TL_SLOTS    TIMELINE_SLOTS
#define TL_MAX      (PET_MAX_TASKS + 1)                /* Home, then every task of the day */
#define TL_PITCH    (TIMELINE_SLOT + TIMELINE_GAP)
#define TL_SLIDE_MS 180

static lv_obj_t *s_tile, *s_pages, *s_home_page, *s_ring, *s_ring_label, *s_brush;
static lv_obj_t *s_tl, *s_tl_col, *s_tl_slot[TL_MAX], *s_tl_icon[TL_MAX];
static int s_tl_entries, s_tl_first = -1, s_tl_sel = -2;
static const pet_state_t *s_pet;

static int s_rem[PET_MAX_TASKS], s_rem_count, s_page;   /* s_page 0 is Home */
static int s_run_task = -1;
static double s_run_left;
static uint32_t s_run_last;
static lv_timer_t *s_run_timer;
static bool s_done_cache[PET_MAX_TASKS], s_built, s_school_cache;
static uint32_t s_list_rev;

static void rebuild(void);

static void brush_x(void *o, int32_t v) { lv_obj_set_x(o, v); }

/* ---------- the timeline ---------- */

static void tl_y(void *o, int32_t v) { lv_obj_set_y(o, v); }

/* Which timeline entry a page is: 0 is Home, task i is entry i + 1, -1 for none. */
static int entry_for_page(int page)
{
    if (page <= 0) return 0;
    if (page > s_rem_count) return -1;            /* the "All done" page */
    return s_rem[page - 1] + 1;
}

static void update_timeline(int page, bool force)
{
    home_set_page(page);
    int sel = entry_for_page(page);
    if (!force && sel == s_tl_sel) return;
    s_tl_sel = sel;
    for (int e = 0; e < s_tl_entries; e++) {
        bool done = e > 0 && s_pet->done[e - 1], on = e == sel;
        part_panel_style(s_tl_slot[e], done ? THEME_DONE : THEME_WHITE, LV_OPA_90, 10, on ? 3 : 2);
        lv_obj_set_style_border_color(s_tl_slot[e], on ? THEME_PURPLE : THEME_INK, 0);
        lv_obj_set_style_image_opa(s_tl_icon[e], done || on || e == 0 ? LV_OPA_COVER : LV_OPA_60, 0);
    }
    /* Keep the selected icon in view, sliding the column once it passes the middle. */
    int first = (sel < 0 ? s_tl_entries - 1 : sel) - TL_SLOTS / 2;
    if (first > s_tl_entries - TL_SLOTS) first = s_tl_entries - TL_SLOTS;   /* fewer than 3 tasks: stays put */
    if (first < 0) first = 0;
    if (first == s_tl_first) return;
    int32_t from = lv_obj_get_y(s_tl_col), to = -first * TL_PITCH;
    s_tl_first = first;
    lv_anim_delete(s_tl_col, tl_y);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, s_tl_col);
    lv_anim_set_exec_cb(&a, tl_y);
    lv_anim_set_values(&a, from, to);
    lv_anim_set_duration(&a, TL_SLIDE_MS);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_start(&a);
}

static void build_timeline(lv_obj_t *tile)
{
    s_tl = part_box(tile, SCREEN_W - TIMELINE_GAP - TIMELINE_SLOT, TIMELINE_TOP, TIMELINE_SLOT, TL_SLOTS * TL_PITCH - TIMELINE_GAP);
    s_tl_col = part_box(s_tl, 0, 0, TIMELINE_SLOT, TL_MAX * TL_PITCH);   /* taller than the window; it slides */
}

/* One icon per task of the day, under the house. Rebuilt when today's list changes. */
static void fill_timeline(void)
{
    lv_obj_clean(s_tl_col);
    s_tl_entries = pet_task_count(s_pet) + 1;
    lv_obj_t *spine = part_box(s_tl_col, TIMELINE_SLOT / 2 - 2, TIMELINE_SLOT / 2, 4, (s_tl_entries - 1) * TL_PITCH);
    lv_obj_set_style_bg_color(spine, THEME_INK, 0);
    lv_obj_set_style_bg_opa(spine, LV_OPA_COVER, 0);
    for (int e = 0; e < s_tl_entries; e++) {
        s_tl_slot[e] = part_box(s_tl_col, 0, e * TL_PITCH, TIMELINE_SLOT, TIMELINE_SLOT);
        s_tl_icon[e] = part_icon(s_tl_slot[e], e == 0 ? ICON_HOME : pet_task(s_pet, e - 1)->icon, 2);
        lv_obj_center(s_tl_icon[e]);
    }
    s_tl_first = -1;
    s_tl_sel = -2;
}

/* While scrolling, the timeline follows whichever page is nearest. */
static void on_scroll(lv_event_t *e)
{
    (void)e;
    update_timeline((lv_obj_get_scroll_y(s_pages) + SCREEN_H / 2) / SCREEN_H, false);
}

static void update_ring(void)
{
    const pet_task_t *t = pet_task(s_pet, s_run_task);
    lv_arc_set_value(s_ring, (int32_t)(1000.0 * s_run_left / t->seconds));
    int left = (int)(s_run_left + 0.999);
    if (t->kind == TASK_TIMER && left > 0) {
        lv_label_set_text_fmt(s_ring_label, "%d min", (left + 59) / 60);
    } else if (t->kind == TASK_TIMER) {
        lv_label_set_text(s_ring_label, "Time!");
    } else {
        lv_label_set_text_fmt(s_ring_label, "%d:%02d", left / 60, left % 60);
    }
}

static void stop_run_state(void)
{
    if (s_run_timer) { lv_timer_delete(s_run_timer); s_run_timer = NULL; }
    lv_anim_delete(s_brush, brush_x);
    s_run_task = -1;
}

static void run_tick(lv_timer_t *t)
{
    (void)t;
    const pet_task_t *task = pet_task(s_pet, s_run_task);
    double before = s_run_left;
    s_run_left -= lv_tick_elaps(s_run_last) / 1000.0 * ui_time_scale();
    s_run_last = lv_tick_get();
    if (s_run_left < 0) s_run_left = 0;
    update_ring();
    if (before > 0 && s_run_left <= 0) {
        if (task->kind == TASK_GUIDED) {
            int done = s_run_task;
            stop_run_state();
            ui_task_finished(done);
        } else {
            power_wake();     /* time's up: show it, even if the screen went to sleep */
            haptic_play(HAPTIC_KNOCK);
        }
    }
}

static void start_run(int task)
{
    s_run_task = task;
    s_run_left = pet_task(s_pet, task)->seconds;
    s_run_last = lv_tick_get();
    s_run_timer = lv_timer_create(run_tick, RUN_TICK_MS, NULL);
    if (pet_task(s_pet, task)->kind == TASK_GUIDED) {
        haptic_play(HAPTIC_BRUSH);
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, s_brush);
        lv_anim_set_exec_cb(&a, brush_x);
        lv_anim_set_values(&a, BRUSH_X - 8, BRUSH_X + 8);
        lv_anim_set_duration(&a, 250);
        lv_anim_set_playback_duration(&a, 250);
        lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
        lv_anim_start(&a);
    }
    rebuild();
    update_ring();
}

static void on_held(void *user)
{
    int task = (int)(intptr_t)user;
    if (s_run_task >= 0 || ui_quiet() || pet_task(s_pet, task)->kind == TASK_PLAIN) {
        stop_run_state();
        ui_task_finished(task);
    } else {
        start_run(task);
    }
}

static void on_scroll_end(lv_event_t *e)
{
    (void)e;
    if (s_run_task >= 0 || lv_obj_is_scrolling(s_pages)) return;
    int last = (int)lv_obj_get_child_count(s_pages) - 1;
    int i = (lv_obj_get_scroll_y(s_pages) + SCREEN_H / 2) / SCREEN_H;
    if (i < 0) i = 0;
    if (i > last) i = last;
    if (i != s_page) {
        s_page = i;
        update_timeline(s_page, false);
        haptic_play(HAPTIC_TICK);
    }
}

static void add_page(int task, task_kind_t shown_kind)
{
    lv_obj_t *page = part_box(s_pages, 0, 0, SCREEN_W, SCREEN_H);
    part_bubble(page, pet_task(s_pet, task)->icon, pet_task(s_pet, task)->name, shown_kind, BUBBLE_TOP, BUBBLE_HT, on_held, (void *)(intptr_t)task);
}

static void rebuild(void)
{
    const pet_state_t *pet = s_pet;
    while (lv_obj_get_child_count(s_pages) > 1) lv_obj_delete(lv_obj_get_child(s_pages, -1));   /* keep Home */
    s_rem_count = pet_remaining(pet, s_rem);
    bool school = pet->mode == PET_MODE_SCHOOL;
    bool running = s_run_task >= 0;

    if (s_rem_count == 0) {
        lv_obj_t *page = part_box(s_pages, 0, 0, SCREEN_W, SCREEN_H);
        part_bubble(page, -1, "All done today!", TASK_PLAIN, BUBBLE_TOP, BUBBLE_HT, NULL, NULL);
    } else {
        for (int i = 0; i < s_rem_count; i++) {
            add_page(s_rem[i], school ? TASK_PLAIN : pet_task(s_pet, s_rem[i])->kind);
        }
    }
    int last = (int)lv_obj_get_child_count(s_pages) - 1;
    if (s_page > last) s_page = 0;
    lv_obj_set_scroll_dir(s_pages, running ? LV_DIR_NONE : LV_DIR_VER);   /* a running timer holds its page */
    lv_obj_update_layout(s_pages);
    lv_obj_scroll_to_y(s_pages, s_page * SCREEN_H, LV_ANIM_OFF);
    update_timeline(s_page, true);

    /* The things around Mochi */
    task_kind_t kind = running ? pet_task(s_pet, s_run_task)->kind : TASK_PLAIN;
    lv_obj_set_hidden(s_ring, !running);
    home_set_running(running, running && kind == TASK_TIMER);   /* yellow timers dim the sky */
    lv_obj_set_hidden(s_brush, !(running && kind == TASK_GUIDED));
    if (running) {
        lv_obj_set_style_arc_color(s_ring, kind == TASK_TIMER ? THEME_MOON_TEXT : THEME_PURPLE, LV_PART_INDICATOR);
    }
    ui_update_scene();
}

void log_build(lv_obj_t *tile)
{
    s_tile = tile;
    s_pages = lv_obj_create(tile);
    lv_obj_remove_style_all(s_pages);
    lv_obj_set_size(s_pages, SCREEN_W, SCREEN_H);
    lv_obj_set_flex_flow(s_pages, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scrollbar_mode(s_pages, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_scroll_snap_y(s_pages, LV_SCROLL_SNAP_START);
    lv_obj_add_flag(s_pages, LV_OBJ_FLAG_SCROLL_ONE);
    lv_obj_add_event_cb(s_pages, on_scroll_end, LV_EVENT_SCROLL_END, NULL);

    /* Page 0: Home. home_build() fills it. */
    s_home_page = part_box(s_pages, 0, 0, SCREEN_W, SCREEN_H);

    lv_obj_add_event_cb(s_pages, on_scroll, LV_EVENT_SCROLL, NULL);
    build_timeline(tile);

    s_brush = part_icon(ui_stage(), ICON_BRUSH, 4);   /* in front of Mochi */
    lv_obj_set_pos(s_brush, BRUSH_X, BRUSH_Y);
    lv_obj_set_hidden(s_brush, true);

    s_ring = lv_arc_create(tile);
    lv_obj_set_pos(s_ring, 6, SCREEN_H - RING_SIZE - 8);
    lv_obj_set_size(s_ring, RING_SIZE, RING_SIZE);
    lv_arc_set_rotation(s_ring, 270);
    lv_arc_set_bg_angles(s_ring, 0, 360);
    lv_arc_set_range(s_ring, 0, 1000);
    lv_obj_remove_style(s_ring, NULL, LV_PART_KNOB);
    lv_obj_set_clickable(s_ring, false);
    lv_obj_set_style_arc_width(s_ring, 7, LV_PART_MAIN);
    lv_obj_set_style_arc_width(s_ring, 7, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(s_ring, THEME_WHITE, LV_PART_MAIN);
    lv_obj_set_style_arc_opa(s_ring, LV_OPA_60, LV_PART_MAIN);
    lv_obj_set_style_bg_color(s_ring, THEME_RING_BG, 0);
    lv_obj_set_style_bg_opa(s_ring, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(s_ring, LV_RADIUS_CIRCLE, 0);
    s_ring_label = part_label(s_ring, &mico_16, THEME_MOON_TEXT, "");
    lv_obj_center(s_ring_label);
    lv_obj_set_hidden(s_ring, true);
}

void log_refresh(const pet_state_t *pet)
{
    bool school = pet->mode == PET_MODE_SCHOOL;
    s_pet = pet;
    bool new_list = pet->list_rev != s_list_rev;
    if (new_list) {
        if (s_run_task >= 0) stop_run_state();       /* the plan or the day changed under a timer */
        s_list_rev = pet->list_rev;
        fill_timeline();
        s_page = 0;
    }
    if (new_list || !s_built || memcmp(s_done_cache, pet->done, sizeof(s_done_cache)) || school != s_school_cache) {
        s_built = true;
        s_school_cache = school;
        if (memcmp(s_done_cache, pet->done, sizeof(s_done_cache))) s_page = 0;   /* back to Home; the next task is right below */
        memcpy(s_done_cache, pet->done, sizeof(s_done_cache));
        rebuild();
    }
}

bool log_running(void) { return s_run_task >= 0; }

bool log_running_timer(void) { return s_run_task >= 0 && pet_task(s_pet, s_run_task)->kind == TASK_TIMER; }

void log_stop_running(void)
{
    if (s_run_task < 0) return;
    stop_run_state();
    rebuild();
}

lv_obj_t *log_home_page(void) { return s_home_page; }

int log_page(void) { return s_page; }

void log_show_page(int page, bool animate)
{
    if (s_run_task >= 0) return;
    int last = (int)lv_obj_get_child_count(s_pages) - 1;
    if (page < 0 || page > last) return;
    s_page = page;
    lv_obj_scroll_to_y(s_pages, page * SCREEN_H, animate ? LV_ANIM_ON : LV_ANIM_OFF);
    update_timeline(page, false);
}

void log_show_task(int task)
{
    for (int i = 0; i < s_rem_count; i++) {
        if (s_rem[i] == task) { log_show_page(i + 1, false); return; }
    }
}

/* BOOT held on a task page: the same as holding its bubble. */
bool log_hold_current(void)
{
    if (s_page <= 0 || s_page > s_rem_count) return false;
    on_held((void *)(intptr_t)s_rem[s_page - 1]);
    return true;
}

int log_timeline_selected(void) { return s_tl_sel; }
int log_timeline_first(void) { return s_tl_first; }

/* BOOT pressed or let go on a task page: fill (or stop filling) that page's bubble. */
bool log_button_hold(bool down)
{
    if (!down) { part_bubble_button(NULL, false); return false; }
    if (s_page <= 0 || s_page > s_rem_count) return false;
    lv_obj_t *page = lv_obj_get_child(s_pages, s_page);
    return part_bubble_button(lv_obj_get_child(page, 0), true);
}
