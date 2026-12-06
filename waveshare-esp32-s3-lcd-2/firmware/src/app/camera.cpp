// Camera: OV5640 or OV2640, detected at boot (v0.4.6: Umang fitted an OV2640 on 2026-10-20).
// v0.5.0: photos at the largest size that works on this board: QSXGA 2560x1920 (OV5640; its "5MP" 2592x1944 mode gave
// no frames, tested 2026-10-22), about 285 KB at q25, on the SD card. HA only takes <= 190 KB per photo (template limit), so HA gets the best copy that fits: the same frame if small
// enough, else QXGA 2048x1536 / UXGA 1600x1200 / XGA, the first one under the limit (0.6.1: QXGA q25 tried first).
// Kept in sensor software standby between photos (saves power and heat); woken for a photo:
// settle exposure -> fresh JPEG -> SD + copy to HA.
// After-hours rule (plan §9): clock valid, outside office hours, desk presence held 5 s, auto-photo on,
// not on battery, 10-minute cooldown (kept across reboots in NVS).
// 0.6.1: live view removed (Umang: still photos only). Autofocus code removed: this board's AF supply is not fitted (R1/R2 NC).
// Tuning from HA (NVS "oam_cam", separate keys per sensor model): photo frame size and JPEG quality, XCLK (after
// reboot), rotation, and raw register reads/writes for experiments (not saved).
#include "app.h"
#include <esp_camera.h>
#include <Preferences.h>

static sensor_t* s = nullptr;
static bool rot180 = true;
static uint16_t camPid = 0;                      // 0x5640 OV5640, 0x26 OV2640, 0x3660 OV3660
static Preferences pc;
static volatile bool snapReq = false;
volatile bool gCamInitDone = false;
JpegSlot gPhotoSlot;
void cameraSnapshot() { snapReq = true; }

static const char* camName() { return camPid == 0x5640 ? "OV5640" : camPid == 0x26 ? "OV2640" : camPid == 0x3660 ? "OV3660" : "unknown"; }
// NVS keys: the OV5640 keeps the original names; other models get a suffix so each keeps its own tuning
static String key(const char* k) { return camPid == 0x5640 ? String(k) : String(k) + "_" + String(camPid, HEX); }

// Tunables. OV5640: JPEG q25 (not 12) because that module puts green dashes into its JPEG at low q
// (docs/camera-green-lines.md); q25 is the best quality without them. OV2640: q12.
static framesize_t photoSize = FRAMESIZE_XGA;
static int photoQ = 25, xclkMhz = 20;
static const size_t HA_MAX_JPEG = 190000;             // base64 of this is < HA's 256 KiB template limit
static String pendKey, pendVal; static volatile bool pendTune = false;

static const struct { const char* n; framesize_t f; } SIZES[] = {
  {"QVGA", FRAMESIZE_QVGA}, {"CIF", FRAMESIZE_CIF}, {"HVGA", FRAMESIZE_HVGA}, {"VGA", FRAMESIZE_VGA},
  {"SVGA", FRAMESIZE_SVGA}, {"XGA", FRAMESIZE_XGA}, {"HD", FRAMESIZE_HD}, {"SXGA", FRAMESIZE_SXGA}, {"UXGA", FRAMESIZE_UXGA},
  {"FHD", FRAMESIZE_FHD}, {"QXGA", FRAMESIZE_QXGA}, {"QSXGA", FRAMESIZE_QSXGA}};
static const char* sizeName(framesize_t f) { for (auto& z : SIZES) if (z.f == f) return z.n; return "?"; }
static bool sizeFrom(String v, framesize_t& f) { v.toUpperCase(); for (auto& z : SIZES) if (v == z.n) { f = z.f; return true; } return false; }

void jpegSlotRelease(JpegSlot& j) { j.ready = false; }  // buffer is reused (grown when needed)

static bool toSlot(JpegSlot& j, const uint8_t* buf, size_t len, const String& meta, size_t& cap) {
  if (j.ready) return false;
  if (len > cap) { free(j.buf); cap = len + 16384; j.buf = (uint8_t*)ps_malloc(cap); if (!j.buf) { cap = 0; return false; } }
  memcpy(j.buf, buf, len); j.len = len; j.meta = meta; __sync_synchronize(); j.ready = true;
  return true;
}
static size_t photoCap = 0;

// v0.4.7 diagnostic: after a failed init, drive XCLK and PWDN ourselves, list every address on the camera bus and read
// the OV2640 (0x30, bank 1) and OV5640/OV3660 (0x3C) ID registers, so a wrong or unseated module can be told apart.
#include <Wire.h>
static int rd8(uint8_t a, uint8_t r) { Wire.beginTransmission(a); Wire.write(r); if (Wire.endTransmission(true)) return -1;
  if (Wire.requestFrom(a, (uint8_t)1) != 1) return -2; return Wire.read(); }
