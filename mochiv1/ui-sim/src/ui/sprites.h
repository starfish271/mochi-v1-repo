#ifndef SPRITES_H
#define SPRITES_H

#include "lvgl.h"
#include "pet/pet.h"

/* Mochi: 32x32 source art, shown at 4x = 128x128. */
typedef enum { POSE_IDLE, POSE_HAPPY, POSE_SLEEP, POSE_SLEEPY, POSE_JUMP, POSE_COUNT } mochi_pose_t;
int sprite_mochi_frame_count(mochi_pose_t pose);
const lv_image_dsc_t *sprite_mochi(mochi_pose_t pose, int frame);

typedef enum { BG_DAY, BG_DUSK, BG_NIGHT } sprite_bg_t;
const lv_image_dsc_t *sprite_background(sprite_bg_t bg);   /* 280x240 */

/* Pixel icons. The first values match pet_icon_t, so a task's icon works directly.
 * PLACEHOLDER art drawn by Claude - replace with your own. */
typedef enum {
    ICON_STAR = PET_ICON_COUNT, ICON_PLUS, ICON_HEART, ICON_CHECK, ICON_MAIL, ICON_ALERT, ICON_RIGHT,
    ICON_NONE, ICON_SPARK, ICON_BRUSH, ICON_TAIL_PLAIN, ICON_TAIL_TIMER, ICON_TAIL_GUIDED,
    ICON_BATTERY_LOW, ICON_DOWN, ICON_HOME, ICON_PERCENT, ICON_COUNT
} ui_icon_t;
#define ICON_MAX_SCALE 4
const lv_image_dsc_t *sprite_icon(int icon, int scale);   /* scale 1..ICON_MAX_SCALE */

#endif /* SPRITES_H */
