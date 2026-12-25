# Decisions

Collected on 2026-12-24 from the approved plan and the changelog. New rows go at the bottom; old rows are not edited.

| ID | Date | Decision | Why |
|---|---|---|---|
| D-01 | 2026-10-16 | The device reaches Home Assistant only through Nabu Casa. Nothing is installed on the office PC. | No open home ports, no office software |
| D-02 | 2026-10-16 | Attendance has no automatic rules; mistakes are fixed by hand. Weekly target 40 h. | Simple and predictable |
| D-03 | 2026-10-16 | After-hours photo when someone is at the desk outside 08:00–19:00, with a 10-minute cooldown. | Umang's rule |
| D-04 | 2026-10-16 | No audio of any kind. | Out of scope |
| D-05 | 2026-10-19 | The Waveshare ESP32-S3-LCD-2 replaces the XIAO ESP32S3 Sense. | Screen, SD, camera socket and charger on one board; 16 MB flash |
| D-06 | 2026-10-19 | The HLK-LD2410C radar replaces the VL53L0X distance sensor. | The VL53L0X was unreliable beyond about 20 cm |
| D-07 | 2026-10-19 | The sensors share the camera's I2C bus (GPIO21/16). | The board's motion sensor has the same address (0x6B) as the SEN69C |
| D-08 | 2026-10-19 | Firmware is updated over the air from Home Assistant; USB is for recovery. | The device is at the office |
| D-09 | 2026-10-20 | Back to the OV5640 camera after trying an OV2640. | The OV2640 module loaded the shared bus and dropped the sensors |
| D-10 | 2026-10-22 | Six pages turned by the knob; one CLOCK key and one SELECT key. | Easier to read; the BOOT key can't be reached in the case |
| D-11 | 2026-10-29 | Live view dropped, still photos kept at best quality. | Keep it simple |
| D-12 | 2026-12-24 | The XIAO build is removed from the current files and kept only in the Git tag `pre-cleanup-2026-12-24`. | It is not used |
| D-13 | 2026-12-25 | Three optional cases (Arcade, Radio, Tower) are added beside the Pebble, which stays the main case. | Umang asked for more designs for the same hardware |
| D-14 | 2026-12-25 | The Arcade and Tower cases are replaced by new curved designs. The Radio stays as it is. | Umang liked the Radio, but found the Arcade too boxy and the Tower too heavy |
