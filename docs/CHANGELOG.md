# Change log

> **Folders were reorganized on 2026-12-24.** Entries below keep the paths of their time: `waveshare-esp32-s3-lcd-2/firmware` is now `src/firmware`, `.../home-assistant` is `src/homeassistant`, `.../docs` is `docs`, `.../releases` is `output/releases`, `hardware/enclosure/stl` is `output/print`, `plan.md` / `progress.md` / `change.md` are `docs/PLAN.md` / `docs/STATUS.md` / `docs/CHANGELOG.md`. The first XIAO build (`archive/`) is only in Git, under the tag `pre-cleanup-2026-12-24`.

## 2026-12-25 — repository review
- Added `docs/README.md`: which documents are current and which are background.
- Corrected outdated text in the firmware, Home Assistant, case, SOP and vendor documents. Example: `Pebble_final_all_parts.stl` already contains the v7c head shell; the case README said v7b.
- Removed the office Wi-Fi name and the phone's device name from the current files and the screen preview.
- Added the MIT licence. Manufacturer files keep their own terms.
- Firmware source: comments only. It compiles; nothing was installed. Device and Home Assistant are unchanged.

## 2026-12-25 — new Arcade and Tower cases
- Arcade: new design with an S-curve in side view, a dark ribbon that carries the controls, and soft rounded cheeks.
- Tower: new design, a slim column with a narrow waist, twisted ribs and a petal-shaped face.
- Radio: design and print files unchanged. All three cases have new pictures.
- Both were checked in CAD (fit, assembly, overhangs) and sliced without supports. Not printed or fitted yet. The old versions are in Git history.

## 2026-12-25 — project number removed
- Removed the project number from titles, texts and file names. The case files are now `Pebble_Case.FCStd`, `Arcade_Case.FCStd`, `Radio_Case.FCStd` and `Tower_Case.FCStd`; the shapes are unchanged.
- Firmware source: the manufacturer shown in Home Assistant is now "DIY". It compiles, but it is not installed. The device shows the old text until the next update.

## 2026-12-25 — three optional cases
- Added the Arcade, Radio and Tower cases in `hardware/enclosure/optional-cases/`: FreeCAD, STEP, renders and the scripts that build them.
- Print files are in `output/print/optional-cases/`: one Bambu Studio project per case for the A1 mini, plus an STL per part.
- Checked in CAD and sliced without supports. Not printed or fitted yet.
- The Pebble case, firmware, device and Home Assistant are unchanged.

## 2026-12-24 — setup fixes after an outside review
- README: added pictures of the project.
- `config/secrets.example.json` was missing `ha.webhook_id`. A new device set up from it would never have appeared in Home Assistant.
- `tools/make_config.py` now stops with an error when that ID is missing, instead of writing an incomplete file.
- README: explained the after-hours camera and how to turn it off.
- No firmware, device or Home Assistant change.

## 2026-12-24 — repository cleanup
- Removed the unused XIAO ESP32S3 Sense build and the rest of `archive/` (84 files). Everything is still in Git under the tag `pre-cleanup-2026-12-24`.
- Moved the project into the standard folders `src/`, `hardware/`, `docs/`, `output/`; renamed the tracking files; added `docs/DECISIONS.md` and `AGENTS.md`.
- `tools/make_config.py` wrote to a folder that no longer existed; it now writes to `src/firmware/data/`.
- `platformio.ini`: removed the build folder of an old cloud container (`/home/claude/pio-ws`), which created `C:\home` on Windows.
- No firmware behaviour, device or Home Assistant change.

## 2026-10-16 — Phase 0 start
- Created the project skeleton: `readme.md`, `plan.md` (DRAFT), `progress.md`, `change.md`, `CLAUDE.md`, `.gitignore`, `config/secrets.example.h`, and the Git-ignored `config/secrets.local.h`.
- Saved a sanitized brief at `docs/brief.md` with the Wi-Fi password removed.
- Saved GitHub-hosted documentation, examples and CAD for the XIAO ESP32S3 Sense, OV5640 AF, SEN69C, SEN0466, VL53L0X, Adafruit 5752 and MAX17048 under `hardware/`. Added `hardware/source-index.md` and `docs/component-checklist.md`.
- Plan DRAFT v2 after interview round 1:
  - Display is now the 1.54" ST7789. The encoder is wired directly on D11/D12 (Sense JP1/JP2 cut) instead of the I2C encoder board, and VEML7700 auto-brightness is added.
  - Attendance buttons share one ADC ladder pin, and a USB-present sense pin is added.
  - Network route: office-PC relay over Tailscale. OTA goes over MQTT. AI usage comes from the CPA quota checks.
