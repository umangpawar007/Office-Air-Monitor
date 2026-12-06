// Inputs (v0.5.0). The BOOT key is not reachable in the case any more, so the two MX keys share the work:
//   CLOCK key  : toggles IN / OUT (attendance)
//   SELECT key : short press = select / edit / save in the menus, hold 0.7 s = back (leave the list, or go to the Air page)
// Default: the GPIO18 key (P1-6, was "IN") is CLOCK and the GPIO43 key (P2-3, was "OUT") is SELECT; "Swap keys" in
// Settings (or HA) swaps them without rewiring. The BOOT key (GPIO0) still works as SELECT when it can be reached.
// Rotary encoder (A = IO47, B = IO48, C = GND) counted in hardware by the PCNT unit (x4 quadrature, glitch filter).
// Internal pull-ups, no external parts. High-priority task polling every 5 ms with a 30 ms debounce.
//
// Encoder steps (v0.5.0 fix for "two clicks = one step"): the KY-040 sold today is usually the 30-detent / 15-pulse kind,
// which rests at BOTH A=B=1 and A=B=0, i.e. 2 counts per click. The 20-detent / 20-pulse kind rests only at A=B=1 (4 counts).
// v0.4.x assumed 4. Now the type is learned: a rest at A=B=0 lasting > 0.3 s twice = 2 counts per click; 8 rests at A=B=1
// and none at 0 = 4 counts. Default 2; the learned value is kept in NVS ("oam_set"/"encCpd"). At every rest the counter is
// re-aligned, so a missed edge can never shift the clicks.
#include "app.h"
#include <driver/pulse_cnt.h>
#include <driver/gpio.h>
#include <Preferences.h>

enum Role : uint8_t { R_CLOCK, R_SELECT };
struct Btn { int pin; bool stable = false, raw = false; uint32_t tChange = 0, tDown = 0; uint64_t tEdgeUs = 0; bool longDone = false; };

static pcnt_unit_handle_t enc = nullptr;
static bool encBegin() {
  pinMode(PIN_ENC_A, INPUT_PULLUP); pinMode(PIN_ENC_B, INPUT_PULLUP);
  pcnt_unit_config_t uc = {}; uc.low_limit = -32000; uc.high_limit = 32000;
  if (pcnt_new_unit(&uc, &enc) != ESP_OK) return false;
  pcnt_glitch_filter_config_t fc = {}; fc.max_glitch_ns = 10000;            // ignore spikes shorter than 10 us
  pcnt_unit_set_glitch_filter(enc, &fc);
  pcnt_chan_config_t ca = {}; ca.edge_gpio_num = PIN_ENC_A; ca.level_gpio_num = PIN_ENC_B;
  pcnt_chan_config_t cb = {}; cb.edge_gpio_num = PIN_ENC_B; cb.level_gpio_num = PIN_ENC_A;
  pcnt_channel_handle_t ha = nullptr, hb = nullptr;
  if (pcnt_new_channel(enc, &ca, &ha) != ESP_OK || pcnt_new_channel(enc, &cb, &hb) != ESP_OK) return false;
  pcnt_channel_set_edge_action(ha, PCNT_CHANNEL_EDGE_ACTION_DECREASE, PCNT_CHANNEL_EDGE_ACTION_INCREASE);
  pcnt_channel_set_level_action(ha, PCNT_CHANNEL_LEVEL_ACTION_KEEP, PCNT_CHANNEL_LEVEL_ACTION_INVERSE);
  pcnt_channel_set_edge_action(hb, PCNT_CHANNEL_EDGE_ACTION_INCREASE, PCNT_CHANNEL_EDGE_ACTION_DECREASE);
  pcnt_channel_set_level_action(hb, PCNT_CHANNEL_LEVEL_ACTION_KEEP, PCNT_CHANNEL_LEVEL_ACTION_INVERSE);
  gpio_pullup_en((gpio_num_t)PIN_ENC_A); gpio_pullup_en((gpio_num_t)PIN_ENC_B);
  pcnt_unit_enable(enc); pcnt_unit_clear_count(enc); pcnt_unit_start(enc);
  return true;
}

static Role roleOf(int pin) {
  if (pin == PIN_BTN_PAGE) return R_SELECT;
  bool clockIs18 = !gSet.swapKeys;
  return (pin == PIN_BTN_IN) == clockIs18 ? R_CLOCK : R_SELECT;
}

