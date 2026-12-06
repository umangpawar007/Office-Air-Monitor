// Phase 1 hardware test - step 1: bare XIAO ESP32S3 Sense + OV5640 AF + microSD.
// No external wiring needed. Results go to USB serial and /hwtest/report.txt on SD.
// Re-runs every boot. Press RESET to repeat.
#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <Wire.h>
#include <WiFi.h>
#include "esp_camera.h"
#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_mac.h"
#include "ESP32_OV5640_AF.h"
#include "pins.h"
#include "mbedtls/base64.h"

static File reportFile;
static bool sdOk = false;
static String reportBuf;  // full report, re-printed every 15 s so a late-opened monitor still sees it

static void out(const char* fmt, ...) {
  char buf[256];
  va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof buf, fmt, ap); va_end(ap);
  Serial.print(buf);
  reportBuf += buf;
  if (reportFile) { reportFile.print(buf); reportFile.flush(); }
}

static String macStr() {
  uint8_t m[6]; esp_read_mac(m, ESP_MAC_WIFI_STA); char b[18];
  snprintf(b, sizeof b, "%02X:%02X:%02X:%02X:%02X:%02X", m[0], m[1], m[2], m[3], m[4], m[5]); return String(b);
}

static void testBoard() {
  esp_chip_info_t ci; esp_chip_info(&ci);
  uint32_t flashSize = 0; esp_flash_get_size(nullptr, &flashSize);
  out("[BOARD] chip=ESP32-S3 rev=%d cores=%d flash=%lu B psram=%lu B (free %lu) heap_free=%lu\n",
      ci.revision, ci.cores, (unsigned long)flashSize, (unsigned long)ESP.getPsramSize(),
      (unsigned long)ESP.getFreePsram(), (unsigned long)ESP.getFreeHeap());
  WiFi.mode(WIFI_STA);
  out("[BOARD] sdk=%s arduino=%d.%d.%d reset_reason=%d mac=%s\n", ESP.getSdkVersion(),
      ESP_ARDUINO_VERSION_MAJOR, ESP_ARDUINO_VERSION_MINOR, ESP_ARDUINO_VERSION_PATCH,
      (int)esp_reset_reason(), macStr().c_str());
}

static void testSD() {
  SPI.begin(PIN_SPI_SCK, PIN_SPI_MISO, PIN_SPI_MOSI, PIN_SD_CS);
  if (!SD.begin(PIN_SD_CS, SPI, 20000000)) { out("[SD] FAIL mount (card missing, not FAT32, or wiring)\n"); return; }
  sdOk = true;
  SD.mkdir("/hwtest");
  reportFile = SD.open("/hwtest/report.txt", FILE_APPEND);
  out("\n===== hwtest step1c boot millis=%lu =====\n", millis());
  out("[SD] PASS mount type=%d size=%llu MB used=%llu MB\n", SD.cardType(),
      SD.cardSize() / (1024ULL * 1024), SD.usedBytes() / (1024ULL * 1024));
  // write/read/verify 64 KB
  const size_t N = 65536; uint8_t* buf = (uint8_t*)ps_malloc(N);
  for (size_t i = 0; i < N; i++) buf[i] = (uint8_t)(i * 31 + 7);
  uint32_t t0 = millis(); File f = SD.open("/hwtest/rw.bin", FILE_WRITE); size_t w = f.write(buf, N); f.close();
  uint32_t t1 = millis(); f = SD.open("/hwtest/rw.bin"); size_t ok = 0; for (size_t i = 0; i < N && f.available(); i++) if (f.read() == buf[i]) ok++; f.close();
  uint32_t t2 = millis(); free(buf);
  out("[SD] %s write=%u B in %lu ms, verify %u/%u B in %lu ms\n", (w == N && ok == N) ? "PASS" : "FAIL",
      (unsigned)w, (unsigned long)(t1 - t0), (unsigned)ok, (unsigned)N, (unsigned long)(t2 - t1));
}

static bool saveJpeg(const char* path, camera_fb_t* fb) {
  if (!sdOk) return false;
  File f = SD.open(path, FILE_WRITE); if (!f) return false;
  size_t w = f.write(fb->buf, fb->len); f.close(); return w == fb->len;
}

