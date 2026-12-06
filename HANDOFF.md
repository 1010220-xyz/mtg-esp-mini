# HANDOFF: MTG-ESP Mini

Read this first in a new chat. Then check `git log` for anything newer.

## What this is

Screenless MTG life counter for the ESP32-C3 SuperMini. It is a separate,
small firmware that serves the MTG-ESP phone page. The game rules are
ported from MTG-ESP's `knobby/src` (game.c, timer.c, stats.c, rename.c,
damage_log.c, planechase.c), and the JSON matches `knobby_web.cpp`, so
the page works unchanged apart from the edits listed in `page.h`.

## Current version: 0.1.05

Version numbers: 0.1.0 was the first build. From now on the last number
counts up by one for every firmware build: 0.1.03, 0.1.04, ... (two
digits, so 0.1.03 < 0.1.10; the comparisons read them as numbers).
Before each push the user will build from, bump `MINI_VERSION` in
`mtg_esp_mini/version.h` and note it here. A release tag is the same
number with a v: `v0.1.03`.

Builds so far:
- 0.1.0: first build (2026-12-06), flashed, hotspot + home Wi-Fi worked.
- 0.1.03: strongest-access-point Wi-Fi, BOOT logs on press, seating
  screen, board pulls updates straight from GitHub Releases.
  Seat numbering: seat 1 top left, then clockwise (table and seating map;
  `L` in page.h, checked for 1-8 players in test_page.py). Differs from
  MTG-ESP's layout, which follows the CrowPanel screen.
  Hotspot password default is now `mini1234` (was `knobby1234`). A board
  that saved the old default switches to `mini1234` at start-up (logged);
  a password someone chose is kept.
- 0.1.04: RELEASED 2026-12-06 with Actions → Release → Run workflow (run
  47627107965: check, build, release, pages all green). Release v0.1.04 has
  -update.bin (1,310,992 bytes) and -full.bin. Pages is on.
  The update screen tells "no release on GitHub yet" (GitHub
  answered 404, board's `norelease` or the phone's 404) apart from
  "can't reach GitHub". Release workflow gets a Run workflow button.
  Plan: release 0.1.04 with Run workflow; the board on 0.1.0 should find
  it on Pages and install it by itself (old update path). 0.1.03 was built
  but not released. The next release (0.1.05) then tests the board's new
  GitHub Releases path.
- 0.1.05: Me tab "Change seat" split into "Move to another seat" (seat
  map, this phone follows) and "I'm not this player" (the old behaviour).
  A move takes EVERYTHING with the player (user's call: as real-world as
  possible): `swap_seats(a,b)` in game.cpp, request `/act?swap=a&with=b`.
  Moves names, life, counters, commander damage dealt and taken (rows and
  columns, partner too), partner, out/elimination, team, colour, result,
  player clock; renumbers monarch, initiative, whose turn, round start,
  pass undo, the life log (chart + undo) and the elimination source (for
  bring back). An empty seat (P1..P8) keeps its number and colour. The
  seating screen uses the same swap when moving a seated player. Saved
  data format unchanged. Tests: 3 new game tests (23 total), page tests.
  Seat shuffle still moves only who sits where (life stays with seats).
  Also in 0.1.05 (board code, not compiled or run yet):
  - Chip temperature (`temperatureRead()`, rough) on Setup → Device
    (refreshes every 5 s there; "hot" note at 80 °C) and in the BOOT
    status line.
  - Option on /wifi: "Turn the hotspot off while on home Wi-Fi", saved as
    NVS key `apoff` (separate, so the `wifi` record format is unchanged).
    `ap_loop()`: hotspot off 60 s after home Wi-Fi comes up, back on at
    once when it drops; short BOOT press = hotspot on for 10 min; BOOT
    hold also clears the option. Device section shows the state.
    To check: does home Wi-Fi stay connected when the hotspot is switched
    off and on (mode AP_STA <-> STA)? Phones on the home network keep
    working? Rescue press works?