void inputTask(void*) {
  Btn b[3] = {{PIN_BTN_IN}, {PIN_BTN_OUT}, {PIN_BTN_PAGE}};
  for (auto& x : b) pinMode(x.pin, INPUT_PULLUP);
  bool encOk = encBegin();
  Preferences pe; pe.begin("oam_set", false);
  int cpd = pe.getUChar("encCpd", 2); if (cpd != 2 && cpd != 4) cpd = 2;
  if (encOk) LOGI("ENC", "rotary encoder ready on IO%d/IO%d (A %d, B %d), %d counts per click", PIN_ENC_A, PIN_ENC_B, digitalRead(PIN_ENC_A), digitalRead(PIN_ENC_B), cpd);
  else LOGI("ENC", "rotary encoder init FAILED on IO%d/IO%d", PIN_ENC_A, PIN_ENC_B);
  LOGI("BTN", "CLOCK key = GPIO%d, SELECT key = GPIO%d (+ BOOT)", gSet.swapKeys ? PIN_BTN_OUT : PIN_BTN_IN, gSet.swapKeys ? PIN_BTN_IN : PIN_BTN_OUT);
  vTaskDelay(pdMS_TO_TICKS(50));
  for (auto& x : b) { x.raw = x.stable = !digitalRead(x.pin); x.longDone = x.stable; }   // a key held at boot is not a press
  int encLast = 0; long encPos = 0;
  int ab = -1; uint32_t abSince = 0; bool restCounted = false, aligned = false; int rest00 = 0, rest11 = 0;
  TickType_t last = xTaskGetTickCount();
  for (;;) {
    uint32_t now = millis();
    for (auto& x : b) {
      bool r = !digitalRead(x.pin);
      if (r != x.raw) { x.raw = r; x.tChange = now; if (r && !x.stable) x.tEdgeUs = esp_timer_get_time(); }
      Role role = roleOf(x.pin);
      if (r != x.stable && now - x.tChange >= 30) {
        x.stable = r;
        if (r) {                                                        // pressed
          x.tDown = now - 30; x.longDone = false;
          if (role == R_CLOCK) {
            attToggle(now - 30);
            uint32_t lat = (uint32_t)(esp_timer_get_time() - x.tEdgeUs);
            gHealth.inputPresses++; if (lat > gHealth.inputLatMaxUs) gHealth.inputLatMaxUs = lat;
            LOGI("BTN", "CLOCK accepted %lu ms after the edge", lat / 1000);
          }
        } else if (role == R_SELECT && !x.longDone) displaySelect();   // released before the hold time = short press
      }
      if (x.stable && role == R_SELECT && !x.longDone && now - x.tDown >= 700) { x.longDone = true; displayBack(); }
    }
    if (encOk) {
      int c = 0; pcnt_unit_get_count(enc, &c);
      int a = digitalRead(PIN_ENC_A), bb = digitalRead(PIN_ENC_B), s = a << 1 | bb;
      if (s != ab) { ab = s; abSince = now; restCounted = false; aligned = false; }
      uint32_t dwell = now - abSince;
      bool restState = s == 3 || (s == 0 && cpd == 2);
      // learn the click type from long rests
      if (!restCounted && dwell > 300 && (s == 0 || s == 3)) {
        restCounted = true; if (s == 0) rest00++; else rest11++;
        int want = rest00 >= 2 ? 2 : (rest11 >= 8 && rest00 == 0) ? 4 : cpd;
        if (want != cpd) { cpd = want; pe.putUChar("encCpd", cpd); encLast = c; LOGI("ENC", "learned: %d counts per click", cpd); }
      }
      int d = (c - encLast) / cpd;
      if (d) {
        encLast += d * cpd; encPos += d * ENC_DIR;
        displayEncoder(d * ENC_DIR);
        LOGI("ENC", "%+d (position %ld)", d * ENC_DIR, encPos);
      }
      if (restState && dwell > 120 && !aligned) {                    // resting at a click: round the remainder, re-align
        aligned = true; int r = c - encLast;
        int n = r > 0 ? (r + cpd / 2) / cpd : -((-r + cpd / 2) / cpd);
        if (n) { encPos += n * ENC_DIR; displayEncoder(n * ENC_DIR); LOGI("ENC", "%+d at rest (position %ld)", n * ENC_DIR, encPos); }
        encLast = c;
      }
      if (abs(c) > 20000) { pcnt_unit_clear_count(enc); encLast -= c; }
    }
    vTaskDelayUntil(&last, pdMS_TO_TICKS(5));
  }
}
