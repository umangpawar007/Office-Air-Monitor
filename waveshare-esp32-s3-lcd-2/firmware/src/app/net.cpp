// Wi-Fi (networks from NVS, tried in order), NTP, and ONE persistent TLS WebSocket to the HA WebSocket API via
// Nabu Casa as the non-admin user "IoT Devices" (token from NVS).
// v0.4.0: everything goes over this one session (it was two TLS sessions before, heap_min ~31 KB):
//   up:   {"type":"webhook/handle"} -> the bridge automation's webhook -> local MQTT (state every 2 s, discovery,
//         photos as base64). Each send is acknowledged by HA (result message).
//   down: subscribe_entities on the command-bus sensor and the "latest firmware" sensor.
//   OTA:  on "Install" the session is closed, the release is downloaded over HTTPS from HA /local/, checked
//         (size + SHA-256) and flashed to the other app slot; the new image must reach HA within 10 min or it rolls back.
#include "app.h"
#include <esp_heap_caps.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include <Update.h>
#include <esp_random.h>
#include <esp_ota_ops.h>
#include <mbedtls/sha256.h>
#include <mbedtls/base64.h>
#include "ca_isrg.h"
#include <algorithm>

static WiFiClientSecure cli;
static uint32_t msgId = 1;
static String gHook;
AiUsage gAi;

// Scan first and try only the stored networks that are in range, strongest first (office and home both work
// without waiting for the absent one to time out).
static bool wifiConnect() {
  int n = cfgWifiCount(); if (!n) return false;
  int found = WiFi.scanNetworks();
  struct Cand { String ssid, pass; int rssi; }; Cand c[4]; int nc = 0;
  for (int i = 0; i < n && nc < 4; i++) {
    String ssid, pass; if (!cfgWifi(i, ssid, pass)) continue;
    int best = -999; for (int k = 0; k < found; k++) if (WiFi.SSID(k) == ssid) best = max(best, (int)WiFi.RSSI(k));
    if (best > -999) c[nc++] = {ssid, pass, best};
  }
  WiFi.scanDelete();
  std::sort(c, c + nc, [](const Cand& a, const Cand& b) { return a.rssi > b.rssi; });
  for (int i = 0; i < nc; i++) {
    WiFi.begin(c[i].ssid.c_str(), c[i].pass.c_str()); uint32_t t = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t < 15000) vTaskDelay(pdMS_TO_TICKS(100));
    if (WiFi.status() == WL_CONNECTED) {
      LOGI("NET", "Wi-Fi '%s' in %lu ms, RSSI %d dBm", c[i].ssid.c_str(), millis() - t, WiFi.RSSI());
      storageEvent("wifi", "\"ssid\":\"" + c[i].ssid + "\",\"rssi\":" + String(WiFi.RSSI()));
      Lock l(gStateLock); gNet.wifi = true; gNet.ssid = c[i].ssid; gNet.rssi = WiFi.RSSI(); return true;
    }
    WiFi.disconnect(); vTaskDelay(pdMS_TO_TICKS(200));
  }
  if (!nc) LOGI("NET", "none of the %d stored Wi-Fi networks is in range (%d networks seen)", n, found);
  return false;
}

