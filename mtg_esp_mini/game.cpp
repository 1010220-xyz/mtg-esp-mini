/* MTG-ESP Mini: game rules. Ported from MTG-ESP (knobby/src: game.c,
   timer.c, stats.c, rename.c, damage_log.c, planechase.c) without the
   screen code. Comments say where the behaviour comes from when it is
   not obvious. */
#include "game.h"
#include "planes.h"
#include <string.h>
#include <strings.h>
#include <stdio.h>

#define SETTINGS_MAGIC 0x4D53u   /* "SM" */
#define SETTINGS_VERSION 1
#define GAME_MAGIC 0x4D47u       /* "GM" */
#define GAME_VERSION 3           /* 2: rad, speed, custom counters, Undercity; 3: commander names, 10 seats */

#define OPTS_MAGIC 0x4F42u       /* "OB": game B's options */
#define OPTS_VERSION 1

settings_t cfg;
game_t games[GAMES];
game_t *gp = &games[0];
volatile bool game_dirty = false, settings_dirty = false;
volatile uint8_t game_dirty_mask = 0;
const int game_clock_minutes[CLOCK_CHOICES] = {0, 10, 15, 20, 25, 30, 45};

static int sel = 0;                  /* the selected game */
static game_opts_t other_opts;       /* the game that isn't selected: its options */
static bool b_on = false;

static void changed(void) { game_dirty = true; game_dirty_mask |= (uint8_t)(1u << sel); }
static void settings_changed(void) { settings_dirty = true; }

/* ---------- two games (see game.h) ---------- */
static void opts_from_cfg(game_opts_t *o)
{
    memset(o, 0, sizeof(*o));
    o->magic = OPTS_MAGIC;
    o->version = OPTS_VERSION;
    o->num_players = cfg.num_players;
    o->clock_choice = cfg.clock_choice;
    o->auto_eliminate = cfg.auto_eliminate;
    o->random_first = cfg.random_first;
    o->turn_tracker = cfg.turn_tracker;
    o->planechase = cfg.planechase;
    o->odd_seat = cfg.odd_seat;
    o->even_seat = cfg.even_seat;
    o->start_life = cfg.start_life;
}

static void opts_to_cfg(const game_opts_t *o)
{
    cfg.num_players = o->num_players;
    cfg.clock_choice = o->clock_choice;
    cfg.auto_eliminate = o->auto_eliminate;
    cfg.random_first = o->random_first;
    cfg.turn_tracker = o->turn_tracker;
    cfg.planechase = o->planechase;
    cfg.odd_seat = o->odd_seat;
    cfg.even_seat = o->even_seat;
    cfg.start_life = o->start_life;
}

void game_select(int g)
{
    game_opts_t mine;
    if (g < 0 || g >= GAMES) g = 0;
    if (g == sel) return;
    opts_from_cfg(&mine);
    opts_to_cfg(&other_opts);
    other_opts = mine;
    sel = g;
    gp = &games[g];
}

int game_selected(void) { return sel; }
bool game_b_on(void) { return b_on; }

void game_b_opts_image(game_opts_t *out)
{
    if (sel == 1) opts_from_cfg(out);
    else *out = other_opts;
    out->magic = OPTS_MAGIC;
    out->version = OPTS_VERSION;
    out->enabled = b_on ? 1 : 0;
}

/* Called right after game_defaults / game_settings_load, with A selected. */
bool game_b_opts_load(const void *buf, uint32_t len)
{
    const game_opts_t *in = (const game_opts_t *)buf;
    if (len != sizeof(game_opts_t) || in->magic != OPTS_MAGIC || in->version != OPTS_VERSION) return false;
    game_select(0);
    other_opts = *in;
    if (other_opts.num_players < 1 || other_opts.num_players > MAX_PLAYERS) other_opts.num_players = 4;
    if (other_opts.clock_choice >= CLOCK_CHOICES) other_opts.clock_choice = 0;
    if (other_opts.odd_seat >= SEAT_CHOICES) other_opts.odd_seat = 0;
    if (other_opts.even_seat >= SEAT_CHOICES) other_opts.even_seat = 0;
    b_on = in->enabled != 0;
    return true;
}

static void game_fresh(void);

void game_b_enable(bool on)
{
    int was = sel;
    if (on == b_on) return;
    b_on = on;
    if (on) {                        /* a fresh game B with game A's setup */
        game_select(0);
        opts_from_cfg(&other_opts);
        game_select(1);
        game_fresh();
        changed();
        game_select(was);
    }
    settings_changed();
}

/* ---------- colour tables (game.c / types.h) ---------- */
static const uint32_t seat_colors[MAX_PLAYERS] = {     /* vivid shade; = the first 10 of the palette */
    0x66FFD9, 0x9C4DFF, 0x4FC3F7, 0xFFEA61, 0xFF5252, 0xFFB74D, 0x4DD0E1, 0xEA80FC,
    0xAED581, 0x7986CB,
};
static const uint32_t builtin_colors[BUILTIN_COLORS] = {   /* vivid shade */
    0x66FFD9, 0x9C4DFF, 0x4FC3F7, 0xFFEA61, 0xFF5252, 0xFFB74D, 0x4DD0E1, 0xEA80FC,
    0xAED581, 0x7986CB, 0xF06292, 0xFFFFFF, 0x4DB6AC, 0xFFD54F, 0xA1887F, 0x90A4AE,
    0x4CAF50, 0x505050,
};
static const char *const builtin_names[BUILTIN_COLORS] = {
    "Green", "Purple", "Blue", "Yellow", "Red", "Orange", "Cyan", "Pink",
    "Lime", "Indigo", "Rose", "White", "Teal", "Amber", "Brown", "Gray", "Sage", "Black",
};
static const uint32_t life_tier_colors[4] = {0xFF0000, 0xFFFF00, 0x66FFD9, 0xAA00FF};
/* colour maker shades: saturation, value (same as the phone page) */
static const int shade_sv[3][2] = {{90, 95}, {45, 100}, {100, 60}};

static int clamp_life(int v) { return v < LIFE_MIN ? LIFE_MIN : v > LIFE_MAX ? LIFE_MAX : v; }

static int clamp_counter(int type, int v)
{
    if (v < 0) v = 0;
    if (v > 9999) v = 9999;
    if (type >= COUNTER_ENERGY && v > 255) v = 255;
    if (type == COUNTER_BLESSING && v > 1) v = 1;
    if (type == COUNTER_SPEED && v > 4) v = 4;
    return v;
}

int game_players(void)
{
    int n = cfg.num_players;
    return n < 1 ? 1 : n > MAX_PLAYERS ? MAX_PLAYERS : n;
}

static bool valid_seat(int p) { return p >= 0 && p < game_players(); }

/* ---------- start-up ---------- */
static void reset_names(void)
{
    for (int i = 0; i < MAX_PLAYERS; i++) {
        snprintf(gs.names[i], NAME_LEN, "P%d", i + 1);
        gs.color_index[i] = (int8_t)i;
        gs.color_override[i] = 0;
        gs.color_life[i] = 0;
        gs.team[i] = 0;
        gs.partner[i] = 0;
    }
}

static void timer_reset_state(void);
void planes_new_deck(void);

/* knob_life_reset + turn_timer_reset: names, colours, teams and
   partners stay; everything else starts over. */
static void game_reset(void)
{
    int i, life = cfg.start_life;
    memset(gs.counters, 0, sizeof(gs.counters));
    memset(gs.cmd, 0, sizeof(gs.cmd));
    memset(gs.cmd_partner, 0, sizeof(gs.cmd_partner));
    memset(gs.out, 0, sizeof(gs.out));
    memset(gs.out_manual, 0, sizeof(gs.out_manual));
    memset(gs.elim, 0, sizeof(gs.elim));
    memset(gs.result, 0, sizeof(gs.result));
    memset(gs.result_auto, 0, sizeof(gs.result_auto));
    memset(gs.result_name, 0, sizeof(gs.result_name));
    for (i = 0; i < MAX_PLAYERS; i++) gs.life[i] = (int16_t)life;
    gs.monarch = gs.initiative = -1;
    gs.day_night = 0;
    memset(gs.uc_path, 0, sizeof(gs.uc_path));
    memset(gs.uc_depth, 0, sizeof(gs.uc_depth));
    memset(gs.uc_done, 0, sizeof(gs.uc_done));
    memset(gs.uc_pend, 0, sizeof(gs.uc_pend));
    gs.log_count = gs.log_head = 0;
    timer_reset_state();
}

void game_defaults(void)
{
    memset(&cfg, 0, sizeof(cfg));
    memset(cmdh, 0, sizeof(cmdh));
    cmdh_dirty = false;
    cfg.magic = SETTINGS_MAGIC;
    cfg.version = SETTINGS_VERSION;
    cfg.num_players = 4;
    cfg.start_life = 40;
    cfg.auto_eliminate = 1;
    for (int i = 0; i < SAVED_NAMES; i++) cfg.saved_name_colors[i] = -1;
    sel = 0;
    opts_from_cfg(&other_opts);
    b_on = false;
    for (int g = GAMES - 1; g >= 0; g--) {
        gp = &games[g];
        game_fresh();
    }
    game_dirty_mask = 0;
}

static void game_fresh(void)        /* the selected game, as new */
{
    memset(&gs, 0, sizeof(gs));
    gs.magic = GAME_MAGIC;
    gs.version = GAME_VERSION;
    reset_names();
    game_reset();
    gs.deck_n = 0;
    gs.in_play[0] = gs.in_play[1] = -1;
}

bool game_settings_load(const void *buf, uint32_t len)   /* game A's options are in it */
{
    const settings_t *in = (const settings_t *)buf;
    if (len != sizeof(settings_t) || in->magic != SETTINGS_MAGIC || in->version != SETTINGS_VERSION) return false;
    game_select(0);
    memcpy(&cfg, in, sizeof(cfg));
    if (cfg.num_players < 1 || cfg.num_players > MAX_PLAYERS) cfg.num_players = 4;
    if (cfg.clock_choice >= CLOCK_CHOICES) cfg.clock_choice = 0;
    if (cfg.odd_seat >= SEAT_CHOICES) cfg.odd_seat = 0;
    if (cfg.even_seat >= SEAT_CHOICES) cfg.even_seat = 0;
    if (cfg.created_count > CREATED_COLOR_MAX) cfg.created_count = 0;
    if (cfg.stats_count > STATS_MAX) cfg.stats_count = 0;
    for (int i = 0; i < SAVED_NAMES; i++) cfg.saved_names[i][NAME_LEN - 1] = '\0';
    for (int i = 0; i < STATS_MAX; i++) cfg.stats[i].name[NAME_LEN - 1] = '\0';
    return true;
}

