/* MTG-ESP Mini, phone app: the part that does the board's job on a
   phone. It runs the game (mtg_esp_mini/game.cpp + api.cpp, the same
   files the board uses), serves the phone page over the network and
   saves to files. No Android code in here, so it also runs on a PC
   (test/app_host.cpp). */
#ifndef APP_CORE_H
#define APP_CORE_H

#include <string>

/* Loads the saved game from dir and starts serving. Uses port, or one of
   the next 9 if it's taken. Returns the port in use, 0 if it failed. */
int app_start(const std::string &dir, int port);

/* Saves and stops serving. */
void app_stop(void);

/* How players reach this phone; shown on /join and Setup > Device.
   ssid is empty when players use the Wi-Fi this phone is on. ip is empty
   while there's no network. */
void app_set_net(const std::string &ssid, const std::string &pass, const std::string &ip);

#endif
