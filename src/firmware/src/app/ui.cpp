// Screen pages: Air, Timesheet, AI usage, Presence, Settings, Device. The knob turns the pages.
// 0.6.0: plain black, anti-aliased Inter fonts (fonts_vlw.h, made by tools/fonts/make_vlw.py), grey labels,
// values in white or level colour (green good / orange moderate / red poor, grey = no data). No cards or bars.
// No FreeRTOS or Arduino calls in here (see ui.h): display.cpp fills a UiModel snapshot and calls uiDraw().
#include "ui.h"
#include "fonts_vlw.h"
#include <stdio.h>
#include <string.h>

namespace {
constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) { return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3); }
constexpr uint16_t BG = 0x0000, TXT = rgb(240, 240, 240), DIM = rgb(150, 156, 168), FAINT = rgb(95, 100, 112),
                   GOOD = rgb(48, 209, 88), MOD = rgb(255, 159, 10), BAD = rgb(255, 69, 58), NONE = rgb(110, 112, 122),
                   ACCENT = rgb(10, 132, 255), TEAL = rgb(100, 210, 255);
constexpr int W = 240, H = 320;

// ---- anti-aliased fonts, loaded once from flash ----
enum { FS, FR, FB, FM, FL, F_N };   // 13 px medium, 17 regular, 17 semibold, 24 semibold, 32 semibold
struct Vf { lgfx::PointerWrapper w; lgfx::VLWfont f; bool tried = false, ok = false; };
Vf vf[F_N];
const lgfx::IFont* font(int i) {
  static const uint8_t* const D[F_N] = {VLW_S13, VLW_R17, VLW_B17, VLW_B24, VLW_B32};
  static const uint32_t L[F_N] = {VLW_S13_LEN, VLW_R17_LEN, VLW_B17_LEN, VLW_B24_LEN, VLW_B32_LEN};
  if (!vf[i].tried) { vf[i].tried = true; vf[i].w.set(D[i], L[i]); vf[i].ok = vf[i].f.loadFont(&vf[i].w); }
  return vf[i].ok ? (const lgfx::IFont*)&vf[i].f : (const lgfx::IFont*)&fonts::Font2;
}

enum Lvl { L_NONE, L_GOOD, L_MOD, L_BAD };
uint16_t lc(Lvl l) { return l == L_GOOD ? GOOD : l == L_MOD ? MOD : l == L_BAD ? BAD : NONE; }
Lvl lv(float v, float a, float b) { return isnan(v) ? L_NONE : v <= a ? L_GOOD : v <= b ? L_MOD : L_BAD; }
Lvl band(float v, float g0, float g1, float m0, float m1) { return isnan(v) ? L_NONE : (v >= g0 && v <= g1) ? L_GOOD : (v >= m0 && v <= m1) ? L_MOD : L_BAD; }

// Thresholds (also in docs/screen.md):
// CO2 <=1000 / <=1500 ppm; PM2.5 <=9 / <=35 ug/m3 (US EPA 2024 AQI good/moderate); PM10 <=54 / <=154 (EPA);
// VOC index <=150 / <=250 and NOx index <=20 / <=150 (Sensirion guidance); HCHO <=30 / <=80 ppb (~WHO 0.1 mg/m3);
// CO <=9 / <=35 ppm (EPA 8 h / 1 h); temperature 20-25 C good, 18-27 C moderate; humidity 30-60 % good, 20-70 % moderate.
Lvl lCo2(float v) { return lv(v, 1000, 1500); }
Lvl lPm25(float v) { return lv(v, 9, 35); }
Lvl lPm10(float v) { return lv(v, 54, 154); }
Lvl lVoc(float v) { return lv(v, 150, 250); }
Lvl lNox(float v) { return lv(v, 20, 150); }
Lvl lHcho(float v) { return lv(v, 30, 80); }
Lvl lCo(float v) { return lv(v, 9, 35); }
Lvl lTemp(float c) { return band(c, 20, 25, 18, 27); }
Lvl lRh(float v) { return band(v, 30, 60, 20, 70); }

