# Mochi v1 simulator

A desktop window that runs the device UI at its real size (280x240). Your mouse acts as the
touchscreen. See [../README.md](../README.md) for how to run it, the keys, and where to change things.

## How it's organized

```
src/pet/    rules: tasks, levels, modes. Plain C, no LVGL.
src/ui/     the three screens (tasks scroll under Home) and their shared parts. LVGL.
src/main.c  simulator only: window, mouse, keyboard, self-test.
```

The UI never changes the rules itself. It calls `pet_finish_task()` and friends, then redraws
from the pet state.

## Regenerating art and fonts

Art comes from `../../mochi-characters` and `../../mochi-backgrounds`, and is compiled in because
the pendant has no file system:

```bash
python3 -m venv .venv && .venv/bin/pip install pillow   # first time only
.venv/bin/python tools/make_assets.py
```

The fonts in `src/ui/fonts/` come from `../../mochi-assets/mico_font_v1_oga` using `lv_font_conv`.
The command is at the top of each generated file. The Mico font has no plus sign, so "+1" uses a
drawn icon.
