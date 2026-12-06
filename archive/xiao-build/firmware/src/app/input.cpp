// IN / OUT buttons (internal pull-ups, no external parts). High-priority task polling every 5 ms with a 30 ms
// debounce. Latency = first edge -> press accepted and handled (recorded in gHealth for the <100 ms check).
#include "app.h"
#if OAM_ENCODER
#include <ESP32Encoder.h>
#endif

struct Btn { int pin; bool in; bool stable = false, raw = false; uint32_t tChange = 0; uint64_t tEdgeUs = 0; };

void inputTask(void*) {
  Btn b[2] = {{PIN_BTN_IN, true}, {PIN_BTN_OUT, false}};
  for (auto& x : b) pinMode(x.pin, INPUT_PULLUP);
  TickType_t last = xTaskGetTickCount();
  for (;;) {
    uint32_t now = millis();
    for (auto& x : b) {
      bool r = !digitalRead(x.pin);
      if (r != x.raw) { x.raw = r; x.tChange = now; if (r && !x.stable) x.tEdgeUs = esp_timer_get_time(); }
      if (r != x.stable && now - x.tChange >= 30) {
        x.stable = r;
        if (r) {
          attPress(x.in, now - 30);
          uint32_t lat = (uint32_t)(esp_timer_get_time() - x.tEdgeUs);
          gHealth.inputPresses++; if (lat > gHealth.inputLatMaxUs) gHealth.inputLatMaxUs = lat;
          LOGI("BTN", "%s accepted %lu ms after the edge", x.in ? "IN" : "OUT", lat / 1000);
        }
      }
    }
    vTaskDelayUntil(&last, pdMS_TO_TICKS(5));
  }
}
