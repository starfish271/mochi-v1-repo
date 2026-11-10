# Mochi v1 pendant firmware

Runs the Moshi prototype on the **Waveshare ESP32-S3-Touch-LCD-1.69**.

**There is only one copy of the pet and UI code.** This project compiles
`../ui-sim/src/pet` and `../ui-sim/src/ui` directly (see
`components/moshi_shared/CMakeLists.txt`). Change the UI in `ui-sim`, check
it in the simulator, then rebuild and flash here.

## Build and flash

In VS Code, open **this folder** (`pendant/`), plug in the board, and press 🔥
(Build, Flash and Monitor) in the bottom bar.

Or from a terminal:

```bash
source ~/.espressif/tools/activate_idf_v6.1.sh
cd ~/coding-projects/moshi-prototypes/mochiv1/pendant
idf.py -p /dev/cu.usbmodem1101 flash monitor
```

The first build downloads LVGL and the drivers into `managed_components/`
and takes a few minutes. After that, builds take seconds. Press `Ctrl+]` to
leave the monitor.

## Files

| File | What it is |
|---|---|
| `main/main.c` | Board bring-up: screen (ST7789, SPI), touch (CST816T, I2C), LVGL, pet clock. The pendant's version of `ui-sim/src/main.c`. |
| `main/idf_component.yml` | Libraries and exact versions: LVGL 9.6.0, esp_lvgl_port 2.9.0, CST816S driver 1.1.2 |
| `components/moshi_shared/` | Pulls in the shared pet and UI code from `../ui-sim/src` |
| `sdkconfig.defaults` | Starting settings: 16 MB flash, 8 MB PSRAM, 240 MHz, LVGL options. Change them later with menuconfig (⚙️). |

The display settings (mirroring, 20-row offset, color inversion, 40 MHz clock)
come from Waveshare's working ESP-IDF example for this board.

## Differences from the simulator

- No fast-forward: the pet always runs in real time. There's no keyboard, so the F key doesn't exist here.
- Everything resets on every reboot. Nothing is saved yet.
- The BOOT button stands in for real buttons: a short press is B, and holding 1 second steps through school, bedtime, and the alarm.
- Log messages from `printf`, e.g. `[pet] finished: Brush teeth`, show in the monitor.
