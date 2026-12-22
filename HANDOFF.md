# HANDOFF: MTG-ESP Mini

Read this first in a new chat. Then README.md, then check `git log` for
anything newer than this file.

## What this is

**The main MTG-ESP project (the user's decision, 2026-12-21).** One game and
one phone page, hosted by either of two things:
- an **ESP32-C3 SuperMini board** (`mtg_esp_mini/`), or
- an **Android phone** running the app (`android/`, read its README.md).

Both use the same game.cpp, api.cpp, planes.c and page.h, so check a change
to any of those for both. The CrowPanel / Miner version (MTG_knobby) is
now secondary and **stays as it is** (the user's decision, 2026-12-22):
nothing from here goes into it.

Optional extra: `table7/`, firmware that makes the CrowPanel 7" a table
display for a game hosted here. It's in this repo, not in MTG_knobby.

Screenless MTG life counter (commander, 1 to 10 players) for the ESP32-C3
SuperMini. The board runs a Wi-Fi hotspot, can also join home Wi-Fi, and
serves the MTG-ESP phone page; every player uses their own phone. The game
rules are ported from MTG-ESP's `knobby/src` (game.c, timer.c, stats.c,
rename.c, damage_log.c, planechase.c), and the JSON matches
`knobby_web.cpp`, so the page started as MTG-ESP's page (changes listed
at the top of `page.h`). Separate repo from MTG_knobby:
https://github.com/1010220-xyz/mtg-esp-mini, branch `main`.

## How we work (the user's rules)

- Branch `main`. One version for the board and the app, in
  `mtg_esp_mini/version.h` (`MINI_VERSION`).
- If the claude.ai Project's instructions still describe MTG_knobby
  (crowpanel-1.46) as the main repo, they're out of date: this one is.
- Ask before building or compiling firmware. Code changes and the PC tests
  in `test/` are fine without asking.
- The user builds with GitHub Actions, flashes, and sends serial logs from
  web.esphome.io. Opening the log there resets the board.
- Commit locally; push only when the user asks.
- Plain language: the user isn't a firmware developer.
- Keep compiled libraries and build caches (the workflows cache the core
  and its compiled objects).
- Claude may push, start a test build or run Release when the user asks for
  that one (`gh api -X POST .../actions/workflows/release.yml/dispatches -f ref=main`).