// ---- minimal RFC 6455 client (text frames, client->server frames masked, streamed from parts) ----
struct Part { const uint8_t* p; size_t n; };
static Part part(const String& s) { return {(const uint8_t*)s.c_str(), s.length()}; }
static uint8_t txb[4096];
static bool wsSendParts(const Part* ps, int np, uint8_t op = 0x1) {
  uint64_t n = 0; for (int i = 0; i < np; i++) n += ps[i].n;
  uint8_t hdr[14]; size_t h = 0;
  hdr[h++] = 0x80 | op;
  if (n < 126) hdr[h++] = 0x80 | n;
  else if (n < 65536) { hdr[h++] = 0x80 | 126; hdr[h++] = n >> 8; hdr[h++] = n & 0xFF; }
  else { hdr[h++] = 0x80 | 127; for (int i = 7; i >= 0; i--) hdr[h++] = (n >> (8 * i)) & 0xFF; }
  uint32_t m = esp_random(); uint8_t mk[4] = {(uint8_t)m, (uint8_t)(m >> 8), (uint8_t)(m >> 16), (uint8_t)(m >> 24)};
  memcpy(hdr + h, mk, 4); h += 4;
  if (cli.write(hdr, h) != h) return false;
  size_t k = 0;
  for (int i = 0; i < np; i++)
    for (size_t off = 0; off < ps[i].n;) {
      size_t c = std::min(sizeof txb, ps[i].n - off);
      for (size_t j = 0; j < c; j++) txb[j] = ps[i].p[off + j] ^ mk[(k + j) & 3];
      if (cli.write(txb, c) != c) return false;
      off += c; k += c;
    }
  return true;
}
static bool wsSend(const String& s, uint8_t op = 0x1) { Part p = part(s); return wsSendParts(&p, 1, op); }
static bool readN(uint8_t* b, size_t n, uint32_t to) {
  uint32_t t = millis(); size_t got = 0;
  while (got < n && millis() - t < to) { int a = cli.available(); if (a > 0) got += cli.read(b + got, std::min((size_t)a, n - got)); else vTaskDelay(1);
    if (!cli.connected() && !cli.available()) return false; }
  return got == n;
}
// Returns 1 = text frame in out, 0 = nothing yet, -1 = connection error/close.
static int wsPoll(String& out, uint32_t waitMs) {
  uint32_t t = millis();
  while (cli.available() < 2) { if (!cli.connected()) return -1; if (millis() - t >= waitMs) return 0; vTaskDelay(pdMS_TO_TICKS(5)); }
  uint8_t h[2]; if (!readN(h, 2, 2000)) return -1;
  uint8_t op = h[0] & 0x0F; uint64_t len = h[1] & 0x7F;
  if (len == 126) { uint8_t e[2]; if (!readN(e, 2, 2000)) return -1; len = (e[0] << 8) | e[1]; }
  else if (len == 127) { uint8_t e[8]; if (!readN(e, 8, 2000)) return -1; len = 0; for (int i = 0; i < 8; i++) len = (len << 8) | e[i]; }
  if (len > 65536) return -1;                                   // nothing that large is expected from HA
  String p; p.reserve(len); uint8_t buf[256];
  while (p.length() < len) { size_t k = std::min((uint64_t)sizeof buf, len - p.length()); if (!readN(buf, k, 5000)) return -1; p.concat((const char*)buf, k); }
  if (op == 0x8) return -1;
  if (op == 0x9) { wsSend(p, 0xA); return 0; }                    // ping -> pong
  if (op == 0x1) { out = p; return 1; }
  return 0;
}

static bool readLine(WiFiClientSecure& c, String& out, uint32_t to) {   // explicit deadline (Stream::setTimeout units differ)
  out = ""; uint32_t t = millis();
  while (millis() - t < to) {
    while (c.available()) { char ch = c.read(); if (ch == '\n') return true; if (ch != '\r') out += ch; }
    if (!c.connected()) return false;
    vTaskDelay(pdMS_TO_TICKS(5));
  }
  return false;
}