/* Saved images hold ages, not times: plat_ms() starts over at each boot.
   An image written by game_save_image has its clock fields as:
   game_ms_base = game clock, turn_started = this turn's length so far,
   log[].ts = age of the entry. */
void game_save_image(game_t *out)
{
    uint32_t now = plat_ms();
    memcpy(out, &gs, sizeof(gs));
    out->game_ms_base = game_ms();
    out->turn_started = this_turn_ms();
    out->game_started = 0;
    out->round_game_ms = gs.round_game_ms;
    for (int i = 0; i < LOG_MAX; i++) out->log[i].ts = now - gs.log[i].ts;
}

bool game_load(const void *buf, uint32_t len)
{
    const game_t *in = (const game_t *)buf;
    uint32_t now = plat_ms(), this_ms;
    int i;
    if (len != sizeof(game_t) || in->magic != GAME_MAGIC || in->version != GAME_VERSION) return false;
    memcpy(&gs, in, sizeof(gs));
    for (i = 0; i < MAX_PLAYERS; i++) gs.names[i][NAME_LEN - 1] = gs.result_name[i][NAME_LEN - 1] = '\0';
    gs.plane_status[sizeof(gs.plane_status) - 1] = '\0';
    if (gs.log_count < 0 || gs.log_count > LOG_MAX || gs.log_head < 0 || gs.log_head >= LOG_MAX)
        gs.log_count = gs.log_head = 0;
    if (gs.deck_n < 0 || gs.deck_n > PLANE_CARD_COUNT) { gs.deck_n = 0; gs.in_play[0] = gs.in_play[1] = -1; }
    if (gs.tunnel_n < 0 || gs.tunnel_n > 5) gs.tunnel_n = 0;
    for (i = 0; i < CUSTOM_COUNT; i++) gs.custom_names[i][NAME_LEN - 1] = '\0';
    for (i = 0; i < MAX_PLAYERS; i++) gs.cmdr[i][0][CMDR_LEN - 1] = gs.cmdr[i][1][CMDR_LEN - 1] = '\0';
    for (i = 0; i < MAX_PLAYERS; i++) {
        if (gs.uc_depth[i] > 5) gs.uc_depth[i] = 0;
        for (int k = 0; k < gs.uc_depth[i]; k++)
            if (gs.uc_path[i][k] < 1 || gs.uc_path[i][k] > UC_ROOMS) gs.uc_depth[i] = 0;
    }
    for (i = 0; i < LOG_MAX; i++) gs.log[i].ts = now - gs.log[i].ts;
    /* turn_timer_restore: the clocks pick up where they stopped */
    this_ms = gs.turn_started;
    gs.pass_undo_n = 0;
    if (gs.turn <= 0) {
        timer_reset_state();
    } else {
        gs.game_started = now;
        gs.turn_started = now - this_ms;
        if (gs.paused) gs.paused_this_ms = this_ms;
        gs.timer_on = 1;
    }
    return true;
}

/* ---------- game B's packed save (see game.h) ---------- */
#define PACK_MAGIC 0x5042u       /* "BP" */

typedef struct {
    uint16_t magic, version;     /* version = GAME_VERSION of the game inside */
    uint16_t raw_len, spare;
} pack_head_t;

/* Zero runs become 0x00 + count (1..255); every other byte is itself. */
static uint32_t zrle(const uint8_t *in, uint32_t n, uint8_t *out, uint32_t max)
{
    uint32_t i = 0, o = 0;
    while (i < n) {
        if (in[i] == 0) {
            uint32_t run = 1;
            while (i + run < n && in[i + run] == 0 && run < 255) run++;
            if (o + 2 > max) return 0;
            out[o++] = 0;
            out[o++] = (uint8_t)run;
            i += run;
        } else {
            if (o + 1 > max) return 0;
            out[o++] = in[i++];
        }
    }
    return o;
}

static bool unzrle(const uint8_t *in, uint32_t n, uint8_t *out, uint32_t len)
{
    uint32_t i = 0, o = 0;
    while (i < n) {
        if (in[i] == 0) {
            if (i + 1 >= n || in[i + 1] == 0 || o + in[i + 1] > len) return false;
            memset(out + o, 0, in[i + 1]);
            o += in[i + 1];
            i += 2;
        } else {
            if (o >= len) return false;
            out[o++] = in[i++];
        }
    }
    return o == len;
}

static game_t scratch;              /* pack / unpack work space (about 5 KB, shared) */
#define PACK_LOG_MAX 64

/* the newest `keep` log entries, oldest first from slot 0 (ages, as saved) */
static void trim_log(game_t *img, int keep)
{
    log_entry_t tmp[PACK_LOG_MAX];
    if (keep > PACK_LOG_MAX) keep = PACK_LOG_MAX;
    int n = img->log_count < keep ? img->log_count : keep;
    for (int i = 0; i < n; i++)   /* i = 0 oldest kept */
        tmp[i] = img->log[(img->log_head - n + i + LOG_MAX) % LOG_MAX];
    memset(img->log, 0, sizeof(img->log));
    memcpy(img->log, tmp, (size_t)n * sizeof(log_entry_t));
    img->log_count = (int16_t)n;
    img->log_head = (int16_t)(n % LOG_MAX);
}

uint32_t game_pack(uint8_t *out, uint32_t max)
{
    game_t &img = scratch;
    static const int keeps[] = {PACK_LOG_MAX, 32, 8, 0};
    pack_head_t h = {PACK_MAGIC, GAME_VERSION, (uint16_t)sizeof(game_t), 0};
    if (max <= sizeof(h)) return 0;
    for (unsigned k = 0; k < sizeof(keeps) / sizeof(keeps[0]); k++) {
        game_save_image(&img);
        trim_log(&img, keeps[k]);
        uint32_t n = zrle((const uint8_t *)&img, sizeof(img), out + sizeof(h), max - sizeof(h));
        if (n) {
            memcpy(out, &h, sizeof(h));
            return n + sizeof(h);
        }
    }
    return 0;
}

bool game_unpack(const uint8_t *in, uint32_t len)
{
    game_t &img = scratch;
    pack_head_t h;
    if (len < sizeof(h)) return false;
    memcpy(&h, in, sizeof(h));
    if (h.magic != PACK_MAGIC || h.version != GAME_VERSION || h.raw_len != sizeof(game_t)) return false;
    if (!unzrle(in + sizeof(h), len - sizeof(h), (uint8_t *)&img, sizeof(img))) return false;
    return game_load(&img, sizeof(img));
}

/* ---------- life log (damage_log.c) ---------- */
static void log_add(int player, int delta, int type, int source)
{
    log_entry_t *e;
    if (delta == 0) return;
    e = &gs.log[gs.log_head];
    e->ts = plat_ms();
    e->player = (int8_t)player;
    e->source = (int8_t)source;
    e->type = (uint8_t)type;
    e->delta = (int16_t)delta;
    gs.log_head = (int16_t)((gs.log_head + 1) % LOG_MAX);
    if (gs.log_count < LOG_MAX) gs.log_count++;
}

static log_entry_t *log_at(int idx)   /* 0 = newest */
{
    if (idx < 0 || idx >= gs.log_count) return NULL;
    return &gs.log[(gs.log_head - 1 - idx + LOG_MAX) % LOG_MAX];
}

static void log_remove(int idx)
{
    for (int i = idx; i > 0; i--) *log_at(i) = *log_at(i - 1);
    gs.log_head = (int16_t)((gs.log_head - 1 + LOG_MAX) % LOG_MAX);
    gs.log_count--;
}

static void log_remove_last_for(int player, int type)
{
    for (int i = 0; i < gs.log_count; i++) {
        log_entry_t *e = log_at(i);
        if (e->player == player && e->type == type) { log_remove(i); return; }
    }
}

/* ---------- elimination (game.c) ---------- */
static void check_out(int p)
{
    bool now_out = false;
    if (p < 0 || p >= MAX_PLAYERS) return;
    if (cfg.auto_eliminate && game_players() > 1) {
        if (gs.life[p] <= 0) now_out = true;
        for (int s = 0; s < MAX_PLAYERS && !now_out; s++)
            if (s != p && (gs.cmd[s][p] >= 21 || (gs.partner[s] && gs.cmd_partner[s][p] >= 21))) now_out = true;
        if (gs.counters[p][COUNTER_POISON] >= 10) now_out = true;
    }
    if (gs.out_manual[p]) now_out = true;
    gs.out[p] = now_out;
    if (!now_out) gs.elim[p].valid = 0;
}

static void set_elim_action(int p, int type, int source, int delta)
{
    gs.elim[p].valid = 1;
    gs.elim[p].type = (uint8_t)type;
    gs.elim[p].source = (int8_t)source;
    gs.elim[p].delta = (int16_t)delta;
}

static void undo_life_entry(int p, int delta)
{
    gs.life[p] = (int16_t)clamp_life(gs.life[p] - delta);
    check_out(p);
}

static void undo_cmd_entry(int source, int target, int delta)
{
    int16_t *cell;
    if (source >= MAX_PLAYERS && source < 2 * MAX_PLAYERS) cell = &gs.cmd_partner[source - MAX_PLAYERS][target];
    else if (source >= 0 && source < MAX_PLAYERS) cell = &gs.cmd[source][target];
    else return;
    *cell = (int16_t)(*cell + delta);
    if (*cell < 0) *cell = 0;
    check_out(target);
}

static void undo_counter_entry(int p, int type, int delta)
{
    if (type < 0 || type >= COUNTER_COUNT) return;
    gs.counters[p][type] = (int16_t)clamp_counter(type, gs.counters[p][type] - delta);
    check_out(p);
}

