/* MTG-ESP Mini: answers the phone page. The JSON matches MTG-ESP's
   knobby_web.cpp so the page works the same on both. */
#include "api.h"
#include "game.h"
#include "planes.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

bool api_restart_requested = false;

/* ---------- helpers ---------- */
static const std::string *arg_find(const api_args_t &a, const char *k)
{
    for (size_t i = 0; i < a.size(); i++) if (a[i].first == k) return &a[i].second;
    return NULL;
}
static bool has(const api_args_t &a, const char *k) { return arg_find(a, k) != NULL; }
static int num(const api_args_t &a, const char *k, int def = 0)
{
    const std::string *v = arg_find(a, k);
    return v ? atoi(v->c_str()) : def;
}
static std::string str(const api_args_t &a, const char *k)
{
    const std::string *v = arg_find(a, k);
    return v ? *v : std::string();
}

static void add_int(std::string &j, long v) { char b[16]; snprintf(b, sizeof(b), "%ld", v); j += b; }
static void add_uint(std::string &j, unsigned long v) { char b[16]; snprintf(b, sizeof(b), "%lu", v); j += b; }
static void add_hex(std::string &j, uint32_t c) { char b[10]; snprintf(b, sizeof(b), "\"#%06lX\"", (unsigned long)(c & 0xFFFFFF)); j += b; }
static void add_bool(std::string &j, bool v) { j += v ? "true" : "false"; }

void json_str(std::string &j, const char *t)
{
    j += '"';
    for (const unsigned char *c = (const unsigned char *)t; *c; c++) {
        if (*c == '"' || *c == '\\') { j += '\\'; j += (char)*c; }
        else if (*c == '\n') j += "\\n";
        else if (*c >= 0x20) j += (char)*c;
    }
    j += '"';
}

static void key(std::string &j, const char *k, bool first = false)
{
    if (!first) j += ',';
    j += '"'; j += k; j += "\":";
}

static int text_reply(std::string &body, std::string &type, const std::string &t)
{
    body = "{\"text\":";
    json_str(body, t.c_str());
    body += "}";
    type = "application/json";
    return 200;
}

int version_cmp(const char *a, const char *b)
{
    for (int k = 0; k < 3; k++) {
        long x, y;
        if (*a == 'v' || *a == 'V') a++;
        if (*b == 'v' || *b == 'V') b++;
        x = strtol(a, (char **)&a, 10);
        y = strtol(b, (char **)&b, 10);
        if (x != y) return x < y ? -1 : 1;
        if (*a == '.') a++;
        if (*b == '.') b++;
    }
    return 0;
}

/* Names: printable text, at most max bytes (15 for player names), not cut
   inside a UTF-8 letter. */
static std::string clean_name(const std::string &in, size_t max = NAME_LEN - 1)
{
    std::string out;
    size_t i = 0;
    while (i < in.size()) {
        unsigned char c = (unsigned char)in[i];
        size_t n = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 0;
        if (n == 0 || i + n > in.size()) { i++; continue; }      /* broken byte */
        if (n == 1 && (c < 0x20 || c == 0x7F)) { i++; continue; }
        if (out.size() + n > max) break;
        out.append(in, i, n);
        i += n;
    }
    while (!out.empty() && out[0] == ' ') out.erase(0, 1);
    while (!out.empty() && out[out.size() - 1] == ' ') out.erase(out.size() - 1);
    return out;
}

