/* 7" table display, the board part: screen, touch, Wi-Fi, finding the
   game and asking for it once a second, the menu and the Wi-Fi setup page.
   It only ever reads the game (GET /state): nothing here changes it. */
#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <esp_heap_caps.h>
#include <esp_mac.h>
#include <fcntl.h>
#include <lwip/sockets.h>
#include <unistd.h>
#include "panel.h"
#include "table.h"
#include "version.h"

#define MINI_SSID "MTG-Mini-"           /* a C3 board's own hotspot ... */
#define MINI_PASS "mini1234"            /* ... and its default password */
#define SETUP_PASS "mini1234"           /* this display's setup hotspot */
#define POLL_MS 1000
#define STATE_MAX 32768

static panel_t panel;
static screen_t *scr;
static Preferences prefs;

/* saved: home Wi-Fi, the host's address (empty = find it), how to draw */
static String cfg_ssid, cfg_pass, cfg_host;
static view_t view;
static int bright = 80;
static bool setup_mode = false;

/* shared between the network task and the screen */
static SemaphoreHandle_t lock;
static table_t net_table;
static uint32_t net_seq = 0;             /* counts up with every answer */
static std::string net_status = "Starting", net_note, net_join;
static volatile int want_game = 0;       /* 0 = A, 1 = B */

static void set_status(const std::string &s)
{
    xSemaphoreTake(lock, portMAX_DELAY);
    if (s != net_status) Serial.printf("[table] %s\n", s.c_str());
    net_status = s;
    xSemaphoreGive(lock);
}
static void set_note(const std::string &s)
{
    xSemaphoreTake(lock, portMAX_DELAY);
    net_note = s;
    xSemaphoreGive(lock);
}

/* ---------- finding and reading the game ---------- */
static bool ask(const String &base, table_t &t)
{
    WiFiClient c;
    HTTPClient h;
    bool ok = false;
    h.setConnectTimeout(1500);
    h.setTimeout(2500);
    h.setReuse(false);
    if (!h.begin(c, base + (want_game ? "/state?g=1" : "/state"))) return false;
    if (h.GET() == 200 && h.getSize() > 0 && h.getSize() <= STATE_MAX) {
        String b = h.getString();
        ok = table_parse(b.c_str(), b.length(), t);
    }
    h.end();
    return ok;
}

static String base_of(IPAddress ip, int port)
{
    return "http://" + ip.toString() + (port == 80 ? String("") : ":" + String(port));
}

static bool try_host(IPAddress ip, int port, String &base)
{
    table_t t;
    String b = base_of(ip, port);
    if (ip == IPAddress(0, 0, 0, 0) || !ask(b, t)) return false;
    base = b;
    return true;
}

/* a name or address, with or without :port and .local */
static bool try_name(String n, String &base)
{
    int port = 0, c;
    IPAddress ip;
    n.trim();
    if (n.startsWith("http://")) n = n.substring(7);
    if ((c = n.indexOf('/')) >= 0) n = n.substring(0, c);
    if ((c = n.indexOf(':')) >= 0) { port = n.substring(c + 1).toInt(); n = n.substring(0, c); }
    if (n.endsWith(".local")) n = n.substring(0, n.length() - 6);
    if (!n.length()) return false;
    if (!ip.fromString(n)) ip = MDNS.queryHost(n.c_str(), 1500);
    if (port > 0) return try_host(ip, port, base);
    return try_host(ip, 80, base) || try_host(ip, 8080, base);
}

/* Looks at every address on this network (the last number, 1 to 254) for
   something answering on port 8080 (the Android app) or 80 (a board), a
   few at a time, and asks those for a game. Takes up to about 20 s. */