- Saved vendor PDFs, DXF and STEP files via the shell and Chrome. Added the SEN0466 wiki notes.
- Removed the Adafruit 5752 quad-encoder material (part rejected).
- Corrected the 3V3 rating from 700 mA (wiki) to 600 mA (schematic).
- Plan DRAFT v3 (round 2):
  - Network is Nabu Casa only, through the HA WebSocket API; office PC relay dropped. OTA comes from HA `/local` with secrets moved to NVS.
  - Attendance corrections are manual in HA, with no auto-close.
  - Photos are taken outside hours regardless of clock-in.
  - Encoder vs mic noise meter left as an open choice. Live audio listening was declined (eavesdropping, and out of brief scope).
  - Secrets files changed from `.h` to `.json`.
- Git not initialised yet. The shell on the PC can't delete files (Git needs to delete lock files), so `git init` waits for plan approval and a delete permission or a Windows-side Git.

## 2026-10-17 — Phase 1
- Steps 1–2 bench results recorded in `tests/phase1-results.md`. OV5640 autofocus is proven.
- Plan v4.1 (Umang asked to avoid resistors and capacitors):
  - IN/OUT buttons moved from one ADC ladder on D0 to separate pins D0/D3 with internal pull-ups.
  - USB-sense divider removed; USB loss is now detected through the MAX17048.
  - LCD RST tied to 3V3 with a software reset, and no CS pull-up.
  - Encoder uses internal pull-ups and the PCNT glitch filter.
  - Trade-off: USB-loss detection is slower (to verify in step 6).

## 2026-10-17 — Phase 1 step 6
- Added `env:hwtest6` (`step6_power.cpp`): MAX17048 register driver, battery ride-through, USB-loss detector (voltage step + charge rate with hysteresis), SD CSV log, LCD status, I2C health and bus-fault experiment.
- MAX17048 gauge #1 found faulty (it corrupts the I2C bus when powered) and was replaced with gauge #2. Step 6 passed. The encoder (step 4) is deferred.
- Added `env:hwtest7` (`step7_nabucasa.cpp`, `include/ca_isrg.h`): secrets LittleFS → NVS provisioning, Wi-Fi, NTP, TLS WebSocket to HA via Nabu Casa. Home test Wi-Fi added to `config/secrets.local.json` (Git-ignored).
- Phase 1 review written (`tests/phase1-review.md`). Encoder, ToF desk scenarios and the OV5640 green-line check are deferred by Umang.

## 2026-10-19: Waveshare ESP32-S3-LCD-2 + Phase 3 start
- Umang chose the Waveshare ESP32-S3-LCD-2 (no touch) to replace the XIAO. New self-contained folder `waveshare-esp32-s3-lcd-2/` (firmware, docs/pinout, docs/sop, docs/presence-sensor, schematic).
  - The sensors share the camera SCCB bus on GPIO21/16, because the board IMU sits at 0x6B, the same address as the SEN69C.
  - IN on GPIO18, OUT on GPIO43, LD2410C radar on GPIO44. The BOOT key switches pages.
- Presence moved to the LD2410C radar; the VL53L0X was removed (it was unreliable beyond about 20 cm).
- v0.2.1-ws:
  - fixed the false "on battery" with USB-host detection plus a 100 mV / 5 s rule on the board ADC; the SEN69C had been stopped by it;
  - per-device I2C error counts;
  - sensors now wait for the camera probe at boot.
- Phase 3 (v0.3.0-ws), HA backup skipped at Umang's request:
  - HA automation `oam_office_bridge` added: webhook to local MQTT, plus the command bus;
  - 42 MQTT-discovery entities;
  - dashboard "Office Air Monitor" created;
  - webhook id stored in `config/secrets.local.json` and the device NVS (`tools/make_config.py` passes `ha_webhook`).

## 2026-10-19 (evening): HA dashboard simplified, photos and live view in HA, OTA, battery % (fw 0.4.0 → 0.4.1-ws)
- Umang's 8-point request. Done:
  1. Graphs removed from the dashboard.
  2. Attendance reduced to Clock in / Clock out / Breaks / Left (week).
  3. All 12 air values in one card, updated every 2 s.
  4. Desk presence shown as Yes/No; Camera section with live view (start/stop) and snapshot.
  5. Not done: Claude/Codex usage (see Open).
  6. Every photo is copied into HA media and after-hours photos go to the phone.
  7. OTA.
  8. Battery % from the board ADC.
