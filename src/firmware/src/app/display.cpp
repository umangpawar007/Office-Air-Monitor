// Waveshare ESP32-S3-LCD-2: 2" ST7789T3 240x320 (portrait). Frames are drawn into a PSRAM sprite and pushed in one go
// (no flicker), holding gSpiLock because the SD card shares the bus.
// v0.5.0: six pages (ui.cpp; 0.6.0 minimal anti-aliased layout) turned by the knob: Air, Timesheet, AI usage, Presence, Settings, Device.
// Settings page: SELECT opens the list -> turn = move, SELECT = edit, turn = change (applied at once), SELECT = save.
// Holding SELECT (0.7 s) leaves the list; on any other page it jumps to the Air page. List idle 30 s = closed (saved).
#include "app.h"
#include "ui.h"

class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ST7789 panel; lgfx::Bus_SPI bus; lgfx::Light_PWM light;
public:
  LGFX() {
    { auto c = bus.config(); c.spi_host = SPI2_HOST; c.spi_mode = 0; c.freq_write = 40000000; c.freq_read = 16000000;
      c.spi_3wire = false; c.use_lock = true; c.dma_channel = SPI_DMA_CH_AUTO;
      c.pin_sclk = PIN_SPI_SCK; c.pin_mosi = PIN_SPI_MOSI; c.pin_miso = PIN_SPI_MISO; c.pin_dc = PIN_LCD_DC;
      bus.config(c); panel.setBus(&bus); }
    { auto c = panel.config(); c.pin_cs = PIN_LCD_CS; c.pin_rst = PIN_LCD_RST; c.pin_busy = -1;
      c.panel_width = LCD_W; c.panel_height = LCD_H; c.memory_width = 240; c.memory_height = 320;
      c.offset_x = 0; c.offset_y = 0; c.offset_rotation = 0; c.readable = false; c.invert = true;
      c.rgb_order = false; c.dlen_16bit = false; c.bus_shared = true; panel.config(c); }
    { auto c = light.config(); c.pin_bl = PIN_LCD_BL; c.invert = false; c.freq = 20000; c.pwm_channel = 7;
      light.config(c); panel.setLight(&light); }
    setPanel(&panel);
  }
};
static LGFX lcd;
static LGFX_Sprite spr(&lcd);
TaskHandle_t gDisplayTask = nullptr;
static String toastMsg; static uint16_t toastCol = C_WHITE; static uint32_t toastUntil = 0;
static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
static volatile int encPending = 0; static volatile bool selPending = false, backPending = false, timePending = false;

// ---- UI state (display task only) ----
static uint8_t page = P_AIR;
static bool listOpen = false, editing = false, dirty = false; static int sel = 0; static uint32_t lastInput = 0;
static bool swapEdit = false;      // "Swap keys" is applied only when saved, so the key used to save keeps its role until then
// 0.6.0: the after-hours camera switch is no longer on the device (HA only)
enum { S_BRIGHT, S_AUTO, S_DIM, S_TEMP, S_START, S_END, S_PRES, S_WEEK, S_SWAP, S_EXIT, S_N };
static const char* const S_NAMES[S_N] = {"Brightness", "Auto-brightness", "Dim when away", "Temperature",
                                         "Office start", "Office end", "Present within", "Weekly target", "Swap keys", "Done"};

static void wake() { if (gDisplayTask) xTaskNotifyGive(gDisplayTask); }
void displayEncoder(int steps) { portENTER_CRITICAL(&mux); encPending += steps; portEXIT_CRITICAL(&mux); wake(); }
void displaySelect() { selPending = true; wake(); }
void displayBack() { backPending = true; wake(); }
void displayShowTimesheet() { timePending = true; wake(); }
void displayToast(const String& msg, uint16_t color) {
  portENTER_CRITICAL(&mux); toastMsg = msg; toastCol = color; toastUntil = millis() + 2500; portEXIT_CRITICAL(&mux);
  wake();
}