static bool try_network(String &base)
{
    const int BATCH = 4;
    IPAddress me = WiFi.localIP();
    for (int first = 1; first < 255; first += BATCH) {
        int fd[BATCH * 2];
        bool open[BATCH * 2] = {false};
        fd_set wr;
        int top = -1;
        FD_ZERO(&wr);
        for (int k = 0; k < BATCH * 2; k++) {
            int last = first + k / 2;
            fd[k] = -1;
            if (last > 254 || last == me[3]) continue;
            struct sockaddr_in a;
            memset(&a, 0, sizeof(a));
            a.sin_family = AF_INET;
            a.sin_port = htons(k & 1 ? 80 : 8080);
            a.sin_addr.s_addr = (uint32_t)IPAddress(me[0], me[1], me[2], last);
            fd[k] = socket(AF_INET, SOCK_STREAM, 0);
            if (fd[k] < 0) continue;
            fcntl(fd[k], F_SETFL, fcntl(fd[k], F_GETFL, 0) | O_NONBLOCK);
            connect(fd[k], (struct sockaddr *)&a, sizeof(a));
        }
        uint32_t t0 = millis();
        while (millis() - t0 < 300) {
            struct timeval tv = {0, 60000};
            FD_ZERO(&wr);
            top = -1;
            for (int k = 0; k < BATCH * 2; k++) if (fd[k] >= 0 && !open[k]) { FD_SET(fd[k], &wr); if (fd[k] > top) top = fd[k]; }
            if (top < 0) break;
            if (select(top + 1, NULL, &wr, NULL, &tv) <= 0) continue;
            for (int k = 0; k < BATCH * 2; k++) {
                if (fd[k] < 0 || open[k] || !FD_ISSET(fd[k], &wr)) continue;
                int err = 0;
                socklen_t n = sizeof(err);
                getsockopt(fd[k], SOL_SOCKET, SO_ERROR, &err, &n);
                if (err == 0) open[k] = true;
                else { close(fd[k]); fd[k] = -1; }          /* refused */
            }
        }
        for (int k = 0; k < BATCH * 2; k++) if (fd[k] >= 0) close(fd[k]);
        for (int k = 0; k < BATCH * 2; k++)
            if (open[k] && try_host(IPAddress(me[0], me[1], me[2], first + k / 2), k & 1 ? 80 : 8080, base)) return true;
        if (WiFi.status() != WL_CONNECTED) return false;
    }
    return false;
}

/* last: where the game was before ("" = not known) */
static bool find_game(const String &last, String &base)
{
    set_status("Looking for a game on " + std::string(WiFi.SSID().c_str()));
    if (last.length()) { table_t t; if (ask(last, t)) { base = last; return true; } }
    if (cfg_host.length()) return try_name(cfg_host, base);      /* set by hand: only that one */
    IPAddress gw = WiFi.gatewayIP();                             /* on a host's own hotspot, it's the host */
    if (try_host(gw, 80, base) || try_host(gw, 8080, base)) return true;
    if (try_name("magic", base)) return true;
    return try_network(base);
}

static bool join(const String &ssid, const String &pass)
{
    set_status("Joining Wi-Fi " + std::string(ssid.c_str()));
    WiFi.disconnect();
    delay(100);
    WiFi.begin(ssid.c_str(), pass.length() ? pass.c_str() : NULL);
    for (uint32_t t0 = millis(); millis() - t0 < 15000;) {
        if (WiFi.status() == WL_CONNECTED) {
            Serial.printf("[table] on %s, address %s, signal %d dBm\n", ssid.c_str(), WiFi.localIP().toString().c_str(), (int)WiFi.RSSI());
            return true;
        }
        delay(100);
    }
    set_status("Couldn't join Wi-Fi " + std::string(ssid.c_str()));
    return false;
}

/* the strongest C3 board hotspot around, or "" */
static String mini_hotspot(void)
{
    String best;
    int sig = -1000, n;
    set_status("Looking for a Mini board");
    WiFi.disconnect();
    delay(100);
    n = WiFi.scanNetworks();
    for (int i = 0; i < n; i++)
        if (WiFi.SSID(i).startsWith(MINI_SSID) && WiFi.RSSI(i) > sig) { sig = WiFi.RSSI(i); best = WiFi.SSID(i); }
    WiFi.scanDelete();
    return best;
}

