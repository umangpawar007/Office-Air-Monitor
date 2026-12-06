// Phase 1 hardware test - step 2: I2C sensors on D4/D5 @100 kHz.
// SEN69C (0x6B), DFRobot SEN0466 CO (0x74-0x77), VL53L0X (0x29), VEML7700 (0x10).
// Prints a header once, then one data line every 5 s. Header is repeated every 60 s.
#include <Arduino.h>
#include <Wire.h>
#include <SensirionI2cSen69c.h>
#include <DFRobot_MultiGasSensor.h>
#include <VL53L0X.h>
#include "pins.h"

static SensirionI2cSen69c sen;
static DFRobot_GAS_I2C* co = nullptr;
static VL53L0X tof;
// Minimal VEML7700 driver (Vishay datasheet): gain x1, IT 100 ms -> 0.0576 lux/count (above ~1000 lux apply correction later)
static bool vemlWrite(uint16_t reg, uint16_t v) { Wire.beginTransmission(ADDR_VEML7700); Wire.write((uint8_t)reg); Wire.write(v & 0xFF); Wire.write(v >> 8); return Wire.endTransmission() == 0; }
static int32_t vemlRead(uint8_t reg) { Wire.beginTransmission(ADDR_VEML7700); Wire.write(reg); if (Wire.endTransmission(false) != 0) return -1;
  if (Wire.requestFrom((int)ADDR_VEML7700, 2) != 2) return -1; uint16_t lo = Wire.read(); uint16_t hi = Wire.read(); return (int32_t)(lo | (hi << 8)); }
static bool okSen = false, okCo = false, okTof = false, okVeml = false;
static uint8_t coAddr = 0;
static String header;
static uint32_t tStart;

static void hdr(const char* fmt, ...) {
  char b[200]; va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
  header += b; Serial.print(b);
}

static bool present(uint8_t a) { Wire.beginTransmission(a); return Wire.endTransmission() == 0; }

void setup() {
  Serial.begin(115200);
  uint32_t t = millis(); while (!Serial && millis() - t < 4000) delay(10);
  delay(500);
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, I2C_FREQ_HZ);
  hdr("\n=== Office Air Monitor - hwtest step 2 (I2C sensors) ===\n[I2C] scan @%lu Hz:", (unsigned long)I2C_FREQ_HZ);
  for (uint8_t a = 1; a < 127; a++) if (present(a)) { hdr(" 0x%02X", a); if (a >= 0x74 && a <= 0x77) coAddr = a; }
  hdr("\n");

  // SEN69C
  sen.begin(Wire, ADDR_SEN69C);
  int16_t e = sen.deviceReset(); delay(1200);
  char sn[32] = {0}; uint8_t fwMaj = 0, fwMin = 0;
  int16_t e2 = sen.getSerialNumber((int8_t*)sn, sizeof sn);
  sen.getVersion(fwMaj, fwMin);
  int16_t e3 = sen.startContinuousMeasurement();
  okSen = (e == 0 && e3 == 0);
  hdr("[SEN69C] %s reset=%d serial_err=%d serial=%s fw=%u.%u start=%d\n", okSen ? "PASS" : "FAIL", e, e2, sn, fwMaj, fwMin, e3);

  // CO (DFRobot SEN0466)
  if (coAddr) {
    co = new DFRobot_GAS_I2C(&Wire, coAddr);
    okCo = co->begin();
    if (okCo) { co->changeAcquireMode(co->PASSIVITY); delay(500); co->setTempCompensation(co->ON); }
    hdr("[CO] %s addr=0x%02X type=%s\n", okCo ? "PASS" : "FAIL begin", coAddr, okCo ? co->queryGasType().c_str() : "-");
  } else hdr("[CO] FAIL not found at 0x74-0x77 (check SEL switch = I2C, wiring)\n");

  // VL53L0X
  tof.setBus(&Wire); tof.setTimeout(500);
  okTof = tof.init();
  if (okTof) { tof.setMeasurementTimingBudget(33000); tof.startContinuous(100); }
  hdr("[TOF] %s VL53L0X init\n", okTof ? "PASS" : "FAIL");

  // VEML7700
  okVeml = vemlWrite(0x00, 0x0000);  // ALS_CONF: gain x1, IT 100 ms, power on
  delay(150);
  int32_t id = vemlRead(0x07);
  hdr("[VEML] %s VEML7700 conf write, ID reg=0x%04lX (expect low byte 0x81)\n", (okVeml && (id & 0xFF) == 0x81) ? "PASS" : "FAIL", (long)id);

  hdr("[DATA] columns: t_s | PM1 PM2.5 PM4 PM10 ug/m3 | RH%% T_C | VOCi NOxi | HCHO_ppb CO2_ppm | sen_status | CO_ppm CO_boardT | ToF_mm | lux\n");
  tStart = millis();
}

void loop() {
  static uint32_t lastData = 0, lastHdr = 0;
  if (millis() - lastHdr > 60000) { lastHdr = millis(); Serial.print("\n----- hwtest step 2 header (repeats) -----"); Serial.print(header); }
  if (millis() - lastData < 5000) { delay(20); return; }
  lastData = millis();

  float pm1 = NAN, pm25 = NAN, pm4 = NAN, pm10 = NAN, rh = NAN, tc = NAN, voc = NAN, nox = NAN, hcho = NAN; int16_t co2 = -1;
  int16_t es = okSen ? sen.readMeasuredValues(pm1, pm25, pm4, pm10, rh, tc, voc, nox, hcho, co2) : -1;
  uint32_t stat = 0;
  if (okSen) { SEN69CDeviceStatus ds; if (sen.readDeviceStatus(ds) == 0) stat = ds.value; }
  float coPpm = NAN, coT = NAN;
  if (okCo) { coPpm = co->readGasConcentrationPPM(); coT = co->readTempC(); }
  int mm = okTof ? tof.readRangeContinuousMillimeters() : -1;
  if (okTof && tof.timeoutOccurred()) mm = -2;
  int32_t raw = okVeml ? vemlRead(0x04) : -1; float lux = raw >= 0 ? raw * 0.0576f : NAN;
  Serial.printf("[DATA] %5lu | %.1f %.1f %.1f %.1f | %.1f %.2f | %.0f %.0f | %.0f %d | 0x%08lX e=%d | %.0f %.1f | %d | %.1f\n",
                (unsigned long)((millis() - tStart) / 1000), pm1, pm25, pm4, pm10, rh, tc, voc, nox, hcho, co2,
                (unsigned long)stat, es, coPpm, coT, mm, lux);
}
