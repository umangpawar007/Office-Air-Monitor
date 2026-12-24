// I2C sensors (one task owns the bus): SEN69C, CO SEN0466, VEML7700, MAX17048 gauge (optional).
// Publishes gAir/gPwr, writes 1-minute averages to /log/air/YYYY-MM.csv and runs the power policy.
// Waveshare build: bus = GPIO21/16 shared with the camera SCCB (Wire is started in setup()); presence comes from the
// LD2410C radar (radar.cpp) only (VL53L0X removed 2026-10-19); battery voltage from the gauge or the board ADC (GPIO5).
#include "app.h"
#include <Wire.h>
#include <algorithm>
#include <SensirionI2cSen69c.h>
#include <DFRobot_MultiGasSensor.h>

static SensirionI2cSen69c sen;
static DFRobot_GAS_I2C* co = nullptr;
static bool senRunning = false;
static uint32_t senStartMs = 0;   // millis() when SEN69C measurement (re)started, for warm-up masks

// ---- tiny register helpers (VEML7700 little-endian, MAX17048 big-endian) ----
static bool rdLE(uint8_t a, uint8_t r, uint16_t& v) {
  Wire.beginTransmission(a); Wire.write(r); if (Wire.endTransmission(false)) return false;
  if (Wire.requestFrom((int)a, 2) != 2) return false; v = Wire.read(); v |= Wire.read() << 8; return true; }
static bool wrLE(uint8_t a, uint8_t r, uint16_t v) {
  Wire.beginTransmission(a); Wire.write(r); Wire.write(v & 0xFF); Wire.write(v >> 8); return Wire.endTransmission() == 0; }
static bool rdBE(uint8_t a, uint8_t r, uint16_t& v) {
  Wire.beginTransmission(a); Wire.write(r); if (Wire.endTransmission(false)) return false;
  if (Wire.requestFrom((int)a, 2) != 2) return false; v = Wire.read() << 8; v |= Wire.read(); return true; }
static bool wrBE(uint8_t a, uint8_t r, uint16_t v) {
  Wire.beginTransmission(a); Wire.write(r); Wire.write(v >> 8); Wire.write(v & 0xFF); return Wire.endTransmission() == 0; }
static bool present(uint8_t a) { Wire.beginTransmission(a); return Wire.endTransmission() == 0; }

// No Wire.end()/bus reset on this board: the camera driver is attached to the same I2C bus (GPIO21/16).
// A device that fails 10 reads in a row is dropped (no error spam) and re-probed every 60 s.
struct Dev { const char* name; uint32_t err = 0, run = 0; };
static Dev dSen{"SEN69C"}, dCo{"CO"}, dVeml{"VEML7700"}, dGauge{"MAX17048"};
static bool fail(Dev& d, bool& ok) {
  d.err++; d.run++; gHealth.i2cErr++;
  if (d.run >= 10 && ok) { ok = false; LOGI("I2C", "%s: 10 failed reads in a row -> marked missing (re-probe every 60 s)", d.name);
    storageEvent("i2c_lost", String("\"dev\":\"") + d.name + "\""); }
  return false;
}
static void good(Dev& d) { d.run = 0; }

static uint8_t coAddr = 0;
static void initDevices() {
  if (!gAir.senOk) {
    sen.begin(Wire, ADDR_SEN69C);
    gAir.senOk = present(ADDR_SEN69C) && sen.deviceReset() == 0;
    if (gAir.senOk) { delay(1200); senRunning = false; }
  }
  if (!gAir.coOk) {
    coAddr = 0; for (uint8_t a = 0x74; a <= 0x77 && !coAddr; a++) if (present(a)) coAddr = a;
    if (coAddr) { delete co; co = new DFRobot_GAS_I2C(&Wire, coAddr);
      gAir.coOk = co->begin(); if (gAir.coOk) { co->changeAcquireMode(co->PASSIVITY); delay(300); co->setTempCompensation(co->ON); } }
  }
  uint16_t id = 0;
  if (!gAir.vemlOk) gAir.vemlOk = present(ADDR_VEML7700) && wrLE(ADDR_VEML7700, 0x00, 0x0000) && rdLE(ADDR_VEML7700, 0x07, id) && (id & 0xFF) == 0x81;
  uint16_t ver = 0;
  if (!gPwr.gaugeOk) { gPwr.gaugeOk = present(ADDR_MAX17048) && rdBE(ADDR_MAX17048, 0x08, ver); if (gPwr.gaugeOk) wrBE(ADDR_MAX17048, 0x0A, 0x0000); }
  dSen.run = dCo.run = dVeml.run = dGauge.run = 0;
  LOGI("I2C", "SEN69C %d | CO %d @0x%02X | VEML %d | gauge %d (battery voltage from %s)",
       gAir.senOk, gAir.coOk, coAddr, gAir.vemlOk, gPwr.gaugeOk, gPwr.gaugeOk ? "gauge" : "board ADC");
  storageEvent("i2c_init", "\"sen\":" + String(gAir.senOk) + ",\"co\":" + String(gAir.coOk) + ",\"veml\":" + String(gAir.vemlOk) + ",\"gauge\":" + String(gPwr.gaugeOk));
}

