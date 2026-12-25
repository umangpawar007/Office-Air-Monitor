# Firmware

PlatformIO project for the **Waveshare ESP32-S3-LCD-2** (non-touch). Current version: **0.6.1-ws**, in use since 2026-10-30.

Build with `pio run -d src/firmware` from the project root. Flashing, secrets, checks and updates over the air: [docs/sop.md](../../docs/sop.md). Wiring: [docs/pinout.md](../../docs/pinout.md).

## Source layout
| Path | Contents |
|---|---|
| `platformio.ini` | Build settings, env `oam_ws`, pinned library versions |
| `partitions_ws16.csv` | Flash layout: 16 MB with two update slots |
| `include/pins.h` | Pin map |
| `include/ca_isrg.h` | Root certificate for the Home Assistant connection |
| `src/app/main.cpp`, `app.h` | Start-up, shared settings and the version number |
| `src/app/net.cpp`, `ha.cpp` | Wi-Fi, Home Assistant connection, entities, updates over the air |
| `src/app/sensors.cpp`, `radar.cpp`, `camera.cpp` | Air, CO and light sensors; desk presence; photos |
| `src/app/attendance.cpp`, `clock.cpp` | Timesheet and time |
| `src/app/ui.cpp`, `display.cpp`, `input.cpp` | Screen pages, screen updates, knob and keys |
| `src/app/storage.cpp`, `cfg.cpp`, `log.cpp`, `power.cpp` | SD card, settings and secrets, log, USB and battery |
| `tools/ui_sim/` | Draws the screen pages on a Linux PC |
| `tools/fonts/` | Makes `fonts_vlw.h` from the Inter font |

## Hardware notes
- The OV5640 autofocus supply is not fitted on this board (R1/R2 NC), so focus is fixed.
- The battery charger current has not been checked. See the warning in [docs/pinout.md](../../docs/pinout.md).

## Version history
How each version worked at the time; later versions replace earlier ones. Dated details are in the [changelog](../../docs/CHANGELOG.md).

The first Waveshare version was ported from the XIAO ESP32S3 Sense build, which is kept in Git under the tag `pre-cleanup-2026-12-24`.

### v0.2.1-ws (2026-10-19) after the first bench run
- Fixed the false "On battery" while on USB:
  - USB-host detection comes first.
  - The board-ADC voltage rule now needs a 100 mV drop held for 5 s; it was 40 mV.
- The SEN69C no longer "drops" readings: it was being stopped by that false battery state. Read errors are now logged, and the count for each device appears in the health line.
- Removed the VL53L0X. Presence comes from the LD2410C only; the radar state and distance are shown on screen, with a 10 s hold before "empty".
- A sensor that stops answering is dropped quietly and re-probed every 60 s, instead of flooding the log with errors.

### v0.3.0-ws (2026-10-19): Phase 3 start
- The device publishes to HA through the webhook bridge: 42 MQTT-discovery entities under the device "Office Air Monitor".
- Settings sync both ways through the command bus, about 1 s round trip, verified.
- Dashboard "Office Air Monitor" created. See `../homeassistant/README.md`.

### v0.4.0-ws / v0.4.1-ws (2026-10-19): photos, live view, OTA, simpler dashboard
- **One TLS session:** data now goes to HA over the WebSocket (`webhook/handle`) instead of a second HTTPS session.
  Free heap minimum went from ~31 KB to ~66 KB.
- **State every 2 s** (was 30 s).
- **New entities:** Desk presence Yes/No; Clock in / Clock out / Breaks / Left as short text; battery % (estimated).
- **Photos:**
  - now XGA (~50 KB);
  - every photo goes to HA ("Last photo" camera);
  - an HA automation files each one under Media → `office_air_monitor/<date>/`;
  - after-hours photos are pushed to the phone.
- **Live view:** a switch in HA; ~0.8 fps VGA; auto-off after 5 min.
- **OTA:** HA update entity, SHA-256-checked download from HA `/local/oam/`, 10-min trial boot with automatic rollback.
  0.4.1 was the first release installed this way.
- **Battery % without the fuel gauge:** estimated from the board ADC voltage. A MAX17048 is still used if present.
- **0.4.1:** TCP no-delay on the WebSocket made photo upload 5× faster (8.7 s → 1.8 s); photo details now include the UTC time.

From now on firmware goes out by OTA (`docs/sop.md` §7). USB is only needed for recovery.

### v0.4.2 – v0.4.5-ws (2026-10-19/20)
- 0.4.2: "Device log" sensor in HA (the device's log lines, USB no longer needed); camera tuning commands from HA; AI usage (Claude/Codex) on the screen; no AF wait.
- 0.4.3: Wi-Fi power save off on USB (much faster uploads); JPEG q25 to hide the OV5640 green dashes (`docs/camera-green-lines.md`).
- 0.4.4: OTA TLS retry; live-view link statistics; 3 live frames in flight.
- 0.4.5: live view HVGA q30 (about 3 fps through Nabu Casa).

### v0.4.6 / v0.4.7-ws (2026-10-20): OV2640, rotary encoder
- Camera model **detected at boot** (OV5640, OV2640 or OV3660), each with its own saved tuning. OV2640 defaults: photo XGA q12, live HVGA q25.
- **Rotary encoder** (PCNT hardware counter, glitch filter) on IO47/IO48; BOOT = click. Data page → turn or click → Settings; turn = move, click = edit, turn = change, click = save. All 9 settings editable on the device and synced to HA.
- 0.4.7: camera diagnostic when init fails (bus scan, ID registers with XCLK running, retry at 10 MHz).
- 2026-10-20: the fitted OV2640 does **not** answer on the bus (0x30 NACK, ID 0xFF). Hardware: re-seat the flex / try another module.
- Source note: the 0.4.2–0.4.5 source had only lived in a cloud build container. It was rebuilt on the PC from the recorded patches and is now in this folder.

### v0.5.0 / v0.5.1-ws (2026-10-22): big paged screen, one CLOCK key, camera at QSXGA
- Six big-text pages, turned by the knob: Air, Timesheet, AI usage, Presence, Settings, Device. Values are coloured green, orange or red by level. Timesheet has bars for today and the week; AI usage has dials showing what is left. See `docs/screen.md` and `docs/screens-0.5.1.png`.
- Knob fix: one click = one step. The KY-040 type (2 or 4 counts per click) is learned automatically, default 2.
- The BOOT key cannot be reached in the case:
  - the GPIO18 key is CLOCK and toggles IN/OUT;
  - the GPIO43 key is SELECT (hold = back);
  - "Swap keys" in Settings or HA swaps them.
- Camera: photos at QSXGA 2560×1920 on SD; HA gets the best copy that fits under 190 KB (QXGA 2048×1536).
- Both releases were installed through HA OTA. The file was uploaded to `/config/www/oam/` through Chrome. Each was confirmed about 32 s after Install.

### v0.5.2 – v0.6.1-ws (2026-10-29)
- 0.5.2: SEN69C warm-up masks (CO2 30 s, VOC 90 s, NOx until valid, HCHO 30 min) and unknown-value filter; brightness on a gamma curve (5 % = faint); camera turned 180°.
- 0.6.0: minimal black screen with anti-aliased Inter fonts; AI page = two gauges (5 h and week needles); camera items removed from the screen.
- 0.6.1: live view and autofocus code removed; HA photo copy tries QXGA q25 first; unused HA entities dropped (PM1, PM4, radar target text, duplicate attendance/battery/diagnostic sensors, live view).