static void undo_entry(int idx)
{
    log_entry_t e = *log_at(idx);
    if (e.type == EVT_LIFE) {
        undo_life_entry(e.player, e.delta);
    } else if (e.type == EVT_CMD) {
        undo_life_entry(e.player, e.delta);
        undo_cmd_entry(e.source, e.player, e.delta);
    } else {
        undo_counter_entry(e.player, e.source, e.delta);
    }
    log_remove(idx);
}

/* "Bring back" right after the change that knocked a seat out undoes
   that change (undo_elimination_action). */
static void undo_elim_action(int p)
{
    elim_action_t a = gs.elim[p];
    gs.elim[p].valid = 0;
    if (a.type == EVT_LIFE) {
        undo_life_entry(p, a.delta);
    } else if (a.type == EVT_CMD) {
        undo_life_entry(p, a.delta);
        undo_cmd_entry(a.source, p, a.delta);
    } else {
        undo_counter_entry(p, a.source, a.delta);
    }
    log_remove_last_for(p, a.type);
}

void knock_out(int p)
{
    if (!valid_seat(p) || gs.out[p] || game_players() <= 1) return;
    gs.out[p] = 1;
    gs.out_manual[p] = 1;
    gs.elim[p].valid = 0;
    changed();
}

static void uneliminate(int p)
{
    if (!gs.out[p]) return;
    gs.out[p] = 0;
    gs.out_manual[p] = 0;
    gs.elim[p].valid = 0;
    /* pull each lethal condition back below its limit, or the seat
       would go straight out again */
    if (cfg.auto_eliminate && game_players() > 1) {
        if (gs.life[p] < 1) gs.life[p] = 1;
        if (gs.counters[p][COUNTER_POISON] > 9) gs.counters[p][COUNTER_POISON] = 9;
        for (int s = 0; s < MAX_PLAYERS; s++) {
            if (gs.cmd[s][p] > 20) gs.cmd[s][p] = 20;
            if (gs.cmd_partner[s][p] > 20) gs.cmd_partner[s][p] = 20;
        }
    }
}

void bring_back(int p)
{
    if (!valid_seat(p)) return;
    if (gs.elim[p].valid) undo_elim_action(p);
    else uneliminate(p);
    changed();
}

/* ---------- life, commander damage, counters ---------- */
static void apply_life(int p, int delta)
{
    if (p < 0 || p >= MAX_PLAYERS || gs.out[p] || delta == 0) return;
    log_add(p, delta, EVT_LIFE, -1);
    gs.life[p] = (int16_t)clamp_life(gs.life[p] + delta);
    if (gs.life[p] <= 0) set_elim_action(p, EVT_LIFE, -1, delta);
    check_out(p);
}

void life_change(int p, int delta)
{
    if (!valid_seat(p)) return;
    apply_life(p, delta);
    changed();
}

void group_change(int mode, int me, int delta)
{
    int my_team = valid_seat(me) ? gs.team[me] : 0;
    for (int i = 0; i < game_players(); i++) {
        if (i == me && mode != 2) continue;
        if (mode == 0 && i != me && my_team != 0 && gs.team[i] == my_team) continue;
        apply_life(i, delta);
    }
    changed();
}

void cmd_damage(int source, int target, bool partner, int delta)
{
    int16_t *cell;
    int log_source;
    if (!valid_seat(source) || !valid_seat(target)) return;
    if (source == target || delta == 0 || gs.out[target]) return;
    if (partner && !gs.partner[source]) return;
    cell = partner ? &gs.cmd_partner[source][target] : &gs.cmd[source][target];
    if (*cell + delta < 0) delta = -*cell;
    if (delta == 0) return;
    *cell = (int16_t)(*cell + delta);
    log_source = partner ? source + MAX_PLAYERS : source;
    log_add(target, -delta, EVT_CMD, log_source);
    gs.life[target] = (int16_t)clamp_life(gs.life[target] - delta);
    if (*cell >= 21 || gs.life[target] <= 0) set_elim_action(target, EVT_CMD, log_source, -delta);
    if (delta > 0) {                     /* combat damage takes the monarch / initiative */
        if (gs.monarch == target) gs.monarch = (int8_t)source;
        if (gs.initiative == target) { gs.initiative = (int8_t)source; uc_venture(source); }
    }
    check_out(target);
    changed();
}

void counter_change(int p, int type, int delta)
{
    int old, now;
    if (!valid_seat(p) || type < 0 || type >= COUNTER_COUNT || gs.out[p]) return;
    if (type >= COUNTER_CUSTOM && gs.custom_names[type - COUNTER_CUSTOM][0] == '\0') return;
    old = gs.counters[p][type];
    now = clamp_counter(type, old + delta);
    if (now == old) return;
    gs.counters[p][type] = (int16_t)now;
    log_add(p, now - old, EVT_COUNTER, type);
    if (type == COUNTER_POISON) {
        if (old < 10 && now >= 10) set_elim_action(p, EVT_COUNTER, type, now - old);
        check_out(p);
    }
    changed();
}

/* Undo the newest life change: every life / commander entry made at
   the same moment (a group change), as damage_log_undo_newest_life. */
bool undo_last_life(void)
{
    log_entry_t *e = log_at(0);
    uint32_t ts;
    int n = 0;
    if (e == NULL || e->type == EVT_COUNTER) return false;
    ts = e->ts;
    while ((e = log_at(0)) != NULL && e->type != EVT_COUNTER) {
        uint32_t d = e->ts > ts ? e->ts - ts : ts - e->ts;
        if (d > 50) break;
        undo_entry(0);
        n++;
    }
    if (n) changed();
    return n > 0;
}

void set_partner(int p, bool on)
{
    if (!valid_seat(p) || (gs.partner[p] != 0) == on) return;
    gs.partner[p] = on;
    if (!on) for (int t = 0; t < MAX_PLAYERS; t++) gs.cmd_partner[p][t] = 0;
    for (int t = 0; t < MAX_PLAYERS; t++) check_out(t);
    changed();
}

void set_monarch(int p) { gs.monarch = (int8_t)(valid_seat(p) ? p : -1); changed(); }
/* Taking the initiative (even if you have it) ventures into Undercity. */
void set_initiative(int p)
{
    gs.initiative = (int8_t)(valid_seat(p) ? p : -1);
    if (gs.initiative >= 0) uc_venture(p);
    changed();
}

void set_commander(int p, int k, const char *name)
{
    if (!valid_seat(p) || k < 0 || k > 1) return;
    snprintf(gs.cmdr[p][k], CMDR_LEN, "%s", name ? name : "");
    cmdh_remember(gs.names[p], gs.cmdr[p][k]);   /* a named player: offered next time */
    changed();
}

void set_custom_name(int k, const char *name)
{
    if (k < 0 || k >= CUSTOM_COUNT) return;
    snprintf(gs.custom_names[k], NAME_LEN, "%s", name ? name : "");
    if (gs.custom_names[k][0] == '\0')
        for (int i = 0; i < MAX_PLAYERS; i++) gs.counters[i][COUNTER_CUSTOM + k] = 0;
    changed();
}

/* ---------- Undercity ----------
   1 Secret Entrance > 2 Forge or 3 Lost Well; Forge > 4 Trap! or 5 Arena;
   Lost Well > 5 Arena or 6 Stash; Trap! > 7 Archives; Arena > 7 Archives
   or 8 Catacombs; Stash > 8 Catacombs; Archives and Catacombs > 9 Throne
   of the Dead Three. Entering the Throne completes the dungeon; the next
   venture starts again at the Secret Entrance. */
static const uint8_t uc_links[UC_ROOMS + 1][2] = {
    {1, 0}, {2, 3}, {4, 5}, {5, 6}, {7, 0}, {7, 8}, {8, 0}, {9, 0}, {9, 0}, {1, 0},
};

int uc_room(int p)
{
    if (p < 0 || p >= MAX_PLAYERS || gs.uc_depth[p] == 0 || gs.uc_depth[p] > 5) return 0;
    return gs.uc_path[p][gs.uc_depth[p] - 1];
}

int uc_next(int room, int out[2])
{
    int n = 0;
    if (room < 0 || room > UC_ROOMS) room = 0;
    for (int k = 0; k < 2; k++) if (uc_links[room][k]) out[n++] = uc_links[room][k];
    return n;
}

static void uc_enter(int p, int room)
{
    if (room == 1) gs.uc_depth[p] = 0;          /* a new run */
    if (gs.uc_depth[p] >= 5) return;
    gs.uc_path[p][gs.uc_depth[p]++] = (uint8_t)room;
    if (room == UC_THRONE && gs.uc_done[p] < 255) gs.uc_done[p]++;
}

/* ventures with only one way to go happen at once; a fork waits for the player */
static void uc_resolve(int p)
{
    int nx[2];
    while (gs.uc_pend[p] > 0 && uc_next(uc_room(p), nx) == 1) {
        uc_enter(p, nx[0]);
        gs.uc_pend[p]--;
    }
}

void uc_venture(int p)
{
    if (!valid_seat(p) || gs.out[p]) return;
    if (gs.uc_pend[p] < 9) gs.uc_pend[p]++;
    uc_resolve(p);
    changed();
}

bool uc_choose(int p, int room)
{
    int nx[2], n, k;
    if (!valid_seat(p) || gs.out[p]) return false;
    n = uc_next(uc_room(p), nx);
    for (k = 0; k < n && nx[k] != room; k++) {}
    if (k == n) return false;
    uc_enter(p, room);
    if (gs.uc_pend[p] > 0) gs.uc_pend[p]--;
    uc_resolve(p);
    changed();
    return true;
}

void uc_back(int p)
{
    if (!valid_seat(p)) return;
    gs.uc_pend[p] = 0;
    if (gs.uc_depth[p] == 0) return;
    if (uc_room(p) == UC_THRONE && gs.uc_done[p] > 0) gs.uc_done[p]--;
    gs.uc_depth[p]--;
    changed();
}

