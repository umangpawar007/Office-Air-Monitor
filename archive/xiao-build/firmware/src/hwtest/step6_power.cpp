// Phase 1 hardware test - step 6: battery ride-through + USB-loss detection with the MAX17048 gauge.
// Ground truth for "USB present" = USB host SOF frames (HWCDC::isPlugged) while the board is on the PC.
// Candidate detector for the real device (USB charger, no data) = MAX17048 voltage / charge-rate trend.
// Everything is logged once a second to SD /hwtest/power.csv and shown on the LCD, because serial
// disappears while USB is unplugged. Realistic load: SEN69C measuring, LCD backlight on, Wi-Fi scans.
#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <Wire.h>
#include <WiFi.h>
#include <esp_system.h>
#include <SensirionI2cSen69c.h>
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "pins.h"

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
static bool sdOk = false, gaugeOk = false, senOk = false;
static String bootInfo;  // repeated in every summary, because the monitor usually attaches after boot

// ---- MAX17048 register driver ----
static bool rd16(uint8_t reg, uint16_t& v) {
  Wire.beginTransmission(ADDR_MAX17048); Wire.write(reg); if (Wire.endTransmission(false)) return false;
  if (Wire.requestFrom((int)ADDR_MAX17048, 2) != 2) return false; v = (Wire.read() << 8) | Wire.read(); return true; }
static bool wr16(uint8_t reg, uint16_t v) {
  Wire.beginTransmission(ADDR_MAX17048); Wire.write(reg); Wire.write(v >> 8); Wire.write(v & 0xFF); return Wire.endTransmission() == 0; }
struct Gauge { float v = NAN, soc = NAN, crate = NAN; bool ok = false; };
static Gauge readGauge() {
  Gauge g; uint16_t a, b, c;
  if (gaugeOk && rd16(0x02, a) && rd16(0x04, b) && rd16(0x16, c)) {
    g.v = a * 78.125e-6f; g.soc = b / 256.0f; g.crate = (int16_t)c * 0.208f; g.ok = true; }
  return g; }

static bool usbHost() {
#if ARDUINO_USB_MODE
  return HWCDC::isPlugged();
#else
  return (bool)Serial;
#endif
}

// ---- candidate detector: voltage drop/rise vs. 30 s window + charge rate ----
static float win[30]; static int winN = 0, winI = 0;
static bool detOnBatt = false;
static const float DV = 0.040f;   // 40 mV step
static const float CR = 5.0f;     // %/h
static uint32_t detHold = 0;
static int detect(const Gauge& g) {  // returns +1 USB back, -1 USB lost, 0 no change
  if (!g.ok) return 0;
  float mx = -1, mn = 9; for (int i = 0; i < winN; i++) { mx = max(mx, win[i]); mn = min(mn, win[i]); }
  win[winI] = g.v; winI = (winI + 1) % 30; if (winN < 30) winN++;
  if (winN < 5 || millis() < detHold) return 0;
  int r = 0;
  // voltage step is the primary signal; the charge rate (slow, averaged) only confirms a smaller step
  if (!detOnBatt && (g.v < mx - DV || (g.crate < -CR && g.v < mx - 0.015f))) r = -1;
  if (detOnBatt && (g.v > mn + DV || (g.crate > CR && g.v > mn + 0.015f))) r = +1;
  if (r) { detOnBatt = (r < 0); winN = 0; winI = 0; detHold = millis() + 10000; }  // restart window, 10 s hold-off
  return r; }

// I2C scan. writeProbe=true: classic zero-length write probe. false: 1-byte read probe.
static String scanI2C(bool writeProbe = true) {
  String s; int n = 0;
  for (uint8_t a = 8; a < 120; a++) {
    bool ack;
    if (writeProbe) { Wire.beginTransmission(a); ack = !Wire.endTransmission(); }
    else ack = Wire.requestFrom((int)a, 1) == 1;
    if (ack) { n++; if (n <= 8) { char h[6]; snprintf(h, sizeof h, " 0x%02X", a); s += h; } } }
  if (n > 8) s += " ... (" + String(n) + " ACKs = bus stuck)";
  return s; }

// health of the other sensors while the gauge is powered (ID registers + one SEN69C read) and a phantom probe
static int rdReg(uint8_t addr, uint8_t reg, uint8_t n, uint8_t* out) {
  Wire.beginTransmission(addr); Wire.write(reg); if (Wire.endTransmission(false)) return -1;
  int got = Wire.requestFrom((int)addr, (int)n); for (int i = 0; i < got; i++) out[i] = Wire.read(); return got; }
