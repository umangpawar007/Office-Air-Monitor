// I2C sensors (one task owns the bus): SEN69C, CO SEN0466, VL53L0X, VEML7700, MAX17048 gauge.
// Publishes gAir/gPwr, writes 1-minute averages to /log/air/YYYY-MM.csv and runs the power policy.
#include "app.h"
#include <Wire.h>
#include <SensirionI2cSen69c.h>
#include <DFRobot_MultiGasSensor.h>
#include <VL53L0X.h>

static SensirionI2cSen69c sen;
static DFRobot_GAS_I2C* co = nullptr;
static VL53L0X tof;
static bool senRunning = false;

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
static bool present(uint8_t a) { uint8_t b; Wire.beginTransmission(a); Wire.write(0); if (Wire.endTransmission(false)) return false; return Wire.requestFrom((int)a, 1) == 1 && ((b = Wire.read()), true); }

static void busRecover() {   // free a stuck bus: 9 clocks + STOP, then restart Wire
  Wire.end(); pinMode(PIN_I2C_SDA, INPUT_PULLUP); pinMode(PIN_I2C_SCL, OUTPUT_OPEN_DRAIN);
  for (int i = 0; i < 9; i++) { digitalWrite(PIN_I2C_SCL, LOW); delayMicroseconds(10); digitalWrite(PIN_I2C_SCL, HIGH); delayMicroseconds(10); }
  pinMode(PIN_I2C_SDA, OUTPUT_OPEN_DRAIN); digitalWrite(PIN_I2C_SDA, LOW); delayMicroseconds(10); digitalWrite(PIN_I2C_SDA, HIGH);
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, I2C_FREQ_HZ); Wire.setTimeOut(50);
}

static void initDevices() {
  sen.begin(Wire, ADDR_SEN69C);
  gAir.senOk = sen.deviceReset() == 0; delay(1200);
  if (gAir.senOk && !gPwr.onBattery) senRunning = sen.startContinuousMeasurement() == 0;
  uint8_t coAddr = 0; for (uint8_t a = 0x74; a <= 0x77 && !coAddr; a++) if (present(a)) coAddr = a;
  if (coAddr) { delete co; co = new DFRobot_GAS_I2C(&Wire, coAddr);
    gAir.coOk = co->begin(); if (gAir.coOk) { co->changeAcquireMode(co->PASSIVITY); delay(300); co->setTempCompensation(co->ON); } }
  tof.setBus(&Wire); tof.setTimeout(200);
  gAir.tofOk = tof.init(); if (gAir.tofOk) { tof.setMeasurementTimingBudget(33000); tof.startContinuous(100); }
  uint16_t id = 0; gAir.vemlOk = wrLE(ADDR_VEML7700, 0x00, 0x0000) && rdLE(ADDR_VEML7700, 0x07, id) && (id & 0xFF) == 0x81;
  uint16_t ver = 0; gPwr.gaugeOk = rdBE(ADDR_MAX17048, 0x08, ver);
  if (gPwr.gaugeOk) wrBE(ADDR_MAX17048, 0x0A, 0x0000);   // never hibernate: VCELL/CRATE update continuously
  LOGI("I2C", "SEN69C %d (measuring %d) | CO %d @0x%02X | ToF %d | VEML %d | gauge %d ver 0x%04X",
       gAir.senOk, senRunning, gAir.coOk, coAddr, gAir.tofOk, gAir.vemlOk, gPwr.gaugeOk, ver);
  storageEvent("i2c_init", "\"sen\":" + String(gAir.senOk) + ",\"co\":" + String(gAir.coOk) + ",\"tof\":" + String(gAir.tofOk) +
               ",\"veml\":" + String(gAir.vemlOk) + ",\"gauge\":" + String(gPwr.gaugeOk));
}

static float valid(float v, float bad) { return (isnan(v) || v >= bad) ? NAN : v; }

struct Avg { double s[13] = {0}; int n[13] = {0}; void add(int i, float v) { if (!isnan(v)) { s[i] += v; n[i]++; } }
  float get(int i) const { return n[i] ? s[i] / n[i] : NAN; } };

