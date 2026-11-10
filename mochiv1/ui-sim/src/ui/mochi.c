/*
 * mochi.c - see mochi.h.
 *
 * The front idle breathes: frames 2 and 3 lift his upper body one art pixel.
 * Worn items lift with him, so a hat stays on his head.
 */
#include "theme.h"
#include "mochi.h"
#include "gear.h"
#include <stdlib.h>

#define IDLE_FRAME_MS 150
#define JUMP_FRAME_MS (MOCHI_JUMP_MS / 8)
#define BREATH_PX     4
#define BOOK_X        40
#define BOOK_Y        72

struct mochi_view {
    lv_obj_t *root, *img, *gear[GEAR_CAT_COUNT], *book;
    int32_t gear_y[GEAR_CAT_COUNT];
    lv_timer_t *timer;
    mochi_pose_t pose, after_jump;
    bool once;
    int frame;
    const pet_state_t *pet;
};

static void show_frame(mochi_view_t *m)
{
    lv_image_set_src(m->img, sprite_mochi(m->pose, m->frame));
    int32_t lift = (m->pose == POSE_IDLE && m->frame >= 2) ? -BREATH_PX : 0;
    bool side_view = m->pose == POSE_JUMP;
    for (int c = 0; c < GEAR_CAT_COUNT; c++) {
        lv_obj_set_y(m->gear[c], m->gear_y[c] + lift);
        /* The jump art faces sideways, so front-facing clothes don't fit it. */
        bool worn = m->pet && m->pet->wear[c] >= 0;
        lv_obj_set_hidden(m->gear[c], !worn || side_view);
    }
}

static void tick(lv_timer_t *t)
{
    mochi_view_t *m = lv_timer_get_user_data(t);
    int n = sprite_mochi_frame_count(m->pose);
    if (n <= 1) return;
    if (m->once && m->frame == n - 1) {
        m->once = false;
        mochi_set_pose(m, m->after_jump);
        return;
    }
    m->frame = (m->frame + 1) % n;
    show_frame(m);
}

static void on_delete(lv_event_t *e)
{
    mochi_view_t *m = lv_event_get_user_data(e);
    lv_timer_delete(m->timer);
    free(m);
}

mochi_view_t *mochi_create(lv_obj_t *parent)
{
    mochi_view_t *m = calloc(1, sizeof(*m));
    LV_ASSERT_MALLOC(m);
    m->root = lv_obj_create(parent);
    lv_obj_remove_style_all(m->root);
    lv_obj_set_size(m->root, MOCHI_SIZE, MOCHI_SIZE);
    lv_obj_set_pos(m->root, MOCHI_X, MOCHI_Y);
    lv_obj_set_clickable(m->root, false);
    lv_obj_set_scrollable(m->root, false);
    lv_obj_add_event_cb(m->root, on_delete, LV_EVENT_DELETE, m);

    m->img = lv_image_create(m->root);
    for (int c = 0; c < GEAR_CAT_COUNT; c++) {
        m->gear[c] = lv_image_create(m->root);
        lv_obj_set_hidden(m->gear[c], true);
    }
    m->book = lv_image_create(m->root);
    lv_image_set_src(m->book, sprite_icon(PET_ICON_BOOK, 4));
    lv_obj_set_pos(m->book, BOOK_X, BOOK_Y);
    lv_obj_set_hidden(m->book, true);

    m->timer = lv_timer_create(tick, IDLE_FRAME_MS, m);
    mochi_set_pose(m, POSE_IDLE);
    return m;
}

lv_obj_t *mochi_obj(mochi_view_t *m) { return m->root; }

void mochi_set_pose(mochi_view_t *m, mochi_pose_t pose)
{
    m->pose = pose;
    m->frame = 0;
    lv_timer_set_period(m->timer, pose == POSE_JUMP ? JUMP_FRAME_MS : IDLE_FRAME_MS);
    show_frame(m);
}

void mochi_set_wear(mochi_view_t *m, const pet_state_t *pet)
{
    m->pet = pet;
    for (int c = 0; c < GEAR_CAT_COUNT; c++) {
        if (pet->wear[c] < 0) continue;
        int32_t x, y;
        lv_image_set_src(m->gear[c], gear_image(c, pet->wear[c], 4, &x, &y));
        lv_obj_set_x(m->gear[c], x);
        m->gear_y[c] = y;
    }
    show_frame(m);
}

void mochi_set_book(mochi_view_t *m, bool reading)
{
    lv_obj_set_hidden(m->book, !reading);
}

void mochi_set_dim(mochi_view_t *m, bool dim)
{
    lv_opa_t opa = dim ? LV_OPA_80 : LV_OPA_COVER;
    lv_obj_set_style_image_opa(m->img, opa, 0);
    lv_obj_set_style_image_opa(m->book, opa, 0);
    for (int c = 0; c < GEAR_CAT_COUNT; c++) lv_obj_set_style_image_opa(m->gear[c], opa, 0);
}

void mochi_jump_once(mochi_view_t *m, mochi_pose_t then)
{
    m->after_jump = then;
    mochi_set_pose(m, POSE_JUMP);
    m->once = true;
}
