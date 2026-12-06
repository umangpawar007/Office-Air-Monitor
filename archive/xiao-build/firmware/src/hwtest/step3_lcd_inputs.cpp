// Phase 1 hardware test - step 3: 1.54" ST7789 LCD + backlight PWM, microSD on the same SPI bus,
// IN (D0) and OUT (D3) buttons with internal pull-ups, VEML7700 auto-brightness demo. No external R/C parts.
#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <Wire.h>
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "pins.h"

class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ST7789 panel; lgfx::Bus_SPI bus; lgfx::Light_PWM light;
public:
  LGFX() {
    { auto c = bus.config(); c.spi_host = SPI2_HOST; c.spi_mode = 0; c.freq_write = 40000000; c.freq_read = 16000000;
      c.spi_3wire = false; c.use_lock = true; c.dma_channel = SPI_DMA_CH_AUTO;
      c.pin_sclk = PIN_SPI_SCK; c.pin_mosi = PIN_SPI_MOSI; c.pin_miso = PIN_SPI_MISO; c.pin_dc = PIN_LCD_DC;
      bus.config(c); panel.setBus(&bus); }
    { auto c = panel.config(); c.pin_cs = PIN_LCD_CS; c.pin_rst = PIN_LCD_RST; c.pin_busy = -1;
      c.panel_width = 240; c.panel_height = 240; c.memory_width = 240; c.memory_height = 320;
      c.offset_x = 0; c.offset_y = 0; c.offset_rotation = 0; c.readable = false; c.invert = true;
      c.rgb_order = false; c.dlen_16bit = false; c.bus_shared = true; panel.config(c); }
    { auto c = light.config(); c.pin_bl = PIN_LCD_BL; c.invert = false; c.freq = 20000; c.pwm_channel = 7;
      light.config(c); panel.setLight(&light); }
    setPanel(&panel);
  }
};
static LGFX lcd;
static bool sdOk = false;

enum Btn { BTN_NONE, BTN_IN, BTN_OUT, BTN_BOTH };
static Btn readBtn() { bool i = !digitalRead(PIN_BTN_IN), o = !digitalRead(PIN_BTN_OUT); return i && o ? BTN_BOTH : i ? BTN_IN : o ? BTN_OUT : BTN_NONE; }
static const char* btnName(Btn b) { return b == BTN_IN ? "IN" : b == BTN_OUT ? "OUT" : b == BTN_BOTH ? "BOTH" : "none"; }

static int32_t vemlRaw() { Wire.beginTransmission(ADDR_VEML7700); Wire.write(0x04); if (Wire.endTransmission(false)) return -1;
  if (Wire.requestFrom((int)ADDR_VEML7700, 2) != 2) return -1; uint16_t lo = Wire.read(), hi = Wire.read(); return lo | (hi << 8); }

void setup() {
  Serial.begin(115200); uint32_t t = millis(); while (!Serial && millis() - t < 4000) delay(10); delay(300);
  Serial.println("\n=== Office Air Monitor - hwtest step 3 (LCD, SD shared SPI, buttons, USB sense) ===");
  pinMode(PIN_LCD_CS, OUTPUT); digitalWrite(PIN_LCD_CS, HIGH);
  pinMode(PIN_SD_CS, OUTPUT); digitalWrite(PIN_SD_CS, HIGH);
  bool ok = lcd.init(); lcd.setBrightness(160);
  Serial.printf("[LCD] init=%d size=%dx%d\n", ok, lcd.width(), lcd.height());
  const uint32_t cols[4] = {TFT_RED, TFT_GREEN, TFT_BLUE, TFT_WHITE};
  for (auto c : cols) { lcd.fillScreen(c); delay(400); }
  uint32_t t0 = millis(); for (int i = 0; i < 20; i++) lcd.fillScreen(i & 1 ? TFT_BLACK : TFT_NAVY);
  float fps = 20000.0f / (millis() - t0);
  Serial.printf("[LCD] full-screen fill %.1f fps @40 MHz\n", fps);
  lcd.fillScreen(TFT_BLACK); lcd.setTextColor(TFT_WHITE); lcd.setTextSize(2);
  lcd.drawString("Office Air Monitor", 6, 6); lcd.drawString("hwtest step 3", 6, 30);
  lcd.drawRect(0, 0, 240, 240, TFT_YELLOW);  // edge check: all 4 sides must be visible
  for (int b = 0; b <= 255; b += 51) { lcd.setBrightness(b); Serial.printf("[BL] brightness %d/255\n", b); delay(500); }
  lcd.setBrightness(160);

  // SD on the same SPI bus (after LCD)
  SPI.begin(PIN_SPI_SCK, PIN_SPI_MISO, PIN_SPI_MOSI, PIN_SD_CS);
  sdOk = SD.begin(PIN_SD_CS, SPI, 20000000);
  if (sdOk) {
    File f = SD.open("/hwtest/step3.txt", FILE_WRITE); size_t w = f ? f.print("shared SPI test\n") : 0; if (f) f.close();
    lcd.fillRect(0, 60, 240, 20, TFT_DARKGREEN); lcd.drawString("SD + LCD shared OK", 6, 62);
    f = SD.open("/hwtest/step3.txt"); String r = f ? f.readString() : ""; if (f) f.close();
    Serial.printf("[SD] %s shared-bus mount, write %u B, read back '%s'\n", (w > 0 && r.startsWith("shared")) ? "PASS" : "FAIL", (unsigned)w, r.c_str());
  } else Serial.println("[SD] FAIL mount on shared bus");
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, I2C_FREQ_HZ);
  Wire.beginTransmission(ADDR_VEML7700); Wire.write(0x00); Wire.write(0x00); Wire.write(0x00); Wire.endTransmission();
  pinMode(PIN_BTN_IN, INPUT_PULLUP); pinMode(PIN_BTN_OUT, INPUT_PULLUP);
  Serial.println("[IO] press IN and OUT a few times; values print on every change and every 5 s");
}

void loop() {
  static Btn last = BTN_NONE, stable = BTN_NONE; static uint32_t tChange = 0, tPrint = 0, tDraw = 0; static int nIn = 0, nOut = 0;
  Btn b = readBtn();
  if (b != last) { last = b; tChange = millis(); }
  if (b != stable && millis() - tChange > 30) {  // 30 ms debounce
    stable = b; if (b == BTN_IN) nIn++; if (b == BTN_OUT) nOut++;
    Serial.printf("[BTN] %s  counts IN=%d OUT=%d\n", btnName(b), nIn, nOut);
  }
  if (millis() - tDraw > 250) {
    tDraw = millis();
    int32_t raw = vemlRaw(); float lux = raw >= 0 ? raw * 0.0576f : -1;
    uint8_t bl = lux < 0 ? 160 : (uint8_t)constrain(20 + lux * 2.0f, 20, 255);  // demo curve
    lcd.setBrightness(bl);
    lcd.fillRect(0, 90, 240, 140, TFT_BLACK); lcd.setTextColor(TFT_CYAN);
    lcd.setCursor(6, 116); lcd.printf("button %s", btnName(stable));
    lcd.setCursor(6, 140); lcd.printf("IN %d  OUT %d", nIn, nOut);
    lcd.setCursor(6, 188); lcd.printf("lux %.1f  BL %d", lux, bl);
    if (millis() - tPrint > 5000) { tPrint = millis();
      Serial.printf("[IO] btn=%s | lux=%.1f bl=%u | IN=%d OUT=%d\n", btnName(stable), lux, bl, nIn, nOut); }
  }
  delay(5);
}