// ---- upstream: webhook over the WebSocket ----
static String jesc(const String& s) {                           // JSON-string escaping of our own (control-char-free) JSON
  String o; o.reserve(s.length() + s.length() / 6 + 8);
  for (size_t i = 0; i < s.length(); i++) { char c = s[i]; if (c == '"' || c == '\\') o += '\\'; o += c; }
  return o;
}
struct Ack { uint32_t id = 0, t = 0; int8_t res = 0; };         // res: 0 waiting, 1 ok, -1 failed
static Ack aState, aDisc, aPhoto, aOta, aLog;
// inner parts must already be JSON-string-escaped; returns false if the socket write failed
static bool hookSend(Ack& a, const Part* inner, int n) {
  a.id = msgId++; a.t = millis(); a.res = 0;
  String pre = "{\"id\":" + String(a.id) + ",\"type\":\"webhook/handle\",\"webhook_id\":\"" + gHook +
               "\",\"method\":\"POST\",\"headers\":{\"Content-Type\":\"application/json\"},\"body\":\"";
  static const String suf = "\"}";
  Part ps[6]; int np = 0; ps[np++] = part(pre); for (int i = 0; i < n && np < 5; i++) ps[np++] = inner[i]; ps[np++] = part(suf);
  return wsSendParts(ps, np);
}
static bool hookMsgs(Ack& a, const std::vector<String>& msgs) {
  String body = "{\"m\":["; for (size_t i = 0; i < msgs.size(); i++) { if (i) body += ","; body += msgs[i]; } body += "]}";
  String e = jesc(body); Part p = part(e); return hookSend(a, &p, 1);
}
// photo: {"m":[{"t":topic,"p":"<base64>","r":retain}(,{"t":"oam/office/photo_meta","p":meta,"r":true})]}
static bool hookJpeg(Ack& a, const char* topic, bool retain, const uint8_t* jpg, size_t len, const String& meta) {
  size_t cap = 4 * ((len + 2) / 3) + 1, olen = 0;
  uint8_t* b64 = (uint8_t*)ps_malloc(cap); if (!b64) return false;
  bool ok = mbedtls_base64_encode(b64, cap, &olen, jpg, len) == 0;
  if (ok) {
    String pre = jesc(String("{\"m\":[{\"t\":\"") + topic + "\",\"p\":\"");
    String suf = jesc(String("\",\"r\":") + (retain ? "true}" : "false}") +
                      (meta.length() ? String(",{\"t\":\"oam/office/photo_meta\",\"p\":") + meta + ",\"r\":true}" : String("")) + "]}");
    Part ps[3] = {part(pre), {b64, olen}, part(suf)};
    ok = hookSend(a, ps, 3);
  }
  free(b64);
  return ok;
}

// "2026-10-23T03:00:00+00:00" (or with a -hh:mm / Z offset) -> UTC seconds; 0 if it does not parse
static uint32_t isoUtc(const char* s) {
  int Y, M, D, h, m, sec = 0; char tz[8] = "";
  if (sscanf(s, "%d-%d-%dT%d:%d:%d%7s", &Y, &M, &D, &h, &m, &sec, tz) < 5 || Y < 2024) return 0;
  // days from civil (H. Hinnant)
  int y = Y - (M <= 2); int era = y / 400; unsigned yoe = y - era * 400; unsigned doy = (153 * (M + (M > 2 ? -3 : 9)) + 2) / 5 + D - 1;
  unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy; long days = era * 146097L + (long)doe - 719468;
  long t = days * 86400L + h * 3600L + m * 60L + sec;
  const char* z = strpbrk(tz, "+-");
  if (z) { int oh = 0, om = 0; sscanf(z + 1, "%d:%d", &oh, &om); long off = oh * 3600L + om * 60L; t += (*z == '+') ? -off : off; }
  return t > 0 ? (uint32_t)t : 0;
}

