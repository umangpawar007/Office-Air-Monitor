# Download-and-review checklist (Phase 0 gate)

> History from 2026-10-16. The XIAO, VL53L0X, 1.54" display, PEC11R and MAX17048 rows describe parts that are no longer used.

Legend: ✅ saved and reviewed · ❌ does not exist / not obtainable (substitute noted) · ⏳ later phase.
Sources and versions: [`../hardware/source-index.md`](../hardware/source-index.md).

| Component | Datasheet | Pinout / wiring | Schematic | Example code | CAD | Reviewed facts used in the plan |
|---|---|---|---|---|---|---|
| XIAO ESP32S3 Sense | ✅ ESP32-S3 + wiki | ✅ PNG + xlsx | ✅ main v1.1 + Sense v1.0 | ✅ | ✅ DXF outlines; ❌ board STEP (GrabCAD login) → DXF extrusion | 3V3 = SGM6029 buck, 600 mA; power path diode + P-MOSFET; charger 110 mA; BAT pads on the underside; SD CS GPIO21 with 4.7 k pull-ups; D11/D12 = GPIO42/41 via JP1/JP2 cut; camera LDOs from VIN; AF_VCC on pins 23/24 |
| OV5640 AF (DC5640-AF 78 mm) | ❌ none from vendor (sensor NDA) | via Sense 24-pin connector ✅ | n/a | ✅ esp32-camera AF API, ESP32-OV5640-AF | ❌ → measured envelope (Phase 5) | AF supported in software; PWDN/RESET not GPIO-controlled |
| SEN69C | ✅ datasheet + 4 app notes | ✅ | n/a | ✅ v1.1.0 | ✅ STEP + retainer | 3.15–3.6 V, 75/210 mA, 100 kHz, warm-ups, mounting/airflow rules |
| SEN0466 CO V1.1 | ✅ wiki facts saved | ✅ | ❌ not published | ✅ v3.0.0 | ❌ not published → 37×32 mm envelope | address 0x74–0x77 |
| VL53L0X (GY clone) | ✅ ST | ⏳ verify board pull-ups in Phase 1 | ❌ clone | ✅ | ❌ → envelope | 25° FoV, range limits |
| VEML7700 | ✅ Vishay | ✅ (lib README) | n/a | ✅ | ✅ reference STEP (Adafruit 5378) | 0x10 |
| 1.54" ST7789 240×240 | ✅ controller (secondary mirror) | ⏳ CS pin to confirm | ❌ generic | LovyanGFX (pinned) | ❌ → measure | — |
| PEC11R encoder | ✅ Bourns | ✅ | n/a | ✅ ESP32Encoder | ⏳ STEP in Phase 5 | pull-up/RC filter |
| MAX17048 | ✅ (Adafruit PCB/README) | ✅ | ✅ | ✅ | ✅ | 0x36 |
| LiPo 250 mAh, buttons | n/a | n/a | n/a | n/a | ⏳ measure | — |

**Gate status:** documentation is complete for planning. The items marked ❌ are recorded and have substitutes. Only physical confirmations remain (display CS pin, VL53L0X board pull-ups).
