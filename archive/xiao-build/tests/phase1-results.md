# Phase 1 — individual hardware test results

Evidence logs: `firmware/logs/` (Git-ignored, local). Photos: `tests/evidence/private/` (Git-ignored; they show the room/person).

## Step 1 — bare XIAO ESP32S3 Sense + OV5640 AF + microSD (2026-10-16, bench, home)
| Check | Result | Evidence |
|---|---|---|
| Build + USB upload (VS Code / PlatformIO, COM14) | **PASS** | Upload SUCCESS ~25 s; hard reset via RTS works after the first manual RESET |
| Chip / memory | **PASS** | ESP32-S3 rev 2, flash 8 MB, PSRAM 8 MB (8.36 MB free at boot) |
| microSD (8 GB card, FAT32) | **PASS** | mount OK, 7680 MB; 64 KB write 136–196 ms, read-back verify 65536/65536 |
| OV5640 detect + JPEG capture | **PASS** | PID 0x5640; UXGA 1600×1200 JPEGs 200–270 KB saved to SD and re-assembled on the PC (valid JPEG) |
| AF firmware download | **PASS** | `focusInit` rc=0 in ~4.0 s |
| AF continuous mode | **PASS** | focused (0x10) in 2.9–5.2 s |
| AF single trigger (0x3022=0x03) | **PASS** (run 1c) | focused (0x10) in 5.0 s when frames keep streaming during the AF cycle (run 1b failed because frames were not pulled while polling) |
| AF image proof (sharper after AF) | **PASS** (run 1c, static box ~40 cm) | centre Laplacian variance: released 7.9 → single-AF 24.8 → continuous 25.2 (≈3.1× sharper); text visibly crisp after AF |
| Image quality | **ISSUE** | faint green dashed column lines in darker areas, identical at XCLK 20/16/10 MHz (stripe metric 0.82–0.85) → not a clock/cable timing issue; suspected low-light sensor fixed-pattern noise. Also visible in bright areas in run 1c → not only low light. Next: test lower resolutions / RGB565 to separate sensor vs. JPEG/DVP cause |
| Orientation | note | image is rotated 90° vs. the desk; final orientation is set by the enclosure mount (+ vflip/hmirror) |
| Wi-Fi radio | **PASS** | scan 9–25 networks, strongest −43 dBm |
| I2C bus (empty) | PASS | 0 devices, as expected before wiring |
| Cosmetic | to fix | MAC prints 00:00… (read before Wi-Fi start) |

## Step 2 — I2C sensors on D4/D5 @100 kHz (2026-10-17 02:01, bench, home, ~9 lux room)
| Check | Result | Evidence |
|---|---|---|
| I2C scan | **PASS** | 0x10 (VEML7700), 0x29 (VL53L0X), 0x6B (SEN69C), 0x74 (CO, A0/A1 = 0/0) — no conflicts |
| SEN69C | **PASS** | reset/serial/start OK, FW 9.0, device status 0x00000000 (no faults), read error 0 every 5 s |
| SEN69C warm-up (matches datasheet) | observed | first reads return "unknown" sentinels: PM 6553.5 (0xFFFF) for <5 s, NOx 3277 for ~11 s, **CO2 32767 until ~26 s**, **HCHO 6554 until ~61 s**; VOC index ramps 0→74 over 100 s. Firmware must show these as "warming up", not as values |
| SEN69C readings (bench) | plausible | PM2.5 1.8 µg/m³, RH 46.7 %, T 26.7 °C (falling as self-heat settles), CO2 386→501 ppm (rising, person nearby), HCHO 2 ppb, NOx index 1 |
| CO SEN0466 | **PASS** | type=CO, 0 ppm in clean room air, board temp 28 °C, temperature compensation on |
| VL53L0X | **PASS** (bus/ranging) | continuous 100 ms, 18–27 mm (sensor faces a close surface on the bench). Desk-presence scenarios come later at real placement |
| VEML7700 | **PASS** | ID 0xC481; gain×1/IT 100 ms → 7–9.6 lux (dark room at 2 AM); one sample read 1.0 lux → watch for outliers, use median filter |
| Libraries | note | Adafruit VEML7700 lib dropped (it pulls SSD1306/GFX deps from the registry); a 10-line register driver is used instead |

## Step 3 — LCD + SD on shared SPI + IN/OUT buttons (2026-10-17 02:26, bench) — no external R/C parts
| Check | Result | Evidence |
|---|---|---|
| SD on the LCD's SPI bus | **PASS** | mounted after LCD init, write 16 B, read back OK |
| Backlight PWM sweep | **PASS** | 0→255 in 6 steps; visually confirmed by Umang |
| LCD image (colours, text, 240×240 edges) | **PASS** | Umang confirmed: R/G/B/W correct, text sharp and upright, yellow border visible on all 4 sides (offsets 0/0, invert on) |
| IN button (D0, internal pull-up) | **PASS** | press → `IN` once, release → `none`; no bounce counts |
| OUT button (D3, internal pull-up) | **PASS** | press → `OUT` once, release → `none`; no bounce counts |
| VEML7700 → backlight auto-brightness | **PASS** | lux 1.9–15.3 → BL 23–50/255; Umang confirmed dimming within ~1 s when covered |