void sensorsTask(void*) {
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, I2C_FREQ_HZ); Wire.setTimeOut(50);
  initDevices();
  storageLine("/log/air/columns.txt", "t_utc,pm1,pm2_5,pm4,pm10,rh,t_c,voc_idx,nox_idx,hcho_ppb,co2_ppm,co_ppm,lux,tof_mm_min,present_s,batt_v");
  float luxHist[5] = {NAN, NAN, NAN, NAN, NAN}; int luxI = 0;
  uint32_t tSen = 0, tCo = 0, t1s = 0, tMin = millis(), presentSecMin = 0; int tofMinMm = 99999; int errRun = 0;
  Avg avg;
  for (;;) {
    uint32_t now = millis();
    int errs = 0;
    if (now - t1s >= 1000) {
      t1s = now;
      // ToF + presence
      if (gAir.tofOk) {
        int mm = tof.readRangeContinuousMillimeters();
        if (tof.timeoutOccurred() || mm >= 8190) { if (tof.timeoutOccurred()) errs++; mm = -1; }
        bool p = mm > 30 && mm < gSet.presenceMm;
        { Lock l(gStateLock);
          gAir.tofMm = mm; gAir.tofMs = now;
          if (p && !gAir.present) gAir.presentSinceMs = now;
          gAir.present = p; if (p) gAir.lastPresentMs = now; }
        if (mm > 0) tofMinMm = min(tofMinMm, mm);
        if (p) presentSecMin++;
      }
      // light (median of last 5 s removes the occasional outlier seen in Phase 1)
      uint16_t raw;
      if (gAir.vemlOk) {
        if (rdLE(ADDR_VEML7700, 0x04, raw)) { luxHist[luxI++ % 5] = raw * 0.0576f; } else errs++;
        float s[5]; int n = 0; for (float v : luxHist) if (!isnan(v)) s[n++] = v;
        std::sort(s, s + n);
        if (n) { Lock l(gStateLock); gAir.lux = s[n / 2]; gAir.luxMs = now; avg.add(11, gAir.lux); }
      }
      // gauge + power policy
      uint16_t a, b, c; bool g = gPwr.gaugeOk && rdBE(ADDR_MAX17048, 0x02, a) && rdBE(ADDR_MAX17048, 0x04, b) && rdBE(ADDR_MAX17048, 0x16, c);
      if (gPwr.gaugeOk && !g) errs++;
      powerUpdate(g, g ? a * 78.125e-6f : NAN, g ? b / 256.0f : NAN, g ? (int16_t)c * 0.208f : NAN);
      if (g) avg.add(12, a * 78.125e-6f);
    }
    // SEN69C: stopped on battery (fan + heater are the biggest load), restarted on USB
    if (gAir.senOk) {
      if (gPwr.onBattery && senRunning) { sen.stopMeasurement(); senRunning = false; LOGI("PWR", "SEN69C stopped (on battery)"); }
      if (!gPwr.onBattery && !senRunning) { senRunning = sen.startContinuousMeasurement() == 0; }
    }
    if (senRunning && now - tSen >= 2000) {
      tSen = now;
      float pm1, pm25, pm4, pm10, rh, tc, voc, nox, hcho; int16_t co2;
      if (sen.readMeasuredValues(pm1, pm25, pm4, pm10, rh, tc, voc, nox, hcho, co2) == 0) {
        Lock l(gStateLock);
        // warm-up / unknown sentinels -> NaN ("--" on screen)
        gAir.pm1 = valid(pm1, 6553); gAir.pm25 = valid(pm25, 6553); gAir.pm4 = valid(pm4, 6553); gAir.pm10 = valid(pm10, 6553);
        gAir.rh = valid(rh, 3276); gAir.tC = valid(tc, 3276); gAir.voc = valid(voc, 3276); gAir.nox = valid(nox, 3276);
        gAir.hcho = valid(hcho, 6553); gAir.co2 = (co2 <= 0 || co2 >= 32767) ? NAN : co2; gAir.senMs = now;
        avg.add(0, gAir.pm1); avg.add(1, gAir.pm25); avg.add(2, gAir.pm4); avg.add(3, gAir.pm10); avg.add(4, gAir.rh); avg.add(5, gAir.tC);
        avg.add(6, gAir.voc); avg.add(7, gAir.nox); avg.add(8, gAir.hcho); avg.add(9, gAir.co2);
      } else errs++;
    }
    if (gAir.coOk && now - tCo >= 5000) {
      tCo = now; float v = co->readGasConcentrationPPM();
      if (v >= 0 && v < 1000) { Lock l(gStateLock); gAir.coPpm = v; gAir.coMs = now; avg.add(10, v); } else errs++;
    }
    if (errs) { gHealth.i2cErr += errs; errRun++; } else errRun = 0;
    if (errRun >= 10) { LOGI("I2C", "persistent errors -> bus recovery + re-init"); storageEvent("i2c_recover", "");
      busRecover(); initDevices(); errRun = 0; }
    // 1-minute averages
    if (now - tMin >= 60000) {
      tMin = now;
      if (clockValid()) {
        char b[200]; int n = snprintf(b, sizeof b, "%lu", (unsigned long)nowUtc());
        for (int i = 0; i < 13; i++) { float v = avg.get(i); n += isnan(v) ? snprintf(b + n, sizeof b - n, ",") : snprintf(b + n, sizeof b - n, ",%.2f", v);
          if (i == 11) n += snprintf(b + n, sizeof b - n, ",%d,%lu", tofMinMm == 99999 ? -1 : tofMinMm, (unsigned long)presentSecMin); }
        storageLine(("/log/air/" + fmtLocal(nowUtc(), "%Y-%m") + ".csv").c_str(), b);
      }
      avg = Avg(); tofMinMm = 99999; presentSecMin = 0;
    }
    if (powerWantsShutdown()) { if (gAir.tofOk) tof.stopContinuous(); powerShutdown(); }
    vTaskDelay(pdMS_TO_TICKS(50));
  }
}