static String hhmm(uint16_t m) { char b[8]; snprintf(b, sizeof b, "%02u:%02u", m / 60, m % 60); return b; }
static String sValue(int i) {
  switch (i) {
    case S_BRIGHT: return String(gSet.brightness) + " %";
    case S_AUTO: return gSet.autoBrightness ? "ON" : "OFF";
    case S_DIM: return gSet.dimWhenAway ? "ON" : "OFF";
    case S_TEMP: return gSet.tempF ? "F" : "C";
    case S_START: return hhmm(gSet.officeStartMin);
    case S_END: return hhmm(gSet.officeEndMin);
    case S_PRES: return String(gSet.presenceMm / 304.8f, 1) + " ft";
    case S_WEEK: return String(gSet.weeklyTargetH) + " h";
    case S_SWAP: return (editing && sel == S_SWAP ? swapEdit : gSet.swapKeys) ? "ON" : "OFF";
  }
  return "";
}
static void sAdjust(int i, int d) {                // same limits as the HA controls (ha.cpp); a toggle flips once per turn event
  switch (i) {
    case S_BRIGHT: gSet.brightness = constrain(gSet.brightness + 5 * d, 5, 100); break;
    case S_AUTO: gSet.autoBrightness = !gSet.autoBrightness; break;
    case S_DIM: gSet.dimWhenAway = !gSet.dimWhenAway; break;
    case S_TEMP: gSet.tempF = !gSet.tempF; break;
    case S_START: gSet.officeStartMin = constrain((int)gSet.officeStartMin + 30 * d, 0, 23 * 60 + 30); break;
    case S_END: gSet.officeEndMin = constrain((int)gSet.officeEndMin + 30 * d, 30, 24 * 60); break;
    case S_PRES: { long half = lroundf(gSet.presenceMm / 152.4f) + d;        // 0.5 ft steps, 1 - 16 ft
                   gSet.presenceMm = (uint16_t)lroundf(constrain(half, 2L, 32L) * 152.4f); break; }
    case S_WEEK: gSet.weeklyTargetH = constrain((int)gSet.weeklyTargetH + d, 1, 80); break;
    case S_SWAP: swapEdit = !swapEdit; break;
  }
}
static void sSave() {
  if (sel == S_SWAP && dirty) { dirty = swapEdit != gSet.swapKeys; gSet.swapKeys = swapEdit;
    if (dirty) displayToast(gSet.swapKeys ? "Keys swapped\nGPIO43 = CLOCK" : "Keys swapped\nGPIO18 = CLOCK", C_GREEN); }
  if (!dirty) return;
  cfgSave(); dirty = false;
  LOGI("UI", "%s = %s set on the device", S_NAMES[sel], sValue(sel).c_str());
  storageEvent("ui_set", "\"k\":\"" + String(S_NAMES[sel]) + "\",\"v\":\"" + sValue(sel) + "\"");
}
static void closeList() { if (editing) { sSave(); editing = false; } listOpen = false; }

static void uiInput() {
  int d; bool s, bk, tp;
  portENTER_CRITICAL(&mux); d = encPending; encPending = 0; s = selPending; selPending = false; bk = backPending; backPending = false;
  tp = timePending; timePending = false; portEXIT_CRITICAL(&mux);
  if (d || s || bk || tp) lastInput = millis();
  if (tp) { closeList(); page = P_TIME; return; }
  if (bk) { if (listOpen) closeList(); else page = P_AIR; return; }
  if (listOpen) {
    if (editing) {
      if (d) { sAdjust(sel, d); dirty = true; }
      if (s) { bool changed = dirty && sel != S_SWAP; sSave(); editing = false; if (changed) displayToast("Saved", C_GREEN); }
    } else {
      if (d) sel = constrain(sel + d, 0, (int)S_N - 1);
      if (s) { if (sel == S_EXIT) listOpen = false; else { editing = true; swapEdit = gSet.swapKeys; } }
    }
    return;
  }
  if (d) page = (uint8_t)(((int)page + d % P_COUNT + P_COUNT) % P_COUNT);
  if (s && page == P_SETTINGS) { listOpen = true; editing = false; sel = 0; }
}

