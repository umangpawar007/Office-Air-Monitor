// Power policy. USB loss/return is detected from the MAX17048 voltage step (Phase 1 step 6: same-second detection).
// On battery: SEN69C stops, camera stays in standby, backlight dims, SD is flushed. After 15 min on battery or below
// 3.5 V the device sleeps; it wakes every 60 s to check whether USB power came back (no sense pin, plan v4.1).
#include "app.h"
#include <Wire.h>
#include <esp_sleep.h>
#include <driver/gpio.h>

static const float DV = 0.040f, CR = 5.0f;
static float win[30]; static int winN = 0, winI = 0; static uint32_t hold = 0;
RTC_DATA_ATTR static bool rtcBattSleep = false;
RTC_DATA_ATTR static float rtcV = 0;
RTC_DATA_ATTR static uint32_t rtcSleeps = 0;

void powerUpdate(bool ok, float v, float soc, float crate) {
  bool changed = false, nowBatt = false;
  { Lock l(gStateLock); gPwr.gaugeOk = ok; if (ok) { gPwr.v = v; gPwr.soc = soc; gPwr.crate = crate; } }
  if (!ok) return;
  float mx = -1, mn = 9; for (int i = 0; i < winN; i++) { mx = max(mx, win[i]); mn = min(mn, win[i]); }
  win[winI] = v; winI = (winI + 1) % 30; if (winN < 30) winN++;
  if (winN < 5 || millis() < hold) return;
  int r = 0;
  if (!gPwr.onBattery && (v < mx - DV || (crate < -CR && v < mx - 0.015f))) r = -1;
  if (gPwr.onBattery && (v > mn + DV || (crate > CR && v > mn + 0.015f))) r = +1;
  if (r) {
    winN = 0; winI = 0; hold = millis() + 10000;
    Lock l(gStateLock); gPwr.onBattery = r < 0; gPwr.onBatterySinceMs = millis(); changed = true; nowBatt = gPwr.onBattery;
  }
  if (changed) {
    LOGI("PWR", "%s (V %.3f, rate %+.1f %%/h)", nowBatt ? "USB lost -> on battery" : "USB power back", v, crate);
    storageEvent(nowBatt ? "usb_lost" : "usb_back", "\"v\":" + String(v, 3));
    storageFlushNow();
    displayToast(nowBatt ? "On battery" : "USB power back", nowBatt ? C_ORANGE : C_GREEN);
  }
}

bool powerWantsShutdown() {
  if (!gPwr.onBattery) return false;
  return (gPwr.gaugeOk && gPwr.v < 3.50f) || millis() - gPwr.onBatterySinceMs > 15UL * 60 * 1000;
}

static void sleepNow() {
  gpio_hold_dis((gpio_num_t)PIN_LCD_BL);
  pinMode(PIN_LCD_BL, OUTPUT); digitalWrite(PIN_LCD_BL, LOW);
  gpio_hold_en((gpio_num_t)PIN_LCD_BL); gpio_deep_sleep_hold_en();
  esp_sleep_enable_timer_wakeup(60ULL * 1000000ULL);
  esp_deep_sleep_start();
}

void powerShutdown() {
  LOGI("PWR", "shutdown: on battery %lus, V %.3f -> sleep, wake every 60 s to check for USB",
       (millis() - gPwr.onBatterySinceMs) / 1000, gPwr.v);
  storageEvent("shutdown", "\"v\":" + String(gPwr.v, 3));
  storageFlushNow(); vTaskDelay(pdMS_TO_TICKS(2500));   // let the writer task finish
  rtcBattSleep = true; rtcV = gPwr.v; rtcSleeps = 0;
  sleepNow();
}

// Called first in setup(). While "battery sleeping", each timer wake reads the gauge only and sleeps again
// unless the voltage jumped (charger back) - then the normal boot continues.
void powerEarlyBootCheck() {
  gpio_hold_dis((gpio_num_t)PIN_LCD_BL); gpio_deep_sleep_hold_dis();
  if (!rtcBattSleep || esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_TIMER) { rtcBattSleep = false; return; }
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, I2C_FREQ_HZ);
  uint16_t a = 0, c = 0; bool ok = false;
  Wire.beginTransmission(ADDR_MAX17048); Wire.write(0x02);
  if (!Wire.endTransmission(false) && Wire.requestFrom((int)ADDR_MAX17048, 2) == 2) { a = Wire.read() << 8; a |= Wire.read();
    Wire.beginTransmission(ADDR_MAX17048); Wire.write(0x16);
    if (!Wire.endTransmission(false) && Wire.requestFrom((int)ADDR_MAX17048, 2) == 2) { c = Wire.read() << 8; c |= Wire.read(); ok = true; } }
  float v = a * 78.125e-6f, crate = (int16_t)c * 0.208f;
  rtcSleeps++;
  if (!ok || v > rtcV + 0.03f || crate > CR) { rtcBattSleep = false; Wire.end(); return; }   // USB is back (or gauge unreadable): boot
  rtcV = min(rtcV, v);
  if (v < 3.30f) esp_sleep_enable_timer_wakeup(600ULL * 1000000ULL); else esp_sleep_enable_timer_wakeup(60ULL * 1000000ULL);
  gpio_hold_en((gpio_num_t)PIN_LCD_BL); gpio_deep_sleep_hold_en();
  esp_deep_sleep_start();
}