// ---- OTA ----
static volatile bool otaReq = false;
static String otaVer, otaUrl, otaSha; static uint32_t otaSize = 0;
volatile bool gOtaPendingVerify = false;
void netRequestOta() { otaReq = true; }
void netOtaInfo(const char* v, const char* url, const char* sha, uint32_t size) {
  Lock l(gStateLock);
  if (*v) otaVer = v; if (*url) otaUrl = url; if (*sha) otaSha = sha; if (size) otaSize = size;
  LOGI("OTA", "latest release: %s (%lu B)%s", otaVer.c_str(), (unsigned long)otaSize, otaVer == OAM_FW_VERSION ? " = running" : "");
}
void otaMarkValid() {
  if (!gOtaPendingVerify) return;
  gOtaPendingVerify = false;
  esp_ota_mark_app_valid_cancel_rollback();
  LOGI("OTA", "new firmware %s confirmed (HA link works) - rollback cancelled", OAM_FW_VERSION);
  storageEvent("ota_valid", "\"fw\":\"" OAM_FW_VERSION "\"");
}
static bool otaRun(const String& host) {
  String url, sha, ver; uint32_t size;
  { Lock l(gStateLock); url = otaUrl; sha = otaSha; ver = otaVer; size = otaSize; }
  sha.toLowerCase();
  if (!url.startsWith("/") || sha.length() != 64) { LOGI("OTA", "no valid release published (url/sha missing)"); return false; }
  if (ver == OAM_FW_VERSION) { LOGI("OTA", "%s is already running", ver.c_str()); return false; }
  if (gPwr.onBattery) { LOGI("OTA", "refused: on battery"); return false; }
  LOGI("OTA", "updating %s -> %s from %s", OAM_FW_VERSION, ver.c_str(), url.c_str());
  storageEvent("ota_start", "\"to\":\"" + ver + "\"");
  displayToast("Updating to " + ver, C_CYAN);
  WiFiClientSecure c; c.setCACert(CA_ISRG_ROOTS); c.setTimeout(15);
  uint32_t t0 = millis();
  bool conn = false;
  for (int i = 0; i < 4 && !conn; i++) {                         // the first try right after closing the WebSocket can fail
    vTaskDelay(pdMS_TO_TICKS(i ? 2000 : 500));
    conn = c.connect(host.c_str(), 443);
    if (!conn) { char e[80] = ""; c.lastError(e, sizeof e); LOGI("OTA", "TLS connect try %d failed: %s (largest free block %u)", i + 1, e, heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)); }
  }
  if (!conn) return false;
  c.printf("GET %s HTTP/1.1\r\nHost: %s\r\nConnection: close\r\n\r\n", url.c_str(), host.c_str());
  String line; int len = -1;
  if (!readLine(c, line, 10000) || line.substring(9, 12).toInt() != 200) { LOGI("OTA", "download refused: '%s'", line.c_str()); return false; }
  while (readLine(c, line, 5000) && line.length()) { String l = line; l.toLowerCase(); if (l.startsWith("content-length:")) len = l.substring(15).toInt(); }
  if (len <= 0 || (size && (uint32_t)len != size)) { LOGI("OTA", "bad length %d (expected %lu)", len, (unsigned long)size); return false; }
  if (!Update.begin(len)) { LOGI("OTA", "Update.begin failed: %s", Update.errorString()); return false; }
  mbedtls_sha256_context h; mbedtls_sha256_init(&h); mbedtls_sha256_starts(&h, 0);
  uint8_t* buf = (uint8_t*)malloc(4096); size_t got = 0; uint32_t last = millis(); int shown = 0;
  while (buf && got < (size_t)len) {
    int a = c.available();
    if (a > 0) {
      int k = c.read(buf, std::min((size_t)4096, (size_t)len - got));
      if (k > 0) {
        mbedtls_sha256_update(&h, buf, k);
        if (Update.write(buf, k) != (size_t)k) break;
        got += k; last = millis();
        int pct = got * 100 / len; if (pct >= shown + 20) { shown = pct - pct % 20; LOGI("OTA", "%d %%", pct); displayToast("Firmware " + String(pct) + " %", C_CYAN); }
      }
    } else { if (!c.connected() || millis() - last > 20000) break; vTaskDelay(1); }
  }
  free(buf); c.stop();
  uint8_t dg[32]; mbedtls_sha256_finish(&h, dg); mbedtls_sha256_free(&h);
  char hex[65]; for (int i = 0; i < 32; i++) sprintf(hex + 2 * i, "%02x", dg[i]);
  if (got != (size_t)len || sha != hex) {
    LOGI("OTA", "FAILED: got %u/%d B, sha %s (expected %s) - nothing changed", (unsigned)got, len, hex, sha.c_str());
    Update.abort(); storageEvent("ota_fail", "\"got\":" + String(got)); displayToast("Update failed", C_RED); return false;
  }
  if (!Update.end()) { LOGI("OTA", "Update.end failed: %s", Update.errorString()); displayToast("Update failed", C_RED); return false; }
  LOGI("OTA", "%u B written and verified in %lu ms - rebooting into %s (trial boot)", (unsigned)got, millis() - t0, ver.c_str());
  storageEvent("ota_flashed", "\"to\":\"" + ver + "\",\"ms\":" + String(millis() - t0));
  displayToast("Rebooting...", C_GREEN);
  storageFlushNow(); vTaskDelay(pdMS_TO_TICKS(2500));
  ESP.restart();
  return true;
}

