// microSD on the LCD's SPI bus. All SD access holds gSpiLock. Text lines are buffered in RAM and appended
// by one writer task (every 60 s, or within ~1 s for attendance/event lines). Images are written directly
// in 16 KB chunks so the display can still draw between chunks.
#include "app.h"
#include <SD.h>
#include <SPI.h>

struct LineMsg { char path[40]; String* line; bool urgent; };
static QueueHandle_t q;
struct Buf { String path, data; };
static Buf bufs[6];
static volatile bool flushReq = false;

void storageBegin() {
  Lock l(gSpiLock);
  SPI.begin(PIN_SPI_SCK, PIN_SPI_MISO, PIN_SPI_MOSI, PIN_SD_CS);
  gHealth.sdOk = SD.begin(PIN_SD_CS, SPI, 20000000);
  if (gHealth.sdOk) {
    SD.mkdir("/log"); SD.mkdir("/log/air"); SD.mkdir("/img");
    gHealth.sdTotalMB = SD.totalBytes() >> 20; gHealth.sdFreeMB = (SD.totalBytes() - SD.usedBytes()) >> 20;
  }
  LOGI("SD", "%s, %llu MB free of %llu MB", gHealth.sdOk ? "mounted" : "NOT mounted", gHealth.sdFreeMB, gHealth.sdTotalMB);
  q = xQueueCreate(64, sizeof(LineMsg));
}

void storageLine(const char* path, const String& line) {
  LineMsg m; strlcpy(m.path, path, sizeof m.path); m.line = new String(line);
  m.urgent = strstr(path, "attendance") || strstr(path, "events");
  if (!q || xQueueSend(q, &m, 0) != pdTRUE) { delete m.line; gHealth.sdErr++; }
}

void storageEvent(const char* kind, const String& json) {
  String l = "{\"t\":" + String(clockValid() ? nowUtc() : 0) + ",\"up\":" + String(millis() / 1000) + ",\"k\":\"" + kind + "\"";
  if (json.length()) l += "," + json;
  l += "}";
  storageLine("/log/events.jsonl", l);
}

void storageFlushNow() { flushReq = true; }
bool sdMkdir(const String& d) { return gHealth.sdOk && (SD.exists(d) || SD.mkdir(d)); }

static void flushAll() {
  if (!gHealth.sdOk) { for (auto& b : bufs) b.data = ""; return; }
  for (auto& b : bufs) {
    if (!b.data.length()) continue;
    Lock l(gSpiLock);
    File f = SD.open(b.path, FILE_APPEND);
    if (f && f.print(b.data) == b.data.length()) b.data = "";
    else { gHealth.sdErr++; if (b.data.length() > 32768) b.data = ""; }   // keep retrying, but bounded
    if (f) f.close();
  }
}

bool storageWriteFile(const char* path, const uint8_t* data, size_t len) {
  if (!gHealth.sdOk) return false;
  File f; { Lock l(gSpiLock); f = SD.open(path, FILE_WRITE); }
  if (!f) { gHealth.sdErr++; return false; }
  size_t done = 0;
  while (done < len) {
    size_t n = min((size_t)16384, len - done);
    { Lock l(gSpiLock); if (f.write(data + done, n) != n) break; }
    done += n; vTaskDelay(1);
  }
  { Lock l(gSpiLock); f.close(); }
  if (done != len) gHealth.sdErr++;
  return done == len;
}

static void rmTree(const String& dir) {
  File d = SD.open(dir); if (!d) return;
  for (File e = d.openNextFile(); e; e = d.openNextFile()) {
    String p = dir + "/" + e.name(); bool isDir = e.isDirectory(); e.close();
    if (isDir) rmTree(p); else SD.remove(p);
  }
  d.close(); SD.rmdir(dir);
}

// /img/YYYY-MM-DD: keep 30 days; below 10 % free, delete the oldest day first.
static void retention() {
  if (!gHealth.sdOk || !clockValid()) return;
  Lock l(gSpiLock);
  String cutoff = fmtLocal(nowUtc() - 30 * 86400, "%Y-%m-%d");
  for (int pass = 0; pass < 40; pass++) {
    String oldest; File d = SD.open("/img"); if (!d) return;
    for (File e = d.openNextFile(); e; e = d.openNextFile()) { String n = e.name(); if (e.isDirectory() && (!oldest.length() || n < oldest)) oldest = n; e.close(); }
    d.close();
    bool lowSpace = SD.usedBytes() > SD.totalBytes() / 10 * 9;
    if (!oldest.length() || (oldest >= cutoff && !lowSpace)) break;
    LOGI("SD", "retention: removing /img/%s (%s)", oldest.c_str(), lowSpace ? "low space" : "older than 30 days");
    rmTree("/img/" + oldest);
  }
  gHealth.sdFreeMB = (SD.totalBytes() - SD.usedBytes()) >> 20;
}

void storageTask(void*) {
  uint32_t lastFlush = millis(), lastRet = 0;
  for (;;) {
    LineMsg m;
    bool urgent = false;
    while (xQueueReceive(q, &m, pdMS_TO_TICKS(500)) == pdTRUE) {
      Buf* b = nullptr;
      for (auto& x : bufs) if (x.path == m.path) { b = &x; break; }
      if (!b) for (auto& x : bufs) if (!x.data.length()) { x.path = m.path; b = &x; break; }
      if (b) { b->data += *m.line; b->data += "\n"; } else gHealth.sdErr++;
      urgent |= m.urgent; delete m.line;
    }
    if (urgent || flushReq || millis() - lastFlush > 60000) { flushReq = false; flushAll(); lastFlush = millis(); }
    if (millis() - lastRet > 6UL * 3600 * 1000 || (lastRet == 0 && clockValid())) { retention(); lastRet = millis() | 1; }
  }
}
