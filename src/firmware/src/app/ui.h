// Screen pages (v0.6.0: anti-aliased fonts, minimal layout). Plain data in, pixels out: ui.cpp draws one frame from a UiModel snapshot and has no
// FreeRTOS/Arduino dependencies, so the same code also renders on a PC (tools/ui_sim) for layout checks.
#pragma once
#include <stdint.h>
#include <math.h>
#define LGFX_USE_V1
#include <LovyanGFX.hpp>

enum UiPage : uint8_t { P_AIR, P_TIME, P_AI, P_DESK, P_SETTINGS, P_DEVICE, P_COUNT };

struct UiModel {
  uint8_t page = P_AIR;
  // header
  char clock[8] = "--:--"; bool clockValid = false; uint8_t ha = 0; bool wifi = false;
  // air (NAN = no data)
  float co2 = NAN, pm1 = NAN, pm25 = NAN, pm4 = NAN, pm10 = NAN, voc = NAN, nox = NAN, hcho = NAN, co = NAN, tC = NAN, rh = NAN, lux = NAN;
  bool tempF = true;
  // timesheet
  bool in = false, pendingClock = false; char inSince[8] = ""; char firstIn[8] = ""; char lastOut[8] = "";
  uint32_t todaySec = 0, weekSec = 0, breaksSec = 0; uint8_t weeklyTargetH = 40; uint8_t workDays = 5;
  char doneAt[8] = "";                      // local clock time today's share of the target is reached (when IN)
  // AI usage, % USED (NAN = unknown); reset = seconds until the window resets (<0 unknown)
  float claude5h = NAN, claudeWk = NAN, codex5h = NAN, codexWk = NAN;
  int32_t claude5hReset = -1, claudeWkReset = -1, codex5hReset = -1, codexWkReset = -1; int32_t aiAgeSec = -1;
  // presence
  bool radarOk = false, present = false; uint8_t radarState = 0; int radarCm = -1; uint8_t moveE = 0, stillE = 0;
  uint16_t presenceMm = 1500; uint32_t stateForSec = 0;
  // device
  const char* fw = ""; char ssid[33] = ""; int rssi = 0; uint32_t haRttMs = 0;
  bool sdOk = false; uint32_t sdFreeMB = 0; bool onBattery = false, usbHost = false; float battPct = NAN;
  uint32_t uptimeSec = 0; bool senOk = false, coOk = false, luxOk = false;
  // settings list
  int setN = 0; const char* setName[16] = {}; char setVal[16][14] = {}; int setSel = 0; bool setActive = false, setEditing = false;
  // toast (empty = none); a '\n' splits it into a big first line and a smaller second line
  char toast[48] = ""; uint16_t toastCol = 0xFFFF;
};

void uiDraw(LGFX_Sprite& s, const UiModel& m);
const char* uiPageName(uint8_t p);
const lgfx::IFont* uiFont(int px);   // anti-aliased Inter: 13, 17, 24 or 32 px (nearest below)
