/*
 * theme.h - colors and shared sizes in one place. Edit a value, rebuild,
 * and the whole UI follows.
 */
#ifndef THEME_H
#define THEME_H

#include "lvgl.h"

#define SCREEN_W            280
#define SCREEN_H            240

/* Home's status bar across the top: time, date, battery */
#define STATUS_H            30
#define BIG_TIME_Y          40      /* the big time: Home with no message, the watch, school */

/* The task timeline down the right side of Home, at the bottom */
#define TIMELINE_SLOT       40      /* each icon's box */
#define TIMELINE_GAP        6
#define TIMELINE_SLOTS      3       /* icons shown at once */
#define TIMELINE_SPACE      (TIMELINE_SLOT + 2 * TIMELINE_GAP)   /* width kept clear for it */
#define TIMELINE_TOP        (SCREEN_H - TIMELINE_GAP - (TIMELINE_SLOTS * (TIMELINE_SLOT + TIMELINE_GAP) - TIMELINE_GAP))

#define THEME_INK           lv_color_hex(0x04193F)   /* Mochi's outline: text and borders */
#define THEME_WHITE         lv_color_hex(0xFFFFFF)
#define THEME_GLASS_OPA     LV_OPA_80

/* Log bubbles */
#define THEME_BUBBLE_PLAIN  lv_color_hex(0xFFFFFF)
#define THEME_BUBBLE_TIMER  lv_color_hex(0xFFE27A)
#define THEME_BUBBLE_GUIDED lv_color_hex(0xB98CFF)
#define THEME_HOLD_FILL     lv_color_hex(0x2FA866)

#define THEME_GREEN         lv_color_hex(0x2FA866)
#define THEME_NO            lv_color_hex(0xE5566D)   /* red: the "no" button */
#define THEME_DONE          lv_color_hex(0xBDEBD0)
#define THEME_PINK          lv_color_hex(0xF489F6)
#define THEME_PURPLE        lv_color_hex(0x780BF7)
#define THEME_NOTICE        lv_color_hex(0xFFF3B8)
#define THEME_MOON_TEXT     lv_color_hex(0xFDF7D8)
#define THEME_CLOCK         lv_color_hex(0xAFC0DE)
#define THEME_RING_BG       lv_color_hex(0x101A44)

LV_FONT_DECLARE(mico_16);
LV_FONT_DECLARE(mico_20);
LV_FONT_DECLARE(mico_40);    /* digits and colon only */

#endif /* THEME_H */
