// Time: NTP (started by net.cpp once Wi-Fi is up) + America/New_York rules. "Valid" = after 2024.
#include "app.h"
#include <time.h>
#include <esp_sntp.h>

static const char* TZ_NY = "EST5EDT,M3.2.0,M11.1.0";

void clockBegin() { setenv("TZ", TZ_NY, 1); tzset(); }
bool clockValid() { return time(nullptr) > 1704067200; }   // 2024-01-01
uint32_t nowUtc() { return (uint32_t)time(nullptr); }

String fmtLocal(uint32_t utc, const char* fmt) {
  time_t t = utc; struct tm tm; localtime_r(&t, &tm); char b[40]; strftime(b, sizeof b, fmt, &tm); return String(b);
}

uint32_t localMidnight(uint32_t utc) {
  time_t t = utc; struct tm tm; localtime_r(&t, &tm); tm.tm_hour = 0; tm.tm_min = 0; tm.tm_sec = 0; tm.tm_isdst = -1;
  return (uint32_t)mktime(&tm);
}

uint32_t localWeekStart(uint32_t utc) {   // Monday 00:00 local
  time_t t = utc; struct tm tm; localtime_r(&t, &tm);
  int back = (tm.tm_wday + 6) % 7;        // Mon=0 ... Sun=6
  tm.tm_mday -= back; tm.tm_hour = 0; tm.tm_min = 0; tm.tm_sec = 0; tm.tm_isdst = -1;
  return (uint32_t)mktime(&tm);
}

bool officeHoursNow() {
  if (!clockValid()) return true;          // unknown time counts as "office hours" -> no schedule photo
  time_t t = time(nullptr); struct tm tm; localtime_r(&t, &tm);
  if (!(gSet.officeDays & (1 << tm.tm_wday))) return false;
  int m = tm.tm_hour * 60 + tm.tm_min;
  return m >= gSet.officeStartMin && m < gSet.officeEndMin;
}
