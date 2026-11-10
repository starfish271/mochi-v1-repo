/*
 * ble.h - Bluetooth for the parent app. See ble.c.
 */
#ifndef BLE_H
#define BLE_H

#include "sync/sync.h"

/* Start Bluetooth and advertise. Call with the LVGL lock held, after ui_init(). */
void ble_start(const char *name);
void ble_set_name(const char *name);

#endif /* BLE_H */
