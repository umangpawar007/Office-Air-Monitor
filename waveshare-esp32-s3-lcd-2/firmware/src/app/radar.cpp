// HLK-LD2410C 24 GHz presence radar (inventory Y05), replacing the short-range VL53L0X for desk presence.
// RX-only UART (radar TX -> GPIO44), default 256000 baud, "basic" report frames ~10 per second:
//   F4 F3 F2 F1 | len(2) | 02 AA | state | move_cm(2) move_E | still_cm(2) still_E | detect_cm(2) | 55 00 | F8 F7 F6 F5
// Radar settings (max gate, sensitivity) stay at the module (HLKRadarTool app over Bluetooth) - no TX line needed.
// Presence = any target (moving or still) closer than gSet.presenceMm. Distances come in gate steps (default 0.75 m).
#include "app.h"

void radarTask(void*) {
  Serial1.setRxBufferSize(512);
  Serial1.begin(256000, SERIAL_8N1, PIN_RADAR_RX, -1);
  uint8_t f[64]; int n = 0, need = 0; uint32_t frames = 0, lastLog = 0;
  for (;;) {
    while (Serial1.available()) {
      uint8_t b = Serial1.read();
      // sync on F4 F3 F2 F1
      if (n < 4) { static const uint8_t H[4] = {0xF4, 0xF3, 0xF2, 0xF1}; if (b == H[n]) f[n++] = b; else n = (b == 0xF4) ? (f[0] = b, 1) : 0; continue; }
      f[n++] = b;
      if (n == 6) { need = 6 + (f[4] | (f[5] << 8)) + 4; if (need > (int)sizeof f || need < 14) { n = 0; continue; } }
      if (n >= 6 && n == need) {
        uint8_t* d = f + 6;
        bool ok = f[n - 4] == 0xF8 && f[n - 1] == 0xF5 && (d[0] == 0x02 || d[0] == 0x01) && d[1] == 0xAA;
        if (ok) {
          uint8_t st = d[2]; int moveCm = d[3] | (d[4] << 8), stillCm = d[6] | (d[7] << 8);
          int cm = st == 0 ? -1 : (st == 1 ? moveCm : (st == 2 ? stillCm : min(moveCm, stillCm)));
          bool p = st != 0 && cm >= 0 && cm * 10 < gSet.presenceMm;
          uint32_t now = millis(); frames++;
          { Lock l(gStateLock);
            gAir.radarOk = true; gAir.radarState = st; gAir.radarCm = cm; gAir.radarMs = now; gAir.radarFrames = frames;
            gAir.radarMoveCm = (st & 1) ? moveCm : -1; gAir.radarStillCm = (st & 2) ? stillCm : -1; gAir.radarMoveE = d[5]; gAir.radarStillE = d[8];
            // "empty" only after 10 s without a target in range (a still person can drop out for a frame or two)
            if (p) { if (!gAir.present) gAir.presentSinceMs = now; gAir.lastPresentMs = now; gAir.present = true; }
            else if (gAir.present && now - gAir.lastPresentMs > 10000) gAir.present = false; }
          if (now - lastLog > 60000) { lastLog = now; LOGI("RADAR", "%lu frames, state %u, %d cm, present %d", frames, st, cm, p); }
        }
        n = 0;
      }
    }
    if (gAir.radarOk && millis() - gAir.radarMs > 5000) { Lock l(gStateLock); gAir.radarOk = false; LOGI("RADAR", "no frames for 5 s"); }
    vTaskDelay(pdMS_TO_TICKS(20));
  }
}
