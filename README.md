# MTG-ESP Mini

A Magic: The Gathering life counter for commander (1 to 10 players) on a
tiny **ESP32-C3 SuperMini** board with no screen. Everyone uses their own
phone: the board runs its own Wi-Fi hotspot and serves the same phone
page as [MTG-ESP](https://github.com/1010220-xyz/MTG_knobby), the
CrowPanel version.

It's small and cheap enough to keep in a deck box or give away.

**No board? An Android phone can host the game instead.** Everyone else,
Android or iPhone, joins in their browser. Get the `.apk` from the
[latest release](https://github.com/1010220-xyz/mtg-esp-mini/releases/latest);
see [android/README.md](android/README.md).

## What you need

- An ESP32-C3 SuperMini (4 MB flash, USB-C). Any board with an ESP32-C3
  and 4 MB flash should work.
- A USB-C cable and power: a phone charger or power bank.

## First install

The easiest way is the web installer:
**<https://1010220-xyz.github.io/mtg-esp-mini/>**

1. Use Chrome or Edge on a computer.
2. Plug the board in and click **Install**.

If the board isn't found, hold **BOOT**, tap **RESET**, release **BOOT**,
and try again.

You can also flash `mtg-esp-mini-vX.Y.Z-full.bin` at 0x0 with any ESP flasher,
for example <https://web.esphome.io>. This erases anything saved on the
board.

## Playing

1. Power the board. The blue LED flashes once every 3 seconds when it's
   ready.
2. On a phone, join the Wi-Fi network **MTG-Mini-XXXX**. The password is
   **mini1234**.
3. The table page usually opens by itself. If it doesn't, open
   **http://192.168.4.1**.

To hide the browser's address bar, tap **Full screen** at the top (Android
and iPad). On an iPhone, open the page in Safari and use **Share → Add to
Home Screen**, then open the game from that icon.

Up to 10 phones can be on the hotspot at once. Each player can pick their
seat on the **Me** tab. The game is saved within 2 seconds of every
change and comes back after a power cut.

### Someone joins mid-game

**Game → + Add a player** (also under Setup → Seats). Tap where they sit on
the table picture, type or pick their name, set their life (starting life
to begin with) and tap **Add player**. Everyone from that seat on moves one
seat along with their life, damage and counters, and the turn order takes
the new player in. Up to 10 players.

### Commanders

Tap a seat, then **Commander → Set**. Type a few letters and pick the card
from the list, which comes from [Scryfall](https://scryfall.com). The phone
needs internet for this: mobile data while on the board's hotspot, or the
house Wi-Fi. Without it you can still save the name as typed.

### Card lookup

Tools → **Card lookup**: type a few letters and up to six matching cards
appear. Tap one to see the card over the game, or tap the last option to search
Scryfall for exactly what you typed. The phone needs internet for this too.

### Table ends

Setup → Game options (and the seating screen) → **Table ends**: No ends,
Left end, Right end or Both ends, for any number of players from 3 (Both
ends from 4). When the two long sides don't have the same number of seats,
**Extra seat** picks Top side or Bottom side. Odd and even player counts
each remember their own choice.

### Two games on one board

When the group splits into two tables, one board can run both games.

1. Go to **Setup → Two games** and turn on **Second game (Game B)**.
2. Your phone moves to Game B and asks how many players and the starting
   life. Tap **Next: seat players** to seat them. The game already running
   stays in Game A, untouched. (Cancel turns Game B off again.)
3. Each phone picks **Game A** or **Game B** with the switch at the top of
   the page. Each game also has its own address: **/game/A** and
   **/game/B** (for example http://magic.local/game/B). The plain address
   opens the game that phone used last.

Each game has its own setup, options, timer and undo. Saved names, player
stats and colours are shared, so a win at either table counts. While two
games are on, Setup's **New game** section says which game it restarts.
Turning Game B off (it asks first) ends it, and phones on B go back to A.

The hotspot takes 10 phones in all. With more than 10 players across
both games, connect the board to the house Wi-Fi (below) and have
everyone use that network; Setup warns about this. On house Wi-Fi the
board has no phone limit.

After a power cut both games come back. Game B's undo and life chart keep
its last 64 changes (the board's storage is small); Game A keeps all of
them.

### Home Wi-Fi (optional)

On the page, tap **Wi-Fi** (top right) and enter your home network. After
a restart the board joins it **and keeps its own hotspot on**. At home,
phones can stay on the house Wi-Fi and open the address shown on that
page, or `http://magic.local`.

The `magic` part is the board's **name on home Wi-Fi**, and you can
change it on the same page (for example `magic-2` for a second board).
If another board on the network already has the name, this one takes the
next free one by itself (`magic-2`, `magic-3`, ...) and the Wi-Fi page
and Setup → Device show the name it really got.

On the same page you can tick **Turn the hotspot off while on home
Wi-Fi**. The hotspot then goes off a minute after the board joins your
network, and comes back by itself whenever home Wi-Fi drops. A short
press on BOOT turns it back on for 10 minutes.

### The LED and the BOOT button

| LED | Meaning |
|---|---|
| One short flash every 3 s | Running, hotspot on |
| Two short flashes every 3 s | Also connected to home Wi-Fi |
| A quick blink | A phone just changed something |

- **Short press on BOOT:** prints a status line on the serial log
  (including the chip temperature). If the hotspot is set to turn off on
  home Wi-Fi, it also turns the hotspot back on for 10 minutes.
- **Hold BOOT for 5 seconds** (the LED flickers): resets the Wi-Fi settings.
  Home Wi-Fi is forgotten, the hotspot password goes back to
  `mini1234` and the name back to `magic`, then the board restarts. The game and player list are kept.

### If phones can't connect

Many SuperMini boards have a weak antenna design and only transmit
cleanly at low power, so the board starts at 8.5 dBm. If phones still
can't join, try a lower setting (or a higher one) under
**Wi-Fi → Transmit power**.

## Updating (no cable)

On the phone page, go to **Setup → Firmware updates → Check for updates**.
The game, names and settings are kept.

1. If the board is on home Wi-Fi, it downloads the update straight from
   GitHub Releases itself.
2. If it isn't, or it's short on free memory at that moment, the phone
   downloads the update and sends it to the board.
   This works when the phone still has internet over mobile data while
   it's on the board's hotspot.
3. If neither can reach GitHub, the page links to the download. Save the
   `-update.bin` file on a phone with internet, come back to the board's
   Wi-Fi, and pick the file.

If a new version is ever too big for the update slot, the page says so
and you install the `-full.bin` file with a USB cable instead.

The new version goes into a second slot, and the board switches over only
once the whole file is in and checks out. A cut connection or a power cut
leaves the old version running.

Over USB, use the `-full.bin` file. It erases saved data. After a board
has updated itself, writing `-update.bin` at 0x10000 over USB may not take
effect, because the board may be running from its second slot.

## Differences from MTG-ESP

- No display, so no display settings. Setup shows **Device** instead
  (hotspot, home Wi-Fi, firmware, temperature, **Check free memory**,
  restart).
- Two games on one board (Game A / Game B).
- No Table Sync with other boards, because the phones are the controllers.
- Interplanar Tunnel: you choose the next plane on the phone.
- Planechase: the app rolls the planar die, or pick **Real die** and tap
  what your own die shows. The roll cost goes up either way.
- Planechase cards show a short summary. **Show full card** under
  each one shows the printed card over the game (the phone needs internet). **How to
  play** at the top of the section explains the rules and buttons.
- The hotspot is on by default, including while connected to home Wi-Fi
  (it can be set to turn off while on home Wi-Fi).

## For developers

```
mtg_esp_mini/mtg_esp_mini.ino   board code: Wi-Fi, web server, saving, LED, button
mtg_esp_mini/game.cpp/.h        the game rules, both games, game B's packed save (no Arduino code)
mtg_esp_mini/api.cpp/.h         the phone page's requests (no Arduino code)
mtg_esp_mini/page.h             the phone page
mtg_esp_mini/ota.cpp/.h         updates over Wi-Fi
mtg_esp_mini/certs.h            root certificates for GitHub (tools/make_certs.py)
mtg_esp_mini/planes.c/.h        Planechase cards
mtg_esp_mini/icon.h             the icon (made by tools/make_icon.py)
web/index.html                  the web installer page (GitHub Pages)
table7/                         the optional 7" table display
test/                           runs the game code and page on a PC
```

Tests run without a board:

```
./test/build.sh                 # builds test/mini-host from the real game code
python3 test/test_game.py       # game rules
python3 test/test_table.py      # 7" table display (needs node)
python3 test/test_page.py       # phone page in headless Chrome (needs playwright)
python3 test/serve.py           # try the page yourself at http://localhost:8080
```

To build the firmware, run **Actions → Build Firmware**. To release, set
`MINI_VERSION` in `mtg_esp_mini/version.h`, commit and push, then run
**Actions → Release → Run workflow** on `main`. It builds the firmware,
tags `vX.Y.Z`, makes the GitHub Release and updates the Pages site
(`latest.json`, the files, the installer). Pushing a `vX.Y.Z` tag also
works, but Pages may refuse to publish from a tag. First time only: under
**Settings → Pages**, set Source to **GitHub Actions**. To build locally:
`arduino-cli compile --fqbn esp32:esp32:esp32c3:CDCOnBoot=cdc mtg_esp_mini`
(ESP32 core 3.3.13).

## Android app

An Android phone can host the game instead of a board, or join a game that a
board or another phone is hosting: see
[android/README.md](android/README.md).

## 7" table display (optional)

An Elecrow CrowPanel 7" can show the whole table's life totals while the
game runs on a board or an Android phone: see
[table7/README.md](table7/README.md).

## License

GPL-3.0. This repo includes code and text from MTG-ESP / knobby (the phone
page and the Planechase card summaries), which use the same license.
