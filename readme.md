# Office Air Monitor (Project 27)

A desk device for Umang's office. It shows air quality, keeps a simple timesheet, shows Claude/Codex usage, notices when someone is at the desk, and takes a photo when someone is there outside office hours. Everything reports to the home Home Assistant through Nabu Casa.

**Current state (2026-10-29):** firmware **0.6.1-ws** on a Waveshare ESP32-S3-LCD-2, updated over the air from HA; case v7b printed. Details and open items: [`progress.md`](progress.md).

## Hardware
| Part | Use |
|---|---|
| Waveshare ESP32-S3-LCD-2 (2" 240×320 LCD, microSD, camera socket) | controller, screen, SD logging |
| Sensirion SEN69C | PM1–10, temperature, humidity, VOC/NOx index, HCHO, CO2 |
| DFRobot Gravity CO (SEN0466) | carbon monoxide |
| VEML7700 | light level for auto-brightness |
| HLK-LD2410C radar | desk presence |
| OV5640 camera (78 mm flex) | after-hours photos (fixed focus on this board) |
| KY-040 knob + 2 MX keys | pages / CLOCK in-out / SELECT |

## Layout
| Path | Contents |
|---|---|
| `waveshare-esp32-s3-lcd-2/firmware/` | PlatformIO project (env `oam_ws`), screen preview tool `tools/ui_sim`, font generator `tools/fonts` |
| `waveshare-esp32-s3-lcd-2/docs/` | `sop.md` (build, flash, OTA release), `pinout.md`, `screen.md`, camera and presence notes |
| `waveshare-esp32-s3-lcd-2/home-assistant/` | HA bridge and photo automations, `dashboard.json`, entity list |
| `hardware/enclosure/` | FreeCAD case (`P27_Pebble_Case.FCStd`), print files in `stl/`, STEP, renders, assembly notes |
| `hardware/` | Datasheets and vendor examples for the parts in use, `source-index.md` |
| `tools/` | `make_config.py` (secrets → device config), `ota_release.py` (OTA release file + payload) |
| `config/` | `secrets.example.json`; the real `secrets.local.json` is Git-ignored |
| `archive/` | The first build on the XIAO ESP32S3 Sense (kept for reference) |
| `logs/` | Local troubleshooting output (Git-ignored) |

## How it works (short)
- **Screen:** six pages turned with the knob (Air, Timesheet, AI usage, Presence, Settings, Device). CLOCK key = in/out, SELECT = settings.
- **HA link:** one TLS WebSocket through Nabu Casa as the non-admin user "IoT Devices"; an HA automation republishes to local MQTT (discovery entities under "Office Air Monitor"). Settings sync both ways.
- **Photos:** QSXGA on the SD card; HA gets the best copy under ~190 KB and files it under Media → office_air_monitor.
- **Updates:** OTA from HA (`update.oam_office_firmware_update`), with automatic rollback if the new firmware can't reach HA. Procedure: `waveshare-esp32-s3-lcd-2/docs/sop.md` §7.

## Tracking files
[`plan.md`](plan.md) (approved scope and phases) · [`progress.md`](progress.md) (status, next action) · [`change.md`](change.md) (dated changes) · [`CLAUDE.md`](CLAUDE.md) (rules for AI sessions)

## Secrets
Wi-Fi, HA token and webhook id live only in `config/secrets.local.json` (Git-ignored) and on the device in NVS. Never copy them into tracked files.
