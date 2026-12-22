/* MTG-ESP Mini: a Magic: The Gathering life counter for an ESP32-C3
   SuperMini with no screen. Players use their phones: the board runs its
   own Wi-Fi hotspot (MTG-Mini-XXXX) and can also join home Wi-Fi.

   This file is everything that touches the board: Wi-Fi, the web server,
   saving, the LED and the BOOT button. The game is in game.cpp and the
   phone page's requests in api.cpp. */
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <mdns.h>
#include <Preferences.h>
#include <esp_mac.h>
#include <esp_random.h>
#include "game.h"
#include "api.h"

/* phones the hotspot takes at once; 9-10 players need the board on home Wi-Fi
   (the phone page warns about this) */
#define AP_MAX_PHONES 10      /* the ESP32-C3 hotspot's maximum (ESP-IDF) */
#include "page.h"
#include "icon.h"
#include "version.h"
#include "ota.h"

#define LED_PIN 8                  /* blue LED, on when the pin is low */
#define BUTTON_PIN 9               /* BOOT button, low when pressed */
#define DEFAULT_AP_PASS "mini1234"
#define OLD_DEFAULT_AP_PASS "knobby1234"   /* the default before 0.1.03 */
#define SAVE_DELAY_MS 2000         /* save this long after the first change */
#define DEFAULT_HOST "magic"       /* http://magic.local on home Wi-Fi */

/* ---------- platform hooks for game.cpp ---------- */
uint32_t plat_ms(void) { return millis(); }
uint32_t plat_random(void) { return esp_random(); }

/* ---------- Wi-Fi settings (kept apart from the game) ---------- */
typedef struct {
  uint16_t magic, version;
  char ssid[33];                   /* home Wi-Fi, empty = hotspot only */
  char pass[65];
  char ap_pass[65];                /* hotspot, 8+ characters */
  uint8_t tx;                      /* index into tx_levels */
} wifi_cfg_t;
#define WIFI_MAGIC 0x5746u

/* Many small C3 boards only transmit cleanly at low power (a weak
   antenna design); 8.5 dBm reaches anywhere at a table. */
static const wifi_power_t tx_levels[] = {WIFI_POWER_5dBm, WIFI_POWER_8_5dBm, WIFI_POWER_11dBm,
                                         WIFI_POWER_15dBm, WIFI_POWER_19_5dBm};
static const char *const tx_names[] = {"5", "8.5", "11", "15", "19.5"};
#define TX_LEVELS 5
#define TX_DEFAULT 1

static wifi_cfg_t wcfg;
static Preferences prefs;
static WebServer server(80);
static DNSServer dns;
static char ap_ssid[24];

/* Name on home Wi-Fi (http://<name>.local). Set on the /wifi page and
   saved as its own key "host" (so the Wi-Fi settings format stays the
   same); "magic" when not set. If another device on the network already
   has the name, mDNS picks the next free one by itself (magic-2,
   magic-3, ...), so host_now() asks mDNS for the name really in use. */
static char host_name[24];

static bool host_ok(const char *s)
{
  size_t n = strlen(s);
  if (n < 1 || n > sizeof(host_name) - 1 || s[0] == '-' || s[n - 1] == '-') return false;
  for (size_t i = 0; i < n; i++)
    if (!((s[i] >= 'a' && s[i] <= 'z') || (s[i] >= '0' && s[i] <= '9') || s[i] == '-')) return false;
  return true;
}

static const char *host_now(void)
{
  static char h[MDNS_NAME_BUF_LEN];
  if (mdns_hostname_get(h) == ESP_OK && h[0]) return h;
  return host_name;
}

/* home Wi-Fi joining: one attempt at a time, waiting longer after each
   failure (hammering a router can make it stop answering) */
static volatile bool sta_up = false;
static volatile bool sta_failed = false;
static volatile int sta_reason = 0;
static int sta_fails = 0;
static uint32_t sta_try_ms = 0;
static bool sta_trying = false;