/* shows the game until it's gone for a while */
static void follow(const String &base)
{
    int fails = 0;
    String ssid = WiFi.SSID();
    String where = base + (ssid.startsWith(MINI_SSID) ? "" : " on Wi-Fi " + ssid);
    if (ssid.startsWith(MINI_SSID)) where = "Join Wi-Fi " + ssid + ", then open " + base;
    set_status("Showing the game at " + std::string(base.c_str()));
    xSemaphoreTake(lock, portMAX_DELAY);
    net_join = where.c_str();
    xSemaphoreGive(lock);
    while (fails < 10) {
        uint32_t t0 = millis();
        table_t t;
        if (WiFi.status() == WL_CONNECTED && ask(base, t)) {
            fails = 0;
            if (want_game == 1 && t.g == 0) want_game = 0;       /* the second game was turned off */
            xSemaphoreTake(lock, portMAX_DELAY);
            net_table = t;
            net_note.clear();
            net_seq++;
            xSemaphoreGive(lock);
        } else if (++fails == 3) {
            Serial.printf("[table] no answer from %s\n", base.c_str());
            set_note("Lost the game. Trying again...");
        }
        uint32_t took = millis() - t0;
        delay(took + 50 < POLL_MS ? POLL_MS - took : 50);
    }
}

/* Takes turns: the saved Wi-Fi, then a Mini board's own hotspot. */
static void net_task(void *)
{
    String base;
    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);
    MDNS.begin("mtg-table");
    for (;;) {
        for (int way = 0; way < 2; way++) {
            String ssid = way == 0 ? cfg_ssid : mini_hotspot();
            String pass = way == 0 && !(cfg_ssid.startsWith(MINI_SSID) && !cfg_pass.length()) ? cfg_pass : String(MINI_PASS);
            if (!ssid.length() || (way == 1 && ssid == cfg_ssid)) continue;
            if (!join(ssid, pass)) continue;
            String found;
            while (WiFi.status() == WL_CONNECTED && find_game(base, found)) { base = found; follow(base); }
            if (WiFi.status() == WL_CONNECTED) set_status("No game found on " + std::string(ssid.c_str()));
            base = "";
            delay(1500);
        }
        delay(1500);
    }
}

/* ---------- the Wi-Fi setup page (its own hotspot) ---------- */
static WebServer server(80);
static DNSServer dns;
static char setup_ssid[24];
static String nets;                      /* the networks found, as <option>s */

static String esc(String s)
{
    s.replace("&", "&amp;"); s.replace("<", "&lt;"); s.replace(">", "&gt;");
    s.replace("\"", "&quot;"); s.replace("'", "&#39;");
    return s;
}

