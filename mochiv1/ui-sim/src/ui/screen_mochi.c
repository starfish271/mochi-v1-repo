/*
 * screen_mochi.c - name and level on top, Mochi in the middle, hat / scarf /
 * glasses on the left, and a scrolling list of that type's items on the right.
 * New items appear here by themselves as they unlock.
 */
#include "screens.h"
#include "parts.h"
#include "theme.h"
#include "sprites.h"
#include "gear.h"
#include "haptics.h"
#include "ui.h"

#define TOP_Y     38
#define TILE      62
#define TILE_GAP  4
#define SIDE      6

static level_bar_t s_level;
static lv_obj_t *s_cat[GEAR_CAT_COUNT], *s_items;
static gear_cat_t s_cur_cat = GEAR_HAT;
static int s_last_level = -1, s_last_wear[GEAR_CAT_COUNT];
static pet_state_t *s_pet;

static void rebuild_items(void);

static void on_cat(lv_event_t *e)
{
    gear_cat_t c = (gear_cat_t)(intptr_t)lv_event_get_user_data(e);
    if (c == s_cur_cat) return;
    s_cur_cat = c;
    for (int i = 0; i < GEAR_CAT_COUNT; i++) {
        lv_obj_set_style_bg_color(s_cat[i], i == (int)c ? THEME_NOTICE : THEME_WHITE, 0);
        lv_obj_set_style_border_width(s_cat[i], i == (int)c ? 3 : 2, 0);
    }
    lv_obj_scroll_to_y(s_items, 0, LV_ANIM_OFF);
    rebuild_items();
}

static void on_item(lv_event_t *e)
{
    int item = (int)(intptr_t)lv_event_get_user_data(e);
    pet_set_wear(s_pet, s_cur_cat, item);
    haptic_play(HAPTIC_PURR);
    ui_refresh();
}

static lv_obj_t *add_tile(lv_obj_t *parent, bool selected, lv_event_cb_t cb, intptr_t user)
{
    lv_obj_t *b = lv_button_create(parent);
    lv_obj_remove_style_all(b);
    part_panel_style(b, selected ? THEME_DONE : THEME_WHITE, LV_OPA_90, 12, selected ? 3 : 2);
    lv_obj_set_size(b, TILE, TILE);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, (void *)user);
    return b;
}

static void rebuild_items(void)
{
    int worn = s_pet->wear[s_cur_cat];
    int32_t keep = lv_obj_get_scroll_y(s_items);
    lv_obj_clean(s_items);
    lv_obj_t *none = add_tile(s_items, worn < 0, on_item, -1);
    lv_obj_center(part_icon(none, ICON_NONE, 2));
    for (int i = 0; i < gear_item_count(s_cur_cat); i++) {
        if (!gear_item_unlocked(s_pet, s_cur_cat, i)) continue;
        lv_obj_t *b = add_tile(s_items, worn == i, on_item, i);
        lv_obj_t *img = lv_image_create(b);
        lv_image_set_src(img, gear_image(s_cur_cat, i, 3, NULL, NULL));
        lv_obj_center(img);
    }
    lv_obj_update_layout(s_items);
    lv_obj_scroll_to_y(s_items, keep, LV_ANIM_OFF);
}

void closet_build(lv_obj_t *tile)
{
    s_pet = ui_pet();
    part_level_bar(&s_level, tile, "Mochi");

    for (int c = 0; c < GEAR_CAT_COUNT; c++) {
        s_cat[c] = lv_button_create(tile);
        lv_obj_remove_style_all(s_cat[c]);
        part_panel_style(s_cat[c], c == GEAR_HAT ? THEME_NOTICE : THEME_WHITE, LV_OPA_90, 12, c == GEAR_HAT ? 3 : 2);
        lv_obj_set_pos(s_cat[c], SIDE, TOP_Y + c * (TILE + TILE_GAP));
        lv_obj_set_size(s_cat[c], TILE, TILE);
        lv_obj_t *img = lv_image_create(s_cat[c]);
        lv_image_set_src(img, gear_image(c, 0, 3, NULL, NULL));
        lv_obj_center(img);
        lv_obj_add_event_cb(s_cat[c], on_cat, LV_EVENT_CLICKED, (void *)(intptr_t)c);
    }

    s_items = lv_obj_create(tile);
    lv_obj_remove_style_all(s_items);
    lv_obj_set_pos(s_items, SCREEN_W - SIDE - TILE, TOP_Y);
    lv_obj_set_size(s_items, TILE, SCREEN_H - TOP_Y);
    lv_obj_set_style_pad_bottom(s_items, 8, 0);
    lv_obj_set_style_pad_row(s_items, TILE_GAP, 0);
    lv_obj_set_flex_flow(s_items, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(s_items, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(s_items, LV_SCROLLBAR_MODE_OFF);
    for (int c = 0; c < GEAR_CAT_COUNT; c++) s_last_wear[c] = -2;
}

void closet_refresh(const pet_state_t *pet)
{
    part_level_bar_update(&s_level, pet);
    bool changed = pet->level != s_last_level;
    for (int c = 0; c < GEAR_CAT_COUNT; c++) {
        if (pet->wear[c] != s_last_wear[c]) { changed = true; s_last_wear[c] = pet->wear[c]; }
    }
    s_last_level = pet->level;
    if (changed) rebuild_items();
}
