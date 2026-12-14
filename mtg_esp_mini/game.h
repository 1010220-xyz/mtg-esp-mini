/* MTG-ESP Mini: the game itself (life, commander damage, counters,
   turns, results, colours, planechase). No Arduino code in here, so the
   same file also runs on a PC for testing (see test/).

   The rules follow MTG-ESP (knobby) so the phone page behaves the same
   on both. */
#ifndef MINI_GAME_H
#define MINI_GAME_H

#include <stdint.h>
#include <stdbool.h>

#define MAX_PLAYERS 10
#define NAME_LEN 16              /* 15 bytes + end */
#define CMDR_LEN 40              /* commander card name: 39 bytes + end */
#define LIFE_MIN -999
#define LIFE_MAX 999
#define COUNTER_COUNT 14         /* see counter names on the phone page */
#define COUNTER_POISON 2
#define COUNTER_ENERGY 4         /* energy and later: 0..255 */
#define COUNTER_BLESSING 7       /* City's Blessing: 0 or 1 */
#define COUNTER_RAD 8
#define COUNTER_SPEED 9          /* speed: 0..4 */
#define COUNTER_CUSTOM 10        /* 10..13: counters the table names itself */
#define CUSTOM_COUNT 4
#define UC_ROOMS 9               /* Undercity: rooms 1..9 (0 = not in it) */
#define UC_THRONE 9
#define LOG_MAX 256
#define SAVED_NAMES 16
#define CREATED_COLOR_MAX 8
#define BUILTIN_COLORS 18
#define STATS_MAX 40
#define TEAM_COUNT 4
#define CLOCK_CHOICES 7
/* Table ends (how the seats sit round the table; the page draws it).
   Odd player counts (cfg.odd_seat): 0 right end, 1 left end, 2 no ends
   with the extra seat on top, 3 no ends with it on the bottom, 4 both
   ends + top, 5 both ends + bottom (0..3 are the old "odd player sits").
   Even counts (cfg.even_seat): 0 no ends, 1 both ends, 2 right end + top,
   3 right end + bottom, 4 left end + top, 5 left end + bottom. */
#define SEAT_CHOICES 6

enum { EVT_LIFE = 0, EVT_CMD = 1, EVT_COUNTER = 2 };
enum { RESULT_NONE = 0, RESULT_ELIMINATED, RESULT_SCOOPED, RESULT_WON };

/* Supplied by the platform (the .ino on the board, test/ on a PC). */
uint32_t plat_ms(void);          /* milliseconds since start */
uint32_t plat_random(void);      /* random 32 bits */

/* ---------- saved settings and lists (kept across games) ---------- */
typedef struct {
    char name[NAME_LEN];
    uint16_t wins, eliminated, scooped, reserved;
} user_stat_t;

typedef struct {
    uint16_t magic, version;
    uint8_t num_players;         /* 1..8 */
    uint8_t clock_choice;        /* index into game_clock_minutes */
    uint8_t auto_eliminate;      /* out at 0 life / 21 commander / 10 poison */
    uint8_t random_first;        /* random first player on a new game */
    uint8_t turn_tracker;
    uint8_t planechase;          /* show Planechase on the Table tab (was a spare byte: old saves read 0 = off) */
    uint8_t odd_seat;            /* odd player count: table ends, see SEAT_* below (was a spare byte: old saves read 0) */
    uint8_t even_seat;           /* even player count: table ends, see SEAT_* below (was a spare byte: old saves read 0 = no ends) */
    int16_t start_life;
    int16_t spare2;
    char saved_names[SAVED_NAMES][NAME_LEN];   /* most recent first */
    int8_t saved_name_colors[SAVED_NAMES];     /* palette index, -1 none */
    uint8_t created_count;
    uint8_t spare3[3];
    uint32_t created_colors[CREATED_COLOR_MAX];  /* 0xRRGGBB */
    uint16_t stats_count, spare4;
    user_stat_t stats[STATS_MAX];
} settings_t;

/* ---------- the game in progress ---------- */
typedef struct {
    uint32_t ts;                 /* plat_ms() when it happened */
    int8_t player;
    int8_t source;               /* commander damage: source seat (+MAX_PLAYERS = partner); counter: type */
    uint8_t type;                /* EVT_* */
    int16_t delta;               /* life change (commander damage: negative) */
} log_entry_t;

typedef struct {
    uint8_t valid, type;
    int8_t source;
    int16_t delta;
} elim_action_t;

typedef struct {
    int8_t player;
    int16_t turn;
    uint32_t this_ms, round_ms;
} pass_undo_t;

