/* MTG-ESP Mini: the phone page's requests (/state, /act, /chart, /lists,
   /plane, /settings), answered from game.cpp. No Arduino code, so the
   PC test server uses the same file. */
#ifndef MINI_API_H
#define MINI_API_H

#include <string>
#include <vector>
#include <utility>

typedef std::vector<std::pair<std::string, std::string> > api_args_t;

/* Fills body and type; returns the HTTP status, or 0 if the path isn't
   one of these. */
int api_handle(const std::string &path, const api_args_t &args, std::string &body, std::string &type);

/* Adds a JSON string (quoted, escaped). */
void json_str(std::string &j, const char *t);

/* Compares versions like "0.10.2" (a leading v is ignored): <0, 0, >0. */
int version_cmp(const char *a, const char *b);

/* Supplied by the platform: Wi-Fi status lines for Setup > Device. */
void plat_device_info(std::string &json);   /* adds ,"key":value pairs */
extern bool api_restart_requested;          /* Setup > Restart */

#endif