void txt(LGFX_Sprite& s, const char* t, int x, int y, int f, uint16_t c, textdatum_t d) {
  s.setFont(font(f)); s.setTextColor(c); s.setTextDatum(d); s.drawString(t, x, y);
}
int tw(LGFX_Sprite& s, const char* t, int f) { s.setFont(font(f)); return s.textWidth(t); }
void fmtNum(char* b, size_t n, float v, int dec) { if (isnan(v)) snprintf(b, n, "--"); else snprintf(b, n, "%.*f", dec, v); }
void hm(char* b, size_t n, uint32_t sec) { snprintf(b, n, "%lu:%02lu", (unsigned long)(sec / 3600), (unsigned long)(sec / 60 % 60)); }
void dur(char* b, size_t n, int32_t sec) {          // 45s / 12m / 1h 05m / 2d 3h
  if (sec < 0) { snprintf(b, n, "--"); return; }
  if (sec < 60) snprintf(b, n, "%lds", (long)sec);
  else if (sec < 3600) snprintf(b, n, "%ldm", (long)(sec / 60));
  else if (sec < 86400) snprintf(b, n, "%ldh %02ldm", (long)(sec / 3600), (long)(sec / 60 % 60));
  else snprintf(b, n, "%ldd %ldh", (long)(sec / 86400), (long)(sec / 3600 % 24));
}
void dot(LGFX_Sprite& s, int x, int y, float r, uint16_t c) { s.drawWideLine(x, y, x, y, r, c); }

// anti-aliased ring segment; angles in degrees, 0 = 3 o'clock, clockwise
void smoothArc(LGFX_Sprite& s, int cx, int cy, float r0, float r1, float a0, float a1, uint16_t c) {
  const float R = ((c >> 11) & 31) * 255 / 31.0f, G = ((c >> 5) & 63) * 255 / 63.0f, B = (c & 31) * 255 / 31.0f;
  int ri = (int)r1 + 1;
  for (int y = cy - ri; y <= cy + ri; y++)
    for (int x = cx - ri; x <= cx + ri; x++) {
      float dx = x - cx, dy = y - cy, d = sqrtf(dx * dx + dy * dy);
      float cov = fminf(d - r0 + 0.5f, r1 - d + 0.5f); if (cov <= 0) continue; if (cov > 1) cov = 1;
      float a = atan2f(dy, dx) * 57.29578f; if (a < 0) a += 360;
      if (a < a0 || a > a1) continue;
      auto o = s.readPixelRGB(x, y);
      s.drawPixel(x, y, s.color888((uint8_t)(o.R8() + (R - o.R8()) * cov), (uint8_t)(o.G8() + (G - o.G8()) * cov), (uint8_t)(o.B8() + (B - o.B8()) * cov)));
    }
}

void header(LGFX_Sprite& s, const UiModel& m) {
  txt(s, uiPageName(m.page), 12, 17, FS, DIM, middle_left);
  const char* c = m.clockValid ? m.clock : "--:--";
  txt(s, c, W - 12, 17, FB, TXT, middle_right);
  dot(s, W - 12 - tw(s, c, FB) - 10, 17, 2.5f, m.ha == 2 ? GOOD : m.wifi ? MOD : BAD);
}

void dots(LGFX_Sprite& s, const UiModel& m) {
  const int n = P_COUNT, gap = 11, x0 = W / 2 - (n - 1) * gap / 2;
  for (int i = 0; i < n; i++) dot(s, x0 + i * gap, 312, i == m.page ? 2.0f : 1.2f, i == m.page ? TXT : FAINT);
}

// label (small grey) with optional unit, value below in the level colour
void reading(LGFX_Sprite& s, int x, int y, const char* label, const char* unit, float v, int dec, Lvl l) {
  txt(s, label, x, y, FS, DIM, top_left);
  if (unit && *unit) txt(s, unit, x + tw(s, label, FS) + 5, y, FS, FAINT, top_left);
  char b[12]; fmtNum(b, sizeof b, v, dec);
  txt(s, b, x, y + 40, FM, l == L_NONE ? FAINT : lc(l), baseline_left);
}

