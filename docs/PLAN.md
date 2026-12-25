# Office Air Monitor — Plan

> **Folders were reorganized on 2026-12-24.** Entries below keep the paths of their time: `waveshare-esp32-s3-lcd-2/firmware` is now `src/firmware`, `.../home-assistant` is `src/homeassistant`, `.../docs` is `docs`, `.../releases` is `output/releases`, `hardware/enclosure/stl` is `output/print`, `plan.md` / `progress.md` / `change.md` are `docs/PLAN.md` / `docs/STATUS.md` / `docs/CHANGELOG.md`. The first XIAO build (`archive/`) is only in Git, under the tag `pre-cleanup-2026-12-24`.

> **This plan was written for the first build (XIAO ESP32S3 Sense).** The hardware, pins, screen and software sections below are history. For the current device see [README.md](README.md) in this folder.

> **Changes since approval (all agreed with Umang; details in [CHANGELOG.md](CHANGELOG.md) and [DECISIONS.md](DECISIONS.md)):** controller moved from the XIAO ESP32S3 Sense to the Waveshare ESP32-S3-LCD-2 (2026-10-19); VL53L0X ToF replaced by the HLK-LD2410C radar; screen became six knob-turned pages instead of two; two keys = CLOCK (in/out) + SELECT; KY-040 knob; live view dropped (still photos only, 2026-10-29); autofocus not possible on this board; case = FreeCAD "Pebble" v7c with a base-plate tail against tipping.

> **Status: APPROVED v4** — approved by Umang 2026-10-16 22:12. Changes need Umang's approval and are logged in [DECISIONS.md](DECISIONS.md).
> All interview decisions are applied. Option A is chosen (mic removed, rotary encoder kept). Items marked **[VERIFY]** are proven by test in the phase named.
> Brief: [BRIEF.md](BRIEF.md) · Status: [STATUS.md](STATUS.md) · Sources: [source-index.md](../hardware/source-index.md) · Checklist: [component-checklist.md](component-checklist.md)

## 1. Goal

A compact desk device for Umang's office built on a XIAO ESP32S3 Sense. It covers:

- SEN69C + CO air quality
- IN/OUT attendance buttons
- a 1.54" two-page LCD with VEML7700 auto-brightness
- ToF desk presence
- an OV5640 autofocus camera for after-hours photos and a 1 fps live view
- microSD logging
- a dedicated HA dashboard reached **only through Nabu Casa**
- remote OTA
- USB-C power with battery ride-through
- a FreeCAD printed case

## 2. Decisions

| # | Topic | Decision |
|---|---|---|
| D1 | Core parts | XIAO ESP32S3 Sense (U14), OV5640 AF 78 mm (AT02, AF-capable), SEN69C (AX02), DFRobot SEN0466 **V1.1** (tested OK) |
| D2 | Display | 1.54" ST7789 240×240 SPI. Pins **GND VCC SCL SDA RST DC CS BL** (CS confirmed) |
| D3 | Battery | Ride-through with orderly shutdown. USB-C powers everything |
| D4 | Attendance | IN and OUT buttons, as many times as you like. **No automatic rules.** A missed or wrong clock-in/out is fixed **manually in HA**, which must be easy. Weekly target 40 h. America/New_York |
| D5 | Camera | Office hours **08:00–19:00**. Outside them, desk presence → photo, **even when clocked in** (simple rule). 10 min cooldown. Notification to Umang's phone. 1 fps live view |
| D6 | Network | **Nabu Casa only. Nothing installed or configured on the office PC.** No VPS. The home PC stays at home |
| D7 | AI usage | CPA quota checks (Claude Pro 5 h / 7 d, Codex on ChatGPT Plus 5 h / weekly) collected natively by HA |
| D8 | GitHub | `umangpawar007/office-air-monitor`, private |
| D9 | Encoder vs mic | **Mic removed from the build. Rotary encoder on D11/D12** (JP1/JP2 cut). No audio of any kind |
| D10 | Light sensor | VEML7700 (H06) for display auto-brightness |

## 3. Hardware (all from inventory, no purchases)

