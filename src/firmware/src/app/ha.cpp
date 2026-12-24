// Home Assistant content (Phase 3): MQTT discovery for the "Office Air Monitor" device, the state message, and the
// settings commands coming back from HA. Transport is in net.cpp:
//   device -> WebSocket "webhook/handle" {"m":[{"t":topic,"p":payload,"r":retain}...]} -> HA webhook automation -> local MQTT
//   (v0.4.0: same webhook, but sent over the already-open WebSocket, so only ONE TLS session is needed)
//   HA control -> oam/office/cmd/<key> -> automation -> retained oam/office/cmdbus -> sensor -> device (subscribe_entities)
// (the device's HA user is non-admin, and mqtt.publish is admin-only in HA, hence the webhook bridge)
#include "app.h"
#include <ArduinoJson.h>
#include <Preferences.h>
#include <functional>
#include <time.h>

static const char* ST = "oam/office/state";
static const char* CMD = "oam/office/cmd/";

static void dev(JsonObject d) {
  d["ids"][0] = "oam_office"; d["name"] = "Office Air Monitor"; d["mf"] = "Project 27";
  d["mdl"] = "Waveshare ESP32-S3-LCD-2"; d["sw"] = OAM_FW_VERSION;
}

static String msg(const String& topic, JsonDocument& payload, bool retain) {
  JsonDocument m; m["t"] = topic; m["p"] = payload; m["r"] = retain;
  String s; serializeJson(m, s); return s;
}

// one discovery config
static String disc(const char* comp, const char* key, const char* name, const char* valTpl, std::function<void(JsonDocument&)> extra) {
  JsonDocument c;
  c["name"] = name; c["uniq_id"] = String("oam_office_") + key;
  c["default_entity_id"] = String(comp) + ".oam_office_" + key;
  if (valTpl) { c["stat_t"] = ST; c["val_tpl"] = valTpl; }
  dev(c["dev"].to<JsonObject>());
  if (extra) extra(c);
  return msg(String("homeassistant/") + comp + "/oam_office/" + key + "/config", c, true);
}

