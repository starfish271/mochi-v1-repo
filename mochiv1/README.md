# Mochi v1

The three-screen build: Agenda, Home (with the day's tasks under it), and Mochi. It's a separate copy, so the earlier
`../ui-sim` and `../pendant` are untouched.

| Folder | What it is |
|---|---|
| `ui-sim/` | Desktop simulator. All rules and screens live here, in `src/pet` and `src/ui`. |
| `pendant/` | Firmware for the Waveshare ESP32-S3-Touch-LCD-1.69. Compiles the code from `ui-sim/src`. |
| `app/` | The parent iPhone app (React Native + Expo). See `app/README.md`. |

Change the UI in `ui-sim`, check it in the simulator, then rebuild and flash `pendant`.

## Run the simulator

```bash
cd ~/coding-projects/moshi-prototypes/mochiv1/ui-sim
cmake -B build
cmake --build build -j8
./build/moshi_sim
```

Use the arrow keys to change screens (swiping doesn't). Click to tap, and press and hold to use a
bubble. Progress is saved to `mochi_sim_save.bin` in the folder you run it from; delete it to start
over.

| Key | Does |
|---|---|
| Left / Right arrow | The PWR and BOOT buttons: previous and next screen |
| P | Hold PWR: asks "Power off?" (yes saves and closes the simulator) |
| M | Hold BOOT: see the Buttons table |
| D | Jump the clock to the next task's time |
| F | Fast-forward timers and the clock |
| L | Battery level: full, low, no battery |

To run the scripted day, which uses a fake finger and saves screenshots:

```bash
./build/moshi_sim --selftest ~/Desktop
```

## Flash the board

```bash
source ~/.espressif/tools/activate_idf_v6.1.sh
cd ~/coding-projects/moshi-prototypes/mochiv1/pendant
idf.py -p /dev/cu.usbmodem2101 flash monitor
```

If the port name is different, run `ls /dev/cu.usb*`. Press `Ctrl+]` to leave the monitor.

## Buttons

Swiping doesn't change screens; the two buttons do.

| Button | Press | Hold |
|---|---|---|
| PWR | Left arrow. On battery, the first press turns the board on. | 2 seconds: "Power off?" with a red X (no) and a green check (yes saves and turns off) |
| BOOT | Right arrow | Hold: on a task, the bubble fills while you hold, like a finger hold, and logs it when full. On Agenda, or in full sleep: next mode (school, bedtime, morning alarm). On Home, the watch or the Mochi screen: Mochi emotes (not at school or night) |
| RESET | Restarts the board. It can't be programmed. | |

- **Waking:** when the screen is asleep, a tap shows the watch view (the time over Mochi). Slide up
  on it, or press either arrow, to open Home. An arrow also wakes straight to Home.
- **On a task:** the arrows don't change screens; scroll back up to Home first.
- **During a timer:** an arrow leaves the timer without finishing it. **Undo:** tap "Oops".
- Don't hold BOOT while the board starts or resets, or it starts in flashing mode instead.

## Battery

Set up for a 3.7 V, 380 mAh LiPo (702030) in the board's 1.25 mm battery socket. The board
charges it from USB by itself. The code is in `pendant/main/board_power.c`.

- **Turning off:** see Buttons. On USB the board can't turn off, so it stays on with the screen asleep.
- **Battery on screen:** Home's status bar shows the percentage, in red with a small battery icon at
  20% or less. Below 3.4 V it saves and turns
  itself off.
- **Battery level in the log:** the monitor prints the voltage and percent every 30 seconds.
- **Charging:** the board can't tell when it's charging, so nothing on screen shows it.

## Bluetooth: test without the app (nRF Connect)

Mochi speaks Bluetooth Low Energy using the "Nordic UART Service" layout, so the free **nRF
Connect** app on your iPhone can talk to it.

1. Turn Mochi on. In nRF Connect, scan and connect to **Mochi** (or the name you gave it).
2. Open the service starting `6E400001`. Turn on notifications for the TX characteristic
   (`6E400003`): tap the arrow icon.
3. Write to RX (`6E400002`) as text (UTF-8), for example `{"cmd":"hello"}` followed by a new line.
   The first write makes your iPhone ask for a code: Mochi shows it on screen.
4. Mochi's answer appears on TX. The messages are listed at the top of `ui-sim/src/sync/sync.h`:
   `hello`, `status`, `get_plan`, `set_plan`, `set_time`, `set_name`.

The flash monitor logs pairing and connections (`ble:` lines). Paired phones are remembered; to
forget them all, erase flash (`idf.py erase-flash`), which also erases saves.

## Where to change things

| Want to change... | Edit |
|---|---|
| The starter plan (tasks, times, days, school and bedtime), used until the app sends one | `pet_default_plan()` in `src/pet/pet.c` |
| Timer lengths, level speed, when the next task comes due, pictures-only mode | `src/pet/pet_config.h` |
| Colors | `src/ui/theme.h` |
| Hats, scarves, glasses, and the level that unlocks each | `src/ui/gear.c` |
| Pixel icons | `src/ui/sprites.c` |
| Mochi's poses and the backgrounds | `tools/make_assets.py`, then re-run it |
| Week view's sample days | `src/ui/screen_agenda.c` |
| Vibration | `src/ui/haptics.c` |
| Dim and sleep timing, dim brightness | `src/ui/power.h` |
| Battery levels, low and shutdown thresholds | `src/ui/battery.h` and `battery.c` |
| Power button and battery reading | `pendant/main/board_power.c` |

## Stand-ins until the real parts exist

- **Parent app:** not built yet, so the device uses its starter plan. Week shows the plan for other
  days, without check marks (there's no history yet).
- **Clock:** the board's clock chip keeps the time. If it ever loses it, the board starts from the
  time the firmware was built, until the app sets it. The simulator uses your Mac's clock.
- **Vibration:** patterns only print to the log, because no motors are connected.
- **Power:** idle dimming and sleep only control the screen. The chip keeps running, so this won't
  save as much battery as real deep sleep would.
- **Saving:** level, XP, clothes and today's finished tasks are saved to flash when they change and
  when turning off. After a restart on a new day, today starts fresh.
  `idf.py erase-flash` wipes the save; normal flashing keeps it.
- **Art:** the icons and wearables are placeholders. Worn items hide during the jump, because
  that art faces sideways.