| Role | Part (ID) | Key facts |
|---|---|---|
| Controller | Seeed XIAO ESP32S3 Sense (U14) | 8 MB flash / 8 MB PSRAM. 3V3 from an **SGM6029 buck, Imax 600 mA** (schematic v1.1). Power path: VBUS via Schottky, battery via a P-MOSFET that switches off when USB is present |
| Camera | OV5640 AF "DC5640-AF 78MM" (AT02) | Powered by the Sense board's own 2.8 V and DVDD LDOs from VIN. **AF_VCC/AF_GND on connector pins 23/24.** PWDN/RESET are not GPIO-controlled |
| Air | SEN69C-SIN-T (AX02) | 3.15–3.6 V, 75 mA avg / 210 mA peak; I2C 0x6B ≤ 100 kHz. PM1/2.5/4/10, RH, T, VOC idx, NOx idx, HCHO ppb, CO2 ppm |
| CO | DFRobot SEN0466 V1.1 (AW01) | I2C 0x74–0x77 (DIP), <5 mA, 0–1000 ppm |
| Presence | VL53L0X (D29) | 0x29, 25° FoV, ~80 cm on a grey target |
| Light | VEML7700 (H06) | 0x10 |
| Display | 1.54" ST7789 240×240 (I02) | SPI, shared with SD |
| Buttons | R13-507 12 mm panel buttons (AO12): IN, OUT | — |
| Encoder | Bourns PEC11R-4215F (AU16) | 24 detents, push switch, 10 k pull-ups + RC filter |
| Battery gauge | Adafruit MAX17048 (AU06) | 0x36 |
| Battery | 250 mAh LiPo 502030 (T06) + JST-PH pigtail (AO19) | Soldered to the **BAT+/BAT− pads under the XIAO**. There is no JST on the XIAO |
| Storage | Lexar 32 GB microSD (AA04) | FAT32 |
| Test gear | XIAO PowerBread + INA3221 (AU01), KOWSI USB meter (I08) | — |

## 4. Board modification (decided: microphone removed)

- **Cut the JP1 and JP2 solder bridges** on the Sense board.
  - This disconnects the PDM microphone and frees **D11 = GPIO42** and **D12 = GPIO41** at the J4/J5 pads for the encoder.
  - Re-bridging JP1/JP2 reverses it.
- The firmware never configures I2S/PDM, so there is no audio of any kind.
- Exact cut location and photo instructions will be in the Phase 1 wiring sheet. I'll check the result before wiring.

## 5. Pin / bus map

**Pin map (v4.1, 2026-10-17 — no external resistors/capacitors):**

| XIAO pin | GPIO | Function | Notes |
|---|---|---|---|
| D0 | 1 | IN button | to GND, internal pull-up, software debounce |
| D1 | 2 | Encoder push-click | to GND, internal pull-up |
| D2 | 3 | LCD backlight PWM | strap pin used as output only |
| D3 | 4 | OUT button | to GND, internal pull-up |
| D4 / D5 | 5 / 6 | I2C 100 kHz | SEN69C 0x6B, CO 0x74, VL53L0X 0x29, VEML7700 0x10, MAX17048 0x36 (verified Phase 1) |
| D6 | 43 | LCD DC | — |
| D7 | 44 | LCD CS | driven high by firmware at boot |
| D8 / D9 / D10 | 7 / 8 / 9 | SPI SCK / MISO / MOSI | shared by SD (CS GPIO21) and LCD |
| D11 / D12 | 42 / 41 | Encoder A / B | after JP1/JP2 cut; internal pull-ups + PCNT glitch filter |
| — | — | LCD RST | tied to 3V3; software reset |

All 8 free GPIOs are used.

## 6. Power design

```
USB-C 5V ─► VBUS ─┬─ Schottky ─► VIN ─┬─► SGM6029 3V3 (600 mA) ─► ESP32-S3, SD, SEN69C, LCD, I2C sensors
                  │                   └─► Sense LDOs ─► OV5640 (+AF)
                  ├─► charger 110 mA ─► BAT pads ─► 250 mAh LiPo ─► MAX17048; P-MOSFET ─► VIN when USB absent
```

