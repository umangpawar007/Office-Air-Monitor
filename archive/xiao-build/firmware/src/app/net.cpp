// Wi-Fi (networks from NVS, tried in order), NTP, and one persistent TLS WebSocket to the HA WebSocket API via
// Nabu Casa as the non-admin user "IoT Devices" (token from NVS). Phase 2: log in, stay connected, ping every 30 s,
// reconnect with back-off. Data/commands over this link are Phase 3.
#include "app.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include <esp_random.h>
#include "ca_isrg.h"
#include <algorithm>

static WiFiClientSecure cli;
static uint32_t msgId = 1;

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

// ---- minimal RFC 6455 client (text frames, client->server frames masked) ----
static bool wsSend(const String& s, uint8_t op = 0x1) {
  uint8_t hdr[8]; size_t h = 0, n = s.length();
  hdr[h++] = 0x80 | op;
  if (n < 126) hdr[h++] = 0x80 | n; else { hdr[h++] = 0x80 | 126; hdr[h++] = n >> 8; hdr[h++] = n & 0xFF; }
  uint32_t m = esp_random(); uint8_t mk[4] = {(uint8_t)m, (uint8_t)(m >> 8), (uint8_t)(m >> 16), (uint8_t)(m >> 24)};
  String body = s; for (size_t i = 0; i < n; i++) body.setCharAt(i, body[i] ^ mk[i & 3]);
  return cli.write(hdr, h) == h && cli.write(mk, 4) == 4 && cli.write((const uint8_t*)body.c_str(), n) == n;
}
static bool readN(uint8_t* b, size_t n, uint32_t to) {
  uint32_t t = millis(); size_t got = 0;
  while (got < n && millis() - t < to) { int a = cli.available(); if (a > 0) got += cli.read(b + got, min((size_t)a, n - got)); else vTaskDelay(1);
    if (!cli.connected() && !cli.available()) return false; }
  return got == n;
}
// Returns 1 = text frame in out, 0 = nothing yet, -1 = connection error/close.
static int wsPoll(String& out, uint32_t waitMs) {
  uint32_t t = millis();
  while (cli.available() < 2) { if (!cli.connected()) return -1; if (millis() - t >= waitMs) return 0; vTaskDelay(pdMS_TO_TICKS(10)); }
  uint8_t h[2]; if (!readN(h, 2, 2000)) return -1;
  uint8_t op = h[0] & 0x0F; uint64_t len = h[1] & 0x7F;
  if (len == 126) { uint8_t e[2]; if (!readN(e, 2, 2000)) return -1; len = (e[0] << 8) | e[1]; }
  else if (len == 127) { uint8_t e[8]; if (!readN(e, 8, 2000)) return -1; len = 0; for (int i = 0; i < 8; i++) len = (len << 8) | e[i]; }
  if (len > 65536) return -1;                                   // nothing that large is expected in Phase 2
  String p; p.reserve(len); uint8_t buf[256];
  while (p.length() < len) { size_t k = min((uint64_t)sizeof buf, len - p.length()); if (!readN(buf, k, 5000)) return -1; p.concat((const char*)buf, k); }
  if (op == 0x8) return -1;
  if (op == 0x9) { wsSend(p, 0xA); return 0; }                    // ping -> pong
  if (op == 0x1) { out = p; return 1; }
  return 0;
}

static bool readLine(String& out, uint32_t to) {   // explicit deadline (Stream::setTimeout units differ between cores)
  out = ""; uint32_t t = millis();
  while (millis() - t < to) {
    while (cli.available()) { char ch = cli.read(); if (ch == '\n') return true; if (ch != '\r') out += ch; }
    if (!cli.connected()) return false;
    vTaskDelay(pdMS_TO_TICKS(5));
  }
  return false;
}

static void setHa(uint8_t st) { Lock l(gStateLock); gNet.ha = st; }

// One session: connect, authenticate, then keep alive until something fails. Returns seconds to wait before retrying.
static uint32_t haSession(const String& host, const String& token) {
  setHa(1);
  cli.setCACert(CA_ISRG_ROOTS); cli.setTimeout(10);
  uint32_t t0 = millis();
  if (!cli.connect(host.c_str(), 443)) { char e[80] = ""; cli.lastError(e, sizeof e); LOGI("HA", "TLS connect failed: %s", e); setHa(4); return 0; }
  cli.printf("GET /api/websocket HTTP/1.1\r\nHost: %s\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
             "Sec-WebSocket-Key: b2FtLWRldmljZS1rZXk9PQ==\r\nSec-WebSocket-Version: 13\r\n\r\n", host.c_str());
  String line;
  if (!readLine(line, 8000) || !line.startsWith("HTTP/1.1 101")) { LOGI("HA", "upgrade refused: '%s'", line.c_str()); cli.stop(); setHa(4); return 0; }
  while (readLine(line, 4000) && line.length()) {}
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
  uint32_t lastPing = millis(), pingSent = 0, pingId = 0;
  for (;;) {
    int r = wsPoll(msg, 500);
    if (r < 0) break;
    if (r == 1 && pingId && msg.indexOf("\"pong\"") > 0 && !deserializeJson(d, msg) && d["id"] == pingId) {
      Lock l(gStateLock); gNet.haRttMs = millis() - pingSent; pingId = 0;
    }
    if (pingId && millis() - pingSent > 10000) { LOGI("HA", "no pong in 10 s"); break; }
    if (!pingId && millis() - lastPing > 30000) {
      lastPing = pingSent = millis(); pingId = msgId++;
      if (!wsSend("{\"id\":" + String(pingId) + ",\"type\":\"ping\"}")) break;
    }
    if (WiFi.status() != WL_CONNECTED) break;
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
    if (!wait) { wait = backoff; backoff = min(backoff * 2, (uint32_t)300); }
    nextHa = millis() + wait * 1000;
  }
}