void displayBegin() {
  pinMode(PIN_LCD_CS, OUTPUT); digitalWrite(PIN_LCD_CS, HIGH); pinMode(PIN_SD_CS, OUTPUT); digitalWrite(PIN_SD_CS, HIGH);
  Lock l(gSpiLock);
  lcd.init(); lcd.setBrightness(0); lcd.fillScreen(TFT_BLACK);
  spr.setPsram(true); spr.setColorDepth(16);
  if (!spr.createSprite(LCD_W, LCD_H)) LOGI("LCD", "sprite allocation FAILED");
  spr.fillScreen(TFT_BLACK); spr.setTextDatum(middle_center);
  spr.setFont(uiFont(17)); spr.setTextColor(TFT_WHITE); spr.drawString("Office Air Monitor", 120, 148);
  spr.setFont(uiFont(13)); spr.setTextColor(TFT_LIGHTGREY); spr.drawString("v" OAM_FW_VERSION " starting...", 120, 174);
  spr.setTextDatum(top_left);
  spr.pushSprite(0, 0); lcd.setBrightness(120);
}

// 0.5.2: work in *perceived* brightness (5..100 %) and convert with a gamma 2.2 curve. The old linear PWM
// looked almost full at 25 %. Now 5 % = PWM 1/255 (faint glow), 25 % = 12/255, 50 % = 56/255, 100 % = 255.
static uint8_t backlight(const AirState& a, const PowerState& p) {
  float pct = gSet.brightness;
  if (gSet.autoBrightness && !isnan(a.lux)) pct = constrain(5 + a.lux * 0.4f, 5.0f, pct);   // 20 lx ~13 %, 240 lx+ = setting
  if (gSet.dimWhenAway && a.radarOk && millis() - a.lastPresentMs > 5 * 60000UL) pct = min(pct, 5.0f);
  if (p.onBattery) pct = min(pct, 20.0f);
  pct = constrain(pct, 5.0f, 100.0f);
  return (uint8_t)constrain(lroundf(255.0f * powf(pct / 100.0f, 2.2f)), 1L, 255L);
}

static float fresh(float x, uint32_t atMs) { return (isnan(x) || !atMs || millis() - atMs > 30000) ? NAN : x; }
static int32_t untilUtc(uint32_t t, uint32_t now) { return (t && now && t > now) ? (int32_t)(t - now) : -1; }