typedef struct {
    uint16_t magic, version;
    /* seats */
    char names[MAX_PLAYERS][NAME_LEN];
    int16_t life[MAX_PLAYERS];
    int16_t counters[MAX_PLAYERS][COUNTER_COUNT];
    int16_t cmd[MAX_PLAYERS][MAX_PLAYERS];          /* [source][target] */
    int16_t cmd_partner[MAX_PLAYERS][MAX_PLAYERS];
    uint8_t partner[MAX_PLAYERS];
    uint8_t out[MAX_PLAYERS];
    uint8_t out_manual[MAX_PLAYERS];
    elim_action_t elim[MAX_PLAYERS];
    uint8_t team[MAX_PLAYERS];                     /* 0 none, 1..4 = A..D */
    int8_t color_index[MAX_PLAYERS];               /* palette (or seat colour) */
    uint8_t color_override[MAX_PLAYERS];
    uint8_t color_life[MAX_PLAYERS];
    uint8_t result[MAX_PLAYERS];
    uint8_t result_auto[MAX_PLAYERS];
    char result_name[MAX_PLAYERS][NAME_LEN];
    /* table */
    int8_t monarch, initiative, day_night, spare;
    /* each seat's commander and partner card names ("" = not set); they stay
       with the player across games and seat moves */
    char cmdr[MAX_PLAYERS][2][CMDR_LEN];
    /* custom counters: the names are the table's, kept across games ("" = unused) */
    char custom_names[CUSTOM_COUNT][NAME_LEN];
    /* Undercity (the initiative's dungeon), per seat */
    uint8_t uc_path[MAX_PLAYERS][5];   /* rooms entered in this run, in order */
    uint8_t uc_depth[MAX_PLAYERS];     /* how many of uc_path are used */
    uint8_t uc_done[MAX_PLAYERS];      /* dungeons completed */
    uint8_t uc_pend[MAX_PLAYERS];      /* ventures waiting for a room choice */
    /* turn timer and Turn Tracker */
    int16_t turn;                /* 0 = off */
    int8_t active;               /* whose turn (-1 = not tracking) */
    int8_t round_start;
    uint8_t timer_on, paused, spare2[2];
    uint32_t game_ms_base;       /* game clock up to game_started */
    uint32_t game_started;       /* plat_ms() the game clock last (re)started */
    uint32_t turn_started;       /* plat_ms() the current turn started */
    uint32_t paused_this_ms;
    uint32_t round_game_ms;      /* game clock when this round began */
    uint32_t player_ms[MAX_PLAYERS];
    pass_undo_t pass_undo[8];
    int8_t pass_undo_n, spare3[3];
    /* life log: life chart and undo */
    int16_t log_count, log_head;
    log_entry_t log[LOG_MAX];
    /* planechase */
    uint8_t deck[86];
    int16_t deck_n;
    int16_t in_play[2];
    int16_t plane_counters;
    uint8_t aether, spare4;
    int16_t rolls_this_turn;
    int32_t rolls_turn_key;
    int16_t tunnel[5];
    int16_t tunnel_n;
    char plane_status[160];
} game_t;

/* ---------- two games on one board ----------
   The board holds two games, A (0) and B (1), for when the group splits
   into two tables. `gs` is whichever game is selected; the game rules
   below always work on it. Outside a phone request game A is selected.
   Board-wide (shared by both): saved names, stats, made colours.
   Per game: the setup and game options below, kept in cfg for the
   selected game (so cfg's saved format is unchanged; game A's are the
   ones saved in cfg, game B's in its own small save). */
#define GAMES 2
typedef struct {
    uint16_t magic, version;
    uint8_t num_players, clock_choice, auto_eliminate, random_first;
    uint8_t turn_tracker, planechase, odd_seat;
    uint8_t enabled;             /* game B only: the second game is on */
    int16_t start_life;
    uint8_t even_seat;           /* was a spare byte: old saves read 0 = no ends */
    uint8_t spare[1];
} game_opts_t;

extern settings_t cfg;
extern game_t games[GAMES];
extern game_t *gp;
#define gs (*gp)
void game_select(int g);                  /* 0 = A, 1 = B */
int  game_selected(void);
bool game_b_on(void);
void game_b_enable(bool on);              /* turning it on starts game B fresh with A's setup */
bool game_b_opts_load(const void *buf, uint32_t len);
void game_b_opts_image(game_opts_t *out); /* B's options to save (any game selected) */
extern volatile uint8_t game_dirty_mask;  /* bit 0 = game A needs saving, bit 1 = game B */

/* Game B's save is packed small: the board's storage (20 KB) holds game A
   full size and needs room for a fresh copy of it each time it's saved.
   Packing squeezes out runs of zero bytes and keeps only the newest
   life-log entries (in memory the log is full size). */
#define GAME_PACK_MAX 1536
uint32_t game_pack(uint8_t *out, uint32_t max);   /* the selected game; 0 if it can't fit */
bool game_unpack(const uint8_t *in, uint32_t len); /* into the selected game */
extern const int game_clock_minutes[CLOCK_CHOICES];

