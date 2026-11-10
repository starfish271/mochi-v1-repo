/*
 * screen_agenda.c - Today and Week lists. Read only: rows aren't buttons, so
 * nothing can be checked off here. Week shows the parent's plan for the days
 * around today. Other days have no check marks yet (there's no history), and
 * missed tasks never get red marks.
 */
#include "screens.h"
#include "parts.h"
#include "theme.h"
#include "pet/pet_config.h"
#include "sprites.h"
#include <string.h>

#define TOGGLE_H  50
#define LIST_Y    64
#define ROW_H     44
#define WEEK_ROW_H 38

static lv_obj_t *s_btn[2], *s_list;
static bool s_week;
static lv_obj_t *s_today_header;
static bool s_done_cache[PET_MAX_TASKS];
static uint32_t s_list_rev;
static const pet_state_t *s_pet;

static const char *const DAY_NAMES[7] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };

static void add_row(int icon, const char *name, bool done, int h)
{
    lv_obj_t *r = part_box(s_list, 0, 0, lv_pct(100), h);
    lv_obj_set_style_bg_color(r, done ? THEME_DONE : THEME_WHITE, 0);
    lv_obj_set_style_bg_opa(r, LV_OPA_80, 0);
    lv_obj_set_style_radius(r, 8, 0);
    lv_obj_set_style_pad_hor(r, 8, 0);
    lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(r, 8, 0);

    part_icon(r, icon, 2);
    lv_obj_t *l = part_words(r, &mico_20, THEME_INK, name);
    lv_obj_set_flex_grow(l, 1);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);

    lv_obj_t *box = part_box(r, 0, 0, 26, 26);
    part_panel_style(box, THEME_WHITE, LV_OPA_60, 6, 2);
    if (done) { lv_obj_t *c = part_icon(box, ICON_CHECK, 1); lv_obj_center(c); }
    if (PET_PICTURES_ONLY) { lv_obj_set_flex_align(r, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER); }
}

static lv_obj_t *add_day(const char *text)
{
    return part_label(s_list, &mico_16, THEME_INK, text);
}

/* The plan's tasks for another day of the week, in time order. There's no
 * history yet, so other days show no check marks. */
static void add_plan_day(int wday, int row_h)
{
    const pet_plan_t *plan = &s_pet->plan;
    int order[PET_MAX_TASKS], n = 0;
    for (int i = 0; i < plan->task_count; i++) {
        if (!(plan->tasks[i].days & PET_DAY(wday))) continue;
        int k = n++;
        while (k > 0 && plan->tasks[order[k - 1]].time_min > plan->tasks[i].time_min) { order[k] = order[k - 1]; k--; }
        order[k] = i;
    }
    for (int k = 0; k < n; k++) add_row(plan->tasks[order[k]].icon, plan->tasks[order[k]].name, false, row_h);
}

static void rebuild(void)
{
    int32_t keep = lv_obj_get_scroll_y(s_list);
    lv_obj_clean(s_list);
    s_today_header = NULL;
    int count = pet_task_count(s_pet);
    if (!s_week) {
        for (int i = 0; i < count; i++) add_row(pet_task(s_pet, i)->icon, pet_task(s_pet, i)->name, s_pet->done[i], ROW_H);
    } else {
        /* Two days back, today, and four days ahead */
        int today = pet_date(s_pet->now).wday;
        for (int d = -2; d <= 4; d++) {
            int wday = (today + d + 7) % 7;
            if (d == 0) {
                char head[16];
                lv_snprintf(head, sizeof(head), "%s: today", DAY_NAMES[wday]);
                s_today_header = add_day(head);
                for (int i = 0; i < count; i++) add_row(pet_task(s_pet, i)->icon, pet_task(s_pet, i)->name, s_pet->done[i], WEEK_ROW_H);
            } else {
                add_day(DAY_NAMES[wday]);
                add_plan_day(wday, WEEK_ROW_H);
            }
        }
    }
    lv_obj_update_layout(s_list);
    lv_obj_scroll_to_y(s_list, keep, LV_ANIM_OFF);
}

static void style_toggle(void)
{
    for (int i = 0; i < 2; i++) {
        bool on = (i == 1) == s_week;
        lv_obj_set_style_bg_color(s_btn[i], on ? THEME_INK : THEME_WHITE, 0);
        lv_obj_set_style_bg_opa(s_btn[i], on ? LV_OPA_COVER : THEME_GLASS_OPA, 0);
        lv_obj_set_style_text_color(lv_obj_get_child(s_btn[i], 0), on ? THEME_WHITE : THEME_INK, 0);
    }
}

static void on_toggle(lv_event_t *e)
{
    bool week = (intptr_t)lv_event_get_user_data(e) != 0;
    if (week == s_week) return;
    s_week = week;
    style_toggle();
    lv_obj_scroll_to_y(s_list, 0, LV_ANIM_OFF);
    rebuild();
    if (s_week && s_today_header) {
        /* Start at today; earlier days are a drag away. */
        lv_obj_scroll_to_y(s_list, lv_obj_get_y(s_today_header), LV_ANIM_OFF);
    }
}

void agenda_build(lv_obj_t *tile)
{
    static const char *const NAMES[2] = { "Today", "Week" };
    const int w = (SCREEN_W - 26) / 2;
    for (int i = 0; i < 2; i++) {
        s_btn[i] = lv_button_create(tile);
        lv_obj_remove_style_all(s_btn[i]);
        part_panel_style(s_btn[i], THEME_WHITE, THEME_GLASS_OPA, 12, 2);
        lv_obj_set_pos(s_btn[i], 10 + i * (w + 6), 8);
        lv_obj_set_size(s_btn[i], w, TOGGLE_H);
        lv_obj_t *l = part_label(s_btn[i], &mico_20, THEME_INK, NAMES[i]);
        lv_obj_center(l);
        lv_obj_add_event_cb(s_btn[i], on_toggle, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    }

    s_list = lv_obj_create(tile);
    lv_obj_remove_style_all(s_list);
    lv_obj_set_pos(s_list, 10, LIST_Y);
    lv_obj_set_size(s_list, SCREEN_W - 20, SCREEN_H - LIST_Y);
    lv_obj_set_style_pad_bottom(s_list, 8, 0);
    lv_obj_set_style_pad_row(s_list, 4, 0);
    lv_obj_set_flex_flow(s_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(s_list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(s_list, LV_SCROLLBAR_MODE_OFF);
    style_toggle();
}

void agenda_refresh(const pet_state_t *pet)
{
    bool first = s_pet == NULL;
    s_pet = pet;
    if (first || pet->list_rev != s_list_rev || memcmp(s_done_cache, pet->done, sizeof(s_done_cache))) {
        s_list_rev = pet->list_rev;
        memcpy(s_done_cache, pet->done, sizeof(s_done_cache));
        rebuild();
    }
}
