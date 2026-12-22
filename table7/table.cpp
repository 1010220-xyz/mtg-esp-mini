#include "table.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>

/* ---------- reading the host's answer (JSON) ---------- */
namespace {
struct reader {
    const char *s, *e;
    bool ok;
    int depth;
    reader(const char *a, size_t n) : s(a), e(a + n), ok(true), depth(0) {}
    void ws() { while (s < e && (*s == ' ' || *s == '\n' || *s == '\r' || *s == '\t')) s++; }
    bool take(char c) { ws(); if (s < e && *s == c) { s++; return true; } return false; }
    bool need(char c) { if (!take(c)) ok = false; return ok; }
    std::string str()
    {
        std::string o;
        if (!need('"')) return o;
        while (s < e && *s != '"') {
            char c = *s++;
            if (c == '\\' && s < e) {
                c = *s++;
                if (c == 'n' || c == 't' || c == 'r') c = ' ';
                else if (c == 'u') { s += std::min<long>(4, e - s); c = '?'; }
            }
            o += c;
        }
        if (s >= e) ok = false; else s++;
        return o;
    }
    long num()                       /* also true / false / null */
    {
        ws();
        if (s < e && (*s == 't' || *s == 'f' || *s == 'n')) {
            bool v = *s == 't';
            while (s < e && *s >= 'a' && *s <= 'z') s++;
            return v;
        }
        bool neg = s < e && *s == '-';
        if (neg) s++;
        if (s >= e || *s < '0' || *s > '9') { ok = false; return 0; }
        unsigned long long v = 0;
        while (s < e && *s >= '0' && *s <= '9') { if (v < 0xFFFFFFFFull) v = v * 10 + (*s - '0'); s++; }
        while (s < e && (*s == '.' || *s == 'e' || *s == 'E' || *s == '+' || *s == '-' || (*s >= '0' && *s <= '9'))) s++;
        if (v > 0x7FFFFFFF) v = 0x7FFFFFFF;
        return neg ? -(long)v : (long)v;
    }
    void skip()
    {
        ws();
        if (s >= e || ++depth > 12) { ok = false; return; }
        if (*s == '"') str();
        else if (*s == '{' || *s == '[') {
            bool obj = *s == '{';
            char end = obj ? '}' : ']';
            s++;
            if (!take(end)) do {
                if (obj) { str(); need(':'); }
                if (ok) skip();
            } while (ok && take(','));
            else { depth--; return; }
            need(end);
        } else num();
        depth--;
    }
    /* f(key) reads each value */
    template <class F> void object(F f)
    {
        if (!need('{') || take('}')) return;
        do { std::string k = str(); if (need(':')) f(k); } while (ok && take(','));
        need('}');
    }
    template <class F> void array(F f)
    {
        int i = 0;
        if (!need('[') || take(']')) return;
        do f(i++); while (ok && take(','));
        need(']');
    }
};

uint32_t hex_color(const std::string &h) { return h.size() == 7 ? (uint32_t)strtoul(h.c_str() + 1, NULL, 16) : 0x444444; }

void read_player(reader &r, player_t &p)
{
    r.object([&](const std::string &k) {
        if (k == "name") p.name = r.str();
        else if (k == "life") p.life = (int)r.num();
        else if (k == "out") p.out = r.num() != 0;
        else if (k == "color") p.color = hex_color(r.str());
        else if (k == "text") p.text = hex_color(r.str());
        else if (k == "team") { std::string t = r.str(); p.team = t.empty() ? 0 : t[0]; }
        else if (k == "t") p.t = (uint32_t)r.num();
        else if (k == "pt") p.pt = r.num() != 0;
        else if (k == "r") p.r = (int)r.num();
        else if (k == "uc") p.uc = (int)r.num();
        else if (k == "up") p.up = (int)r.num();
        else if (k == "c") r.array([&](int i) { int v = (int)r.num(); if (i < T_COUNTERS) p.c[i] = v; });
        else if (k == "cm") r.array([&](int i) { std::string t = r.str(); if (i < 2) p.cm[i] = t; });
        else if (k == "cmd") r.array([&](int from) {
            r.array([&](int) { int v = (int)r.num(); if (v > p.dmg) { p.dmg = v; p.dmg_from = from; } });
        });
        else r.skip();
    });
}
}

