# Source index

> 2026-10-29: docs for parts no longer used (XIAO ESP32S3 Sense, ST7789 1.54", VL53L0X, MAX17048, PEC11R) moved to `../archive/xiao-build/hardware/`.


All files were accessed 2026-10-16. Local paths are relative to `hardware/`.
"Chrome" means downloaded through Umang's Chrome, because the sandbox allowlist blocks those vendor domains from the shells. "Shell" means fetched directly.

| Part / rev | Document | Source URL | Local path | Version / commit | License / note |
|---|---|---|---|---|---|
| XIAO ESP32S3 | Schematic v1.1 | files.seeedstudio.com/wiki/SeeedStudio-XIAO-ESP32S3/res/XIAO_ESP32S3_SCH_v1.1.pdf | `xiao-esp32s3-sense/datasheets/` | v1.1 (2023-03-27) | Chrome |
| XIAO Sense expansion | Schematic v1.0 | …/res/XIAO_ESP32S3_ExpBoard_v1.0_SCH.pdf | same | v1.0 (2023-03-23) | Chrome |
| XIAO ESP32S3 / Sense | Pinout sheet (xlsx) | …/res/XIAO_ESP32S3_Sense_Pinout.xlsx | same | — | Chrome |
| ESP32-S3 | Datasheet (Seeed mirror of Espressif) | …/res/esp32-s3_datasheet.pdf | same | — | Chrome |
| XIAO ESP32S3 / Sense | Dimension DXFs (board, exp. top/bottom) | …/res/*.dxf | `xiao-esp32s3-sense/cad/` | v1.1 / v1.0 | Chrome |
| XIAO Sense | Seeed reference housing STP (top/bottom) | …/res/XIAO-ESP32S3-Sense-housing-design(*).stp | same | — | Chrome. A housing, not a board model |
| XIAO ESP32S3 Sense | Board STEP | grabcad.com/library/seeed-studio-xiao-esp32s3-sense-1 | **missing** (GrabCAD login). The DXF outlines are the fallback | — | — |
| XIAO ESP32S3 (Sense) | Wiki pages, pinout PNGs, KiCad lib | github.com/Seeed-Studio/OSHW-XIAO-Series | `xiao-esp32s3-sense/wiki`, `pinout`, `kicad` | main @ 2026-10-13 | MIT. Shell |
| XIAO Sense camera | Examples + `camera_pins.h` | github.com/limengdu/SeeedStudio-XIAO-ESP32S3-Sense-camera | `xiao-esp32s3-sense/examples` | a8609d3 | MIT. Shell |
| OV5640 AF | esp32-camera AF API, Kconfig | github.com/espressif/esp32-camera | `ov5640-af/esp32-camera` | f37e656; AF since v2.1.5; latest v2.1.8 | Apache-2.0 |
| OV5640 AF | ESP32-OV5640-AF library | github.com/0015/ESP32-OV5640-AF | `ov5640-af/ESP32-OV5640-AF` | b22b2bc, v0.1.1 | MIT |
| OV5640 module "DC5640-AF 78MM" | Datasheet / CAD | — | **not published by the vendor**. OV5640 sensor datasheet is NDA. A measured envelope is used | — | — |
| SEN69C | SEN6x datasheet | sensirion.com/resource/datasheet/SEN6x | `sen69c/datasheets/Sensirion_SEN6x_Datasheet.pdf` | D1 v1.0, Oct 2026 | Shell |
| SEN69C | Mechanical Design & Assembly Guidelines | sensirion.com/media/documents/4C2A5D87/6A70A6FF/… | `sen69c/datasheets/` | — | Shell |
| SEN69C | App notes: temperature compensation, handling, testing, SHT4x heater | sensirion.com/media/documents/… | `sen69c/datasheets/` | D1 | Shell |
| SEN69C | STEP (PS_CD_SEN6x_D1), example retainer + foam | sensirion.com/media/documents/0005B7E5/68C12844/PS_CD_SEN6x_D1.STEP … | `sen69c/cad/` | D1 | Shell |
| SEN69C | Arduino library + example | github.com/Sensirion/arduino-i2c-sen69c | `sen69c/arduino-i2c-sen69c` | 2b5835f, v1.1.0 | BSD-3 |
| SEN0466 CO V1.1 | Wiki facts | wiki.dfrobot.com/sen0466/ | `co-sen0466/wiki-notes-2026-10-16.md` | — | Schematic/dimensions/3D **not published** |
| SEN0466 | Library + examples | github.com/DFRobot/DFRobot_MultiGasSensor | `co-sen0466/DFRobot_MultiGasSensor` | 5b08794, v3.0.0 | MIT |
| VL53L0X | ST datasheet | st.com/resource/en/datasheet/vl53l0x.pdf | `vl53l0x/datasheets/` | DS11555 | Chrome |
| VL53L0X | Pololu library + examples | github.com/pololu/vl53l0x-arduino | `vl53l0x/pololu-vl53l0x-arduino` | 9f3773c | see LICENSE |
| GY-VL53L0XV2 board | Schematic / CAD | — | **not available** (clone) → measured envelope | — | — |
| VEML7700 | Vishay datasheet | vishay.com/docs/84286/veml7700.pdf | `veml7700/datasheets/` | — | Chrome |
| VEML7700 | Adafruit_VEML7700 examples | github.com/adafruit/Adafruit_VEML7700 | `veml7700/examples` | 0dc00fa, v2.1.6 | BSD |
| VEML7700 | Adafruit 5378 STEP (**reference only**; your H06 is an "Adafruit-style" board, so measure it) | github.com/adafruit/Adafruit_CAD_Parts | `veml7700/cad/` | main 2026-10 | see LICENSE |
| ST7789 1.54" 240×240 | ST7789V controller datasheet (Newhaven mirror) | newhavendisplay.com/appnotes/datasheets/LCDs/ST7789V.pdf | `display-st7789/datasheets/` | — | Chrome. Secondary source (Sitronix doesn't publish) |
| 1.54" module | Module drawing / CAD | — | **not available** (generic module) → measure | — | — |
| LovyanGFX | Display library | github.com/lovyan03/LovyanGFX | (pinned in firmware) | 777b345, v1.2.33 | BSD |
| PEC11R encoder | Bourns datasheet | bourns.com/docs/Product-Datasheets/PEC11R.pdf | `encoder-pec11r/datasheets/` | — | Chrome |
| PEC11R encoder | STEP | bourns.com product page | **missing**. To fetch in Phase 5 (may need a login) | — | — |
| ESP32Encoder | Library + examples | github.com/madhephaestus/ESP32Encoder | `encoder-pec11r/examples` | 92532f2, v5.0.0 | see LICENSE |
| MAX17048 (Adafruit 5580) | PCB (Eagle), STEP, examples | github.com/adafruit/Adafruit-MAX17048-PCB, Adafruit_CAD_Parts, Adafruit_MAX1704X | `max17048-adafruit-5580/` | cc7d6e2 / 4953d76 | see license files |
| Platforms | pioarduino / official espressif32 | github.com/pioarduino/platform-espressif32 ; github.com/platformio/platform-espressif32 | — | pioarduino 55.03.312 (Arduino 3.3.12); official v7.1.3 (Arduino 2.0.17) | — |
| Arduino core | Rollback enabled in defconfig | github.com/espressif/esp32-arduino-lib-builder `configs/defconfig.common` | — | master 2026-10 | `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y` |
| CLIProxyAPI | Usage-stats note | github.com/router-for-me/CLIProxyAPI | — | README 2026-10 | — |

Removed 2026-10-16: the Adafruit 5752 I2C quad-encoder docs and CAD (part rejected by Umang).
