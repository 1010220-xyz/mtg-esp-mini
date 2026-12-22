/* PC test program for the 7" table display (table7/table.cpp). Lines in:
     layout N ODD EVEN        prints the seat rectangles
     state <json>             reads a /state answer; prints ok or bad
     view FLIP FACE           how to draw
     note <text>  join <text> the middle strip's texts
     draw <file.ppm>          draws; prints how many pixels were sent; saves
                              the panel as it would look (only sent areas)
     page <file.ppm>          a sample full-screen page */
#include "../table7/table.h"
#include <stdio.h>
#include <string.h>
#include <iostream>

static uint16_t fb[SCR_W * SCR_H], wk[SCR_W * SCR_H], panel[SCR_W * SCR_H];

static void send(const std::vector<rect_t> &d, const std::string &file)
{
    long n = 0;
    for (size_t i = 0; i < d.size(); i++) {
        for (int y = d[i].y; y < d[i].y + d[i].h; y++) memcpy(panel + y * SCR_W + d[i].x, fb + y * SCR_W + d[i].x, d[i].w * 2);
        n += (long)d[i].w * d[i].h;
    }
    FILE *f = fopen(file.c_str(), "wb");
    fprintf(f, "P6 %d %d 255\n", SCR_W, SCR_H);
    for (int i = 0; i < SCR_W * SCR_H; i++) {
        unsigned char c[3] = {(unsigned char)((panel[i] >> 11) * 255 / 31), (unsigned char)((panel[i] >> 5 & 63) * 255 / 63), (unsigned char)((panel[i] & 31) * 255 / 31)};
        fwrite(c, 1, 3, f);
    }
    fclose(f);
    printf("%ld %s\n", n, memcmp(panel, fb, sizeof(fb)) ? "STALE" : "same");
}

int main()
{
    screen_t scr(fb, wk);
    table_t t = table_t();
    view_t v = {false, true, "", ""};
    std::string l;
    while (std::getline(std::cin, l)) {
        size_t sp = l.find(' ');
        std::string c = l.substr(0, sp), a = sp == std::string::npos ? "" : l.substr(sp + 1);
        if (c == "layout") {
            int n, o, e;
            rect_t r[T_PLAYERS];
            sscanf(a.c_str(), "%d %d %d", &n, &o, &e);
            table_layout(n, o, e, r);
            printf("[");
            for (int i = 0; i < n; i++) printf("%s[%d,%d,%d,%d]", i ? "," : "", r[i].x, r[i].y, r[i].w, r[i].h);
            printf("]\n");
        } else if (c == "state") printf("%s\n", table_parse(a.data(), a.size(), t) ? "ok" : "bad");
        else if (c == "view") { v.flip = a[0] == '1'; v.face = a[2] == '1'; printf("ok\n"); }
        else if (c == "note") { v.note = a; printf("ok\n"); }
        else if (c == "join") { v.join = a; printf("ok\n"); }
        else if (c == "draw") send(scr.draw_table(t, v), a);
        else if (c == "page") {
            std::vector<button_t> b(2);
            b[0].r = {32, 380, 360, 72}; b[0].label = "Turn picture round"; b[0].strong = true;
            b[1].r = {408, 380, 360, 72}; b[1].label = "Back"; b[1].strong = false;
            send(scr.draw_page("Wi-Fi setup", {"1. On your phone, join MTG-Table-1A2B", "    Password: mini1234", "2. Open http://192.168.4.1"}, b, v.flip), a);
        }
        fflush(stdout);
    }
}
