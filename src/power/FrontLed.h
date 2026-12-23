#pragma once

// The front LED through the LEDC, so it can breathe (charging with the TV off, power/LedPattern.h). Only
// the standby loops and the flat-battery wait drive it here; off() hands the pin back to plain GPIO, the
// way deepSleep() latches it. The TV running keeps digitalWrite.

#include <Arduino.h>

#include "board_config.h"
#include "config.h"

namespace frontLed {

inline bool& pwm() {
  static bool attached = false;
  return attached;
}

// 0 = off, 255 = fully on.
inline void set(uint8_t level) {
  if (!pwm()) {
    ledcSetup(LED_PWM_CHANNEL, LED_PWM_HZ, 8);
    ledcAttachPin(PIN_LED_FRONT, LED_PWM_CHANNEL);
    pwm() = true;
  }
  ledcWrite(LED_PWM_CHANNEL, level);
}

inline void off() {
  if (pwm()) {
    ledcDetachPin(PIN_LED_FRONT);
    pinMode(PIN_LED_FRONT, OUTPUT);
    pwm() = false;
  }
  digitalWrite(PIN_LED_FRONT, LOW);
}

}  // namespace frontLed
