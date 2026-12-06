// Office Air Monitor - Phase 2 integrated firmware: setup, tasks, health reporting.
//
// Tasks (core, priority):  input (1, 6)  display (1, 3)  sensors (1, 4)  camera (0, 2)  net (0, 3)  storage (1, 2)  health (1, 1)
#include "app.h"
#include <SD.h>
#include <LittleFS.h>
#include <esp_system.h>
#include <esp_ota_ops.h>

SemaphoreHandle_t gSpiLock, gStateLock;
AirState gAir; PowerState gPwr; NetState gNet; AttTotals gAtt; Health gHealth;
static TaskHandle_t hIn, hSen, hCam, hNet, hSto, hHea;
static const char* gResetName = "?";

static const char* resetName(esp_reset_reason_t r) {
  switch (r) { case ESP_RST_POWERON: return "power-on"; case ESP_RST_SW: return "software"; case ESP_RST_PANIC: return "PANIC";
    case ESP_RST_INT_WDT: return "INT_WDT"; case ESP_RST_TASK_WDT: return "TASK_WDT"; case ESP_RST_WDT: return "WDT";
    case ESP_RST_DEEPSLEEP: return "deep-sleep wake"; case ESP_RST_BROWNOUT: return "BROWNOUT"; case ESP_RST_USB: return "usb"; default: return "other"; }
}

void healthTask(void*) {
  uint32_t n = 0;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(60000)); n++;
    AirState a; PowerState p; NetState ne; AttTotals t;
    { Lock l(gStateLock); a = gAir; p = gPwr; ne = gNet; t = gAtt; }
    String h = "\"fw\":\"" OAM_FW_VERSION "\",\"reset\":\"" + String(gResetName) + "\",\"up\":" + String(millis() / 1000) + ",\"heap\":" + String(ESP.getFreeHeap()) + ",\"heap_min\":" + String(ESP.getMinFreeHeap()) +
      ",\"psram\":" + String(ESP.getFreePsram()) + ",\"psram_min\":" + String(ESP.getMinFreePsram()) +
      ",\"stack_min\":{\"in\":" + String(uxTaskGetStackHighWaterMark(hIn)) + ",\"disp\":" + String(uxTaskGetStackHighWaterMark(gDisplayTask)) +
      ",\"sen\":" + String(uxTaskGetStackHighWaterMark(hSen)) + ",\"cam\":" + String(uxTaskGetStackHighWaterMark(hCam)) +
      ",\"net\":" + String(uxTaskGetStackHighWaterMark(hNet)) + ",\"sto\":" + String(uxTaskGetStackHighWaterMark(hSto)) + "}" +
      ",\"in_lat_max_ms\":" + String(gHealth.inputLatMaxUs / 1000.0f, 1) + ",\"presses\":" + String(gHealth.inputPresses) +
      ",\"i2c_err\":" + String(gHealth.i2cErr) + ",\"sd_err\":" + String(gHealth.sdErr) + ",\"photos\":" + String(gHealth.photos) +
      ",\"photo_fail\":" + String(gHealth.photoFail) + ",\"wifi\":" + String(ne.wifi) + ",\"rssi\":" + String(ne.rssi) +
      ",\"ha\":" + String(ne.ha) + ",\"ha_rtt\":" + String(ne.haRttMs) + ",\"ha_conn\":" + String(ne.haConnects) + ",\"ha_drop\":" + String(ne.haDrops) +
      ",\"batt\":" + String(p.onBattery) + ",\"v\":" + String(p.v, 3) + ",\"co2\":" + String(a.co2, 0) + ",\"in\":" + String(t.in);
    Serial.printf("[HEALTH] {%s}\n", h.c_str());
    if (n % 10 == 0) storageEvent("health", h);
  }
}

void setup() {
  powerEarlyBootCheck();                                   // may go straight back to sleep (battery shutdown mode)
  Serial.setTxBufferSize(4096); Serial.begin(115200); Serial.setTxTimeoutMs(20);   // long health lines; never block long without a host
  uint32_t t = millis(); while (!Serial && millis() - t < 1500) delay(10);
  esp_reset_reason_t rr = esp_reset_reason(); gResetName = resetName(rr);
  LOGI("BOOT", "Office Air Monitor v%s, reset: %s, partition %s", OAM_FW_VERSION, resetName(rr), esp_ota_get_running_partition()->label);
  gSpiLock = xSemaphoreCreateRecursiveMutex(); gStateLock = xSemaphoreCreateRecursiveMutex();
  clockBegin();
  cfgBegin();
  displayBegin();                                          // LCD first, then SD on the same bus (Phase 1 order)
  storageBegin();
  // one-time secrets import: SD /oam_config.json (plan) or the LittleFS image (bench); the file is deleted after import
  { Lock l(gSpiLock); if (gHealth.sdOk) cfgProvisionFromFile(SD, "/oam_config.json"); }
  if (LittleFS.begin(false, "/littlefs", 5, "littlefs")) { cfgProvisionFromFile(LittleFS, "/oam_config.json"); LittleFS.end(); }
  storageEvent("boot", "\"fw\":\"" OAM_FW_VERSION "\",\"reset\":\"" + String(resetName(rr)) + "\"");
  attBegin();
  esp_ota_mark_app_valid_cancel_rollback();                // Phase 3: only after the HA link proves healthy
  xTaskCreatePinnedToCore(storageTask, "storage", 6144, nullptr, 2, &hSto, 1);
  xTaskCreatePinnedToCore(inputTask, "input", 4096, nullptr, 6, &hIn, 1);
  xTaskCreatePinnedToCore(sensorsTask, "sensors", 8192, nullptr, 4, &hSen, 1);
  xTaskCreatePinnedToCore(displayTask, "display", 8192, nullptr, 3, &gDisplayTask, 1);
  xTaskCreatePinnedToCore(cameraTask, "camera", 8192, nullptr, 2, &hCam, 0);
  xTaskCreatePinnedToCore(netTask, "net", 12288, nullptr, 3, &hNet, 0);
  xTaskCreatePinnedToCore(healthTask, "health", 6144, nullptr, 1, &hHea, 1);
}

void loop() { vTaskDelete(nullptr); }