void uc_skip(int p)
{
    if (!valid_seat(p)) return;
    gs.uc_pend[p] = 0;
    changed();
}
void set_day_night(int v) { gs.day_night = (int8_t)(v >= 0 && v <= 2 ? v : 0); changed(); }

void set_team(int p, int team)
{
    if (!valid_seat(p)) return;
    gs.team[p] = (uint8_t)(team < 0 || team > TEAM_COUNT ? 0 : team);
    changed();
}

/* ---------- results and stats (stats.c) ---------- */
static user_stat_t *stat_find(const char *name, bool create)
{
    int i, victim = -1, best = 0x7FFFFFFF;
    for (i = 0; i < cfg.stats_count; i++)
        if (strcasecmp(cfg.stats[i].name, name) == 0) return &cfg.stats[i];
    if (!create) return NULL;
    if (cfg.stats_count < STATS_MAX) {
        victim = cfg.stats_count++;
    } else {                             /* full: reuse the one with the fewest games */
        for (i = 0; i < cfg.stats_count; i++) {
            int g = cfg.stats[i].wins + cfg.stats[i].eliminated + cfg.stats[i].scooped;
            if (g < best) { best = g; victim = i; }
        }
    }
    memset(&cfg.stats[victim], 0, sizeof(user_stat_t));
    strncpy(cfg.stats[victim].name, name, NAME_LEN - 1);
    return &cfg.stats[victim];
}

static void stat_adjust(const char *name, int result, int delta)
{
    user_stat_t *s;
    uint16_t *f;
    if (result == RESULT_NONE || name[0] == '\0') return;
    s = stat_find(name, delta > 0);
    if (s == NULL) return;
    f = result == RESULT_WON ? &s->wins : result == RESULT_SCOOPED ? &s->scooped : &s->eliminated;
    if (delta < 0 && *f == 0) return;
    *f = (uint16_t)(*f + delta);
    settings_changed();
}

/* Setup: reset every player's stats. Results already marked in this game
   stop counting too (clearing or changing them afterwards takes nothing
   off); results marked from now on count as usual. */
void stats_reset(void)
{
    memset(cfg.stats, 0, sizeof(cfg.stats));
    cfg.stats_count = 0;
    settings_changed();
}

static bool teammates(int a, int b) { return a != b && gs.team[a] != 0 && gs.team[a] == gs.team[b]; }

static void seat_result(int seat, int result, bool automatic)
{
    if (gs.result[seat] != RESULT_NONE) stat_adjust(gs.result_name[seat], gs.result[seat], -1);
    gs.result[seat] = (uint8_t)result;
    gs.result_auto[seat] = automatic && result != RESULT_NONE;
    if (result != RESULT_NONE) {
        memcpy(gs.result_name[seat], gs.names[seat], NAME_LEN);
        stat_adjust(gs.result_name[seat], result, +1);
    } else {
        gs.result_name[seat][0] = '\0';
    }
}

void set_result(int seat, int result)
{
    int i, n = game_players();
    bool was_win;
    if (!valid_seat(seat) || result < RESULT_NONE || result > RESULT_WON) return;
    was_win = gs.result[seat] == RESULT_WON;
    if (result == RESULT_WON)            /* one winning side */
        for (i = 0; i < n; i++)
            if (i != seat && gs.result[i] == RESULT_WON && !gs.result_auto[i] && !teammates(i, seat)) {
                seat_result(i, RESULT_NONE, false);
                was_win = true;
            }
    if (was_win || result == RESULT_WON) /* the old win's automatic losses are redone */
        for (i = 0; i < n; i++) if (gs.result_auto[i]) seat_result(i, RESULT_NONE, false);
    seat_result(seat, result, false);
    if (result == RESULT_WON)
        for (i = 0; i < n; i++) {
            if (i == seat) continue;
            if (teammates(i, seat)) { if (gs.result[i] != RESULT_WON) seat_result(i, RESULT_WON, true); }
            else if (gs.result[i] == RESULT_NONE) seat_result(i, RESULT_ELIMINATED, true);
        }
    if (result == RESULT_ELIMINATED || result == RESULT_SCOOPED) knock_out(seat);
    else if (result == RESULT_NONE && gs.out_manual[seat]) uneliminate(seat);
    changed();
}

const user_stat_t *stats_sorted(int i)
{
    static int order[STATS_MAX];
    int a, b, n = cfg.stats_count;
    if (i < 0 || i >= n) return NULL;
    for (a = 0; a < n; a++) order[a] = a;
    for (a = 1; a < n; a++) {            /* most wins first, then most games */
        int k = order[a];
        for (b = a - 1; b >= 0; b--) {
            const user_stat_t *x = &cfg.stats[order[b]], *y = &cfg.stats[k];
            int gx = x->wins + x->eliminated + x->scooped, gy = y->wins + y->eliminated + y->scooped;
            if (x->wins > y->wins || (x->wins == y->wins && gx >= gy)) break;
            order[b + 1] = order[b];
        }
        order[b + 1] = k;
    }
    return &cfg.stats[order[i]];
}

/* ---------- names (rename.c): saved names remember a colour ---------- */
static bool is_default_name(const char *n)
{
    /* P1..P9, P10 */
    return n[0] == 'P' && ((n[1] >= '1' && n[1] <= '9' && n[2] == '\0') ||
                           (n[1] == '1' && n[2] == '0' && n[3] == '\0'));
}

static int saved_count(void)
{
    int n = 0;
    while (n < SAVED_NAMES && cfg.saved_names[n][0]) n++;
    return n;
}

/* the colour worth remembering on a name: a palette pick only */
static int current_palette_color(int p)
{
    if (!gs.color_override[p] || gs.color_life[p]) return -1;
    return gs.color_index[p];
}

/* move (or add) a name to the front; returns its saved colour */
static int use_name(const char *name, int new_color)
{
    int i, found = -1, count = saved_count(), color;
    for (i = 0; i < count; i++) if (strcmp(cfg.saved_names[i], name) == 0) { found = i; break; }
    if (found > 0) {
        char tmp[NAME_LEN];
        int8_t c = cfg.saved_name_colors[found];
        memcpy(tmp, cfg.saved_names[found], NAME_LEN);
        memmove(&cfg.saved_names[1], &cfg.saved_names[0], (size_t)found * NAME_LEN);
        memmove(&cfg.saved_name_colors[1], &cfg.saved_name_colors[0], (size_t)found);
        memcpy(cfg.saved_names[0], tmp, NAME_LEN);
        cfg.saved_name_colors[0] = c;
    } else if (found < 0) {
        int shift = count < SAVED_NAMES ? count : SAVED_NAMES - 1;
        memmove(&cfg.saved_names[1], &cfg.saved_names[0], (size_t)shift * NAME_LEN);
        memmove(&cfg.saved_name_colors[1], &cfg.saved_name_colors[0], (size_t)shift);
        snprintf(cfg.saved_names[0], NAME_LEN, "%s", name);
        cfg.saved_name_colors[0] = (int8_t)new_color;
    }
    color = cfg.saved_name_colors[0];
    if (color < 0 && new_color >= 0) { cfg.saved_name_colors[0] = (int8_t)new_color; color = new_color; }
    settings_changed();
    return color;
}


/* ---------- commander history (per player name, both games) ---------- */
cmdh_entry_t cmdh[CMDH_PLAYERS];
volatile bool cmdh_dirty = false;

static int cmdh_index(const char *player)
{
    for (int i = 0; i < CMDH_PLAYERS && cmdh[i].name[0]; i++)
        if (strcasecmp(cmdh[i].name, player) == 0) return i;
    return -1;
}

static int cmdh_used(void)
{
    int n = 0;
    while (n < CMDH_PLAYERS && cmdh[n].name[0]) n++;
    return n;
}

/* move entry i to the front (newest player first) */
static void cmdh_to_front(int i)
{
    if (i <= 0) return;
    cmdh_entry_t t = cmdh[i];
    memmove(&cmdh[1], &cmdh[0], (size_t)i * sizeof(cmdh_entry_t));
    cmdh[0] = t;
}

/* put a card at the front of an entry's list (a card already there moves up) */
static void cmdh_add_card(cmdh_entry_t *e, const char *card)
{
    int k, found = CMDH_PER - 1;
    for (k = 0; k < CMDH_PER && e->card[k][0]; k++)
        if (strcasecmp(e->card[k], card) == 0) { found = k; break; }
    if (k < CMDH_PER && !e->card[k][0]) found = k;   /* not there: the first free slot */
    memmove(&e->card[1], &e->card[0], (size_t)found * CMDR_LEN);
    memset(e->card[0], 0, CMDR_LEN);
    snprintf(e->card[0], CMDR_LEN, "%s", card);
}

void cmdh_remember(const char *player, const char *card)
{
    static cmdh_entry_t before[CMDH_PLAYERS];
    int i;
    if (player == NULL || card == NULL || !card[0] || !player[0] || is_default_name(player)) return;
    memcpy(before, cmdh, sizeof(cmdh));
    i = cmdh_index(player);
    if (i < 0) {                                 /* new player: the oldest one drops off when full */
        i = cmdh_used();
        if (i == CMDH_PLAYERS) i = CMDH_PLAYERS - 1;
        memset(&cmdh[i], 0, sizeof(cmdh_entry_t));
    }
    memset(cmdh[i].name, 0, NAME_LEN);
    snprintf(cmdh[i].name, NAME_LEN, "%s", player);   /* the latest capitals */
    cmdh_add_card(&cmdh[i], card);
    cmdh_to_front(i);
    if (memcmp(before, cmdh, sizeof(cmdh)) != 0) cmdh_dirty = true;
}

const cmdh_entry_t *cmdh_find(const char *player)
{
    int i = player ? cmdh_index(player) : -1;
    return i < 0 ? NULL : &cmdh[i];
}

static void cmdh_remove(int i)
{
    int n = cmdh_used();
    memmove(&cmdh[i], &cmdh[i + 1], (size_t)(n - 1 - i) * sizeof(cmdh_entry_t));
    memset(&cmdh[n - 1], 0, sizeof(cmdh_entry_t));
    cmdh_dirty = true;
}