static int rd16(uint8_t a, uint16_t r) { Wire.beginTransmission(a); Wire.write(r >> 8); Wire.write(r & 0xFF); if (Wire.endTransmission(true)) return -1;
  if (Wire.requestFrom(a, (uint8_t)1) != 1) return -2; return Wire.read(); }
static void camDiag() {
  pinMode(CAM_PWDN, OUTPUT); digitalWrite(CAM_PWDN, LOW);
  ledcAttach(CAM_XCLK, 10000000, 1); ledcWrite(CAM_XCLK, 1);
  vTaskDelay(pdMS_TO_TICKS(50));
  String found;
  for (uint8_t a = 0x08; a < 0x78; a++) { Wire.beginTransmission(a); if (!Wire.endTransmission(true)) found += " 0x" + String(a, HEX); }
  LOGI("CAM", "diag: I2C bus 21/16 answers at:%s", found.length() ? found.c_str() : " nothing");
  Wire.beginTransmission(0x30); Wire.write(0xFF); Wire.write(0x01); int e = Wire.endTransmission(true);
  LOGI("CAM", "diag: 0x30 bank-select %s; PID 0x%02X VER 0x%02X MIDH 0x%02X MIDL 0x%02X (OV2640 = 26 4x 7F A2)", e ? "NACK" : "ok",
       rd8(0x30, 0x0A) & 0xFF, rd8(0x30, 0x0B) & 0xFF, rd8(0x30, 0x1C) & 0xFF, rd8(0x30, 0x1D) & 0xFF);
  LOGI("CAM", "diag: 0x3C ID 0x%02X%02X (OV5640 = 5640, OV3660 = 3660)", rd16(0x3C, 0x300A) & 0xFF, rd16(0x3C, 0x300B) & 0xFF);
  ledcDetach(CAM_XCLK);
}

static bool camInit(framesize_t bufSize) {
  camera_config_t c = {};
  c.pin_pwdn = CAM_PWDN; c.pin_reset = CAM_RESET; c.pin_xclk = CAM_XCLK;
  c.pin_sccb_sda = -1; c.pin_sccb_scl = -1; c.sccb_i2c_port = 0;   // attach to Wire's bus (GPIO21/16, started in setup)
  c.pin_d7 = CAM_Y9; c.pin_d6 = CAM_Y8; c.pin_d5 = CAM_Y7; c.pin_d4 = CAM_Y6;
  c.pin_d3 = CAM_Y5; c.pin_d2 = CAM_Y4; c.pin_d1 = CAM_Y3; c.pin_d0 = CAM_Y2;
  c.pin_vsync = CAM_VSYNC; c.pin_href = CAM_HREF; c.pin_pclk = CAM_PCLK;
  c.xclk_freq_hz = xclkMhz * 1000000; c.ledc_timer = LEDC_TIMER_0; c.ledc_channel = LEDC_CHANNEL_0;
  c.pixel_format = PIXFORMAT_JPEG; c.frame_size = bufSize; c.jpeg_quality = 12;   // JPEG buffers = w*h/5 (5 MP: ~1 MB each, PSRAM)
  c.fb_count = 2; c.fb_location = CAMERA_FB_IN_PSRAM; c.grab_mode = CAMERA_GRAB_LATEST;
  esp_err_t e = esp_camera_init(&c);
  if (e != ESP_OK) { LOGI("CAM", "esp_camera_init error 0x%x at %s buffers (no camera found?)", e, sizeName(bufSize)); return false; }
  s = esp_camera_sensor_get();
  if (!s) return false;
  camPid = s->id.PID;
  if (camPid != 0x5640 && camPid != 0x26 && camPid != 0x3660) { LOGI("CAM", "unsupported camera PID 0x%04X", camPid); return false; }
  return true;
}

// software standby: OV5640/OV3660 SYSTEM CTRL 0x3008 bit 6; OV2640 COM2 (sensor bank, 0x09) bit 4
static void standby(bool on) {
  if (camPid == 0x26) s->set_reg(s, 0x109, 0x10, on ? 0x10 : 0x00);
  else s->set_reg(s, 0x3008, 0xff, on ? 0x42 : 0x02);
}
static void pump(uint32_t ms) { uint32_t t = millis(); while (millis() - t < ms) { camera_fb_t* f = esp_camera_fb_get(); if (f) esp_camera_fb_return(f); } }

