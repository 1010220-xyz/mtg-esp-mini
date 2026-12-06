/* MTG-ESP Mini: firmware updates over Wi-Fi (see ota.h).

   Requests:
     /ota/check   board online: asks GitHub Releases for the latest
                  release and says whether it is newer. Answers
                  "lowmem" when the board hasn't enough free memory for
                  the secure connection (the phone does it instead), and
                  "toobig" when the file wouldn't fit the update slot
     /ota/pull    the board downloads and installs it (runs in ota_loop)
     /ota/status  progress of /ota/pull
     /ota/upload  a firmware file sent by the phone (form upload)

   The Update library writes to the other app slot and only switches
   over once the whole image is in and its checksum is right, so a cut
   download or a power cut leaves the old version running. */
#include <Arduino.h>
#include <WiFi.h>
#include <NetworkClientSecure.h>
#include <HTTPClient.h>
#include <Update.h>
#include <esp_ota_ops.h>
#include <esp_heap_caps.h>
#include "ota.h"
#include "api.h"
#include "certs.h"
#include "version.h"

/* Rollback setting: newer cores call it CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE,
   older ones CONFIG_APP_ROLLBACK_ENABLE. */
#if defined(CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE) || defined(CONFIG_APP_ROLLBACK_ENABLE)
#define MINI_ROLLBACK 1
#endif

static WebServer *srv;
static bool (*is_online)(void);
static void (*save_game)(void);
static void (*pump_web)(void);

enum { OTA_IDLE, OTA_QUEUED, OTA_DOWNLOAD, OTA_DONE, OTA_ERROR };
static int state = OTA_IDLE;
static int pct = 0;
static String message;
static String latest_version, latest_url;    /* from GitHub Releases */
static int latest_size = 0;

/* A secure (TLS) connection needs about 40 KB of memory, some of it in
   one piece. Below these, the board leaves the download to a phone. */
#define OTA_MIN_FREE (64 * 1024)
#define OTA_MIN_BLOCK (36 * 1024)
static bool upload_ok = false;
static String upload_error;
static uint32_t restart_at = 0;
static int last_code = 0;                    /* GitHub's last answer (404: no release yet) */

/* ---------- reading latest.json ---------- */
/* the value of "key":"value" in a small JSON text */
static String json_value(const String &j, const char *key, int from = 0)
{
  String k = String("\"") + key + "\"";
  int i = j.indexOf(k, from);
  if (i < 0) return "";
  i = j.indexOf(':', i + k.length());
  if (i < 0) return "";
  i = j.indexOf('"', i);
  if (i < 0) return "";
  int e = j.indexOf('"', i + 1);
  return e < 0 ? "" : j.substring(i + 1, e);
}

static bool https_get(HTTPClient &http, NetworkClientSecure &client, const String &url, const char *accept = nullptr)
{
  client.setCACert(UPDATE_ROOT_CAS);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.setUserAgent("MTG-ESP-Mini/" MINI_VERSION);
  http.setTimeout(15000);
  if (!http.begin(client, url)) return false;
  if (accept) http.addHeader("Accept", accept);       /* after begin(), which clears headers */
  int code = http.GET();
  last_code = code;
  if (code != 200) {
    Serial.printf("[ota] %s: HTTP %d %s\n", url.c_str(), code, code < 0 ? http.errorToString(code).c_str() : "");
    message = code < 0 ? String("couldn't reach GitHub (") + http.errorToString(code) + ")"
                       : String("GitHub answered ") + code;
    http.end();
    return false;
  }
  return true;
}

static bool enough_memory(void)
{
  uint32_t fr = ESP.getFreeHeap(), blk = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
  if (fr >= OTA_MIN_FREE && blk >= OTA_MIN_BLOCK) return true;
  Serial.printf("[ota] not enough memory for GitHub (free %u, largest block %u): the phone does it\n",
                (unsigned)fr, (unsigned)blk);
  message = "not enough free memory";
  return false;
}

/* the size of the update slot the next version goes into */
static int slot_size(void)
{
  const esp_partition_t *p = esp_ota_get_next_update_partition(NULL);
  return p ? (int)p->size : 0;
}