/* Hotspot off while on home Wi-Fi (an option, saved as its own key
   "apoff" so the Wi-Fi settings format stays the same). The hotspot goes
   off a minute after joining (time for hotspot phones to see the home
   address) and comes back at once when home Wi-Fi drops. A short BOOT
   press brings it back for 10 minutes. */
#define AP_OFF_DELAY_MS 60000
#define AP_RESCUE_MS 600000
static bool ap_off_home = false;           /* the option */
static bool ap_running = false;
static uint32_t sta_up_since = 0;          /* when home Wi-Fi last came up */
static uint32_t ap_rescue_until = 0;

static uint32_t dirty_since = 0;
static uint32_t led_flash_until = 0;

/* ---------- saving ---------- */
static void wifi_defaults(void)
{
  memset(&wcfg, 0, sizeof(wcfg));
  wcfg.magic = WIFI_MAGIC;
  wcfg.version = 1;
  strcpy(wcfg.ap_pass, DEFAULT_AP_PASS);
  wcfg.tx = TX_DEFAULT;
}

static void wifi_save(void) { prefs.putBytes("wifi", &wcfg, sizeof(wcfg)); }

static uint8_t pack_buf[GAME_PACK_MAX];   /* game B's packed save */

static void save_now(void)
{
  static game_t img;               /* about 5 KB: kept off the stack */
  uint8_t *pk = pack_buf;
  game_select(0);                  /* normally already: requests put A back */
  if (settings_dirty) {
    game_opts_t ob;
    settings_dirty = false;
    prefs.putBytes("cfg", &cfg, sizeof(cfg));      /* shared lists + game A's options */
    game_b_opts_image(&ob);
    prefs.putBytes("optb", &ob, sizeof(ob));       /* game B's options, and whether it's on */
    if (!game_b_on() && prefs.isKey("gameb")) prefs.remove("gameb");   /* free the space */
  }
  if (cmdh_dirty) {                /* commander history: its own small key */
    static uint8_t hb[CMDH_SAVE_MAX];
    cmdh_dirty = false;
    uint32_t n = cmdh_pack(hb, sizeof(hb));
    if (n == 0) { if (prefs.isKey("cmdh")) prefs.remove("cmdh"); }
    else if (prefs.putBytes("cmdh", hb, n) != n) Serial.printf("[mini] commander history not saved (%u bytes)\n", (unsigned)n);
  }
  if (game_dirty) {
    uint8_t mask = game_dirty_mask;
    game_dirty = false;
    game_dirty_mask = 0;
    if (mask & 1) {
      game_save_image(&img);
      prefs.putBytes("game", &img, sizeof(img));
    }
    if ((mask & 2) && game_b_on()) {
      game_select(1);
      uint32_t n = game_pack(pk, GAME_PACK_MAX);
      game_select(0);
      if (n == 0 || prefs.putBytes("gameb", pk, n) != n)
        Serial.printf("[mini] game B not saved (%u bytes packed)\n", (unsigned)n);
    }
  }
  dirty_since = 0;
}