static bool takePhoto(const char* why) {
  uint32_t t0 = millis();
  bool big = photoSize >= FRAMESIZE_QXGA;                       // 1-3 fps at these sizes: give exposure more time
  standby(false); pump(big ? 1600 : 800);                      // wake + auto-exposure settle
  pump(100);
  camera_fb_t* fb = esp_camera_fb_get();
  bool ok = false; size_t len = 0;
  if (fb) {
    len = fb->len;
    uint32_t utc = nowUtc(); bool cv = clockValid();
    String date = cv ? fmtLocal(utc, "%Y-%m-%d") : String("unknown-date");
    String file = (cv ? fmtLocal(utc, "%H%M%S") : String(millis())) + "_" + why + ".jpg";
    String dir = "/img/" + date, path = dir + "/" + file;
    { Lock l(gSpiLock); sdMkdir(dir); }
    ok = storageWriteFile(path.c_str(), fb->buf, fb->len);
    auto meta = [&](const String& ha, size_t haBytes) {
      return "{\"why\":\"" + String(why) + "\",\"date\":\"" + date + "\",\"file\":\"" + file + "\",\"time\":\"" +
             (cv ? fmtLocal(utc, "%H:%M:%S") : String("")) + "\",\"utc\":" + String(cv ? utc : 0) + ",\"bytes\":" + String(len) +
             ",\"cam\":\"" + camName() + "\",\"size\":\"" + sizeName(photoSize) + "\",\"q\":" + String(photoQ) + ",\"xclk\":" + String(xclkMhz) +
             ",\"sd\":" + String(ok) + ",\"ha\":\"" + ha + "\",\"ha_bytes\":" + String(haBytes) + "}";
    };
    bool queued = false; String haCopy = "none";
    if (fb->len <= HA_MAX_JPEG) { haCopy = String(sizeName(photoSize)) + " q" + photoQ; queued = toSlot(gPhotoSlot, fb->buf, fb->len, meta(haCopy, fb->len), photoCap); }
    esp_camera_fb_return(fb);
    if (!queued && len > HA_MAX_JPEG && !gPhotoSlot.ready) {   // too big for HA: best smaller copy that fits, for HA only
      static const struct { framesize_t f; int q; } LADDER[] = {{FRAMESIZE_QXGA, 25}, {FRAMESIZE_QXGA, 30}, {FRAMESIZE_UXGA, 25}, {FRAMESIZE_XGA, 25}};
      for (auto& st : LADDER) {
        if (st.f > photoSize || (st.f == photoSize && st.q <= photoQ)) continue;
        s->set_framesize(s, st.f); s->set_quality(s, max(photoQ, st.q)); pump(st.f >= FRAMESIZE_QXGA ? 900 : 500);
        camera_fb_t* f2 = esp_camera_fb_get(); size_t l2 = f2 ? f2->len : 0;
        if (f2 && l2 <= HA_MAX_JPEG) { haCopy = String(sizeName(st.f)) + " q" + max(photoQ, st.q); queued = toSlot(gPhotoSlot, f2->buf, l2, meta(haCopy, l2), photoCap); }
        if (f2) esp_camera_fb_return(f2);
        LOGI("CAM", "HA copy %s q%d: %u B%s", sizeName(st.f), max(photoQ, st.q), (unsigned)l2, queued ? " - sent" : l2 ? " - too big" : " - no frame");
        if (queued) break;
      }
      s->set_framesize(s, photoSize); s->set_quality(s, photoQ);
    }
    LOGI("CAM", "%s photo %s %s q%d: %u B in %lu ms, HA copy: %s", why, ok ? "saved" : "NOT saved to SD", sizeName(photoSize), photoQ,
         (unsigned)len, millis() - t0, queued ? haCopy.c_str() : "NOT sent");
    storageEvent("photo", "\"why\":\"" + String(why) + "\",\"utc\":" + String(cv ? utc : 0) + ",\"bytes\":" + String(len) + ",\"ok\":" + String(ok) + ",\"ha\":" + String(queued) + ",\"path\":\"" + path + "\"");
    ok = ok || queued;
  } else LOGI("CAM", "%s photo FAILED: no frame from the %s", why, camName());
  standby(true);
  if (ok) { gHealth.photos++; gHealth.lastPhotoMs = millis(); gHealth.lastPhotoBytes = len; } else gHealth.photoFail++;
  return ok;
}