static bool camInit(int xclkHz) {
  camera_config_t c = {};
  c.pin_pwdn = CAM_PWDN; c.pin_reset = CAM_RESET; c.pin_xclk = CAM_XCLK;
  c.pin_sccb_sda = CAM_SIOD; c.pin_sccb_scl = CAM_SIOC;
  c.pin_d7 = CAM_Y9; c.pin_d6 = CAM_Y8; c.pin_d5 = CAM_Y7; c.pin_d4 = CAM_Y6;
  c.pin_d3 = CAM_Y5; c.pin_d2 = CAM_Y4; c.pin_d1 = CAM_Y3; c.pin_d0 = CAM_Y2;
  c.pin_vsync = CAM_VSYNC; c.pin_href = CAM_HREF; c.pin_pclk = CAM_PCLK;
  c.xclk_freq_hz = xclkHz; c.ledc_timer = LEDC_TIMER_0; c.ledc_channel = LEDC_CHANNEL_0;
  c.pixel_format = PIXFORMAT_JPEG; c.frame_size = FRAMESIZE_UXGA; c.jpeg_quality = 12;
  c.fb_count = 2; c.fb_location = CAMERA_FB_IN_PSRAM; c.grab_mode = CAMERA_GRAB_LATEST;
  esp_err_t e = esp_camera_init(&c);
  if (e != ESP_OK) { out("[CAM] FAIL init xclk=%d err=0x%x\n", xclkHz, e); return false; }
  return true;
}

static camera_fb_t* grabFresh() {  // discard stale frames, return a fresh one
  for (int i = 0; i < 3; i++) { camera_fb_t* f = esp_camera_fb_get(); if (f) esp_camera_fb_return(f); delay(60); }
  return esp_camera_fb_get();
}

// Simple sharpness score: mean |JPEG size| is not enough, so report JPEG size too; real sharpness is computed on the PC.
static uint8_t afCmd(sensor_t* s, uint8_t cmd, uint32_t timeoutMs) {
  s->set_reg(s, 0x3023, 0xff, 0x01);
  s->set_reg(s, 0x3022, 0xff, cmd);
  uint32_t t = millis();
  while (millis() - t < timeoutMs) { if (s->get_reg(s, 0x3023, 0xff) == 0x00) break; delay(20); }
  return (uint8_t)s->get_reg(s, 0x3029, 0xff);
}

static void testCamera() {
  // (a) stripe test: same scene at three XCLK frequencies
  const int clocks[1] = {10000000};
  for (int k = 0; k < 0; k++) {
    if (!camInit(clocks[k])) continue;
    delay(300);
    camera_fb_t* f = grabFresh();
    char path[48]; snprintf(path, sizeof path, "/hwtest/xclk_%d.jpg", clocks[k] / 1000000);
    if (f) { out("[CAM] xclk=%d MHz %ux%u %u B saved=%d\n", clocks[k] / 1000000, f->width, f->height, (unsigned)f->len, saveJpeg(path, f)); esp_camera_fb_return(f); }
    else out("[CAM] FAIL capture xclk=%d MHz\n", clocks[k] / 1000000);
    esp_camera_deinit(); delay(200);
  }
  if (!camInit(10000000)) return;
  sensor_t* s = esp_camera_sensor_get();
  out("[CAM] PASS init PID=0x%04x (OV5640=0x5640) MIDH=0x%02x MIDL=0x%02x\n", s->id.PID, s->id.MIDH, s->id.MIDL);
#if __has_include("esp_camera_af.h")
  out("[CAM] info: core esp32-camera has native AF header (esp_camera_af.h)\n");
#else
  out("[CAM] info: core esp32-camera has NO native AF header; using ESP32-OV5640-AF lib\n");
#endif
  for (int i = 0; i < 5; i++) { camera_fb_t* fb = esp_camera_fb_get(); if (fb) esp_camera_fb_return(fb); delay(100); } // settle AE/AWB
  camera_fb_t* fb = esp_camera_fb_get();
  if (!fb) { out("[CAM] FAIL capture (before AF)\n"); return; }
  out("[CAM] capture before AF: %ux%u %u B saved=%d\n", fb->width, fb->height, (unsigned)fb->len, saveJpeg("/hwtest/cam_before_af.jpg", fb));
  esp_camera_fb_return(fb);

  OV5640 af;
  if (!af.start(s)) { out("[AF] FAIL sensor is not OV5640\n"); return; }
  uint32_t t0 = millis(); uint8_t r = af.focusInit();
  out("[AF] focusInit (firmware download) rc=%u in %lu ms, fw_status=0x%02x\n", r, (unsigned long)(millis() - t0), (unsigned)s->get_reg(s, 0x3029, 0xff));
  // Keep frames flowing while the AF engine works (it uses live frame statistics).
  auto pump = [](uint32_t ms) { uint32_t t = millis(); while (millis() - t < ms) { camera_fb_t* x = esp_camera_fb_get(); if (x) esp_camera_fb_return(x); } };
  auto waitStatus = [&](uint8_t want, uint32_t ms) -> uint8_t { uint32_t t = millis(); uint8_t v = 0;
    while (millis() - t < ms) { v = s->get_reg(s, 0x3029, 0xff); if (v == want) break; pump(80); } return v; };
  // A: release focus -> lens back to rest position
  s->set_reg(s, 0x3022, 0xff, 0x08); pump(800);
  uint8_t st = s->get_reg(s, 0x3029, 0xff);
  camera_fb_t* f = grabFresh();
  if (f) { out("[AF] A released status=0x%02x %u B saved=%d\n", st, (unsigned)f->len, saveJpeg("/hwtest/af_A_released.jpg", f)); esp_camera_fb_return(f); }
  // B: single autofocus trigger, frames streaming
  t0 = millis();
  s->set_reg(s, 0x3023, 0xff, 0x01); s->set_reg(s, 0x3022, 0xff, 0x03);
  st = waitStatus(0x10, 6000);
  out("[AF] B single-AF status=0x%02x ack=0x%02x after %lu ms (%s)\n", st, (unsigned)s->get_reg(s, 0x3023, 0xff), (unsigned long)(millis() - t0), st == 0x10 ? "focused" : "NOT focused");
  f = grabFresh();
  if (f) { out("[AF] B %u B saved=%d\n", (unsigned)f->len, saveJpeg("/hwtest/af_B_single.jpg", f)); esp_camera_fb_return(f); }
  // C: release again, then continuous AF
  s->set_reg(s, 0x3022, 0xff, 0x08); pump(800);
  t0 = millis(); r = af.autoFocusMode();
  st = waitStatus(0x10, 6000);
  out("[AF] C continuous rc=%u status=0x%02x after %lu ms\n", r, st, (unsigned long)(millis() - t0));
  f = grabFresh();
  if (f) { out("[AF] C %u B saved=%d\n", (unsigned)f->len, saveJpeg("/hwtest/af_C_continuous.jpg", f)); esp_camera_fb_return(f); }
}

