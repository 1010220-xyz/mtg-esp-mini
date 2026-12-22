/* 7" table display: reading the host's /state answer and drawing it.
   No Arduino code in here, so the same file runs on a PC (test/). */
#ifndef TABLE7_TABLE_H
#define TABLE7_TABLE_H
#include <stddef.h>
#include <stdint.h>
#include <string>
#include <vector>

#define SCR_W 800
#define SCR_H 480
#define T_PLAYERS 10
#define T_COUNTERS 14

struct player_t {
    std::string name, cm[2];         /* cm: commander, partner */
    int life, r, uc, up;             /* r: result (3 = won); uc / up: Undercity room / choice waiting */
    int c[T_COUNTERS];
    int dmg, dmg_from;               /* most commander damage taken from one commander, and whose */
    uint32_t color, text, t;         /* 0xRRGGBB; t: this player's clock, ms */
    bool out, pt;
    char team;                       /* 'A'..'D' or 0 */
};

struct table_t {
    int n;
    int turn, active, clock, monarch, initiative, dn, odd, even, g;
    uint32_t this_ms, round_ms, game_ms;
    bool paused, tracker, two;
    std::string cn[4];               /* custom counter names */
    player_t p[T_PLAYERS];
};

/* Reads a /state answer. False (and out untouched) if it isn't one from
   MTG-ESP Mini. Unknown fields are skipped, so newer hosts still work. */
bool table_parse(const char *s, size_t len, table_t &out);

/* Seat rectangles on a 320x240 table, same as LY() in the phone page. */
struct rect_t { int x, y, w, h; };
void table_layout(int n, int odd, int even, rect_t *out);

struct view_t {
    bool flip;                       /* the whole picture turned round */
    bool face;                       /* each seat's text faces its player */
    std::string note;                /* shown in the middle strip in place of the turn ("" = none) */
    std::string join;                /* how phones join, shown while no timer runs */
};

struct button_t { rect_t r; std::string label; bool strong; };

class screen_t {
public:
    /* both buffers hold SCR_W * SCR_H pixels (RGB565) */
    screen_t(uint16_t *frame, uint16_t *work) : fb(frame), wk(work), last_view(-1) {}
    uint16_t *fb;
    /* draws what changed; the areas to send to the panel */
    std::vector<rect_t> draw_table(const table_t &t, const view_t &v);
    /* a full screen of text and buttons (menu, connecting, Wi-Fi setup) */
    std::vector<rect_t> draw_page(const std::string &title, const std::vector<std::string> &lines,
                                  const std::vector<button_t> &buttons, bool flip);
private:
    uint16_t *wk;
    int last_view;
    std::string keys[T_PLAYERS + 1], page_key;
};
#endif
