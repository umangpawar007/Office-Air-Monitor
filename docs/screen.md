# Screen and controls (fw 0.6.x)

Six pages, turned with the knob (one click = one page, wraps around both ways). Picture of every page:
`screens-0.6.0.png`. It is rendered on a PC from the firmware's own `src/firmware/src/app/ui.cpp` by `src/firmware/tools/ui_sim/`.

Style (0.6.0): plain black, small grey labels, values in white or the level colour; anti-aliased Inter fonts (13/17/24/32 px) compiled in from `src/firmware/src/app/fonts_vlw.h`, made by `src/firmware/tools/fonts/make_vlw.py` (Inter, SIL Open Font License).

| Page | Shows |
|---|---|
| AIR | CO2 (big) with the overall rating, then PM2.5, PM10, VOC index, NOx index, HCHO, CO, temperature and humidity |
| TIMESHEET | IN / OUT and since when; today vs the daily share of the weekly target ("done at", breaks); week vs target (time left) |
| AI USAGE | One half-circle gauge each for Claude and Codex showing what is **left** (right end = 100 %, track red < 20 % < orange < 50 % < green); long white needle = 5-hour window, short blue needle = week; the two numbers underneath |
| PRESENCE | At desk / away and for how long, nearest radar target in ft and m, the "present within" distance |
| SETTINGS | 9 settings (list below) |
| DEVICE | Firmware, Wi-Fi, HA link, SD card, power, uptime, sensor status (green = found, red = missing) |

The header on every page shows the page name (small, grey), the HA dot (green = HA connected, orange = Wi-Fi only, red = offline) and the time.

## Keys
| Key | Wiring | Does |
|---|---|---|
| **CLOCK** | GPIO18 key (P1-6, was "IN") | Toggles IN / OUT. Shows a big "CLOCKED IN 09:12" and jumps to the Timesheet page. A second press within 4 s is ignored. |
| **SELECT** | GPIO43 key (P2-3, was "OUT") | Short press: open the settings list / edit / save. Hold 0.7 s: leave the list; on any other page go to the Air page. |
| BOOT | on the board | Same as SELECT, if it can be reached. |

"Swap keys" (Settings, or the HA switch `switch.oam_office_swap_keys`) swaps CLOCK and SELECT without rewiring. The change applies when you save it.

## Settings list
On the Settings page, press SELECT to open the list.
- Turn the knob to move the highlight.
- Press SELECT to edit the highlighted setting.
- Turn the knob to change the value. It applies at once.
- Press SELECT to save it to NVS. HA picks it up within 2 s.

The list closes on its own after 30 s without input, and an open edit is saved. "Done" closes the list.

The settings are:
- Brightness
- Auto-brightness
- Dim when away
- Temperature (F / C)
- Office start and end
- Present within (0.5 ft steps)
- Weekly target
- Swap keys

## Colour levels (`ui.cpp`)
| Value | Green (good) | Orange (moderate) | Red (poor) | Source |
|---|---|---|---|---|
| CO2 ppm | ≤ 1000 | ≤ 1500 | > 1500 | common indoor guidance |
| PM2.5 µg/m³ | ≤ 9 | ≤ 35 | > 35 | US EPA AQI (2024) good / moderate |
| PM10 µg/m³ | ≤ 54 | ≤ 154 | > 154 | US EPA AQI |
| VOC index | ≤ 150 | ≤ 250 | > 250 | Sensirion |
| NOx index | ≤ 20 | ≤ 150 | > 150 | Sensirion |
| HCHO ppb | ≤ 30 | ≤ 80 | > 80 | ~WHO 0.1 mg/m³ |
| CO ppm | ≤ 9 | ≤ 35 | > 35 | US EPA 8 h / 1 h |
| Temperature | 20–25 °C | 18–27 °C | outside | comfort band |
| Humidity % | 30–60 | 20–70 | outside | comfort band |

- The overall rating is the worst of CO2, PM2.5, PM10, VOC, NOx, HCHO and CO.
- Grey with "--" means no reading yet, or none in the last 30 s.

## Knob
- The KY-040 type is learned automatically:
  - 2 counts per click (30-detent kind, rests at both A=B=0 and A=B=1);
  - 4 counts per click (20-detent kind).
- The default is 2. The learned value is kept in NVS (`oam_set/encCpd`).
- Boot log line: `[ENC] ... N counts per click`.
