/* See app_core.h. One thread owns the game and answers every phone; the
   only things shared with other threads are the network details (locked)
   and the stop pipe. */
#include "app_core.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#include <mutex>
#include <random>
#include <thread>
#include <vector>

/* after the system headers: game.h makes "gs" a macro, and they use that name */
#include "game.h"
#include "api.h"
#include "page.h"
#include "icon.h"
#include "version.h"
#include "qrcodegen.h"

#define SAVE_DELAY_MS 500        /* save this long after the first change */
#define MAX_CLIENTS 64
#define MAX_REQUEST 8192
#define CLIENT_TIMEOUT_MS 10000
#define CMDH_FILE_MAX 8192       /* a phone has room for all of the commander history */

/* ---------- platform hooks for game.cpp ---------- */
static uint64_t clock_ms(void)
{
    struct timespec t;
#ifdef CLOCK_BOOTTIME
    clock_gettime(CLOCK_BOOTTIME, &t);     /* keeps counting while the phone sleeps */
#else
    clock_gettime(CLOCK_MONOTONIC, &t);
#endif
    return (uint64_t)t.tv_sec * 1000 + (uint64_t)t.tv_nsec / 1000000;
}

uint32_t plat_ms(void)
{
    static const uint64_t start = clock_ms();
    return (uint32_t)(clock_ms() - start) + 1000;
}

uint32_t plat_random(void)
{
    static std::random_device rd;
    return (uint32_t)rd();
}

/* ---------- network details ---------- */
static std::mutex net_lock;
static std::string net_ssid, net_pass, net_ip;
static int net_port = 0;

void app_set_net(const std::string &ssid, const std::string &pass, const std::string &ip)
{
    std::lock_guard<std::mutex> l(net_lock);
    net_ssid = ssid; net_pass = pass; net_ip = ip;
}

static std::string base_url(void)              /* net_lock held */
{
    return "http://" + net_ip + ":" + std::to_string(net_port);
}

void plat_device_info(std::string &j)
{
    std::lock_guard<std::mutex> l(net_lock);
    j += ",\"app\":1,\"ver\":\"" MINI_VERSION "\",\"hotspot\":";
    json_str(j, net_ssid.c_str());
    j += ",\"home\":\"\",\"mdns\":\"\",\"ip\":";
    json_str(j, net_ip.c_str());
    j += ",\"url\":";
    json_str(j, net_ip.empty() ? "" : base_url().c_str());
    j += ",\"pages\":\"" MINI_PAGES_URL "\",\"releases\":\"" MINI_RELEASES_URL "\"";
}

/* ---------- saving: one file per item, like the board's keys ---------- */
static std::string save_dir;

/* Written to a second file first, then swapped in, so a phone that dies
   mid-save keeps the previous one. */
static bool file_put(const char *name, const void *data, size_t n)
{
    std::string path = save_dir + "/" + name, tmp = path + ".tmp";
    FILE *f = fopen(tmp.c_str(), "wb");
    if (!f) return false;
    bool ok = fwrite(data, 1, n, f) == n;
    ok = fflush(f) == 0 && ok;
    ok = fsync(fileno(f)) == 0 && ok;
    ok = fclose(f) == 0 && ok;
    if (ok) ok = rename(tmp.c_str(), path.c_str()) == 0;
    if (!ok) remove(tmp.c_str());
    return ok;
}

static std::vector<uint8_t> file_get(const char *name)
{
    std::vector<uint8_t> v;
    FILE *f = fopen((save_dir + "/" + name).c_str(), "rb");
    if (!f) return v;
    uint8_t buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0 && v.size() < 1000000) v.insert(v.end(), buf, buf + n);
    fclose(f);
    return v;
}

static void file_del(const char *name) { remove((save_dir + "/" + name).c_str()); }

static bool anything_dirty(void) { return game_dirty || settings_dirty || cmdh_dirty; }

