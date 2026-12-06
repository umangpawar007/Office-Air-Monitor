# Phase 1 review — individual hardware tests

**Date:** 2026-10-17 · **Bench:** home · **Firmware:** `firmware/` envs `hwtest1`–`hwtest7` (pioarduino 55.03.312 / Arduino 3.3.12) · Detailed evidence: [`phase1-results.md`](phase1-results.md)

## Result per pass condition (plan §14, Phase 1)

| Pass condition | Status | Evidence / note |
|---|---|---|
| Build + USB flash path | ✅ PASS | VS Code/PlatformIO on Windows, COM14; logs via `log2file` |
| OV5640 capture **and AF** | ✅ PASS | UXGA JPEG to SD; AF single + continuous; centre sharpness 7.9 → 24.8/25.2 (3.1×) |
| SD | ✅ PASS | 8 GB FAT32, write/read verify; also on the LCD's shared SPI bus |
| SEN69C channels | ✅ PASS | all channels; warm-up sentinels recorded (CO2 ~26 s, HCHO ~61 s) |
| CO (SEN0466) | ✅ PASS | 0 ppm clean air, temperature compensation on |
| VEML7700 | ✅ PASS | ID OK; occasional outlier → median filter in Phase 2 |
| LCD + PWM backlight | ✅ PASS | colours/edges confirmed by you; auto-brightness from VEML |
| Buttons | ✅ PASS | IN (D0) / OUT (D3), internal pull-ups, no bounce counts (v4.1: no ladder, no R/C parts) |
| Encoder + click after JP1/JP2 cut | ⏸ **deferred by you** | firmware `hwtest4` ready; board photo saved; cut not done |
| ToF scenarios | ⏸ **deferred by you** | VL53L0X bus/ranging PASS (step 2); desk scenarios not run |
| 3V3 current and peaks | ◐ partial | USB meter ≈ 300 mA at 5 V (all sensors, LCD, Wi-Fi scans, near-full battery). No brown-out resets seen in any test (reset reasons only power-on / USB). Peak measurement with INA3221 not done; your Wi-Fi-connected reading pending |
| Ride-through | ✅ PASS | 105 s unplugged, no reset; full run time to be measured in the Phase 2 soak |
| USB-loss detection (v4.1, no sense pin) | ✅ PASS | MAX17048 voltage-step detector: loss flagged in the same second, return 1 s before the PC re-enumerated, no false toggles |
| TLS WebSocket **login** to HA via Nabu Casa | ◐ partial | TLS (certificate verified) + WebSocket + HA greeting PASS from home Wi-Fi, 0.55–0.7 s typical. **Token login needs the `oam-device` HA user** (see decision 1) |

## Issues found and how they were closed
1. **MAX17048 gauge #1 faulty** — jammed the shared I2C bus whenever powered. Replaced with gauge #2 (works). Faulty part set aside.
2. **microSD stopped mounting after rewiring** — reseating the card fixed it.
3. **AF single-shot stuck** — frames must keep streaming during the AF cycle (fixed in firmware pattern).
4. **USB-loss detector chatter** (charge-rate is a slow average) — fixed with voltage-step + hysteresis + hold-off.
5. **I2C robustness** — Phase 2 firmware will retry/recover the bus at boot and never trust a single probe.

## Open items carried to later phases (agreed to ignore for now)
- OV5640 faint green dashed lines (not clock-related; resolution/RGB565 test later).
- Image rotated 90° — set by the enclosure mount + vflip/hmirror.
- Encoder (JP1/JP2 cut) and ToF desk scenarios — when you want them.
- Office network (IOT_SPOT) end-to-end test — Phase 3/6 (route is internet-based, so the home result is representative).

## Decisions needed before Phase 2
1. **HA user `oam-device` (non-admin) + long-lived token.** Needed for the real login test and everything after. Plan says Phase 3 with an HA backup first; I can do it at the start of Phase 2 instead (backup → create user → token stored only in `secrets.local.json`) if you approve.
2. **Approve Phase 2** (integrated bench firmware `src/app`: all functions together ≥ 4 h without resets, inputs < 100 ms under load, memory headroom recorded). The encoder is left out of Phase 2 unless you want the cut done first.

## Housekeeping
- Test Wi-Fi (home) is in `config/secrets.local.json` and the device NVS only. The LittleFS image built by PlatformIO (`~/.pio-workspaces/.../hwtest7/littlefs.bin`, outside the repo/OneDrive) also contains it; it is deleted from the device after provisioning.
- Several commits are not yet pushed — push with GitHub Desktop.
