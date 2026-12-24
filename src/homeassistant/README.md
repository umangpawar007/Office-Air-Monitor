# Home Assistant side (Phase 3)

## How data moves (v0.4.x)
```
Device ──one TLS WebSocket (user "IoT Devices", non-admin, via Nabu Casa)──► HA
   │  up:   {"type":"webhook/handle"} ─► automation "Office Air Monitor – bridge" ─mqtt.publish─► local Mosquitto
   │                                                        └─► MQTT discovery entities (device "Office Air Monitor")
   │  down: subscribe_entities ◄── sensor.oam_office_cmdbus ◄── bridge ◄── oam/office/cmd/<key>  (settings, snapshot,
   │                          ◄── sensor.oam_office_ota_latest (release info for OTA)               ota install)
   └─ OTA:  HTTPS GET /local/oam/<release>.bin (only while updating; the WebSocket is closed first)
```
- **Why a webhook:** HA only lets admin users call `mqtt.publish` (checked 2026-10-19). The device's user stays non-admin.
- **Why over the WebSocket:** HA's `webhook/handle` WebSocket command is open to non-admin users. Using it removed the second
  TLS session (the HTTPS POST). Free heap minimum went from ~31 KB to ~66 KB, which made photo upload possible.
- **The bridge only republishes** `oam/office/*` and `homeassistant/*/oam_office*` topics. Anything else is ignored.
- **Device → HA:**
  - discovery (retained, once per boot);
  - state JSON on `oam/office/state` **every 2 s** (next one only after HA acknowledged the last);
  - photos (base64 JPEG, retained) on `oam/office/photo` with details on `oam/office/photo_meta`;
  - OTA status on `oam/office/ota/state` (retained).
- **HA → device:** a control publishes `oam/office/cmd/<key>` → the bridge wraps it as `{k, v, id}` on the retained
  `oam/office/cmdbus` → the device applies each id once (remembered in NVS). Round trip is about 1 s.
- **Missing data:** sensors go `unavailable` after 300 s without data (`expire_after`).

## Photos
- **Taken:** "Snapshot" button, or the after-hours rule (outside office hours, someone at the desk for 5 s, 10-min cooldown).
- **Size (fw 0.5.1):**
  - The SD card keeps the full QSXGA 2560×1920 JPEG at q25, about 285 KB.
  - HA templates are capped at 256 KiB, so HA takes at most 190 KB of JPEG.
  - HA gets the largest copy that fits: QXGA 2048×1536 q30 (about 130 KB, verified 2026-10-22), else UXGA, else XGA.
  - `sensor.oam_office_last_photo` attributes `ha` / `ha_bytes` say which copy HA got.
  - The OV5640 "5MP" 2592×1944 mode gave no frames on this board.
- **Where:**
  - SD card: `/img/<date>/<HHMMSS>_<why>.jpg` on the device;
  - `camera.oam_office_photo` ("Last photo");
  - automation **"Office Air Monitor – photos"** (`photos-automation.yaml`) saves each one to
    `/media/office_air_monitor/<date>/<HHMMSS>_<why>.jpg`, which appears in **Media → My media → office_air_monitor**;
  - after-hours photos are also pushed to the phone (`notify.mobile_app_sm_s908u1`) with the picture.
- The device cannot serve its SD card to HA (it only connects out), so HA keeps its own copy of every photo the device sends.
- Upload takes about 1.8 s for 50 KB.

## OTA (firmware updates without USB)
- `update.oam_office_firmware_update`:
  - installed version comes from the device;
  - latest version comes from the retained `oam/office/ota/latest` `{"v","url","sha","size"}`.
- **Install:** the device closes its WebSocket, downloads `https://<HA>/local/oam/<file>.bin`, checks size and SHA-256 while writing the
  other app slot, and reboots.
- **Trial boot:** the new firmware must reach HA and get a state message acknowledged within 10 min, else it rolls back
  to the previous one. A crash or reset before that also rolls back (bootloader).
- Verified 2026-10-19: 0.4.0 → 0.4.1 in 28.7 s for 1.46 MB, confirmed 8 s after reboot.
- Publishing a release: `../../docs/sop.md` §7.

## Entities (`*.oam_office_*`, fw 0.6.1)
| Group | Entities |
|---|---|
| Air | co2, pm25, pm10, temperature, humidity, voc, nox, hcho, co; lux (diagnostic) |
| Desk | binary present ("Desk occupied"); radar_distance (diagnostic) |
| Attendance | binary clocked_in; clock_in, clock_out (HH:MM); breaks_hm, left_hm (h:mm); today, week (hours, for history) |
| Camera | camera photo ("Last photo"), button snapshot, sensor last_photo |
| Settings (two-way) | number brightness, office_start, office_end, presence_cm, weekly_target; switch auto_brightness, dim_away, camera_auto, swap_keys; select temp_unit |
| Device | binary on_battery, camera_ok, sd_ok; rssi, uptime, log (diagnostic); update firmware_update |
| Plumbing (needed) | sensor cmdbus (commands to the device), sensor ota_latest (release info) |

Retired in 0.6.1 (discovery configs cleared): pm1, pm4, radar_state, desk, in_since, left, breaks, battery_voltage, battery, heap, ha_rtt, photos, firmware, camera live_view, switch live.

## Battery % without a fuel gauge
- The board only measures VBAT/3 on GPIO5; it has no fuel-gauge chip.
- The firmware turns the voltage into % using a typical LiPo resting-voltage curve (3.27 V = 0 %, 4.20 V = 100 %), smoothed over ~20 s.
- Expect ±10 %, and it reads high while charging on USB.
- A MAX17048 is still used automatically if one is on the bus.

## Dashboard (`/office-air-monitor`), rebuilt 2026-10-29
Saved in `dashboard.json` (restore: Dashboard → ⋮ → Edit → Raw configuration editor, paste). Sections: Air (9 values), Attendance + At desk + AI usage, Camera (last photo, Snapshot, time, All photos), Settings (all two-way settings), Device (firmware update, Wi-Fi, uptime, SD, camera, on battery, log).

## AI usage on the screen (0.5.0)
The device subscribes to `sensor.ai_claude_5h`, `_week`, `sensor.ai_codex_5h`, `_week` (% used) and shows what is left on two gauges (fw 0.6.0; the `_reset` sensors are no longer shown).

## Still to do in Phase 3
- AI usage (Claude/Codex) from CLIProxyAPI. This needs the CPA **management** key; the key given on 2026-10-19 is a client key, and CPA answered 401.
- Attendance edit / add / delete from HA.
