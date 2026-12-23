// RetroTV MAX: first test of the 4 inch board, before the TV's firmware and the case (docs/TEST_PLAN.md, T23).
// It uses the TV's own panel and touch code. pio run -e max_test -t upload
// BOOT: next page. BOOT held 1 s: restart at the other SPI speed, 80 or 40 MHz, on the same page.

#include <Arduino.h>
#include <Wire.h>

#include "Pages.h"
#include "board_config.h"
#include "config.h"
#include "display/Panel40.h"
#include "input/TouchManager.h"

namespace {

constexpr int32_t SLOW_SPI_HZ = 40000000;
constexpr uint32_t TOUCH_BOOT_MS = 300;    // the controller's own start-up
constexpr uint32_t VIDEO_FRAMES = 100;     // per measurement
constexpr uint32_t RESULT_MS = 5000;

// Speed and page across a restart. Garbage after a power cut: then the first page at full speed.
constexpr uint32_t SAVED_MAGIC = 0x4D415800;
RTC_NOINIT_ATTR uint32_t saved;
constexpr uint32_t pack(bool slow, uint8_t page) { return SAVED_MAGIC | (slow ? 0x10u : 0u) | page; }
constexpr bool isSaved(uint32_t v) { return (v & 0xFFFFFF00) == SAVED_MAGIC && (v & 0x0F) < pages::PAGE_COUNT; }
static_assert(isSaved(pack(true, pages::TOUCH)) && !isSaved(0) && !isSaved(0xFFFFFFFF), "saved state");

Arduino_ESP32SPI bus(PIN_LCD_DC, PIN_LCD_CS, PIN_LCD_SCLK, PIN_LCD_MOSI, PIN_LCD_MISO, FSPI);
Panel40 gfx(&bus, GFX_NOT_DEFINED, PAUTV_ROTATION, LCD_IPS_INVERT);
TouchManager touch;

bool slow = false;
uint8_t page = pages::SHAPE;
pages::Status status{};
uint32_t bootDownMs = 0;  // 0 = BOOT up

uint32_t frame = 0;
uint32_t sumUs = 0;
uint32_t maxUs = 0;
uint32_t resultMs = 0;    // when the result went up; 0 = measuring

uint8_t hits = 0;         // one bit per target
int lastLine = -1;

bool answers(uint8_t address) {
  Wire.beginTransmission(address);
  return Wire.endTransmission() == 0;
}

void show(uint8_t next) {
  page = next;
  frame = sumUs = maxUs = resultMs = 0;
  hits = 0;
  lastLine = -1;
  Serial.printf("page %d %s, spi %d MHz\n", page + 1, pages::TITLES[page], status.spiMhz);
  if (page == pages::SHAPE) pages::drawShape(gfx, status);
  if (page == pages::COLOURS) pages::drawColours(gfx, status);
  if (page == pages::TOUCH) pages::drawTouch(gfx, status);
}

void pollBoot() {
  const bool down = digitalRead(PIN_BOOT_BTN) == LOW;
  const uint32_t now = millis();
  if (down && bootDownMs == 0) bootDownMs = now;
  if (bootDownMs == 0) return;
  const uint32_t held = now - bootDownMs;
  if (down && held >= BUTTON_LONG_PRESS_MS) {
    digitalWrite(PIN_LCD_BL, LOW);  // dark at once: the hold was taken. BOOT must be up at the restart (it is GPIO0)
    while (digitalRead(PIN_BOOT_BTN) == LOW) delay(10);
    delay(BUTTON_DEBOUNCE_MS);
    saved = pack(!slow, page);
    ESP.restart();
  }
  if (down) return;
  bootDownMs = 0;
  if (held >= BUTTON_DEBOUNCE_MS) show((page + 1) % pages::PAGE_COUNT);
}

void measureVideo() {
  if (resultMs != 0) {
    if (millis() - resultMs >= RESULT_MS) frame = sumUs = maxUs = resultMs = 0;
    return;
  }
  const uint32_t us = pages::sendFrame(gfx, [](int x, int y) { return pages::videoPixel(x, y, frame); });
  sumUs += us;
  maxUs = max(maxUs, us);
  if (++frame < VIDEO_FRAMES) return;
  const uint32_t avgUs = sumUs / VIDEO_FRAMES;
  Serial.printf("video: spi %d MHz, frame avg %lu us, max %lu us (20 fps: 50000)\n", status.spiMhz,
                static_cast<unsigned long>(avgUs), static_cast<unsigned long>(maxUs));
  pages::drawVideoResult(gfx, status, avgUs, maxUs);
  resultMs = millis();
}

void followFinger() {
  // The case's button shares SDA with the touch (GND on IO16). Read between I2C transfers, as the TV does.
  const bool button = digitalRead(PIN_I2C_SDA) == LOW;
  touch.poll(millis());
  const bool down = touch.touching() && !button;
  const TouchPoint p = touch.point();

  const int hit = down ? pages::targetAt(p.x, p.y) : -1;
  if (hit >= 0 && (hits & 1 << hit) == 0) {
    hits |= 1 << hit;
    pages::drawTarget(gfx, hit, true);
    Serial.printf("touch: target %d at %d,%d (its centre %d,%d)\n", hit + 1, p.x, p.y, pages::TARGETS[hit].x,
                  pages::TARGETS[hit].y);
  }
  if (down) gfx.fillCircle(p.x, p.y, 2, RGB565_MAGENTA);

  const int line = button ? -2 : down ? p.y * SCREEN_W + p.x : -3;
  if (line == lastLine) return;
  lastLine = line;
  char text[33];
  if (button) snprintf(text, sizeof(text), "BOTON PULSADO");
  else if (down) snprintf(text, sizeof(text), "x %d  y %d", p.x, p.y);
  else snprintf(text, sizeof(text), hits == (1 << pages::TARGET_COUNT) - 1 ? "LOS CINCO BIEN" : "sin dedo");
  pages::drawTouchLine(gfx, text, button ? RGB565_ORANGE : RGB565_GREEN);
}

}  // namespace