// ---------------- pages ----------------
void pageAir(LGFX_Sprite& s, const UiModel& m) {
  Lvl all[] = {lCo2(m.co2), lPm25(m.pm25), lPm10(m.pm10), lVoc(m.voc), lNox(m.nox), lHcho(m.hcho), lCo(m.co)};
  Lvl worst = L_NONE; for (Lvl l : all) if (l > worst) worst = l;
  Lvl l2 = lCo2(m.co2); char b[12];
  txt(s, "CO₂", 12, 40, FS, DIM, top_left); txt(s, "ppm", 12 + tw(s, "CO₂", FS) + 5, 40, FS, FAINT, top_left);
  const char* st = worst == L_GOOD ? "Good" : worst == L_MOD ? "Moderate" : worst == L_BAD ? "Poor" : "Waiting";
  txt(s, st, W - 12, 40, FS, lc(worst), top_right);
  fmtNum(b, sizeof b, m.co2, 0); txt(s, b, 12, 88, FL, l2 == L_NONE ? FAINT : lc(l2), baseline_left);
  float t = m.tempF ? (isnan(m.tC) ? NAN : m.tC * 9 / 5 + 32) : m.tC;
  const int x1 = 12, x2 = 130; int y = 106;
  reading(s, x1, y, "PM2.5", "", m.pm25, m.pm25 < 100 ? 1 : 0, lPm25(m.pm25)); reading(s, x2, y, "PM10", "", m.pm10, m.pm10 < 100 ? 1 : 0, lPm10(m.pm10));
  y += 50; reading(s, x1, y, "VOC", "", m.voc, 0, lVoc(m.voc));               reading(s, x2, y, "NOx", "", m.nox, 0, lNox(m.nox));
  y += 50; reading(s, x1, y, "HCHO", "ppb", m.hcho, 0, lHcho(m.hcho));        reading(s, x2, y, "CO", "ppm", m.co, 1, lCo(m.co));
  y += 50; reading(s, x1, y, "Temp", m.tempF ? "°F" : "°C", t, 1, lTemp(m.tC)); reading(s, x2, y, "Humidity", "%", m.rh, 0, lRh(m.rh));
}

void pageTime(LGFX_Sprite& s, const UiModel& m) {
  char b[24], c[24];
  txt(s, m.in ? "IN" : "OUT", 12, 82, FL, m.in ? GOOD : DIM, baseline_left);
  if (m.pendingClock) txt(s, "time pending", W - 12, 82, FR, MOD, baseline_right);
  else if (m.in) { snprintf(b, sizeof b, "since %s", m.inSince); txt(s, b, W - 12, 82, FR, TXT, baseline_right); }
  else if (*m.lastOut) { snprintf(b, sizeof b, "at %s", m.lastOut); txt(s, b, W - 12, 82, FR, DIM, baseline_right); }
  uint32_t dayTarget = (uint32_t)m.weeklyTargetH * 3600 / (m.workDays ? m.workDays : 5);
  int y = 114; txt(s, "TODAY", 12, y, FS, DIM, top_left);
  hm(b, sizeof b, m.todaySec); txt(s, b, 12, y + 44, FL, TXT, baseline_left);
  hm(c, sizeof c, dayTarget); snprintf(b, sizeof b, "of %s", c); txt(s, b, W - 12, y + 44, FR, DIM, baseline_right);
  if (dayTarget && m.todaySec >= dayTarget) txt(s, "done for today", 12, y + 56, FS, GOOD, top_left);
  else if (m.in && *m.doneAt) { snprintf(b, sizeof b, "done at %s", m.doneAt); txt(s, b, 12, y + 56, FS, TEAL, top_left); }
  if (m.breaksSec) { hm(c, sizeof c, m.breaksSec); snprintf(b, sizeof b, "breaks %s", c); txt(s, b, W - 12, y + 56, FS, FAINT, top_right); }
  uint32_t wk = (uint32_t)m.weeklyTargetH * 3600;
  y = 212; txt(s, "WEEK", 12, y, FS, DIM, top_left);
  hm(b, sizeof b, m.weekSec); txt(s, b, 12, y + 44, FL, TXT, baseline_left);
  snprintf(b, sizeof b, "of %uh", m.weeklyTargetH); txt(s, b, W - 12, y + 44, FR, DIM, baseline_right);
  if (m.weekSec >= wk) txt(s, "target met", 12, y + 56, FS, GOOD, top_left);
  else { hm(c, sizeof c, wk - m.weekSec); snprintf(b, sizeof b, "%s left", c); txt(s, b, 12, y + 56, FS, TEAL, top_left); }
}