// Wi-Fi modem sleep delays every TCP ACK to the next beacon (~100-300 ms): uploads ran at ~16 KB/s and photos took
// 0.3-10 s. Off on USB (v0.4.3); back on when on battery to save power.
static void wifiPowerSave() {
  static int8_t ps = -1; bool want = gPwr.onBattery;
  if (ps != (int8_t)want) { WiFi.setSleep(want); ps = want; LOGI("NET", "Wi-Fi power save %s", want ? "on (battery)" : "off (USB)"); }
}

static void setHa(uint8_t st) { Lock l(gStateLock); gNet.ha = st; }

// One session: connect, authenticate, then keep alive until something fails. Returns seconds to wait before retrying.
static uint32_t haSession(const String& host, const String& token) {
  setHa(1);
  cli.setCACert(CA_ISRG_ROOTS); cli.setTimeout(10);
  uint32_t t0 = millis();
  if (!cli.connect(host.c_str(), 443)) { char e[80] = ""; cli.lastError(e, sizeof e); LOGI("HA", "TLS connect failed: %s", e); setHa(4); return 0; }
  cli.setNoDelay(true);       // no Nagle: with delayed ACKs it limited photo uploads to ~8 KB/s (v0.4.0 bench)
  cli.printf("GET /api/websocket HTTP/1.1\r\nHost: %s\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
             "Sec-WebSocket-Key: b2FtLWRldmljZS1rZXk9PQ==\r\nSec-WebSocket-Version: 13\r\n\r\n", host.c_str());
  String line;
  if (!readLine(cli, line, 8000) || !line.startsWith("HTTP/1.1 101")) { LOGI("HA", "upgrade refused: '%s'", line.c_str()); cli.stop(); setHa(4); return 0; }
  while (readLine(cli, line, 4000) && line.length()) {}
  String msg; JsonDocument d;
  if (wsPoll(msg, 8000) != 1 || deserializeJson(d, msg) || d["type"] != "auth_required") { cli.stop(); setHa(4); return 0; }
  wsSend("{\"type\":\"auth\",\"access_token\":\"" + token + "\"}");
  if (wsPoll(msg, 8000) != 1 || deserializeJson(d, msg)) { cli.stop(); setHa(4); return 0; }
  if (d["type"] == "auth_invalid") {
    LOGI("HA", "token REJECTED by HA - not retrying for 30 min (avoids HA's login-attempt ban)");
    storageEvent("ha_auth_invalid", ""); cli.stop(); setHa(3); return 1800;
  }
  if (d["type"] != "auth_ok") { cli.stop(); setHa(4); return 0; }
  { Lock l(gStateLock); gNet.ha = 2; gNet.haVersion = d["ha_version"] | "?"; gNet.haConnects++; }
  LOGI("HA", "authenticated (HA %s) in %lu ms; free heap %u", gNet.haVersion.c_str(), millis() - t0, ESP.getFreeHeap());
  storageEvent("ha_connected", "\"ms\":" + String(millis() - t0));
  // downstream: command bus + latest-firmware sensor (non-admin users may subscribe_entities)
  uint32_t subId = msgId++;
  wsSend("{\"id\":" + String(subId) + ",\"type\":\"subscribe_entities\",\"entity_ids\":[\"sensor.oam_office_cmdbus\","
         "\"sensor.office_air_monitor_command_bus\",\"sensor.oam_office_ota_latest\",\"sensor.ai_claude_5h\",\"sensor.ai_claude_week\","
         "\"sensor.ai_codex_5h\",\"sensor.ai_codex_week\",\"sensor.ai_claude_5h_reset\",\"sensor.ai_claude_week_reset\","
         "\"sensor.ai_codex_5h_reset\",\"sensor.ai_codex_week_reset\"]}");
  gHook = cfgHaWebhook();
  static bool discovered = false;                       // retained discovery: once per boot is enough
  bool otaStateSent = false;
  aState = aDisc = aPhoto = aOta = aLog = Ack();
  uint32_t lastState = 0, lastDiscTry = 0;
  uint32_t lastPing = millis(), pingSent = 0, pingId = 0;
  auto entity = [&](const char* eid, JsonObject o) {           // o = {"s":state,"a":{attributes}}
    String id(eid);
    if (id.endsWith("cmdbus") || id.endsWith("command_bus")) { if (o["s"].is<const char*>()) haApplyCommand(o["s"].as<const char*>()); }
    else if (id.endsWith("ota_latest")) { JsonObject at = o["a"]; if (!at.isNull()) netOtaInfo(at["v"] | "", at["url"] | "", at["sha"] | "", at["size"] | 0); }
    else if (id.startsWith("sensor.ai_") && id.endsWith("_reset") && o["s"].is<const char*>()) {
      uint32_t t = isoUtc(o["s"].as<const char*>());
      Lock l(gStateLock);
      if (id == "sensor.ai_claude_5h_reset") gAi.claude5hReset = t; else if (id == "sensor.ai_claude_week_reset") gAi.claudeWkReset = t;
      else if (id == "sensor.ai_codex_5h_reset") gAi.codex5hReset = t; else if (id == "sensor.ai_codex_week_reset") gAi.codexWkReset = t;
    }
    else if (id.startsWith("sensor.ai_") && o["s"].is<const char*>()) {
      const char* st = o["s"]; float v = (isdigit((unsigned char)st[0]) ? atof(st) : NAN);
      Lock l(gStateLock); gAi.ms = millis();
      if (id == "sensor.ai_claude_5h") gAi.claude5h = v; else if (id == "sensor.ai_claude_week") gAi.claudeWk = v;
      else if (id == "sensor.ai_codex_5h") gAi.codex5h = v; else if (id == "sensor.ai_codex_week") gAi.codexWk = v;
    }
  };
  auto ack = [&](uint32_t id, bool ok) {
    for (Ack* a : {&aState, &aDisc, &aPhoto, &aOta, &aLog}) if (a->id == id && !a->res) {
      a->res = ok ? 1 : -1;
    }
  };
  for (;;) {
    int r = wsPoll(msg, 50);
    if (r < 0) break;
    if (r == 1 && !deserializeJson(d, msg)) {
      const char* ty = d["type"] | "";
      uint32_t id = d["id"] | 0;
      if (!strcmp(ty, "event") && id == subId) {
        JsonObject ev = d["event"];
        for (JsonPair kv : ev["a"].as<JsonObject>()) entity(kv.key().c_str(), kv.value());
        for (JsonPair kv : ev["c"].as<JsonObject>()) entity(kv.key().c_str(), kv.value()["+"]);
      } else if (!strcmp(ty, "result")) {
        bool ok = d["success"] | false; int st = d["result"]["status"] | 200;
        if (!ok || st != 200) LOGI("HA", "request %lu failed (success %d, HTTP %d)", (unsigned long)id, ok, st);
        ack(id, ok && st == 200);
      } else if (!strcmp(ty, "pong") && pingId && id == pingId) { Lock l(gStateLock); gNet.haRttMs = millis() - pingSent; pingId = 0; }
    }
    uint32_t now = millis();
    if (gHook.length()) {
      if (!discovered) {
        if (aDisc.res == 1) { discovered = true; LOGI("HA", "discovery sent via webhook (acknowledged)"); lastState = 0; }
        else if (!aDisc.id || aDisc.res < 0 || now - aDisc.t > 20000) {
          if (now - lastDiscTry > 10000 || !lastDiscTry) { lastDiscTry = now; if (!hookMsgs(aDisc, haDiscoveryMsgs())) break; }
        }
      }
      if (discovered) {
        if (!otaStateSent) { otaStateSent = true; if (!hookMsgs(aOta, {haOtaStateMsg(false, -1)})) break; }
        // state every 2 s; never more than one unacknowledged
        bool free_ = !aState.id || aState.res != 0 || now - aState.t > 10000;
        if (free_ && now - lastState >= 2000) { lastState = now; if (!hookMsgs(aState, {haStateMsg()})) break; }
        if (aState.res == 1 && gOtaPendingVerify) otaMarkValid();
        // photo: send, keep the copy until HA acknowledged it (one retry on failure)
        static uint8_t photoTries = 0;
        if (gPhotoSlot.ready) {
          if (aPhoto.id && aPhoto.res == 1) { gHealth.photoUp++; jpegSlotRelease(gPhotoSlot); aPhoto = Ack(); photoTries = 0; }
          else if (!aPhoto.id || aPhoto.res < 0 || now - aPhoto.t > 30000) {
            if (aPhoto.id && photoTries >= 2) { LOGI("HA", "photo upload failed twice - kept on SD only"); gHealth.photoUpFail++; jpegSlotRelease(gPhotoSlot); aPhoto = Ack(); photoTries = 0; }
            else { photoTries++; uint32_t t = millis();
              if (!hookJpeg(aPhoto, "oam/office/photo", true, gPhotoSlot.buf, gPhotoSlot.len, gPhotoSlot.meta)) break;
              LOGI("HA", "photo %u B sent in %lu ms", (unsigned)gPhotoSlot.len, millis() - t); }
          }
        }
        // device log lines -> sensor "Device log" (batch of up to 10, one batch in flight)
        if (!aLog.id || aLog.res != 0 || now - aLog.t > 10000) {
          std::vector<String> lm; String ln;
          while (lm.size() < 10 && logPop(ln)) { JsonDocument m; m["t"] = "oam/office/log"; m["p"]["l"] = ln; m["r"] = false; String x; serializeJson(m, x); lm.push_back(x); }
          if (lm.size() && !hookMsgs(aLog, lm)) break;
        }
      }
    }
    if (otaReq) {
      otaReq = false;
      hookMsgs(aOta, {haOtaStateMsg(true, 0)});
      uint32_t t = millis(); while (millis() - t < 1500) { if (wsPoll(msg, 100) < 0) break; }
      cli.stop(); setHa(1);
      otaRun(host);                                     // reboots on success
      break;                                            // failed: reconnect (publishes the OTA state again)
    }
    if (pingId && millis() - pingSent > 10000) { LOGI("HA", "no pong in 10 s"); break; }
    if (!pingId && millis() - lastPing > 30000) {
      lastPing = pingSent = millis(); pingId = msgId++;
      if (!wsSend("{\"id\":" + String(pingId) + ",\"type\":\"ping\"}")) break;
    }
    if (WiFi.status() != WL_CONNECTED) break;
    wifiPowerSave();
  }
  cli.stop();
  { Lock l(gStateLock); gNet.ha = 4; gNet.haDrops++; }
  LOGI("HA", "connection dropped; reconnecting");
  storageEvent("ha_dropped", "");
  return 0;
}

