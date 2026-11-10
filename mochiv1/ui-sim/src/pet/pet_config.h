/*
 * pet_config.h - every tunable number for the pet rules lives here.
 * Change a value, rebuild, run.
 */
#ifndef PET_CONFIG_H
#define PET_CONFIG_H

/* Level bar: each finished task adds this much; 100 reaches the next level. */
#define PET_XP_PER_TASK      8      // 8
#define PET_XP_PER_LEVEL     100    // 100
#define PET_START_LEVEL      3      // 3
#define PET_START_XP         72     // 72

/* Timer lengths for the starter plan (pet_default_plan). The parent app sets its own. */
#define PET_BRUSH_SECONDS    120          // 120
#define PET_HOMEWORK_SECONDS (20 * 60)   // (20 * 60)

/* 1 = younger children: no words on the device, only pictures. */
#define PET_PICTURES_ONLY    0       //0

/* Simulator only: time multiplier while fast-forward (F key) is on. */
#define PET_SIM_FAST_FORWARD 30.0f     //30.0f

#endif /* PET_CONFIG_H */