bool table_parse(const char *s, size_t len, table_t &out)
{
    reader r(s, len);
    table_t t = table_t();
    bool players = false, mini = false;
    t.active = t.monarch = t.initiative = -1;
    r.object([&](const std::string &k) {
        if (k == "turn") t.turn = (int)r.num();
        else if (k == "active") t.active = (int)r.num();
        else if (k == "clock") t.clock = (int)r.num();
        else if (k == "monarch") t.monarch = (int)r.num();
        else if (k == "initiative") t.initiative = (int)r.num();
        else if (k == "dn") t.dn = (int)r.num();
        else if (k == "odd") t.odd = (int)r.num();
        else if (k == "even") t.even = (int)r.num();
        else if (k == "g") t.g = (int)r.num();
        else if (k == "two") { t.two = r.num() != 0; mini = true; }
        else if (k == "this_ms") t.this_ms = (uint32_t)r.num();
        else if (k == "round_ms") t.round_ms = (uint32_t)r.num();
        else if (k == "game_ms") t.game_ms = (uint32_t)r.num();
        else if (k == "paused") t.paused = r.num() != 0;
        else if (k == "tracker") t.tracker = r.num() != 0;
        else if (k == "cn") r.array([&](int i) { std::string c = r.str(); if (i < 4) t.cn[i] = c; });
        else if (k == "players") {
            players = true;
            r.array([&](int i) { if (i < T_PLAYERS) { read_player(r, t.p[i]); t.n = i + 1; } else r.skip(); });
        }
        else r.skip();
    });
    if (!r.ok || !players || !mini || t.n < 1) return false;
    out = t;
    return true;
}

/* ---------- seats (a copy of LY() in page.h; test_table.py compares them) ---------- */
static int jround(int a, int b) { return (2 * a + b) / (2 * b); }    /* Math.round(a / b) */

static int seat_row(rect_t *o, int m, int y, bool rev, int x0, int x1)
{
    for (int i = 0; i < m; i++) {
        int x = x0 + jround(i * (x1 - x0), m), xe = x0 + jround((i + 1) * (x1 - x0), m);
        rect_t r = {x, y, xe - x, 120};
        o[rev ? m - 1 - i : i] = r;
    }
    return m;
}

void table_layout(int n, int odd, int even, rect_t *o)
{
    static const int8_t sco[6][2] = {{2,0},{1,0},{0,0},{0,1},{3,0},{3,1}}, sce[6][2] = {{0,0},{3,0},{2,0},{2,1},{1,0},{1,1}};
    if (n <= 1) { rect_t r = {0, 0, 320, 240}; o[0] = r; return; }
    if (n == 2) { rect_t a = {0, 0, 320, 120}, b = {0, 120, 320, 120}; o[0] = a; o[1] = b; return; }
    bool od = n % 2 == 1;
    int v = od ? odd : even;
    if (v < 0 || v > 5) v = 0;
    int e = od ? sco[v][0] : sce[v][0], b = od ? sco[v][1] : sce[v][1];
    int ne = e == 3 ? 2 : e ? 1 : 0;
    if (n - ne < 2) e = ne = 0;
    if (od && (e == 1 || e == 2)) {          /* one end seat: the page's fixed widths */
        static const int endw[5] = {0, 120, 100, 80, 64};
        int k = (n - 1) / 2, E = endw[k], at = 0;
        int x0 = e == 1 ? E : 0, x1 = e == 1 ? 320 : 320 - E;
        at += seat_row(o, k, 0, false, x0, x1);
        rect_t end = {e == 1 ? 0 : 320 - E, 0, E, 240};
        if (e == 2) o[at++] = end;
        at += seat_row(o + at, k, 120, true, x0, x1);
        if (e == 1) o[at] = end;
        return;
    }
    int r = n - ne, top = b ? r / 2 : (r + 1) / 2, bot = r - top, at = 0;
    int E = ne ? std::min(120, jround(320, std::max(top, bot) + ne)) : 0;
    int x0 = e & 1 ? E : 0, x1 = e & 2 ? 320 - E : 320;
    at += seat_row(o, top, 0, false, x0, x1);
    if (e & 2) { rect_t q = {320 - E, 0, E, 240}; o[at++] = q; }
    at += seat_row(o + at, bot, 120, true, x0, x1);
    if (e & 1) { rect_t q = {0, 0, E, 240}; o[at] = q; }
}