static const char HEAD[] = R"HTML(<!doctype html><html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>MTG table display</title><style>
body{margin:0;padding:16px;background:#0d0d12;color:#fff;font-family:-apple-system,Segoe UI,Roboto,sans-serif}
label{display:block;margin-top:14px;font-size:14px;opacity:.8}input{width:100%;box-sizing:border-box;padding:10px;border-radius:8px;border:0;font-size:16px;margin-top:4px}
button{margin-top:20px;width:100%;padding:12px;border:0;border-radius:10px;background:#2e7d32;color:#fff;font-size:17px;font-weight:700}
p{font-size:14px;line-height:1.5;opacity:.85}</style></head><body><h2>MTG table display</h2>)HTML";

static void page_save(void)
{
    String ssid = server.arg("ssid"), pass = server.arg("pass"), host = server.arg("host");
    host.trim();
    if (ssid.length() > 32 || pass.length() > 63 || host.length() > 63) {
        server.send(200, "text/html; charset=utf-8", String(HEAD) + "<p>That's too long. Nothing was changed.</p><p><a style='color:#80cbc4' href='/'>Back</a></p>");
        return;
    }
    if (ssid != cfg_ssid || pass.length()) prefs.putString("pass", pass);   /* same network, empty = keep */
    prefs.putString("ssid", ssid);
    prefs.putString("host", host);
    server.send(200, "text/html; charset=utf-8", String(HEAD) + "<p>Saved. The display restarts now and looks for the game.</p>");
    delay(700);
    ESP.restart();
}

static void page_show(void)
{
    if (server.uri() != "/") {                  /* a phone checking for a sign-in page */
        server.sendHeader("Location", "http://192.168.4.1/", true);
        server.send(302, "text/plain", "");
        return;
    }
    String h = HEAD;
    h += "<p>Choose the Wi-Fi the game is on: the house Wi-Fi, or the hotspot of the phone that hosts. For a Mini board's own "
         "hotspot you can leave everything empty: the display finds it by itself.</p><form method='post' action='/save'>"
         "<label>Wi-Fi name</label><input name='ssid' list='nets' autocapitalize='off' value='" + esc(cfg_ssid) + "'><datalist id='nets'>" + nets +
         "</datalist><label>Password (leave empty to keep)</label><input name='pass' type='password'>"
         "<label>Game address (normally empty: found by itself)</label><input name='host' autocapitalize='off' placeholder='magic-2 or 192.168.1.50:8080' value='" +
         esc(cfg_host) + "'><p>Fill this in when there is more than one game host on the same Wi-Fi.</p><button>Save and restart</button></form>";
    server.send(200, "text/html; charset=utf-8", h);
}

static void setup_start(void)
{
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP);
    snprintf(setup_ssid, sizeof(setup_ssid), "MTG-Table-%02X%02X", mac[4], mac[5]);
    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    int n = WiFi.scanNetworks();
    for (int i = 0; i < n; i++) if (WiFi.SSID(i).length()) nets += "<option value='" + esc(WiFi.SSID(i)) + "'>";
    WiFi.scanDelete();
    WiFi.mode(WIFI_AP);
    WiFi.softAP(setup_ssid, SETUP_PASS);
    dns.start(53, "*", WiFi.softAPIP());
    server.on("/save", HTTP_POST, page_save);
    server.onNotFound(page_show);
    server.begin();
    Serial.printf("[table] Wi-Fi setup: hotspot %s, password %s, http://192.168.4.1\n", setup_ssid, SETUP_PASS);
}

/* ---------- screen, touch and menu ---------- */
static void send_areas(const std::vector<rect_t> &d)
{
    if (d.empty()) return;
    panel.startWrite();
    for (size_t i = 0; i < d.size(); i++)
        for (int y = d[i].y; y < d[i].y + d[i].h; y++)
            panel.pushImage(d[i].x, y, d[i].w, 1, (const lgfx::rgb565_t *)(scr->fb + y * SCR_W + d[i].x));
    panel.endWrite();
}

/* a finished tap, in picture coordinates */
static bool tapped(int &x, int &y)
{
    static bool down = false;
    static int lx, ly, misses = 0;
    static uint32_t last = 0;
    lgfx::touch_point_t p;
    if (millis() - last < 20) return false;
    last = millis();
    if (panel.getTouch(&p, 1)) {
        lx = p.x;
        ly = p.y;
        misses = 0;
        down = true;
        return false;
    }
    if (!down || ++misses < 3) return false;    /* one missed reading doesn't end a press */
    down = false;
    x = view.flip ? SCR_W - 1 - lx : lx;
    y = view.flip ? SCR_H - 1 - ly : ly;
    return true;
}

enum { B_NONE = 0, B_BACK, B_FLIP, B_FACE, B_GAME, B_DIM, B_WIFI, B_LEAVE };
static std::vector<button_t> btn;
static std::vector<int> btn_id;

static void add_button(int id, const std::string &label, bool strong = false)
{
    int k = (int)btn.size();                    /* two columns */
    button_t b;
    b.r.x = k % 2 ? 408 : 32;
    b.r.y = 190 + k / 2 * 90;
    b.r.w = 360;
    b.r.h = 76;
    b.label = label;
    b.strong = strong;
    btn.push_back(b);
    btn_id.push_back(id);
}

static int hit(int x, int y)
{
    for (size_t i = 0; i < btn.size(); i++) {
        const rect_t &r = btn[i].r;
        if (x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h) return btn_id[i];
    }
    return B_NONE;
}