- Firmware 0.4.0:
  - Upstream data now uses HA's `webhook/handle` WebSocket command (allowed for non-admin users), so only one TLS session is needed.
  - Free heap minimum went from 31 KB to 66 KB.
  - State every 2 s with acknowledgements.
  - New discovery entities: desk, clock_in/out, breaks_hm, left_hm, battery, two MQTT cameras (photo, live_view), switch live, last_photo, update firmware_update, ota_latest.
  - Photos are XGA, streamed as base64 under the 256 KiB template cap.
  - OTA: HTTPS download from HA `/local/oam/`, SHA-256 and size checks, `verifyRollbackLater()` trial boot (valid after the first acknowledged state, or roll back after 10 min).
- Flashed 0.4.0 by USB (last planned USB upload).
- First OTA, 0.4.0 → 0.4.1: 1.46 MB in 28.7 s, confirmed 8 s after reboot.
  - 0.4.1 adds TCP no-delay, which cut photo upload from 8.7 s to 1.8 s, and puts the UTC time in the photo details.
- HA:
  - new automation `oam_office_photos` (`waveshare-esp32-s3-lcd-2/home-assistant/photos-automation.yaml`);
  - dashboard `/office-air-monitor` rewritten;
  - release file at `/config/www/oam/`;
  - retained `oam/office/ota/latest`.
- Verified: snapshot → HA media `office_air_monitor/2026-10-19/`; live view 23 frames in 29 s (~0.8 fps); auto-off.
- Added `tools/ota_release.py`, `docs/sop.md` §7 (OTA release procedure) and the `releases/` folder (Git-ignored).
- Open: the CPA key given is a client API key (CPA answered 401 "invalid management key"). The usage sensors need the management key.

## 2026-10-20: OV2640, rotary encoder, FreeCAD case v1 (fw 0.4.6 → 0.4.7-ws)
- Restored the 0.4.2–0.4.5 firmware changes into the PC source (they had only existed in a cloud container), then:
  - 0.4.6: camera auto-detect (OV5640 / OV2640 / OV3660) with per-model NVS tuning; rotary encoder on IO47/IO48 (PCNT), BOOT = click; on-device settings editor (9 settings, saved to NVS, synced to HA).
  - 0.4.7: camera diagnostic on init failure.
- Both built on Windows PlatformIO and installed **over the air**. Both confirmed (no rollback).
- OV2640 (U17, 75 mm flex) not detected: SCCB 0x30 NACK, ID 0xFF with XCLK running. SEN69C/CO/VEML fine on the same bus. Treated as a seating or flex fault.
- Encoder pins documented in `waveshare-esp32-s3-lcd-2/docs/pinout.md`. The SOP "do not use IO47/48" rule now allows the encoder.
- Waveshare 2D/3D package downloaded to `waveshare-esp32-s3-lcd-2/hardware/vendor/cad/` (STEP, DWG, PDF; large files Git-ignored) plus the dimension drawing.
- FreeCAD enclosure v1, "FLOAT 01 / Pebble": `hardware/enclosure/` (see README there).

