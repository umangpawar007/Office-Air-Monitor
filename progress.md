# Progress

**Checkpoint 2026-10-30 19:25 (America/New_York): finish plan complete. fw 0.6.1-ws on the board (OTA, confirmed 12 s after reboot); HA cleaned (41 project entities, 15 retired); repo pushed (f0b93b6, local = origin). Phase tables below are history.**

## Phase 1 status
| Task | Status | Evidence |
|---|---|---|
| Plan approved | ✅ 2026-10-16 22:12 | `plan.md` v4 APPROVED |
| Firmware project | ✅ | `firmware/` — pioarduino 55.03.312 (Arduino 3.3.12), `pins.h`, `partitions_oam.csv`, env `hwtest` |
| Compile in VM | ✅ | hwtest SUCCESS — RAM 17.8 %, flash 1,024,206 B / 3,407,872 B (30.1 %) |
| Compile on Windows (VS Code/PlatformIO) | ✅ | hwtest SUCCESS in 61 s; build dir `C:\Users\umang\.pio-workspaces\office-air-monitor` (outside OneDrive) |
| Git | ⚠️ 5 local commits not pushed (c4e4c56…92a878c) | private repo github.com/umangpawar007/office-air-monitor; last push c49f39f. Push via GitHub Desktop |
| hwtest step 1 | ✅ mostly PASS | see `tests/phase1-results.md`: board, PSRAM, SD, camera capture, AF firmware, Wi-Fi PASS; AF single-trigger + visual AF proof open; green line artefacts under investigation |
| Wiring sheet | ✅ | `docs/wiring.md` (steps 1–6) |
| Step 2 I2C sensors | ✅ PASS | SEN69C, CO, VL53L0X, VEML7700 — see `tests/phase1-results.md` |
| Step 3 LCD + backlight + auto-brightness + SD shared SPI + IN/OUT buttons | ✅ PASS | `tests/phase1-results.md`; LCD visually confirmed by Umang (plan v4.1: no R/C parts, USB sense moved to MAX17048) |
| Step 4 encoder | ⏸ deferred by Umang (2026-10-17) | `env:hwtest4` built; Sense board photo saved in `tests/evidence/` |
| Step 6 battery + USB-loss detection | ✅ PASS | ride-through 105 s without reset; gauge detects USB loss in <1 s; gauge #1 was faulty (replaced by Umang with gauge #2) — `tests/phase1-results.md` |
| Step 7 Wi-Fi + TLS WebSocket to HA via Nabu Casa | ✅ PASS (greeting; token login pending HA user) | `env:hwtest7`, secrets LittleFS→NVS |
| ToF desk scenarios, OV5640 artefact | ⏸ deferred by Umang | — |

## Findings
- esp32-camera inside Arduino core 3.3.12 ships `esp_camera_af.h` but **`CONFIG_CAMERA_AF_SUPPORT` is off** → native AF API unavailable in plain Arduino builds; using the ESP32-OV5640-AF library (as planned fallback).
- VM build tooling: PlatformIO registry blocked → platform/toolchain from GitHub (pioarduino); `tool-scons` built locally from the PyPI scons 4.11.1 wheel; only the esp32s3 part of the Arduino libs extracted (VM disk is small). Windows builds use the normal PlatformIO setup.
- Computer use reaches VS Code by its exe path (`...\Microsoft VS Code\code.exe`, click-only). Status-bar Build/Upload/Monitor buttons work.

## Push path
GitHub Desktop (granted to computer use, full tier) publishes/pushes the local repo. The Claude GitHub app has no repo access, so it isn't used.

## Phase 2 notes
- Umang approved Phase 1 close-out and Phase 2 (2026-10-17 12:32). Wi-Fi current with Wi-Fi connected: 250 mA (USB meter).
- HA user `IoT Devices` (`iot-devices`, non-admin) created by Umang; token "Office Air Monitor" stored in `config/secrets.local.json` only.
- Token check (2026-10-19): auth OK (HA 2026.10.2), non-admin, `subscribe_entities` allowed, `subscribe_trigger` denied (expected), **`mqtt.publish` DENIED (admin-only)** → Phase 3 needs a webhook→automation→MQTT path (proposal to Umang before Phase 3).
- Compile-checking now runs in the cloud container (pioarduino from GitHub, scons launcher), not the PC's VM.

