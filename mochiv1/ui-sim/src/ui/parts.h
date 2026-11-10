/*
 * parts.h - pieces shared by the screens: plain boxes, labels, the level bar,
 * and the message bubble you press and hold.
 */
#ifndef PARTS_H
#define PARTS_H

#include "lvgl.h"
#include "pet/pet.h"

#define HOLD_MS 900

/* An invisible, non-scrolling container. */
lv_obj_t *part_box(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h);

/* A bordered tag or tile: `fill` at `opa`, ink border, rounded. */
void part_panel_style(lv_obj_t *obj, lv_color_t fill, lv_opa_t opa, int32_t radius, int32_t border);

lv_obj_t *part_label(lv_obj_t *parent, const lv_font_t *font, lv_color_t color, const char *text);

/* Words a child who can't read won't see (PET_PICTURES_ONLY hides them). */
lv_obj_t *part_words(lv_obj_t *parent, const lv_font_t *font, lv_color_t color, const char *text);

lv_obj_t *part_icon(lv_obj_t *parent, int icon, int scale);

/* The star-and-number box plus the bar, across the top. `name` may be NULL. */
typedef struct { lv_obj_t *num, *bar; } level_bar_t;
void part_level_bar(level_bar_t *lb, lv_obj_t *parent, const char *name);
void part_level_bar_update(level_bar_t *lb, const pet_state_t *pet);

/* A speech bubble near the top of `parent`, full width, with a tail toward Mochi.
 * `top` and `height` 0 use the defaults; Home's task pages start it below the status bar.
 * `held` runs (from a timer, so it may rebuild the screen) after a full hold.
 * Dragging away cancels the hold, so a bubble can also be swiped or scrolled.
 * Pass held = NULL for a bubble that only talks. */
typedef void (*part_held_cb_t)(void *user);
lv_obj_t *part_bubble(lv_obj_t *parent, int icon, const char *text, task_kind_t kind, int32_t top, int32_t height,
                      part_held_cb_t held, void *user);

/* Holding the BOOT button on a bubble: fills it exactly as a finger hold would.
 * down = true starts (returns false if the bubble can't be held); false lets go. */
bool part_bubble_button(lv_obj_t *bubble, bool down);

#endif /* PARTS_H */
