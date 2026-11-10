# Mochi

A virtual pet on a small touchscreen that helps kids build daily habits, and the phone app parents
use to set it up. Kids finish tasks with Mochi; parents set the tasks and the daily schedule from
their phone over Bluetooth. Everything stays on the family's devices: no accounts, no cloud.

**Private repository.** The Mochi art and the font are licensed for the team's use only; see
[LICENSES.md](LICENSES.md). Please don't make this repository public.

## Start here

| If you want to… | Go to |
|---|---|
| Understand the product and every screen | [`mochiv1/Mochi_v1_Handoff_2.pdf`](mochiv1/Mochi_v1_Handoff_2.pdf) (current), then [`Mochi_v1_Handoff.pdf`](mochiv1/Mochi_v1_Handoff.pdf) for the original goals |
| Try it without installing anything | The demo link (ask for access), or [`mochiv1/demo`](mochiv1/demo/README.md) |
| See exact sizes, colors and fonts for design work | Section 5 of the second handoff PDF |
| Run or change the device | [`mochiv1/README.md`](mochiv1/README.md) |
| Run or change the phone app | [`mochiv1/app/README.md`](mochiv1/app/README.md) |

## What's in here

| Folder | What it is |
|---|---|
| `mochiv1/ui-sim/` | The device's code: rules, screens and Bluetooth messages, plus a desktop simulator and its automated test. Plain C with the LVGL graphics library. |
| `mochiv1/pendant/` | Firmware for the prototype board (Waveshare ESP32-S3-Touch-LCD-1.69). It compiles the code in `ui-sim/src`. |
| `mochiv1/app/` | The parent iPhone app (React Native and Expo). |
| `mochiv1/demo/` | The browser demos: the device and the app, runnable on any computer. `demo/site` is already built. |
| `mochi-characters/`, `mochi-backgrounds/`, `mochi-assets/` | Source art and the Mico font. `mochiv1/ui-sim/tools/make_assets.py` turns them into code. |

## Tools, only if you want to build things yourself

Nothing is needed to read the docs or use the demo link. To build:

| To build… | You need (on a Mac) |
|---|---|
| The desktop simulator | Homebrew, then `brew install cmake sdl2` |
| The board firmware | ESP-IDF 6.1 (Espressif's installer) and a USB cable |
| The phone app | Node.js; Xcode to put it on an iPhone |
| The browser device demo | Emscripten 4.0.12 (the official emsdk installer) |
| New art from the source images | Python 3 with Pillow |

Folders that rebuild themselves are left out of the repository (see `.gitignore`): build folders,
`node_modules`, and the downloaded ESP-IDF components. The first build downloads them again.

## Putting this on GitHub (private)

1. On github.com, create a new repository, choose **Private**, and don't add a README.
2. In Terminal:

   ```bash
   cd ~/coding-projects/moshi-prototypes/mochi-repo
   git init -b main
   git add .
   git commit -m "Mochi v1: device, app and demos"
   git remote add origin https://github.com/YOUR-NAME/YOUR-REPO.git
   git push -u origin main
   ```

3. In the repository's **Settings > Collaborators**, invite your co-founder.

To work on ideas without stepping on each other, each person makes a branch
(`git switch -c new-home-layout`), and changes are merged when they're ready.
