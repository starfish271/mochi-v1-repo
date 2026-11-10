# Mochi parent app

The iPhone app for setting up a child's Mochi: pair it, edit its tasks, and set its daily schedule.
It talks to Mochi over Bluetooth only. There are no accounts and no servers. Built with React
Native and Expo (SDK 58).

## Try it in a browser (no phone, no Mochi)

```bash
cd ~/coding-projects/moshi-prototypes/mochiv1/app
npx expo start --web
```

Browsers have no Bluetooth, so the preview uses two pretend Mochis, Pip and Biscuit. On a phone,
"Try it with a pretend Mochi" does the same.

## Put it on your iPhone

Bluetooth needs native code, so this app can't run in the Expo Go app. You build it with Xcode:

1. Install **Xcode** from the Mac App Store (free, but large). Open it once and let it finish
   installing its extra parts.
2. In Xcode, go to **Settings > Accounts** and sign in with your Apple ID. A free account works;
   apps installed this way stop opening after 7 days, and building again renews them. A paid
   Apple Developer account ($99 a year) removes that limit and lets you share the app.
3. Plug your iPhone into the Mac, unlock it, and tap **Trust**. On the iPhone, turn on
   **Settings > Privacy & Security > Developer Mode** (it restarts the phone).
4. Build and install:

   ```bash
   cd ~/coding-projects/moshi-prototypes/mochiv1/app
   npx expo run:ios --device
   ```

   Pick your iPhone from the list. The first time, Xcode may ask you to choose a "team" (your
   Apple ID) for signing. If it says the bundle identifier is taken, change
   `ios.bundleIdentifier` in `app.json` to something unique, like `com.yourname.mochi`.
5. If the iPhone says "Untrusted Developer", go to **Settings > General > VPN & Device
   Management**, tap your Apple ID, and trust it.

## Pairing

Tap **Add a Mochi**, keep the Mochi next to the phone, and tap it in the list. Mochi shows a
6-digit code; type it when the iPhone asks. After that the phone and Mochi remember each other.
Each time the app connects, it also sets Mochi's clock from the phone.

## Files

| File | What it is |
|---|---|
| `App.tsx` | Moving between screens, and the connection to the open Mochi |
| `src/protocol.ts` | The messages; they match `ui-sim/src/sync/sync.h` on the device |
| `src/ble.ts` | Bluetooth (react-native-ble-plx) |
| `src/mock.ts` | The pretend Mochis |
| `src/store.ts` | The Mochis this phone has paired with, saved on the phone |
| `src/screens/` | One file per screen |
| `assets/icons/` | Made from the device's own pixel art (`ui-sim/src/ui/sprites.c`) |

Check the code for type errors with `npm run typecheck`.