## 2026-10-20 (evening): case v2, KY-040, OV2640 bus fault
- Encoder for testing is now a **KY-040 module** (CLK/DT on GPIO47/48, + on 3V3). No firmware change.
- OV2640 after reseating: detected once (PID 0x26), but no frames, and the shared SCCB/I2C bus then failed (SEN69C, CO and VEML lost). With the camera unplugged, all three sensors are back. So the OV2640 module or its flex loads the bus. XCLK set to 10 MHz for the tests (NVS).
- Enclosure v2 (Umang's review): base 88 × 64 × 18; short curved neck; MX switch plate cut-outs + keycaps; 4 mm hidden camera pinhole; VEML7700 and LD2410C mounted outside in pockets with header slots; SEN69C in the Sensirion snap-fit retainer (official STEP) as an outside pod; CO screwed on from outside; screen centred vertically with a 10 mm left border; ballast bay. 0 clashes. v1 STLs removed (in Git history).

## 2026-10-20 (late): KY-040 verified, enclosure v3
- KY-040 tested on GPIO47/48: one count per detent, correct direction.
- Camera: back to the OV5640 AF (78 mm flex) after the OV2640 loaded the shared bus.
- Enclosure v3: 20° tilt; screen cutout = active area 31.0 × 41.2; light sensor (16.5 sq) and LD2410C (16 × 22) flat on the face with snug 5-pin header slots only; OV5640 holder behind the 4 mm pinhole; SEN69C on 4 snap legs into its own side pockets (pocket geometry measured from the Sensirion STEP), retainer pod removed; CO screwed on outside; knob Ø20 moved forward. 0 clashes.

## 2026-10-22: screen pages, CLOCK/SELECT keys, knob fix, QSXGA photos (fw 0.4.7 → 0.5.0 → 0.5.1-ws)
- New `src/app/ui.cpp` / `ui.h`: six big-text pages (Air, Timesheet, AI usage, Presence, Settings, Device). They draw from a plain `UiModel`, so the same code renders on a PC (`firmware/tools/ui_sim/`, output in `docs/screens-0.5.1.png`). `display.cpp` now only fills the model and handles input. See `docs/screen.md`.
- Keys: the GPIO18 key is CLOCK (toggles IN/OUT; a second press within 4 s is ignored); the GPIO43 key is SELECT (hold 0.7 s = back). New setting "Swap keys", also in HA as `switch.oam_office_swap_keys`. `attPress(in)` is replaced by `attToggle()`.
- Knob: fixed "two clicks = one step". The 2- or 4-count click type is learned from long rests and saved in NVS `encCpd`; the count is re-aligned at every rest.
- AI usage: the screen shows what is left (100 − % used) plus reset countdowns. The device also subscribes to the four `sensor.ai_*_reset` sensors.
- Camera: JPEG buffers sized for QSXGA. Photos are QSXGA q25 on SD (about 285 KB). The HA copy is the first of photo / QXGA q30 / UXGA / XGA under 190 KB. A new NVS key `psz5` keeps the old XGA setting from applying. The "5MP" mode gave no frames (0.5.0 test), so 0.5.1 defaults to QSXGA.
- Released 0.5.0, then 0.5.1, over the air through HA. Both were confirmed with no rollback.
- Open: radar presence for 1–4 ft only (people sit behind Umang), see `progress.md`.

## 2026-10-29: sensor check, fw 0.5.2-ws (sensor fixes, brightness curve, camera 180 deg), HA www cleanup
- Sensor check against HA history 2026-10-22..29 and Umang's tests:
  - temperature 24.8 C vs Hue 24.5 C, light 21 lx vs Hue 18 lx: no offset needed;
  - CO2 and PM respond (breath -> 2,200 ppm; a puff -> PM2.5 1,131 for 20 s); NOx index 1 = clean baseline; VOC index ~100 = room average;
  - CO (SEN0466) reads 0 in normal air and showed 0.3 ppm during a match-smoke test (only a little smoke reached the sensors: VOC 107 -> 170, PM unchanged), so it responds;
  - HCHO starts at ~3 ppb after every power-on and climbs for 30-60 min before settling at 50-80 ppb.
- 0.5.2-ws:
  - T/RH "unknown" sentinels (163.84 C, 327.7 %) no longer get through (library already scales them, so the old thresholds missed them);
  - warm-up masks after the SEN69C starts: CO2 30 s, VOC 90 s, NOx until >= 1, HCHO 30 min ("--" on screen, unknown in HA);
  - backlight in perceived % with a gamma 2.2 curve (5 % = PWM 1/255, 25 % = 12, 50 % = 56, 100 % = 255); auto-brightness 5 + 0.4 x lux; dim-when-away 5 %;
  - camera turned 180 deg (vflip + hmirror), NVS `rot180`, HA command `cam_rot180` 0/1.
- Built in the cloud container (pioarduino from GitHub; `tool-scons` from the pioarduino GitHub zip + PyPI scons 4.11.1 wheel; proxy CA appended to the certifi bundles). Image 1,515,536 B.
- OTA 0.5.1 -> 0.5.2 through HA: confirmed 7 s after reboot, no rollback. Snapshot after the update is upright.
- HA: the 8 old release files (0.4.1-0.5.1) moved out of the public `www/oam/` into `/config/_to_delete_office_air_monitor/` for Umang to delete; `www/oam/` now holds only 0.5.2.

## 2026-10-29 (late): enclosure v7 (Umang's review of the v6 print)
- Head shell: screen window 34.0 x 44.2 at the glass + 45 deg bevel to 37.6 x 47.8 (top rows were hidden when viewed from above); camera hole now 6.0 -> 9.6 mm outward cone (the 6 -> 4 mm funnel cropped the picture); all vents closed (sides, top, floor); light/radar header slots 14.0 x 3.6 (were 13.3 x 3.15, Dupont housings would not go in) with 16.0 x 5.6 collars; floor openings match the new neck.
- Neck: two identical ~19 x 16 channels either side of a 7 mm centre rib (was 14.5 USB + 9 mm wires); pegs removed; all 4 neck screws on the centre line; old foot bosses removed.
- Base shell: USB exit 12.9 x 9 -> 18 x 12. Base plate: re-imported from its STEP (it was missing from the saved FCStd) and its 2 neck posts moved to the centre line.
- Checked: no clashes with the hardware models (the 5 mm3 display/grip-rib overlap is the intended press fit, unchanged from v6); all parts single valid solids; STLs watertight.
- New: `stl/Pebble_final_all_parts.stl` (v7, all 6), `stl/Pebble_v7_reprint_4_parts.stl`, STEP for the 4 changed parts, renders 01-11.

## 2026-10-29 (late): enclosure v7b — print overhangs + anti-tip tail
- Umang: the whole device tips backward; the face-down head prints badly at the rounded front edge and the window edge.
- Estimated centre of gravity (part volumes + rough hardware weights, ~165 g): ~47 mm high, only ~12 mm in front of the base's back edge (the sensors on the back cover hang behind the base).
- Base plate: added a tail (tongue through the USB notch under the cable, bridge, two 18 mm prongs to 44 mm behind the base). Balance point now ~53 mm inside the support. A clip-on collar round the neck was considered first but rejected: under a tipping load it would slide up the neck.
- Head shell: front perimeter 1.6 mm round -> 1.6 mm 30 deg chamfer; window bevel 45 -> 30 deg with a 2.0 mm glass border (35.0 x 45.2 / 37.1 x 47.3); camera cone 45 -> 30 deg (6.0 -> 8.1 mm).
- No clashes (except the intended display grip-rib press fit). STLs, STEP (head, base plate) and renders regenerated.

## 2026-10-29 (night): fw 0.6.0-ws — minimal anti-aliased screen
- Umang: text edges looked jagged, text too big, AI page too busy, no camera items on the screen.
- `ui.cpp` rewritten: plain black, grey labels, values in level colours, no cards/bars. Fonts are now anti-aliased Inter (SIL OFL) VLW fonts in `fonts_vlw.h` (13/17/17b/24b/32b px, 109 KB), generated by `firmware/tools/fonts/make_vlw.py`; the GFX FreeSans fonts are no longer used on the pages.
- AI usage: one half-circle gauge per service (Claude, Codex) of what is left, thin red/orange/green track, long white needle = 5 h, short blue needle = week, two numbers underneath; reset times removed.
- Settings list: "Night camera" removed (after-hours photos stay switchable in HA). Device page: camera, photo count and last-photo rows removed.
- Built in the cloud container (flash 1,575,375 B). OTA 0.5.2 -> 0.6.0 confirmed 7 s after reboot. Old 0.5.2 release moved to `/config/_to_delete_office_air_monitor/`.

## 2026-10-29/30: cleanup — fw 0.6.1-ws, HA dashboard, repo layout
- Firmware 0.6.1-ws: live view removed (camera task, net upload path, HA switch and camera, `cam_live_*` tuning); autofocus code and the ESP32-OV5640-AF library removed (no AF supply on this board); HA photo copy now tries QXGA q25 before q30. Photos stay QSXGA q25 on SD (best quality without the module's dash artefact).
- HA discovery trimmed: pm1, pm4, radar_state, desk, in_since, left, breaks, battery_voltage, battery, heap, ha_rtt, photos, firmware, live_view, live removed; lux and radar_distance now diagnostic.
- HA dashboard `/office-air-monitor` rebuilt with only the kept entities (Air, Attendance + desk + AI usage, Camera, Settings incl. Swap keys, Device). Old config backed up to `logs/ha-backup-2026-10-29/`; new config in `waveshare-esp32-s3-lcd-2/home-assistant/dashboard.json`.
- Repo: the XIAO build (firmware, Phase 1 tests, wiring, docs of parts no longer used) moved to `archive/`; `readme.md`, `CLAUDE.md`, Waveshare `README.md`, `home-assistant/README.md`, `docs/screen.md`, `docs/sop.md` brought up to date. Secret scan: no real secrets in Git history or tracked files.

## 2026-10-30: enclosure v7c — head shell only
- Umang (v7b print): the screen slips out of the 35.0 mm-wide window (the glass is ~35 × 48 mm), and the 8.1 mm camera hole makes the camera too visible.
- Head shell: window back to a tight, straight 32.0 × 41.7 mm opening (0.5 mm beside the 31 mm picture, top edge at the picture top = 2 mm glass frame, 0.5 mm below); camera hole back to the v6 size (6.0 mm at the lens, 4.0 mm at the face). Outer 30° front chamfer, closed vents, header slots and floor openings unchanged; no clashes.
- New print file `stl/Pebble_v7c_head_shell.stl`; `Pebble_final_all_parts.stl`, STEP and renders updated. The v7b 4-part reprint file moved to `archive/enclosure/`.