static String health() {
  uint8_t b[2] = {0, 0}; String h; uint16_t gv;
  h += " gauge=" + String(rd16(0x02, gv) ? String(gv * 78.125e-6f, 3) + "V ok" : String("BAD"));
  int n = rdReg(ADDR_VEML7700, 0x07, 2, b); h += " VEML id=" + String(n == 2 ? (b[0] | (b[1] << 8)) : -1, HEX) + (n == 2 && b[0] == 0x81 ? " ok" : " BAD");
  n = rdReg(ADDR_VL53L0X, 0xC0, 1, b);     h += " | ToF id=" + String(n == 1 ? b[0] : -1, HEX) + (n == 1 && b[0] == 0xEE ? " ok" : " BAD");
  float pm1, pm25, pm4, pm10, rh, tc, voc, nox, hcho; int16_t co2 = -1;
  int16_t e = sen.readMeasuredValues(pm1, pm25, pm4, pm10, rh, tc, voc, nox, hcho, co2);
  h += " | SEN69C err=" + String(e) + " PM2.5=" + String(pm25, 1) + " CO2=" + String(co2) + (e == 0 ? " ok" : " BAD");
  b[0] = b[1] = 0; n = rdReg(0x50, 0x00, 2, b);  // nothing lives at 0x50
  h += " | phantom 0x50 rd=" + String(n) + " data=" + String(b[0], HEX) + "," + String(b[1], HEX);
  return h; }

// bus recovery: release the bus, clock SCL 9 times, send STOP, restart Wire
static void busRecover() {
  Wire.end(); pinMode(PIN_I2C_SDA, INPUT_PULLUP); pinMode(PIN_I2C_SCL, OUTPUT_OPEN_DRAIN);
  for (int i = 0; i < 9; i++) { digitalWrite(PIN_I2C_SCL, LOW); delayMicroseconds(10); digitalWrite(PIN_I2C_SCL, HIGH); delayMicroseconds(10); }
  pinMode(PIN_I2C_SDA, OUTPUT_OPEN_DRAIN); digitalWrite(PIN_I2C_SDA, LOW); delayMicroseconds(10); digitalWrite(PIN_I2C_SDA, HIGH); delayMicroseconds(10);
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, I2C_FREQ_HZ); }

struct Evt { uint32_t t; const char* what; };
static Evt evts[24]; static int nEvt = 0;
static void addEvt(const char* w) { if (nEvt < 24) evts[nEvt++] = {millis() / 1000, w}; Serial.printf("[EVT] t=%lus %s\n", millis() / 1000, w); }

static void sdAppend(const char* line) {
  if (!sdOk) return; File f = SD.open("/hwtest/power.csv", FILE_APPEND); if (f) { f.print(line); f.close(); } }

void setup() {
  Serial.begin(115200); Serial.setTxTimeoutMs(0);
  uint32_t t = millis(); while (!Serial && millis() - t < 4000) delay(10); delay(300);
  esp_reset_reason_t rr = esp_reset_reason();
  Serial.printf("\n=== Office Air Monitor - hwtest step 6 (battery ride-through, USB-loss detection) ===\n[BOOT] reset reason %d\n", (int)rr);
  pinMode(PIN_LCD_CS, OUTPUT); digitalWrite(PIN_LCD_CS, HIGH); pinMode(PIN_SD_CS, OUTPUT); digitalWrite(PIN_SD_CS, HIGH);
  lcd.init(); lcd.setBrightness(160); lcd.fillScreen(TFT_BLACK); lcd.setTextSize(2); lcd.setTextColor(TFT_WHITE, TFT_BLACK);
  lcd.drawString("hwtest 6: power", 6, 4);

  SPI.begin(PIN_SPI_SCK, PIN_SPI_MISO, PIN_SPI_MOSI, PIN_SD_CS);
  sdOk = SD.begin(PIN_SD_CS, SPI, 20000000);
  if (sdOk) {
    SD.mkdir("/hwtest");
    File f = SD.open("/hwtest/power.csv"); size_t lines = 0; String last[3];
    if (f) { while (f.available()) { String l = f.readStringUntil('\n'); last[lines % 3] = l; lines++; } f.close(); }
    Serial.printf("[SD] OK; previous power.csv has %u lines; last lines:\n", (unsigned)lines);
    for (size_t i = (lines > 3 ? lines - 3 : 0); i < lines; i++) Serial.printf("  %s\n", last[i % 3].c_str());
    char b[96]; snprintf(b, sizeof b, "# boot reset_reason=%d\n# t_s,usb_host,vcell_V,soc_pct,crate_pct_h,det_on_batt\n", (int)rr); sdAppend(b);
  } else Serial.println("[SD] FAIL");

  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, I2C_FREQ_HZ);
  bootInfo = "boot read-scan:" + scanI2C(false);
  bootInfo = "reset=" + String((int)rr) + " sd=" + String(sdOk) + " " + bootInfo;
  Serial.printf("[I2C] %s\n", bootInfo.c_str());
  uint16_t ver = 0;
  gaugeOk = rd16(0x08, ver);
  bootInfo += gaugeOk ? " | MAX17048 ver 0x" + String(ver, HEX) : String(" | MAX17048 NOT FOUND");
  if (gaugeOk) {
    wr16(0x0A, 0x0000);  // HIBRT = 0: never hibernate, so VCELL/CRATE update every 250 ms instead of every 45 s
    Gauge g = readGauge();
    Serial.printf("[MAX17048] PASS version 0x%04X  vcell %.3f V  soc %.1f %%  crate %.1f %%/h\n", ver, g.v, g.soc, g.crate);
  } else Serial.println("[MAX17048] NOT FOUND at 0x36 - check it is wired to D4/D5 and the battery is on its JST input");

  sen.begin(Wire, ADDR_SEN69C); senOk = sen.startContinuousMeasurement() == 0;  // realistic load (fan + heater)
  Serial.printf("[LOAD] SEN69C measuring=%d, backlight 160/255, Wi-Fi scan every 30 s\n", senOk);
  WiFi.mode(WIFI_STA);
  Serial.println("[TEST] baseline 2 min on USB -> unplug USB-C ~3 min (watch LCD) -> replug. Repeat once.");
  addEvt(usbHost() ? "boot, USB host present" : "boot, no USB host");
}

