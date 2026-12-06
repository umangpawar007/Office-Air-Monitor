// Phase 1 hardware test - step 4: PEC11R rotary encoder A/B on D11/D12 (GPIO42/41, after JP1/JP2 cut)
// + push-click on D1. Internal pull-ups and PCNT glitch filter only (no external R/C).
// Shows position/clicks on the LCD and logs every detent and click.
#include <Arduino.h>
#include <ESP32Encoder.h>
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "pins.h"

class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ST7789 panel; lgfx::Bus_SPI bus; lgfx::Light_PWM light;
public:
  LGFX() {
    { auto c = bus.config(); c.spi_host = SPI2_HOST; c.freq_write = 40000000; c.pin_sclk = PIN_SPI_SCK; c.pin_mosi = PIN_SPI_MOSI;
      c.pin_miso = PIN_SPI_MISO; c.pin_dc = PIN_LCD_DC; c.dma_channel = SPI_DMA_CH_AUTO; bus.config(c); panel.setBus(&bus); }
    { auto c = panel.config(); c.pin_cs = PIN_LCD_CS; c.pin_rst = PIN_LCD_RST; c.panel_width = 240; c.panel_height = 240;
      c.memory_width = 240; c.memory_height = 320; c.invert = true; c.readable = false; c.bus_shared = true; panel.config(c); }
    { auto c = light.config(); c.pin_bl = PIN_LCD_BL; c.freq = 20000; c.pwm_channel = 7; light.config(c); panel.setLight(&light); }
    setPanel(&panel);
  }
};
static LGFX lcd;
static ESP32Encoder enc;

void setup() {
  Serial.begin(115200); uint32_t t = millis(); while (!Serial && millis() - t < 4000) delay(10); delay(300);
  Serial.println("\n=== Office Air Monitor - hwtest step 4 (rotary encoder) ===");
  pinMode(PIN_SD_CS, OUTPUT); digitalWrite(PIN_SD_CS, HIGH);
  lcd.init(); lcd.setBrightness(150); lcd.fillScreen(TFT_BLACK); lcd.setTextSize(2); lcd.setTextColor(TFT_WHITE);
  lcd.drawString("Encoder test", 6, 6);
  ESP32Encoder::useInternalWeakPullResistors = puType::up;
  enc.attachSingleEdge(PIN_ENC_A, PIN_ENC_B);   // PEC11R-...-S0024: 24 pulses/rev, 24 detents -> 1 count per detent in single-edge mode
  enc.setFilter(1023);                            // max PCNT glitch filter (~12.8 us at 80 MHz APB)
  enc.clearCount();
  pinMode(PIN_ENC_SW, INPUT_PULLUP);
  Serial.println("[ENC] turn slowly 1 full turn clockwise (expect +24), then 1 full turn back (expect 0); click 5 times");
}

void loop() {
  static int64_t last = 0; static int clicks = 0; static bool swLast = true; static uint32_t tSw = 0, tDraw = 0;
  int64_t c = enc.getCount();
  if (c != last) { Serial.printf("[ENC] count=%lld (%+lld)\n", c, c - last); last = c; }
  bool sw = digitalRead(PIN_ENC_SW);
  if (sw != swLast && millis() - tSw > 30) { tSw = millis(); swLast = sw; if (!sw) { clicks++; Serial.printf("[ENC] click #%d\n", clicks); } }
  if (millis() - tDraw > 100) { tDraw = millis(); lcd.fillRect(0, 40, 240, 60, TFT_BLACK);
    lcd.setCursor(6, 44); lcd.printf("count %lld", c); lcd.setCursor(6, 70); lcd.printf("clicks %d", clicks); }
  delay(2);
}
