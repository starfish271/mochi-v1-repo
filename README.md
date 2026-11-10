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
| Try the device and the app on your own computer | [Run the demos on your computer](#run-the-demos-on-your-computer), below |
| See exact sizes, colors and fonts for design work | Section 5 of the second handoff PDF |
| Run or change the device | [`mochiv1/README.md`](mochiv1/README.md) |
| Run or change the phone app | [`mochiv1/app/README.md`](mochiv1/app/README.md) |

## Run the demos on your computer

The demos are a small website already built into this repository (`mochiv1/demo/site`). Your
computer serves it to your own web browser, so it runs offline and nobody else can see it. It takes
about five minutes the first time. These steps are for a Mac.

### 1. Download the repository

You need to be signed in to GitHub and invited to this repository.

- **With GitHub's website (simplest):** on the repository's main page, click the green **Code**
  button, then **Download ZIP**. Open your **Downloads** folder and double-click the ZIP to unzip
  it. You'll get a folder called `mochi-v1-repo-main`. Move it somewhere easy to find, like your
  **Documents** folder.
- **With GitHub Desktop (better if you'll get updates):** in GitHub Desktop, choose
  **File > Clone Repository**, pick `mochi-v1-repo`, and choose where to save it. To get the latest
  changes later, click **Fetch origin**, then **Pull origin**.

### 2. Open Terminal in the demo folder

1. In Finder, open the downloaded folder, then `mochiv1`, then `demo`. You'll see a folder called
   `site`.
2. Open **Terminal** (press Cmd+Space, type "Terminal", press Return).
3. Type `cd` followed by a space. Don't press Return yet.
4. Drag the `demo` folder from Finder into the Terminal window. Its location appears after `cd`.
5. Press Return.

### 3. Start the demo

Copy this line into Terminal and press Return:

```bash
python3 -m http.server 8091 --directory site
```

Terminal shows `Serving HTTP on :: port 8091`. That means it's running. Leave this Terminal window
open while you use the demos.

**If a box pops up asking to install "command line developer tools":** your Mac doesn't have Python
yet. Click **Install**, wait for it to finish (a few minutes), then run the line again.

### 4. Open it in your browser

Go to **http://localhost:8091** in Safari, Chrome or Firefox. You'll see the "Mochi Demos" page:

- **Open the device:** Mochi's real screen. Click to tap, drag up and down to scroll through tasks,
  and press or hold the PWR and BOOT buttons beside the screen. A "Try these" list under the device
  explains what to do.
- **Open the app:** the parent app, with two pretend Mochis named Pip and Biscuit. Tap **Try it with
  a pretend Mochi** to start.

The device demo starts fresh every time you reload the page. Changes in the app demo are kept in
your browser.

### 5. Stop it

Click the Terminal window and press **Ctrl+C**. Close Terminal when you're done. To use the demos
again later, repeat steps 2 to 4.

### If something goes wrong

| What you see | What to do |
|---|---|
| `Address already in use` | Something else is using that number. Use another one, like `8092`, in the command and in the browser address. |
| `No such file or directory` or a page listing files | Terminal isn't in the `demo` folder. Repeat step 2, dragging the `demo` folder (not `site`). |
| The device screen stays black or says "Loading Mochi…" | Reload the page. Make sure the address starts with `http://localhost`, not `file://`. |
| The page doesn't change after an update | Reload while holding Shift, to skip the browser's saved copy. |
| Double-clicking `index.html` shows a blank device | That's expected: browsers only run the device demo from an address like `http://localhost`, which is why step 3 is needed. |

**On Windows:** install Python from the Microsoft Store, open the `demo` folder in File Explorer,
type `cmd` in its address bar and press Enter, then run `python -m http.server 8091 --directory site`
and continue from step 4.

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