bool cmdh_forget_card(const char *player, const char *card)
{
    int i = player ? cmdh_index(player) : -1;
    if (i < 0 || card == NULL) return false;
    cmdh_entry_t *e = &cmdh[i];
    for (int k = 0; k < CMDH_PER && e->card[k][0]; k++)
        if (strcasecmp(e->card[k], card) == 0) {
            memmove(&e->card[k], &e->card[k + 1], (size_t)(CMDH_PER - 1 - k) * CMDR_LEN);
            memset(e->card[CMDH_PER - 1], 0, CMDR_LEN);
            if (!e->card[0][0]) cmdh_remove(i);   /* nothing left: forget the player */
            cmdh_dirty = true;
            return true;
        }
    return false;
}

void cmdh_forget(const char *player)
{
    int i = player ? cmdh_index(player) : -1;
    if (i >= 0) cmdh_remove(i);
}

void cmdh_clear(void)
{
    if (cmdh[0].name[0]) cmdh_dirty = true;
    memset(cmdh, 0, sizeof(cmdh));
}

/* A saved name was fixed: its commanders go with it. If the new name has
   some already, the lists are put together (the more recent player's
   commanders first). */
static void cmdh_rename(const char *from, const char *to)
{
    int a = cmdh_index(from), b = cmdh_index(to);
    if (a < 0) return;
    if (b >= 0 && b != a) {
        cmdh_entry_t *keep = &cmdh[a < b ? a : b], *other = &cmdh[a < b ? b : a];
        for (int k = 0; k < CMDH_PER; k++)       /* the other's cards go after the keeper's, newest first */
            if (other->card[k][0]) {
                int j, n = 0;
                for (j = 0; j < CMDH_PER && keep->card[j][0]; j++, n++)
                    if (strcasecmp(keep->card[j], other->card[k]) == 0) break;
                if (j < CMDH_PER && keep->card[j][0]) continue;   /* already there */
                if (n < CMDH_PER) memcpy(keep->card[n], other->card[k], CMDR_LEN);  /* free slot at the end */
            }
        memset(keep->name, 0, NAME_LEN);
        snprintf(keep->name, NAME_LEN, "%s", to);
        cmdh_remove((int)(other - cmdh));
    } else {
        memset(cmdh[a].name, 0, NAME_LEN);
        snprintf(cmdh[a].name, NAME_LEN, "%s", to);
    }
    cmdh_dirty = true;
}

/* Saved as: player\0 card\0 card\0 ... \0 (an empty string ends a player),
   newest player first. If it doesn't all fit in max, everyone's newest
   commander comes first, then everyone's second, and so on (so a full
   save keeps a few for each recent player, not all four for a few). */
uint32_t cmdh_pack(uint8_t *out, uint32_t max)
{
    uint8_t cnt[CMDH_PLAYERS] = {0};
    uint32_t size = 0, n = 0;
    int i, k;
    for (k = 0; k < CMDH_PER; k++)
        for (i = 0; i < CMDH_PLAYERS && cmdh[i].name[0]; i++) {
            if (cnt[i] != k || !cmdh[i].card[k][0]) continue;
            uint32_t cost = (uint32_t)strlen(cmdh[i].card[k]) + 1;
            if (k == 0) cost += (uint32_t)strlen(cmdh[i].name) + 2;   /* the name and the end mark */
            if (size + cost > max) continue;
            size += cost;
            cnt[i]++;
        }
    for (i = 0; i < CMDH_PLAYERS && cmdh[i].name[0]; i++) {
        if (!cnt[i]) continue;
        uint32_t l = (uint32_t)strlen(cmdh[i].name) + 1;
        memcpy(out + n, cmdh[i].name, l); n += l;
        for (k = 0; k < cnt[i]; k++) {
            l = (uint32_t)strlen(cmdh[i].card[k]) + 1;
            memcpy(out + n, cmdh[i].card[k], l); n += l;
        }
        out[n++] = 0;
    }
    return n;
}

void cmdh_load(const uint8_t *in, uint32_t len)
{
    uint32_t n = 0;
    int i = 0;
    memset(cmdh, 0, sizeof(cmdh));
    while (n < len && i < CMDH_PLAYERS) {
        const char *s = (const char *)in + n;
        size_t l = strnlen(s, len - n);
        if (l == 0 || l >= NAME_LEN || n + l >= len) break;      /* bad or cut short: keep what came before */
        memcpy(cmdh[i].name, s, l);
        n += (uint32_t)l + 1;
        int k = 0;
        bool ok = false;
        while (n < len) {
            s = (const char *)in + n;
            l = strnlen(s, len - n);
            if (n + l >= len) break;
            n += (uint32_t)l + 1;
            if (l == 0) { ok = true; break; }               /* end of this player */
            if (l < CMDR_LEN && k < CMDH_PER) memcpy(cmdh[i].card[k++], s, l);
        }
        if (!ok || k == 0) { memset(&cmdh[i], 0, sizeof(cmdh_entry_t)); break; }
        i++;
    }
    cmdh_dirty = false;
}

/* Setup: forget saved names. Seats keep the names they have now; a name
   goes back on the list the next time someone sits down with it. */
void saved_names_clear(void)
{
    memset(cfg.saved_names, 0, sizeof(cfg.saved_names));
    for (int i = 0; i < SAVED_NAMES; i++) cfg.saved_name_colors[i] = -1;
    cmdh_clear();                        /* their commanders too */
    settings_changed();
}

bool saved_name_delete(const char *name)
{
    int i, count = saved_count();
    for (i = 0; i < count; i++)
        if (strcmp(cfg.saved_names[i], name) == 0) {
            memmove(&cfg.saved_names[i], &cfg.saved_names[i + 1], (size_t)(count - 1 - i) * NAME_LEN);
            memmove(&cfg.saved_name_colors[i], &cfg.saved_name_colors[i + 1], (size_t)(count - 1 - i));
            memset(cfg.saved_names[count - 1], 0, NAME_LEN);
            cfg.saved_name_colors[count - 1] = -1;
            cmdh_forget(name);           /* and their commanders */
            settings_changed();
            return true;
        }
    return false;
}

/* Setup: fix a saved name. The list entry keeps its place and colour, its
   stats move to the new name (added together if the new name has stats
   already, e.g. a typo merged back into the right player), and seats with
   the old name take the new one (commander, colour and the rest stay). */
static uint16_t add16(uint16_t a, uint16_t b) { return a + b > 0xFFFF ? 0xFFFF : (uint16_t)(a + b); }

bool saved_name_rename(const char *from, const char *to)
{
    int i, j, count = saved_count();
    char nm[NAME_LEN];
    user_stat_t *a, *b;
    if (to == NULL || to[0] == '\0' || is_default_name(to)) return false;
    snprintf(nm, sizeof(nm), "%s", to);
    for (i = 0; i < count; i++) if (strcmp(cfg.saved_names[i], from) == 0) break;
    if (i == count) return false;
    if (strcmp(from, nm) == 0) return true;
    for (j = 0; j < count; j++) if (j != i && strcmp(cfg.saved_names[j], nm) == 0) break;
    if (j < count) {                     /* the new name is saved too: one entry, the one higher up */
        int keep = i < j ? i : j, drop = i < j ? j : i;
        int8_t c = cfg.saved_name_colors[j] >= 0 ? cfg.saved_name_colors[j] : cfg.saved_name_colors[i];
        snprintf(cfg.saved_names[keep], NAME_LEN, "%s", nm);
        cfg.saved_name_colors[keep] = c;
        memmove(&cfg.saved_names[drop], &cfg.saved_names[drop + 1], (size_t)(count - 1 - drop) * NAME_LEN);
        memmove(&cfg.saved_name_colors[drop], &cfg.saved_name_colors[drop + 1], (size_t)(count - 1 - drop));
        memset(cfg.saved_names[count - 1], 0, NAME_LEN);
        cfg.saved_name_colors[count - 1] = -1;
    } else {
        snprintf(cfg.saved_names[i], NAME_LEN, "%s", nm);
    }
    a = stat_find(from, false);
    b = stat_find(nm, false);
    if (a != NULL && b != NULL && a != b) {   /* both have stats: add them up, drop the old one */
        b->wins = add16(b->wins, a->wins);
        b->eliminated = add16(b->eliminated, a->eliminated);
        b->scooped = add16(b->scooped, a->scooped);
        int k = (int)(a - cfg.stats);
        memmove(&cfg.stats[k], &cfg.stats[k + 1], (size_t)(cfg.stats_count - 1 - k) * sizeof(user_stat_t));
        cfg.stats_count--;
        memset(&cfg.stats[cfg.stats_count], 0, sizeof(user_stat_t));
    } else if (a != NULL) {                    /* new name (or only its capitals changed) */
        memset(a->name, 0, NAME_LEN);
        snprintf(a->name, NAME_LEN, "%s", nm);
    }
    cmdh_rename(from, nm);
    for (int g = 0; g < GAMES; g++) {    /* seats in both games */
        game_t *G = &games[g];
        for (int p = 0; p < MAX_PLAYERS; p++) {
            if (strcmp(G->names[p], from) == 0) memcpy(G->names[p], nm, NAME_LEN);
            if (strcmp(G->result_name[p], from) == 0) memcpy(G->result_name[p], nm, NAME_LEN);
        }
    }
    settings_changed();
    game_dirty = true;
    game_dirty_mask |= (1u << GAMES) - 1;
    return true;
}

static void name_remember_color(const char *name, int color)
{
    if (is_default_name(name)) return;
    for (int i = 0; i < saved_count(); i++)
        if (strcmp(cfg.saved_names[i], name) == 0) {
            if (cfg.saved_name_colors[i] != color) { cfg.saved_name_colors[i] = (int8_t)color; settings_changed(); }
            return;
        }
}

