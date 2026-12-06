# CLAUDE.md — operating rules for this project

1. **Resume:** read `readme.md`, `plan.md`, `progress.md` and `change.md` first, then inspect the actual project state before acting. Continue from "Next action" in `progress.md`.
2. **Approval gates:** `plan.md` is the authoritative plan. While it says DRAFT, only read-only inspection and research are allowed: no dependency installs, no flashing, no HA changes. After approval, finish one phase, report the evidence, and wait for review.
3. **Secrets:** real values live only in `config/secrets.local.json` (Git-ignored). They reach the device through NVS (via an SD `oam_config.json`), never inside the firmware image. Never write the Wi-Fi password, MQTT, HA or OTA secrets into tracked files, logs, screenshots or commit messages. Check staged files for secrets before every push.
4. **Evidence words:** use researched / implemented / simulated / bench-tested / office-tested precisely. A successful compile is not a working feature.
5. **Checkpoints:** update `progress.md` before long operations and at session end. Log meaningful changes in `change.md`.
6. **Cleanliness:** no abandoned experiments or duplicate files. Git history replaces `_v2` copies. Keep private data (photos, attendance, AI logs) out of Git.
7. **Tools (as of 2026-10-29):**
   - Active build: `waveshare-esp32-s3-lcd-2/` (the XIAO build is in `archive/`).
   - Firmware is built in the cloud container (pioarduino platform from GitHub; `tool-scons` installed from its GitHub zip + the PyPI scons wheel; proxy CA appended to the certifi bundles). Windows VS Code/PlatformIO also works (USB recovery only).
   - Releases go out over the air: `tools/ota_release.py`, then Umang uploads the `.bin` to HA `www/oam/` in the File editor (the Chrome tool cannot attach files from the PC), then Claude checks the SHA-256, publishes `oam/office/ota/latest` and presses Install. Move superseded `.bin` files out of `www/oam/`.
   - The PC shell is a Linux VM with no USB and no delete permission by default; Git commits and pushes go through GitHub Desktop.
   - HA is read and changed through Chrome (websocket API). Back up before changes.
   - Screen layout can be previewed without hardware: `firmware/tools/ui_sim` renders `ui.cpp` on a PC.
8. **Failures:** after two failed attempts with the same approach, stop and reassess.
