/* PC test harness: the real game.cpp + api.cpp, driven over stdin.
   Each input line is a request path with its query, for example
   "/act?p=0&d=-3". The answer is one line "status type length",
   then the body. Test-only paths:
     /_tick?ms=N     move the clock forward N ms
     /_reboot        save, wipe memory, load again (like a power cycle)
     /_seed?v=N      seed the random numbers
     /_setver?v=X    the firmware version the page sees
     /_sethome?ip=X&ssid=Y   pretend the board is on home Wi-Fi (no ip: not)
     /_vcmp?a=X&b=Y  version_cmp(X, Y)
     /mem            free memory (fixed made-up numbers)
     /_packsize      game B's packed save size in bytes (0 = didn't fit)
     /              the phone page */
#include "../mtg_esp_mini/game.h"
#include "../mtg_esp_mini/api.h"
#include "../mtg_esp_mini/page.h"
#include "../mtg_esp_mini/icon.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <iostream>

static uint32_t fake_ms = 1000;
static uint32_t rnd_state = 12345;

uint32_t plat_ms(void) { return fake_ms; }
uint32_t plat_random(void)
{
    rnd_state ^= rnd_state << 13; rnd_state ^= rnd_state >> 17; rnd_state ^= rnd_state << 5;
    return rnd_state;
}

static std::string fw_version = "0.1.0", home_ip, home_ssid;

void plat_device_info(std::string &j)
{
    j += ",\"ver\":\"" + fw_version + "\",\"hotspot\":\"MTG-Mini-TEST\",\"home\":\"" + home_ssid + "\",\"ip\":\"" + home_ip + "\",\"mdns\":\"mtg-mini-test\"";
    j += ",\"apon\":true,\"apoff\":false,\"temp\":47";
    j += ",\"pages\":\"https://test.github.io/mtg-esp-mini/\",\"releases\":\"https://github.com/test/mtg-esp-mini/releases/latest\"";
}

static std::string url_decode(const std::string &s)
{
    std::string o;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '+') o += ' ';
        else if (s[i] == '%' && i + 2 < s.size()) { o += (char)strtol(s.substr(i + 1, 2).c_str(), NULL, 16); i += 2; }
        else o += s[i];
    }
    return o;
}

static api_args_t parse_query(const std::string &q)
{
    api_args_t a;
    size_t i = 0;
    while (i < q.size()) {
        size_t amp = q.find('&', i);
        if (amp == std::string::npos) amp = q.size();
        std::string kv = q.substr(i, amp - i);
        size_t eq = kv.find('=');
        if (!kv.empty())
            a.push_back(std::make_pair(url_decode(kv.substr(0, eq)), eq == std::string::npos ? "" : url_decode(kv.substr(eq + 1))));
        i = amp + 1;
    }
    return a;
}

static void reply(int code, const std::string &type, const std::string &body)
{
    printf("%d %s %zu\n", code, type.c_str(), body.size());
    fwrite(body.data(), 1, body.size(), stdout);
    printf("\n");
    fflush(stdout);
}

int main()
{
    std::string line;
    game_defaults();
    game_new(4, 40);
    while (std::getline(std::cin, line)) {
        size_t qm = line.find('?');
        std::string path = line.substr(0, qm), q = qm == std::string::npos ? "" : line.substr(qm + 1);
        api_args_t args = parse_query(q);
        std::string body, type;
        if (path == "/" || path == "/game/A" || path == "/game/B" || path == "/game/a" || path == "/game/b") { reply(200, "text/html", PAGE); continue; }
        if (path == "/icon.png") { reply(200, "image/png", std::string((const char *)ICON_PNG, sizeof(ICON_PNG))); continue; }
        if (path == "/_tick") { fake_ms += (uint32_t)atol(args.empty() ? "0" : args[0].second.c_str()); reply(200, "text/plain", "ok"); continue; }
        if (path == "/_sethome") {   /* /_sethome?ip=X&ssid=Y: pretend to be on home Wi-Fi (empty ip: not) */
            home_ip = args.size() > 0 ? args[0].second : "";
            home_ssid = args.size() > 1 ? args[1].second : "";
            reply(200, "text/plain", "ok"); continue;
        }
        if (path == "/_setver") { fw_version = args[0].second; reply(200, "text/plain", "ok"); continue; }
        if (path == "/_vcmp") { char b[8]; snprintf(b, sizeof(b), "%d", version_cmp(args[0].second.c_str(), args[1].second.c_str())); reply(200, "text/plain", b); continue; }
        if (path == "/_seed") { rnd_state = (uint32_t)atol(args[0].second.c_str()); reply(200, "text/plain", "ok"); continue; }
        if (path == "/mem") { reply(200, "application/json", "{\"free\":187392,\"block\":110580,\"min\":171008}"); continue; }
        if (path == "/_cmdhsize") {              /* commander history's saved size */
            static uint8_t hb[CMDH_SAVE_MAX];
            char b[16];
            snprintf(b, sizeof(b), "%u", (unsigned)cmdh_pack(hb, sizeof(hb)));
            reply(200, "text/plain", b);
            continue;
        }
        if (path == "/_packsize") {
            static uint8_t pk[GAME_PACK_MAX];
            char b[16];
            game_select(1);
            snprintf(b, sizeof(b), "%u", (unsigned)game_pack(pk, sizeof(pk)));
            game_select(0);
            reply(200, "text/plain", b);
            continue;
        }
        if (path == "/_reboot") {                  /* the same steps as the board's save / load */
            static game_t img;
            static settings_t s;
            static game_opts_t ob;
            static uint8_t pk[GAME_PACK_MAX];
            game_select(0);
            game_save_image(&img);
            memcpy(&s, &cfg, sizeof(s));
            game_b_opts_image(&ob);
            game_select(1);
            uint32_t pn = game_pack(pk, sizeof(pk));
            game_select(0);
            static uint8_t hb[CMDH_SAVE_MAX];
            uint32_t hn = cmdh_pack(hb, sizeof(hb));
            game_defaults();                       /* memory gone */
            if (hn) cmdh_load(hb, hn);
            fake_ms = 500;                         /* clock starts over */
            bool ok = game_settings_load(&s, sizeof(s)) && game_b_opts_load(&ob, sizeof(ob)) && game_load(&img, sizeof(img));
            game_select(1);
            if (!pn || !game_unpack(pk, pn)) ok = false;
            game_select(0);
            game_dirty = settings_dirty = false;
            game_dirty_mask = 0;
            reply(200, "text/plain", ok ? "ok" : "fail");
            continue;
        }
        int code = api_handle(path, args, body, type);
        if (!code) reply(404, "text/plain", "not found");
        else reply(code, type, body);
    }
    return 0;
}
