#include "parts.h"
#include "theme.h"
#include "sprites.h"
#include "haptics.h"
#include "pet/pet_config.h"
#include <stdlib.h>

#define BUBBLE_X    10
#define BUBBLE_Y    8
#define BUBBLE_H    88
#define TAIL_SCALE  2
#define HOLD_TICK_MS 30

lv_obj_t *part_box(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_clickable(o, false);
    lv_obj_set_scrollable(o, false);
    return o;
}

void part_panel_style(lv_obj_t *o, lv_color_t fill, lv_opa_t opa, int32_t radius, int32_t border)
{
    lv_obj_set_style_bg_color(o, fill, 0);
    lv_obj_set_style_bg_opa(o, opa, 0);
    lv_obj_set_style_radius(o, radius, 0);
    lv_obj_set_style_border_color(o, THEME_INK, 0);
    lv_obj_set_style_border_width(o, border, 0);
    lv_obj_set_style_border_opa(o, LV_OPA_COVER, 0);
}

lv_obj_t *part_label(lv_obj_t *parent, const lv_font_t *font, lv_color_t color, const char *text)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_label_set_text(l, text);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, color, 0);
    return l;
}

lv_obj_t *part_words(lv_obj_t *parent, const lv_font_t *font, lv_color_t color, const char *text)
{
    lv_obj_t *l = part_label(parent, font, color, text);
    if (PET_PICTURES_ONLY) lv_obj_set_hidden(l, true);
    return l;
}

lv_obj_t *part_icon(lv_obj_t *parent, int icon, int scale)
{
    lv_obj_t *i = lv_image_create(parent);
    lv_image_set_src(i, sprite_icon(icon, scale));
    return i;
}

/* ---------- level bar ---------- */