String sensorsErrJson() {
  return "{\"sen\":" + String(dSen.err) + ",\"co\":" + String(dCo.err) + ",\"veml\":" + String(dVeml.err) + ",\"gauge\":" + String(dGauge.err) + "}";
}

static float valid(float v, float bad) { return (isnan(v) || v >= bad) ? NAN : v; }
static const uint32_t SEN_WARM_CO2_MS = 30000, SEN_WARM_VOC_MS = 90000, SEN_WARM_HCHO_MS = 30UL * 60 * 1000;

struct Avg { double s[13] = {0}; int n[13] = {0}; void add(int i, float v) { if (!isnan(v)) { s[i] += v; n[i]++; } }
  float get(int i) const { return n[i] ? s[i] / n[i] : NAN; } };

void sensorsTask(void*) {
  analogSetPinAttenuation(PIN_BAT_ADC, ADC_11db);
  for (int i = 0; i < 200 && !gCamInitDone; i++) vTaskDelay(pdMS_TO_TICKS(50));   // camera probe holds the bus at boot
  initDevices();
  storageLine("/log/air/columns.txt", "t_utc,pm1,pm2_5,pm4,pm10,rh,t_c,voc_idx,nox_idx,hcho_ppb,co2_ppm,co_ppm,lux,radar_cm_min,present_s,batt_v");
  float luxHist[5] = {NAN, NAN, NAN, NAN, NAN}; int luxI = 0;
  uint32_t tSen = 0, tCo = 0, t1s = 0, tMin = millis(), tProbe = millis(), presentSecMin = 0; int radarMinCm = 99999;
  Avg avg;
  for (;;) {
    uint32_t now = millis();
    if (now - t1s >= 1000) {
      t1s = now;
      AirState a; { Lock l(gStateLock); a = gAir; }
      if (a.present) presentSecMin++;
      if (a.radarOk && a.radarCm >= 0) radarMinCm = min(radarMinCm, a.radarCm);
      // light (median of last 5 s removes the occasional outlier seen in Phase 1)
      uint16_t raw;
      if (gAir.vemlOk) {
        if (rdLE(ADDR_VEML7700, 0x04, raw)) { good(dVeml); luxHist[luxI++ % 5] = raw * 0.0576f; } else fail(dVeml, gAir.vemlOk);
        float s[5]; int n = 0; for (float v : luxHist) if (!isnan(v)) s[n++] = v;
        std::sort(s, s + n);
        if (n) { Lock l(gStateLock); gAir.lux = s[n / 2]; gAir.luxMs = now; avg.add(11, gAir.lux); }
      }
      // gauge (if fitted) or board ADC -> power policy
      uint16_t ga, gb, gc; bool g = false;
      if (gPwr.gaugeOk) { g = rdBE(ADDR_MAX17048, 0x02, ga) && rdBE(ADDR_MAX17048, 0x04, gb) && rdBE(ADDR_MAX17048, 0x16, gc); if (g) good(dGauge); else fail(dGauge, gPwr.gaugeOk); }
      if (g) { powerUpdate(true, ga * 78.125e-6f, gb / 256.0f, (int16_t)gc * 0.208f); avg.add(12, ga * 78.125e-6f); }
      else {                                           // board divider: VBAT/3 on GPIO5, 16-sample average
        uint32_t mv = 0; for (int i = 0; i < 16; i++) mv += analogReadMilliVolts(PIN_BAT_ADC);
        float vb = mv / 16.0f / 1000.0f * BAT_ADC_RATIO;
        bool okv = vb > 2.5f && vb < 4.5f;              // no battery connected -> charger output floats; ignore
        { Lock l(gStateLock); gPwr.adc = okv; }
        powerUpdate(okv, okv ? vb : NAN, NAN, NAN); if (okv) avg.add(12, vb);
      }
    }
    // SEN69C: stopped on battery (fan + heater are the biggest load), restarted on USB
    if (gAir.senOk) {
      if (gPwr.onBattery && senRunning) { sen.stopMeasurement(); senRunning = false; LOGI("PWR", "SEN69C stopped (on battery)"); }
      if (!gPwr.onBattery && !senRunning) { senRunning = sen.startContinuousMeasurement() == 0; if (senRunning) { senStartMs = millis(); LOGI("I2C", "SEN69C measuring"); } }
    }
    if (gAir.senOk && senRunning && now - tSen >= 2000) {
      tSen = now;
      float pm1, pm25, pm4, pm10, rh, tc, voc, nox, hcho; int16_t co2;
      int16_t e = sen.readMeasuredValues(pm1, pm25, pm4, pm10, rh, tc, voc, nox, hcho, co2);
      if (e == 0) {
        good(dSen);
        Lock l(gStateLock);
        // Unknown sentinels -> NaN ("--" on screen). The library has already scaled them: T 0x7FFF/200 = 163.8 C,
        // RH 0x7FFF/100 = 327.7 %, PM 0xFFFF/10 = 6553.5, HCHO 0xFFFF/10 = 6553.5 (0.5.2: T/RH were getting through).
        // Warm-up masks (from HA history 2026-10-22..29, every boot): CO2 jumps for ~20 s; VOC index is 0/1 for ~1 min;
        // NOx index reads 0 until ready (valid range 1..500); HCHO starts at ~3 ppb and climbs for 30-60 min.
        uint32_t up = millis() - senStartMs;
        gAir.pm1 = valid(pm1, 6553); gAir.pm25 = valid(pm25, 6553); gAir.pm4 = valid(pm4, 6553); gAir.pm10 = valid(pm10, 6553);
        gAir.rh = (isnan(rh) || rh < 0 || rh > 100) ? NAN : rh; gAir.tC = (isnan(tc) || tc < -40 || tc > 100) ? NAN : tc;
        gAir.voc = (up < SEN_WARM_VOC_MS || isnan(voc) || voc < 1 || voc > 500) ? NAN : voc;
        gAir.nox = (isnan(nox) || nox < 1 || nox > 500) ? NAN : nox;
        gAir.hcho = up < SEN_WARM_HCHO_MS ? NAN : valid(hcho, 6553);
        gAir.co2 = (up < SEN_WARM_CO2_MS || co2 <= 0 || co2 >= 32767) ? NAN : co2;
        gAir.senMs = now;
        avg.add(0, gAir.pm1); avg.add(1, gAir.pm25); avg.add(2, gAir.pm4); avg.add(3, gAir.pm10); avg.add(4, gAir.rh); avg.add(5, gAir.tC);
        avg.add(6, gAir.voc); avg.add(7, gAir.nox); avg.add(8, gAir.hcho); avg.add(9, gAir.co2);
      } else { if (dSen.err < 20 || dSen.err % 50 == 0) LOGI("I2C", "SEN69C read error %d (total %lu)", e, dSen.err + 1); fail(dSen, gAir.senOk); if (!gAir.senOk) senRunning = false; }
    }
    if (gAir.coOk && now - tCo >= 5000) {
      tCo = now; float v = co->readGasConcentrationPPM();
      if (v >= 0 && v < 1000) { good(dCo); Lock l(gStateLock); gAir.coPpm = v; gAir.coMs = now; avg.add(10, v); } else fail(dCo, gAir.coOk);
    }
    if (now - tProbe >= 60000) { tProbe = now; if (!gAir.senOk || !gAir.coOk || !gAir.vemlOk) initDevices(); }
    // 1-minute averages
    if (now - tMin >= 60000) {
      tMin = now;
      if (clockValid()) {
        char b[200]; int n = snprintf(b, sizeof b, "%lu", (unsigned long)nowUtc());
        for (int i = 0; i < 13; i++) { float v = avg.get(i); n += isnan(v) ? snprintf(b + n, sizeof b - n, ",") : snprintf(b + n, sizeof b - n, ",%.2f", v);
          if (i == 11) n += snprintf(b + n, sizeof b - n, ",%d,%lu", radarMinCm == 99999 ? -1 : radarMinCm, (unsigned long)presentSecMin); }
        storageLine(("/log/air/" + fmtLocal(nowUtc(), "%Y-%m") + ".csv").c_str(), b);
      }
      avg = Avg(); radarMinCm = 99999; presentSecMin = 0;
    }
    if (powerWantsShutdown()) powerShutdown();
    vTaskDelay(pdMS_TO_TICKS(50));
  }
}