// half-circle gauge of what is LEFT (left end 0 %, right end 100 %) on a thin red/orange/green track,
// two needles: long white = 5-hour window, short blue = week; the two numbers underneath.
void needle(LGFX_Sprite& s, int cx, int cy, float leftPct, float len, float w, uint16_t c) {
  if (isnan(leftPct)) return;
  float a = (180 + 180 * leftPct / 100) / 57.29578f;
  s.drawWedgeLine(cx, cy, cx + cosf(a) * len, cy + sinf(a) * len, w, 0.8f, c);
}
float leftOf(float used) { return isnan(used) ? NAN : 100 - (used < 0 ? 0 : used > 100 ? 100 : used); }
void gauge(LGFX_Sprite& s, int y, const char* name, float used5h, float usedWk, bool noData) {
  const int cx = W / 2, cy = y + 96; const float r = 64;
  txt(s, name, 12, y, FB, TXT, top_left);
  if (noData) txt(s, "no data", W - 12, y + 2, FS, MOD, top_right);
  smoothArc(s, cx, cy, r - 3, r, 180, 216, BAD);        // 0-20 % left
  smoothArc(s, cx, cy, r - 3, r, 216, 270, MOD);        // 20-50 %
  smoothArc(s, cx, cy, r - 3, r, 270, 360, GOOD);       // 50-100 %
  float f5 = leftOf(used5h), fw = leftOf(usedWk);
  needle(s, cx, cy, fw, r - 24, 3.0f, TEAL);
  needle(s, cx, cy, f5, r - 9, 3.0f, TXT);
  dot(s, cx, cy, 5, TXT);
  char b[16];
  if (isnan(f5)) snprintf(b, sizeof b, "5 h  --"); else snprintf(b, sizeof b, "5 h  %d%%", (int)(f5 + 0.5f));
  txt(s, b, cx - 18, cy + 12, FS, TXT, top_right);
  if (isnan(fw)) snprintf(b, sizeof b, "week  --"); else snprintf(b, sizeof b, "week  %d%%", (int)(fw + 0.5f));
  txt(s, b, cx + 18, cy + 12, FS, TEAL, top_left);
}

void pageAi(LGFX_Sprite& s, const UiModel& m) {
  bool nd = m.aiAgeSec < 0;
  gauge(s, 38, "Claude", m.claude5h, m.claudeWk, nd);
  gauge(s, 172, "Codex", m.codex5h, m.codexWk, nd);
}

void pageDesk(LGFX_Sprite& s, const UiModel& m) {
  char b[24], c[24];
  txt(s, !m.radarOk ? "NO RADAR" : m.present ? "AT DESK" : "AWAY", 12, 82, FL, !m.radarOk ? MOD : m.present ? GOOD : DIM, baseline_left);
  if (m.radarOk) { dur(c, sizeof c, (int32_t)m.stateForSec); snprintf(b, sizeof b, "for %s", c); txt(s, b, 12, 94, FR, DIM, top_left); }
  else txt(s, "check the radar wiring", 12, 94, FS, DIM, top_left);
  bool has = m.radarOk && m.radarState && m.radarCm >= 0;
  bool inside = has && m.radarCm * 10 < m.presenceMm;
  int y = 148; txt(s, "NEAREST", 12, y, FS, DIM, top_left);
  if (has) snprintf(b, sizeof b, "%.1f ft", m.radarCm / 30.48f); else snprintf(b, sizeof b, "none");
  txt(s, b, 12, y + 44, FL, has ? (inside ? GOOD : TXT) : FAINT, baseline_left);
  if (has) { snprintf(c, sizeof c, "%.2f m", m.radarCm / 100.0f); txt(s, c, W - 12, y + 44, FR, DIM, baseline_right);
             txt(s, m.radarState == 1 ? "moving" : m.radarState == 2 ? "still" : "moving + still", W - 12, y + 54, FS, FAINT, top_right); }
  y = 236; txt(s, "PRESENT WITHIN", 12, y, FS, DIM, top_left);
  snprintf(b, sizeof b, "%.1f ft", m.presenceMm / 304.8f); txt(s, b, 12, y + 40, FM, TXT, baseline_left);
}

void fitRight(LGFX_Sprite& s, const char* t, int xr, int y, int maxW, uint16_t col) {
  int f = tw(s, t, FR) <= maxW ? FR : FS;
  char b[40]; snprintf(b, sizeof b, "%s", t);
  while (strlen(b) > 1 && tw(s, b, f) > maxW) b[strlen(b) - 1] = 0;
  txt(s, b, xr, y, f, col, middle_right);
}

