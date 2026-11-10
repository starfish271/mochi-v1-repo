/*
 * assets.h - images converted from PNG by tools/make_assets.py (see assets.c).
 *
 * Monster frames are 32x32 ARGB8888 (B,G,R,A bytes); sprites.c scales them up.
 * Backgrounds are 280x240 RGB565, drawn as-is.
 */
#ifndef ASSETS_H
#define ASSETS_H

#include <stdint.h>

#define ASSET_MONSTER_W           32
#define ASSET_MONSTER_H           32
#define ASSET_MONSTER_IDLE_FRAMES 4
#define ASSET_MONSTER_JUMP_FRAMES 8

extern const uint8_t *const asset_monster_idle_f[ASSET_MONSTER_IDLE_FRAMES];
extern const uint8_t *const asset_monster_jump_r[ASSET_MONSTER_JUMP_FRAMES];
extern const uint8_t *const asset_monster_happy[1];
extern const uint8_t *const asset_monster_sleep[1];
extern const uint8_t *const asset_monster_sleepy[1];

#define ASSET_BG_W 280
#define ASSET_BG_H 240
extern const uint8_t asset_bg_day[];
extern const uint8_t asset_bg_dusk[];
extern const uint8_t asset_bg_night[];

#endif /* ASSETS_H */
