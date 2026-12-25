# Office Air Monitor

A desk device for an office. It shows air quality, keeps a simple timesheet, shows Claude and Codex usage, notices when someone is at the desk, and takes a photo when someone is there outside office hours. Everything reports to Home Assistant through Nabu Casa.

**Status:** in use with firmware 0.6.1-ws. Details and open items are in [docs/STATUS.md](docs/STATUS.md). All documents are listed in [docs/README.md](docs/README.md).

<p align="center">
  <img src="hardware/enclosure/renders/01_front_3-4.png" alt="Front of the case" width="32%">
  <img src="hardware/enclosure/renders/02_rear_3-4.png" alt="Back of the case" width="32%">
  <img src="hardware/enclosure/renders/03_xray_front_3-4.png" alt="See-through view of the case" width="32%">
  <br><sub>3D model of the case: front, back and see-through</sub>
</p>

<p align="center">
  <img src="docs/screens-0.6.0.png" alt="The six screen pages" width="95%">
  <br><sub>The screen pages: preview from firmware 0.6.0, with example values</sub>
</p>

## Hardware

| Part | Use |
|---|---|
| Waveshare ESP32-S3-LCD-2 (2" 240×320 screen, microSD, camera socket) | controller, screen, SD logging |
| Sensirion SEN69C | PM1–10, temperature, humidity, VOC and NOx index, formaldehyde, CO2 |
| DFRobot Gravity CO (SEN0466) | carbon monoxide |
| VEML7700 | light level for automatic brightness |
| HLK-LD2410C radar | desk presence |
| OV5640 camera (78 mm flex) | after-hours photos, fixed focus on this board |
| KY-040 knob and 2 MX keys | pages, CLOCK in/out, SELECT |

Wiring: [docs/pinout.md](docs/pinout.md). Case and assembly: [hardware/enclosure/README.md](hardware/enclosure/README.md). Three optional case designs: [optional-cases](hardware/enclosure/optional-cases/README.md).

## Folder layout

| Path | Contents |
|---|---|
| `src/firmware/` | PlatformIO project, screen preview and font tools |
| `src/homeassistant/` | automations, dashboard and entity list |
| `hardware/enclosure/` | FreeCAD case, STEP files, renders |
| `hardware/vendor/` | datasheets, examples and CAD for the parts in use ([sources](hardware/source-index.md)) |
| `output/print/` | STL files ready to print |
| `docs/` | guides, status, decisions and history ([index](docs/README.md)) |
| `tools/` | device config builder and update release helper |
| `config/` | example secrets file; the real one is Git-ignored |

## Build and update

```powershell
pio run -d src/firmware
```

First USB upload, secrets, health checks and updates over the air: [docs/sop.md](docs/sop.md).

## How it works

- **Screen:** six pages turned with the knob: Air, Timesheet, AI usage, Presence, Settings, Device. See [docs/screen.md](docs/screen.md).
- **Home Assistant:** one encrypted connection through Nabu Casa as a non-admin user. An automation republishes the data to local MQTT, and settings sync both ways. See [src/homeassistant/README.md](src/homeassistant/README.md).
- **Photos:** full size on the SD card; Home Assistant gets the best copy under about 190 KB.
- **Updates:** installed from Home Assistant, with automatic rollback if the new firmware can't reach it.

## After-hours camera: on by default

If a camera is fitted, the device takes a photo when someone is at the desk for 5 seconds outside office hours. By default that means before 08:00, after 19:00 and at weekends, with at least 10 minutes between photos.

- **Where photos go:** the SD card. With the photo automation installed, Home Assistant also saves a copy and sends it to a phone.
- **Turn it off:** switch off **After-hours camera** (`switch.oam_office_camera_auto`) in Home Assistant.
- **Off from the first start:** set `afterHoursCam = false` in `src/firmware/src/app/app.h` before building, or leave the camera out.

Tell the people who share the room before you use it.

## Secrets

Wi-Fi details, the Home Assistant token and the webhook id live only in `config/secrets.local.json` (Git-ignored) and on the device. Never copy them into tracked files.

## Licence

[MIT](LICENSE) for the code, documents and case designs made for this project. Files from others keep their own terms:
- `hardware/vendor/`: manufacturer datasheets, libraries and CAD ([sources](hardware/source-index.md)), and the manufacturer models inside the FreeCAD files.
- The Inter font in the firmware: SIL Open Font License ([text](src/firmware/tools/fonts/Inter-LICENSE.txt)).

## Older versions

The first build on a XIAO ESP32S3 Sense is kept in Git under the tag `pre-cleanup-2026-12-24`.
