/* MTG-ESP Mini: firmware updates over Wi-Fi.
   1. The board downloads the update from GitHub Releases itself (home
      Wi-Fi, and enough free memory for a secure connection).
   2. If it can't, the phone downloads it (Pages copy) and sends it over.
   A file too big for the update slot is refused: USB only.
   3. If the phone can't reach GitHub either, it gets a link to the file
      and a file picker.
   The phone page drives this (Setup > Device > Check for updates). */
#ifndef MINI_OTA_H
#define MINI_OTA_H

#include <WebServer.h>

/* pump: answers web requests while a download runs */
void ota_setup(WebServer &server, bool (*online)(void), void (*save)(void), void (*pump)(void));
void ota_loop(void);

#endif
