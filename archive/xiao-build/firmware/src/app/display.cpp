// 1.54" ST7789 240x240. Frames are drawn into a PSRAM sprite and pushed in one go (no flicker), holding gSpiLock
// because the SD card shares the bus. Data page per plan §12; the Settings page needs the encoder (deferred),
// so until then settings change from HA only (Phase 3).
#include "app.h"
#define LGFX_USE_V1
#include <LovyanGFX.hpp>

class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ST7789 panel; lgfx::Bus_SPI bus; lgfx::Light_PWM light;
public:
  LGFX() {
    { auto c = bus.config(); c.spi_host = SPI2_HOST; c.spi_mode = 0; c.freq_write = 40000000; c.freq_read = 16000000;
      c.spi_3wire = false; c.use_lock = true; c.dma_channel = SPI_DMA_CH_AUTO;
      c.pin_sclk = PIN_SPI_SCK; c.pin_mosi = PIN_SPI_MOSI; c.pin_miso = PIN_SPI_MISO; c.pin_dc = PIN_LCD_DC;
      bus.config(c); panel.setBus(&bus); }
    { auto c = panel.config(); c.pin_cs = PIN_LCD_CS; c.pin_rst = PIN_LCD_RST; c.pin_busy = -1;
      c.panel_width = 240; c.panel_height = 240; c.memory_width = 240; c.memory_height = 320;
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
static portMUX_TYPE toastMux = portMUX_INITIALIZER_UNLOCKED;

void displayBegin() {
  pinMode(PIN_LCD_CS, OUTPUT); digitalWrite(PIN_LCD_CS, HIGH); pinMode(PIN_SD_CS, OUTPUT); digitalWrite(PIN_SD_CS, HIGH);
  Lock l(gSpiLock);
  lcd.init(); lcd.setBrightness(0); lcd.fillScreen(TFT_BLACK);
  spr.setPsram(true); spr.setColorDepth(16);
  if (!spr.createSprite(240, 240)) LOGI("LCD", "sprite allocation FAILED");
  spr.setFont(&fonts::Font2); spr.setTextColor(TFT_WHITE);
  spr.fillScreen(TFT_BLACK); spr.drawString("Office Air Monitor", 30, 100); spr.drawString("v" OAM_FW_VERSION " starting...", 50, 124);
  spr.pushSprite(0, 0); lcd.setBrightness(120);
}

void displayToast(const String& msg, uint16_t color) {
  portENTER_CRITICAL(&toastMux); toastMsg = msg; toastCol = color; toastUntil = millis() + 2500; portEXIT_CRITICAL(&toastMux);
  if (gDisplayTask) xTaskNotifyGive(gDisplayTask);
}

static String hm(uint32_t sec) { char b[12]; snprintf(b, sizeof b, "%lu:%02lu", sec / 3600, (sec / 60) % 60); return b; }
static String v(float x, int dec, uint32_t atMs) {          // "--" for missing, warming-up or stale (>30 s)
  if (isnan(x) || !atMs || millis() - atMs > 30000) return "--";
  return String(x, dec);
}

static uint8_t backlight(const AirState& a, const PowerState& p) {
  float maxBl = gSet.brightness * 2.55f;
  float bl = maxBl;
  if (gSet.autoBrightness && !isnan(a.lux)) bl = constrain(20 + a.lux * 2.0f, 20, maxBl);
  if (gSet.dimWhenAway && a.tofOk && millis() - a.lastPresentMs > 5 * 60000UL) bl = min(bl, 15.0f);
  if (p.onBattery) bl = min(bl, 25.0f);
  return (uint8_t)max(bl, 8.0f);
}

static void draw() {
  AirState a; PowerState p; NetState n; AttTotals t;
  { Lock l(gStateLock); a = gAir; p = gPwr; n = gNet; t = gAtt; }
  spr.fillScreen(TFT_BLACK);
  const int L = 17; int y = 2;
  auto line = [&](const String& s, uint16_t col = TFT_WHITE) { spr.setTextColor(col); spr.drawString(s, 4, y); y += L; };
  // header + status dots: Wi-Fi/HA, SD
  line(n.clockValid ? fmtLocal(nowUtc(), "%a %m/%d  %H:%M:%S") : String("clock not set"), n.clockValid ? TFT_WHITE : TFT_YELLOW);
  uint16_t netCol = n.ha == 2 ? TFT_GREEN : n.wifi ? TFT_YELLOW : TFT_RED;
  spr.fillCircle(212, 10, 5, netCol); spr.fillCircle(228, 10, 5, gHealth.sdOk ? TFT_GREEN : TFT_RED);
  // attendance
  if (!n.clockValid) line(t.in ? "IN (time pending)" : "OUT", TFT_YELLOW);
  else line(t.in ? "IN " + fmtLocal(t.inSince, "%H:%M") + "  today " + hm(t.todaySec) : "OUT  today " + hm(t.todaySec), t.in ? TFT_GREEN : TFT_CYAN);
  line("Week " + hm(t.weekSec) + "  left " + (t.leftSec > 0 ? hm(t.leftSec) : String("0:00")));
  line("Breaks today " + hm(t.breaksSec));
  spr.drawFastHLine(0, y + 1, 240, TFT_DARKGREY); y += 4;
  // air
  float tShown = isnan(a.tC) ? NAN : (gSet.tempF ? a.tC * 9 / 5 + 32 : a.tC);
  line("CO2 " + v(a.co2, 0, a.senMs) + "  PM2.5 " + v(a.pm25, 0, a.senMs) + "  CO " + v(a.coPpm, 0, a.coMs));
  line("T " + v(tShown, 1, a.senMs) + (gSet.tempF ? "F" : "C") + "  RH " + v(a.rh, 0, a.senMs) + "%  HCHO " + v(a.hcho, 0, a.senMs));
  line("VOC " + v(a.voc, 0, a.senMs) + "  NOx " + v(a.nox, 0, a.senMs) + "  PM10 " + v(a.pm10, 0, a.senMs));
  line("PM1 " + v(a.pm1, 0, a.senMs) + "  PM4 " + v(a.pm4, 0, a.senMs) + "  lux " + v(a.lux, 0, a.luxMs));
  spr.drawFastHLine(0, y + 1, 240, TFT_DARKGREY); y += 4;
  // AI usage arrives from HA in Phase 3
  line("Claude 5h --  7d --", TFT_DARKGREY);
  line("Codex  5h --  wk --", TFT_DARKGREY);
  // desk + power
  String desk = !a.tofOk ? "desk --" : a.present ? "desk present" : "desk empty";
  String pw = p.onBattery ? "  BATT " + v(p.soc, 0, 1) + "%" : (p.gaugeOk ? "  bat " + String(min(p.soc, 100.0f), 0) + "%" : "");
  line(desk + pw, p.onBattery ? TFT_ORANGE : TFT_WHITE);
  if (a.tofOk) spr.fillCircle(232, y - L + 8, 4, a.present ? TFT_GREEN : TFT_DARKGREY);
  // toast
  String tm; uint16_t tc; uint32_t until;
  portENTER_CRITICAL(&toastMux); tm = toastMsg; tc = toastCol; until = toastUntil; portEXIT_CRITICAL(&toastMux);
  if (millis() < until) {
    spr.fillRoundRect(10, 186, 220, 44, 8, TFT_BLACK); spr.drawRoundRect(10, 186, 220, 44, 8, tc);
    spr.setTextColor(tc);
    if (tm.length() <= 14) { spr.setFont(&fonts::Font4); spr.drawCentreString(tm, 120, 196); } else spr.drawCentreString(tm, 120, 200);
    spr.setFont(&fonts::Font2);
  }
  uint8_t bl = backlight(a, p);
  Lock l(gSpiLock);
  spr.pushSprite(0, 0); lcd.setBrightness(bl);
}

void displayTask(void*) {
  uint32_t lastTick = 0;
  for (;;) {
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(1000));      // 1 Hz, or at once after a press / power event
    if (millis() - lastTick >= 1000) { lastTick = millis(); attTick(); }
    draw();
  }
}
