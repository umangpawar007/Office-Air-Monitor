# Source index

Files were accessed on 2026-10-16, the Waveshare files on 2026-10-19 and 2026-10-20. Local paths are relative to `hardware/vendor/`. Documents for parts of the first XIAO build are in Git under the tag `pre-cleanup-2026-12-24`.
"Chrome" means downloaded through Umang's Chrome, because the sandbox allowlist blocks those vendor domains from the shells. "Shell" means fetched directly.

| Part / rev | Document | Source URL | Local path | Version / commit | License / note |
|---|---|---|---|---|---|
| Waveshare ESP32-S3-LCD-2 | Schematic, dimension drawing, 2D drawing (same board as the touch version) | waveshare.com/wiki/ESP32-S3-LCD-2 | `waveshare-lcd-2/` | drawing 2024-11-08 | The large STEP and DWG files are not in Git; download them from the wiki |
| OV5640 AF | esp32-camera AF API, Kconfig | github.com/espressif/esp32-camera | `ov5640-af/esp32-camera` | f37e656; AF since v2.1.5; latest v2.1.8 | Apache-2.0 |
| OV5640 AF | ESP32-OV5640-AF library | github.com/0015/ESP32-OV5640-AF | `ov5640-af/ESP32-OV5640-AF` | b22b2bc, v0.1.1 | MIT. Not used since firmware 0.6.1 |
| OV5640 module "DC5640-AF 78MM" | Datasheet / CAD | — | **not published by the vendor**. OV5640 sensor datasheet is NDA. A measured envelope is used | — | — |
| SEN69C | SEN6x datasheet | sensirion.com/resource/datasheet/SEN6x | `sen69c/datasheets/Sensirion_SEN6x_Datasheet.pdf` | D1 v1.0, Oct 2026 | Shell |
| SEN69C | Mechanical Design & Assembly Guidelines | sensirion.com/media/documents/4C2A5D87/6A70A6FF/… | `sen69c/datasheets/` | — | Shell |
| SEN69C | App notes: temperature compensation, handling, testing, SHT4x heater | sensirion.com/media/documents/… | `sen69c/datasheets/` | D1 | Shell |
| SEN69C | STEP (PS_CD_SEN6x_D1), example retainer + foam | sensirion.com/media/documents/0005B7E5/68C12844/PS_CD_SEN6x_D1.STEP … | `sen69c/cad/` | D1 | Shell |
| SEN69C | Arduino library + example | github.com/Sensirion/arduino-i2c-sen69c | `sen69c/arduino-i2c-sen69c` | 2b5835f, v1.1.0 | BSD-3 |
| SEN0466 CO V1.1 | Wiki facts | wiki.dfrobot.com/sen0466/ | `co-sen0466/wiki-notes-2026-10-16.md` | — | Schematic/dimensions/3D **not published** |
| SEN0466 | Library + examples | github.com/DFRobot/DFRobot_MultiGasSensor | `co-sen0466/DFRobot_MultiGasSensor` | 5b08794, v3.0.0 | MIT |
| VEML7700 | Vishay datasheet | vishay.com/docs/84286/veml7700.pdf | `veml7700/datasheets/` | — | Chrome |
| VEML7700 | Adafruit_VEML7700 examples | github.com/adafruit/Adafruit_VEML7700 | `veml7700/examples` | 0dc00fa, v2.1.6 | BSD |
| VEML7700 | Adafruit 5378 STEP (**reference only**; the board in use is a copy, so measure it) | github.com/adafruit/Adafruit_CAD_Parts | `veml7700/cad/` | main 2026-10 | see LICENSE |
| LovyanGFX | Display library | github.com/lovyan03/LovyanGFX | (pinned in firmware) | 777b345, v1.2.33 | BSD |
| Platforms | pioarduino / official espressif32 | github.com/pioarduino/platform-espressif32 ; github.com/platformio/platform-espressif32 | — | pioarduino 55.03.312 (Arduino 3.3.12); official v7.1.3 (Arduino 2.0.17) | — |
| Arduino core | Rollback enabled in defconfig | github.com/espressif/esp32-arduino-lib-builder `configs/defconfig.common` | — | master 2026-10 | `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y` |
| CLIProxyAPI | Usage-stats note | github.com/router-for-me/CLIProxyAPI | — | README 2026-10 | — |

Removed 2026-10-16: the Adafruit 5752 I2C quad-encoder docs and CAD (part rejected by Umang).
