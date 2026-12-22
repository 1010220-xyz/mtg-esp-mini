# MTG-ESP Mini for Android

One Android phone does the board's job: it runs the game and serves the
phone page. Everyone else (Android or iPhone) scans a code and plays in
their browser. Android 8 or newer.

- **Host on this Wi-Fi**: players are on the same Wi-Fi. One code to scan.
  Some guest networks stop phones from reaching each other; use the hotspot
  there.
- **Hotspot**: the phone starts its own (Android picks the name and
  password). Two codes: join the Wi-Fi, then open the game. How many phones
  can join depends on the host phone.

- **Join a game**: this phone plays in a game that a board or another phone
  already hosts. It lists the games on this network; tap one. If yours isn't
  listed, use **Scan the host's code** (on the hosting phone, tap **Join** at
  the top to show it) or **Type the address**. If the host shows two codes,
  scan the Wi-Fi one: the app joins that hotspot (Android asks first) and
  opens the game. On Android 8 and 9 it shows the Wi-Fi name and password to
  join by hand. This phone must be on the same Wi-Fi as
  the game, or on the host's own hotspot. **Leave** at the top (or back, on
  the table) goes to the start screen; the game keeps running.

The back button goes to the table (from the join codes, another tab or an
open window). It doesn't go from the table back to the join codes: tap
**Join** at the top. On the table, one press shows a message and a second
within 2 seconds leaves the app; hosting keeps running.

Hosting carries on with the screen locked. Stop it from the app or its
notification; the game is saved. The first time you host, the app asks to be
left out of battery saving; if you skipped that and hosting cuts out, set its
battery use to Unrestricted in Android's settings.

## Install

On the phone, open the [latest release](https://github.com/1010220-xyz/mtg-esp-mini/releases/latest),
download the `.apk`, open it and allow the install. Every release has one.

## Test builds and the signing key

GitHub > Actions > **Build Android app** > Run workflow, then download the
artifact on the run page, unzip it, open the `.apk` on the phone and allow
installing from that source.

Without a signing key each build has a new throwaway key, so the old app
must be uninstalled first (its saved game goes too). To keep saves across
updates, make a key once and keep a copy somewhere safe:

    keytool -genkeypair -keystore mini.keystore -alias mini -keyalg RSA -keysize 3072 -validity 20000 -dname "CN=MTG-ESP Mini"
    base64 -w0 mini.keystore

Add two repository secrets: `ANDROID_KEYSTORE` (the base64 text) and
`ANDROID_KEYSTORE_PASSWORD`. Never commit the key.

## How it's put together

- `mtg_esp_mini/game.cpp`, `api.cpp`, `planes.c`, `page.h`: the board's own
  files, used as they are. `page.h` checks `window.APP` for app differences.
- `app/src/main/cpp/app_core.cpp`: web server, saving, join page. No Android
  code, so `test/test_app.py` runs it on a PC.
- `HostService.java`: keeps hosting in the background, hotspot, address.
  `MainActivity.java`: start screen and the page.
- `GameFinder.java`: finds games (asks each address on the network for
  `/settings`, ports 8080 and 80). `Relay.java`: passes a joined game to the
  page over the game's own Wi-Fi, so card lookup can still use mobile data
  on a hotspot without internet. No Android code in either, so
  `test/test_app.py` runs them on a PC.
- `JoinCode.java` reads a join code from a camera picture with ZXing (Apache
  2.0, added by `app/build.gradle`); `ScanView.java` is the camera.
- `qrcodegen.c/.h`: QR codes, Project Nayuki, MIT License.
