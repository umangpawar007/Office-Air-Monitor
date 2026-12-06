// OV5640 AF camera. Kept in sensor software standby between photos (saves power and heat); woken for a photo:
// settle exposure -> single AF (frames must keep streaming, Phase 1 finding) -> fresh UXGA JPEG -> SD.
// After-hours rule (plan §9): clock valid, outside office hours, desk presence held 5 s, auto-photo on,
// not on battery, 10-minute cooldown (kept across reboots in NVS).
#include "app.h"
#include <esp_camera.h>
#include <Preferences.h>
#include "ESP32_OV5640_AF.h"

static sensor_t* s = nullptr;
static Preferences pc;
static volatile bool snapReq = false;
void cameraSnapshot() { snapReq = true; }

static bool camInit() {
  camera_config_t c = {};
  c.pin_pwdn = CAM_PWDN; c.pin_reset = CAM_RESET; c.pin_xclk = CAM_XCLK;
  c.pin_sccb_sda = CAM_SIOD; c.pin_sccb_scl = CAM_SIOC; c.sccb_i2c_port = 1;   // Wire (sensors) uses port 0
  c.pin_d7 = CAM_Y9; c.pin_d6 = CAM_Y8; c.pin_d5 = CAM_Y7; c.pin_d4 = CAM_Y6;
  c.pin_d3 = CAM_Y5; c.pin_d2 = CAM_Y4; c.pin_d1 = CAM_Y3; c.pin_d0 = CAM_Y2;
  c.pin_vsync = CAM_VSYNC; c.pin_href = CAM_HREF; c.pin_pclk = CAM_PCLK;
  c.xclk_freq_hz = 20000000; c.ledc_timer = LEDC_TIMER_0; c.ledc_channel = LEDC_CHANNEL_0;
  c.pixel_format = PIXFORMAT_JPEG; c.frame_size = FRAMESIZE_UXGA; c.jpeg_quality = 12;
  c.fb_count = 2; c.fb_location = CAMERA_FB_IN_PSRAM; c.grab_mode = CAMERA_GRAB_LATEST;
  if (esp_camera_init(&c) != ESP_OK) return false;
  s = esp_camera_sensor_get();
  return s && s->id.PID == 0x5640;
}

static void standby(bool on) { s->set_reg(s, 0x3008, 0xff, on ? 0x42 : 0x02); }
static void pump(uint32_t ms) { uint32_t t = millis(); while (millis() - t < ms) { camera_fb_t* f = esp_camera_fb_get(); if (f) esp_camera_fb_return(f); } }

static bool takePhoto(const char* why) {
  uint32_t t0 = millis();
  standby(false); pump(1200);                                   // wake + auto-exposure settle
  s->set_reg(s, 0x3023, 0xff, 0x01); s->set_reg(s, 0x3022, 0xff, 0x03);   // single AF
  uint8_t st = 0; uint32_t ta = millis();
  while (millis() - ta < 4000) { st = s->get_reg(s, 0x3029, 0xff); if (st == 0x10) break; pump(80); }
  gHealth.lastAfOk = st == 0x10; gHealth.lastAfMs = millis() - ta;
  pump(150);
  camera_fb_t* fb = esp_camera_fb_get();
  bool ok = false; size_t len = 0;
  if (fb) {
    len = fb->len;
    String dir = "/img/" + (clockValid() ? fmtLocal(nowUtc(), "%Y-%m-%d") : String("unknown-date"));
    String path = dir + "/" + (clockValid() ? fmtLocal(nowUtc(), "%H%M%S") : String(millis())) + "_" + why + ".jpg";
    { Lock l(gSpiLock); sdMkdir(dir); }
    ok = storageWriteFile(path.c_str(), fb->buf, fb->len);
    esp_camera_fb_return(fb);
    LOGI("CAM", "%s photo %s: %u B, AF %s in %lu ms, total %lu ms", why, ok ? "saved" : "FAILED", (unsigned)len,
         gHealth.lastAfOk ? "focused" : "not focused", gHealth.lastAfMs, millis() - t0);
    storageEvent("photo", "\"why\":\"" + String(why) + "\",\"bytes\":" + String(len) + ",\"ok\":" + String(ok) + ",\"af\":" + String(gHealth.lastAfOk) + ",\"path\":\"" + path + "\"");
  }
  s->set_reg(s, 0x3022, 0xff, 0x08);                            // release lens
  standby(true);
  if (ok) { gHealth.photos++; gHealth.lastPhotoMs = millis(); gHealth.lastPhotoBytes = len; } else gHealth.photoFail++;
  return ok;
}

void cameraTask(void*) {
  pc.begin("oam_cam", false);
  gHealth.camOk = camInit();
  if (gHealth.camOk) {
    OV5640 af; uint32_t t = millis();
    bool afOk = af.start(s) && af.focusInit() == 0;
    LOGI("CAM", "OV5640 ready, AF firmware %s in %lu ms", afOk ? "loaded" : "FAILED", millis() - t);
    standby(true);
  } else LOGI("CAM", "init FAILED");
  storageEvent("camera", "\"ok\":" + String(gHealth.camOk));
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(250));
    if (!gHealth.camOk) continue;
    bool present; uint32_t since; bool batt;
    { Lock l(gStateLock); present = gAir.present; since = gAir.presentSinceMs; batt = gPwr.onBattery; }
    if (snapReq) { snapReq = false; if (!batt) takePhoto("snapshot"); continue; }
    if (!gSet.afterHoursCam || batt || !clockValid() || officeHoursNow()) continue;
    if (!present || millis() - since < 5000) continue;
    uint32_t last = pc.getULong("lastUtc", 0);
    if (nowUtc() - last < 600) continue;
    pc.putULong("lastUtc", nowUtc());                             // cooldown starts even if saving fails
    takePhoto("afterhours");
    // HA camera entity + phone notification with the image: Phase 3
  }
}