static void save_now(void)
{
    static game_t img;
    bool ok = true;
    game_select(0);
    if (settings_dirty) {
        game_opts_t ob;
        settings_dirty = false;
        game_b_opts_image(&ob);
        bool s = file_put("cfg", &cfg, sizeof(cfg));
        s = file_put("optb", &ob, sizeof(ob)) && s;
        if (!game_b_on()) file_del("gameb");
        if (!s) { settings_dirty = true; ok = false; }
    }
    if (cmdh_dirty) {
        static uint8_t hb[CMDH_FILE_MAX];
        cmdh_dirty = false;
        uint32_t n = cmdh_pack(hb, sizeof(hb));
        if (n == 0) file_del("cmdh");
        else if (!file_put("cmdh", hb, n)) { cmdh_dirty = true; ok = false; }
    }
    if (game_dirty) {
        uint8_t mask = game_dirty_mask, left = 0;
        game_dirty = false;
        game_dirty_mask = 0;
        for (int g = 0; g < GAMES; g++) {
            if (!(mask & (1 << g)) || (g == 1 && !game_b_on())) continue;
            game_select(g);                    /* both full size: no need to pack game B here */
            game_save_image(&img);
            game_select(0);
            if (!file_put(g ? "gameb" : "game", &img, sizeof(img))) left |= (uint8_t)(1 << g);
        }
        if (left) { game_dirty_mask = left; game_dirty = true; ok = false; }
    }
    if (!ok) fprintf(stderr, "[app] saving failed: %s\n", strerror(errno));
}

static void load_all(void)
{
    game_defaults();
    std::vector<uint8_t> v = file_get("cfg");
    if (v.size() == sizeof(settings_t)) game_settings_load(v.data(), (uint32_t)v.size());
    v = file_get("optb");
    if (v.size() == sizeof(game_opts_t)) game_b_opts_load(v.data(), (uint32_t)v.size());
    for (int g = 0; g < GAMES; g++) {
        game_select(g);
        v = file_get(g ? "gameb" : "game");
        if (v.size() != sizeof(game_t) || !game_load(v.data(), (uint32_t)v.size()))
            game_new(game_players(), cfg.start_life);
    }
    game_select(0);
    v = file_get("cmdh");
    if (!v.empty() && v.size() <= CMDH_FILE_MAX) cmdh_load(v.data(), (uint32_t)v.size());
    game_dirty = settings_dirty = cmdh_dirty = false;
    game_dirty_mask = 0;
}

/* ---------- the join page ---------- */
static std::string html_escape(const std::string &t)
{
    std::string o;
    for (char c : t) {
        if (c == '&') o += "&amp;";
        else if (c == '<') o += "&lt;";
        else if (c == '>') o += "&gt;";
        else if (c == '"') o += "&quot;";
        else o += c;
    }
    return o;
}

static std::string qr_svg(const std::string &text)
{
    static uint8_t qr[qrcodegen_BUFFER_LEN_MAX], tmp[qrcodegen_BUFFER_LEN_MAX];
    if (!qrcodegen_encodeText(text.c_str(), tmp, qr, qrcodegen_Ecc_MEDIUM, qrcodegen_VERSION_MIN,
                              qrcodegen_VERSION_MAX, qrcodegen_Mask_AUTO, true)) return "";
    int n = qrcodegen_getSize(qr), full = n + 8;       /* 4 blank squares on every side */
    std::string s = "<svg class='qr' shape-rendering='crispEdges' viewBox='0 0 " + std::to_string(full) + " " +
                    std::to_string(full) + "'><rect width='100%' height='100%' fill='#fff'/><path d='";
    for (int y = 0; y < n; y++)
        for (int x = 0; x < n; x++)
            if (qrcodegen_getModule(qr, x, y))
                s += "M" + std::to_string(x + 4) + "," + std::to_string(y + 4) + "h1v1h-1z";
    return s + "'/></svg>";
}

/* the text phones understand as "join this Wi-Fi" */
static std::string wifi_qr_text(const std::string &ssid, const std::string &pass)
{
    auto esc = [](const std::string &t) {
        std::string o;
        for (char c : t) { if (strchr("\\;,:\"", c)) o += '\\'; o += c; }
        return o;
    };
    if (pass.empty()) return "WIFI:T:nopass;S:" + esc(ssid) + ";;";
    return "WIFI:T:WPA;S:" + esc(ssid) + ";P:" + esc(pass) + ";;";
}

