# Standard procedure: set up, flash, check and update

## 1. Open the project
- In VS Code: **File → Open Folder → `10-projects\iot-office-air-monitor\src\firmware`**.
- PlatformIO picks up `platformio.ini`. The default environment is `oam_ws`.
- Build output goes to `src/firmware/.pio/` (Git-ignored).
- Versions are pinned: pioarduino 55.03.312 (Arduino 3.3.12 / IDF 5.5) and fixed library commits in `platformio.ini`.

## 2. First upload / recovery (download mode)
1. Hold **BOOT**, plug in USB-C (or press RESET while holding BOOT), then release BOOT. The board appears as a USB serial COM port.
2. PlatformIO sidebar → `oam_ws` → **Upload**.
3. If the board stays in download mode afterwards, press **RESET** once.

## 3. Secrets (once per board, or after changing Wi-Fi or the token)
1. On the PC, copy `config/secrets.example.json` to `config/secrets.local.json` and put in the real values. This file is Git-ignored.
   - `webhook_id` must be the same as in the Home Assistant bridge automation (`src/homeassistant/bridge-automation.yaml`). For a new installation, make up a long random text and use it in both places.
2. Run `python tools/make_config.py`. It writes `src/firmware/data/oam_config.json`, which is also Git-ignored. If the webhook ID is missing, it stops with an error and writes nothing.
3. PlatformIO sidebar → `oam_ws` → Platform → **Upload Filesystem Image**.
4. On the next boot the firmware copies the file into NVS and **deletes it**.

Alternative: copy `oam_config.json` to the root of the microSD card. It is imported and deleted the same way.

Nothing secret is compiled into the firmware, and nothing secret is printed.

## 4. Everyday upload
- Use **Upload and Monitor** in the sidebar (`oam_ws`). Serial logs are written to `src/firmware/logs/`, which is Git-ignored.
- The serial port must be free. PlatformIO closes its own monitor for the upload.

## 5. What a healthy boot looks like (serial)
```
[I2C] SEN69C 1 | CO 1 @0x74 | VEML 1 | gauge 0 (battery voltage from board ADC)
[NET] Wi-Fi '<ssid>' in ~1100 ms, RSSI ...
[NET] clock set: ...
[HA] authenticated (HA 2026.x) in ~1000 ms
[HA] discovery sent via webhook (acknowledged)
[CAM] OV5640 ready, AF firmware loaded in ~4500 ms
[RADAR] ... frames, state ..., ... cm          (only with the LD2410C wired)
[HEALTH] {...} every 60 s
```
- `gauge 0` is fine: battery voltage and % come from the board's ADC. Presence comes from the radar.
- On the screen:
  - The top-right dots are HA/Wi-Fi (green = HA connected) and SD.
  - The knob turns the six pages; CLOCK key = IN/OUT, SELECT key = menus (`docs/screen.md`).

## 6. Checks after any hardware change
| Check | How | Pass |
|---|---|---|
| I2C devices | boot line `[I2C]` | every wired device shows 1 |
| Keys | press CLOCK; press SELECT on the Settings page | "CLOCKED IN" or "CLOCKED OUT" on screen; the settings list opens |
| Presence | sit at the desk / leave | "Desk: present / empty" follows within a few seconds |
| Photo (outside office hours) | presence held 5 s | `[CAM] afterhours photo saved` |
| Battery | unplug USB for 1 min | toast "On battery", `[PWR] USB lost`; replug → "USB power back" |
| HA link | `[HEALTH]` | `"ha":2`, `ha_rtt` tens of ms |

## 7. Release a firmware update over the air (no USB)
1. Raise `OAM_FW_VERSION` in `src/firmware/src/app/app.h` (for example `0.4.2-ws`). The device compares this text with the release.
2. Build `oam_ws`. Copy `firmware.bin` to `output/releases/oam_ws_<version>_<first 16 hex of sha256>.bin`
   (the folder is Git-ignored). `python tools/ota_release.py <firmware.bin> <version>` does this and prints the JSON for step 4.
3. Upload the file to HA `/config/www/oam/` with the File editor add-on (upload button). Claude can do this through Chrome: open the add-on page directly at its ingress URL, attach the file to the hidden `#uploadfile` input, then POST it to `api/upload` with path `/homeassistant/www/oam/`. Check that
   `https://<HA>/local/oam/<file>` downloads.
4. As an admin in HA → Developer tools → Actions → `mqtt.publish`:
   topic `oam/office/ota/latest`, retain **on**, payload `{"v":"<version>","url":"/local/oam/<file>","sha":"<sha256>","size":<bytes>}`.
5. `update.oam_office_firmware_update` now shows the new version. Press **Install** (dashboard → Device → Firmware).
6. Serial or the screen shows `[OTA] 20 % ... rebooting`, then `trial boot`, then `confirmed (HA link works)` within seconds.
   - If the new firmware cannot reach HA within 10 min, or it crashes, the board goes back to the previous firmware by itself.
   - A SHA or size mismatch aborts before anything is switched.
7. Delete old `.bin` files from `/config/www/oam/` now and then. Files there are public to anyone who knows the HA URL,
   so never put secrets in the firmware (they live in NVS).

OTA is refused on battery.

## 8. Do not
- Connect anything other than the encoder to IO47/48 (board IMU bus; the IMU at 0x6B clashes with the SEN69C).
- Reset the GPIO21/16 bus in code while the camera is attached.
- Commit `data/`, `logs/`, `output/releases/`, `config/secrets.local.json` or photos.
