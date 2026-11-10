#ifndef UI_H
#define UI_H

#include "pet/pet.h"
#include "lvgl.h"
#include <stdbool.h>

/* Screens, left to right. The tasks are under Home: scroll up from Home to reach them. */
typedef enum { UI_SCREEN_AGENDA, UI_SCREEN_HOME, UI_SCREEN_MOCHI, UI_SCREEN_COUNT } ui_screen_t;

/* Build the screens. The UI keeps a pointer to `pet` and reads it. */
void ui_init(pet_state_t *pet);

/* Redraw whatever changed in the pet state. Cheap to call often. */
void ui_refresh(void);

/* Swiping or tapping is the main way around; these are for buttons and tests. */
void ui_show_screen(ui_screen_t screen, bool animate);
ui_screen_t ui_current_screen(void);
void ui_show_home(bool animate);          /* the Home screen, scrolled back up to Home itself */

/* The arrow buttons: PWR is left, BOOT is right. Swiping doesn't change screens.
 * A press also wakes the screen (to Home), leaves the watch view (to Home), or
 * leaves a running timer. On a task page they don't change screens: Agenda and
 * Mochi are reached from Home itself. */
void ui_press_left(void);
void ui_press_right(void);

/* Holding PWR: asks "Power off?". Yes runs the callback, which saves and turns off. */
void ui_ask_power_off(void);
void ui_set_power_off_cb(void (*cb)(void));
bool ui_power_popup_open(void);
bool ui_watch_shown(void);

/* Pairing a phone: show the 6-digit code to type on the phone, and hide it again. */
void ui_show_pair_code(uint32_t code);
void ui_hide_pair_code(void);
bool ui_pair_code_shown(void);

/* Holding BOOT (the right button) depends on what's on screen:
 *   a task page             acts on that task, the same as holding its bubble
 *   Agenda, or full sleep   next mode (see ui_demo_next_mode)
 *   Home, the watch, Mochi  Mochi emotes (not at school or at night)  */
void ui_hold_right(void);

/* The board reports BOOT going down and up: on a task page the bubble fills while
 * it's held (like a finger), and a quick press is still the right arrow. */
void ui_right_pressed(void);
void ui_right_released(bool held);

/* There is no clock or parent schedule yet, so this steps through
 * Day -> School -> Bedtime -> Morning alarm by hand. */
void ui_demo_next_mode(void);

/* Battery level from the board, 0..100, or -1 with no battery. Home shows an icon when low. */
void ui_set_battery(int percent);

/* Multiplies how fast timers run (simulator fast-forward). */
void ui_set_time_scale(float scale);
float ui_time_scale(void);

/* ---- used by the screens ---- */
void ui_task_finished(int task);          /* hold completed on a task bubble */
void ui_update_scene(void);               /* background and Mochi, after something changes */
lv_obj_t *ui_stage(void);                 /* the layer holding the shared Mochi; add things beside it here */
int32_t ui_mochi_screen_x(void);          /* where Mochi is right now, including mid-swipe */
pet_state_t *ui_pet(void);
bool ui_keep_awake(void);                 /* the alarm or a purple experience: don't dim */
void ui_woke(bool by_touch);              /* screen woke: a touch shows the watch, anything else Home */
void ui_slept(void);                      /* screen went to sleep */
bool ui_quiet(void);

#endif /* UI_H */