void loop() {
  static uint32_t tTick = 0, tScan = 0, tSum = 0; static bool lastHost = true; static bool first = true;
  uint32_t now = millis();
  if (now - tScan > 30000) { tScan = now; if (WiFi.scanComplete() != WIFI_SCAN_RUNNING) { WiFi.scanDelete(); WiFi.scanNetworks(true); } }
  if (now - tTick < 1000) { delay(5); return; }
  tTick = now;
  bool host = usbHost();
  if (first) { lastHost = host; first = false; }
  if (host != lastHost) { addEvt(host ? "TRUTH: USB host back" : "TRUTH: USB host lost"); lastHost = host; }
  if (!gaugeOk) { uint16_t v; if (rd16(0x08, v)) { gaugeOk = true; wr16(0x0A, 0x0000); addEvt("gauge appeared"); } }
  Gauge g = readGauge();
  int d = detect(g);
  if (d < 0) addEvt("GAUGE: on battery"); else if (d > 0) addEvt("GAUGE: USB power back");
  char line[96]; snprintf(line, sizeof line, "%lu,%d,%.4f,%.2f,%.1f,%d\n", now / 1000, host, g.v, g.soc, g.crate, detOnBatt); sdAppend(line);
  if (host) Serial.printf("[CSV] %s", line);

  lcd.setTextColor(TFT_CYAN, TFT_BLACK);
  lcd.setCursor(6, 34);  lcd.printf("up %lus      ", now / 1000);
  lcd.setCursor(6, 58);  lcd.printf("USB host %s  ", host ? "YES" : "NO ");
  lcd.setTextColor(detOnBatt ? TFT_ORANGE : TFT_GREEN, TFT_BLACK);
  lcd.setCursor(6, 82);  lcd.printf("gauge: %s", detOnBatt ? "BATTERY " : "USB PWR ");
  lcd.setTextColor(TFT_WHITE, TFT_BLACK);
  lcd.setCursor(6, 112); if (g.ok) lcd.printf("V %.3f  ", g.v); else lcd.print("gauge missing");
  lcd.setCursor(6, 136); if (g.ok) lcd.printf("SoC %.1f%%  ", g.soc);
  lcd.setCursor(6, 160); if (g.ok) lcd.printf("rate %+.1f%%/h  ", g.crate);
  lcd.setCursor(6, 190); lcd.printf("events %d SD %s", nEvt, sdOk ? "ok" : "--");

  if (host && now - tSum > 5000) {
    tSum = now;
    Serial.printf("[PWR] t=%lus host=%d V=%.4f SoC=%.2f%% rate=%+.1f%%/h gauge=%s\n", now / 1000, host, g.v, g.soc, g.crate, detOnBatt ? "BATTERY" : "USB");
    Serial.printf("[BOOT] %s | SEN69C load=%d\n", bootInfo.c_str(), senOk);
    // experiment cycle (150 s): A no scans | B after one read-probe scan | C after one write-probe scan | D after bus recovery
    static int lastPhase = -1; uint32_t c = (now / 1000) % 150; int ph = c < 60 ? 0 : c < 90 ? 1 : c < 120 ? 2 : 3;
    if (ph != lastPhase) { lastPhase = ph;
      if (ph == 1) Serial.printf("[SCAN-READ]%s\n", scanI2C(false).c_str());
      if (ph == 2) Serial.printf("[SCAN-WRITE]%s\n", scanI2C(true).c_str());
      if (ph == 3) { busRecover(); Serial.println("[RECOVER] 9 clocks + STOP, Wire restarted"); } }
    static const char* names[] = {"A no-scan", "B after read-scan", "C after write-scan", "D after recovery"};
    Serial.printf("[HEALTH %s]%s\n", names[ph], health().c_str());
    Serial.printf("[SUM] %d events:", nEvt); for (int i = 0; i < nEvt; i++) Serial.printf(" | %lus %s", evts[i].t, evts[i].what); Serial.println();
  }
}