- **3V3 budget:** about 300 mA average. Short peaks could pass 600 mA. **[VERIFY Ph1]** with the INA3221 plus brown-out and reset-reason logging. If needed, the SEN69C moves to the owned AP2112K-3.3 LDO, which I'd propose to you first.
- **USB-loss detection:** no sense pin (v4.1). The MAX17048 voltage and charge-rate trend shows when the battery starts discharging. Detection is slower (seconds to about a minute) and is **[VERIFY Ph1 step 6]**.
- **Ride-through:**
  - On USB loss: camera to standby, SEN69C measurement stopped, backlight dimmed, "on battery" reported, SD flushed, state saved.
  - The device sleeps cleanly at 3.5 V or 15 min and wakes when USB returns. Buttons keep working until shutdown.
  - Run time is **measured**, not promised.

## 7. Software build path

- **One PlatformIO project**, Arduino core 3.3.x / IDF 5.5 via **pioarduino 55.03.312** (pinned).
  - App rollback is enabled in the core.
  - `Update` checks SHA-256.
- **Libraries (pinned):** Sensirion SEN69C 1.1.0, DFRobot_MultiGasSensor 3.0.0, Pololu VL53L0X, Adafruit VEML7700 2.1.6, Adafruit MAX1704X, LovyanGFX 1.2.33, ESP32Encoder 5.0.0 (option A), esp_websocket_client (IDF).
- **OV5640 AF:** esp32-camera native AF API (≥ 2.1.5) first, with the ESP32-OV5640-AF library as fallback. Chosen on Phase 1 evidence.
- **Partitions:** 8 MB flash = 2 OTA slots of ~3 MB + NVS + otadata + coredump.
- **No secrets inside the firmware image.**
  - Wi-Fi networks, the HA URL and the HA token are stored in **NVS**.
  - They are loaded once from a `oam_config.json` on the SD card, which the device imports and then deletes.
  - `tools/make_config.py` builds that file from the Git-ignored `config/` secrets. The firmware can therefore be hosted for OTA without leaking anything (§11).
- **Tooling:**
  - The shell on your PC is a Linux VM with no USB, and the PlatformIO registry is blocked there. Compile-checks in the VM use GitHub/PyPI packages **[VERIFY Ph1]**.
  - Upload/serial on Windows: **computer use still can't find VS Code by name even with it open**, so that access route needs fixing (§15).
  - `.pio` output is kept outside OneDrive.

## 8. Attendance

- IN and OUT can be pressed any number of times. A repeated IN while in, or OUT while out, is ignored with an on-screen note. Every press shows a confirmation.
- **Worked** = sum of IN→OUT segments. **Breaks today** = gaps between the day's first IN and last OUT. **Week** = Mon–Sun. **Left** = 40 h − week worked.
- **No automatic closing.** If you forget OUT, the segment stays open (the screen shows "IN since …") until you fix it in HA.
- **Record:**
  - The device keeps the **append-only event log** in NVS and SD JSONL, each event with a UUID and UTC time. Totals are computed from the log.
  - HA mirrors the events.
  - A reboot while IN stays IN. A segment crossing midnight is split per day. DST is handled by the TZ rule.
- **Editing in HA ("Attendance" card):**
  - **Today's events list** with times.
  - **Edit:** pick an event → change the time → Save.
  - **Add:** choose IN or OUT plus a date/time → Add.
  - **Delete:** pick an event → Delete.
  - Each edit is a correction event with a request ID. The device recomputes and shows the new totals at once, and the history stays traceable.
- **Clock:** NTP. Presses before the clock is valid are kept and timestamped once it syncs. "Clock not set" is shown, and no schedule-based photo is taken until then.
- ToF presence never changes attendance.

## 9. Camera, presence, schedule

- **Office hours** 08:00–19:00, editable in HA. **Days:** Mon–Fri by default, with weekends counted as outside hours. You can change both in HA.
- **After-hours photo:**
  - Clock valid → outside hours → ToF presence held for 5 s → autofocus → one JPEG → SD → HA camera entity → **notification with the image to the phone**.
  - Then a 10-minute cooldown, regardless of attendance state.
  - A master HA switch turns auto-photos off.
