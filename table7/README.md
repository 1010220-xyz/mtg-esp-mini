# 7" table display (optional)

Turns an Elecrow CrowPanel 7" (DIS08070H) into a screen for the middle of
the table. The game still runs on a C3 board or an Android phone, and
players still use their phones; the display joins the same Wi-Fi and shows
everyone's life. It only shows the game, it can't change it. Hosts from
0.1.17 work as they are.

It shows, for up to 10 players: life, name, commander, the most commander
damage taken from one commander, poison and other counters, monarch,
initiative, Undercity room, who is out or won, whose turn it is, and the
turn and game clocks. Seats and table ends follow the phone page. With no
timer running, the middle strip shows how phones can join.

## Install

This replaces what's on the display, including MTG-ESP and its saved
settings. To go back, flash MTG-ESP's own `-full.bin` for the 7".

1. GitHub > Actions > **Build 7-inch Table Display** > Run workflow, then
   download and unzip the artifact.
2. Plug the display in by USB and flash `mtg-table7-vX-full.bin` at 0x0, for
   example with <https://web.esphome.io>.

Later versions: flash `-app.bin` at 0x10000 to keep its Wi-Fi settings.
There's no update over Wi-Fi for the display yet.

## Connecting

| The game runs on | What to do |
|---|---|
| A C3 board, using its own hotspot | Nothing, if its hotspot password is still `mini1234`: the display finds it. It uses one of the hotspot's 10 places. |
| A C3 board or phone on the house Wi-Fi | Wi-Fi setup: choose the house Wi-Fi. |
| An Android phone's hotspot | Wi-Fi setup: enter the hotspot's name and password from the app. Android may change them; then enter them again. |

**Wi-Fi setup**: tap the button on the display, join its hotspot
`MTG-Table-XXXX` (password `mini1234`) with a phone, and fill in the page.
Finding the game can take about 20 seconds the first time. With more than
one game host on the same Wi-Fi, enter the game's address there too.

## The menu

Tap the table: turn the picture round, text facing each player or all one
way, brightness, Wi-Fi setup, and Game A or B when two games are on.

## For developers

- `table.cpp/.h`: reads `/state` and draws. No Arduino code: `test/test_table.py`
  runs it on a PC with real games and compares the seats with the phone
  page. `python3 test/test_table.py --keep DIR` saves pictures (.ppm).
- `display.cpp`: screen, touch, Wi-Fi, finding the game, menu, setup page.
- `panel.h`: the CrowPanel's pins and start-up, from MTG-ESP.
- `font_data.h`: made by `tools/make_table_font.py`. Letters outside European
  Latin (and emoji) show as "?".
- If the page's seat layout (`LY`) or `/state` changes, run the test.