void netTask(void*) {
  WiFi.mode(WIFI_STA); WiFi.setAutoReconnect(true);
  bool ntpStarted = false; uint32_t backoff = 5, nextHa = 0;
  for (;;) {
    if (WiFi.status() != WL_CONNECTED) {
      { Lock l(gStateLock); gNet.wifi = false; }
      if (!wifiConnect()) { vTaskDelay(pdMS_TO_TICKS(10000)); continue; }
    }
    { Lock l(gStateLock); gNet.rssi = WiFi.RSSI(); gNet.wifi = true; }
    wifiPowerSave();
    if (!ntpStarted) { configTzTime("EST5EDT,M3.2.0,M11.1.0", "pool.ntp.org", "time.nist.gov"); ntpStarted = true; }
    bool cv = clockValid();
    if (cv && !gNet.clockValid) { LOGI("NET", "clock set: %s", fmtLocal(nowUtc(), "%Y-%m-%d %H:%M:%S %Z").c_str()); storageEvent("clock_set", ""); }
    { Lock l(gStateLock); gNet.clockValid = cv; }
    String host = cfgHaHost(), token = cfgHaToken();
    if (!cv || !host.length() || !token.length()) { if (cv && !token.length()) setHa(0); vTaskDelay(pdMS_TO_TICKS(1000)); continue; }
    if (millis() < nextHa) { vTaskDelay(pdMS_TO_TICKS(1000)); continue; }
    uint32_t tStart = millis();
    uint32_t wait = haSession(host, token);
    if (millis() - tStart > 120000) backoff = 5;                 // the session was healthy for a while
    if (!wait) { wait = backoff; backoff = std::min(backoff * 2, (uint32_t)300); }
    nextHa = millis() + wait * 1000;
  }
}
