# CLAUDE.md: iot-office-air-monitor

Before work: `git pull`. Read `PROJECT.md`, `docs/STATUS.md` and `docs/DECISIONS.md`, then check the real state of the project.

## Rules
1. **Scope:** `docs/PLAN.md` is the approved plan. Changes to hardware, features, cost or network need Umang's OK and a row in `docs/DECISIONS.md`.
2. **This repo is public.** Real values live only in `config/secrets.local.json` (Git-ignored) and on the device. Never put passwords, tokens, webhook ids, photos or attendance data in tracked files, logs or commit messages. Check staged files before every push.
3. **Evidence words:** use researched / implemented / simulated / bench-tested / office-tested precisely. A successful build is not a working feature.
4. **Session end:** update `docs/STATUS.md`, `docs/CHANGELOG.md` and `last_worked` in `PROJECT.md`, then commit, push and run `40-tools\scripts\update-index.ps1`.
5. **Keep it clean:** no `_v2` copies or abandoned experiments. Git history keeps old versions.
6. **Failures:** after two failed attempts with the same approach, stop and rethink.

## Project specifics
- **Board:** Waveshare ESP32-S3-LCD-2. Pins and wiring: `docs/pinout.md`.
- **Build:** `pio run -d src/firmware` (env `oam_ws`, versions pinned in `platformio.ini`).
- **Release:** `python tools/ota_release.py <firmware.bin> <version>`, then follow `docs/sop.md` section 7. Move old `.bin` files out of Home Assistant's `www/oam/`.
- **Home Assistant:** back up before changing anything. The saved copies are in `src/home-assistant/`.
- **Screen preview without hardware:** `src/firmware/tools/ui_sim` (Linux).
