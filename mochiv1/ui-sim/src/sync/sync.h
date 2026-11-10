/*
 * sync.h - the conversation between the parent app and Mochi. Plain C, shared
 * by the board (over Bluetooth) and the simulator (in its self-test).
 *
 * Each message is one line of JSON text ending in "\n". The app sends a request
 * with a "cmd"; Mochi answers with one line that has "ok": true or false.
 *
 *   {"cmd":"hello"}                     who Mochi is: name, level, battery, time
 *   {"cmd":"status"}                    today: each task and whether it's done
 *   {"cmd":"get_plan"}                  the parent's plan: tasks and schedule
 *   {"cmd":"set_plan","plan":{...}}     replace the plan (checked first; saved)
 *   {"cmd":"set_time","time":"2026-11-09T15:40:00"}   local time
 *   {"cmd":"set_name","name":"Pip"}     the pet's name, so a family can tell Mochis apart
 *
 * A plan looks like:
 *   {"tasks":[{"id":1,"name":"Brush teeth","icon":"tooth","kind":"guided","time":"07:30",
 *              "seconds":120,"days":["sun","mon","tue","wed","thu","fri","sat"],"bedtime":false}],
 *    "schedule":{"wake":"07:00","bedtime":"20:00","school_start":"08:30","school_end":"15:00",
 *                "school_days":["mon","tue","wed","thu","fri"]}}
 *   icon: tooth, bag, book, bowl, moon, ball      kind: plain, timer, guided
 * Names are plain letters, numbers and punctuation (the Mico font has no others).
 */
#ifndef SYNC_H
#define SYNC_H

#include <stddef.h>
#include "pet/pet.h"

#define SYNC_PROTOCOL   1
#define SYNC_MAX_MSG    6144          /* longest message either way */
#define SYNC_NAME_LEN   16            /* including the closing zero */

typedef struct {
    int  (*battery_percent)(void);            /* -1 with no battery; may be NULL */
    void (*time_set)(pet_time_t t);           /* also set the clock chip; may be NULL */
    void (*plan_changed)(void);               /* save the plan; may be NULL */
    void (*name_changed)(const char *name);   /* save the name; may be NULL */
} sync_hooks_t;

void sync_init(pet_state_t *pet, const sync_hooks_t *hooks, const char *name);
const char *sync_name(void);

/* Handle one request; writes the reply (without "\n") and returns its length. */
size_t sync_handle(const char *request, char *reply, size_t cap);

/* Bytes as they arrive (any size of piece). Each complete line is handled and its
 * reply, with "\n", passed to `send`. */
typedef void (*sync_send_t)(const char *data, size_t len);
void sync_receive(const char *data, size_t len, sync_send_t send);
void sync_reset(void);                         /* a new connection: drop any half message */

#endif /* SYNC_H */