/* GitHub's latest release: its version (tag vX.Y.Z) and the -update.bin
   file's address and size */
static bool fetch_latest(void)
{
  NetworkClientSecure client;
  HTTPClient http;
  if (!https_get(http, client, MINI_API_LATEST, "application/vnd.github+json")) return false;
  String body = http.getString();
  http.end();
  latest_version = json_value(body, "tag_name");
  if (latest_version.startsWith("v") || latest_version.startsWith("V")) latest_version.remove(0, 1);
  latest_url = "";
  latest_size = 0;
  const String key = "\"browser_download_url\"";
  for (int i = body.indexOf(key); i >= 0; i = body.indexOf(key, i + 1)) {
    String url = json_value(body, "browser_download_url", i);
    if (!url.endsWith("-update.bin")) continue;
    latest_url = url;
    int s = body.lastIndexOf("\"size\":", i);           /* this file's size comes before its address */
    if (s >= 0) latest_size = atoi(body.c_str() + s + 7);
    break;
  }
  if (latest_version.isEmpty() || latest_url.isEmpty()) {
    message = "the latest release has no -update.bin file";
    return false;
  }
  return true;
}

static void reply_json(int code, const String &j)
{
  srv->sendHeader("Cache-Control", "no-store");
  srv->send(code, "application/json", j);
}

static String jstr(const String &s)
{
  std::string o;
  json_str(o, s.c_str());
  return String(o.c_str());
}

static void handle_check(void)
{
  String j = "{\"cur\":\"" MINI_VERSION "\",\"online\":";
  if (!is_online()) {
    reply_json(200, j + "false}");
    return;
  }
  if (!enough_memory()) {
    reply_json(200, j + "true,\"lowmem\":true}");
    return;
  }
  if (!fetch_latest()) {
    /* 404 from the API: GitHub answered, there's just no release yet */
    reply_json(200, j + "true,\"latest\":\"\",\"err\":" + jstr(message) + (last_code == 404 ? ",\"norelease\":true}" : "}"));
    return;
  }
  bool newer = version_cmp(latest_version.c_str(), MINI_VERSION) > 0;
  bool toobig = latest_size > slot_size();
  Serial.printf("[ota] latest release %s (running %s), %d bytes, slot %d\n", latest_version.c_str(), MINI_VERSION,
                latest_size, slot_size());
  reply_json(200, j + "true,\"latest\":" + jstr(latest_version) + ",\"newer\":" + (newer ? "true" : "false") +
                  ",\"size\":" + latest_size + ",\"slot\":" + slot_size() + (toobig ? ",\"toobig\":true}" : "}"));
}

static void handle_pull(void)
{
  if (state == OTA_QUEUED || state == OTA_DOWNLOAD) { reply_json(200, "{\"ok\":true}"); return; }
  if (!is_online() || latest_url.isEmpty() || !enough_memory()) { reply_json(200, "{\"ok\":false}"); return; }
  state = OTA_QUEUED;
  pct = 0;
  message = "";
  reply_json(200, "{\"ok\":true}");
}

static void handle_status(void)
{
  static const char *const names[] = {"idle", "download", "download", "done", "error"};
  reply_json(200, String("{\"state\":\"") + names[state] + "\",\"pct\":" + pct + ",\"msg\":" + jstr(message) + "}");
}