/* ---------- /state ---------- */
static void state_json(std::string &j)
{
    int n = game_players(), i, k;
    j.reserve(6000);
    j = "{";
    key(j, "turn", true); add_int(j, gs.turn);
    key(j, "g"); add_int(j, game_selected());       /* the game this answer is for */
    key(j, "two"); add_bool(j, game_b_on());
    if (game_b_on()) {                              /* the other game's player count (hotspot warning) */
        int me_g = game_selected();
        game_select(1 - me_g);
        key(j, "npo"); add_int(j, game_players());
        game_select(me_g);
    }
    key(j, "active"); add_int(j, gs.active);
    key(j, "this_ms"); add_uint(j, this_turn_ms());
    key(j, "game_ms"); add_uint(j, game_ms());
    key(j, "round_ms"); add_uint(j, round_ms());
    key(j, "paused"); add_bool(j, gs.paused);
    key(j, "tracker"); add_bool(j, cfg.turn_tracker && gs.active >= 0);
    key(j, "clock"); add_int(j, game_clock_minutes[cfg.clock_choice]);
    key(j, "monarch"); add_int(j, gs.monarch);
    key(j, "initiative"); add_int(j, gs.initiative);
    key(j, "dn"); add_int(j, gs.day_night);
    key(j, "cn"); j += '[';                 /* custom counter names ("" = unused) */
    for (i = 0; i < CUSTOM_COUNT; i++) { if (i) j += ','; json_str(j, gs.custom_names[i]); }
    j += ']';
    key(j, "np"); add_int(j, n);
    key(j, "track"); add_int(j, n);
    key(j, "life0"); add_int(j, cfg.start_life);
    key(j, "clki"); add_int(j, cfg.clock_choice);
    key(j, "ae"); add_int(j, cfg.auto_eliminate);
    key(j, "rf"); add_int(j, cfg.random_first);
    key(j, "pce"); add_int(j, cfg.planechase);
    key(j, "odd"); add_int(j, cfg.odd_seat);
    key(j, "even"); add_int(j, cfg.even_seat);
    key(j, "players"); j += '[';
    for (i = 0; i < n; i++) {
        uint32_t bg = seat_color(i);
        if (i) j += ',';
        j += '{';
        key(j, "name", true); json_str(j, gs.names[i]);
        key(j, "life"); add_int(j, gs.life[i]);
        key(j, "out"); add_bool(j, gs.out[i]);
        key(j, "color"); add_hex(j, bg);
        key(j, "text"); add_hex(j, text_color_for(bg));
        key(j, "team"); j += '"'; if (gs.team[i]) j += (char)('A' + gs.team[i] - 1); j += '"';
        key(j, "t"); add_uint(j, player_total_ms(i));
        key(j, "pt"); add_bool(j, gs.partner[i]);
        key(j, "r"); add_int(j, gs.result[i]);
        key(j, "tm"); add_int(j, gs.team[i]);
        key(j, "ci"); add_int(j, gs.color_override[i] && !gs.color_life[i] ? gs.color_index[i] : -1);
        key(j, "lc"); add_int(j, gs.color_override[i] && gs.color_life[i] ? 1 : 0);
        key(j, "c"); j += '[';
        for (k = 0; k < COUNTER_COUNT; k++) { if (k) j += ','; add_int(j, gs.counters[i][k]); }
        j += ']';
        key(j, "cm"); j += '['; json_str(j, gs.cmdr[i][0]); j += ','; json_str(j, gs.cmdr[i][1]); j += ']';
        key(j, "uc"); add_int(j, uc_room(i));      /* Undercity room, 0 = not in it */
        key(j, "ud"); add_int(j, gs.uc_done[i]);   /* Undercity completed */
        key(j, "up"); add_int(j, gs.uc_pend[i]);   /* ventures waiting for a room choice */
        key(j, "cmd"); j += '[';           /* commander damage taken, by source */
        for (k = 0; k < n; k++) {
            if (k) j += ',';
            j += '['; add_int(j, gs.cmd[k][i]); j += ','; add_int(j, gs.cmd_partner[k][i]); j += ']';
        }
        j += "]}";
    }
    j += "]}";
}

/* ---------- /chart: life events, newest first: [player, delta, age ms] ---------- */
static void chart_json(std::string &j)
{
    uint32_t now = plat_ms();
    bool first = true;
    j = "{\"ev\":[";
    for (int i = 0; i < gs.log_count; i++) {
        const log_entry_t *e = &gs.log[(gs.log_head - 1 - i + LOG_MAX) % LOG_MAX];
        if (e->type == EVT_COUNTER) continue;
        if (!first) j += ',';
        first = false;
        j += '['; add_int(j, e->player); j += ','; add_int(j, e->delta); j += ',';
        add_uint(j, now - e->ts); j += ']';
    }
    j += "]}";
}