std::vector<String> haDiscoveryMsgs() {
  std::vector<String> v;
  auto sensor = [&](const char* key, const char* name, const char* tpl, const char* unit, const char* dc, const char* icon, bool diag = false, bool measure = true) {
    v.push_back(disc("sensor", key, name, tpl, [&](JsonDocument& c) {
      if (unit) c["unit_of_meas"] = unit; if (dc) c["dev_cla"] = dc; if (icon) c["ic"] = icon;
      if (measure && unit) c["stat_cla"] = "measurement";
      if (diag) c["ent_cat"] = "diagnostic";
      c["exp_aft"] = 300; }));
  };
  // air
  sensor("co2", "CO2", "{{ value_json.co2 }}", "ppm", "carbon_dioxide", nullptr);
  sensor("pm25", "PM2.5", "{{ value_json.pm25 }}", "µg/m³", "pm25", nullptr);
  sensor("pm10", "PM10", "{{ value_json.pm10 }}", "µg/m³", "pm10", nullptr);
  sensor("temperature", "Temperature", "{{ value_json.t }}", "°C", "temperature", nullptr);
  sensor("humidity", "Humidity", "{{ value_json.rh }}", "%", "humidity", nullptr);
  sensor("voc", "VOC index", "{{ value_json.voc }}", nullptr, nullptr, "mdi:chemical-weapon");
  sensor("nox", "NOx index", "{{ value_json.nox }}", nullptr, nullptr, "mdi:molecule");
  sensor("hcho", "Formaldehyde", "{{ value_json.hcho }}", "ppb", nullptr, "mdi:flask-outline");
  sensor("co", "Carbon monoxide", "{{ value_json.co }}", "ppm", "carbon_monoxide", nullptr);
  sensor("lux", "Light", "{{ value_json.lux }}", "lx", "illuminance", nullptr, true);
  // desk
  sensor("radar_distance", "Radar distance", "{{ value_json.rcm }}", "cm", "distance", "mdi:radar", true);
  v.push_back(disc("binary_sensor", "present", "Desk occupied", "{{ 'ON' if value_json.present else 'OFF' }}",
                   [](JsonDocument& c) { c["dev_cla"] = "occupancy"; c["exp_aft"] = 300; }));
  // attendance
  v.push_back(disc("binary_sensor", "clocked_in", "Clocked in", "{{ 'ON' if value_json.in else 'OFF' }}",
                   [](JsonDocument& c) { c["ic"] = "mdi:briefcase-clock"; }));
  sensor("today", "Worked today", "{{ value_json.today }}", "h", "duration", "mdi:timer-outline");
  sensor("week", "Worked this week", "{{ value_json.week }}", "h", "duration", "mdi:calendar-week");
  // compact text versions for the dashboard ("h:mm", clock times local 24 h, "—" when none today)
  sensor("clock_in", "Clock in", "{{ value_json.cin }}", nullptr, nullptr, "mdi:login", false, false);
  sensor("clock_out", "Clock out", "{{ value_json.cout }}", nullptr, nullptr, "mdi:logout", false, false);
  sensor("breaks_hm", "Breaks today", "{{ value_json.brk }}", nullptr, nullptr, "mdi:coffee", false, false);
  sensor("left_hm", "Left this week", "{{ value_json.lft }}", nullptr, nullptr, "mdi:timer-sand", false, false);
  // device / power
  v.push_back(disc("binary_sensor", "on_battery", "On battery", "{{ 'ON' if value_json.batt else 'OFF' }}",
                   [](JsonDocument& c) { c["ic"] = "mdi:battery-alert"; c["ent_cat"] = "diagnostic"; }));
  sensor("rssi", "Wi-Fi signal", "{{ value_json.rssi }}", "dBm", "signal_strength", nullptr, true);
  sensor("uptime", "Uptime", "{{ value_json.up }}", "s", "duration", nullptr, true);
  v.push_back(disc("binary_sensor", "camera_ok", "Camera", "{{ 'ON' if value_json.cam else 'OFF' }}",
                   [](JsonDocument& c) { c["dev_cla"] = "connectivity"; c["ent_cat"] = "diagnostic"; }));
  v.push_back(disc("binary_sensor", "sd_ok", "SD card", "{{ 'ON' if value_json.sd else 'OFF' }}",
                   [](JsonDocument& c) { c["dev_cla"] = "connectivity"; c["ent_cat"] = "diagnostic"; }));
  // command bus the device watches (diagnostic, read-only)
  v.push_back(disc("sensor", "cmdbus", "Command bus", nullptr, [](JsonDocument& c) {
    c["stat_t"] = "oam/office/cmdbus"; c["ent_cat"] = "diagnostic"; c["ic"] = "mdi:message-arrow-right"; }));
  // settings (two-way)
  auto number = [&](const char* key, const char* name, const char* tpl, float mn, float mx, float step, const char* unit, const char* icon) {
    v.push_back(disc("number", key, name, tpl, [&](JsonDocument& c) {
      c["cmd_t"] = String(CMD) + key; c["min"] = mn; c["max"] = mx; c["step"] = step; c["mode"] = "box";
      if (unit) c["unit_of_meas"] = unit; if (icon) c["ic"] = icon; c["ent_cat"] = "config"; }));
  };
  auto sw = [&](const char* key, const char* name, const char* tpl, const char* icon) {
    v.push_back(disc("switch", key, name, tpl, [&](JsonDocument& c) {
      c["cmd_t"] = String(CMD) + key; c["pl_on"] = "ON"; c["pl_off"] = "OFF"; c["ic"] = icon; c["ent_cat"] = "config"; }));
  };
  number("brightness", "Screen brightness", "{{ value_json.set.br }}", 5, 100, 5, "%", "mdi:brightness-6");
  sw("auto_brightness", "Auto-brightness", "{{ 'ON' if value_json.set.ab else 'OFF' }}", "mdi:brightness-auto");
  sw("dim_away", "Dim when away", "{{ 'ON' if value_json.set.da else 'OFF' }}", "mdi:monitor-shimmer");
  sw("camera_auto", "After-hours camera", "{{ 'ON' if value_json.set.ca else 'OFF' }}", "mdi:cctv");
  v.push_back(disc("select", "temp_unit", "Temperature unit on screen", "{{ value_json.set.tu }}", [](JsonDocument& c) {
    c["cmd_t"] = String(CMD) + "temp_unit"; c["ops"][0] = "F"; c["ops"][1] = "C"; c["ic"] = "mdi:thermometer"; c["ent_cat"] = "config"; }));
  number("office_start", "Office hours start", "{{ value_json.set.os }}", 0, 23.5, 0.5, "h", "mdi:clock-start");
  number("office_end", "Office hours end", "{{ value_json.set.oe }}", 0.5, 24, 0.5, "h", "mdi:clock-end");
  number("presence_cm", "Presence distance", "{{ value_json.set.pc }}", 30, 500, 10, "cm", "mdi:radar");
  sw("swap_keys", "Swap keys (CLOCK / SELECT)", "{{ 'ON' if value_json.set.sk else 'OFF' }}", "mdi:swap-horizontal");
  number("weekly_target", "Weekly target", "{{ value_json.set.wh }}", 1, 80, 1, "h", "mdi:target");
  v.push_back(disc("button", "snapshot", "Take snapshot", nullptr, [](JsonDocument& c) {
    c["cmd_t"] = String(CMD) + "snapshot"; c["pl_prs"] = "PRESS"; c["ic"] = "mdi:camera-iris"; }));
  // camera: last photo (retained); HA copies each photo to /media (automation oam_office_photos)
  v.push_back(disc("camera", "photo", "Last photo", nullptr, [](JsonDocument& c) { c["t"] = "oam/office/photo"; c["image_encoding"] = "b64"; }));
  v.push_back(disc("sensor", "last_photo", "Last photo taken", nullptr, [](JsonDocument& c) {
    c["stat_t"] = "oam/office/photo_meta"; c["val_tpl"] = "{{ value_json.date ~ ' ' ~ value_json.time ~ ' (' ~ value_json.why ~ ')' }}";
    c["json_attr_t"] = "oam/office/photo_meta"; c["ic"] = "mdi:image"; }));
  // OTA (v0.4.0): latest release is published (retained) by the release procedure, see docs/sop.md
  v.push_back(disc("update", "firmware_update", "Firmware", nullptr, [](JsonDocument& c) {
    c["stat_t"] = "oam/office/ota/state"; c["l_ver_t"] = "oam/office/ota/latest"; c["l_ver_tpl"] = "{{ value_json.v }}";
    c["cmd_t"] = String(CMD) + "ota"; c["pl_inst"] = "install"; c["dev_cla"] = "firmware"; c["ent_cat"] = "config";
    c["title"] = "Office Air Monitor firmware"; }));
  v.push_back(disc("sensor", "ota_latest", "Latest firmware", nullptr, [](JsonDocument& c) {
    c["stat_t"] = "oam/office/ota/latest"; c["val_tpl"] = "{{ value_json.v }}"; c["json_attr_t"] = "oam/office/ota/latest";
    c["ic"] = "mdi:package-up"; c["ent_cat"] = "diagnostic"; }));
  v.push_back(disc("sensor", "log", "Device log", nullptr, [](JsonDocument& c) {
    c["stat_t"] = "oam/office/log"; c["val_tpl"] = "{{ value_json.l[:250] }}"; c["ic"] = "mdi:text-box-outline"; c["ent_cat"] = "diagnostic"; }));
  return v;
}

