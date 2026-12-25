// Office Air Monitor on the Waveshare ESP32-S3-LCD-2 (ESP32-S3R8, 16 MB flash, 8 MB PSRAM, 2" ST7789T3 240x320).
// Source: Waveshare schematic "ESP32-S3-Touch-LCD-2-SchDoc.pdf" (shared with ESP32-S3-LCD-2) and the vendor demo
// (01_factory: bsp_spi.h, bsp_i2c.h, app_system.h, app_camera.h, bsp_lv_port.cpp). See docs/pinout.md in the project root.
#pragma once
#include <stdint.h>

// ---- onboard: LCD + microSD share SPI2 ----
constexpr int PIN_SPI_SCK  = 39;
constexpr int PIN_SPI_MOSI = 38;
constexpr int PIN_SPI_MISO = 40;
constexpr int PIN_LCD_CS   = 45;
constexpr int PIN_LCD_DC   = 42;
constexpr int PIN_LCD_RST  = -1;   // RC reset on the board
constexpr int PIN_LCD_BL   = 1;    // backlight through an NPN transistor, PWM ok
constexpr int PIN_SD_CS    = 41;
constexpr int LCD_W = 240, LCD_H = 320;

// ---- onboard: battery voltage divider (200k / 100k -> VBAT / 3) ----
constexpr int PIN_BAT_ADC = 5;
constexpr float BAT_ADC_RATIO = 3.0f;

// ---- onboard: BOOT button (free after boot) -> same as SELECT; not reachable in the case ----
constexpr int PIN_BTN_PAGE = 0;

// ---- external sensors: I2C on the camera's SCCB bus (4.7 k pull-ups on the board), 100 kHz for the SEN69C.
// The board's own I2C (GPIO47/48) carries the QMI8658 IMU at 0x6B, which collides with the SEN69C (also 0x6B),
// so the sensors share the camera bus instead (OV5640 is 0x3C). Header P1: pin 7 = GPIO21 (SDA), pin 4 = GPIO16 (SCL).
constexpr int PIN_I2C_SDA = 21;
constexpr int PIN_I2C_SCL = 16;
constexpr uint32_t I2C_FREQ_HZ = 100000;

// ---- external inputs on the free header pins (IN = CLOCK key, OUT = SELECT key since v0.5.0) ----
constexpr int PIN_BTN_IN  = 18;    // P1 pin 6, button to GND, internal pull-up
constexpr int PIN_BTN_OUT = 43;    // P2 pin 3 (U0TXD; boot ROM prints here at reset - harmless for a button to GND)
constexpr int PIN_RADAR_RX = 44;   // P2 pin 4 (U0RXD) <- LD2410C TX (presence radar, 256000 baud), optional
// ---- rotary encoder (v0.4.6, 2026-10-20) on the board's IMU bus pins, the only other free header pins with the camera
// fitted. That bus has the board's I2C pull-ups; the IMU (QMI8658) on it is never used. Encoder C -> GND.
// No pin is left for the knob's own push switch, so the SELECT key is the "click".
constexpr int PIN_ENC_A = 47;      // P2 pin 5
constexpr int PIN_ENC_B = 48;      // P2 pin 6
constexpr int ENC_DIR = 1;         // set -1 if clockwise moves the wrong way

// ---- I2C addresses ----
constexpr uint8_t ADDR_SEN69C   = 0x6B;
constexpr uint8_t ADDR_VL53L0X  = 0x29;   // optional (short range only)
constexpr uint8_t ADDR_VEML7700 = 0x10;
constexpr uint8_t ADDR_MAX17048 = 0x36;   // optional: the board's battery ADC is used when the gauge is absent
// CO SEN0466: 0x74-0x77 (DIP switches)

// ---- camera (24-pin DVP socket). AF_VDD/AF_GND (pins 23/24) go through R2/R1 which are NOT fitted (NC) on this board,
// so the OV5640 autofocus motor has no supply until R1/R2 are bridged with 0R; images still work at the fixed position.
constexpr int CAM_PWDN = 17, CAM_RESET = -1, CAM_XCLK = 8;
constexpr int CAM_Y9 = 2, CAM_Y8 = 7, CAM_Y7 = 10, CAM_Y6 = 14, CAM_Y5 = 11, CAM_Y4 = 15, CAM_Y3 = 13, CAM_Y2 = 12;
constexpr int CAM_VSYNC = 6, CAM_HREF = 4, CAM_PCLK = 9;