- **Snapshot:** an HA button takes one photo, saved to SD and shown in HA.
- **Live view:** an HA start/stop button opens a session of about 1 fps VGA JPEG over the device's HA connection to an HA camera entity. It auto-stops after 5 min. **[VERIFY Ph3]** the frame rate through Nabu Casa.
- **ToF limits:** distance only. Thresholds are tuned at your desk, including the empty-chair case.

## 10. AI usage

- **Source:** the CPA quota checks (local CLIProxyAPI). They report **account-wide plan limits**:
  - Claude: 5-hour % and 7-day %, with reset times.
  - Codex (ChatGPT Plus): 5-hour % and weekly %, with reset times.
- These come from provider endpoints the providers don't officially document, via CPA, and are labelled that way. Codex limits are not the same as ChatGPT chat limits.
- **Collector:** native HA. A REST call every 5 min uses the CPA management key from HA `secrets.yaml`. HA then exposes the values to the device like any other entity. "Stale" is shown after 20 min. No new service, no content collected. Whether CPA's % means used or remaining is verified in Phase 3.

## 11. Office → home connection (Nabu Casa only)

```
Device ─Wi-Fi (office)─► internet ─HTTPS/WSS─► <your>.ui.nabu.casa ─► HA (Pi) ─► local Mosquitto (MQTT discovery entities)
Home PC (LAN) ─► HA / Mosquitto / Samba (tools: OTA publish, tests)
```

**How it works:**

- The device keeps **one outbound secure WebSocket** to the HA WebSocket API through your Nabu Casa URL. It logs in as a dedicated **non-admin HA user `oam-device`** with its own long-lived token, which you can revoke at any time in HA.
- Nothing runs on the office PC, and no home port is opened. The office PC just provides Wi-Fi as it does now.

**Device → HA:** the device calls HA's `mqtt.publish` service, so all state, discovery and images land on your **local Mosquitto**. All entities are therefore standard **MQTT-discovery** entities, as the brief requires. Images are sent base64-encoded to an MQTT camera with `image_encoding: b64`.

**HA → device:**

- HA controls (buttons, settings, corrections) publish to local `oam/cmd/…` topics.
- An MQTT "command bus" sensor mirrors each command (JSON with a request ID).
- The device subscribes to that sensor and the settings entities through `subscribe_entities`, which is allowed for non-admin users.
- The request IDs make replays harmless.

**Settings sync:** the device applies a change, saves it to NVS and publishes the new state. Each setting has separate command and state topics, so there are no echo loops. Values resync after reconnect.

**Offline:**

- A bounded queue of 500 events is replayed in order with the original IDs and timestamps.
- The SD card keeps the full sensor history.
- The screen shows offline and stale data honestly.

**Remote OTA:**

1. `tools/ota_publish.py` runs on the home PC. It copies `firmware-<version>-<random>.bin` to HA `/config/www/oam/` through the Samba add-on, then sets the HA **MQTT update entity**'s latest version, SHA-256 and URL.
2. You press **Install** in HA. The device, if on USB, downloads `https://<nabu>/local/oam/<file>` into the inactive slot and checks size and SHA-256.
3. It reboots and must reconnect to HA within 60 s, or the **bootloader rolls back**.
4. Old images are removed from `www` afterwards.

The binary holds no secrets, so the unauthenticated `/local` hosting is acceptable. USB recovery stays documented.

**Verify in Phase 3:**

- `mqtt.publish` and `subscribe_entities` allowed for a non-admin user
- TLS to Nabu Casa from the ESP32
- the image message size
- WebSocket reconnect behaviour
- the end-to-end path from the office (also testable from home, since the route is internet-based either way)

## 12. Display (240×240) and Settings