static void testI2CScan() {
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, I2C_FREQ_HZ);
  int n = 0; out("[I2C] scan:");
  for (uint8_t a = 1; a < 127; a++) { Wire.beginTransmission(a); if (Wire.endTransmission() == 0) { out(" 0x%02X", a); n++; } }
  out(" (%d devices; none expected before wiring)\n", n);
}

static void testWiFiScan() {
  WiFi.mode(WIFI_STA); int n = WiFi.scanNetworks();
  out("[WIFI] scan found %d networks\n", n);
  for (int i = 0; i < n && i < 8; i++) out("[WIFI]   %-24s rssi=%d ch=%d\n", WiFi.SSID(i).c_str(), WiFi.RSSI(i), WiFi.channel(i));
  WiFi.scanDelete();
}

// Dump a file from SD as base64 lines "B64|name|chunk" so the PC log can rebuild it.
static void dumpFileB64(const char* path, const char* name) {
  if (!sdOk) return;
  File f = SD.open(path); if (!f) { Serial.printf("B64|%s|MISSING\n", name); return; }
  uint8_t in[57]; unsigned char outb[80]; size_t olen; size_t total = 0;
  Serial.printf("B64BEGIN|%s|%u\n", name, (unsigned)f.size());
  while (f.available()) {
    size_t n = f.read(in, sizeof in); total += n;
    mbedtls_base64_encode(outb, sizeof outb, &olen, in, n); outb[olen] = 0;
    Serial.printf("B64|%s|%s\n", name, outb);
  }
  f.close(); Serial.printf("B64END|%s|%u\n", name, (unsigned)total);
}

void setup() {
  Serial.begin(115200);
  uint32_t t = millis(); while (!Serial && millis() - t < 4000) delay(10);
  delay(500);
  Serial.println("\n=== Office Air Monitor - hwtest step 1 ===");
  testSD();
  testBoard();
  testCamera();
  testI2CScan();
  testWiFiScan();
  out("[DONE] heap_free=%lu psram_free=%lu\n", (unsigned long)ESP.getFreeHeap(), (unsigned long)ESP.getFreePsram());
  if (reportFile) reportFile.close();
  delay(3000);  // give the monitor time to attach after reset
  const char* files[3][2] = {{"/hwtest/af_A_released.jpg", "af_A_released.jpg"}, {"/hwtest/af_B_single.jpg", "af_B_single.jpg"},
    {"/hwtest/af_C_continuous.jpg", "af_C_continuous.jpg"}};
  for (auto& fl : files) dumpFileB64(fl[0], fl[1]);
}

void loop() {
  static uint32_t last = 0;
  if (millis() - last > 15000) {
    last = millis();
    Serial.println("\n----- hwtest step 1c report (repeats every 15 s) -----");
    Serial.print(reportBuf);
  }
  delay(50);
}