Status (2026-12-06): the first **Build Firmware** run passed (run
47619090182): no compiler warnings, firmware 1,303,195 bytes (66% of one
1.875 MB app slot), 61.7 KB RAM used by globals out of 320 KB. The build's
size limit was 4 MB by mistake; it is now one app slot (1966080), so a
build that's too big for updates over Wi-Fi fails instead. Next:
1. (done) The build compiles.
2. The user flashes `-full.bin` at 0x0 and sends the serial log. Work
   through "To check on the first board" below.
3. The user turns on Settings → Pages → Source: GitHub Actions (one-time).
4. Once it works on the board: the user tags `v0.1.0` (pushing a tag from
   the cloud workspace is refused, so give them the command).

Changes since the first build (not on a board yet, need a new build):
- Home Wi-Fi joins the strongest access point (see item 4 below).
- BOOT short press logs status as soon as it's pressed (before, only if
  released within 1 s, which was easy to miss), plus home Wi-Fi signal.
- Rollback code checks CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE as well as the
  old name CONFIG_APP_ROLLBACK_ENABLE.
- Updates: the board pulls straight from GitHub Releases (API), with a
  free-memory check (lowmem → phone) and a slot-size check (toobig → USB).
  Not on a board yet: check the log line "[ota] latest release ..." and
  that TLS to api.github.com and the release-file host works. Fake board
  answers in test/serve.py (`/_otacheck?<json>`), tested in test_page.py.
- Seating (phone page only, no firmware API change): after Start new game
  a "Seat players" screen opens with a map of the table. Pick a saved name
  or type a new one, then tap the seat. Tap a seated player to move them;
  onto an occupied seat the two swap. Seats named P1..P8 count as empty.
  "Clear all seats" resets names and colours. Also under Setup → Seats.
  Tested in test_page.py. MTG-ESP's page could get the same screen.
- `latest.json: HTTP 404` on the first board is expected: Pages isn't set
  up and there's no release yet.

Notes:
- "Node.js 20 is deprecated" warnings on actions/upload-artifact@v4 and
  setup-python@v5 are harmless (GitHub runs them on Node 24). Bump those
  actions only after checking which newer versions exist.
- The claude.ai Project's instructions are written for MTG_knobby
  (crowpanel-1.46 branch). For this repo: branch `main`, version in
  `mtg_esp_mini/version.h` (MINI_VERSION), and the same working rules:
  ask before building, code changes and PC tests are fine, the user builds
  with Actions and sends logs, commit locally and push when asked.

Done and tested on a PC:
- Game: life, group life changes (teams), commander and partner damage,
  counters, elimination (0 life, 21 commander, 10 poison) plus bring-back
  undo, undo last life change, results and per-name stats, teams, monarch,
  initiative, day/night, saved names with remembered colours, made colours,
  seat shuffle, turn timer, Turn Tracker, player clock, pass undo, random
  first player, life chart, Planechase (including picking from the
  Interplanar Tunnel on the phone).
- Saving: settings (`cfg`), game (`game`) and Wi-Fi (`wifi`) in NVS
  namespace `mtgmini`, about 2 s after a change. Clocks and the life log
  carry over a restart.
- `test/test_game.py`: 20 rule tests. `test/test_page.py`: clicks through
  every tab in headless Chrome at 390x844 with no JS errors, plus the
  phone-download update path and the file-picker path (GitHub faked).

Board code (`mtg_esp_mini.ino`, which only compiles for the board):
- The hotspot `MTG-Mini-XXXX` is always on (password `mini1234`,
  192.168.4.1, sign-in page redirect, 8 phones max).
- It optionally joins home Wi-Fi too (AP+STA), retrying after 5, 10, 20
  and 30 s. mDNS name: `mtg-mini-xxxx.local`.
- The `/wifi` page sets home Wi-Fi, the hotspot password and transmit
  power (default 8.5 dBm), and can scan or forget a network. Saving
  restarts the board.
- LED GPIO8 (active low): 1 flash every 3 s, 2 on home Wi-Fi, a blink per
  tap. BOOT GPIO9: hold 5 s to reset the Wi-Fi settings; short press logs
  status.
- Partitions: NVS 20 KB at 0x9000, otadata at 0xE000 (it has to be there:
  the ESP32 tools write its start value at 0xE000), two app slots of
  1.875 MB each, and a coredump area.