/* ---------- drawing ---------- */
struct glyph_t { uint32_t off; uint16_t cp; uint8_t w, h; int8_t x; uint8_t y, adv; };
struct font_t { const uint8_t *px; const glyph_t *g; int n, h; };
#include "font_data.h"

namespace {
struct canvas { uint16_t *px; int w, h; };

uint16_t c565(uint32_t c) { return (uint16_t)((c >> 8 & 0xF800) | (c >> 5 & 0x07E0) | (c >> 3 & 0x001F)); }
uint32_t mix(uint32_t a, uint32_t b, int k)      /* k/16 of a over b */
{
    uint32_t o = 0;
    for (int s = 0; s < 24; s += 8) o |= (((a >> s & 255) * k + (b >> s & 255) * (16 - k)) / 16) << s;
    return o;
}

void fill(canvas &c, int x, int y, int w, int h, uint32_t col)
{
    uint16_t v = c565(col);
    int x1 = std::min(c.w, x + w), y1 = std::min(c.h, y + h);
    x = std::max(0, x);
    for (y = std::max(0, y); y < y1; y++) for (int i = x; i < x1; i++) c.px[y * c.w + i] = v;
}

const glyph_t *find(const font_t &f, uint32_t cp)
{
    int a = 0, b = f.n - 1;
    while (a <= b) {
        int m = (a + b) / 2;
        if (f.g[m].cp == cp) return &f.g[m];
        if (f.g[m].cp < cp) a = m + 1; else b = m - 1;
    }
    return NULL;
}

uint32_t next_cp(const std::string &s, size_t &i)
{
    unsigned char c = (unsigned char)s[i++];
    int k = c < 0x80 ? 0 : (c >> 5) == 6 ? 1 : (c >> 4) == 14 ? 2 : (c >> 3) == 30 ? 3 : 0;
    uint32_t cp = k == 0 ? c : k == 1 ? c & 31u : k == 2 ? c & 15u : c & 7u;
    while (k-- > 0 && i < s.size()) cp = cp << 6 | ((unsigned char)s[i++] & 63u);
    return cp;
}
const glyph_t *glyph(const font_t &f, uint32_t cp)   /* a letter the font doesn't have: "?" */
{
    const glyph_t *g = find(f, cp);
    return g ? g : find(f, '?');
}

int text_w(const font_t &f, const std::string &s)
{
    int w = 0;
    for (size_t i = 0; i < s.size();) { const glyph_t *g = glyph(f, next_cp(s, i)); if (g) w += g->adv; }
    return w;
}

std::string fit(const font_t &f, const std::string &s, int w)
{
    if (text_w(f, s) <= w) return s;
    std::string o = s;
    while (!o.empty()) {
        while (!o.empty() && ((unsigned char)o.back() & 0xC0) == 0x80) o.pop_back();
        if (!o.empty()) o.pop_back();
        while (!o.empty() && o.back() == ' ') o.pop_back();
        if (text_w(f, o + "\u2026") <= w) return o + "\u2026";
    }
    return "";
}

void text(canvas &c, const font_t &f, int x, int y, const std::string &s, uint32_t fg, uint32_t bg)
{
    uint16_t ramp[16];
    for (int k = 0; k < 16; k++) ramp[k] = c565(mix(fg, bg, k == 15 ? 16 : k));
    for (size_t i = 0; i < s.size();) {
        const glyph_t *g = glyph(f, next_cp(s, i));
        if (!g) continue;
        const uint8_t *p = f.px + g->off;
        int stride = (g->w + 1) / 2;
        for (int r = 0; r < g->h; r++) for (int q = 0; q < g->w; q++) {
            int a = p[r * stride + q / 2] >> (q & 1 ? 0 : 4) & 15;
            int px = x + g->x + q, py = y + g->y + r;
            if (a && px >= 0 && py >= 0 && px < c.w && py < c.h) c.px[py * c.w + px] = ramp[a];
        }
        x += g->adv;
    }
}
void centre(canvas &c, const font_t &f, int cx, int y, const std::string &s, uint32_t fg, uint32_t bg)
{
    text(c, f, cx - text_w(f, s) / 2, y, s, fg, bg);
}

std::string num(long v) { char b[16]; snprintf(b, sizeof(b), "%ld", v); return b; }
std::string clock_text(uint32_t ms)
{
    char b[24];
    unsigned s = ms / 1000;
    if (s >= 3600) snprintf(b, sizeof(b), "%uh%02u", s / 3600, s / 60 % 60);
    else snprintf(b, sizeof(b), "%u:%02u", s / 60, s % 60);
    return b;
}
std::string life_text(int v) { return v < 0 ? "\u2212" + num(-v) : num(v); }

/* the most urgent first; small: short words for a narrow seat */
std::vector<std::string> badges(const table_t &t, int i, bool small = false)
{
    static const char *const cn[] = {"Cmdr tax", "Partner tax", "Poison", "Experience", "Energy", "Storm", "Treasure", "City", "Rad", "Speed"};
    static const char *const room[] = {"", "Entrance", "Forge", "Well", "Trap", "Arena", "Stash", "Archives", "Catacombs", "Throne"};
    const player_t &p = t.p[i];
    std::vector<std::string> b;
    if (p.r == 3) b.push_back("Won");
    else if (p.r == 2) b.push_back("Scooped");
    else if (p.out) b.push_back("Out");
    if (p.dmg > 0) {
        bool known = !small && p.dmg_from >= 0 && p.dmg_from < t.n;
        b.push_back("Cmdr " + num(p.dmg) + (known ? " from " + t.p[p.dmg_from].name : ""));
    }
    if (p.c[2] > 0) b.push_back("Poison " + num(p.c[2]));
    if (p.c[8] > 0) b.push_back("Rad " + num(p.c[8]));
    if (t.monarch == i) b.push_back(small ? "\u265B" : "\u265B Monarch");
    if (t.initiative == i) b.push_back(small ? "Init" : "Initiative");
    if (p.up > 0) b.push_back(small ? "UC: pick!" : "Undercity: pick a room");
    else if (p.uc > 0 && p.uc <= 9) b.push_back(std::string(small ? "UC: " : "Undercity: ") + room[p.uc]);
    for (int k = 0; k < T_COUNTERS; k++) {
        if (p.c[k] <= 0 || k == 2 || k == 8) continue;
        std::string nm = k < 10 ? cn[k] : t.cn[k - 10];
        if (!nm.empty()) b.push_back(k == 7 ? nm : nm + " " + num(p.c[k]));
    }
    return b;
}

/* one seat, drawn upright; the caller turns it to face its player */
void draw_seat(canvas &c, const table_t &t, int i)
{
    const player_t &p = t.p[i];
    const int w = c.w, h = c.h;
    uint32_t bg = p.color, fg = p.text;
    if (p.out) { bg = mix(bg, 0x0D0D12, 5); fg = 0x9A9AA5; }
    fill(c, 0, 0, w, h, 0);
    fill(c, 2, 2, w - 4, h - 4, bg);
    bool on = t.active == i && t.turn > 0;
    if (on) { fill(c, 2, 2, w - 4, h - 4, 0xFFFFFF); fill(c, 9, 9, w - 18, h - 18, bg); }

    /* a seat at the end of the table is wide and low when it faces its
       player: the life goes on the left, everything else beside it */
    const bool side = h < 180 && w > 2 * h;
    const int tx0 = side ? w * 2 / 5 : 0, tw = w - tx0, cx = tx0 + tw / 2, in = tw - 28;
    const font_t &fn = tw >= 190 && h >= 150 ? text30 : text22, &fs = tw >= 150 ? text22 : text16;
    std::string nm = (on ? "\u25B6 " : "") + p.name + (p.team ? std::string(" (") + p.team + ")" : "");
    centre(c, fn, cx, 12, fit(fn, nm, in), fg, bg);
    int top = 12 + fn.h, bot = h - 12;

    std::string cm = p.cm[0];
    if (p.pt && !p.cm[1].empty()) cm += (cm.empty() ? "" : " + ") + p.cm[1];
    if (!cm.empty()) { bot -= text16.h; centre(c, text16, cx, bot, fit(text16, cm, in), fg, bg); bot -= 2; }

    /* Lines between the name and the commander: this player's time and the
       badges ("+N" when they don't all fit). A running total of time gives
       up its line when the badges need it; a countdown never does. */
    const bool timed = t.tracker && t.turn > 0;
    std::vector<std::string> b = badges(t, i, tw < 260), line;
    size_t room = side ? (size_t)std::max(1, (bot - top) / fs.h) : h > 300 ? 6 : 3;
    if (!timed && !side && room == 3) room = 2;
    for (int go = 0; go < 2; go++) {
        size_t maxl = room - (timed && (go == 0 || t.clock > 0) ? 1 : 0), k = 0;
        line.clear();
        while (k < b.size() && line.size() < maxl) {
            std::string l = b[k++];
            bool last = line.size() + 1 == maxl;
            while (k < b.size() && text_w(fs, l + " \u00B7 " + b[k] + (last && k + 1 < b.size() ? " +9" : "")) <= in) l += " \u00B7 " + b[k++];
            if (last && k < b.size()) { std::string m = " +" + num((long)(b.size() - k)); l = fit(fs, l, in - text_w(fs, m)) + m; }
            line.push_back(l);
        }
        if (timed && (go == 0 || t.clock > 0) && (k == b.size() || t.clock > 0)) {
            uint32_t lim = (uint32_t)t.clock * 60000u, v = t.clock > 0 ? (p.t < lim ? lim - p.t : 0) : p.t;
            line.insert(line.begin(), clock_text(v));
            break;
        }
        if (k == b.size()) break;
    }
    for (size_t q = line.size(); q-- > 0;) { bot -= fs.h; centre(c, fs, cx, bot, fit(fs, line[q], in), fg, bg); }

    int lx = w / 2, lw = in;
    if (side) { lx = tx0 / 2 + 6; lw = tx0 - 20; top = 8; bot = h - 8; }
    static const font_t *const sizes[] = {&num168, &num124, &num90, &num66, &num48};
    std::string life = life_text(p.life);
    const font_t *f = &num48;
    for (int q = 0; q < 5; q++) if (sizes[q]->h <= bot - top - 8 && text_w(*sizes[q], life) <= lw) { f = sizes[q]; break; }
    centre(c, *f, lx, top + (bot - top - f->h) / 2, life, fg, bg);
}

/* puts a drawn piece on the screen: turn 0 upright, 1 clockwise, 2 upside
   down, 3 anticlockwise; r is where it goes, before `flip` */
rect_t place(uint16_t *fb, const canvas &c, rect_t r, int turn, bool flip)
{
    if (flip) { r.x = SCR_W - r.x - r.w; r.y = SCR_H - r.y - r.h; turn ^= 2; }
    for (int y = 0; y < r.h; y++) {
        uint16_t *d = fb + (r.y + y) * SCR_W + r.x;
        if (turn == 0) memcpy(d, c.px + y * c.w, (size_t)r.w * 2);
        else if (turn == 2) { const uint16_t *s = c.px + (c.h - 1 - y) * c.w + c.w - 1; for (int x = 0; x < r.w; x++) d[x] = *s--; }
        else if (turn == 1) for (int x = 0; x < r.w; x++) d[x] = c.px[(c.h - 1 - x) * c.w + y];
        else for (int x = 0; x < r.w; x++) d[x] = c.px[x * c.w + c.w - 1 - y];
    }
    return r;
}

const int STRIP = 44;

void draw_strip(canvas &c, const table_t &t, const view_t &v)
{
    const uint32_t bg = v.note.empty() ? 0x15151F : 0x5A1A1A, fg = 0xFFFFFF, dimc = 0xB8B8C8;
    const int w = c.w, y = (c.h - text22.h) / 2;
    fill(c, 0, 0, w, c.h, bg);
    std::string game = t.two ? (t.g ? "Game B" : "Game A") : "";
    if (!v.note.empty()) { centre(c, text22, w / 2, y, fit(text22, v.note, w - 24), fg, bg); return; }
    if (t.turn <= 0) {
        std::string s = game.empty() ? v.join : v.join.empty() ? game : game + " \u00B7 " + v.join;
        centre(c, text22, w / 2, y, fit(text22, s, w - 24), dimc, bg);
        return;
    }
    bool who = t.active >= 0 && t.active < t.n;
    std::string mid = std::string(t.paused ? "Paused \u00B7 " : "") + "Turn " + num(t.turn) + ": " + clock_text(who ? t.round_ms : t.this_ms);
    std::string right = (game.empty() ? "" : game + " \u00B7 ") + "Total " + clock_text(t.game_ms);
    const font_t &f = w >= 560 ? text22 : text16;
    const int yy = (c.h - f.h) / 2, mw = text_w(f, mid), side = (w - mw) / 2 - 24;
    centre(c, f, w / 2, yy, mid, fg, bg);
    right = fit(f, right, side);
    text(c, f, w - 12 - text_w(f, right), yy, right, dimc, bg);
    if (who) {
        std::string tm = ": " + clock_text(t.this_ms);
        text(c, f, 12, yy, fit(f, t.p[t.active].name, side - text_w(f, tm)) + tm, fg, bg);
    }
}

std::string seat_key(const table_t &t, int i, const rect_t &r, int turn)
{
    const player_t &p = t.p[i];
    char b[160];
    uint32_t sec = t.tracker && t.turn > 0 ? p.t / 1000 : 0;
    snprintf(b, sizeof(b), "%d,%d,%d,%d,%d|%d,%d,%d,%d,%c|%lx,%lx,%lu|%d,%d|", r.x, r.y, r.w, r.h, turn, p.life, p.out, p.r,
             t.active == i && t.turn > 0, p.team ? p.team : '-', (unsigned long)p.color, (unsigned long)p.text,
             (unsigned long)sec, t.clock, t.tracker && t.turn > 0);
    std::string k = b + p.name + "|" + p.cm[0] + "|" + (p.pt ? p.cm[1] : "");
    std::vector<std::string> bs = badges(t, i);
    for (size_t q = 0; q < bs.size(); q++) k += "|" + bs[q];
    return k;
}
}