## Step 6 — battery ride-through + USB-loss detection (2026-10-17 11:00–12:02, bench, home) — `env:hwtest6`
Setup: 250 mAh LiPo on XIAO BAT+/BAT− (underside); Adafruit MAX17048 (5580) battery JST in parallel on the same cell, I2C on D4/D5, VIN 3V3. Load during test: SEN69C measuring, LCD backlight 160/255, Wi-Fi scan every 30 s.

| Check | Result | Evidence |
|---|---|---|
| MAX17048 gauge #1 (version 0x11) | **FAIL — faulty part** | as soon as the gauge chip had battery power it corrupted the shared bus: every address ACKed (126/126), VEML returned `e2e2`, VL53L0X NACK, SEN69C read err 270; gauge alone on the bus did the same and later read 1.45 V on a 4.18 V cell. Bus fully healthy with its SDA/SCL removed. Wiring checked correct (blue SDA, yellow SCL, VIN 3V3). Part set aside, labelled faulty |
| MAX17048 gauge #2 (version 0x12) | **PASS** | alone: scan = 0x36 only (read- and write-probe); with all sensors: scan = 0x10 0x29 0x36 0x6B 0x74, all IDs/reads OK, including after write-probe scans and a 9-clock bus recovery |
| Gauge readings | **PASS** | 4.185 V, SoC 97.7 % (on USB, cell nearly full); HIBRT disabled so VCELL/CRATE update continuously |
| Ride-through (USB unplugged 105 s) | **PASS** | no reset: uptime continuous t=9 → 308 s, one boot only; display stayed on; SD logged every second |
| USB-loss detection (gauge voltage-step detector) | **PASS** | ground truth (USB host SOF) lost at t=173 s → gauge flagged BATTERY at t=173 s (same second); USB power back flagged at t=277 s, 1 s *before* the PC re-enumerated (278 s). No false toggles with the hysteresis/hold-off version |
| Supply current (USB meter, 5 V) | observed | ~300 mA with all sensors, LCD, Wi-Fi scans and a near-full battery topping up |
| microSD | note | failed to mount after rewiring (11:46–11:57); reseating the card fixed it |
| Detector v1 (charge-rate alone) | fixed | chattered BATTERY/USB every second because CRATE is a slow average; v2 uses the voltage step as primary signal, CRATE only to confirm, 10 s hold-off |

Firmware lessons for Phase 2: never trust a single I2C probe at boot (retry/recover the bus), keep the gauge out of hibernate, use the voltage-step detector.

## Step 7 — secrets provisioning, Wi-Fi, TLS WebSocket to HA via Nabu Casa (2026-10-17 12:14–12:25, home Wi-Fi) — `env:hwtest7`
Secrets path: `config/secrets.local.json` → `firmware/data/oam_config.json` (both Git-ignored) → PlatformIO *Upload Filesystem Image* → firmware copies it into NVS on first boot and deletes the file. No secret is compiled into the firmware and none is printed. The test reads HA's `auth_required` greeting only; no credentials are sent to HA.

| Check | Result | Evidence |
|---|---|---|
| Provisioning LittleFS → NVS, file deleted | **PASS** | after a later firmware-only reflash the device booted with `cfg=NVS` (file gone, NVS values kept) |
| Wi-Fi (home network, test only) | **PASS** | connected in 1.2 s, RSSI −47…−50 dBm |
| NTP time (needed for certificate dates) | **PASS** | valid time before the first TLS attempt |
| TLS to `<nabu>.ui.nabu.casa:443`, certificate verified | **PASS** | verified against the public ISRG Root X1/X2 (`include/ca_isrg.h`), no insecure mode |
| WebSocket upgrade `/api/websocket` + first frame | **PASS** | `HTTP/1.1 101`, text frame `{"type":"auth_required","ha_version":"2026.10.1"}`; matches HA's own version (read in Chrome) |
| Repeatability | **PASS** | 6 of 7 sessions OK (one at a 60 s interval); the only failure was the very first attempt after provisioning (reason not captured; firmware now waits for NTP and logs the reason). After the fix: first attempt OK |
| Timing | observed | TLS + upgrade + first frame 547–2829 ms (typical 0.55–0.7 s) |
| Memory | observed | free heap 259–263 KB; lowest ever 204.8 KB during TLS (≈58 KB per TLS session); PSRAM unused |
| HA login with token | **not done (needs your approval)** | requires the non-admin HA user `oam-device` + long-lived token. Creating it is an HA change (plan: Phase 3, after an HA backup) |

HA read-only check (Chrome, ~12:22): HA 2026.10.1, MQTT integration loaded, no `oam-device` user yet; the older `office_air_uptime_*` entities (58) are present and untouched.
