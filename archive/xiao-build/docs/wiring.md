# Bench wiring (Phase 1)

Pin map source of truth: [`../firmware/include/pins.h`](../firmware/include/pins.h) and `plan.md` §5.
**Rule:** unplug USB before changing any wire. Wire one step at a time; I test each step before the next.

## Step 1 — bare board (no wires)
- OV5640 AF 78 mm flex in the Sense camera connector, contacts facing the board (same way the stock OV2640 sits).
- Lexar 32 GB microSD (FAT32) in the Sense slot.
- USB-C data cable to the PC.

## Step 2 — I2C sensors (3V3 bus, 100 kHz)
Common: XIAO **3V3**, **GND**, **D4 = SDA**, **D5 = SCL**. Keep I2C wires ≤ 10–15 cm (SEN69C limit 50 cm).

| Module | VCC | GND | SDA | SCL | Notes |
|---|---|---|---|---|---|
| SEN69C (6-pin GH cable) | pin 1 → 3V3 | pin 2 → GND | pin 3 → D4 | pin 4 → D5 | Pins 5 and 6 are internally GND/VDD: **leave the cable's wire 5 ("SEL") and 6 ("NC") unconnected**. Never 5 V. |
| DFRobot CO SEN0466 | + → 3V3 | − → GND | D/T → D4 | C/R → D5 | Board switch SEL = 0 (I2C); note A0/A1 positions |
| VL53L0X (GY) | VIN → 3V3 | GND | SDA → D4 | SCL → D5 | XSHUT, GPIO1 not connected |
| VEML7700 | VIN → 3V3 | GND | SDA → D4 | SCL → D5 | sensor window facing up/out |

## Step 3 — LCD 1.54" ST7789 (SPI shared with SD) — no extra parts
| LCD pin | XIAO | Notes |
|---|---|---|
| VCC | 3V3 | |
| GND | GND | |
| SCL | D8 | SPI clock |
| SDA | D10 | SPI MOSI |
| RST | 3V3 | tied high; firmware resets the panel by command |
| DC | D6 | |
| CS | D7 | firmware drives it high at boot |
| BL | D2 | PWM brightness |

## Step 4 — attendance buttons — no extra parts
| Button | Leg 1 | Leg 2 |
|---|---|---|
| IN | D0 | GND |
| OUT | D3 | GND |
Internal pull-ups + software debounce.

## Step 5 — encoder (after JP1/JP2 cut — I'll confirm the cut from your photo first) — no extra parts
| PEC11R pin | Connect |
|---|---|
| A | D11 (J4 pad) |
| B | D12 (J5 pad) |
| C (common) | GND |
| Switch | one leg → D1, other leg → GND |
Internal pull-ups + hardware pulse-counter glitch filter. If counts skip or double, add 10 nF from A and B to GND.

## Step 6 — battery (power test only)
250 mAh LiPo (T06) via JST-PH pigtail to XIAO **BAT+ / BAT−** pads (underside; BAT− is the pad nearer the USB port). MAX17048 inline in the battery lead, its SDA/SCL to D4/D5. **Check polarity with a meter before connecting.**