/* ---------- /lists: palette, saved names, player stats ---------- */
static void lists_json(std::string &j)
{
    int i, n = palette_count();
    j = "{\"pal\":[";
    for (i = 0; i < n; i++) {
        if (i) j += ',';
        j += '['; json_str(j, palette_name(i)); j += ','; add_hex(j, palette_color(i)); j += ',';
        j += palette_is_created(i) ? "1]" : "0]";
    }
    j += "],\"names\":[";
    for (i = 0; i < SAVED_NAMES && cfg.saved_names[i][0]; i++) { if (i) j += ','; json_str(j, cfg.saved_names[i]); }
    j += "],\"cmdh\":[";                      /* commander history: [player, newest card, ...] */
    for (i = 0; i < CMDH_PLAYERS && cmdh[i].name[0]; i++) {
        if (i) j += ',';
        j += '['; json_str(j, cmdh[i].name);
        for (int k = 0; k < CMDH_PER && cmdh[i].card[k][0]; k++) { j += ','; json_str(j, cmdh[i].card[k]); }
        j += ']';
    }
    j += "],\"stats\":[";
    for (i = 0; i < cfg.stats_count; i++) {
        const user_stat_t *u = stats_sorted(i);
        if (u == NULL) break;
        if (i) j += ',';
        j += '['; json_str(j, u->name); j += ','; add_int(j, u->wins); j += ',';
        add_int(j, u->eliminated); j += ','; add_int(j, u->scooped); j += ']';
    }
    j += "]}";
}

/* ---------- /plane ---------- */
static void card_json(std::string &j, int c)
{
    const plane_card_t *pc = &plane_cards[c];
    j += '{';
    key(j, "name", true); json_str(j, pc->name);
    key(j, "type"); json_str(j, pc->type);
    key(j, "text"); json_str(j, pc->text);
    key(j, "chaos"); json_str(j, pc->chaos);
    key(j, "phen"); add_bool(j, pc->phenomenon);
    j += '}';
}

static void plane_json(std::string &j)
{
    int k, shown = 0;
    planes_ensure();
    j = "{";
    key(j, "status", true); json_str(j, gs.plane_status);
    key(j, "cost"); add_int(j, planes_roll_cost());
    key(j, "ctr"); add_int(j, gs.plane_counters);
    key(j, "stairs"); add_bool(j, planes_stairs_pending());
    key(j, "cards"); j += '[';
    for (k = 0; k < 2; k++) {
        int c = gs.in_play[k];
        if (c < 0 || c >= PLANE_CARD_COUNT) continue;
        if (shown++) j += ',';
        card_json(j, c);
    }
    j += ']';
    key(j, "tunnel"); j += '[';            /* Interplanar Tunnel: pick one */
    for (k = 0; k < gs.tunnel_n; k++) {
        if (k) j += ',';
        j += '['; add_int(j, gs.tunnel[k]); j += ','; json_str(j, plane_cards[gs.tunnel[k]].name); j += ']';
    }
    j += "]}";
}

