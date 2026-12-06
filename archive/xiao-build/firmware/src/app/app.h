// Office Air Monitor - device application (Phase 2 integrated bench firmware).
// Shared types, global state and module entry points. One header keeps the module wiring visible in one place.
#pragma once
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/queue.h>
#include <FS.h>
#include "pins.h"

#define OAM_FW_VERSION "0.2.0"
#ifndef OAM_ENCODER
#define OAM_ENCODER 0          // 1 after the Sense JP1/JP2 cut + encoder wiring (Phase 1 step 4, deferred)
#endif

// ---------- logging (serial only; SD event log via storageEvent) ----------
#define LOGI(tag, fmt, ...) Serial.printf("[%s] " fmt "\n", tag, ##__VA_ARGS__)

// ---------- RGB565 colours used outside display.cpp ----------
enum : uint16_t { C_WHITE = 0xFFFF, C_GREEN = 0x07E0, C_CYAN = 0x07FF, C_YELLOW = 0xFFE0, C_ORANGE = 0xFD20, C_RED = 0xF800, C_GREY = 0x8410 };

// ---------- locks ----------
extern SemaphoreHandle_t gSpiLock;    // LCD + SD share SPI2
extern SemaphoreHandle_t gStateLock;  // guards the shared state structs below
struct Lock {                          // RAII helper
  SemaphoreHandle_t m; explicit Lock(SemaphoreHandle_t x) : m(x) { xSemaphoreTakeRecursive(m, portMAX_DELAY); }
  ~Lock() { xSemaphoreGiveRecursive(m); }
};

// ---------- settings (NVS "oam_set"; HA two-way sync comes in Phase 3) ----------
struct Settings {
  uint8_t brightness = 60;       // % when auto is off, and the upper limit when auto is on
  bool autoBrightness = true;
  bool dimWhenAway = true;
  bool afterHoursCam = true;
  bool tempF = true;
  uint16_t officeStartMin = 8 * 60, officeEndMin = 19 * 60;
  uint8_t officeDays = 0x3E;     // bit0 = Sunday ... bit6 = Saturday; default Mon-Fri
  uint16_t presenceMm = 900;     // ToF: closer than this = someone at the desk (tuned at the desk later)
  uint8_t weeklyTargetH = 40;
};
extern Settings gSet;

// ---------- live state ----------
struct AirState {
  float pm1 = NAN, pm25 = NAN, pm4 = NAN, pm10 = NAN, rh = NAN, tC = NAN, voc = NAN, nox = NAN, hcho = NAN, co2 = NAN;
  float coPpm = NAN, lux = NAN;
  int tofMm = -1; bool present = false; uint32_t presentSinceMs = 0, lastPresentMs = 0;
  uint32_t senMs = 0, coMs = 0, luxMs = 0, tofMs = 0;   // millis() of the last good reading
  bool senOk = false, coOk = false, tofOk = false, vemlOk = false;
};
struct PowerState {
  bool gaugeOk = false; float v = NAN, soc = NAN, crate = NAN;
  bool onBattery = false; uint32_t onBatterySinceMs = 0;
};
struct NetState {
  bool wifi = false; int rssi = 0; String ssid;
  bool clockValid = false;
  uint8_t ha = 0;               // 0 off/no token, 1 connecting, 2 authenticated, 3 token rejected, 4 error
  String haVersion; uint32_t haRttMs = 0; uint32_t haConnects = 0, haDrops = 0;
};
struct AttTotals {
  bool in = false; uint32_t inSince = 0;               // UTC
  uint32_t todaySec = 0, weekSec = 0, breaksSec = 0; int32_t leftSec = 0;
  uint32_t firstInToday = 0; bool pendingClock = false;
};
struct Health {
  uint32_t inputLatMaxUs = 0, inputPresses = 0, i2cErr = 0, sdErr = 0, photos = 0, photoFail = 0;
  uint32_t lastPhotoMs = 0, lastPhotoBytes = 0, lastAfMs = 0; bool lastAfOk = false;
  bool sdOk = false; uint64_t sdFreeMB = 0, sdTotalMB = 0; bool camOk = false;
};
extern AirState gAir; extern PowerState gPwr; extern NetState gNet; extern AttTotals gAtt; extern Health gHealth;

// ---------- module entry points ----------
// cfg.cpp
void cfgBegin();                                  // load settings + secrets from NVS
bool cfgProvisionFromFile(fs::FS& fs, const char* path);  // oam_config.json -> NVS, then delete the file
void cfgSave();
int cfgWifiCount(); bool cfgWifi(int i, String& ssid, String& pass);
String cfgHaHost(); String cfgHaToken();
// clock.cpp
void clockBegin(); bool clockValid(); uint32_t nowUtc();
bool officeHoursNow(); String fmtLocal(uint32_t utc, const char* fmt);
uint32_t localMidnight(uint32_t utc); uint32_t localWeekStart(uint32_t utc);
// storage.cpp
void storageBegin();                              // mounts SD (call after the LCD is initialised)
void storageTask(void*);
void storageLine(const char* path, const String& line);   // queued append (buffered, flushed every 60 s / on events)
void storageEvent(const char* kind, const String& json);   // /log/events.jsonl
bool storageWriteFile(const char* path, const uint8_t* data, size_t len);  // direct (chunked, releases SPI between chunks)
void storageFlushNow();
bool sdMkdir(const String& dir);           // caller holds gSpiLock
// sensors.cpp (owns the I2C bus, also runs the power policy)
void sensorsTask(void*);
// attendance.cpp
void attBegin(); void attPress(bool in, uint32_t pressMs); void attTick();
// input.cpp
void inputTask(void*);
// display.cpp
void displayBegin(); void displayTask(void*); void displayToast(const String& msg, uint16_t color);
extern TaskHandle_t gDisplayTask;
// camera.cpp
void cameraTask(void*); void cameraSnapshot();
// net.cpp
void netTask(void*);
// power.cpp
void powerEarlyBootCheck();                       // battery deep-sleep wake handling (before anything else)
void powerUpdate(bool gaugeOk, float v, float soc, float crate);  // called once a second by sensorsTask
bool powerWantsShutdown();
void powerShutdown();
// health.cpp
void healthTask(void*);