```
Data page                         Settings page
┌────────────────────────┐        ┌────────────────────────┐
│Fri 10/16  14:32:07  ●● │        │ SETTINGS               │
│IN 08:41  today 5:38    │        │▸ Brightness      60 %  │
│Week 31:12  left 8:48   │        │  Auto-brightness  ON   │
│Breaks today 0:47       │        │  Dim when away    ON   │
│────────────────────────│        │  After-hours cam  ON   │
│CO2 612  PM2.5 4  CO 0  │        │  Temp unit        °F   │
│T 74.1°  RH 41%  HCHO12 │        │  ◂ Back                │
│VOC 98  NOx 1  PM10 6   │        └────────────────────────┘
│PM1 3  PM4 5  lux 220   │
│────────────────────────│
│Claude 5h 69% ↻23:00    │
│       7d 28% ↻Sun 03:00│
│Codex  5h 100% wk 81%   │
│desk ● present  upd 14:30│
└────────────────────────┘
```

- Exactly two pages.
- **Navigation:** turn the knob to switch pages or move the highlight, click to select, turn to change the value, click to confirm.
- Settings returns to Data after 30 s idle.
- All five settings are HA entities, synced both ways and saved in NVS.
- Missing, warming-up and stale values show as `--`.

**HA dashboard "Office Air Monitor"** (new; your old "Office Monitor" and the `office_air_uptime_*` entities are untouched). Sections:

- Air
- Attendance (state, today, week, breaks, events list + edit / add / delete)
- AI usage
- Desk & camera (presence, last photo, snapshot, live)
- Schedule (hours, days, auto-photo switch)
- Settings
- Device (connection, SD, battery, firmware update)

## 13. Storage

- `/log/air/YYYY-MM.csv` (1-min averages, 12 months)
- `/log/attendance.jsonl` (kept)
- `/img/YYYY-MM-DD/*.jpg` (30 days; oldest deleted first when below 10 % free)
- `/log/events.jsonl` (faults and boots)

Writes are buffered and flushed every 60 s and on events. SD faults are reported to HA while core functions continue.

## 14. Phases (pass/fail)

| Phase | Pass condition |
|---|---|
| **0** | Checklist complete, this plan approved |
| **1** Individual tests | Build + USB flash path working. Each part alone with evidence: OV5640 capture **and AF**; SD; SEN69C channels; CO; VEML7700; LCD + PWM; buttons/ladder; encoder + click after the JP1/JP2 cut; ToF scenarios; measured 3V3 current and peaks; ride-through time; **TLS WebSocket login to HA via Nabu Casa** |
| **2** Integrated bench | All functions together ≥ 4 h, no resets. Inputs < 100 ms under camera, SD and Wi-Fi load. Valid logs and images. Memory headroom recorded |
| **3** HA + OTA | Discovery entities and dashboard. Two-way settings including after reboot. Attendance edit, add and delete. Snapshot, after-hours photo, notification, live view. AI data with staleness. **Real OTA through Nabu Casa**, rollback tested, USB recovery documented |
| **4** Simulation | A scripted week (patterns, edits, DST, reboot, Wi-Fi/HA/SD/power loss) gives the expected totals with no duplicates |
| **5** Enclosure | SEN69C side-facing at the back, open air, below heat sources. FoV, ToF path, VEML window and USB/SD access clear. CAD checks pass and a test print fits |
| **6** Deployment | Real office operation verified or explicitly pending. Private repo release tagged |

## 15. What I still need from you

1. **VS Code access.** Computer use only finds apps that have a Start-menu entry, and your VS Code had none. I added a "Visual Studio Code" Start-menu shortcut, but the Claude app's app list hasn't refreshed yet. **Please quit and reopen the Claude desktop app once**, then I'll request VS Code access. Upload must happen on Windows, because the USB port is there.
2. **Approve this plan.** The HA user `oam-device` and its token are created in Phase 3, with an HA backup first.

## 16. Risks

1. 3V3 peak budget (600 mA). Measured first, with a mitigation ready.
2. OV5640 AF on a third-party module: proven first in Phase 1.
3. VL53L0X false presence (chair back).
4. **Nabu Casa as the only link:**
   - Live view frame rate and Nabu Casa fair use.
   - A Nabu Casa outage means the device runs offline, with its queue and SD.
   - The non-admin permission checks need verifying.
5. The AI quota data relies on undocumented provider endpoints through CPA.

## 17. Backlog

- CO2 recalibration helper
- SEN69C fan-cleaning schedule
- Attendance CSV export
