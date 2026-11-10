/*
 * gear.h - what Mochi can wear. Each item is rectangles on Mochi's 32x32 grid,
 * so the item in the closet and the item on Mochi are the same art.
 * PLACEHOLDER art drawn by Claude - replace with your own.
 */
#ifndef GEAR_H
#define GEAR_H

#include "lvgl.h"
#include "pet/pet.h"

int gear_item_count(gear_cat_t cat);
const char *gear_item_name(gear_cat_t cat, int item);

/* True once the level unlocks it. New items simply appear in the closet. */
bool gear_item_unlocked(const pet_state_t *pet, gear_cat_t cat, int item);

/* The item cropped to its own size, at `scale` (3 for the closet, 4 for worn).
 * x, y (may be NULL) give where it sits on Mochi's 32x32 grid, already scaled. */
const lv_image_dsc_t *gear_image(gear_cat_t cat, int item, int scale, int32_t *x, int32_t *y);

#endif /* GEAR_H */