void rename_seat(int p, const char *name)
{
    char nm[NAME_LEN];
    if (!valid_seat(p) || name == NULL || name[0] == '\0') return;
    snprintf(nm, sizeof(nm), "%s", name);
    /* someone else sits here (or the seat is emptied): their commander goes.
       Naming an empty seat (P1..P8) keeps a commander typed in before. */
    if (strcasecmp(nm, gs.names[p]) != 0 && (is_default_name(nm) || !is_default_name(gs.names[p])))
        memset(gs.cmdr[p], 0, sizeof(gs.cmdr[p]));
    memcpy(gs.names[p], nm, NAME_LEN);
    if (!is_default_name(nm)) {
        /* a commander typed in before the name: theirs now */
        cmdh_remember(nm, gs.cmdr[p][0]);
        if (gs.partner[p]) cmdh_remember(nm, gs.cmdr[p][1]);
        int saved = use_name(nm, current_palette_color(p));
        if (saved >= 0 && saved < palette_count()) {
            gs.color_override[p] = 1;
            gs.color_life[p] = 0;
            gs.color_index[p] = (int8_t)saved;
        }
    }
    changed();
}

/* Randomize seats: each player (name, colour, team, partner) moves to a
   new seat; life and counters stay with the seat (rr_shuffle_seats). */
/* A player changes seats: everything of theirs moves with them (life,
   counters, commander damage dealt and taken, partner, out, team,
   colour, result, clock), and everything that points at a seat
   (monarch, initiative, whose turn, the life log, pass undo) follows.
   Whoever sat at the other seat swaps over. An empty seat (named P1..P8)
   keeps its own number and colour. */
#define SWAP(x, y) do { __typeof__(x) t_ = (x); (x) = (y); (y) = t_; } while (0)
static int swap_map(int s, int a, int b) { return s == a ? b : s == b ? a : s; }
/* a commander-damage source: a seat, or seat + MAX_PLAYERS for its partner */
static int swap_source(int s, int a, int b)
{
    return s >= MAX_PLAYERS ? swap_map(s - MAX_PLAYERS, a, b) + MAX_PLAYERS : swap_map(s, a, b);
}

void swap_seats(int a, int b)
{
    int i;
    char tmp[NAME_LEN];
    if (!valid_seat(a) || !valid_seat(b) || a == b) return;
    memcpy(tmp, gs.names[a], NAME_LEN);
    memcpy(gs.names[a], gs.names[b], NAME_LEN);
    memcpy(gs.names[b], tmp, NAME_LEN);
    SWAP(gs.life[a], gs.life[b]);
    for (i = 0; i < COUNTER_COUNT; i++) SWAP(gs.counters[a][i], gs.counters[b][i]);
    /* commander damage [source][target]: swap the rows, then the columns */
    for (i = 0; i < MAX_PLAYERS; i++) {
        SWAP(gs.cmd[a][i], gs.cmd[b][i]);
        SWAP(gs.cmd_partner[a][i], gs.cmd_partner[b][i]);
    }
    for (i = 0; i < MAX_PLAYERS; i++) {
        SWAP(gs.cmd[i][a], gs.cmd[i][b]);
        SWAP(gs.cmd_partner[i][a], gs.cmd_partner[i][b]);
    }
    SWAP(gs.partner[a], gs.partner[b]);
    SWAP(gs.out[a], gs.out[b]);
    SWAP(gs.out_manual[a], gs.out_manual[b]);
    SWAP(gs.elim[a], gs.elim[b]);
    SWAP(gs.team[a], gs.team[b]);
    SWAP(gs.color_index[a], gs.color_index[b]);
    SWAP(gs.color_override[a], gs.color_override[b]);
    SWAP(gs.color_life[a], gs.color_life[b]);
    SWAP(gs.result[a], gs.result[b]);
    SWAP(gs.result_auto[a], gs.result_auto[b]);
    memcpy(tmp, gs.result_name[a], NAME_LEN);
    memcpy(gs.result_name[a], gs.result_name[b], NAME_LEN);
    memcpy(gs.result_name[b], tmp, NAME_LEN);
    SWAP(gs.player_ms[a], gs.player_ms[b]);
    for (i = 0; i < 5; i++) SWAP(gs.uc_path[a][i], gs.uc_path[b][i]);
    SWAP(gs.uc_depth[a], gs.uc_depth[b]);
    SWAP(gs.uc_done[a], gs.uc_done[b]);
    SWAP(gs.uc_pend[a], gs.uc_pend[b]);
    {
        char ct[2][CMDR_LEN];
        memcpy(ct, gs.cmdr[a], sizeof(ct));
        memcpy(gs.cmdr[a], gs.cmdr[b], sizeof(ct));
        memcpy(gs.cmdr[b], ct, sizeof(ct));
    }
    /* commander damage that knocked someone out names its source seat (+MAX_PLAYERS: partner) */
    for (i = 0; i < MAX_PLAYERS; i++)
        if (gs.elim[i].valid && gs.elim[i].type == EVT_CMD) gs.elim[i].source = (int8_t)swap_source(gs.elim[i].source, a, b);
    /* things that point at a seat */
    gs.monarch = (int8_t)swap_map(gs.monarch, a, b);
    gs.initiative = (int8_t)swap_map(gs.initiative, a, b);
    gs.active = (int8_t)swap_map(gs.active, a, b);
    gs.round_start = (int8_t)swap_map(gs.round_start, a, b);
    for (i = 0; i < gs.pass_undo_n && i < 8; i++) gs.pass_undo[i].player = (int8_t)swap_map(gs.pass_undo[i].player, a, b);
    for (i = 0; i < LOG_MAX; i++) {
        log_entry_t *e = &gs.log[i];
        e->player = (int8_t)swap_map(e->player, a, b);
        if (e->type == EVT_CMD) e->source = (int8_t)swap_source(e->source, a, b);
    }
    /* an empty seat stays "P<its number>" with its own colour */
    for (int k = 0; k < 2; k++) {
        int p = k ? b : a;
        if (is_default_name(gs.names[p])) {
            snprintf(gs.names[p], NAME_LEN, "P%d", p + 1);
            if (!gs.color_override[p]) gs.color_index[p] = (int8_t)p;
        }
    }
    changed();
}

/* A player joins mid-game: a fresh seat (starting life, nothing else)
   goes in at pos, and everyone from pos on moves one seat along with
   everything of theirs (the same as moving seats one step at a time), so
   whose turn it is, the monarch, damage and the life log all follow. */
bool insert_seat(int pos, int life)
{
    int n = game_players(), i, c;
    bool used[MAX_PLAYERS];
    if (n >= MAX_PLAYERS) return false;
    if (pos < 0 || pos > n) pos = n;
    /* the new seat starts as the last one, empty and fresh */
    snprintf(gs.names[n], NAME_LEN, "P%d", n + 1);
    gs.life[n] = (int16_t)clamp_life(life);
    memset(gs.counters[n], 0, sizeof(gs.counters[n]));
    for (i = 0; i < MAX_PLAYERS; i++) {
        gs.cmd[n][i] = gs.cmd[i][n] = 0;
        gs.cmd_partner[n][i] = gs.cmd_partner[i][n] = 0;
    }
    gs.partner[n] = gs.out[n] = gs.out_manual[n] = 0;
    memset(&gs.elim[n], 0, sizeof(gs.elim[n]));
    gs.team[n] = 0;
    gs.color_override[n] = gs.color_life[n] = 0;
    gs.result[n] = gs.result_auto[n] = 0;
    memset(gs.result_name[n], 0, NAME_LEN);
    memset(gs.cmdr[n], 0, sizeof(gs.cmdr[n]));
    gs.player_ms[n] = 0;
    memset(gs.uc_path[n], 0, sizeof(gs.uc_path[n]));
    gs.uc_depth[n] = gs.uc_done[n] = gs.uc_pend[n] = 0;
    cfg.num_players = (uint8_t)(n + 1);
    settings_changed();
    for (i = n; i > pos; i--) swap_seats(i - 1, i);
    /* a seat colour nobody else is using */
    for (i = 0; i < MAX_PLAYERS; i++) used[i] = false;
    for (i = 0; i <= n; i++)
        if (i != pos && !gs.color_override[i] && gs.color_index[i] >= 0 && gs.color_index[i] < MAX_PLAYERS) used[gs.color_index[i]] = true;
    c = used[pos] ? -1 : pos;
    for (i = 0; c < 0 && i < MAX_PLAYERS; i++) if (!used[i]) c = i;
    gs.color_index[pos] = (int8_t)(c < 0 ? pos : c);
    changed();
    return true;
}

void shuffle_seats(void)
{
    int n = game_players(), i, order[MAX_PLAYERS];
    static game_t old;                   /* too big for the stack */
    for (i = 0; i < n; i++) order[i] = i;
    for (i = n - 1; i > 0; i--) {
        int j = (int)(plat_random() % (uint32_t)(i + 1)), t = order[i];
        order[i] = order[j]; order[j] = t;
    }
    memcpy(&old, &gs, sizeof(gs));
    for (i = 0; i < n; i++) {
        int from = order[i];
        memcpy(gs.names[i], old.names[from], NAME_LEN);
        gs.team[i] = old.team[from];
        gs.partner[i] = old.partner[from];
        memcpy(gs.cmdr[i], old.cmdr[from], sizeof(gs.cmdr[i]));
        gs.color_index[i] = old.color_index[from];
        gs.color_override[i] = old.color_override[from];
        gs.color_life[i] = old.color_life[from];
    }
    changed();
}

/* ---------- colours ---------- */
static uint32_t hsv_to_rgb(int hue, int sat, int val)   /* color_hsv_to_rgb */
{
    int h = ((hue % 360) + 360) % 360, s = sat, v = val, r, g, b;
    int region = h / 60, rem = (h % 60) * 255 / 60, vv = v * 255 / 100;
    int p = vv * (100 - s) / 100, q = vv * (100 - (s * rem) / 255) / 100,
        t = vv * (100 - (s * (255 - rem)) / 255) / 100;
    switch (region) {
    case 0: r = vv; g = t; b = p; break;
    case 1: r = q; g = vv; b = p; break;
    case 2: r = p; g = vv; b = t; break;
    case 3: r = p; g = q; b = vv; break;
    case 4: r = t; g = p; b = vv; break;
    default: r = vv; g = p; b = q; break;
    }
    return ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}

static uint32_t lighten(uint32_t rgb)    /* made colours: the vivid shade */
{
    uint32_t r = (rgb >> 16) & 0xFF, g = (rgb >> 8) & 0xFF, b = rgb & 0xFF;
    r += (255 - r) * 3 / 10; g += (255 - g) * 3 / 10; b += (255 - b) * 3 / 10;
    return (r << 16) | (g << 8) | b;
}