void cameraTune(const String& key, const String& val) {   // called from the net task; applied in the camera task
  if (pendTune) return;
  pendKey = key; pendVal = val; __sync_synchronize(); pendTune = true;
}
static void applyTune(const String& k, String v) {
  framesize_t f; int q = v.toInt();
  if (k == "cam_photo_size" && sizeFrom(v, f)) { photoSize = f; pc.putUChar(key("psz5").c_str(), f); s->set_framesize(s, f); }
  else if (k == "cam_photo_q" && q >= 4 && q <= 63) { photoQ = q; pc.putUChar(key("pq").c_str(), q); s->set_quality(s, q); }
  else if (k == "cam_rot180" && (v == "0" || v == "1")) { rot180 = v == "1"; pc.putBool("rot180", rot180);
    s->set_vflip(s, rot180); s->set_hmirror(s, rot180); }
  else if (k == "cam_xclk" && q >= 6 && q <= 24) { pc.putUChar("xclk", q); LOGI("CAM", "XCLK %d MHz saved - rebooting to apply", q);
    storageFlushNow(); vTaskDelay(pdMS_TO_TICKS(1500)); ESP.restart(); }
  else if (k == "cam_reg") {                                  // "5000=a7" write, "5000?" read (hex; OV2640: 0x1RR = sensor bank)
    int eq = v.indexOf('='); uint16_t r = strtoul(v.c_str(), nullptr, 16);
    int before = s->get_reg(s, r, 0xff);
    if (eq > 0) { uint8_t x = strtoul(v.c_str() + eq + 1, nullptr, 16); s->set_reg(s, r, 0xff, x); }
    LOGI("CAM", "reg 0x%04X: 0x%02X -> 0x%02X", r, before & 0xFF, s->get_reg(s, r, 0xff) & 0xFF);
    return;
  } else { LOGI("CAM", "tune %s=%s rejected", k.c_str(), v.c_str()); return; }
  LOGI("CAM", "photo %s q%d | xclk %d MHz | rot180 %d", sizeName(photoSize), photoQ, xclkMhz, rot180);
}

void cameraTask(void*) {
  pc.begin("oam_cam", false);
  xclkMhz = pc.getUChar("xclk", 20);
  gHealth.camOk = camInit(FRAMESIZE_QSXGA);
  if (!gHealth.camOk) { esp_camera_deinit(); gHealth.camOk = camInit(FRAMESIZE_UXGA); }
  if (!gHealth.camOk) {
    camDiag();
    int keep = xclkMhz; xclkMhz = 10; LOGI("CAM", "retrying init with XCLK 10 MHz");
    gHealth.camOk = camInit(FRAMESIZE_UXGA); if (!gHealth.camOk) xclkMhz = keep;
  }
  if (gHealth.camOk) {
    bool ov5640 = camPid == 0x5640;
    // v0.5.0: new key, so a size saved by the old tuning (XGA) does not hold the photos back
    photoSize = (framesize_t)pc.getUChar(key("psz5").c_str(), ov5640 ? FRAMESIZE_QSXGA : FRAMESIZE_UXGA);
    photoQ = pc.getUChar(key("pq").c_str(), ov5640 ? 25 : 12);
    rot180 = pc.getBool("rot180", true);     // 0.5.2: camera sits upside down in the case -> turn the picture 180 deg
    s->set_vflip(s, rot180); s->set_hmirror(s, rot180);
    if (s->set_framesize(s, photoSize) != 0) { photoSize = FRAMESIZE_UXGA; s->set_framesize(s, photoSize); }
    s->set_quality(s, photoQ);
    LOGI("CAM", "%s ready (PID 0x%04X): photo %s q%d, xclk %d MHz, rot180 %d", camName(), camPid, sizeName(photoSize), photoQ, xclkMhz, rot180);
    standby(true);
  } else LOGI("CAM", "init FAILED");
  gCamInitDone = true;
  storageEvent("camera", "\"ok\":" + String(gHealth.camOk) + ",\"model\":\"" + camName() + "\"");
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(250));
    if (!gHealth.camOk) { pendTune = false; snapReq = false; continue; }
    if (pendTune) { applyTune(pendKey, pendVal); pendTune = false; }
    bool present; uint32_t since; bool batt, ha;
    { Lock l(gStateLock); present = gAir.present; since = gAir.presentSinceMs; batt = gPwr.onBattery; ha = gNet.ha == 2; }
    if (snapReq) { snapReq = false; if (!batt) takePhoto("snapshot"); continue; }
    if (!gSet.afterHoursCam || batt || !clockValid() || officeHoursNow()) continue;
    if (!present || millis() - since < 5000) continue;
    uint32_t last = pc.getULong("lastUtc", 0);
    if (nowUtc() - last < 600) continue;
    pc.putULong("lastUtc", nowUtc());                             // cooldown starts even if saving fails
    takePhoto("afterhours");                                      // HA copies it to /media and notifies the phone
  }
}