static void load_all(void)
{
  static game_t img;
  size_t n;
  prefs.begin("mtgmini", false);
  game_defaults();
  wifi_defaults();
  n = prefs.getBytesLength("wifi");
  if (n == sizeof(wcfg)) {
    wifi_cfg_t w;
    prefs.getBytes("wifi", &w, sizeof(w));
    if (w.magic == WIFI_MAGIC) {
      memcpy(&wcfg, &w, sizeof(w));
      wcfg.ssid[32] = wcfg.pass[64] = wcfg.ap_pass[64] = '\0';
      if (wcfg.tx >= TX_LEVELS) wcfg.tx = TX_DEFAULT;
      if (strlen(wcfg.ap_pass) < 8) strcpy(wcfg.ap_pass, DEFAULT_AP_PASS);
      if (strcmp(wcfg.ap_pass, OLD_DEFAULT_AP_PASS) == 0) {   /* old default: move to the new one */
        strcpy(wcfg.ap_pass, DEFAULT_AP_PASS);
        wifi_save();
        Serial.printf("[mini] hotspot password changed from the old default to %s\n", DEFAULT_AP_PASS);
      }
    }
  }
  ap_off_home = prefs.getUChar("apoff", 0) != 0;
  strcpy(host_name, DEFAULT_HOST);
  if (prefs.isKey("host")) {
    char h[sizeof(host_name)] = "";
    prefs.getString("host", h, sizeof(h));
    if (host_ok(h)) strcpy(host_name, h);
  }
  n = prefs.getBytesLength("cfg");
  if (n == sizeof(settings_t)) {
    static settings_t s;
    prefs.getBytes("cfg", &s, sizeof(s));
    if (!game_settings_load(&s, sizeof(s))) Serial.printf("[mini] saved settings not readable, using defaults\n");
  }
  n = prefs.getBytesLength("optb");
  if (n == sizeof(game_opts_t)) {
    game_opts_t ob;
    prefs.getBytes("optb", &ob, sizeof(ob));
    game_b_opts_load(&ob, sizeof(ob));
  }
  bool a_ok = false;
  n = prefs.getBytesLength("game");
  if (n == sizeof(game_t)) {
    prefs.getBytes("game", &img, sizeof(img));
    a_ok = game_load(&img, sizeof(img));
  }
  if (a_ok) {
    Serial.printf("[mini] saved game restored (turn %d)\n", gs.turn);
  } else {
    Serial.printf("[mini] no saved game: new game, %d players, %d life\n", game_players(), cfg.start_life);
    game_new(game_players(), cfg.start_life);
  }
  game_select(1);
  n = prefs.getBytesLength("gameb");
  bool b_ok = false;
  if (n > 0 && n <= GAME_PACK_MAX) {
    prefs.getBytes("gameb", pack_buf, n);
    b_ok = game_unpack(pack_buf, n);
  }
  if (!b_ok) game_new(game_players(), cfg.start_life);   /* B's own setup */
  if (game_b_on()) Serial.printf("[mini] game B is on: %s, %d players\n", b_ok ? "saved game restored" : "new game", game_players());
  game_select(0);
  n = prefs.getBytesLength("cmdh");
  if (n > 0 && n <= CMDH_SAVE_MAX) {
    static uint8_t hb[CMDH_SAVE_MAX];
    prefs.getBytes("cmdh", hb, n);
    cmdh_load(hb, n);
  }
  game_dirty = settings_dirty = cmdh_dirty = false;
  game_dirty_mask = 0;
}

/* chip temperature in °C (the ESP32-C3's own sensor, rough: +-5 degrees) */
static float chip_temp(void)
{
#if SOC_TEMP_SENSOR_SUPPORTED
  return temperatureRead();
#else
  return NAN;
#endif
}

/* ---------- Setup > Device ---------- */
void plat_device_info(std::string &j)
{
  char t[24];
  j += ",\"ver\":\"" MINI_VERSION "\",\"hotspot\":";
  json_str(j, ap_ssid);
  j += ap_running ? ",\"apon\":true" : ",\"apon\":false";
  j += ap_off_home ? ",\"apoff\":true" : ",\"apoff\":false";
  float c = chip_temp();
  if (!isnan(c)) { snprintf(t, sizeof(t), ",\"temp\":%.0f", c); j += t; }
  j += ",\"home\":";
  json_str(j, wcfg.ssid);
  j += ",\"ip\":\"";
  if (sta_up) j += WiFi.localIP().toString().c_str();
  j += "\",\"mdns\":\"";
  j += host_now();
  j += "\",\"pages\":\"" MINI_PAGES_URL "\",\"releases\":\"" MINI_RELEASES_URL "\"";
}