void setup() {
  Serial.begin(115200);
  Serial.setTxTimeoutMs(1);  // never wait for a computer that is not reading (src/main.cpp)
  pinMode(PIN_BOOT_BTN, INPUT_PULLUP);
  pinMode(PIN_AMP_EN, OUTPUT);
  digitalWrite(PIN_AMP_EN, HIGH);  // amplifier off
  pinMode(PIN_LCD_BL, OUTPUT);
  digitalWrite(PIN_LCD_BL, LOW);

  if (isSaved(saved)) {
    slow = (saved & 0x10) != 0;
    page = saved & 0x0F;
  }
  const int32_t hz = slow ? SLOW_SPI_HZ : PAUTV_SPI_HZ;

  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, I2C_FREQ_HZ);
  touch.resetController();
  delay(TOUCH_BOOT_MS);
  status = pages::Status{static_cast<int>(hz / 1000000), static_cast<int>((ESP.getPsramSize() + (1 << 19)) >> 20),
                         answers(I2C_ADDR_TOUCH), answers(I2C_ADDR_ES8311)};
  touch.begin(status.touch);
  const bool panel = gfx.begin(hz);
  Serial.printf("RetroTV MAX test: panel %s, touch %s, codec %s, psram %d MB\n", panel ? "ok" : "FAILED",
                status.touch ? "yes" : "NO", status.codec ? "yes" : "NO", status.psramMb);
  show(page);
  digitalWrite(PIN_LCD_BL, HIGH);
}

void loop() {
  pollBoot();
  if (page == pages::STILL) pages::sendFrame(gfx, pages::stillPixel);
  if (page == pages::VIDEO) measureVideo();
  if (page == pages::TOUCH) followFinger();
  delay(1);
}
