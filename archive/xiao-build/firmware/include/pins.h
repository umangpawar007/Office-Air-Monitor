// Office Air Monitor - approved pin map (plan.md section 5). Seeed XIAO ESP32S3 Sense.
#pragma once

// I2C (100 kHz: SEN69C limit)
constexpr int PIN_I2C_SDA = 5;   // D4
constexpr int PIN_I2C_SCL = 6;   // D5
constexpr uint32_t I2C_FREQ_HZ = 100000;

// SPI bus shared by microSD and LCD
constexpr int PIN_SPI_SCK  = 7;  // D8
constexpr int PIN_SPI_MISO = 8;  // D9
constexpr int PIN_SPI_MOSI = 9;  // D10
constexpr int PIN_SD_CS    = 21; // fixed on Sense board (also user LED)

// LCD 1.54" ST7789 240x240
constexpr int PIN_LCD_CS = 44;   // D7 (driven HIGH by firmware at boot; no external pull-up)
constexpr int PIN_LCD_DC = 43;   // D6
constexpr int PIN_LCD_BL = 3;    // D2 (PWM)
constexpr int PIN_LCD_RST = -1;  // LCD RST tied to 3V3; panel reset by software (SWRESET)

// Inputs
constexpr int PIN_BTN_IN  = 1;    // D0, button to GND, internal pull-up
constexpr int PIN_BTN_OUT = 4;    // D3, button to GND, internal pull-up
constexpr int PIN_ENC_SW = 2;     // D1, to GND, internal pull-up
constexpr int PIN_ENC_A  = 42;    // D11 (Sense J4, after JP1/JP2 cut), internal pull-up + PCNT glitch filter
constexpr int PIN_ENC_B  = 41;    // D12 (Sense J5, after JP1/JP2 cut), internal pull-up + PCNT glitch filter

// Power: no USB-sense pin (no external parts). USB loss is detected by the MAX17048 gauge (voltage/charge-rate trend).

// I2C addresses
constexpr uint8_t ADDR_SEN69C   = 0x6B;
constexpr uint8_t ADDR_VL53L0X  = 0x29;
constexpr uint8_t ADDR_VEML7700 = 0x10;
constexpr uint8_t ADDR_MAX17048 = 0x36;
// CO SEN0466: 0x74-0x77 per DIP switches (found by scan)

// Camera (XIAO ESP32S3 Sense, from Seeed camera_pins.h)
constexpr int CAM_PWDN = -1, CAM_RESET = -1, CAM_XCLK = 10, CAM_SIOD = 40, CAM_SIOC = 39;
constexpr int CAM_Y9 = 48, CAM_Y8 = 11, CAM_Y7 = 12, CAM_Y6 = 14, CAM_Y5 = 16, CAM_Y4 = 18, CAM_Y3 = 17, CAM_Y2 = 15;
constexpr int CAM_VSYNC = 38, CAM_HREF = 47, CAM_PCLK = 13;