/* ---------- start-up / saving ---------- */
void game_defaults(void);                 /* fresh settings and both games; selects A */
bool game_settings_load(const void *buf, uint32_t len);
bool game_load(const void *buf, uint32_t len);   /* into the selected game; restores clocks/log ages */
void game_save_image(game_t *out);        /* the selected game, with times turned into ages */
extern volatile bool game_dirty, settings_dirty;

/* ---------- game ---------- */
int  game_players(void);
void game_new(int players, int life);     /* setup change or plain restart */
void life_change(int p, int delta);
void group_change(int mode, int me, int delta);   /* 0 opponents, 1 all but me, 2 all */
void cmd_damage(int source, int target, bool partner, int delta);
void counter_change(int p, int type, int delta);
bool undo_last_life(void);
void set_partner(int p, bool on);
void knock_out(int p);
void bring_back(int p);
void set_result(int p, int result);
void set_team(int p, int team);
void set_monarch(int p);
void set_initiative(int p);
void set_day_night(int v);
void rename_seat(int p, const char *name);
void shuffle_seats(void);
void swap_seats(int a, int b);          /* a player moves seats, with everything */
bool insert_seat(int pos, int life);    /* a player joins mid-game at seat pos (0..players); false if full */
void set_custom_name(int k, const char *name);  /* k 0..3; "" removes it */
void set_commander(int p, int k, const char *name);   /* k 0 commander, 1 partner; "" clears */

/* ---------- Undercity ---------- */
int  uc_room(int p);                      /* 0 = not in the dungeon */
int  uc_next(int room, int out[2]);       /* rooms you can go to next */
void uc_venture(int p);                   /* initiative, upkeep, "venture into Undercity" */
bool uc_choose(int p, int room);          /* go to this room (a waiting choice or a manual venture) */
void uc_back(int p);                      /* undo the last room */
void uc_skip(int p);                      /* drop waiting ventures */

/* ---------- turns ---------- */
uint32_t game_ms(void);
uint32_t this_turn_ms(void);
uint32_t round_ms(void);
uint32_t player_total_ms(int p);
void timer_start(void);                   /* "Start timer" */
void timer_stop(void);
void timer_pause_toggle(void);
void pass_turn(void);
void next_round(void);
void undo_pass(void);
void tracker_enable(bool on);
int  random_first_player(void);           /* -1 if nobody is left */

/* ---------- colours ---------- */
uint32_t seat_color(int p);               /* 0xRRGGBB shown for the seat */
uint32_t text_color_for(uint32_t bg);
int  palette_count(void);
uint32_t palette_color(int i);
const char *palette_name(int i);          /* static buffer for made colours */
bool palette_is_created(int i);
void set_seat_color(int p, int choice);   /* -1 seat default, -2 life colour, else palette */
int  create_color(int p, int hue, int shade);   /* palette index, -1 if full */
bool delete_color(int i);

/* ---------- stats ---------- */
const user_stat_t *stats_sorted(int i);
void stats_reset(void);                   /* every player's stats back to nothing */
void saved_names_clear(void);             /* forget every saved name (seats keep theirs) */
bool saved_name_delete(const char *name); /* forget one saved name */
bool saved_name_rename(const char *from, const char *to);  /* fix a saved name: list, stats and seats */

/* Commander history: the commanders (and partners) each player has used,
   newest first, offered as quick picks on the Commander screen. Kept by
   player name (capitals don't matter), shared by both games, saved as its
   own small key ("cmdh") so the settings and game saves don't change.
   The 20 KB settings storage is nearly full (game A needs room for a
   second copy each save), so the save is capped at CMDH_SAVE_MAX bytes:
   when it's full, the oldest players' oldest commanders aren't saved
   (they're still offered until the board restarts). */
#define CMDH_PLAYERS 16           /* players remembered (most recent first) */
#define CMDH_PER 4                /* commanders per player (newest first) */
#define CMDH_SAVE_MAX 512
typedef struct {
    char name[NAME_LEN];          /* player; "" = unused */
    char card[CMDH_PER][CMDR_LEN];  /* "" = unused */
} cmdh_entry_t;
extern cmdh_entry_t cmdh[CMDH_PLAYERS];
extern volatile bool cmdh_dirty;
void cmdh_remember(const char *player, const char *card);
const cmdh_entry_t *cmdh_find(const char *player);    /* NULL if none */
bool cmdh_forget_card(const char *player, const char *card);
void cmdh_forget(const char *player);
void cmdh_clear(void);
uint32_t cmdh_pack(uint8_t *out, uint32_t max);       /* 0 = nothing to save */
void cmdh_load(const uint8_t *in, uint32_t len);

/* ---------- planechase ---------- */
void planes_ensure(void);
void planes_op(const char *op, int arg);  /* new roll walk bottom ctr ctr0 cost0 pick */
int  planes_roll_cost(void);
bool planes_stairs_pending(void);

#endif
