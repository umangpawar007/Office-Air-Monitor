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

// Battery % without a gauge: typical single-cell LiPo resting-voltage curve (light load). It is an estimate:
// +-10 % at rest, and it reads high while the charger is pushing current (on USB), so HA shows it as "estimated".
static float ocvPct(float v) {
  static const float V[] = {3.27f, 3.61f, 3.69f, 3.71f, 3.73f, 3.75f, 3.77f, 3.79f, 3.80f, 3.82f, 3.84f, 3.85f, 3.87f, 3.91f, 3.95f, 3.98f, 4.02f, 4.08f, 4.11f, 4.15f, 4.20f};
  if (isnan(v)) return NAN;
  if (v <= V[0]) return 0; if (v >= V[20]) return 100;
  for (int i = 1; i <= 20; i++) if (v < V[i]) return (i - 1) * 5 + 5 * (v - V[i - 1]) / (V[i] - V[i - 1]);
  return 100;
}

// USB presence, best evidence first:
//  1. USB host frames (HWCDC::isPlugged) -> a computer is powering us: definitely on USB.
//  2. MAX17048 gauge (if fitted): voltage step + charge rate (Phase 1 step 6, same-second detection).
//  3. Board ADC (VBAT/3, +-20 mV noise): only a large, sustained drop (100 mV for 5 s) counts, so charger
//     top-up cycles and ADC noise never flip the state (2026-10-19: the 40 mV threshold gave false "on battery").
void powerUpdate(bool ok, float v, float soc, float crate) {
  bool host = HWCDC::isPlugged();
  bool adc = isnan(soc);
  {
    Lock l(gStateLock); gPwr.usbHost = host;
    if (ok) {
      gPwr.v = v; gPwr.soc = soc; gPwr.crate = crate;
      float p = adc ? ocvPct(v) : constrain(soc, 0.0f, 100.0f);
      gPwr.pct = (isnan(gPwr.pct) || !adc) ? p : gPwr.pct + 0.05f * (p - gPwr.pct);   // ~20 s smoothing of ADC noise
    } else gPwr.pct = NAN;                            // no battery / unreadable
  }
  int r = 0;
  static int persist = 0;
  if (ok) {
    float mx = -1, mn = 9; for (int i = 0; i < winN; i++) { mx = max(mx, win[i]); mn = min(mn, win[i]); }
    win[winI] = v; winI = (winI + 1) % 30; if (winN < 30) winN++;
    if (winN >= 5 && millis() >= hold) {
      float dv = adc ? 0.100f : DV;
      bool lost = !gPwr.onBattery && (v < mx - dv || (!adc && crate < -CR && v < mx - 0.015f));
      bool back = gPwr.onBattery && (v > mn + (adc ? 0.060f : DV) || (!adc && crate > CR && v > mn + 0.015f));
      if (lost || back) persist++; else persist = 0;
      if (persist >= (adc ? 5 : 1)) { r = lost ? -1 : +1; persist = 0; }
    }
  }
  if (host && gPwr.onBattery) r = +1;                 // a USB host is talking to us: we are on USB power
  if (host && r < 0) r = 0;
  if (!r) return;
  winN = 0; winI = 0; hold = millis() + 10000;
  bool nowBatt;
  { Lock l(gStateLock); gPwr.onBattery = r < 0; gPwr.onBatterySinceMs = millis(); nowBatt = gPwr.onBattery; }
  LOGI("PWR", "%s (V %.3f via %s%s)", nowBatt ? "USB lost -> on battery" : "USB power back", v, adc ? "board ADC" : "gauge", host ? ", USB host present" : "");
  storageEvent(nowBatt ? "usb_lost" : "usb_back", "\"v\":" + String(v, 3));
  storageFlushNow();
  displayToast(nowBatt ? "On battery" : "USB power back", nowBatt ? C_ORANGE : C_GREEN);
}

bool powerWantsShutdown() {
  if (!gPwr.onBattery) return false;
  return ((gPwr.gaugeOk || gPwr.adc) && gPwr.v < 3.50f) || millis() - gPwr.onBatterySinceMs > 15UL * 60 * 1000;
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
  if (!ok) {                                         // no gauge: board divider on GPIO5 (VBAT / 3)
    uint32_t mv = 0; for (int i = 0; i < 16; i++) mv += analogReadMilliVolts(PIN_BAT_ADC);
    v = mv / 16.0f / 1000.0f * BAT_ADC_RATIO; crate = 0; ok = v > 2.5f && v < 4.5f;
  }
  rtcSleeps++;
  Wire.end();
  if (!ok || v > rtcV + 0.03f || crate > CR) { rtcBattSleep = false; return; }   // USB is back (or unreadable): boot
  rtcV = min(rtcV, v);
  if (v < 3.30f) esp_sleep_enable_timer_wakeup(600ULL * 1000000ULL); else esp_sleep_enable_timer_wakeup(60ULL * 1000000ULL);
  gpio_hold_en((gpio_num_t)PIN_LCD_BL); gpio_deep_sleep_hold_en();
  esp_deep_sleep_start();
}
