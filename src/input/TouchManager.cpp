#include "input/TouchManager.h"

#include <Arduino.h>
#include <Wire.h>

#include "board_config.h"
#include "config.h"
#if PAUTV_PANEL_40
#include "display/Panel40.h"
#endif

namespace {

constexpr uint8_t REG_TD_STATUS = 0x02;  // then P1_XH, P1_XL, P1_YH, P1_YL, P1 weight and misc, P2_XH..P2_YL
constexpr size_t READ_LEN = 11;
constexpr size_t P1 = 1;                     // offsets of each point's XH in the burst
constexpr size_t P2 = 7;
constexpr uint8_t REG_G_MODE = 0xA4;         // 0: CTP_INT low while a finger is down; 1 (default): a pulse per report
constexpr uint8_t MAX_POINTS = 2;            // FT6336: more means a corrupt frame
constexpr uint8_t ERRORS_BEFORE_LOG = 10;    // rate-limits the log while the bus misbehaves

// The controller speaks in panel pixels; the TV, in screen pixels.
TouchPoint toScreen(int rawX, int rawY, TouchAxes axes) {
  const TouchPoint p = mapTouch(rawX, rawY, axes, PANEL_W, PANEL_H);
#if PAUTV_PANEL_40
  return mapTouch(scale43::source(p.x - Panel40::LEFT), scale43::source(p.y), TouchAxes{}, SCREEN_W, SCREEN_H);
#else
  return p;
#endif
}

}  // namespace

void TouchManager::resetController() {
  pinMode(PIN_TOUCH_INT, INPUT);
  pinMode(PIN_TOUCH_RST, OUTPUT);
  digitalWrite(PIN_TOUCH_RST, LOW);
  delay(TOUCH_RESET_PULSE_MS);
  digitalWrite(PIN_TOUCH_RST, HIGH);
}

void TouchManager::begin(bool present) {
  present_ = present;
  axes_ = axesForRotation(TouchAxes{TOUCH_SWAP_XY, TOUCH_INVERT_X, TOUCH_INVERT_Y}, PAUTV_ROTATION);
  PLOG("TOUCH", "%s", present_ ? "FT6336 ready, touch is the main control"
                               : "NOT FOUND, knobs and BOOT only");
  if (!present_) return;
  // The standbys wake on CTP_INT (fingerDown, App::sleepUntilWoken): a level, not a short pulse.
  Wire.beginTransmission(I2C_ADDR_TOUCH);
  Wire.write(REG_G_MODE);
  Wire.write(0);
  if (Wire.endTransmission() != 0) PLOG("TOUCH", "G_MODE not set: a touch may not wake the standby");
}

bool TouchManager::fingerDown() const { return present_ && digitalRead(PIN_TOUCH_INT) == LOW; }

InputEvent TouchManager::poll(uint32_t nowMs) {
  if (!present_ || nowMs - lastPollMs_ < TOUCH_POLL_MS) return InputEvent::None;
  lastPollMs_ = nowMs;

  uint8_t fingers = 0;
  int raw[4] = {};  // x, y of the first point, then the second's
  if (!read(fingers, raw)) {
    if (++readErrors_ == ERRORS_BEFORE_LOG) PLOG("TOUCH", "i2c reads failing");
    return InputEvent::None;
  }
  readErrors_ = 0;

  down_ = fingers > 0;
  if (down_) point_ = toScreen(raw[0], raw[1], axes_);
  const TouchPoint second = fingers >= 2 ? toScreen(raw[2], raw[3], axes_) : TouchPoint{0, 0};
  return gestureToEvent(gestures_.update(fingers, point_.x, point_.y, second.x, second.y, nowMs));
}

bool TouchManager::read(uint8_t& fingers, int (&raw)[4]) {
  Wire.beginTransmission(I2C_ADDR_TOUCH);
  Wire.write(REG_TD_STATUS);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(static_cast<uint16_t>(I2C_ADDR_TOUCH), READ_LEN, true) != READ_LEN) {
    return false;
  }

  uint8_t b[READ_LEN];
  for (size_t i = 0; i < READ_LEN; ++i) b[i] = Wire.read();

  const uint8_t points = b[0] & 0x0F;
  fingers = points <= MAX_POINTS ? points : 0;
  // XH, XL, YH, YL: 12 bits each; the high nibbles of XH and YH carry the event and the id.
  const auto coord = [&b](size_t i) { return ((b[i] & 0x0F) << 8) | b[i + 1]; };
  raw[0] = coord(P1);
  raw[1] = coord(P1 + 2);
  raw[2] = coord(P2);
  raw[3] = coord(P2 + 2);
  return true;
}
