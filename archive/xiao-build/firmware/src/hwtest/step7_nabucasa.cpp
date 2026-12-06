// Phase 1 hardware test - step 7: secrets provisioning + Wi-Fi + TLS WebSocket to Home Assistant via Nabu Casa.
// Secrets path (same idea as the final device, which reads oam_config.json from SD):
//   firmware/data/oam_config.json (Git-ignored) -> LittleFS image -> copied to NVS on first boot -> file deleted.
// No secret is compiled into the firmware image and none is printed. The test only reads HA's "auth_required"
// greeting (proves Wi-Fi + DNS + TLS chain + WebSocket upgrade); it never sends credentials to HA.
// Load for the current measurement: Wi-Fi connected, SEN69C measuring, LCD backlight 160/255.
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <Wire.h>
#include <SensirionI2cSen69c.h>
#include <time.h>
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "pins.h"
#include "ca_isrg.h"

class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ST7789 panel; lgfx::Bus_SPI bus; lgfx::Light_PWM light;
public:
  LGFX() {
    { auto c = bus.config(); c.spi_host = SPI2_HOST; c.spi_mode = 0; c.freq_write = 40000000; c.freq_read = 16000000;
      c.spi_3wire = false; c.use_lock = true; c.dma_channel = SPI_DMA_CH_AUTO;
      c.pin_sclk = PIN_SPI_SCK; c.pin_mosi = PIN_SPI_MOSI; c.pin_miso = PIN_SPI_MISO; c.pin_dc = PIN_LCD_DC;
      bus.config(c); panel.setBus(&bus); }
    { auto c = panel.config(); c.pin_cs = PIN_LCD_CS; c.pin_rst = PIN_LCD_RST; c.pin_busy = -1;
      c.panel_width = 240; c.panel_height = 240; c.memory_width = 240; c.memory_height = 320;
      c.offset_x = 0; c.offset_y = 0; c.offset_rotation = 0; c.readable = false; c.invert = true;
      c.rgb_order = false; c.dlen_16bit = false; c.bus_shared = true; panel.config(c); }
    { auto c = light.config(); c.pin_bl = PIN_LCD_BL; c.invert = false; c.freq = 20000; c.pwm_channel = 7;
      light.config(c); panel.setLight(&light); }
    setPanel(&panel);
  }
};
static LGFX lcd;
static SensirionI2cSen69c sen;
static Preferences prefs;
static String haHost, haVersion = "?", lastErr = "-", bootLog;  // bootLog repeats in [STAT] (monitor attaches late)
static int nOk = 0, nFail = 0; static uint32_t tMin = 99999, tMax = 0, tSum = 0;

static void say(int y, uint16_t col, const char* fmt, ...) {
  char b[64]; va_list a; va_start(a, fmt); vsnprintf(b, sizeof b, fmt, a); va_end(a);
  lcd.fillRect(0, y, 240, 22, TFT_BLACK); lcd.setTextColor(col, TFT_BLACK); lcd.drawString(b, 6, y); }

// ---- provisioning: LittleFS /oam_config.json -> NVS, then delete the file ----
static void provision() {
  if (!LittleFS.begin(false, "/littlefs", 5, "littlefs")) { Serial.println("[CFG] LittleFS not mounted (no image uploaded) - using NVS"); bootLog += "cfg=NVS(no fs) "; return; }
  if (!LittleFS.exists("/oam_config.json")) { Serial.println("[CFG] no /oam_config.json in LittleFS - using NVS"); bootLog += "cfg=NVS "; LittleFS.end(); return; }
  File f = LittleFS.open("/oam_config.json"); JsonDocument d; DeserializationError e = deserializeJson(d, f); f.close();
  if (e) { Serial.printf("[CFG] JSON error: %s\n", e.c_str()); LittleFS.end(); return; }
  prefs.begin("oam", false); prefs.clear();
  int n = 0; for (JsonObject w : d["wifi"].as<JsonArray>()) { if (n >= 4) break;
    prefs.putString(("ssid" + String(n)).c_str(), w["ssid"].as<const char*>()); prefs.putString(("pass" + String(n)).c_str(), w["password"].as<const char*>()); n++; }
  prefs.putInt("nwifi", n); prefs.putString("ha_host", d["ha_host"].as<const char*>()); prefs.end();
  bool del = LittleFS.remove("/oam_config.json"); LittleFS.end();
  bootLog += "cfg=PROVISIONED(" + String(n) + " wifi, file deleted=" + String(del) + ") ";
  Serial.printf("[CFG] provisioned %d Wi-Fi networks + HA host into NVS; config file deleted from flash: %s\n", n, del ? "yes" : "NO");
}