/* ---------- the board downloads it ---------- */
static void pull_now(void)
{
  NetworkClientSecure client;
  HTTPClient http;
  uint8_t buf[1024];
  state = OTA_DOWNLOAD;
  Serial.printf("[ota] downloading %s\n", latest_url.c_str());
  if (!https_get(http, client, latest_url)) { state = OTA_ERROR; return; }
  int total = http.getSize();
  if (total <= 0 || total > slot_size() || !Update.begin(total, U_FLASH)) {
    message = total <= 0 ? "download has no size"
            : total > slot_size() ? "too big for the update slot"
                                  : String("can't start: ") + Update.errorString();
    http.end();
    state = OTA_ERROR;
    return;
  }
  NetworkClient *stream = http.getStreamPtr();
  int got = 0;
  uint32_t last_data = millis();
  while (got < total) {
    size_t avail = stream->available();
    if (avail) {
      int n = stream->readBytes(buf, avail < sizeof(buf) ? avail : sizeof(buf));
      if (n > 0 && Update.write(buf, n) != (size_t)n) { message = Update.errorString(); break; }
      got += n;
      pct = (int)((int64_t)got * 100 / total);
      last_data = millis();
    } else if (!stream->connected() || millis() - last_data > 20000) {
      message = "download stopped";
      break;
    } else {
      delay(2);
    }
    pump_web();                          /* phones still get answers (and progress) */
  }
  http.end();
  if (got < total) { Update.abort(); state = OTA_ERROR; Serial.printf("[ota] failed: %s\n", message.c_str()); return; }
  if (!Update.end(true)) {
    message = String("install failed: ") + Update.errorString();
    state = OTA_ERROR;
    Serial.printf("[ota] %s\n", message.c_str());
    return;
  }
  Serial.printf("[ota] installed %s, restarting\n", latest_version.c_str());
  state = OTA_DONE;
  pct = 100;
  restart_at = millis() + 3000;          /* time for the phone to see "done" */
}

/* ---------- the phone sends it ---------- */
static void handle_upload_data(void)
{
  HTTPUpload &up = srv->upload();
  if (up.status == UPLOAD_FILE_START) {
    upload_ok = false;
    upload_error = "";
    Serial.printf("[ota] receiving %s from a phone\n", up.filename.c_str());
    if (!Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)) upload_error = Update.errorString();
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (upload_error.isEmpty() && Update.write(up.buf, up.currentSize) != up.currentSize)
      upload_error = Update.errorString();
  } else if (up.status == UPLOAD_FILE_END) {
    if (upload_error.isEmpty()) {
      if (Update.end(true)) upload_ok = true;
      else upload_error = Update.errorString();
    } else {
      Update.abort();
    }
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    Update.abort();
    upload_error = "upload cut off";
  }
}

static void handle_upload_done(void)
{
  if (upload_ok) {
    Serial.printf("[ota] installed from a phone, restarting\n");
    srv->send(200, "text/plain", "ok");
    restart_at = millis() + 1500;
  } else {
    if (upload_error.isEmpty()) upload_error = "no file received";
    Serial.printf("[ota] upload failed: %s\n", upload_error.c_str());
    srv->send(400, "text/plain", upload_error);
  }
}

/* ---------- start-up and loop ---------- */
#ifdef MINI_ROLLBACK
/* After an update the new version is on trial: if it stops before
   running for a minute, the board goes back to the old one at the next
   start. (Arduino's start-up code asks this.) */
bool verifyRollbackLater() { return true; }
#endif

void ota_setup(WebServer &server, bool (*online)(void), void (*save)(void), void (*pump)(void))
{
  srv = &server;
  is_online = online;
  save_game = save;
  pump_web = pump;
  server.on("/ota/check", handle_check);
  server.on("/ota/pull", handle_pull);
  server.on("/ota/status", handle_status);
  server.on("/ota/upload", HTTP_POST, handle_upload_done, handle_upload_data);
  const esp_partition_t *run = esp_ota_get_running_partition();
  Serial.printf("[ota] running from %s\n", run ? run->label : "?");
}

void ota_loop(void)
{
  static bool marked = false;
  if (!marked && millis() > 60000) {     /* a minute up and running: keep this version */
    marked = true;
#ifdef MINI_ROLLBACK
    esp_ota_img_states_t st;
    const esp_partition_t *run = esp_ota_get_running_partition();
    if (esp_ota_get_state_partition(run, &st) == ESP_OK && st == ESP_OTA_IMG_PENDING_VERIFY) {
      esp_ota_mark_app_valid_cancel_rollback();
      Serial.printf("[ota] new version confirmed\n");
    }
#endif
  }
  if (state == OTA_QUEUED) pull_now();
  if (restart_at && (int32_t)(millis() - restart_at) >= 0) {
    save_game();
    ESP.restart();
  }
}