- Before pushing (and before writing version info in this file), check
  GitHub for the latest release and tags, since the user builds and
  releases outside the chat: `gh api repos/1010220-xyz/mtg-esp-mini/releases/latest`
  and `gh api repos/1010220-xyz/mtg-esp-mini/tags` (`gh release list`
  doesn't work from the cloud workspace). If `MINI_VERSION` is already
  released or tagged, bump it to the next number and move the new
  changes under that version here.
- Tests (the user's rule, 2026-12-22): run them a third time only if runs
  one and two both failed. If the third fails too, stop and ask the user
  whether to keep going. (`test_page.py` alone takes about 2.5 minutes.)
- Update this file with every version. Suggest a new chat when one gets
  long, and offer to update this file first.

## Versions

The last number counts up by one for every firmware build the user makes:
0.1.03, 0.1.04, 0.1.05, ... (two digits; the comparisons read them as
numbers, so 0.1.09 < 0.1.10 < 0.1.100). Before each push the user will
build or release from, bump `MINI_VERSION` and add a line below. A release
tag is the same number with a v (`v0.1.04`).

- 0.1.0: first build, flashed by USB. Hotspot, game setup and home Wi-Fi
  worked.
- 0.1.03: built, not released. Strongest access point on home Wi-Fi, BOOT
  logs on press, seating screen, seat 1 top left, board pulls updates
  from GitHub Releases, hotspot password `mini1234`.
- 0.1.04: **released** (Release run 47627107965, all green; assets
  `-update.bin` 1,310,992 bytes and `-full.bin`; Pages on). The user's
  board **updated itself to 0.1.04 over home Wi-Fi**, with no download on
  the phone: the board-pull update works. (Not recorded: whether it came
  from 0.1.0, which reads Pages `latest.json`, or 0.1.03, which reads the
  GitHub API. The 0.1.05 update settles the API path.) Adds "no release
  on GitHub yet" messages and the Release "Run workflow" button.
- 0.1.05: **released** (2026-12-06, by the user). Board results not in
  yet: see Next steps.
  - Moving a player takes everything with them (the user's call: as
    real-world as possible). Me tab: "Move to another seat" (seat map,
    this phone follows) and "I'm not this player" (the old "Change
    seat"). `swap_seats(a,b)` in game.cpp, request `/act?swap=a&with=b`;
    also used on the seating screen when moving a seated player.
  - Chip temperature on Setup → Device and in the BOOT status line.
  - Option on the /wifi page: hotspot off while on home Wi-Fi.
- 0.1.06: not released yet (current `main`). Phone page: no double-tap
  zoom (`touch-action:manipulation` on the page and its buttons; fast
  +1 taps zoomed in). Pinch zoom still works.
  Table tab: the small −/+ buttons are gone; each seat is split by its
  life number. Tap anywhere left of the number (full height) for −1,
  right of it for +1 (a quick flash shows which side), on the number
  for the seat's sheet. Faint − and + marks at the edges. (`tileTap` in
  page.h; the page test taps both sides and the middle.) The middle zone
  is a fixed width, a little wider than two digits (`.t .l` min-width
  2.3ch with tabular digits), so it doesn't shrink at 9 life or less;
  only 3+ characters (100, -10) widen it. Tested at 39 and 5 life.
- 0.1.07: **tagged** (v0.1.07, commit 200e44d; built by the user
  2026-12-07); board results not in yet. Includes the 0.1.06 table taps. **The saved game
  is reset once** (game save version 1 -> 2; settings, saved names and
  stats are kept; the user said there are no saved games to keep).
  - New counters: Rad (8), Speed (9, stops at 4).
  - Custom counters: up to 4 names the table picks (slots 10..13,
    `gs.custom_names`, kept across new games). "+ Custom counter" on a
    seat's sheet; rename/remove on the Game tab. Removing one clears it
    on every seat. Request `/act?cname=k&name=...` (empty name removes).
  - Undercity (initiative dungeon), per seat: room, completed count and
    ventures waiting for a choice. Taking the initiative (Game tab,
    or commander combat damage to the holder) ventures; so does starting
    a turn with it while the Turn Tracker runs. One way on: moves at
    once; a fork: waits, and the Me tab / sheet asks which room. After
    the Throne (counts as completed) the next venture starts again.
    "Back a room" undoes one room, "Skip" drops waiting ventures.
    Requests `/act?p=N&uc=venture|back|skip|<room 1..9>`. State JSON per
    player: `uc` room, `ud` completed, `up` waiting; top level `cn`.
    Moves with the player on "Move to another seat".
  - Card lookup (top of Tools): type a card name, Search opens
    `https://scryfall.com/search?q=<name>` in a new tab (a plain form
    with target=_blank, no board code; one match goes straight to the
    card with rulings). Needs internet on the phone (mobile data while on
    the hotspot, or home Wi-Fi). Not checked: whether a phone's sign-in
    pop-up window (the captive portal sheet) opens new tabs; in a normal
    browser it does.
  - Known gaps: "Undo pass" doesn't undo an upkeep venture, and life
    "Undo" doesn't give the initiative back (same as the monarch);
    use "Back a room".
- 0.1.08: **released** (v0.1.08, 2026-12-07, commit 0f59a0b); board
  results not in yet. **The saved game is reset once
  more** coming from 0.1.07 (game save version 2 -> 3).
  - Commander names: each seat can have a commander and (with Partner
    on) a partner card name, up to 39 bytes (`gs.cmdr[p][0/1]`). Set on
    the seat's sheet → Commander → Set/Change (its own screen, kind 'k',
    so polling doesn't wipe the typing). Shown underlined along the
    bottom of the seat on the Table tab and under the name on the Me
    card; tapping the name opens `scryfall.com/search?q=<name>` in a new
    tab. Only the name text is a link; the rest of the strip still does
    -1/+1. Narrow seats (6-8 players) wrap it to two small lines.
  - Stays with the player: new games, Move to another seat, Randomize
    seats. Cleared when someone else sits down (a different real name)
    or the seat is emptied (P1..P8); naming an empty seat keeps it, and
    so does changing only upper/lower case. Fixing a typo in a player's
    name does clear it (it counts as a different player).
  - Request `/act?p=N&ck=0|1&cmdr=<name>` (empty clears). State JSON per
    player: `cm` = [commander, partner].
  - Up to 10 players (`MAX_PLAYERS` 10). Seats 9 and 10 get Lime and
    Indigo (the next two palette colours); P10 counts as an empty seat
    (board and page). Layouts: 9 = 4 along the top, 1 down the right, 4
    along the bottom; 10 = 5 + 5. Life numbers are a bit smaller on seats
    under 90 px wide so the -/+ zones stay usable. A partner's
    commander-damage source is now seat + MAX_PLAYERS everywhere (was
    hard-coded +8 / &7 in swap_seats).
  - The hotspot still takes 8 phones (the user's call). With 9-10
    players Setup → New game warns, right under "Players" (only there:
    the user didn't want it on the Table). On home Wi-Fi it shows the
    network, address and .local name to give everyone instead (from
    /settings). Test host: `/_sethome?ip=X&ssid=Y`.
  - Game tab, Group life change: the −5/−1/+1/+5 buttons set one amount
    from −99 to +99 (shown +3 / −3), and a single "Submit" button applies
    it (was: amount 1-99 with Lose / Gain buttons). 0 does nothing.
    A "Who:" row picks who is doing it, so anyone can do it for another
    player: pick P3, "Opponents of P3", −3, Submit. Who (the user's
    rules): the last player picked, kept after Submit; when the turn
    passes (Turn Tracker running) it moves to whoever's turn it is (▶);
    with no turns it stays on the last pick, or this phone's seat (★) if
    none. The Me tab's "Drain / group" button picks this phone's seat.
    With nobody at all, only "Everyone" works. Page only (`GW`, `GWA` in
    draw(), `gWho()`, `gMode()`); the board's `grp=mode&p=who&d=` already
    took any seat.
  - Planechase moved from Tools to the Table tab, under Turn, and only
    shows when Setup → Game options → "Planechase (on the Table tab)" is
    On (off by default). Saved in settings as `cfg.planechase`, which took
    one of the spare bytes, so the settings size and version are
    unchanged (an old save reads 0 = off). `/act?opt=pc&v=0|1`, state
    `pce`. The page refreshes the plane every 5 s while it's showing.
  - Turn section (Table tab), the user's order: Pass turn, Undo pass,
    Next round / Start timer, Pause, Stop / Turn Tracker.
  - Saved game: 5,644 bytes (was 4,520 at 8 seats); /state for 10 seats
    about 2.8 KB.
  - Idea: remember a commander with each saved name (done in 0.1.13 as
    commander history, in its own key so nothing resets).
- 0.1.09: **released** (v0.1.09, commit 10a5602). Page and settings option only;
  saved games and settings are kept (no format change).
  - Odd player counts (3, 5, 7, 9): "Odd player sits" picks where the
    extra seat goes, to match the real table: Right end (as before), Left
    end, Top side (one more seat along the top) or Bottom side. On the
    seating screen (only with an odd count) and Setup → Game options.
    Seat 1 stays the top row's first seat, then clockwise, so turn order
    still goes round the table; switching only changes where each seat
    number is drawn, so players may need to move afterwards. Saved in
    settings as `cfg.odd_seat` (another spare byte; old saves read 0 =
    right end, settings size and version unchanged). `/act?opt=os&v=0..3`,
    state `odd`. Page: `LY(n)` builds the layout (`L` is still the even /
    right-end table); the turn strip now sits between a left-end seat and
    the right edge.
  - Results ask first: tapping Eliminated, Scooped or Won (Game tab →
    Results, or a seat's sheet) shows "Mark NAME as Won? (now: ...)";
    Cancel changes nothing. Tapping the result already set does nothing;
    Clear / None doesn't ask (it can be set again). Page only (`setRes`).
- 0.1.10: **released** (v0.1.10, commit 359f1a4). Name on home Wi-Fi, board
  code only (`mtg_esp_mini.ino`); saved data kept.
  - Default name is now `magic` (http://magic.local), was
    `mtg-mini-xxxx` from the chip ID. Hotspot name unchanged.
  - Settable on the /wifi page ("Name on home Wi-Fi"): letters, numbers,
    dashes, 1-23 characters, lowercased, spaces become dashes, empty =
    `magic`. Saved as its own key `host` (removed when it's the default),
    so the `wifi` settings format is unchanged. Holding BOOT 5 s resets it.
  - Auto fallback: if the name is taken on the network, the ESP32 mDNS
    library renames the board itself (`magic` -> `magic-2` -> `magic-3`;
    checked in espressif mdns `_mdns_mangle_name`). `host_now()` asks
    `mdns_hostname_get()` for the name really in use, so the /wifi page,
    Setup -> Device (`mdns` in /settings) and the log show it. Log line:
    `[mini] magic.local is taken by another device on this network: now
    http://magic-2.local` (checked every 2 s while on home Wi-Fi).
  - Not compiled yet: first build confirms `mdns_hostname_get` links
    with core 3.3.13.
- 0.1.11: not built yet (current `main`). Page and board code; saved games
  and settings are kept (no format change).
  - Setup → Player stats: "Reset player stats" (asks first; only shown
    when there are stats). Zeroes `cfg.stats` / `stats_count`. Results
    already marked in the current game stop counting (clearing them later
    takes nothing off, `stat_adjust` skips missing names); new results
    count. `stats_reset()`, `/act?statsreset=1`.
  - Setup → Saved names (new section): each saved name is a "Name ✎"
    button that opens a menu (`snSheet`):
    - Rename: the list entry keeps its place and colour; its stats move
      to the new name; seats with the old name take the new one (their
      result too, so changing it later adjusts the new name's stats;
      commander and colour stay). If the new name is already saved or has
      stats, the page asks to merge: one list entry (the higher one),
      stats added together. Only capitals changed = same entry. Refused:
      empty, P1..P10. `saved_name_rename()`, `/act?renname=OLD&to=NEW`.
    - Forget this name (asks): forgets it and its remembered colour.
    "Clear all saved names" (asks). Seats keep their names; a name is
    saved again when someone sits down with it. `saved_name_delete()`,
    `saved_names_clear()`, `/act?delname=NAME`, `/act?namesclear=1`.
  - Setup → Firmware updates: links "MTG-ESP Mini on GitHub" (the repo)
    and "Downloads (all versions)" (Releases), made from the board's
    `releases` address in /settings (`ghLinks`, `#ghl`), with a note that
    they need internet (not on the board's own hotspot). Page only.
  - Tested: `test_game.py` `stats_reset`, `saved_names_forget`,
    `saved_name_rename` (rename, merge a typo, capitals only, refusals;
    incl. after a restart); `test_page.py` Setup buttons (Cancel keeps, OK
    resets, forget one, clear all, seats keep names).
  - Table view per phone: each phone can show the Table tab from its
    player's side. Picking "This is me" (Me tab or a seat's sheet) asks
    "My side" or "Standard", except for an end seat (full-height seat at
    the left/right end with an odd count), which stays standard. "My side"
    turns the table round (180°) only when this phone's seat is on the top
    row; it follows the player after a seat move. Under the table:
    "Rotate table" toggles turned round / standard by hand, on any table,
    with a label (Standard view / Your side / Turned round). Saved on the
    phone only (`localStorage` `knobbyRot`: std / me / flip), so every
    phone can differ. Other seat maps (seating screen, Move to another
    seat) stay standard.
  - Code: `iAm`, `setRot`, `rotOn`, `rotTap`; `drawTable` mirrors each
    seat `[320-x-w, 120-y, w, h]` (end seats keep y=0), so taps, the turn
    strip and clockwise order still work.
  - Tested in `test/test_page.py` (question shown, My side / Standard,
    seats and strip in the right places, −1/+1 taps on a turned table,
    Rotate table both ways, bottom-row / end-seat / 1-player cases).

- 0.1.12: **tagged** (v0.1.12, commit c18a01c; built and flashed by the
  user). Board results: with two games (8 + 4 seats) and one phone,
  132 KB free, lowest 109 KB, "enough for updates straight from GitHub".
  Found on the board: turning on Game B left the phone on Game A, so
  Setup → New game (4 players) restarted game A, and game B was the copy
  of A's 8-seat setup: it looked like the running game had moved to B.
  Fixed in 0.1.13. **Two games on
  one board** (the user's goal: one board per house that can run two
  tables when the group splits). Saved game A and settings are kept (no
  format change; game B uses two new keys).
  - Setup → Two games → "Second game (Game B)" On/Off (off by default).
    On: game B starts fresh with game A's setup. Off asks first ("Game B
    ends"); phones on B go back to A. `/act?two=1|0`.
  - Each phone picks Game A / Game B at the top (header buttons, only
    while B is on), kept on the phone (`localStorage` `knobbyGame`).
    "This is me" is per game (`knobbyMe` for A, `knobbyMe1` for B).
    Page: `window.fetch` wrapper adds `g=1` to /state /act /chart /plane
    for B; `pickGame`, `setGame`, `gameB`. A `/state` answer for the
    other game (switched mid-request) is ignored.
  - Per game: everything in the game, plus setup and options (players,
    starting life, clock, Turn Tracker, out at 0, random first,
    Planechase, odd seat). Shared: saved names, stats (a result at
    either table counts), made colours. Renaming a saved name or
    deleting a colour fixes seats in both games.
  - Board: `games[2]`; `gs` is now a macro for the selected game (`gp`).
    `api_handle` selects the request's game (`g=1`, only if B is on) and
    goes back to A after, so saving and the BOOT line see A.
    `game_select()` swaps the per-game options in and out of `cfg`, so
    `cfg` keeps A's options and its saved format. B's options and the
    on/off flag: `game_opts_t`, key `optb` (16 bytes). State JSON: `g`
    (game answered), `two`, `npo` (the other game's player count, for
    the hotspot warning, which now counts both games).
  - Storage: the settings storage (nvs partition) is 20 KB and can't
    grow by an update (otadata must stay at 0xE000). Game A (5,644 bytes)
    needs room for a fresh copy each save, so game B is saved packed
    (`game_pack`/`game_unpack`, key `gameb`, max 1,536 bytes): zero runs
    squeezed, life log cut to the newest 64 entries (fewer if needed to
    fit). Measured: typical 6-player game 1,172 bytes; everything full
    (10 seats, long names and commanders, all counters, all commander
    damage, Planechase, full log) 1,496. After a power cut B's undo and
    chart go back 64 changes; in memory the log is full. `gameb` is
    removed when B is turned off. If B ever doesn't fit, the log says
    `[mini] game B not saved` and game A is unaffected.
  - Memory: about 13 KB more RAM (second game, shared pack work space).
    Check the BOOT line's free memory after the first build; updates
    want 64 KB free.
  - Setup → Device: "Check free memory" button. Shows free memory, the
    largest piece, the lowest since start, and whether that's enough for
    updates straight from GitHub (64 KB free and 36 KB in one piece, the
    `OTA_MIN_*` numbers in ota.cpp; else "updates will go through the
    phone"). Board: `/mem` in `handle_any` (.ino) answers
    `{"free","block","min"}` from `ESP.getFreeHeap()`,
    `getMaxAllocHeap()`, `getMinFreeHeap()`; the test host answers fixed
    numbers. Page: `memCheck`, `memHTML` (kept through the 5 s redraws).
    Test: `test_page.py` (`bbox()` now waits for a seat's box: on a busy
    PC it sometimes came back empty mid-redraw).
  - BOOT short press also logs `game B is on: N players`; start-up logs
    `game B is on: saved game restored` (or `new game`).
  - Hotspot now takes 10 phones (`AP_MAX_PHONES` 10, was 8; the
    ESP32-C3's maximum in ESP-IDF; the user's call). The Setup → New
    game warning (`APMAX` 10) shows only when the players of both games
    add up to more than 10 (one game alone can't: 10 seats max). It shows
    on and off home Wi-Fi; on home Wi-Fi it gives the house network and
    address instead. On the house Wi-Fi the board has no phone limit.
  - Addresses: `/game/A` and `/game/B` (any case) serve the page, which
    picks that game (`PG` in page.h) and remembers it on the phone; plain
    `/` opens the game this phone used last. While two games are on, the
    address follows the switch (`gUrl`, history.replaceState). /game/B
    with B off shows game A and changes the address to /game/A. Board:
    `handle_any` in the .ino; the page is in flash, so no extra RAM.
  - Tested: `test_game.py` two_games_off_by_default, two_games_are_separate,
    two_games_clocks_are_separate, two_games_survive_restart (via the
    real pack/unpack), two_games_off_and_on,
    two_games_share_names_stats_colours, game_b_save_fits_when_full;
    `test_page.py` switch shown only when on, taps go to B only, This is
    me per game, warning only over 10 in both games (and the home Wi-Fi
    address), /game/A, /game/b, plain /, /game/B while off, turned off
    elsewhere → back to A, turning off asks. Not compiled for the board yet.

- 0.1.13: **released** (v0.1.13, 2026-12-13). Saved settings, names, stats and
  games are kept (commander history is a new key).
  - Turning Game B on (Setup → Two games) now moves this phone to Game B
    and opens "Start Game B": Players (default 4) and Starting life, then
    "Next: seat players" starts game B with that and opens the seating
    screen (then the Table tab). Game A is never touched. Cancel, or
    tapping outside the sheet, turns Game B off again. (`gameB`, `BD`,
    `bSheet`, `bStart`, `bCancel`; the sheet is kind 'b'.) The hotspot
    warning shows there too.
  - While two games are on, Setup's section reads "New game — Game A/B"
    and its confirm says which game.
  - Tested: `test_page.py` (Cancel turns B off and A is untouched; on →
    phone on B, players picked, seating screen, A's lives and names
    unchanged; "New game — Game B" label).
  - **Commander history** (the user's ask: "the different commanders a
    player has used in the past stored as an option for that player").
    The Commander screen (seat's sheet → Commander → Set/Change) shows
    "Played before" for that player: their past commanders, newest first.
    Tapping one puts it in the commander box; with Partner on, the next
    tap fills the partner box (tapping into a box picks which box the
    next tap fills). Save as before. Each has a ✕ to forget it (asks).
    Empty seats (P1..P10) show none.
    - Remembered when a commander is saved for a named seat, or when a
      named player sits at a seat that already has one typed in. Kept by
      player name, capitals don't matter (latest capitals shown); shared
      by both games. Up to 16 players (newest first) and 4 commanders
      each (the 5th drops the oldest); partners are kept as separate
      names. A commander used again moves to the top.
    - Follows Setup → Saved names: Rename moves it (a merge puts both
      lists together, the more recent name's first, no doubles); Forget
      this name and Clear all saved names forget it too. Reset player
      stats leaves it.
    - Board: `cmdh[]` in game.cpp (`cmdh_remember`, `cmdh_forget_card`,
      `cmdh_forget`, `cmdh_clear`, `cmdh_rename`, `cmdh_pack`/`cmdh_load`),
      about 3 KB of RAM. `/lists` has `cmdh`: [[player, newest, ...], ...].
      `/act?chdel=<player>&card=<card>` forgets one.
    - Saving: its own NVS key `cmdh`, so `cfg` and `game` are unchanged
      (nothing resets). Capped at `CMDH_SAVE_MAX` 512 bytes, because the
      20 KB storage is nearly full (game A 5,644 + a second copy while
      saving, cfg 1,288, game B up to 1,536). If it doesn't all fit,
      everyone's newest commander is kept first, then everyone's second,
      and so on. Measured: 6 players x 3 commanders all fit; 8 x 3 keeps
      3,3,3,3,2,2,2,2; 10 x 3 keeps 2 each; worst case (16 players, long
      names) 500 bytes, everyone keeps at least 2. Until a restart the
      full list is offered. Log line if a save fails: `[mini] commander
      history not saved`.
    - More room would need game A saved packed like game B (cuts its
      saved life log to 64 entries after a power cut); not done.
    - Tested: `test_game.py` commander_history, commander_history_follows_names,
      commander_history_save_is_small (incl. restarts); `test_page.py`
      Played before (shown, tap fills, partner second tap, tapped box,
      forget asks / Cancel keeps, typed text kept, none for an empty
      seat).

- 0.1.14: **tagged** (v0.1.14, commit 86af20c). Saved
  settings, names, stats and games are kept (no format change: two spare
  bytes used).
  - **Add a player mid-game** (the user's ask: "add a player mid game and
    select which spot to insert the new player"). Game tab → Players →
    "+ Add a player" (also Setup → Seats; "Table full" at 10). Sheet (kind
    'a', `addSheet`, `AP`): a picture of the table with one more seat; tap
    where the new player sits (starts at the end). Shows "Turn order: after
    X, before Y", the Table ends rows for the new count, the hotspot
    warning, a name box (optional, with saved names not at the table),
    life (starting life, −5/−1/+1/+5), "Add player at seat N". A name
    already at the table is refused.
    - Board: `insert_seat(pos, life)` in game.cpp: a fresh seat goes in at
      the end, then moves down with `swap_seats` one step at a time, so
      everyone after it moves one seat along with everything (life,
      counters, commander damage both ways, monarch, initiative, whose
      turn, round start, the life log and undo, pass undo). The new seat
      gets a seat colour nobody else has. `/act?addseat=SEAT&life=L&name=N`
      (name and life optional; SEAT past the end = at the end). Works in
      game B; the player count is saved like a new game's.
    - "This is me" now follows the player by name (`meFollow` in draw(),
      localStorage `knobbyMe`+`N` / `knobbyMe1N`): when someone else adds
      a player before you, or swaps into your seat, your phone moves with
      you. (Before, another phone's move left you on the wrong seat.) An
      empty seat (P1..P10) can't be followed.
  - **Table ends for any player count** (the user's ask: "on any number
    of players you can either use the end of the table or not"). Replaces
    "Odd player sits". Rows "Table ends": No ends / Left end / Right end /
    Both ends (3+ players; Both from 4), and "Extra seat": Top side /
    Bottom side when the long sides are uneven. On Setup → Game options,
    the seating screen and the Add a player sheet.
    - Saved per game and per parity: odd counts in `cfg.odd_seat` (0..3 as
      before, new 4/5 = both ends + extra top/bottom), even counts in
      `cfg.even_seat` (was `spare[0]`; 0 no ends (the default, as before),
      1 both, 2/3 right end + top/bottom, 4/5 left end + top/bottom). Game
      B: `game_opts_t.even_seat` (was `spare[0]`). `SEAT_CHOICES` 6;
      out-of-range saved values read 0. `/act?opt=os|es&v=0..5`, state
      `odd`, `even`.
    - Page: `seatOpt`, `seatCode`, `tableRow`, `seatSet`; `LY(n)` keeps the
      old tables exactly (`L`, left-end mirror, top/bottom rows) and builds
      the new ones: end seats full height, `E = min(120, 320/(widest side +
      ends))`. An end is only used when both long sides still get a seat.
      The turn strip already sat between the two end seats.
  - Tested: `test_game.py` even_seat_option, add_player_mid_game (turn,
    monarch, commander damage, poison, team, colours, undo, passing round,
    empty seats at the front/end, restart, full at 10), add_player_game_b;
    `test_page.py` every table-ends code for 2-10 players (fills the
    table, no overlaps, clockwise, ends and extra seat where asked, old
    tables unchanged), 6 players with both ends on the Table (strip between
    the ends), right end + bottom, the Add a player sheet (picture, turn
    order, table ends in the preview, name, life, seat 3, this phone
    follows Dee, another phone's insert, name refused, Table full).

- 0.1.15: app **built** with Actions (run 50950210305) and running on the
  user's phone, hosting on Wi-Fi. **Android app** (`android/`, read its README.md):
  an Android phone hosts the game in place of a board; everyone else joins
  by browser. The user chose adapting this code over a rewrite.
  - Shares game.cpp, api.cpp, planes.c and page.h with the board. The
    board's own behaviour is unchanged; page.h only gained `window.APP`
    checks (header link "Join", Setup → Host phone, no firmware section,
    own hotspot warning).
  - Port 8080 (Android doesn't allow 80), next free one if taken. No
    `magic.local` name: players scan the code on `/join`.
  - Saves to files in the app: cfg, optb, game, gameb (full size, not
    packed), cmdh, 0.5 s after a change.
  - First time hosting: asks once to be left out of battery saving
    (`askBattery` in MainActivity.java). Google Play restricts that
    permission, so revisit it before any store release.
  - Tested on a PC: `test/test_app.py` (saving, restart, sudden kill,
    damaged files, 12 phones at once, QR codes read back, page in app
    mode), all game and page tests. The Java was type-checked against
    Android 15's class list.
  - Android build tools can't be downloaded in the cloud workspace: build
    with Actions → Build Android app.
  - iPhone as host: not started. It would have to stay on screen; GPL and
    the App Store is an open question.

- 0.1.16: **released** (v0.1.16, commit 738dc39, Release run 50968649133:
  first release with the `.apk`). Installed on the user's Android phone:
  landscape looks better there and on phones that joined. The back
  button works as meant there (user, 2026-12-21; see below). Not reported
  yet: a board on 0.1.16, hotspot hosting, a long screen lock.
  **Phone on its side** (the user: tiles not sized
  right, too much at the top). Board and app page.
  - Landscape phones (`LAND`, same test in the CSS): title row and tabs
    share one slim row (title hidden), and the table fills all the height
    under it. Turn buttons are below, by scrolling. Portrait unchanged.
  - App: the grey bar with the address, Join codes and Stop is gone, in
    portrait too. "Join" and "Stop hosting" are at the top of the page
    (Stop only on the host: user agent `MTGESPHost`, link `mtgesp://stop`,
    the app asks first). The address is on Join and Setup. A yellow line
    shows only for "Waiting for a network" or a hotspot problem.
  - **Tap totals** (the user's ask): while you tap life up or down, a small
    pill under the number adds up that group of taps ("−7"), and goes away
    2.5 s after the last tap (`TGMS`, `tgAdd`, `tgEl` in page.h). On the
    Table, the Me card and the seat's sheet. Each seat has its own; only
    the phone doing the tapping sees it. Not for commander damage, group
    changes or undo. Page only.
  - After fast taps the life number could lag up to a second (a refresh
    asked for while another was on its way was dropped): `load(1)` asks
    again.
  - **Thin seats** (under 110 px wide: 7+ players, phone upright; the
    user: area too small): the shaded name strip and the shaded middle of
    the number (`.mid`, the user's ask) open the seat's sheet;
    all the rest is -1 (left half) / +1 (right half). The table is also
    taller with 7+ players. (0.1.17 made this the same on every seat.)
  - **App back button** (confirmed on the user's phone): from the join
    codes it goes to the table. It's one way: from the table, back does
    not return to the join codes (the user is fine with that; use "Join"
    at the top). On the table the first press stays there and shows "Press
    back again to leave. Hosting keeps running."; a second press within 2 s
    leaves the app, still hosting. It also closes an open window, and
    goes to the table from the other tabs. `appBack()` in page.h,
    `onBackPressed` in MainActivity.java.
  - **Releases include the Android app** (the user's ask): release.yml
    also runs build-android.yml and attaches `mtg-esp-mini-v<ver>.apk`; it's
    on the Pages site too, and Setup → Host phone links to the latest
    release. Boards aren't affected: they take only `-update.bin`. If the
    app build fails there's no release (and no tag): fix and run again.
    No permanent signing key yet: updating the app means uninstalling it.
  - Commander name screen: it redrew itself just after opening, which
    could drop the keyboard and lose a quick Enter (and failed GitHub's
    page test now and then). Now it redraws only when the list changed.
  - Tested: `test_page.py` (landscape, 2-10 players; tap totals; thin
    seats; appBack), `test_app.py`.

- 0.1.17: **released** (v0.1.17, commit 705c3e7, Release run 50974850852).
  App signed with a throwaway key. Not reported yet: how it runs on a phone
  or a board. **Same shaded tap areas on every seat** (the
  user's ask for landscape; done on all seats so there's one rule). Page
  only.
  - The shaded name strip and the shaded box behind the whole life number
    (`.mid`, was smaller than the number) open the seat's sheet. Anywhere
    else: left half -1, right half +1. Before, wide seats had no shading
    and the number's whole column opened the sheet.
  - The box covers only the number (a bit wider with one digit), on every
    seat (the user's ask). On thin seats (`.th`, under 110 px) the -/+ marks
    are smaller and at the edges, so the box never covers them.
  - Name strip height is `--nh`: 34 px, 26 px in landscape; the same
    numbers are in `drawTable` (`fs`).
  - Tested: `test_page.py` (box covers the number and clears the name for
    2-10 players in landscape; taps just inside and outside it).

- 0.1.18: **released** (v0.1.18, 2026-12-22). Page only, for boards and the app;
  saved data kept.
  - **Commanders are picked from Scryfall** (the user's ask: "select the
    commander name from scryfall before saving"). On the Commander screen,
    typing 3+ letters lists cards that can be a commander, plus Backgrounds
    (`(is:commander or t:background) name:"word"...`, names starting with
    the typing first, then most played). Save refuses text that wasn't
    picked; a name typed in full counts, with Scryfall's spelling. "Played
    before" and the name already set count as picked.
  - The phone asks api.scryfall.com itself; the board isn't involved. A phone
    with no internet (hotspot without mobile data) gets "Can't reach
    Scryfall", Try again and "Use as typed". "Not listed? Use as typed"
    asks first (house-rule or custom cards).
  - Scryfall's limits: one search at a time, 0.6 s apart, answers kept while
    the page is open, 30 s pause after a 429.
  - Two-faced cards save the front name. Names over 39 bytes are cut after a
    whole word (the save format has no room for more).
  - Code: `cmType`, `cmAsk`, `cmFind`, `cmSet`, `cmDraw`, `cmdrSave` in page.h.
  - Tested with a stand-in for Scryfall (the workspace can't reach it):
    `test_page.py`. **Not tried against the real Scryfall yet.**
  - Tests: boxes measured mid-redraw now wait (`bbox`), which caused the
    failed run on 578a96a.

- 0.1.19: tagged v0.1.19 2026-12-22; the user updated one board to it. Page only, for boards and the app; saved data kept.
  - **Card lookup shows matches** (Tools; the user's ask: like the commander
    box, "top 4-6 options and finally just the option to search the term").
    3+ letters list up to six cards of any kind: the exact name first, then
    names starting with the typing, then most played. A tap opens that
    card's Scryfall page. Always last: `Search Scryfall for "..."`, also
    with no match or no internet. Enter / Search still search the text.
  - Same search queue, limits and 30 s pause as the commander box
    (`cmAsk(q,1)`); its answers are kept apart. Code: `clType`, `clFind`,
    `clDraw`, `clSame` in page.h.
  - Tested with the stand-in for Scryfall in `test_page.py`. **Works against the
    real Scryfall** (the user, on a 0.1.19 board, 2026-12-22).

- 0.1.20: **released** 2026-12-22 (`-update.bin` 1,386,976 bytes, slot 1,966,080); on a board and the app, see Next steps. For boards and the app; saved data kept.
  - **Planechase: "Full card on Scryfall"** under each plane or phenomenon
    (the user's ask). planes.c has the printed names but only summaries of
    the rules, so the link opens the printed card in a new tab. Needs
    internet on the phone. Code: `PSF` in page.h; it searches
    `!"<name>" s:opca include:extras` (the Planechase Anthology planes set).
  - **Planechase: "How to play"** (the user's ask): a fold-out at the top of
    the section, `#pchow` in page.h, outside `#pc` so the 5 s refresh
    doesn't close it.
  - **Full screen** at the top of the page (the user's ask: hide the address
    bar). Android and iPad: a tap switches it; the browser may leave full
    screen when a question or another tab opens, so tap again. iPhones don't
    allow it, so the tap explains Share > Add to Home Screen. Hidden in the
    app's own screen and when opened from a home screen icon. Code: `fsTap`,
    `fsDraw` in page.h.
  - **New icon** (the user picked it): a five-color ring around 40 on a fan of
    cards. Our own drawing: Wizards' fan policy doesn't allow their logos.
    `tools/make_icon.py` makes `icon.h` (served at `/icon.png` by the board
    and the app) and the Android app's icon, from one drawing.
  - The board's `/icon.png` answer works (iPhone home screen icon).
  - Link checked in `test_page.py` with a stand-in. **Not tried against the
    real Scryfall yet.**

- 0.1.21: **released** 2026-12-22 (`-update.bin` 1,392,704 bytes, slot 1,966,080); phone results not in yet. Page and game.cpp, for boards and the app; saved data kept.
  - **Planechase: Real die** (the user's ask): pick it, then tap Blank, Chaos
    or Planeswalk. Same effects and rising cost as a roll in the app
    (`/act?plane=die&c=0|1|2` in game.cpp). Each phone remembers its choice
    (`knobbyDie`).
  - **Cards open over the game** (the user's pick: option 1 of two; a new tab
    dropped Android out of full screen): picture, text, Turn picture, and an
    "Open on Scryfall" link. Used by Card lookup, commander names and
    Planechase ("Show full card"). "Search Scryfall for ..." still opens a tab.
  - Uses the same search queue, limits and pause (`cmAsk`; all=2 = a whole
    search). Cards a search already found aren't asked for again. Pictures
    load only from Scryfall's own addresses. Commander names saved cut short
    or typed by hand: exact card first, else one that starts that way.
  - Planes: upright pictures are turned a quarter. **Right way up with
    Scryfall's real pictures** (the user, 2026-12-22).
  - Code: `cvA`, `cvTap`, `cvCard`, `cvFind`, `cvOpen`, `cvPic` in page.h,
    window `#cdv` (`#cv` is the life chart). Android's back button closes it.
  - Not done (the user chose only option 1): going back to full screen by
    itself after a question popup.
  - Tested with a stand-in for Scryfall in `test_page.py`.

- 0.1.22: pushed to `main` 2026-12-22 (ad57d67). Android test build made (run 51047346121,
  green) and the Tests run passed; no firmware build and **not released** yet. Page and Android app; saved data kept.
  - **The app can join a game** (the user's ask) hosted by a board or another
    phone: start screen > Join a game lists the games on the network, or type
    the address. `GameFinder.java` finds them (last game's address, the
    router, then the whole /24; ports 8080 and 80; `/settings`).
  - The page goes through `Relay.java` on 127.0.0.1, which connects over the
    game's own network. Android otherwise sends everything over mobile data
    when the Wi-Fi has no internet (a board's hotspot). It also avoids allowing
    plain http to other addresses. Each game keeps its own port, so "This is
    me" is remembered per game.
  - The page sees `MTGESPJoin` in the browser name: Leave at the top, no Full
    screen link. Older hosts' pages don't have Leave (the user couldn't find it,
    2026-12-22), so the app now adds it to any page without one and hides Full
    screen (`LEAVE` in MainActivity.java, `onPageFinished`). Added after test
    build 51047346121: **needs a new test build.** The script was tried in
    Chrome on the 0.1.12, 0.1.17, 0.1.21 and current pages; the Java isn't
    compiled yet.
  - **Scan the host's code** (the user's ask): `ScanView.java` (Android's older
    camera interface), `JoinCode.java` (ZXing core 3.5.3, from Maven when the
    app is built; the app only, nothing in the board's firmware). An address
    code opens the game. A Wi-Fi code joins the host's hotspot for this app
    only (WifiNetworkSpecifier, Android 10+), then joins the game found on it;
    Leave lets go of that Wi-Fi. If that hotspot drops, Android may not rejoin
    it by itself: leave and scan again. Boards show no codes; a printed Wi-Fi
    code (`WIFI:T:WPA;S:MTG-Mini-XXXX;P:mini1234;;`) would work.
  - `test_app.py` downloads ZXing's jar from Maven Central; that's blocked in
    the cloud workspace: build it from github.com/zxing/zxing (tag
    zxing-3.5.3, core/) and set `ZXING_JAR`.
  - In a joined board's Setup, sending an update file from the phone doesn't
    work (the app has no file picker); the board downloading it itself does.
  - Card lookup: clear button in the search box. "Turn picture" is now
    "Rotate card".
  - Tested on a PC: finding, the relay, host lost and back (`join` in
    `test_app.py`, with `test/JoinHost.java`). **The Android screens and
    network picking (MainActivity.java), the camera (ScanView.java) and joining
    a hotspot from its code compile. Joining a board's game works on the
    user's phone (2026-12-22); the camera and hotspot codes aren't tried yet.**
  - One seat-tap check in `test_page.py` (7 players) failed once and passed on
    the rerun: it waits only 250 ms per tap.

## 7" table display (table7/)

**0.1.0: written, never compiled or run on the board** (2026-12-22). Read
table7/README.md. Its version (`TABLE7_VERSION`) counts separately.
- Reads `/state` once a second like a phone and draws it. Read-only on
  purpose. No change to the board, the app or page.h, so no new
  `MINI_VERSION`; works with hosts from 0.1.17.
- Finds the game: last address, gateway (a host's own hotspot), magic.local,
  then every address on its network (8080 and 80). Joins the saved Wi-Fi,
  then the strongest `MTG-Mini-` hotspot with the default password.
- Built with Actions > Build 7-inch Table Display; not in Release. Its files
  must never end in `-update.bin` (C3 boards would install them).
- Same flash layout as MTG-ESP cp52 on the 7". Storage name `mtgtable`.
- Tested on a PC: `test/test_table.py` (seats equal to the phone page's for
  all 60 tables, broken answers, only changed seats redrawn, 1-10 players,
  Game B). `display.cpp` and `panel.h` were only checked for typos against
  stand-in headers.
- First build: watch for compile errors in display.cpp / panel.h. On the
  board: colours right (red/blue not swapped), touch, picture steady while
  Wi-Fi is busy, finds a C3 hotspot by itself, finds the Android app on
  house Wi-Fi, comes back after the host restarts, Wi-Fi setup page.
- Ideas: updates over Wi-Fi, a QR code to join.

## Next steps

**Now (2026-12-22): try the 0.1.22 test app, fix what comes up, then Release
0.1.22** (the user runs Actions > Release, or asks Claude to). The board only
gets small page changes from it.

A. 0.1.22 test app: **joining a board's game works** (the user, 2026-12-22;
   not said whether on home Wi-Fi or the board's hotspot). Still to check,
   Join a game with:
   1. a board on home Wi-Fi: listed, and how long the search takes;
   2. a board's hotspot with mobile data on: the game and card lookup work
      (waiting: the user wasn't near the board on 2026-12-22);
   3. another phone hosting on Wi-Fi: from the list, and Scan the host's code;
   4. another phone hosting on its hotspot: scan the Wi-Fi code, tap Connect.
   Then: Leave shows at the top on a board older than 0.1.22 (new test build);
   Leave and join again (still "This is me"); unplug the board (a
   yellow line shows; the game comes back by itself); the camera picture is
   upright and not stretched, also with the phone on its side.
B. 0.1.21 (released), with internet. Plane pictures are the right way up and
   Planechase > Real die works (the user, 2026-12-22). Still to check:
   tap a card in Tools > Card lookup, a commander's name, and Planechase >
   Show full card. Each opens over the game and full screen stays on.
C. Offered, not decided: printed Wi-Fi code stickers for boards; going back to
   full screen by itself after a question popup; a file picker in the app.
Confirmed on 0.1.20 (board, Android, iPhone): Full screen on Android, the
   iPhone home screen icon with no address bar, Planechase card links.

00000. Card lookup works on a 0.1.19 board (2026-12-22). Still to check
   against the real Scryfall: card lookup in the Android app (opens the
   phone's browser), and the 0.1.18 commander box: type, pick, Save.
0001. Offer the permanent signing key for the app (android/README.md). The
   user put it off on 2026-12-21. Until then every app update means
   uninstalling it, which erases its saves.
0000. Android app, still to check on phones: hosting on the hotspot with an iPhone and an Android joining;
   lock the host for 10 minutes while others play; stop and start again
   (game comes back); how many phones the hotspot takes.
000. Build 0.1.14: Game → + Add a player mid-game at seat 2 or 3: lives,
   commander damage and whose turn stay with each player; phones that
   picked "This is me" stay on their player. Setup → Table ends → Both
   ends with 6 players. Unplug and plug back in: the 7th player and the
   table ends come back.
00. Build 0.1.13: turn on Two games with a game running in A: the phone
   should move to Game B and ask for players, then seats; Game A keeps
   its game. Commander history: set commanders for a few named players,
   unplug and plug back in, open Commander on their seat: "Played
   before" lists them; no `commander history not saved` or `game B not
   saved` lines in the log, with two games on. Then the 0.1.12 checks below.
   Earlier: build 0.1.12 (two games). Check: BOOT line free memory (was it
   much lower than 0.1.11?); Setup → Two games on; phones switch Game
   A / Game B; play both; unplug the board and plug back in: both games
   come back (log `game B is on: saved game restored`), and no `game B not
   saved` lines. Then turn B off.
0. Build 0.1.10 (name on home Wi-Fi). Try: the log after joining home
   Wi-Fi says `http://magic.local`; open it. Set the name to `magic-2` on
   the Wi-Fi page and open http://magic-2.local after the restart. With
   two boards on home Wi-Fi both left at `magic`, the second one logs
   `magic.local is taken ... now http://magic-2.local` and its Wi-Fi page
   shows that name.
   Earlier (0.1.09, released): build 0.1.09 (adds the odd-seat choice and
   result warnings; game.h/api.cpp/page.h changed). Coming from 0.1.07 or
   earlier, first boot logs `no saved game: new game` once (0.1.08
   changed the save layout). Try: with 5 players, Seat players → Odd player sits → Left end / Top
   side; tap Won on a player and Cancel. Also Rad/Speed, a custom counter, take the initiative and
   walk the Undercity to the Throne, set a commander and tap its name on
   the Table tab. Try 9-10 players: the warning, then home Wi-Fi with
   phones on the house network.
1. (done) v0.1.05 released, so its board code compiled.
2. The board (0.1.04) updates to 0.1.05 with Check for updates. This uses
   the GitHub API path: look for `[ota] latest release 0.1.05 (running
   0.1.04), N bytes, slot 1966080`, then `[ota] new version confirmed`
   about a minute after the restart (rollback works).
3. Check on the board:
   - Hotspot-off option: tick it, save; a minute after joining home Wi-Fi
     the log says `hotspot off (on home Wi-Fi: http://...)` and the page
     still loads from the home address. Router off: `hotspot back on
     (home Wi-Fi not connected)`. Short BOOT press: hotspot back for 10
     minutes. Does home Wi-Fi stay connected when the mode switches
     between AP+STA and STA?
   - Temperature shows on Setup → Device and in the BOOT line; is it
     sensible (roughly 40 to 60 °C)?
   - Move a player mid-game: life, counters and damage go with them.
   - Does the home Wi-Fi join pick the strong access point every time
     (log line shows channel, signal, access point)?
4. If the temperature turns out high: running the CPU at 80 MHz instead of
   160 (`setCpuFrequencyMhz(80)`) was offered as a next step.

## Done and tested

On the PC (`test/build.sh` builds `test/mini-host` from the real game and
API code, with address/undefined-behaviour checks):
- `test/test_game.py`: 47 rule tests (0.1.14 added 3: table ends option, add a player, add in game B) (0.1.13 added 3 commander history tests) (0.1.12 added 7 two-game tests: separate games, clocks,
  restart with game B's packed save, off/on, shared names/stats/colours,
  a full game B still fits; 0.1.07 added rad/speed, custom
  counters, Undercity path, Undercity steal/upkeep/move; 0.1.08
  commander names and commander names with Randomize seats; ten_players;
  odd_seat_option). Life, group changes and teams,
  commander and partner damage, counters, elimination (0 life, 21
  commander, 10 poison) and bring-back undo, undo, results and stats,
  names and colours, Turn Tracker and timers, random first player,
  shuffle, seat swap (3 tests: everything moves and renumbers, empty
  seats, bring back after a move), life chart, reboot, dice, Planechase,
  version compare.
- `test/test_page.py`: headless Chrome at 390x844, every tab, no JS
  errors; Planechase (off by default, the Setup option shows it under Turn
  on the Table only, kept over a reboot, not on Tools); group life change (amount below 0, Submit, stops at −99, 0 does
  nothing); Turn button order; 9-10 players (Setup warning, none on the
  Table, home Wi-Fi address on Setup,
  P10 empty on the seating screen, 10 seats drawn); commander name (set, shown on the tile, tap opens Scryfall without
  changing life or opening the sheet, the strip beside it still takes
  -1); card lookup (empty does nothing, Enter opens the Scryfall
  search in a new tab, matches while typing, the plain search last, no match,
  no internet, Scryfall faked); Rad/Speed rows, adding a custom counter, Undercity from the
  Game tab, the sheet and the Me tab's room choice; seating screen (add, seat, move, swap, clear); Me tab move;
  seat order 1 top left then clockwise for 1 to 10 players; every odd-seat
  choice for 3/5/7/9 (no overlaps, fills the table, clockwise), Left end
  and Top side on the Table with the turn strip beside the end seat;
  results ask first (Cancel keeps it, OK sets it, same result asks nothing); table view per
  phone (My side / Standard question, Rotate table, taps on a turned table);
  Setup reset player stats and saved names (rename with the seat following,
  empty-seat name refused, forget one, clear all); GitHub links on Setup; every update
  path with GitHub and the board faked (board pull, too big, low memory,
  phone download, no release yet, file picker). Fake board answers via
  `test/serve.py` `/_otacheck?<json>`.
- The **Tests** workflow runs both on every push.

On the board (0.1.0 to 0.1.04): compiles with no warnings; serial log
works over USB (CDC on boot); phones join the hotspot and play; home Wi-Fi
works with the hotspot on; the board updated itself over the air.
Not checked yet: whether the sign-in page opens by itself, 4 to 8 phones
at once, unplugging right after a change (the game saves 2 s after it).

## How it works

Two games (from 0.1.12): `games[2]` in game.cpp, `gs` = the selected one;
each request picks its game with `g=1` (page adds it), A is selected
otherwise; per-game options swap in and out of `cfg`; B's options in key
`optb`, B's game packed in key `gameb` (<= 1,536 bytes; the 20 KB nvs
partition can't fit a second full game). Turning B on goes through the
"Start Game B" sheet (0.1.13). Details under versions 0.1.12 and 0.1.13.

Files:
```
mtg_esp_mini/mtg_esp_mini.ino   board only: Wi-Fi, web server, saving, LED, BOOT
mtg_esp_mini/game.cpp/.h        game rules (no Arduino code; runs on the PC too)
mtg_esp_mini/api.cpp/.h         the page's requests (/state, /act, /lists, ...)
mtg_esp_mini/page.h             the phone page (HTML/JS in one string)
mtg_esp_mini/ota.cpp/.h         updates over Wi-Fi
mtg_esp_mini/certs.h            root certificates (tools/make_certs.py)
mtg_esp_mini/version.h          version, repo and update URLs
mtg_esp_mini/partitions.csv     flash layout
web/index.html, tools/make_site.py   the Pages site (installer, latest.json)
```

Saving: NVS namespace `mtgmini`: `cfg` (settings), `game`, `gameb`, `optb`,
`cmdh` (commander history, <= 512 bytes, from 0.1.13), `wifi`
(struct `wifi_cfg_t`, size-checked: changing it resets Wi-Fi settings) and
`apoff` (the hotspot option, kept as its own key for that reason). Saved
about 2 s after a change; clocks and the life log carry over a restart.
The save formats haven't changed since 0.1.0.

Wi-Fi (board code):
- Hotspot `MTG-Mini-XXXX`, password `mini1234` (a board that saved the
  old default `knobby1234` switches at start-up), 192.168.4.1, sign-in
  page redirect, 10 phones max (`AP_MAX_PHONES` in the .ino, the C3's limit; from 0.1.12, was 8; over 10 players in both games: home Wi-Fi), transmit power 8.5 dBm by default (many
  SuperMinis have a weak antenna design).
- Home Wi-Fi (optional, AP+STA): scans all channels and joins the
  strongest access point (the user's network "Smart" is on channels 1 and
  6, probably a mesh; joining the weak one once gave a connection that
  passed no traffic). Retries after 5, 10, 20, 30 s. mDNS
  `magic.local`.
- Hotspot-off option (`ap_loop`): off 60 s after home Wi-Fi comes up, on
  at once when it drops, on for 10 min after a short BOOT press.
- `/wifi` page: home Wi-Fi, hotspot password, transmit power, the
  hotspot-off option, scan, forget. Saving restarts the board.
- LED GPIO8 (on when low): 1 flash every 3 s, 2 on home Wi-Fi, a blink per
  tap. BOOT GPIO9: short press prints status (hotspot, Wi-Fi, players,
  free memory, chip temperature, signal); hold 5 s resets Wi-Fi settings.

Seats: seat 1 top left, then clockwise (`L` / `LY` in page.h; Table ends
picks no ends, left, right or both ends, and which long side gets an extra
seat, for odd and even counts separately; a player can be added mid-game
at any seat (`insert_seat`); MTG-ESP's layout
differs because it follows the CrowPanel screen). Turn order follows seat
numbers. Seats named P1..P8 count as empty. Moving a player
(`swap_seats`) moves everything; Shuffle seats moves only who sits where
(life stays with the seats).

Updates (`ota.cpp`; Setup → Firmware updates):
- The board, on home Wi-Fi, asks the GitHub API (`MINI_API_LATEST`) for
  the latest release and downloads its `-update.bin` from Releases. It
  first checks free memory (64 KB free, 36 KB in one piece; guesses): if
  lower it answers `lowmem` and the phone does it. A file bigger than the
  update slot gets `toobig`: the page says use `-full.bin` over USB.
- Otherwise (off home Wi-Fi, GitHub error) the phone fetches `latest.json`
  and the file from Pages (a browser can't download Releases files: no
  CORS) and sends it to `/ota/upload`. If that fails: a Releases link and a
  file picker. A 404 shows "no release on GitHub yet".
- TLS: 10 root CAs in `certs.h` (DigiCert, USERTrust, Sectigo, ISRG, GTS).
- Rollback: a new version is on trial for its first 60 s. Rollback is on
  in the core (Espressif lib-builder `defconfig.common`:
  `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y`); the code checks both the new
  and old setting names.
- Partitions: NVS 20 KB at 0x9000, otadata at 0xE000 (must stay there),
  two 1.875 MB app slots, a coredump area. Firmware is about 1.31 MB.

## Build and release

- Actions → **Build Firmware**: a test build without releasing. Gives
  `-update.bin` (phone file picker) and `-full.bin` (USB at 0x0, erases
  saved data). FQBN `esp32:esp32:esp32c3:CDCOnBoot=cdc`, core 3.3.13,
  arduino-cli 1.3.1. The size limit is one app slot (1966080), so a build
  too big for over-the-air updates fails.
- Actions → **Release** → Run workflow on `main`: takes the version from
  version.h, refuses if that tag exists, builds, makes the tag and the
  GitHub Release, and deploys Pages (installer, manifest.json,
  latest.json, the files). No terminal needed (the user's terminal is
  logged in to another GitHub account; pushing a tag from the cloud
  workspace is refused). A pushed `v*` tag also starts it, but Pages
  usually only accepts `main`.
- "Node.js 20 is deprecated" warnings on the upload/download/deploy
  actions are harmless.

## Ideas / open

- CPU at 80 MHz if the board runs warm.
- Same seating screen and "move with everything" could go into MTG-ESP's
  page.
- Same fix needed upstream: on MTG-ESP's page, typing a name before the
  saved-names list loads got wiped. This page fixes it in `nameSheet`.
