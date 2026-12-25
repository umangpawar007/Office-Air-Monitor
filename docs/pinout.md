# Waveshare ESP32-S3-LCD-2: pin map and wiring

The source for this map is the Waveshare schematic `../hardware/vendor/waveshare-lcd-2/ESP32-S3-LCD-2-schematic.pdf` (file name "ESP32-S3-Touch-LCD-2"; the same PCB is used for both versions) and the vendor demo (`01_factory`).
The firmware copy of this map is `../src/firmware/include/pins.h`.

## What is already on the board

| Function | GPIO | Notes |
|---|---|---|
| LCD ST7789T3 240×320 | SCLK 39, MOSI 38, MISO 40, CS 45, DC 42, BL 1 | Reset is handled by an RC circuit. The backlight is switched by an NPN transistor and can be dimmed with PWM. |
| microSD | CS 41, on the same SPI bus as the LCD | Format the card as FAT32, 32 GB or smaller. |
| Camera, 24-pin DVP | XCLK 8, PCLK 9, VSYNC 6, HREF 4, D0–D7 = 12, 13, 15, 11, 14, 10, 7, 2, PWDN 17, SCCB SDA 21 / SCL 16 (4.7 kΩ pull-ups) | **Autofocus supply (pins 23/24) is not fitted:** R1/R2 are marked NC. The OV5640 takes pictures, but the AF lens will not move until R1/R2 are bridged with 0 Ω. |
| IMU QMI8658 | I2C SDA 48 / SCL 47, address **0x6B**, INT 3 | Not used. Its address is the same as the SEN69C's. Since v0.4.6 its two pins carry the **rotary encoder** (the IMU stays idle). |
| Battery | 2-pin PH1.25 battery socket; VBAT/3 measured on **GPIO5** (200 k/100 k divider) | ETA6098 switching charger. The charge current has not been checked yet; see the warning below. |
| USB | 19/20 (native USB CDC = serial monitor) | |
| BOOT key | 0 | Acts as SELECT after boot (v0.5.0); not reachable in the case, so the GPIO43 key is SELECT. |
| 3V3 | TMI3112H buck converter | About 2 A class, plenty for the SEN69C, camera and Wi-Fi together. |

## Header pins

```
P1 (left)                     P2 (right)
 1 IO2   (cam D7)              1 3V3
 2 IO4   (cam HREF)            2 GND
 3 IO6   (cam VSYNC)           3 IO43  <- SELECT key
 4 IO16  (cam SCL)  <- I2C SCL 4 IO44  <- radar TX (LD2410C)
 5 IO17  (cam PWDN)            5 IO47  <- encoder A (IMU SCL)
 6 IO18  <- CLOCK key          6 IO48  <- encoder B (IMU SDA)
 7 IO21  (cam SDA)  <- I2C SDA 7 IO15  (cam D2)
 8 IO8   (cam XCLK)            8 IO13  (cam D1)
 9 IO7   (cam D6)              9 IO11  (cam D3)
10 IO10  (cam D5)             10 IO12  (cam D0)
11 IO20  (USB D+)             11 IO14  (cam D4)
12 IO19  (USB D-)             12 IO9   (cam PCLK)
13 GND                        13 GND
14 5V    (USB only)           14 VBAT
```

With the camera fitted, the only free header pins are **IO18, IO43 and IO44**, plus the IMU bus **IO47/IO48**, which now carries the encoder.

## External wiring

| Part | Connect to | Header pin |
|---|---|---|
| **I2C SDA**: SEN69C, CO SEN0466, VEML7700, (MAX17048) | **GPIO21** | **P1-7** |
| **I2C SCL** | **GPIO16** | **P1-4** |
| I2C sensor power | 3V3 / GND | P2-1 / P2-2 (or P1-13) |
| CLOCK key (IN/OUT toggle, v0.5.0; was IN) | GPIO18 → key → GND | P1-6 |
| SELECT key (menus, v0.5.0; was OUT) | GPIO43 → key → GND | P2-3 |
| Rotary encoder **KY-040 module** (in use from 2026-10-20) | CLK → **GPIO47**, DT → **GPIO48**, + → **3V3** (not 5V: the module's pull-ups go to +), GND → GND, SW not connected (the SELECT key is the click) | P2-5, P2-6, P2-1, P2-2 |
| (alternative) bare PEC11R | A → GPIO47, B → GPIO48, C → GND | P2-5, P2-6, P2-2 |
| LD2410C radar (optional, replaces ToF) | radar **TX → GPIO44**, VCC → **5V**, GND → GND (radar RX not connected) | P2-4, P1-14, P1-13 |

### Why the sensors share the camera's I2C bus
- The board's own I2C bus (GPIO47/48) carries the QMI8658 IMU at address 0x6B. The SEN69C is also 0x6B and its address cannot be changed.
- The camera's SCCB bus is a normal I2C bus. The OV5640 sits at 0x3C, so it does not collide with any of our sensors, and the bus already has 4.7 kΩ pull-ups.
- The firmware starts this bus at 100 kHz, the SEN69C's maximum, and the camera driver attaches to the same bus.
- The bus must not be reset while the camera is attached, so the firmware re-initialises devices instead of resetting the bus.

### Battery warning
The ETA6098 charge current is set by R15 = 82 kΩ, and the resulting current has not been verified. Before leaving the **250 mAh** LiPo charging unattended:
- measure the charge current with the USB meter, or
- use a cell of 500 mAh or more with a PH1.25 lead.

The 250 mAh cell's JST-PH plug also does not fit the PH1.25 socket.
