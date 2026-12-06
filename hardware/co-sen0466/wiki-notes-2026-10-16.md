# DFRobot SEN0466 — wiki facts (read 2026-10-16, https://wiki.dfrobot.com/sen0466/)

The wiki publishes no schematic, dimension drawing or 3D model for download. They are recorded as **not available**.

- Working voltage 3.3–5.5 V DC; current < 5 mA.
- Outputs: I2C or UART (0–3 V), analog V0 (raw, uncalibrated), ALA alarm output (high above an API-set threshold).
- CO range 0–1000 ppm, resolution 1 ppm, error ±10 % of reading or ±5 % FS (whichever is greater), T90 ≤ 30 s.
- V0: 0.6 V at 0 ppm, 0.9 V at 200 ppm. N = 200/(Vout1−Vout0)·(Vx−Vout0).
- Operating −20…50 °C, 15–90 %RH non-condensing, 0.5–2.0 bar. Probe life > 2 years in air.
- Adapter plate 37 × 32 mm.
- Gravity terminal pinout: 1 D/T (SDA/TX), 2 C/R (SCL/RX), 3 GND, 4 + (3.3–5 V).
- FAQ: some **V1.0** boards drift to 0 ppm after long runs (hardware bug). Umang's board is **V1.1**, tested working.
- I2C address (library v3.0.0 example): A0/A1 DIP → 0x74 / 0x75 / 0x76 / 0x77 (example default 0x77). SEL must be 0 for I2C.
- Not a certified life-safety CO alarm.
