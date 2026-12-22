/* PC test of the phone app's server (android/.../app_core.cpp).
   Usage: app-host DIR PORT. Prints the port, then reads lines:
     net SSID|PASS|IP    what players use to connect
     quit                save and stop */
#include "app_core.h"
#include <stdio.h>
#include <stdlib.h>
#include <iostream>

int main(int argc, char **argv)
{
    if (argc < 3) return 2;
    int port = app_start(argv[1], atoi(argv[2]));
    printf("%d\n", port);
    fflush(stdout);
    if (!port) return 1;
    std::string l;
    while (std::getline(std::cin, l) && l != "quit") {
        if (l.compare(0, 4, "net ") != 0) continue;
        size_t a = l.find('|'), b = l.find('|', a + 1);
        app_set_net(l.substr(4, a - 4), l.substr(a + 1, b - a - 1), l.substr(b + 1));
        printf("ok\n");
        fflush(stdout);
    }
    app_stop();
    return 0;
}
