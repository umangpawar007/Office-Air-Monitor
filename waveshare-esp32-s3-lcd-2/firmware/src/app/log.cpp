// Log lines: serial + a small ring that the net task forwards to HA (oam/office/log -> sensor "Device log").
#include "app.h"
#include <stdarg.h>

static const int N = 24;
static String ring[N]; static int head = 0, count = 0;
static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
static SemaphoreHandle_t lk = nullptr;

void oamLog(const char* tag, const char* fmt, ...) {
  char b[240]; va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
  Serial.printf("[%s] %s\n", tag, b);
  if (!strcmp(tag, "RADAR") && strstr(b, "frames")) return;          // once-a-minute status: serial only
  if (!lk) { portENTER_CRITICAL(&mux); if (!lk) lk = xSemaphoreCreateMutex(); portEXIT_CRITICAL(&mux); }
  if (!lk || xSemaphoreTake(lk, pdMS_TO_TICKS(20)) != pdTRUE) return;
  String line = String(millis() / 1000) + " [" + tag + "] " + b;
  ring[(head + count) % N] = line;
  if (count < N) count++; else head = (head + 1) % N;                // full: drop the oldest
  xSemaphoreGive(lk);
}

bool logPop(String& line) {
  if (!lk || !count) return false;
  if (xSemaphoreTake(lk, pdMS_TO_TICKS(20)) != pdTRUE) return false;
  bool ok = count > 0;
  if (ok) { line = ring[head]; ring[head] = String(); head = (head + 1) % N; count--; }
  xSemaphoreGive(lk);
  return ok;
}