static void putNum(JsonDocument& d, const char* k, float v, int dec, uint32_t atMs = 1) {
  if (isnan(v) || !atMs || (atMs > 1 && millis() - atMs > 30000)) d[k] = nullptr; else d[k] = serialized(String(v, dec));
}

String haStateMsg() {
  AirState a; PowerState p; NetState n; AttTotals t;
  { Lock l(gStateLock); a = gAir; p = gPwr; n = gNet; t = gAtt; }
  JsonDocument d;
  putNum(d, "co2", a.co2, 0, a.senMs); putNum(d, "pm1", a.pm1, 1, a.senMs); putNum(d, "pm25", a.pm25, 1, a.senMs);
  putNum(d, "pm4", a.pm4, 1, a.senMs); putNum(d, "pm10", a.pm10, 1, a.senMs); putNum(d, "t", a.tC, 2, a.senMs);
  putNum(d, "rh", a.rh, 1, a.senMs); putNum(d, "voc", a.voc, 0, a.senMs); putNum(d, "nox", a.nox, 0, a.senMs);
  putNum(d, "hcho", a.hcho, 0, a.senMs); putNum(d, "co", a.coPpm, 1, a.coMs); putNum(d, "lux", a.lux, 1, a.luxMs);
  d["present"] = a.radarOk && a.present;
  static const char* RS[] = {"none", "moving", "still", "moving+still"};
  d["rs"] = a.radarOk ? RS[a.radarState & 3] : "no data";
  if (a.radarOk && a.radarCm >= 0) d["rcm"] = a.radarCm; else d["rcm"] = nullptr;
  d["in"] = t.in;
  if (t.in && t.inSince) { time_t ts = t.inSince; struct tm g; gmtime_r(&ts, &g); char b[32]; strftime(b, sizeof b, "%Y-%m-%dT%H:%M:%S+00:00", &g); d["since"] = b; }
  else d["since"] = nullptr;
  d["today"] = serialized(String(t.todaySec / 3600.0f, 2)); d["week"] = serialized(String(t.weekSec / 3600.0f, 2));
  d["left"] = serialized(String(max(0, (int)t.leftSec) / 3600.0f, 2)); d["breaks"] = serialized(String(t.breaksSec / 3600.0f, 2));
  auto hm = [](int32_t sec) { sec = max(0, (int)sec); char b[12]; snprintf(b, sizeof b, "%d:%02d", (int)(sec / 3600), (int)(sec % 3600 / 60)); return String(b); };
  d["cin"] = t.lastInToday ? fmtLocal(t.lastInToday, "%H:%M") : String("—");
  d["cout"] = t.lastOutToday ? fmtLocal(t.lastOutToday, "%H:%M") : String("—");
  d["brk"] = hm(t.breaksSec); d["lft"] = hm(t.leftSec);
  d["batt"] = p.onBattery; putNum(d, "bv", p.v, 3); putNum(d, "bpct", p.pct, 0);
  d["rssi"] = n.rssi; d["up"] = millis() / 1000; d["heap"] = ESP.getFreeHeap(); d["rtt"] = n.haRttMs;
  d["fw"] = OAM_FW_VERSION; d["photos"] = gHealth.photos; d["cam"] = gHealth.camOk; d["sd"] = gHealth.sdOk;
  JsonObject s = d["set"].to<JsonObject>();
  s["br"] = gSet.brightness; s["ab"] = gSet.autoBrightness; s["da"] = gSet.dimWhenAway; s["ca"] = gSet.afterHoursCam;
  s["tu"] = gSet.tempF ? "F" : "C"; s["os"] = gSet.officeStartMin / 60.0f; s["oe"] = gSet.officeEndMin / 60.0f;
  s["pc"] = gSet.presenceMm / 10; s["wh"] = gSet.weeklyTargetH; s["sk"] = gSet.swapKeys;
  return msg(ST, d, false);
}