/* ---------- /act ---------- */
static int act(const api_args_t &a, std::string &body, std::string &type)
{
    int n = game_players();
    int p = has(a, "p") ? num(a, "p") : -1;
    int d = num(a, "d");
    bool seat = p >= 0 && p < n;

    /* ---- answers with a result ---- */
    if (has(a, "dice")) {
        int nd = num(a, "dice"), sides = num(a, "sides"), tot = 0;
        std::string t;
        char b[24];
        if (nd < 1) nd = 1;
        if (nd > 8) nd = 8;
        if (sides < 2 || sides > 100) sides = 20;
        for (int i = 0; i < nd; i++) {
            int r = (int)(plat_random() % (uint32_t)sides) + 1;
            tot += r;
            snprintf(b, sizeof(b), "%s%d", i ? " + " : "", r);
            t += b;
        }
        if (nd > 1) { snprintf(b, sizeof(b), " = %d", tot); t += b; }
        snprintf(b, sizeof(b), "%dd%d: ", nd, sides);
        return text_reply(body, type, b + t);
    }
    if (has(a, "coin")) return text_reply(body, type, (plat_random() & 1) ? "Heads" : "Tails");
    if (has(a, "pick")) {
        int sc = num(a, "pick"), who = has(a, "me") ? num(a, "me") : -1, k = 0, cand[MAX_PLAYERS];
        int my_team = who >= 0 && who < n ? gs.team[who] : 0;
        for (int i = 0; i < n; i++) {
            if (gs.out[i]) continue;
            if (sc >= 1 && i == who) continue;
            if (sc == 2 && my_team != 0 && gs.team[i] == my_team) continue;
            cand[k++] = i;
        }
        if (k == 0) return text_reply(body, type, "Nobody to pick");
        return text_reply(body, type, std::string("Random player: ") + gs.names[cand[plat_random() % (uint32_t)k]]);
    }
    if (has(a, "shuffle")) {
        std::string t = "New seats:";
        char b[16];
        shuffle_seats();
        for (int i = 0; i < n; i++) { snprintf(b, sizeof(b), "\n%d. ", i + 1); t += b; t += gs.names[i]; }
        return text_reply(body, type, t);
    }
    if (has(a, "first")) {
        int i = random_first_player();
        return text_reply(body, type, i < 0 ? "Nobody to pick" : std::string(gs.names[i]) + " goes first");
    }
    if (has(a, "newcolor")) {
        int idx = create_color(seat ? p : -1, num(a, "newcolor"), num(a, "shade"));
        return text_reply(body, type, idx < 0 ? "full" : "ok");
    }
    if (has(a, "delcolor")) {
        int c = num(a, "delcolor");
        return text_reply(body, type, palette_is_created(c) && delete_color(c) ? "ok" : "no");
    }
    if (has(a, "statsreset")) {                  /* Setup: reset player stats */
        stats_reset();
        return text_reply(body, type, "ok");
    }
    if (has(a, "namesclear")) {                  /* Setup: forget every saved name */
        saved_names_clear();
        return text_reply(body, type, "ok");
    }
    if (has(a, "renname")) {                     /* Setup: fix a saved name (stats and seats follow) */
        return text_reply(body, type, saved_name_rename(str(a, "renname").c_str(), clean_name(str(a, "to")).c_str()) ? "ok" : "no");
    }
    if (has(a, "chdel")) {                       /* forget one remembered commander of a player */
        return text_reply(body, type, cmdh_forget_card(str(a, "chdel").c_str(), str(a, "card").c_str()) ? "ok" : "no");
    }
    if (has(a, "delname")) {                     /* Setup: forget one saved name */
        return text_reply(body, type, saved_name_delete(str(a, "delname").c_str()) ? "ok" : "no");
    }
    if (has(a, "plane")) {
        planes_op(str(a, "plane").c_str(), num(a, "c", -1));
    } else if (has(a, "power")) {
        if (num(a, "power") == 2) api_restart_requested = true;

    /* ---- table ---- */
    } else if (has(a, "monarch")) {
        set_monarch(num(a, "monarch"));
    } else if (has(a, "initiative")) {
        set_initiative(num(a, "initiative"));
    } else if (has(a, "cname")) {                 /* name a custom counter ("" removes it) */
        set_custom_name(num(a, "cname"), clean_name(str(a, "name")).c_str());
    } else if (has(a, "cmdr") && seat) {          /* commander card name (ck=1: partner) */
        set_commander(p, num(a, "ck"), clean_name(str(a, "cmdr"), CMDR_LEN - 1).c_str());
    } else if (has(a, "uc") && seat) {            /* Undercity */
        std::string u = str(a, "uc");
        if (u == "venture") uc_venture(p);
        else if (u == "back") uc_back(p);
        else if (u == "skip") uc_skip(p);
        else uc_choose(p, atoi(u.c_str()));       /* a room number */
    } else if (has(a, "dn")) {
        set_day_night(num(a, "dn"));
    } else if (has(a, "undo")) {
        undo_last_life();
    } else if (has(a, "addseat")) {              /* a player joins mid-game at this seat (name optional) */
        int at = num(a, "addseat");
        if (at < 0 || at > n) at = n;
        if (insert_seat(at, has(a, "life") ? num(a, "life") : cfg.start_life)) {
            std::string nm = clean_name(str(a, "name"));
            if (!nm.empty()) rename_seat(at, nm.c_str());
        }
    } else if (has(a, "swap") && has(a, "with")) {   /* a player moves seats, with everything */
        swap_seats(num(a, "swap"), num(a, "with"));

    /* ---- a seat ---- */
    } else if (has(a, "out") && seat) {
        if (num(a, "out")) knock_out(p);
        else bring_back(p);
    } else if (has(a, "result") && seat) {
        set_result(p, num(a, "result"));
    } else if (has(a, "name") && seat) {
        std::string nm = clean_name(str(a, "name"));
        if (!nm.empty()) rename_seat(p, nm.c_str());
    } else if (has(a, "color") && seat) {
        set_seat_color(p, num(a, "color"));
    } else if (has(a, "team") && seat) {
        set_team(p, num(a, "team"));

    /* ---- game options ---- */
    } else if (has(a, "two")) {                       /* second game (B) on / off */
        game_b_enable(num(a, "two") != 0);
    } else if (has(a, "opt")) {
        std::string o = str(a, "opt");
        int v = num(a, "v");
        if (o == "clock" && v >= 0 && v < CLOCK_CHOICES) cfg.clock_choice = (uint8_t)v;
        else if (o == "ae") cfg.auto_eliminate = v ? 1 : 0;
        else if (o == "rf") cfg.random_first = v ? 1 : 0;
        else if (o == "pc") cfg.planechase = v ? 1 : 0;
        else if (o == "os" && v >= 0 && v < SEAT_CHOICES) cfg.odd_seat = (uint8_t)v;
        else if (o == "es" && v >= 0 && v < SEAT_CHOICES) cfg.even_seat = (uint8_t)v;
        settings_dirty = true;
    } else if (has(a, "newgame")) {
        game_new(has(a, "np") ? num(a, "np") : n, has(a, "life") ? num(a, "life") : cfg.start_life);

    /* ---- turn / timer ---- */
    } else if (has(a, "pass")) {
        pass_turn();
    } else if (has(a, "timer")) {
        std::string t = str(a, "timer");
        if (t == "start") timer_start();
        else if (t == "pause") timer_pause_toggle();
        else if (t == "round") next_round();
        else if (t == "undo") undo_pass();
        else if (t == "stop") timer_stop();
    } else if (has(a, "tracker")) {
        tracker_enable(num(a, "tracker") != 0);
    } else if (has(a, "partner")) {
        int pp = num(a, "partner");
        if (pp >= 0 && pp < n) set_partner(pp, num(a, "on") != 0);
    } else if (has(a, "t") && has(a, "s")) {
        /* commander damage: s's commander (pt=1: partner) to t */
        if (d >= -21 && d <= 21) cmd_damage(num(a, "s"), num(a, "t"), num(a, "pt") != 0, d);
    } else if (has(a, "grp") && d != 0 && d >= -99 && d <= 99) {
        group_change(num(a, "grp"), p, d);
    } else if (seat && d != 0 && d >= -20 && d <= 20) {
        if (has(a, "c")) counter_change(p, num(a, "c"), d);
        else life_change(p, d);
    }
    body = "ok";
    type = "text/plain";
    return 200;
}

static int api_route(const std::string &path, const api_args_t &args, std::string &body, std::string &type);

/* Each request says which game it is for (g=0 A, g=1 B; none = A). The
   game is selected for the request only, so between requests (saving,
   the BOOT status line) game A is selected. */
int api_handle(const std::string &path, const api_args_t &args, std::string &body, std::string &type)
{
    int g = has(args, "g") ? num(args, "g") : 0;
    if (g != 1 || !game_b_on()) g = 0;
    game_select(g);
    int code = api_route(path, args, body, type);
    game_select(0);
    return code;
}

static int api_route(const std::string &path, const api_args_t &args, std::string &body, std::string &type)
{
    type = "application/json";
    if (path == "/state") { state_json(body); return 200; }
    if (path == "/act") return act(args, body, type);
    if (path == "/chart") { chart_json(body); return 200; }
    if (path == "/lists") { lists_json(body); return 200; }
    if (path == "/plane") { plane_json(body); return 200; }
    if (path == "/settings") {               /* Setup > Device */
        body = "{\"players\":"; add_int(body, game_players());
        plat_device_info(body);
        body += '}';
        return 200;
    }
    return 0;
}