static void fill(UiModel& m, const AirState& a, const PowerState& p, const NetState& n, const AttTotals& t, const AiUsage& ai) {
  uint32_t now = nowUtc(), ms = millis();
  m.page = page;
  m.clockValid = n.clockValid; if (n.clockValid) snprintf(m.clock, sizeof m.clock, "%s", fmtLocal(now, "%H:%M").c_str());
  m.ha = n.ha; m.wifi = n.wifi;
  m.co2 = fresh(a.co2, a.senMs); m.pm1 = fresh(a.pm1, a.senMs); m.pm25 = fresh(a.pm25, a.senMs); m.pm4 = fresh(a.pm4, a.senMs);
  m.pm10 = fresh(a.pm10, a.senMs); m.voc = fresh(a.voc, a.senMs); m.nox = fresh(a.nox, a.senMs); m.hcho = fresh(a.hcho, a.senMs);
  m.tC = fresh(a.tC, a.senMs); m.rh = fresh(a.rh, a.senMs); m.co = fresh(a.coPpm, a.coMs); m.lux = fresh(a.lux, a.luxMs);
  m.tempF = gSet.tempF;
  m.in = t.in; m.pendingClock = t.pendingClock;
  if (n.clockValid) {
    if (t.in && t.inSince) snprintf(m.inSince, sizeof m.inSince, "%s", fmtLocal(t.inSince, "%H:%M").c_str());
    if (t.lastOutToday) snprintf(m.lastOut, sizeof m.lastOut, "%s", fmtLocal(t.lastOutToday, "%H:%M").c_str());
    if (t.firstInToday) snprintf(m.firstIn, sizeof m.firstIn, "%s", fmtLocal(t.firstInToday, "%H:%M").c_str());
  }
  m.todaySec = t.todaySec; m.weekSec = t.weekSec; m.breaksSec = t.breaksSec; m.weeklyTargetH = gSet.weeklyTargetH; m.workDays = 5;
  uint32_t dayTarget = (uint32_t)gSet.weeklyTargetH * 3600 / 5;
  if (t.in && n.clockValid && t.todaySec < dayTarget) snprintf(m.doneAt, sizeof m.doneAt, "%s", fmtLocal(now + dayTarget - t.todaySec, "%H:%M").c_str());
  m.claude5h = ai.claude5h; m.claudeWk = ai.claudeWk; m.codex5h = ai.codex5h; m.codexWk = ai.codexWk;
  m.claude5hReset = untilUtc(ai.claude5hReset, now); m.claudeWkReset = untilUtc(ai.claudeWkReset, now);
  m.codex5hReset = untilUtc(ai.codex5hReset, now); m.codexWkReset = untilUtc(ai.codexWkReset, now);
  m.aiAgeSec = ai.ms ? (int32_t)((ms - ai.ms) / 1000) : -1;
  m.radarOk = a.radarOk; m.present = a.present; m.radarState = a.radarState; m.radarCm = a.radarCm;
  m.moveE = a.radarMoveE; m.stillE = a.radarStillE; m.presenceMm = gSet.presenceMm;
  uint32_t ref = a.present ? a.presentSinceMs : a.lastPresentMs; m.stateForSec = ref ? (ms - ref) / 1000 : ms / 1000;
  m.fw = OAM_FW_VERSION; snprintf(m.ssid, sizeof m.ssid, "%s", n.ssid.c_str()); m.rssi = n.rssi; m.haRttMs = n.haRttMs;
  m.sdOk = gHealth.sdOk; m.sdFreeMB = (uint32_t)gHealth.sdFreeMB; m.onBattery = p.onBattery; m.usbHost = p.usbHost; m.battPct = p.pct;
  m.uptimeSec = ms / 1000; m.senOk = a.senOk; m.coOk = a.coOk; m.luxOk = a.vemlOk;
  m.setN = S_N; m.setSel = sel; m.setActive = listOpen; m.setEditing = editing;
  for (int i = 0; i < S_N; i++) { m.setName[i] = S_NAMES[i]; snprintf(m.setVal[i], sizeof m.setVal[i], "%s", sValue(i).c_str()); }
  String tm; uint16_t tc; uint32_t until;
  portENTER_CRITICAL(&mux); tm = toastMsg; tc = toastCol; until = toastUntil; portEXIT_CRITICAL(&mux);
  if (ms < until) { snprintf(m.toast, sizeof m.toast, "%s", tm.c_str()); m.toastCol = tc; }
}

static void draw() {
  AirState a; PowerState p; NetState n; AttTotals t; AiUsage ai;
  { Lock l(gStateLock); a = gAir; p = gPwr; n = gNet; t = gAtt; ai = gAi; }
  uiInput();
  if (listOpen && millis() - lastInput > 30000) closeList();
  static UiModel m; m = UiModel();
  fill(m, a, p, n, t, ai);
  uiDraw(spr, m);
  uint8_t bl = backlight(a, p);
  Lock l(gSpiLock);
  spr.pushSprite(0, 0); lcd.setBrightness(bl);
}

void displayTask(void*) {
  uint32_t lastTick = 0;
  for (;;) {
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(1000));      // 1 Hz, or at once after a press / turn / power event
    if (millis() - lastTick >= 1000) { lastTick = millis(); attTick(); }
    draw();
  }
}