String haOtaStateMsg(bool inProgress, int pct) {
  JsonDocument d; d["installed_version"] = OAM_FW_VERSION; d["in_progress"] = inProgress;
  if (inProgress && pct >= 0) d["update_percentage"] = pct; else d["update_percentage"] = nullptr;
  return msg("oam/office/ota/state", d, true);
}

// state string of the command-bus sensor: {"k":key,"v":value,"id":ms}. Each id is applied once (kept in NVS).
void haApplyCommand(const String& s) {
  JsonDocument d; if (deserializeJson(d, s)) return;
  uint64_t id = d["id"] | 0ULL; String k = d["k"] | ""; String v = d["v"] | "";
  static Preferences pc; static bool open = false; if (!open) { pc.begin("oam_cmd", false); open = true; }
  if (!id || id == pc.getULong64("last", 0) || k == "noop") return;
  pc.putULong64("last", id);
  bool on = v == "ON"; float f = v.toFloat(); bool save = true;
  if (k == "brightness") gSet.brightness = constrain((int)f, 5, 100);
  else if (k == "auto_brightness") gSet.autoBrightness = on;
  else if (k == "dim_away") gSet.dimWhenAway = on;
  else if (k == "camera_auto") gSet.afterHoursCam = on;
  else if (k == "temp_unit") gSet.tempF = v != "C";
  else if (k == "office_start") gSet.officeStartMin = constrain((int)(f * 60), 0, 23 * 60 + 30);
  else if (k == "office_end") gSet.officeEndMin = constrain((int)(f * 60), 30, 24 * 60);
  else if (k == "presence_cm") gSet.presenceMm = constrain((int)f, 30, 500) * 10;
  else if (k == "weekly_target") gSet.weeklyTargetH = constrain((int)f, 1, 80);
  else if (k == "swap_keys") gSet.swapKeys = on;
  else if (k == "snapshot") { cameraSnapshot(); save = false; }
  else if (k == "ota") { if (v != "install") return; netRequestOta(); save = false; }
  else if (k.startsWith("cam_")) { cameraTune(k, v); save = false; }
  else if (k == "reboot") { if (v != "reboot") return; LOGI("HA", "reboot requested"); storageFlushNow(); vTaskDelay(pdMS_TO_TICKS(1500)); ESP.restart(); }
  else { LOGI("HA", "unknown command '%s'", k.c_str()); return; }
  if (save) cfgSave();
  LOGI("HA", "command %s = %s applied", k.c_str(), v.c_str());
  storageEvent("ha_cmd", "\"k\":\"" + k + "\",\"v\":\"" + v + "\"");
  if (!k.startsWith("cam_")) displayToast(k == "snapshot" ? "Snapshot" : k == "ota" ? "Firmware update..." : "Setting updated", C_CYAN);
}