static bool wifiUp() {
  if (WiFi.status() == WL_CONNECTED) return true;
  prefs.begin("oam", true); int n = prefs.getInt("nwifi", 0);
  for (int i = 0; i < n; i++) {
    String s = prefs.getString(("ssid" + String(i)).c_str()), p = prefs.getString(("pass" + String(i)).c_str());
    say(30, TFT_YELLOW, "WiFi: %s...", s.c_str()); Serial.printf("[WIFI] trying '%s'\n", s.c_str());
    WiFi.begin(s.c_str(), p.c_str()); uint32_t t = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t < 15000) delay(100);
    if (WiFi.status() == WL_CONNECTED) { Serial.printf("[WIFI] PASS '%s' in %lu ms, RSSI %d dBm, IP %s\n", s.c_str(), millis() - t, WiFi.RSSI(), WiFi.localIP().toString().c_str());
      if (bootLog.indexOf("wifi=") < 0) bootLog += "wifi=" + s + " " + String(millis() - t) + "ms ";
      prefs.end(); return true; }
    Serial.printf("[WIFI] '%s' failed (status %d)\n", s.c_str(), WiFi.status()); WiFi.disconnect(true); delay(200);
  }
  prefs.end(); return false;
}

static bool readLine(WiFiClientSecure& c, String& out, uint32_t to) {
  out = ""; uint32_t t = millis();
  while (millis() - t < to) { while (c.available()) { char ch = c.read(); if (ch == '\n') return true; if (ch != '\r') out += ch; } delay(2); }
  return false; }

// One WSS session: TLS connect, HTTP upgrade, read first frame, send close.
static bool wssOnce() {
  WiFiClientSecure c; c.setCACert(CA_ISRG_ROOTS); c.setTimeout(10);
  uint32_t t0 = millis();
  if (!c.connect(haHost.c_str(), 443)) { char eb[80] = ""; c.lastError(eb, sizeof eb); lastErr = String("TLS: ") + eb; return false; }
  uint32_t tTls = millis() - t0;
  c.printf("GET /api/websocket HTTP/1.1\r\nHost: %s\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
           "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nSec-WebSocket-Version: 13\r\n\r\n", haHost.c_str());
  String l; if (!readLine(c, l, 8000) || !l.startsWith("HTTP/1.1 101")) { lastErr = "upgrade: " + l.substring(0, 40); c.stop(); return false; }
  while (readLine(c, l, 4000) && l.length()) {}
  uint32_t t = millis(); while (c.available() < 2 && millis() - t < 8000) delay(2);
  if (c.available() < 2) { lastErr = "no frame"; c.stop(); return false; }
  uint8_t b0 = c.read(), b1 = c.read(); size_t len = b1 & 0x7F;
  if (len == 126) { while (c.available() < 2) delay(1); len = (c.read() << 8) | c.read(); }
  String p; t = millis(); while (p.length() < len && millis() - t < 4000) { if (c.available()) p += (char)c.read(); else delay(1); }
  uint32_t tAll = millis() - t0;
  const uint8_t closeFrame[] = {0x88, 0x80, 0x11, 0x22, 0x33, 0x44}; c.write(closeFrame, sizeof closeFrame); delay(50); c.stop();
  JsonDocument d; if (deserializeJson(d, p) || d["type"] != "auth_required") { lastErr = "frame: " + p.substring(0, 40); return false; }
  haVersion = d["ha_version"] | "?";
  tMin = min(tMin, tAll); tMax = max(tMax, tAll); tSum += tAll;
  Serial.printf("[WSS] PASS opcode 0x%02X '%s' ha_version=%s | TLS %lu ms, total %lu ms | heap %u, min heap %u\n",
                b0, d["type"].as<const char*>(), haVersion.c_str(), tTls, tAll, ESP.getFreeHeap(), ESP.getMinFreeHeap());
  return true; }

