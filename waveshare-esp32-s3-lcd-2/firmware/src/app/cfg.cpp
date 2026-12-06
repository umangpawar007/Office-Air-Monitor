// Settings and secrets in NVS. Secrets arrive once from oam_config.json (SD card or LittleFS image),
// are copied into NVS and the file is deleted. Nothing secret is compiled in or printed.
#include "app.h"
#include <Preferences.h>
#include <ArduinoJson.h>

Settings gSet;
static Preferences pSec;   // namespace "oam"     : wifi + HA (same keys as hwtest7)
static Preferences pSet;   // namespace "oam_set" : user settings

void cfgBegin() {
  pSet.begin("oam_set", false);
  gSet.brightness = pSet.getUChar("bright", gSet.brightness);
  gSet.autoBrightness = pSet.getBool("autoBr", gSet.autoBrightness);
  gSet.dimWhenAway = pSet.getBool("dimAway", gSet.dimWhenAway);
  gSet.afterHoursCam = pSet.getBool("camAuto", gSet.afterHoursCam);
  gSet.tempF = pSet.getBool("tempF", gSet.tempF);
  gSet.officeStartMin = pSet.getUShort("offStart", gSet.officeStartMin);
  gSet.officeEndMin = pSet.getUShort("offEnd", gSet.officeEndMin);
  gSet.officeDays = pSet.getUChar("offDays", gSet.officeDays);
  gSet.presenceMm = pSet.getUShort("presMm", gSet.presenceMm);
  gSet.weeklyTargetH = pSet.getUChar("weekH", gSet.weeklyTargetH);
  gSet.swapKeys = pSet.getBool("swapKeys", gSet.swapKeys);
  pSec.begin("oam", true);
  LOGI("CFG", "settings loaded; secrets: %d Wi-Fi, HA host %s, HA token %s, HA webhook %s", cfgWifiCount(),
       cfgHaHost().length() ? "set" : "missing", cfgHaToken().length() ? "set" : "missing", cfgHaWebhook().length() ? "set" : "missing");
}

void cfgSave() {
  pSet.putUChar("bright", gSet.brightness); pSet.putBool("autoBr", gSet.autoBrightness);
  pSet.putBool("dimAway", gSet.dimWhenAway); pSet.putBool("camAuto", gSet.afterHoursCam); pSet.putBool("tempF", gSet.tempF);
  pSet.putUShort("offStart", gSet.officeStartMin); pSet.putUShort("offEnd", gSet.officeEndMin);
  pSet.putUChar("offDays", gSet.officeDays); pSet.putUShort("presMm", gSet.presenceMm); pSet.putUChar("weekH", gSet.weeklyTargetH);
  pSet.putBool("swapKeys", gSet.swapKeys);
}

// Accepts {"wifi":[{"ssid","password"}...], "ha_host":"x.ui.nabu.casa", "ha_token":"..."} (ha_url also accepted).
// Keys that are absent keep their current NVS value, so a token can be added later with a small file.
bool cfgProvisionFromFile(fs::FS& fs, const char* path) {
  if (!fs.exists(path)) return false;
  File f = fs.open(path); JsonDocument d; DeserializationError e = deserializeJson(d, f); f.close();
  if (e) { LOGI("CFG", "%s: JSON error %s (file kept)", path, e.c_str()); return false; }
  pSec.end(); pSec.begin("oam", false);
  int n = -1;
  if (d["wifi"].is<JsonArray>()) {
    n = 0;
    for (JsonObject w : d["wifi"].as<JsonArray>()) {
      if (n >= 4) break;
      pSec.putString(("ssid" + String(n)).c_str(), w["ssid"] | "");
      pSec.putString(("pass" + String(n)).c_str(), w["password"] | "");
      n++;
    }
    pSec.putInt("nwifi", n);
  }
  String host = d["ha_host"] | "";
  if (!host.length() && d["ha_url"].is<const char*>()) { host = d["ha_url"].as<String>(); host.replace("https://", ""); host.replace("/", ""); }
  if (host.length()) pSec.putString("ha_host", host);
  if (d["ha_token"].is<const char*>()) pSec.putString("ha_token", d["ha_token"].as<const char*>());
  if (d["ha_webhook"].is<const char*>()) pSec.putString("ha_webhook", d["ha_webhook"].as<const char*>());
  pSec.end(); pSec.begin("oam", true);
  bool del = fs.remove(path);
  LOGI("CFG", "provisioned from %s: wifi=%d host=%s token=%s; file deleted=%s", path, n,
       host.length() ? "yes" : "unchanged", d["ha_token"].is<const char*>() ? "yes" : "unchanged", del ? "yes" : "NO");
  return true;
}

int cfgWifiCount() { return pSec.getInt("nwifi", 0); }
bool cfgWifi(int i, String& ssid, String& pass) {
  if (i >= cfgWifiCount()) return false;
  ssid = pSec.getString(("ssid" + String(i)).c_str(), ""); pass = pSec.getString(("pass" + String(i)).c_str(), "");
  return ssid.length() > 0;
}
String cfgHaHost() { return pSec.getString("ha_host", ""); }
String cfgHaToken() { return pSec.getString("ha_token", ""); }
String cfgHaWebhook() { return pSec.getString("ha_webhook", ""); }