Updates over Wi-Fi (`ota.cpp`, Setup → Firmware updates on the page):
- Order: the board asks the GitHub API (`MINI_API_LATEST`,
  releases/latest) when it's on home Wi-Fi, picks the asset ending in
  `-update.bin` and downloads it from Releases (redirects to
  release-assets.githubusercontent.com). It first checks free memory
  (64 KB free, 36 KB in one piece, `OTA_MIN_FREE/BLOCK`, guesses); if
  lower, /ota/check answers `lowmem` and the phone does it. If the file is
  bigger than the update slot, `toobig`: the page says use -full.bin over
  USB (the phone path would fail the same way). Otherwise (off home Wi-Fi,
  GitHub error) the phone fetches `latest.json` and the `.bin` from Pages
  (Releases files can't be fetched by a browser: no CORS) and POSTs it to
  `/ota/upload`. If that fails too, the page shows a link to Releases plus
  a file picker. Pages is still needed for the phone path.
- TLS: `certs.h` holds 10 root CAs (DigiCert G2/G3, USERTrust, Sectigo,
  ISRG, GTS). If GitHub changes CA and the board can't connect, the phone
  path still works. Regenerate with `tools/make_certs.py`.
- Rollback: `verifyRollbackLater()` keeps the new version on trial until it
  has run for 60 s. This needs rollback turned on in the core:
  Espressif's lib-builder `configs/defconfig.common` (shared by all chips,
  C3 included) has `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y`, so it should
  work. Confirm on the board: after an update the log says "new version
  confirmed". Incomplete or corrupt downloads are always rejected.
- Release: Actions → Release → Run workflow on `main` (no terminal needed;
  the user's terminal is logged in to a different GitHub account). It
  takes the version from version.h, refuses if that tag exists, builds,
  makes the tag + GitHub Release and deploys Pages (installer,
  manifest.json, latest.json, bins). A pushed `v*` tag also triggers it,
  but the github-pages environment usually only allows main. One-time:
  Settings → Pages → Source: GitHub Actions.
- Repo and Pages URLs are in `version.h` (MINI_REPO_OWNER/NAME).

## Build

- Actions → **Build Firmware** (manual) gives `-update.bin` (phone-page updates) and
  `-full.bin` (0x0).
- FQBN `esp32:esp32:esp32c3:CDCOnBoot=cdc`, core 3.3.13, arduino-cli 1.3.1.
- The **Tests** workflow runs the PC tests on every push.

## To check on the first board

1. Does it compile? Yes (2026-12-06, no warnings).
2. Is the serial log readable on web.esphome.io (CDC on boot)? Yes. Opening
   the log there resets the board (rst:0x15 USB_UART_CHIP_RESET).
3. Do phones join the hotspot at 8.5 dBm, and does the sign-in page open
   by itself? Phones join and a game was set up (2026-12-06); whether the
   sign-in page opens by itself is not confirmed yet.
4. Joining home Wi-Fi while the hotspot is on: works, and the page loaded
   from the home address. Check hotspot phones come back after the board
   moves to the router's channel.
   Found 2026-12-06: the user's network "Smart" showed up on channel 6 and
   channel 1 (probably a mesh or extender). Once the board joined on channel
   1 and the page didn't load from the home address for 3 minutes, until
   "home Wi-Fi lost (reason 200)" (beacon timeout) and a rejoin on channel 6.
   Fix (not yet on a board): scan all channels and join the strongest access
   point (setScanMethod/setSortMethod), and log signal and access point on
   join. Check: does it now always join the same, strong access point?
5. How fast does the page respond with 4 to 8 phones polling `/state`
   every second?
6. Does the game survive a power cut (unplug right after a change, then
   wait 3 s)?
7. Updates: board pull on home Wi-Fi (does TLS to *.github.io work?), the
   phone path on the hotspot, and the file picker. After an update, does
   the serial log say "new version confirmed" after a minute (rollback
   enabled)?

## Ideas / open

- Same fix needed upstream: on MTG-ESP's page, typing a name before the
  saved-names list loads got wiped. This page fixes it in `nameSheet`.