std::vector<rect_t> screen_t::draw_table(const table_t &t, const view_t &v)
{
    std::vector<rect_t> dirty;
    rect_t lay[T_PLAYERS];
    const int code = t.n | (v.flip ? 32 : 0) | (v.face ? 64 : 0) | t.odd << 8 | t.even << 12;
    bool all = code != last_view;
    if (all) {
        canvas f = {fb, SCR_W, SCR_H};
        fill(f, 0, 0, SCR_W, SCR_H, 0);
        for (int i = 0; i <= T_PLAYERS; i++) keys[i].clear();
        last_view = code;
        page_key.clear();
    }
    table_layout(t.n, t.odd, t.even, lay);
    int sl = 0, sr = SCR_W;
    for (int i = 0; i < t.n; i++) {
        const rect_t &q = lay[i];
        const bool tall = q.h >= 240, up = !tall && q.y < 120;
        const int half = (SCR_H - STRIP) / 2, x0 = q.x * SCR_W / 320, x1 = (q.x + q.w) * SCR_W / 320;
        rect_t r = {x0, tall || up ? 0 : half + STRIP, x1 - x0, t.n == 1 ? SCR_H - STRIP : tall ? SCR_H : half};
        int turn = 0;
        if (t.n > 1 && tall) { if (q.x == 0) sl = x1; else sr = x0; }
        if (v.face && t.n > 1) turn = tall ? (q.x == 0 ? 1 : 3) : up ? 2 : 0;
        std::string k = seat_key(t, i, r, turn);
        if (k == keys[i]) continue;
        keys[i] = k;
        canvas c = {wk, turn & 1 ? r.h : r.w, turn & 1 ? r.w : r.h};
        draw_seat(c, t, i);
        rect_t d = place(fb, c, r, turn, v.flip);
        if (!all) dirty.push_back(d);
    }
    {
        rect_t r = {sl, t.n > 1 ? (SCR_H - STRIP) / 2 : SCR_H - STRIP, sr - sl, STRIP};
        std::string k = v.note + "|" + v.join + "|" + num(t.turn) + "|" + num(t.paused) + "|" + num(t.two) + num(t.g) + "|" +
            clock_text(t.this_ms) + clock_text(t.round_ms) + clock_text(t.game_ms) + "|" + num(t.active) +
            (t.active >= 0 && t.active < t.n ? t.p[t.active].name : "");
        if (k != keys[T_PLAYERS]) {
            keys[T_PLAYERS] = k;
            canvas c = {wk, r.w, r.h};
            draw_strip(c, t, v);
            rect_t d = place(fb, c, r, 0, v.flip);
            if (!all) dirty.push_back(d);
        }
    }
    if (all) { rect_t r = {0, 0, SCR_W, SCR_H}; dirty.assign(1, r); }
    return dirty;
}