static void press(int id, bool &menu)
{
    switch (id) {
    case B_BACK: menu = false; break;
    case B_FLIP: view.flip = !view.flip; prefs.putBool("flip", view.flip); break;
    case B_FACE: view.face = !view.face; prefs.putBool("face", view.face); break;
    case B_GAME: want_game = want_game ? 0 : 1; menu = false; break;
    case B_DIM: bright = bright >= 100 ? 20 : bright + 20; panel.backlight(bright); prefs.putInt("bright", bright); break;
    case B_WIFI: prefs.putBool("setup", true); delay(50); ESP.restart(); break;
    case B_LEAVE: ESP.restart(); break;
    default: break;
    }
}

void setup()
{
    Serial.begin(115200);
    delay(300);
    Serial.printf("\n[table] MTG-ESP Mini table display %s\n", TABLE7_VERSION);
    prefs.begin("mtgtable", false);
    cfg_ssid = prefs.getString("ssid", "");
    cfg_pass = prefs.getString("pass", "");
    cfg_host = prefs.getString("host", "");
    view.flip = prefs.getBool("flip", false);
    view.face = prefs.getBool("face", true);
    bright = constrain((int)prefs.getInt("bright", 80), 20, 100);
    setup_mode = prefs.getBool("setup", false);
    if (setup_mode) prefs.remove("setup");       /* once: the next start is normal */

    panel.start();
    uint16_t *a = (uint16_t *)heap_caps_calloc(SCR_W * SCR_H, 2, MALLOC_CAP_SPIRAM);
    uint16_t *b = (uint16_t *)heap_caps_calloc(SCR_W * SCR_H, 2, MALLOC_CAP_SPIRAM);
    if (a == NULL || b == NULL) {
        Serial.printf("[table] not enough memory: was this built with PSRAM on?\n");
        while (true) delay(1000);
    }
    scr = new screen_t(a, b);
    panel.backlight(bright);
    lock = xSemaphoreCreateMutex();
    if (setup_mode) {
        send_areas(scr->draw_page("Wi-Fi setup", {"Looking for networks..."}, {}, view.flip));
        setup_start();
    } else {
        xTaskCreatePinnedToCore(net_task, "net", 12288, NULL, 1, NULL, 0);
    }
}

void loop()
{
    static table_t t;
    static uint32_t seq = 0;
    static bool menu = false;
    std::string status;
    int x, y;
    bool tap = tapped(x, y);

    if (setup_mode) {
        dns.processNextRequest();
        server.handleClient();
        btn.clear();
        btn_id.clear();
        add_button(B_LEAVE, "Cancel");
        if (tap) press(hit(x, y), menu);
        std::vector<std::string> l;
        l.push_back(std::string("1. On your phone, join Wi-Fi ") + setup_ssid + ", password " SETUP_PASS);
        l.push_back("2. Open http://192.168.4.1 if it doesn't open by itself");
        send_areas(scr->draw_page("Wi-Fi setup", l, btn, view.flip));
        delay(5);
        return;
    }

    xSemaphoreTake(lock, portMAX_DELAY);
    if (net_seq != seq) { seq = net_seq; t = net_table; }
    status = net_status;
    view.note = net_note;
    view.join = net_join;
    xSemaphoreGive(lock);

    bool page = menu || seq == 0;                /* no game yet: the connecting page */
    if (tap) {
        if (!page) menu = page = true;           /* a tap on the table opens the menu */
        else press(hit(x, y), menu);
        page = menu || seq == 0;
    }
    if (page) {
        btn.clear();
        btn_id.clear();
        if (seq > 0) add_button(B_BACK, "Back to the table", true);
        add_button(B_FLIP, "Turn the picture round");
        if (seq > 0) add_button(B_FACE, view.face ? "Text: facing each player" : "Text: all one way");
        char d[32];
        snprintf(d, sizeof(d), "Brightness: %d%%", bright);
        add_button(B_DIM, d);
        add_button(B_WIFI, "Wi-Fi setup");
        if (seq > 0 && t.two) add_button(B_GAME, want_game ? "Show Game A" : "Show Game B");
        std::vector<std::string> l;
        l.push_back(status);
        l.push_back("Version " TABLE7_VERSION);
        send_areas(scr->draw_page(seq > 0 ? "Table display" : "Looking for the game", l, btn, view.flip));
    } else {
        send_areas(scr->draw_table(t, view));
    }
    delay(15);
}