/* ---------- the /wifi page ---------- */
static String html_escape(const char *t)
{
  String s = t;
  s.replace("&", "&amp;"); s.replace("<", "&lt;"); s.replace(">", "&gt;");
  s.replace("\"", "&quot;"); s.replace("'", "&#39;");
  return s;
}

static const char WIFI_HEAD[] = R"HTML(<!doctype html><html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>MTG-ESP Mini Wi-Fi</title><style>
body{margin:0;padding:16px;background:#0d0d12;color:#fff;font-family:-apple-system,Segoe UI,Roboto,sans-serif}
label{display:block;margin-top:12px;font-size:14px;opacity:.8}input,select{width:100%;box-sizing:border-box;padding:10px;border-radius:8px;border:0;font-size:16px;margin-top:4px}
button{margin-top:18px;width:100%;padding:12px;border:0;border-radius:10px;background:#2e7d32;color:#fff;font-size:17px;font-weight:700}
button.alt{background:#2a2a3e}button.warn{background:#5a1a1a}
.box{background:#1a1a2e;padding:10px;border-radius:8px;font-size:14px;line-height:1.5}a{color:#80cbc4}</style></head><body><h2>MTG-ESP Mini Wi-Fi</h2>)HTML";

static void send_restarting(const String &msg)
{
  String h = WIFI_HEAD;
  h += "<p class='box'>" + msg + "</p><p>The device restarts now (about 5 seconds). ";
  h += "Then reconnect this phone and open the page again.</p><p><a href='/'>Back to the table</a></p></body></html>";
  server.send(200, "text/html; charset=utf-8", h);
  delay(500);
  save_now();
  ESP.restart();
}

static void handle_wifi(void)
{
  if (server.method() == HTTP_POST) {
    String ssid = server.arg("ssid"), pass = server.arg("pass"), ap = server.arg("ap"), host = server.arg("host");
    if (server.hasArg("forget")) {
      wcfg.ssid[0] = wcfg.pass[0] = '\0';
      wifi_save();
      send_restarting("Home Wi-Fi forgotten: hotspot only.");
      return;
    }
    ssid.trim();
    if (ap.length() > 0 && (ap.length() < 8 || ap.length() > 63)) {
      server.send(200, "text/html; charset=utf-8", String(WIFI_HEAD) +
                  "<p class='box'>The hotspot password needs 8 to 63 characters. Nothing was changed.</p>"
                  "<p><a href='/wifi'>Back</a></p></body></html>");
      return;
    }
    host.trim();
    host.toLowerCase();
    host.replace(" ", "-");
    if (!host.length()) host = DEFAULT_HOST;
    if (!host_ok(host.c_str())) {
      server.send(200, "text/html; charset=utf-8", String(WIFI_HEAD) +
                  "<p class='box'>The network name can use letters, numbers and dashes (not at the start or end), "
                  "up to 23 characters. Nothing was changed.</p><p><a href='/wifi'>Back</a></p></body></html>");
      return;
    }
    if (host == DEFAULT_HOST) prefs.remove("host");
    else prefs.putString("host", host.c_str());
    if (ssid != wcfg.ssid) wcfg.pass[0] = '\0';            /* a new network: its own password */
    snprintf(wcfg.ssid, sizeof(wcfg.ssid), "%s", ssid.c_str());
    if (pass.length()) snprintf(wcfg.pass, sizeof(wcfg.pass), "%s", pass.c_str());
    if (ap.length()) snprintf(wcfg.ap_pass, sizeof(wcfg.ap_pass), "%s", ap.c_str());
    int tx = server.arg("tx").toInt();
    if (tx >= 0 && tx < TX_LEVELS) wcfg.tx = (uint8_t)tx;
    ap_off_home = server.hasArg("apoff");
    prefs.putUChar("apoff", ap_off_home ? 1 : 0);
    wifi_save();
    send_restarting(wcfg.ssid[0] ? String("Saved. Joining \"") + html_escape(wcfg.ssid) +
                    "\" after the restart. The hotspot stays on as well."
                                 : String("Saved. Hotspot only."));
    return;
  }

  String h = WIFI_HEAD;
  h += "<div class='box'>Hotspot: <b>" + html_escape(ap_ssid) + "</b> (" +
       (ap_off_home ? String(ap_running ? "on now, off while on home Wi-Fi" : "off while on home Wi-Fi") : String("always on")) + ")<br>";
  if (!wcfg.ssid[0]) {
    h += "Home Wi-Fi: not set up";
  } else if (sta_up) {
    h += "Home Wi-Fi: on <b>" + html_escape(wcfg.ssid) + "</b><br>Open <b>http://" + WiFi.localIP().toString() +
         "</b><br>or <b>http://" + String(host_now()) + ".local</b>";
    if (strcmp(host_now(), host_name) != 0)
      h += "<br>(" + String(host_name) + ".local is taken by another device on this network)";
  } else {
    h += "Home Wi-Fi: connecting to <b>" + html_escape(wcfg.ssid) + "</b>...";
    if (sta_fails) h += String("<br>Tries failed: ") + sta_fails + " (reason " + sta_reason + ")";
  }
  h += "</div><form method='post'>";
  h += "<label>Home Wi-Fi name</label><input name='ssid' list='nets' autocapitalize='off' value='" + html_escape(wcfg.ssid) + "'>";
  if (server.hasArg("scan")) {
    int n = WiFi.scanNetworks();               /* about 3 s; phones may blink off the hotspot */
    h += "<datalist id='nets'>";
    for (int i = 0; i < n; i++) h += "<option value='" + html_escape(WiFi.SSID(i).c_str()) + "'>";
    h += "</datalist>";
    WiFi.scanDelete();
  }
  h += "<label>Home Wi-Fi password (leave empty to keep)</label><input name='pass' type='password'>";
  h += "<label>Name on home Wi-Fi (default " DEFAULT_HOST ")</label><input name='host' autocapitalize='off' value='" +
       html_escape(host_name) + "'>"
       "<div style='font-size:13px;opacity:.7;margin-top:4px'>Phones open http://name.local. If another board on the "
       "same network already has this name, this one takes the next free one by itself (" DEFAULT_HOST "-2, "
       DEFAULT_HOST "-3...) and shows it above.</div>";
  h += "<label>Hotspot password (8+ characters, empty = keep)</label><input name='ap' autocapitalize='off' placeholder='" +
       String(strcmp(wcfg.ap_pass, DEFAULT_AP_PASS) == 0 ? "default: " DEFAULT_AP_PASS : "(set)") + "'>";
  h += "<label>Transmit power (lower if phones can't connect)</label><select name='tx'>";
  for (int i = 0; i < TX_LEVELS; i++)
    h += String("<option value='") + i + "'" + (i == wcfg.tx ? " selected" : "") + ">" + tx_names[i] + " dBm" +
         (i == TX_DEFAULT ? " (default)" : "") + "</option>";
  h += "</select>";
  h += String("<label style='display:flex;gap:10px;align-items:center;opacity:1'><input type='checkbox' name='apoff' style='width:auto;margin:0'") +
       (ap_off_home ? " checked" : "") + "> Turn the hotspot off while on home Wi-Fi</label>"
       "<div style='font-size:13px;opacity:.7;margin-top:4px'>It goes off a minute after joining and comes back by itself "
       "if home Wi-Fi drops. Phones then use the home address above. A short press on BOOT brings it back for 10 minutes.</div>";
  h += "<button>Save and restart</button></form>";
  h += "<form method='get'><input type='hidden' name='scan' value='1'><button class='alt'>Look for networks</button></form>";
  if (wcfg.ssid[0])
    h += "<form method='post'><input type='hidden' name='forget' value='1'><button class='warn'>Forget home Wi-Fi</button></form>";
  h += "<p><a href='/'>Back to the table</a></p></body></html>";
  server.send(200, "text/html; charset=utf-8", h);
}

/* ---------- requests ---------- */
static void handle_any(void)
{
  String uri = server.uri();
  if (uri == "/" || uri == "/index.html" || uri.equalsIgnoreCase("/game/A") || uri.equalsIgnoreCase("/game/B")) {
    /* the same page; /game/A and /game/B pick the game (the page reads its address) */
    server.sendHeader("Cache-Control", "no-store");
    server.send_P(200, "text/html; charset=utf-8", PAGE);
    return;
  }
  if (uri == "/icon.png") {        /* iPhone home screen, browser tab */
    server.sendHeader("Cache-Control", "max-age=86400");
    server.send_P(200, "image/png", (const char *)ICON_PNG, sizeof(ICON_PNG));
    return;
  }
  if (uri == "/wifi") { handle_wifi(); return; }
  if (uri == "/mem") {             /* Setup > Device > Check free memory */
    String j = String("{\"free\":") + ESP.getFreeHeap() + ",\"block\":" + ESP.getMaxAllocHeap() +
               ",\"min\":" + ESP.getMinFreeHeap() + "}";
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", j);
    return;
  }

  api_args_t args;
  std::string body, type;
  for (int i = 0; i < server.args(); i++)
    args.push_back(std::make_pair(std::string(server.argName(i).c_str()), std::string(server.arg(i).c_str())));
  int code = api_handle(uri.c_str(), args, body, type);
  if (code) {
    if (uri == "/act") led_flash_until = millis() + 60;
    server.sendHeader("Cache-Control", "no-store");
    server.send(code, type.c_str(), body.c_str());
    if (api_restart_requested) { delay(300); save_now(); ESP.restart(); }
    return;
  }
  /* anything else (phones checking for a sign-in page): go to the table,
     at the address this phone reached us on */
  server.sendHeader("Location", String("http://") + server.client().localIP().toString() + "/", true);
  server.send(302, "text/plain", "");
}

/* ---------- Wi-Fi ---------- */
static void on_wifi_event(arduino_event_id_t ev, arduino_event_info_t info)
{
  switch (ev) {
    case ARDUINO_EVENT_WIFI_AP_STACONNECTED: Serial.printf("[mini] phone joined the hotspot\n"); break;
    case ARDUINO_EVENT_WIFI_AP_STADISCONNECTED: Serial.printf("[mini] phone left the hotspot\n"); break;
    case ARDUINO_EVENT_WIFI_STA_GOT_IP:
      sta_up = true;
      sta_up_since = millis();
      Serial.printf("[mini] on home Wi-Fi: http://%s or http://%s.local (channel %d, signal %d dBm, access point %s)\n",
                    WiFi.localIP().toString().c_str(), host_name, (int)WiFi.channel(), (int)WiFi.RSSI(),
                    WiFi.BSSIDstr().c_str());
      break;
    case ARDUINO_EVENT_WIFI_STA_DISCONNECTED: {
      int r = (int)info.wifi_sta_disconnected.reason;
      if (r == 8) break;                     /* our own disconnect before a retry */
      Serial.printf("[mini] home Wi-Fi %s (reason %d)\n", sta_up ? "lost" : "attempt failed", r);
      sta_reason = r;
      sta_up = false;
      sta_failed = true;
      break;
    }
    default: break;
  }
}

static void sta_begin(void)
{
  Serial.printf("[mini] joining home Wi-Fi \"%s\" (try %d)\n", wcfg.ssid, sta_fails + 1);
  sta_failed = false;
  sta_trying = true;
  sta_try_ms = millis();
  WiFi.begin(wcfg.ssid, wcfg.pass);
}

static bool is_online(void) { return sta_up; }

static void led_loop(void);
/* keeps the web server answering during a long job (firmware download) */
static void pump_web(void)
{
  dns.processNextRequest();
  server.handleClient();
  led_loop();
}

static void ap_start(void)
{
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAPConfig(IPAddress(192, 168, 4, 1), IPAddress(192, 168, 4, 1), IPAddress(255, 255, 255, 0));
  if (!WiFi.softAP(ap_ssid, wcfg.ap_pass, 1, 0, AP_MAX_PHONES))
    Serial.printf("[mini] hotspot failed to start\n");
  WiFi.setTxPower(tx_levels[wcfg.tx]);
  ap_running = true;
}

static void ap_stop(void)
{
  WiFi.softAPdisconnect(true);               /* home Wi-Fi stays connected */
  WiFi.mode(WIFI_STA);
  WiFi.setTxPower(tx_levels[wcfg.tx]);
  ap_running = false;
  Serial.printf("[mini] hotspot off (on home Wi-Fi: http://%s)\n", WiFi.localIP().toString().c_str());
}

/* the hotspot option: off while home Wi-Fi is up (after a minute), on
   otherwise, and on during a BOOT rescue */
static void ap_loop(void)
{
  bool rescue = ap_rescue_until && (int32_t)(millis() - ap_rescue_until) < 0;
  if (ap_rescue_until && !rescue) ap_rescue_until = 0;
  bool want_off = ap_off_home && sta_up && !rescue && millis() - sta_up_since >= AP_OFF_DELAY_MS;
  if (want_off && ap_running) ap_stop();
  else if (!want_off && !ap_running) {
    ap_start();
    Serial.printf("[mini] hotspot back on (%s)\n", rescue ? "BOOT pressed, 10 minutes" : "home Wi-Fi not connected");
  }
}

static void wifi_start(void)
{
  uint8_t mac[6];
  esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP);
  snprintf(ap_ssid, sizeof(ap_ssid), "MTG-Mini-%02X%02X", mac[4], mac[5]);

  WiFi.persistent(false);                    /* our settings live in our own storage */
  WiFi.onEvent(on_wifi_event);
  WiFi.mode(WIFI_AP_STA);
  WiFi.setHostname(host_name);
  ap_start();
  WiFi.setSleep(false);
  Serial.printf("[mini] hotspot %s, password %s, http://192.168.4.1 (transmit %s dBm)%s\n", ap_ssid,
                strcmp(wcfg.ap_pass, DEFAULT_AP_PASS) == 0 ? DEFAULT_AP_PASS : "(custom)", tx_names[wcfg.tx],
                ap_off_home && wcfg.ssid[0] ? ", off a minute after joining home Wi-Fi" : "");
  dns.start(53, "*", WiFi.softAPIP());
  if (wcfg.ssid[0]) {
    WiFi.setAutoReconnect(false);            /* we retry ourselves, spaced out */
    /* Look at every channel and join the strongest access point with this
       name. The default joins the first one found (scanning up from
       channel 1), which on a mesh or with an extender can be a far, weak
       one that connects but passes no traffic. */
    WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
    WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
    sta_begin();
  }
  ota_setup(server, is_online, save_now, pump_web);
  server.onNotFound(handle_any);
  server.begin();
  if (MDNS.begin(host_name)) MDNS.addService("http", "tcp", 80);
}

static void wifi_loop(void)
{
  static const uint32_t waits[] = {5000, 10000, 20000, 30000};
  if (!wcfg.ssid[0] || sta_up) { if (sta_up) { sta_fails = 0; sta_trying = false; } return; }
  if (sta_trying && (sta_failed || millis() - sta_try_ms > 30000)) {
    sta_trying = false;
    sta_fails++;
    sta_try_ms = millis();                   /* the wait starts now */
  }
  if (!sta_trying) {
    int k = sta_fails - 1;
    if (k < 0) k = 0;
    if (k > 3) k = 3;
    if (millis() - sta_try_ms >= waits[k]) {
      WiFi.disconnect(false);                /* clear the failed try; the hotspot stays */
      sta_begin();
    }
  }
}

/* Log it when mDNS had to pick another name because ours was taken. */
static void host_loop(void)
{
  static uint32_t last = 0;
  static char logged[MDNS_NAME_BUF_LEN] = "";
  if (!sta_up || millis() - last < 2000) return;
  last = millis();
  const char *h = host_now();
  if (strcmp(h, logged) == 0) return;
  snprintf(logged, sizeof(logged), "%s", h);
  if (strcmp(h, host_name) != 0)
    Serial.printf("[mini] %s.local is taken by another device on this network: now http://%s.local\n", host_name, h);
}

/* ---------- LED and BOOT button ---------- */
static void led(bool on) { digitalWrite(LED_PIN, on ? LOW : HIGH); }

/* A short flash every 3 s (two on home Wi-Fi), and a blink on each tap. */
static void led_loop(void)
{
  uint32_t t = millis() % 3000;
  bool on = t < 40 || (sta_up && t >= 200 && t < 240) || millis() < led_flash_until;
  led(on);
}

/* Hold BOOT for 5 s: forget home Wi-Fi and reset the hotspot password and
   the name on home Wi-Fi (the way back in if the password is lost). A
   short press logs status. */
static void button_loop(void)
{
  static uint32_t down_ms = 0;
  static bool was_down = false, logged = false;
  bool down = digitalRead(BUTTON_PIN) == LOW;
  if (down && !was_down) { down_ms = millis(); logged = false; }
  if (down && !logged && millis() - down_ms > 30) {   /* status as soon as it's pressed */
    logged = true;
    Serial.printf("[mini] %s (hotspot %s), home Wi-Fi %s%s, %d players, free memory %u, chip %.0f C\n", ap_ssid,
                  ap_running ? "on" : "off", wcfg.ssid[0] ? wcfg.ssid : "not set", sta_up ? " (up)" : "", game_players(),
                  (unsigned)ESP.getFreeHeap(), chip_temp());
    if (game_b_on()) {
      game_select(1);
      Serial.printf("[mini] game B is on: %d players\n", game_players());
      game_select(0);
    }
    if (ap_off_home && wcfg.ssid[0]) ap_rescue_until = millis() + AP_RESCUE_MS;   /* hotspot on for 10 minutes */
    if (sta_up)
      Serial.printf("[mini] home Wi-Fi: http://%s, channel %d, signal %d dBm, access point %s\n",
                    WiFi.localIP().toString().c_str(), (int)WiFi.channel(), (int)WiFi.RSSI(),
                    WiFi.BSSIDstr().c_str());
  }
  if (down && millis() - down_ms > 5000) {
    Serial.printf("[mini] BOOT held: Wi-Fi settings back to default\n");
    for (int i = 0; i < 10; i++) { led(true); delay(80); led(false); delay(80); }
    wifi_defaults();
    wifi_save();
    prefs.putUChar("apoff", 0);
    prefs.remove("host");
    save_now();
    ESP.restart();
  }
  was_down = down;
}

/* ---------- start ---------- */
void setup()
{
  pinMode(LED_PIN, OUTPUT);
  led(true);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  Serial.begin(115200);
  delay(300);
  Serial.printf("\n[mini] MTG-ESP Mini %s\n", MINI_VERSION);
  load_all();
  wifi_start();
  led(false);
}

void loop()
{
  dns.processNextRequest();
  server.handleClient();
  wifi_loop();
  host_loop();
  ap_loop();
  button_loop();
  led_loop();
  ota_loop();
  if (game_dirty || settings_dirty || cmdh_dirty) {
    if (dirty_since == 0) dirty_since = millis() | 1;
    else if (millis() - dirty_since >= SAVE_DELAY_MS) save_now();
  }
  delay(2);
}
