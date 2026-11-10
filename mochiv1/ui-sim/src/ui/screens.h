/*
 * screens.h - the four screens. Each builds itself into a tile and redraws
 * from the pet state when asked.
 */
#ifndef SCREENS_H
#define SCREENS_H

#include "lvgl.h"
#include "pet/pet.h"

void agenda_build(lv_obj_t *tile);
void agenda_refresh(const pet_state_t *pet);

void home_build(lv_obj_t *tile, lv_obj_t *page);   /* fixed parts on the tile; page 0 of the task scroller */
void home_refresh(const pet_state_t *pet);
void home_update_clock(const pet_state_t *pet);
void home_set_battery(int percent);    /* -1: no battery */
bool home_battery_shown(void);
bool home_battery_low(void);
bool home_big_time_shown(void);
bool home_status_shown(void);
void home_heart(void);
void home_set_running(bool running, bool dark);
void home_set_page(int page);           /* which page is showing: Home's big time vs the status bar */   /* a timer is up: hide the level bar; light status text */                  /* a heart floats up from Mochi */

/* The task pages, under Home in one vertical scroller (screen_log.c). */
void log_build(lv_obj_t *tile);
lv_obj_t *log_home_page(void);
int log_page(void);                     /* 0 is Home, 1 the next task, and so on */
void log_show_page(int page, bool animate);
void log_show_task(int task);
bool log_hold_current(void);
bool log_button_hold(bool down);       /* BOOT down/up on a task page: fills its bubble */            /* BOOT held: acts on the task on screen; false if none */
int log_timeline_selected(void);        /* timeline entry outlined: 0 Home, task + 1, -1 none */
int log_timeline_first(void);           /* first entry in view */
void log_refresh(const pet_state_t *pet);
bool log_running(void);
bool log_running_timer(void);    /* a yellow timer task, so the screen dims */
void log_stop_running(void);      /* an arrow: leave a timer or experience without finishing */

void closet_build(lv_obj_t *tile);
void closet_refresh(const pet_state_t *pet);

#endif /* SCREENS_H */