int palette_count(void) { return BUILTIN_COLORS + cfg.created_count; }
bool palette_is_created(int i) { return i >= BUILTIN_COLORS && i < palette_count(); }

uint32_t palette_color(int i)
{
    if (palette_is_created(i)) return lighten(cfg.created_colors[i - BUILTIN_COLORS]);
    if (i < 0 || i >= BUILTIN_COLORS) i = 0;
    return builtin_colors[i];
}

const char *palette_name(int i)
{
    static char made[16];
    if (palette_is_created(i)) { snprintf(made, sizeof(made), "My color %d", i - BUILTIN_COLORS + 1); return made; }
    if (i < 0 || i >= BUILTIN_COLORS) i = 0;
    return builtin_names[i];
}

static uint32_t life_tier_color(int life)
{
    int max = cfg.start_life;
    if (life > max) return life_tier_colors[3];
    if (life >= max * 3 / 4) return life_tier_colors[2];
    if (life >= max / 4) return life_tier_colors[1];
    return life_tier_colors[0];
}

uint32_t seat_color(int p)
{
    if (p < 0 || p >= MAX_PLAYERS) return 0x303030;
    if (gs.color_override[p]) return gs.color_life[p] ? life_tier_color(gs.life[p]) : palette_color(gs.color_index[p]);
    int ci = gs.color_index[p];
    return seat_colors[ci >= 0 && ci < MAX_PLAYERS ? ci : p];
}

uint32_t text_color_for(uint32_t bg)
{
    int lum = (int)((bg >> 16) & 0xFF) * 299 + (int)((bg >> 8) & 0xFF) * 587 + (int)(bg & 0xFF) * 114;
    return lum > 128000 ? 0x000000 : 0xFFFFFF;
}

void set_seat_color(int p, int c)
{
    if (!valid_seat(p)) return;
    if (c == -2) {
        gs.color_override[p] = 1;
        gs.color_life[p] = 1;
    } else if (c < 0) {
        gs.color_override[p] = 0;
        gs.color_life[p] = 0;
        name_remember_color(gs.names[p], -1);
    } else if (c < palette_count()) {
        gs.color_override[p] = 1;
        gs.color_life[p] = 0;
        gs.color_index[p] = (int8_t)c;
        name_remember_color(gs.names[p], c);
    }
    changed();
}

int create_color(int p, int hue, int shade)
{
    int i, idx = -1;
    uint32_t rgb;
    if (shade < 0 || shade > 2) shade = 0;
    rgb = hsv_to_rgb(((hue % 360) + 360) % 360, shade_sv[shade][0], shade_sv[shade][1]);
    for (i = 0; i < cfg.created_count; i++) if (cfg.created_colors[i] == rgb) idx = BUILTIN_COLORS + i;
    if (idx < 0) {
        if (cfg.created_count >= CREATED_COLOR_MAX) return -1;
        cfg.created_colors[cfg.created_count] = rgb;
        idx = BUILTIN_COLORS + cfg.created_count++;
        settings_changed();
    }
    if (valid_seat(p)) set_seat_color(p, idx);
    return idx;
}

static int remap(int ref, int deleted) { return ref == deleted ? -1 : ref > deleted ? ref - 1 : ref; }

bool delete_color(int index)
{
    int i, k = index - BUILTIN_COLORS;
    if (k < 0 || k >= cfg.created_count) return false;
    for (i = k; i < cfg.created_count - 1; i++) cfg.created_colors[i] = cfg.created_colors[i + 1];
    cfg.created_count--;
    for (i = 0; i < SAVED_NAMES; i++)
        if (cfg.saved_name_colors[i] >= 0) cfg.saved_name_colors[i] = (int8_t)remap(cfg.saved_name_colors[i], index);
    for (int g = 0; g < GAMES; g++) {    /* seats in both games */
        game_t *G = &games[g];
        for (i = 0; i < MAX_PLAYERS; i++) {
            int ref = remap(G->color_index[i], index);
            if (ref < 0) {
                G->color_index[i] = (int8_t)i;           /* back to the seat colour */
                if (!G->color_life[i]) G->color_override[i] = 0;
            } else {
                G->color_index[i] = (int8_t)ref;
            }
        }
    }
    settings_changed();
    game_dirty = true;
    game_dirty_mask |= (1u << GAMES) - 1;
    return true;
}

/* ---------- turn timer and Turn Tracker (timer.c) ---------- */
static void timer_reset_state(void)
{
    gs.turn = 0;
    gs.active = -1;
    gs.round_start = -1;
    gs.timer_on = 0;
    gs.paused = 0;
    gs.game_ms_base = gs.game_started = gs.turn_started = 0;
    gs.paused_this_ms = gs.round_game_ms = 0;
    memset(gs.player_ms, 0, sizeof(gs.player_ms));
    gs.pass_undo_n = 0;
}

uint32_t game_ms(void)
{
    uint32_t t = gs.game_ms_base;
    if (gs.timer_on && !gs.paused) t += plat_ms() - gs.game_started;
    return t;
}

uint32_t this_turn_ms(void)
{
    if (gs.turn <= 0) return 0;
    if (gs.paused) return gs.paused_this_ms;
    if (!gs.timer_on) return 0;
    return plat_ms() - gs.turn_started;
}

uint32_t round_ms(void)
{
    uint32_t g = game_ms();
    if (gs.turn <= 0) return 0;
    return g > gs.round_game_ms ? g - gs.round_game_ms : 0;
}

uint32_t player_total_ms(int p)
{
    if (p < 0 || p >= MAX_PLAYERS) return 0;
    return gs.player_ms[p] + (p == gs.active ? this_turn_ms() : 0);
}

static void timer_start_fresh(void)
{
    gs.paused = 0;
    gs.pass_undo_n = 0;
    gs.turn = 1;
    gs.game_ms_base = 0;
    gs.round_game_ms = 0;
    gs.game_started = gs.turn_started = plat_ms();
    gs.timer_on = 1;
}

static int next_living_seat(int from)
{
    int n = game_players();
    for (int k = 1; k <= n; k++) {
        int p = (from + k) % n;
        if (!gs.out[p]) return p;
    }
    return from;
}

static void tracker_start(int p)
{
    int n = game_players();
    if (!cfg.turn_tracker || n <= 1) { gs.active = -1; return; }
    if (p < 0 || p >= n || gs.out[p]) p = next_living_seat(n - 1);
    gs.active = (int8_t)p;
    gs.round_start = (int8_t)p;
    memset(gs.player_ms, 0, sizeof(gs.player_ms));
    if (gs.turn <= 0) timer_start_fresh();
}

void tracker_enable(bool on)
{
    cfg.turn_tracker = on;
    settings_changed();
    if (on) tracker_start(0);
    else gs.active = -1;
    changed();
}

void timer_start(void)
{
    if (cfg.turn_tracker) tracker_start(0);
    if (gs.turn <= 0) timer_start_fresh();
    changed();
}

void timer_stop(void) { timer_reset_state(); changed(); }

void timer_pause_toggle(void)
{
    if (gs.turn <= 0) return;
    if (!gs.paused) {
        gs.paused_this_ms = this_turn_ms();
        gs.game_ms_base = game_ms();
        gs.paused = 1;
    } else {
        uint32_t now = plat_ms();
        gs.game_started = now;
        gs.turn_started = now - gs.paused_this_ms;
        gs.paused = 0;
    }
    changed();
}

static void pass_push(void)
{
    if (gs.turn <= 0) return;
    if (gs.pass_undo_n == 8) {
        memmove(&gs.pass_undo[0], &gs.pass_undo[1], sizeof(gs.pass_undo[0]) * 7);
        gs.pass_undo_n--;
    }
    pass_undo_t *u = &gs.pass_undo[gs.pass_undo_n++];
    u->player = gs.active;
    u->turn = gs.turn;
    u->this_ms = this_turn_ms();
    u->round_ms = gs.round_game_ms;
}

/* the initiative holder ventures at the start of their turn (Turn Tracker only) */
static void upkeep_initiative(void)
{
    if (gs.active >= 0 && gs.active == gs.initiative) uc_venture(gs.active);
}

static void turn_begin(void)
{
    gs.game_started = gs.turn_started = plat_ms();
    if (gs.paused) gs.paused_this_ms = 0;
    gs.timer_on = 1;
}

static bool seat_between(int a, int b, int s, int n)   /* s in (a, b] going round */
{
    int da = (s - a + n) % n, db = (b - a + n) % n;
    if (db == 0) db = n;
    return da > 0 && da <= db;
}

void pass_turn(void)
{
    int n = game_players();
    bool new_round = true;
    if (gs.turn <= 0) return;
    pass_push();
    if (gs.active >= 0) {
        if (!cfg.turn_tracker || gs.active >= n) gs.active = -1;
        else {
            int from = gs.active, to = next_living_seat(from);
            gs.player_ms[from] += this_turn_ms();
            if (gs.round_start < 0 || gs.round_start >= n) gs.round_start = (int8_t)from;
            new_round = seat_between(from, to, gs.round_start, n) || to == from;
            gs.active = (int8_t)to;
        }
    }
    gs.game_ms_base = game_ms();
    if (new_round) { gs.turn++; gs.round_game_ms = gs.game_ms_base; }
    turn_begin();
    upkeep_initiative();
    changed();
}

void next_round(void)
{
    int n = game_players();
    if (gs.turn <= 0) return;
    pass_push();
    if (gs.active >= 0 && gs.active < n) {
        gs.player_ms[gs.active] += this_turn_ms();
        if (gs.round_start < 0 || gs.round_start >= n) gs.round_start = gs.active;
        gs.active = (int8_t)(gs.out[gs.round_start] ? next_living_seat(gs.round_start) : gs.round_start);
    }
    gs.game_ms_base = game_ms();
    gs.turn++;
    gs.round_game_ms = gs.game_ms_base;
    turn_begin();
    upkeep_initiative();
    changed();
}

