# Mochi demos

Two demos that run in a web browser with nothing to install, for showing Mochi to the team:

| Folder | What it is |
|---|---|
| `site/index.html` | The landing page that links both demos |
| `site/app/` | The parent iPhone app as a website, using pretend Mochis instead of Bluetooth |
| `site/device/` | The device firmware compiled for the web, with clickable PWR and BOOT buttons |

`site/` is a plain folder of web files. Put it on any web host, or try it locally:

```bash
python3 -m http.server 8091 --directory ~/coding-projects/moshi-prototypes/mochiv1/demo/site
```

Then open http://localhost:8091, and press Ctrl+C in Terminal to stop. (In the repository copy,
use the path to its `mochiv1/demo/site` folder instead. If the port is busy, pick another number.)

Opening `index.html` straight from the Finder doesn't work for the device demo: browsers only
load its compiled code from a web address.

## Rebuilding after changes

From the `mochiv1` folder:

1. **App demo:** `python3 demo/make_app_demo.py`. This exports the app and rewrites its paths so it
   works from any folder.
2. **Device demo:** needs Emscripten, the compiler that turns the C code into WebAssembly. Install it
   once with Emscripten's official installer (emsdk), then:

   ```bash
   source ~/emsdk/emsdk_env.sh
   cd ui-sim
   emcmake cmake -B build-web -DCMAKE_BUILD_TYPE=Release
   cmake --build build-web -j8
   cp build-web/moshi_sim.js build-web/moshi_sim.wasm ../demo/site/device/
   ```

   The device page (`site/device/index.html`) loads `moshi_sim.js`. The browser-only parts of the
   code are marked `__EMSCRIPTEN__` in `ui-sim/src/main.c`: the demo starts on a school-day morning at
   7:35, the page's side buttons behave like the board's (press or hold), and powering off just turns
   the screen dark.
3. **Landing page:** `python3 demo/make_index.py` (after editing `landing.html`).

## Sharing

- **Private link:** the site can be published as a private Claude artifact and shared from there.
- **Any web host:** upload the `site` folder as is.
- **Please keep it private.** The Mochi art (CraftPix) and the Mico font are licensed for the team's
  use, not for public redistribution.