std::vector<rect_t> screen_t::draw_page(const std::string &title, const std::vector<std::string> &lines,
                                        const std::vector<button_t> &buttons, bool flip)
{
    std::string k = title + (flip ? "|1" : "|0");
    for (size_t i = 0; i < lines.size(); i++) k += "|" + lines[i];
    for (size_t i = 0; i < buttons.size(); i++) k += "#" + buttons[i].label;
    if (k == page_key) return std::vector<rect_t>();
    page_key = k;
    last_view = -1;
    const uint32_t bg = 0x0D0D12;
    canvas c = {wk, SCR_W, SCR_H};
    fill(c, 0, 0, SCR_W, SCR_H, bg);
    text(c, text30, 32, 24, fit(text30, title, SCR_W - 64), 0xFFFFFF, bg);
    int y = 78;
    for (size_t i = 0; i < lines.size(); i++, y += text22.h + 6) text(c, text22, 32, y, fit(text22, lines[i], SCR_W - 64), 0xC8C8D4, bg);
    for (size_t i = 0; i < buttons.size(); i++) {
        const button_t &b = buttons[i];
        uint32_t col = b.strong ? 0x2E7D32 : 0x2A2A3E;
        fill(c, b.r.x, b.r.y, b.r.w, b.r.h, col);
        centre(c, text22, b.r.x + b.r.w / 2, b.r.y + (b.r.h - text22.h) / 2, fit(text22, b.label, b.r.w - 16), 0xFFFFFF, col);
    }
    rect_t r = {0, 0, SCR_W, SCR_H};
    place(fb, c, r, 0, flip);
    return std::vector<rect_t>(1, r);
}