void undo_pass(void)
{
    pass_undo_t *u;
    if (gs.pass_undo_n <= 0 || gs.turn <= 1) return;
    u = &gs.pass_undo[--gs.pass_undo_n];
    gs.active = u->player;
    gs.turn = u->turn;
    gs.round_game_ms = u->round_ms;
    if (gs.active >= 0 && gs.active < MAX_PLAYERS)
        gs.player_ms[gs.active] = gs.player_ms[gs.active] > u->this_ms ? gs.player_ms[gs.active] - u->this_ms : 0;
    if (gs.paused) gs.paused_this_ms = u->this_ms;
    else gs.turn_started = plat_ms() - u->this_ms;
    changed();
}

/* Game > Random first player: the Turn Tracker starts there. */
int random_first_player(void)
{
    int i, n = 0, cand[MAX_PLAYERS];
    for (i = 0; i < game_players(); i++) if (!gs.out[i]) cand[n++] = i;
    if (n == 0) return -1;
    i = cand[plat_random() % (uint32_t)n];
    cfg.turn_tracker = 1;
    settings_changed();
    timer_reset_state();
    tracker_start(i);
    changed();
    return i;
}

/* ---------- new game ---------- */
void game_new(int players, int life)
{
    if (players < 1) players = 1;
    if (players > MAX_PLAYERS) players = MAX_PLAYERS;
    if (life < 1) life = 1;
    if (life > LIFE_MAX) life = LIFE_MAX;
    if (players != cfg.num_players || life != cfg.start_life) {
        cfg.num_players = (uint8_t)players;
        cfg.start_life = (int16_t)life;
        settings_changed();
    }
    game_reset();
    /* start_player_selection_animation, without the animation */
    if (cfg.random_first && game_players() > 1) {
        int i, n = 0, cand[MAX_PLAYERS];
        for (i = 0; i < game_players(); i++) cand[n++] = i;
        tracker_start(cand[plat_random() % (uint32_t)n]);
    } else {
        tracker_start(0);
    }
    changed();
}

/* ---------- planechase (planechase.c) ---------- */
static int deck_pop(void)
{
    int c;
    if (gs.deck_n <= 0) return -1;
    c = gs.deck[0];
    memmove(&gs.deck[0], &gs.deck[1], (size_t)(gs.deck_n - 1));
    gs.deck_n--;
    return c;
}

static void deck_push_bottom(int c)
{
    if (c < 0 || gs.deck_n >= PLANE_CARD_COUNT) return;
    gs.deck[gs.deck_n++] = (uint8_t)c;
}

static void deck_push_top(int c)
{
    if (c < 0 || gs.deck_n >= PLANE_CARD_COUNT) return;
    memmove(&gs.deck[1], &gs.deck[0], (size_t)gs.deck_n);
    gs.deck[0] = (uint8_t)c;
    gs.deck_n++;
}

static int deck_next_plane(void)       /* phenomena passed over go to the bottom */
{
    int guard = PLANE_CARD_COUNT, c;
    while (guard-- > 0 && (c = deck_pop()) >= 0) {
        if (!plane_cards[c].phenomenon) return c;
        deck_push_bottom(c);
    }
    return -1;
}

static bool card_is(int c, const char *name) { return c >= 0 && strcmp(plane_cards[c].name, name) == 0; }

void planes_new_deck(void)
{
    int i;
    for (i = 0; i < PLANE_CARD_COUNT; i++) gs.deck[i] = (uint8_t)i;
    for (i = PLANE_CARD_COUNT - 1; i > 0; i--) {
        int j = (int)(plat_random() % (uint32_t)(i + 1));
        uint8_t t = gs.deck[i]; gs.deck[i] = gs.deck[j]; gs.deck[j] = t;
    }
    gs.deck_n = PLANE_CARD_COUNT;
    gs.in_play[0] = (int16_t)deck_next_plane();
    gs.in_play[1] = -1;
    gs.plane_counters = 0;
    gs.aether = 0;
    gs.rolls_this_turn = 0;
    gs.tunnel_n = 0;
    snprintf(gs.plane_status, sizeof(gs.plane_status), "New planar deck");
}

void planes_ensure(void)
{
    if (gs.in_play[0] < 0 && gs.deck_n == 0) planes_new_deck();
}

static int32_t turn_key(void) { return gs.turn * 16 + (gs.active + 1); }

int planes_roll_cost(void)
{
    if (gs.turn > 0 && turn_key() != gs.rolls_turn_key) {
        gs.rolls_turn_key = turn_key();
        gs.rolls_this_turn = 0;          /* the turn moved on */
    }
    return gs.rolls_this_turn;
}

static void encounter(int c)
{
    gs.in_play[0] = (int16_t)c;
    gs.in_play[1] = -1;
    if (c < 0) return;
    if (card_is(c, "Chaotic Aether")) gs.aether = 1;
    if (card_is(c, "Spatial Merging")) {
        deck_push_bottom(c);
        gs.in_play[0] = (int16_t)deck_next_plane();
        gs.in_play[1] = (int16_t)deck_next_plane();
        snprintf(gs.plane_status, sizeof(gs.plane_status), "Spatial Merging: two planes at once");
    }
}

static void planeswalk(void)
{
    char from[60] = "";
    for (int k = 0; k < 2; k++)
        if (gs.in_play[k] >= 0) {
            if (!plane_cards[gs.in_play[k]].phenomenon) gs.aether = 0;
            if (from[0] == '\0') snprintf(from, sizeof(from), "%s", plane_cards[gs.in_play[k]].name);
            deck_push_bottom(gs.in_play[k]);
            gs.in_play[k] = -1;
        }
    gs.plane_counters = 0;
    gs.tunnel_n = 0;
    snprintf(gs.plane_status, sizeof(gs.plane_status), "Planeswalked from %s", from[0] ? from : "-");
    encounter(deck_pop());
}

static void chaos(void)
{
    int c = gs.in_play[0];
    if (c < 0) return;
    if (card_is(c, "Pools of Becoming")) {
        int k, n = 0, got[3], pos = snprintf(gs.plane_status, sizeof(gs.plane_status), "CHAOS! Pools: ");
        for (k = 0; k < 3 && gs.deck_n > 0; k++) got[n++] = deck_pop();
        for (k = 0; k < n; k++) {
            if (pos < (int)sizeof(gs.plane_status))
                pos += snprintf(gs.plane_status + pos, sizeof(gs.plane_status) - pos, "%s%s", k ? ", " : "", plane_cards[got[k]].name);
            deck_push_bottom(got[k]);
        }
        return;
    }
    if (card_is(c, "Stairs to Infinity") && gs.deck_n > 0) {
        snprintf(gs.plane_status, sizeof(gs.plane_status), "CHAOS! Next planar card: %s (Bottom it, or leave it)",
                 plane_cards[gs.deck[0]].name);
        return;
    }
    snprintf(gs.plane_status, sizeof(gs.plane_status), "CHAOS!%s", gs.in_play[1] >= 0 ? " (both planes)" : "");
}

bool planes_stairs_pending(void)
{
    return card_is(gs.in_play[0], "Stairs to Infinity") && strncmp(gs.plane_status, "CHAOS! Next", 11) == 0;
}

/* Interplanar Tunnel: the next five planes, chosen from on the phone */
static void tunnel_open(void)
{
    gs.tunnel_n = 0;
    while (gs.tunnel_n < 5) {
        int c = deck_next_plane();
        if (c < 0) break;
        gs.tunnel[gs.tunnel_n++] = (int16_t)c;
    }
    snprintf(gs.plane_status, sizeof(gs.plane_status), "Interplanar Tunnel: choose the next plane");
}

static void tunnel_pick(int pick)
{
    int k, found = 0;
    for (k = 0; k < gs.tunnel_n; k++) if (gs.tunnel[k] == pick) found = 1;
    if (!found) return;
    for (k = gs.tunnel_n - 1; k > 0; k--) {     /* the rest: bottom, random order */
        int j = (int)(plat_random() % (uint32_t)(k + 1));
        int16_t t = gs.tunnel[k]; gs.tunnel[k] = gs.tunnel[j]; gs.tunnel[j] = t;
    }
    for (k = 0; k < gs.tunnel_n; k++) if (gs.tunnel[k] != pick) deck_push_bottom(gs.tunnel[k]);
    gs.tunnel_n = 0;
    deck_push_top(pick);
    planeswalk();
}

void planes_op(const char *op, int arg)
{
    int c;
    planes_ensure();
    c = gs.in_play[0];
    if (strcmp(op, "new") == 0) {
        planes_new_deck();
    } else if (strcmp(op, "roll") == 0 || strcmp(op, "die") == 0) {   /* die: a real die, arg = its face */
        uint32_t r = plat_random() % 6;
        int face = r == 0 ? 2 : r == 1 ? 1 : 0;     /* one planeswalk, one chaos, four blank */
        if (op[0] == 'd') {
            if (arg < 0 || arg > 2) return;
            face = arg;
        }
        if ((c >= 0 && plane_cards[c].phenomenon) || gs.tunnel_n) return;
        planes_roll_cost();
        gs.rolls_this_turn++;
        if (face == 0 && gs.aether) face = 1;
        if (face == 2) planeswalk();
        else if (face == 1) chaos();
        else snprintf(gs.plane_status, sizeof(gs.plane_status), "Blank");
    } else if (strcmp(op, "walk") == 0) {
        if (card_is(c, "Interplanar Tunnel")) { if (!gs.tunnel_n) tunnel_open(); }
        else planeswalk();
    } else if (strcmp(op, "pick") == 0) {
        tunnel_pick(arg);
    } else if (strcmp(op, "bottom") == 0) {
        if (planes_stairs_pending() && gs.deck_n > 0) {
            deck_push_bottom(deck_pop());
            snprintf(gs.plane_status, sizeof(gs.plane_status), "Put it on the bottom");
        }
    } else if (strcmp(op, "ctr") == 0) {
        gs.plane_counters++;
    } else if (strcmp(op, "ctr0") == 0) {
        gs.plane_counters = 0;
    } else if (strcmp(op, "cost0") == 0) {
        gs.rolls_this_turn = 0;
        gs.rolls_turn_key = turn_key();
    }
    changed();
}