## Phase 3 status (2026-10-19 evening)
- Firmware **0.4.1-ws** is on the board, installed **over the air**. USB is now for recovery only (`waveshare-esp32-s3-lcd-2/docs/sop.md` §7).
- HA:
  - dashboard simplified;
  - state every 2 s;
  - photos in HA media plus phone push for after-hours photos;
  - live view;
  - update entity;
  - battery % estimated from voltage.
- Heap minimum is 66 KB with a single TLS session (was 31 KB).

## Finish plan (agreed with Umang 2026-10-29) — keep it simple
1. **Sensors** — ✅ done 2026-10-29 (fw 0.5.2-ws, see `change.md`).
2. **Case, final pass** — ✅ v7b printed 2026-10-29; v7c head shell (tighter screen window, small camera hole) exported 2026-10-30 for reprint — only the head changes.
3. **Screen layout** — 0.6.0-ws built 2026-10-29: anti-aliased Inter fonts (`fonts_vlw.h` from `tools/fonts/make_vlw.py`), smaller text, AI page = 2 gauges with 2 needles (5 h white, week blue), camera removed from Settings and Device pages. Mockup `docs/screens-0.6.0.png`. Release file `releases/oam_ws_0.6.0-ws_ed895c150ecdfae1.bin` (sha ed895c15…, 1,602,256 B); installed by OTA 23:35, confirmed; Umang reviewing on the device (sensors unplugged at the moment).
4. **Cleanup + final code** — 2026-10-29/30:
   - fw 0.6.1-ws: live view and dead autofocus code removed (and the ESP32-OV5640-AF library); HA photo copy tries QXGA q25 first; 15 unused HA entities dropped from discovery. Release `releases/oam_ws_0.6.1-ws_5e20113b984bf918.bin` (1,597,776 B).
   - HA: `/office-air-monitor` dashboard rebuilt (backup of the old one in `logs/ha-backup-2026-10-29/`, new one in `waveshare-esp32-s3-lcd-2/home-assistant/dashboard.json`). 0.6.1 installed 2026-10-30; the 15 retired discovery configs cleared (none left in the entity registry).
   - Repo: XIAO build moved to `archive/`; readme, CLAUDE.md, Waveshare README, HA README, screen.md updated.
- Decisions 2026-10-29: radar stays as is for now; 6 pages stay; live view dropped, photos at best quality.
- Open camera items for step 2/4: strong pink tint and faint vertical lines in photos; Umang to confirm left/right is not mirrored.
- HA: Umang to delete the folder `/config/_to_delete_office_air_monitor/` in the File editor (old release files). Other non-project files in `/config` were left alone.
- OTA upload: the Chrome tool cannot attach files from the PC in this setup, so Umang uploads the `.bin` to `www/oam/` in the File editor; Claude does the SHA check, publish and install.

## Next action
- Nothing pending. Pick from the open items below when wanted. For any firmware change: build in the cloud container, `tools/ota_release.py`, Umang uploads the `.bin` to HA `www/oam/`, then publish + install (`waveshare-esp32-s3-lcd-2/docs/sop.md` §7).
- Verified 2026-10-30 on 0.6.1: snapshot → SD QSXGA q25 196 KB, HA copy QXGA q25 110 KB.

## Open items (not blocking)
- **Desk presence 1–4 ft only** (people sit behind Umang): set the LD2410C max gates to ~1.5 m and lower far-gate sensitivity with the HLKRadarTool app over Bluetooth (radar RX is not wired), then tune "Present within" at the desk.
- **Photos:** pink tint and faint vertical dashes come from this OV5640 module (`docs/camera-green-lines.md`); q25 is the best quality without stronger dashes. Autofocus can't work on this board (AF supply not fitted).
- **HA leftovers for Umang to delete (not created in this project phase):** folder `/config/_to_delete_office_air_monitor/` (old release files); the old "Office Monitor" dashboard and its `office_air_uptime_*` entities (all unavailable, from an earlier build).
- Attendance edit/add/delete from HA; a formal 4 h soak; LiPo charger current not verified (battery not used).
