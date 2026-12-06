// Attendance: append-only event log (NVS ring for the current + previous week, full history in /log/attendance.jsonl).
// Totals are always recomputed from the log. No automatic rules: a forgotten OUT stays open until corrected in HA.
// Correction events (edit/add/delete from HA) are part of the data model now; the HA side arrives in Phase 3.
#include "app.h"
#include <Preferences.h>
#include <esp_random.h>
#include <vector>
#include <algorithm>

enum : uint8_t { K_IN = 1, K_OUT = 2, K_DEL = 3, K_EDIT = 4 };
struct Evt { uint32_t id, t, ref, newT; uint8_t kind, src, r1, r2; };   // 20 bytes
static const int MAXE = 200;
static std::vector<Evt> log_;           // persisted (clock-valid events only)
static std::vector<std::pair<bool, uint32_t>> pending;   // presses before the clock was valid: (in?, millis)
static Preferences p;
static SemaphoreHandle_t mtx;

static void persist() { p.putBytes("log", log_.data(), log_.size() * sizeof(Evt)); }

static const char* kname(uint8_t k) { return k == K_IN ? "IN" : k == K_OUT ? "OUT" : k == K_DEL ? "DEL" : "EDIT"; }

static void sdAppend(const Evt& e) {
  String l = "{\"id\":\"" + String(e.id, HEX) + "\",\"t\":" + String(e.t) + ",\"k\":\"" + kname(e.kind) + "\",\"src\":\"" +
             (e.src ? "ha" : "button") + "\"";
  if (e.ref) l += ",\"ref\":\"" + String(e.ref, HEX) + "\"";
  if (e.kind == K_EDIT) l += ",\"new_t\":" + String(e.newT);
  l += ",\"local\":\"" + fmtLocal(e.t, "%Y-%m-%d %H:%M:%S") + "\"}";
  storageLine("/log/attendance.jsonl", l);
}

// Effective IN/OUT list after applying deletes and edits, sorted by time.
static std::vector<std::pair<uint32_t, bool>> effective() {
  std::vector<std::pair<uint32_t, bool>> out;
  for (auto& e : log_) {
    if (e.kind != K_IN && e.kind != K_OUT) continue;
    uint32_t t = e.t; bool del = false;
    for (auto& c : log_) { if (c.ref != e.id) continue; if (c.kind == K_DEL) del = true; if (c.kind == K_EDIT) t = c.newT; }
    if (!del) out.push_back({t, e.kind == K_IN});
  }
  std::sort(out.begin(), out.end());
  return out;
}

static void recompute() {
  AttTotals a;
  a.pendingClock = !pending.empty();
  if (!clockValid()) { Lock l(gStateLock); bool in = gAtt.in; gAtt = a; gAtt.in = in; return; }
  uint32_t now = nowUtc(), day0 = localMidnight(now), week0 = localWeekStart(now);
  // build segments (repeated IN while in / OUT while out are ignored, as on the device)
  std::vector<std::pair<uint32_t, uint32_t>> seg; bool in = false; uint32_t since = 0;
  for (auto& x : effective()) {
    if (x.first > now) continue;
    if (x.second && !in) { in = true; since = x.first; }
    else if (!x.second && in) { in = false; seg.push_back({since, x.first}); }
  }
  if (in) seg.push_back({since, now});
  a.in = in; a.inSince = in ? since : 0;
  uint32_t lastEndToday = 0;
  for (auto& s : seg) {
    auto clip = [](uint32_t a0, uint32_t a1, uint32_t b0, uint32_t b1) -> uint32_t { uint32_t lo = max(a0, b0), hi = min(a1, b1); return hi > lo ? hi - lo : 0; };
    uint32_t td = clip(s.first, s.second, day0, now + 1);
    a.todaySec += td; a.weekSec += clip(s.first, s.second, week0, now + 1);
    if (td) {   // breaks = gaps between today's segments (a segment that started yesterday counts from midnight)
      uint32_t st = max(s.first, day0);
      if (!a.firstInToday) a.firstInToday = st; else if (lastEndToday && st > lastEndToday) a.breaksSec += st - lastEndToday;
      lastEndToday = s.second;
    }
  }
  a.leftSec = (int32_t)gSet.weeklyTargetH * 3600 - (int32_t)a.weekSec;
  Lock l(gStateLock); gAtt = a;
}

static void addEvt(uint8_t kind, uint32_t t, uint8_t src, uint32_t ref = 0, uint32_t newT = 0) {
  Evt e{esp_random() | 1, t, ref, newT, kind, src, 0, 0};
  log_.push_back(e);
  // prune: keep at most MAXE, and nothing older than the start of last week (full history stays on SD)
  uint32_t keepFrom = localWeekStart(nowUtc()) - 7 * 86400;
  log_.erase(std::remove_if(log_.begin(), log_.end(), [&](const Evt& x) { return x.t < keepFrom && x.kind <= K_OUT; }), log_.end());
  while ((int)log_.size() > MAXE) log_.erase(log_.begin());
  persist(); sdAppend(e);
}

void attBegin() {
  mtx = xSemaphoreCreateMutex();
  p.begin("oam_att", false);
  size_t n = p.getBytesLength("log") / sizeof(Evt);
  log_.resize(n); if (n) p.getBytes("log", log_.data(), n * sizeof(Evt));
  LOGI("ATT", "%u events loaded from NVS", (unsigned)n);
  recompute();
}

// Called from the input task. Returns quickly; NVS write is a few ms, SD append is queued.
void attPress(bool in, uint32_t pressMs) {
  xSemaphoreTake(mtx, portMAX_DELAY);
  recompute();
  bool cur = gAtt.in;
  if (!pending.empty()) cur = pending.back().first;
  String msg; uint16_t col;
  if (in == cur) { msg = in ? "Already IN" : "Already OUT"; col = C_YELLOW; }
  else if (!clockValid()) { pending.push_back({in, pressMs}); msg = String(in ? "IN" : "OUT") + " saved (clock not set)"; col = C_YELLOW;
    Lock l(gStateLock); gAtt.in = in; gAtt.pendingClock = true; }
  else {
    uint32_t t = nowUtc() - (millis() - pressMs) / 1000;
    addEvt(in ? K_IN : K_OUT, t, 0); recompute();
    msg = String(in ? "IN  " : "OUT ") + fmtLocal(t, "%H:%M"); col = in ? C_GREEN : C_CYAN;
  }
  xSemaphoreGive(mtx);
  LOGI("ATT", "%s -> %s", in ? "IN" : "OUT", msg.c_str());
  displayToast(msg, col);
}

// Once a second from the display task: commit pending presses once the clock is valid, refresh totals.
void attTick() {
  xSemaphoreTake(mtx, portMAX_DELAY);
  if (!pending.empty() && clockValid()) {
    for (auto& pr : pending) addEvt(pr.first ? K_IN : K_OUT, nowUtc() - (millis() - pr.second) / 1000, 0);
    LOGI("ATT", "%u presses timestamped after clock sync", (unsigned)pending.size());
    pending.clear();
  }
  recompute();
  xSemaphoreGive(mtx);
}