static std::string join_page(void)
{
    std::lock_guard<std::mutex> l(net_lock);
    std::string h = R"HTML(<!doctype html><html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Join the game</title><style>
body{margin:0;padding:12px 16px;background:#0d0d12;color:#fff;font-family:-apple-system,Segoe UI,Roboto,sans-serif;text-align:center}
.box{background:#1a1a2e;padding:12px;border-radius:12px;margin:12px auto;max-width:420px}
h2{margin:6px 0}h3{margin:2px 0 8px}.qr{width:min(62vw,240px);border-radius:8px;display:block;margin:0 auto 8px}
.v{font-size:19px;font-weight:700;word-break:break-all;-webkit-user-select:text;user-select:text}.s{font-size:14px;opacity:.8;line-height:1.45}
a.b{display:block;max-width:420px;margin:12px auto;padding:13px;border-radius:10px;background:#2e6b8a;color:#fff;text-decoration:none;font-weight:700}
</style>)HTML";
    if (net_ip.empty()) h += "<meta http-equiv='refresh' content='3'>";
    h += "</head><body><h2>Join the game</h2>";
    if (net_ip.empty()) {
        h += "<div class='box' id='nonet'>No network yet. Connect the host phone to Wi-Fi, or turn on its hotspot. This page checks again by itself.</div>";
    } else {
        std::string url = base_url() + "/";
        if (!net_ssid.empty()) {
            h += "<div class='box' id='wifi'><h3>1. Join the Wi-Fi</h3>" + qr_svg(wifi_qr_text(net_ssid, net_pass));
            h += "<div class='v'>" + html_escape(net_ssid) + "</div>";
            if (!net_pass.empty()) h += "<div class='s'>Password</div><div class='v'>" + html_escape(net_pass) + "</div>";
            h += "<p class='s'>This Wi-Fi has no internet. If your phone asks, choose to stay connected.</p></div>";
        }
        h += std::string("<div class='box' id='open'><h3>") + (net_ssid.empty() ? "Scan to open the game" : "2. Open the game") + "</h3>";
        h += qr_svg(url) + "<div class='v'>" + html_escape(url) + "</div><p class='s'>";
        h += net_ssid.empty() ? "Be on the same Wi-Fi as the host phone. "
                              : "If it doesn't load, turn off mobile data and try again. ";
        h += "Nothing to install.</p></div>";
    }
    return h + "<a class='b' href='/'>Back to the game</a></body></html>";
}

/* ---------- web server ---------- */
struct client_t {
    int fd;
    uint64_t since;
    std::string in, out;
    size_t sent;
    bool answering;
};

static std::thread worker;
static int listen_fd = -1, stop_pipe[2] = {-1, -1};

static int hex(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static std::string url_decode(const std::string &s)
{
    std::string o;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '+') o += ' ';
        else if (s[i] == '%' && i + 2 < s.size() && hex(s[i + 1]) >= 0 && hex(s[i + 2]) >= 0) {
            o += (char)(hex(s[i + 1]) * 16 + hex(s[i + 2]));
            i += 2;
        } else o += s[i];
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
            a.push_back(std::make_pair(url_decode(kv.substr(0, eq)),
                                       eq == std::string::npos ? "" : url_decode(kv.substr(eq + 1))));
        i = amp + 1;
    }
    return a;
}

static std::string response(int code, const std::string &type, const std::string &body, const std::string &extra = "")
{
    const char *t = code == 200 ? "OK" : code == 302 ? "Found" : code == 404 ? "Not Found" : code == 405 ? "Method Not Allowed" : "Error";
    return "HTTP/1.1 " + std::to_string(code) + " " + t + "\r\nContent-Type: " + type +
           (type.compare(0, 5, "text/") == 0 ? "; charset=utf-8" : "") + "\r\nContent-Length: " +
           std::to_string(body.size()) + "\r\nCache-Control: no-store\r\n" + extra + "Connection: close\r\n\r\n" + body;
}

/* The board's page, told that it's running in the app (page.h checks
   window.APP and leaves out the board-only parts). */
static const std::string &app_page(void)
{
    static std::string p;
    if (p.empty()) {
        const std::string mark = "<meta charset=\"utf-8\">";
        p = PAGE;
        size_t at = p.find(mark);
        if (at != std::string::npos) p.insert(at + mark.size(), "<script>window.APP=1</script>");
    }
    return p;
}

static std::string answer(const std::string &request)
{
    size_t a = request.find(' '), b = a == std::string::npos ? a : request.find(' ', a + 1);
    if (b == std::string::npos) return response(400, "text/plain", "bad request");
    if (request.compare(0, a, "GET") != 0) return response(405, "text/plain", "GET only");
    std::string target = request.substr(a + 1, b - a - 1);
    size_t qm = target.find('?');
    std::string path = target.substr(0, qm), q = qm == std::string::npos ? "" : target.substr(qm + 1);

    if (path == "/" || path == "/index.html" || strcasecmp(path.c_str(), "/game/a") == 0 || strcasecmp(path.c_str(), "/game/b") == 0)
        return response(200, "text/html", app_page());
    if (path == "/icon.png") return response(200, "image/png", std::string((const char *)ICON_PNG, sizeof(ICON_PNG)));
    if (path == "/join") return response(200, "text/html", join_page());

    std::string body, type;
    int code = api_handle(path, parse_query(q), body, type);
    api_restart_requested = false;             /* nothing to restart here */
    if (code) return response(code, type, body);
    if (path == "/mem" || path == "/favicon.ico" || path.compare(0, 5, "/ota/") == 0) return response(404, "text/plain", "not in the app");
    return response(302, "text/plain", "", "Location: /\r\n");
}

static void serve(void)
{
    std::vector<client_t> cl;
    uint64_t dirty_since = 0;
    for (;;) {
        std::vector<struct pollfd> p;
        p.push_back({stop_pipe[0], POLLIN, 0});
        p.push_back({listen_fd, (short)(cl.size() < MAX_CLIENTS ? POLLIN : 0), 0});
        for (auto &c : cl) p.push_back({c.fd, (short)(c.answering ? POLLOUT : POLLIN), 0});
        int wait = dirty_since ? 100 : cl.empty() ? -1 : 1000;
        if (poll(p.data(), (nfds_t)p.size(), wait) < 0 && errno != EINTR) break;
        if (p[0].revents) break;
        uint64_t now = clock_ms();

        for (size_t i = cl.size(); i-- > 0;) {     /* before new ones are added: p matches cl */
            client_t &c = cl[i];
            short ev = p[i + 2].revents;
            bool done = false;
            if (!c.answering && (ev & (POLLIN | POLLHUP | POLLERR))) {
                char buf[4096];
                ssize_t n = recv(c.fd, buf, sizeof(buf), 0);
                if (n > 0) {
                    c.in.append(buf, (size_t)n);
                    if (c.in.find("\r\n\r\n") != std::string::npos) { c.out = answer(c.in); c.answering = true; }
                    else if (c.in.size() > MAX_REQUEST) { c.out = response(400, "text/plain", "too long"); c.answering = true; }
                } else if (n == 0 || (errno != EAGAIN && errno != EINTR)) done = true;
            }
            if (!done && c.answering) {
                ssize_t n = send(c.fd, c.out.data() + c.sent, c.out.size() - c.sent, MSG_NOSIGNAL);
                if (n > 0) { c.sent += (size_t)n; c.since = now; }
                else if (n < 0 && errno != EAGAIN && errno != EINTR) done = true;
                if (c.sent == c.out.size()) { shutdown(c.fd, SHUT_WR); done = true; }
            }
            if (!done && now - c.since > CLIENT_TIMEOUT_MS) done = true;   /* phone wandered off */
            if (done) { close(c.fd); cl.erase(cl.begin() + (long)i); }
        }
        if (p[1].revents & POLLIN) {
            int fd = accept(listen_fd, NULL, NULL);
            if (fd >= 0) {
                fcntl(fd, F_SETFL, O_NONBLOCK);
                fcntl(fd, F_SETFD, FD_CLOEXEC);
                cl.push_back({fd, now, "", "", 0, false});
            }
        }
        if (anything_dirty()) {
            if (!dirty_since) dirty_since = now;
            else if (now - dirty_since >= SAVE_DELAY_MS) { save_now(); dirty_since = anything_dirty() ? now : 0; }
        } else dirty_since = 0;
    }
    for (auto &c : cl) close(c.fd);
    if (anything_dirty()) save_now();
}

int app_start(const std::string &dir, int port)
{
    if (listen_fd >= 0) return net_port;       /* already running */
    int fd = socket(AF_INET, SOCK_STREAM, 0), one = 1, got = 0;
    if (fd < 0) return 0;
    fcntl(fd, F_SETFD, FD_CLOEXEC);
    fcntl(fd, F_SETFL, O_NONBLOCK);
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    for (int k = 0; k < 10 && !got; k++) {
        struct sockaddr_in a;
        memset(&a, 0, sizeof(a));
        a.sin_family = AF_INET;
        a.sin_addr.s_addr = htonl(INADDR_ANY);
        a.sin_port = htons((uint16_t)(port + k));
        if (bind(fd, (struct sockaddr *)&a, sizeof(a)) == 0) got = port + k;
        else if (errno != EADDRINUSE) break;
    }
    if (!got || listen(fd, 32) != 0 || pipe(stop_pipe) != 0) { close(fd); return 0; }
    listen_fd = fd;
    { std::lock_guard<std::mutex> l(net_lock); net_port = got; }
    save_dir = dir;
    load_all();
    worker = std::thread(serve);
    return got;
}

void app_stop(void)
{
    if (listen_fd < 0) return;
    char x = 1;
    if (write(stop_pipe[1], &x, 1) == 1) worker.join();
    else worker.detach();
    close(listen_fd);
    close(stop_pipe[0]);
    close(stop_pipe[1]);
    listen_fd = stop_pipe[0] = stop_pipe[1] = -1;
}
