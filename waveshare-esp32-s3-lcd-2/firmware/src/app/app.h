// Office Air Monitor - device application (Phase 2 integrated bench firmware) - Waveshare ESP32-S3-LCD-2 build.
// Shared types, global state and module entry points. One header keeps the module wiring visible in one place.
#pragma once
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/queue.h>
#include <FS.h>
#include "pins.h"

#define OAM_FW_VERSION "0.6.1-ws"

// ---------- logging (serial only; SD event log via storageEvent) ----------
// Every line also goes to HA (sensor "Device log", v0.4.2) because USB is no longer connected; the periodic RADAR line
// is serial-only. logPop() is used by the net task.
void oamLog(const char* tag, const char* fmt, ...) __attribute__((format(printf, 2, 3)));
bool logPop(String& line);
#define LOGI(tag, fmt, ...) oamLog(tag, fmt, ##__VA_ARGS__)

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
  uint16_t presenceMm = 1500;    // radar: target closer than this = someone at the desk (tuned at the desk later)
  uint8_t weeklyTargetH = 40;
  bool swapKeys = false;         // v0.5.0: false = GPIO18 key is CLOCK IN/OUT and GPIO43 key is SELECT; true = the other way round
};
extern Settings gSet;

// ---------- live state ----------
struct AirState {
  float pm1 = NAN, pm25 = NAN, pm4 = NAN, pm10 = NAN, rh = NAN, tC = NAN, voc = NAN, nox = NAN, hcho = NAN, co2 = NAN;
  float coPpm = NAN, lux = NAN;
  bool present = false; uint32_t presentSinceMs = 0, lastPresentMs = 0;
  bool radarOk = false; uint8_t radarState = 0; int radarCm = -1, radarMoveCm = -1, radarStillCm = -1;  // LD2410C: 0 none 1 moving 2 still 3 both
  uint8_t radarMoveE = 0, radarStillE = 0; uint32_t radarMs = 0, radarFrames = 0;
  uint32_t senMs = 0, coMs = 0, luxMs = 0;   // millis() of the last good reading
  bool senOk = false, coOk = false, vemlOk = false;
};
struct PowerState {
  bool gaugeOk = false; bool adc = false; float v = NAN, soc = NAN, crate = NAN;   // adc = voltage from the board divider
  float pct = NAN;              // battery %: gauge SOC if fitted, else estimated from the board-ADC voltage (LiPo OCV curve)
  bool onBattery = false; uint32_t onBatterySinceMs = 0; bool usbHost = false;   // usbHost: a computer is talking USB to us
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
  uint32_t firstInToday = 0, lastInToday = 0, lastOutToday = 0; bool pendingClock = false;
};
struct Health {
  uint32_t inputLatMaxUs = 0, inputPresses = 0, i2cErr = 0, sdErr = 0, photos = 0, photoFail = 0;
  uint32_t lastPhotoMs = 0, lastPhotoBytes = 0;
  bool sdOk = false; uint64_t sdFreeMB = 0, sdTotalMB = 0; bool camOk = false;
  uint32_t photoUp = 0, photoUpFail = 0;
};
extern AirState gAir; extern PowerState gPwr; extern NetState gNet; extern AttTotals gAtt; extern Health gHealth;

// ---------- module entry points ----------
// cfg.cpp
void cfgBegin();                                  // load settings + secrets from NVS
bool cfgProvisionFromFile(fs::FS& fs, const char* path);  // oam_config.json -> NVS, then delete the file
void cfgSave();
int cfgWifiCount(); bool cfgWifi(int i, String& ssid, String& pass);
String cfgHaHost(); String cfgHaToken(); String cfgHaWebhook();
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
void sensorsTask(void*); String sensorsErrJson();
// attendance.cpp
void attBegin(); void attTick();
void attToggle(uint32_t pressMs);                 // v0.5.0: the one CLOCK key toggles IN/OUT
// input.cpp
void inputTask(void*);
// display.cpp
void displayBegin(); void displayTask(void*);
void displayToast(const String& msg, uint16_t color);   // "Big line\nsmall line"
void displayEncoder(int steps);                   // rotary encoder detents (+ = clockwise), from the input task
void displaySelect();                             // SELECT key short press (also the BOOT key)
void displayBack();                               // SELECT key held 0.7 s: leave the settings list / go to the Air page
void displayShowTimesheet();                      // after a clock press
extern TaskHandle_t gDisplayTask;
// camera.cpp
void cameraTask(void*); void cameraSnapshot();
// single-slot hand-off camera -> net (PSRAM copies; the net task releases them after sending)
struct JpegSlot { uint8_t* buf = nullptr; size_t len = 0; String meta; volatile bool ready = false; };
extern JpegSlot gPhotoSlot;
void jpegSlotRelease(JpegSlot& s);
extern volatile bool gCamInitDone;   // sensors wait for the camera probe (same I2C bus) before probing their devices
// ha.cpp (HA content: discovery, state, commands)
#include <vector>
std::vector<String> haDiscoveryMsgs(); String haStateMsg(); String haOtaStateMsg(bool inProgress, int pct); void haApplyCommand(const String& cmdbusState);
// radar.cpp
void radarTask(void*);
// AI usage from HA (CPA REST sensors), shown on screen; NAN = unknown
struct AiUsage { float claude5h = NAN, claudeWk = NAN, codex5h = NAN, codexWk = NAN; uint32_t ms = 0;   // % USED
                 uint32_t claude5hReset = 0, claudeWkReset = 0, codex5hReset = 0, codexWkReset = 0; };          // UTC, 0 = unknown
extern AiUsage gAi;
// camera tuning from HA (v0.4.2): cam_photo_size/q, cam_rot180, cam_xclk (reboot), cam_reg "RRRR=VV" / "RRRR?"
void cameraTune(const String& key, const String& val);
// net.cpp
void netTask(void*);
void netRequestOta();                             // HA "Install" pressed: download the latest release and flash it
void netOtaInfo(const char* ver, const char* url, const char* sha, uint32_t size);
extern volatile bool gOtaPendingVerify;           // new image booted after OTA: valid only once HA works (else roll back)
void otaMarkValid();
// power.cpp
void powerEarlyBootCheck();                       // battery deep-sleep wake handling (before anything else)
void powerUpdate(bool gaugeOk, float v, float soc, float crate);  // called once a second by sensorsTask
bool powerWantsShutdown();
void powerShutdown();
// health.cpp
void healthTask(void*);