void pageDevice(LGFX_Sprite& s, const UiModel& m) {
  char b[40]; int y = 36; const int rh = 36;
  auto row = [&](const char* k, const char* v, uint16_t col) {
    txt(s, k, 12, y + rh / 2, FS, DIM, middle_left); fitRight(s, v, W - 12, y + rh / 2, 206 - tw(s, k, FS), col); y += rh;
  };
  row("Firmware", m.fw, TXT);
  char k[20]; if (m.wifi) snprintf(k, sizeof k, "Wi-Fi %d", m.rssi); else snprintf(k, sizeof k, "Wi-Fi");
  row(k, m.wifi ? m.ssid : "offline", m.wifi ? TXT : BAD);
  if (m.ha == 2) snprintf(b, sizeof b, "OK  %lu ms", (unsigned long)m.haRttMs); else snprintf(b, sizeof b, "%s", m.ha == 3 ? "token rejected" : m.ha == 1 ? "connecting" : "offline");
  row("Home Assistant", b, m.ha == 2 ? GOOD : MOD);
  if (m.sdOk) snprintf(b, sizeof b, "%.1f GB free", m.sdFreeMB / 1024.0f); else snprintf(b, sizeof b, "missing");
  row("SD card", b, m.sdOk ? TXT : BAD);
  if (m.onBattery) snprintf(b, sizeof b, "battery %.0f%%", m.battPct); else snprintf(b, sizeof b, "%s", m.usbHost ? "USB (computer)" : "USB");
  row("Power", b, m.onBattery ? MOD : TXT);
  char d[16]; dur(d, sizeof d, (int32_t)m.uptimeSec); row("Uptime", d, TXT);
  // sensors: names in green (OK) or red (missing)
  const char* nm[4] = {"AIR", "CO", "LUX", "RADAR"}; bool ok[4] = {m.senOk, m.coOk, m.luxOk, m.radarOk};
  int tot = 0; for (int i = 0; i < 4; i++) tot += tw(s, nm[i], FS) + (i ? 18 : 0);
  int x = W / 2 - tot / 2; for (int i = 0; i < 4; i++) { txt(s, nm[i], x, y + rh / 2, FS, ok[i] ? GOOD : BAD, middle_left); x += tw(s, nm[i], FS) + 18; }
}

void pageSettings(LGFX_Sprite& s, const UiModel& m) {
  const int rh = 31, vis = 8, y0 = 36;
  int first = m.setSel - 3; if (first > m.setN - vis) first = m.setN - vis; if (first < 0) first = 0;
  for (int i = first, y = y0; i < m.setN && i < first + vis; i++, y += rh) {
    bool hl = m.setActive && i == m.setSel, exitRow = m.setVal[i][0] == 0;
    uint16_t nameCol = !m.setActive || hl ? TXT : FAINT;
    if (hl) s.fillRoundRect(3, y + 8, 3, rh - 16, 1, m.setEditing ? MOD : ACCENT);   // thin marker, no background
    txt(s, m.setName[i], 14, y + rh / 2, FR, exitRow ? (hl ? TXT : DIM) : nameCol, middle_left);
    if (!exitRow) txt(s, m.setVal[i], W - 12, y + rh / 2, FB, hl && m.setEditing ? MOD : hl || !m.setActive ? TEAL : FAINT, middle_right);
  }
  const char* hint = !m.setActive ? "Press SELECT to change" : m.setEditing ? "Turn, then SELECT to save" : "Turn to move, SELECT to edit";
  txt(s, hint, W / 2, 294, FS, FAINT, middle_center);
}

void toast(LGFX_Sprite& s, const UiModel& m) {
  if (!*m.toast) return;
  char l1[48]; snprintf(l1, sizeof l1, "%s", m.toast);
  char* l2 = strchr(l1, '\n'); if (l2) *l2++ = 0;
  s.fillScreen(BG);                                    // full black screen, just the message
  int f = tw(s, l1, FL) <= 220 ? FL : tw(s, l1, FM) <= 220 ? FM : FB;
  txt(s, l1, W / 2, l2 ? 142 : 160, f, m.toastCol, middle_center);
  if (l2) txt(s, l2, W / 2, 188, tw(s, l2, FL) <= 220 ? FL : FB, TXT, middle_center);
}
}  // namespace

const char* uiPageName(uint8_t p) {
  static const char* const N[P_COUNT] = {"AIR", "TIMESHEET", "AI USAGE", "PRESENCE", "SETTINGS", "DEVICE"};
  return p < P_COUNT ? N[p] : "?";
}

const lgfx::IFont* uiFont(int px) { return font(px >= 32 ? FL : px >= 24 ? FM : px >= 17 ? FB : FS); }

void uiDraw(LGFX_Sprite& s, const UiModel& m) {
  s.fillScreen(BG);
  header(s, m);
  switch (m.page) {
    case P_AIR: pageAir(s, m); break;
    case P_TIME: pageTime(s, m); break;
    case P_AI: pageAi(s, m); break;
    case P_DESK: pageDesk(s, m); break;
    case P_SETTINGS: pageSettings(s, m); break;
    case P_DEVICE: pageDevice(s, m); break;
  }
  dots(s, m);
  toast(s, m);
  s.setTextDatum(top_left);
}