void setup() {
  Serial.begin(115200); Serial.setTxTimeoutMs(0); uint32_t t = millis(); while (!Serial && millis() - t < 4000) delay(10); delay(300);
  Serial.println("\n=== Office Air Monitor - hwtest step 7 (provisioning, Wi-Fi, Nabu Casa WSS) ===");
  pinMode(PIN_LCD_CS, OUTPUT); digitalWrite(PIN_LCD_CS, HIGH); pinMode(PIN_SD_CS, OUTPUT); digitalWrite(PIN_SD_CS, HIGH);
  lcd.init(); lcd.setBrightness(160); lcd.fillScreen(TFT_BLACK); lcd.setTextSize(2); say(4, TFT_WHITE, "hwtest 7: HA link");
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, I2C_FREQ_HZ); sen.begin(Wire, ADDR_SEN69C); sen.startContinuousMeasurement();
  provision();
  prefs.begin("oam", true); haHost = prefs.getString("ha_host", ""); int n = prefs.getInt("nwifi", 0); prefs.end();
  Serial.printf("[CFG] NVS: %d Wi-Fi networks, HA host %s (%u chars)\n", n, haHost.length() ? "set" : "MISSING", haHost.length());
  WiFi.mode(WIFI_STA);
  if (!wifiUp()) { say(30, TFT_RED, "WiFi FAIL"); return; }
  say(30, TFT_GREEN, "WiFi %s %ddBm", WiFi.SSID().c_str(), WiFi.RSSI());
  configTime(0, 0, "pool.ntp.org", "time.nist.gov"); t = millis();
  while (time(nullptr) < 1700000000 && millis() - t < 15000) delay(100);
  Serial.printf("[NTP] %s in %lu ms\n", time(nullptr) > 1700000000 ? "PASS" : "FAIL", millis() - t);
  bootLog += String("ntp=") + (time(nullptr) > 1700000000 ? "ok " : "FAIL ") + String(millis() - t) + "ms";
}

void loop() {
  static uint32_t tNext = 0, tStat = 0;
  if (millis() >= tNext && haHost.length()) {
    tNext = millis() + 60000;
    if (!wifiUp()) { nFail++; lastErr = "wifi"; }
    else if (time(nullptr) < 1700000000) { nFail++; lastErr = "no NTP time yet"; tNext = millis() + 10000; }
    else if (wssOnce()) nOk++; else { nFail++; Serial.printf("[WSS] FAIL %s\n", lastErr.c_str()); }
    say(60, nFail ? TFT_ORANGE : TFT_GREEN, "HA WSS ok %d fail %d", nOk, nFail);
    say(84, TFT_CYAN, "HA %s", haVersion.c_str());
    if (nOk) say(108, TFT_WHITE, "%lu/%lu/%lu ms", tMin, tSum / nOk, tMax);
    say(132, TFT_WHITE, "err %s", lastErr.c_str());
  }
  if (millis() - tStat > 10000) { tStat = millis();
    say(30, WiFi.status() == WL_CONNECTED ? TFT_GREEN : TFT_RED, "WiFi %s %ddBm", WiFi.SSID().c_str(), WiFi.RSSI());
    say(180, TFT_WHITE, "up %lus heap %uk", millis() / 1000, ESP.getFreeHeap() / 1024);
    Serial.printf("[STAT] up %lus | wifi %d rssi %d | WSS ok %d fail %d | ms min/avg/max %lu/%lu/%lu | heap %u min %u\n",
      millis() / 1000, WiFi.status() == WL_CONNECTED, WiFi.RSSI(), nOk, nFail, nOk ? tMin : 0, nOk ? tSum / nOk : 0, tMax, ESP.getFreeHeap(), ESP.getMinFreeHeap());
    Serial.printf("[BOOT] %s | last err: %s\n", bootLog.c_str(), lastErr.c_str()); }
  delay(20);
}