static lv_obj_t *small_tag(lv_obj_t *parent)
{
    lv_obj_t *t = lv_obj_create(parent);
    lv_obj_remove_style_all(t);
    part_panel_style(t, THEME_WHITE, THEME_GLASS_OPA, 7, 2);
    lv_obj_set_size(t, LV_SIZE_CONTENT, 24);
    lv_obj_set_style_pad_hor(t, 5, 0);
    lv_obj_set_flex_flow(t, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(t, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(t, 3, 0);
    lv_obj_set_clickable(t, false);
    lv_obj_set_scrollable(t, false);
    return t;
}

void part_level_bar(level_bar_t *lb, lv_obj_t *parent, const char *name)
{
    lv_obj_t *row = part_box(parent, 8, 8, SCREEN_W - 16, 24);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, 5, 0);

    if (name && !PET_PICTURES_ONLY) {
        lv_obj_t *n = small_tag(row);
        part_label(n, &mico_16, THEME_INK, name);
    }
    lv_obj_t *num = small_tag(row);
    part_icon(num, ICON_STAR, 1);
    lb->num = part_label(num, &mico_16, THEME_INK, "");

    lb->bar = lv_bar_create(row);
    lv_obj_set_height(lb->bar, 14);
    lv_obj_set_flex_grow(lb->bar, 1);
    lv_bar_set_range(lb->bar, 0, PET_XP_PER_LEVEL);
    lv_obj_set_style_bg_color(lb->bar, THEME_WHITE, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(lb->bar, LV_OPA_80, LV_PART_MAIN);
    lv_obj_set_style_border_color(lb->bar, THEME_INK, LV_PART_MAIN);
    lv_obj_set_style_border_width(lb->bar, 2, LV_PART_MAIN);
    lv_obj_set_style_radius(lb->bar, 5, LV_PART_MAIN);
    lv_obj_set_style_radius(lb->bar, 3, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(lb->bar, THEME_PINK, LV_PART_INDICATOR);
    lv_obj_set_clickable(lb->bar, false);
}

void part_level_bar_update(level_bar_t *lb, const pet_state_t *pet)
{
    lv_label_set_text_fmt(lb->num, "%d", pet->level);
    lv_bar_set_value(lb->bar, pet->xp, LV_ANIM_OFF);
}

/* ---------- holding a bubble ---------- */

typedef struct {
    lv_obj_t *btn, *fill;
    part_held_cb_t held;
    void *user;
} hold_cfg_t;

static hold_cfg_t *s_active;
static bool s_by_button, s_button_down;   /* the hold comes from BOOT, not a finger */
static lv_timer_t *s_timer;
static uint32_t s_started;

static void hold_stop(void)
{
    if (s_timer) { lv_timer_delete(s_timer); s_timer = NULL; }
    if (s_active) lv_obj_set_width(s_active->fill, 0);
    s_active = NULL;
}

static bool someone_scrolling(void)
{
    for (lv_indev_t *i = lv_indev_get_next(NULL); i; i = lv_indev_get_next(i)) {
        if (lv_indev_get_scroll_obj(i)) return true;
    }
    return false;
}

static void hold_tick(lv_timer_t *t)
{
    (void)t;
    hold_cfg_t *h = s_active;
    if (!h) return;
    bool still = s_by_button ? s_button_down : lv_obj_has_state(h->btn, LV_STATE_PRESSED);
    if (!still || someone_scrolling()) {
        hold_stop();
        return;
    }
    uint32_t ms = lv_tick_elaps(s_started);
    if (ms < HOLD_MS) {
        lv_obj_set_width(h->fill, lv_obj_get_width(h->btn) * (int32_t)ms / HOLD_MS);
        return;
    }
    part_held_cb_t held = h->held;
    void *user = h->user;
    hold_stop();
    held(user);
}

static void on_bubble_event(lv_event_t *e)
{
    hold_cfg_t *h = lv_event_get_user_data(e);
    switch (lv_event_get_code(e)) {
    case LV_EVENT_PRESSED:
        hold_stop();
        s_by_button = false;
        s_active = h;
        s_started = lv_tick_get();
        s_timer = lv_timer_create(hold_tick, HOLD_TICK_MS, NULL);
        haptic_play(HAPTIC_HOLD);
        break;
    case LV_EVENT_RELEASED:
    case LV_EVENT_PRESS_LOST:
        if (s_active == h) hold_stop();
        break;
    case LV_EVENT_DELETE:
        if (s_active == h) { s_active = NULL; if (s_timer) { lv_timer_delete(s_timer); s_timer = NULL; } }
        free(h);
        break;
    default:
        break;
    }
}

lv_obj_t *part_bubble(lv_obj_t *parent, int icon, const char *text, task_kind_t kind, int32_t top, int32_t height,
                      part_held_cb_t held, void *user)
{
    static const int TAILS[] = { [TASK_PLAIN] = ICON_TAIL_PLAIN, [TASK_TIMER] = ICON_TAIL_TIMER, [TASK_GUIDED] = ICON_TAIL_GUIDED };
    lv_color_t fill = kind == TASK_TIMER ? THEME_BUBBLE_TIMER
                    : kind == TASK_GUIDED ? THEME_BUBBLE_GUIDED : THEME_BUBBLE_PLAIN;
    const int w = SCREEN_W - 2 * BUBBLE_X;
    const int32_t y = top > 0 ? top : BUBBLE_Y, h = height > 0 ? height : BUBBLE_H;

    lv_obj_t *b = lv_button_create(parent);
    lv_obj_remove_style_all(b);
    lv_obj_set_pos(b, BUBBLE_X, y);
    lv_obj_set_size(b, w, h);
    part_panel_style(b, fill, LV_OPA_COVER, 16, 2);
    lv_obj_set_style_pad_hor(b, 12, 0);
    lv_obj_set_flex_flow(b, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(b, PET_PICTURES_ONLY || icon < 0 ? LV_FLEX_ALIGN_CENTER : LV_FLEX_ALIGN_START,
                          LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(b, 12, 0);

    /* The hold fill sits behind the icon and words, ignoring the flex layout. */
    lv_obj_t *f = lv_obj_create(b);
    lv_obj_remove_style_all(f);
    lv_obj_add_flag(f, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_style_bg_color(f, THEME_HOLD_FILL, 0);
    lv_obj_set_style_bg_opa(f, LV_OPA_60, 0);
    lv_obj_set_style_radius(f, 14, 0);
    lv_obj_set_pos(f, -12, 0);
    lv_obj_set_size(f, 0, h - 4);
    lv_obj_set_clickable(f, false);

    if (icon >= 0) part_icon(b, icon, 4);
    lv_obj_t *l = part_words(b, &mico_20, THEME_INK, text);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_flex_grow(l, icon >= 0 ? 1 : 0);

    /* Tail, drawn over the bubble's bottom border so the two read as one shape. */
    lv_obj_t *tail = part_icon(parent, TAILS[kind], TAIL_SCALE);
    lv_obj_set_pos(tail, (SCREEN_W - 22) / 2, y + h - 2);

    if (held) {
        hold_cfg_t *h = malloc(sizeof(*h));
        LV_ASSERT_MALLOC(h);
        *h = (hold_cfg_t){ b, f, held, user };
        lv_obj_add_event_cb(b, on_bubble_event, LV_EVENT_ALL, h);
        lv_obj_set_user_data(b, h);      /* so part_bubble_button() can find it */
    } else {
        lv_obj_set_clickable(b, false);
    }
    return b;
}

bool part_bubble_button(lv_obj_t *bubble, bool down)
{
    if (!down) { s_button_down = false; return false; }     /* the hold timer sees it and stops */
    hold_cfg_t *h = bubble ? lv_obj_get_user_data(bubble) : NULL;
    if (!h) return false;
    hold_stop();
    s_by_button = true;
    s_button_down = true;
    s_active = h;
    s_started = lv_tick_get();
    s_timer = lv_timer_create(hold_tick, HOLD_TICK_MS, NULL);
    haptic_play(HAPTIC_HOLD);
    return true;
}
