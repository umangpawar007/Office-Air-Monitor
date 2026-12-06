# Desk presence: replacing the VL53L0X

**Problem (Umang, 2026-10-19):** the VL53L0X only works reliably up to about 20 cm, so it can't detect a person in the chair.

## Options in the inventory
| Part | Detects a person sitting still? | Range | Interface / power | Verdict |
|---|---|---|---|---|
| **HLK-LD2410C (Y05)** | **Yes.** It tracks moving *and* still targets (breathing). | gates of 0.75 m up to about 6 m; reports distance in cm | UART TX 256000 baud (3.3 V logic), **5 V** supply, plus an OUT pin. Configured over Bluetooth with the HLKRadarTool app. | **Chosen** |
| HLK-LD2420 (O10) | Yes | up to about 8 m | UART / OT pin, 3.3 V | Good backup |
| HLK-LD2450 (AS01) | Weak for still people (it tracks moving targets) | about 6 m | UART, 5 V | No |
| AM312 / HC-SR501 PIR | No. It misses someone sitting still. | | digital | No |
| HC-SR04 / Grove ultrasonic | Poorly: chair backs and clothing, wide beam | 2–400 cm | 5 V | No |
| APDS-9960 proximity | No, only about 10 cm | | I2C | No |
| VL53L0X | Only up to about 20 cm in this setup | | I2C 0x29 | **Removed** (Umang, 2026-10-19) |

## How it is used
- Wiring: radar **TX → GPIO44** (P2-4), **VCC → 5V** (P1-14), GND. Radar RX is not connected.
- Firmware `radar.cpp` reads the basic report frames: the target state (none, moving, still or both) and the distance of the moving and the still target in cm. Distances come in gate steps of 0.75 m by default; 0.2 m steps can be set with HLKRadarTool.
- Presence = a moving or still target closer than `presenceMm` (default **150 cm**, adjustable in HA in Phase 3). "Empty" only after 10 s without a target in range.
- The screen shows `Desk: PRESENT/empty` and the raw radar view, for example `Radar: still 0.75 m`. If no frames arrive it shows `Desk: radar not sending`.
- The VL53L0X was removed (2026-10-19); there is no fallback sensor.
- Tune it at the real desk: in HLKRadarTool, set the maximum gate to about 2 (1.5 m) so people walking behind the desk aren't counted.
- Limitations:
  - The radar sees through thin plastic, so the enclosure can cover it.
  - It cannot tell who is there.
  - A fan or curtain moving within range can trigger it. Point it at the chair.
- On battery the 5 V rail is off, so the radar is off too. On battery the device is only riding through a power cut anyway.
