# HANDOFF: MTG-ESP Mini

Read this first in a new chat. Then check `git log` for anything newer.

## What this is

Screenless MTG life counter for the ESP32-C3 SuperMini. It is a separate,
small firmware that serves the MTG-ESP phone page. The game rules are
ported from MTG-ESP's `knobby/src` (game.c, timer.c, stats.c, rename.c,
damage_log.c, planechase.c), and the JSON matches `knobby_web.cpp`, so
the page works unchanged apart from the edits listed in `page.h`.

## Current version: 0.1.0 (first version, not yet run on a board)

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
- `test/test_game.py`: 19 rule tests. `test/test_page.py`: clicks through
  every tab in headless Chrome at 390x844 with no JS errors.

Board code (`mtg_esp_mini.ino`, which only compiles for the board):
- The hotspot `MTG-Mini-XXXX` is always on (password `knobby1234`,
  192.168.4.1, sign-in page redirect, 8 phones max).
- It optionally joins home Wi-Fi too (AP+STA), retrying after 5, 10, 20
  and 30 s. mDNS name: `mtg-mini-xxxx.local`.
- The `/wifi` page sets home Wi-Fi, the hotspot password and transmit
  power (default 8.5 dBm), and can scan or forget a network. Saving
  restarts the board.
- LED GPIO8 (active low): 1 flash every 3 s, 2 on home Wi-Fi, a blink per
  tap. BOOT GPIO9: hold 5 s to reset the Wi-Fi settings; short press logs
  status.
- Partitions: NVS 28 KB at 0x9000, then a single app at 0x10000. No OTA.

## Build

- Actions → **Build Firmware** (manual) gives `-update.bin` (0x10000) and
  `-full.bin` (0x0).
- FQBN `esp32:esp32:esp32c3:CDCOnBoot=cdc`, core 3.3.13, arduino-cli 1.3.1.
- The **Tests** workflow runs the PC tests on every push.

## To check on the first board

1. Does it compile? (The first Actions build is also the first compile of
   the `.ino`.)
2. Is the serial log readable on web.esphome.io (CDC on boot)?
3. Do phones join the hotspot at 8.5 dBm, and does the sign-in page open
   by itself?
4. Joining home Wi-Fi while the hotspot is on: hotspot phones drop briefly
   when the board moves to the router's channel. Check they come back.
5. How fast does the page respond with 4 to 8 phones polling `/state`
   every second?
6. Does the game survive a power cut (unplug right after a change, then
   wait 3 s)?

## Ideas / open

- Web installer (ESP Web Tools on GitHub Pages) so friends can install it
  from Chrome with one click.
- Firmware update from the phone page (needs an OTA partition layout).
- A setting to turn the hotspot off once home Wi-Fi works.
- Same fix needed upstream: on MTG-ESP's page, typing a name before the
  saved-names list loads got wiped. This page fixes it in `nameSheet`.
