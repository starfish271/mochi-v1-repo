/*
 * mochi.h - one on-screen Mochi: sprite, worn items, and an optional book.
 * Home, Log and Mochi share one, on the stage in ui.c. The full-screen moments
 * have their own.
 */
#ifndef MOCHI_H
#define MOCHI_H

#include "lvgl.h"
#include "sprites.h"

#define MOCHI_SIZE 128
#define MOCHI_X    ((SCREEN_W - MOCHI_SIZE) / 2)
#define MOCHI_Y    (SCREEN_H - MOCHI_SIZE - 4)    /* feet on the grass */
#define MOCHI_JUMP_MS 800

typedef struct mochi_view mochi_view_t;

mochi_view_t *mochi_create(lv_obj_t *parent);
lv_obj_t *mochi_obj(mochi_view_t *m);                /* e.g. to move or make it tappable */
void mochi_set_pose(mochi_view_t *m, mochi_pose_t pose);
void mochi_set_wear(mochi_view_t *m, const pet_state_t *pet);
void mochi_set_book(mochi_view_t *m, bool reading);  /* holds a book, eyes down */
void mochi_set_dim(mochi_view_t *m, bool dim);       /* for the dark school screen */

/* Jump once (the celebration), then hold `then`. */
void mochi_jump_once(mochi_view_t *m, mochi_pose_t then);

#endif /* MOCHI_H */
