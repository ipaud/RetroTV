#pragma once

// Touch gesture classification and axis mapping. Pure C++: no Arduino, tested on the host
// (test/host_tests.cpp). Unsigned time maths survives the millis() wrap.

#include <stdint.h>

#include "app_types.h"
#include "config.h"

enum class Gesture : uint8_t { None, Tap, SwipeLeft, SwipeRight, SwipeUp, SwipeDown, LongPress, Pinch };

struct GestureConfig {
  int tapMaxPx = TOUCH_TAP_MAX_PX;
  int swipeMinPx = TOUCH_SWIPE_MIN_PX;
  uint32_t longPressMs = TOUCH_LONG_PRESS_MS;
  int pinchMinPx = TOUCH_PINCH_MIN_PX;
};

class GestureDetector {
 public:
  explicit GestureDetector(GestureConfig config = GestureConfig{}) : c_(config) {}

  // Feed every poll with the fingers on the glass and their points (screen coordinates; the
  // second only counts with two). Tap, swipes and pinch are reported once every finger is up;
  // a long press fires once while the finger is still down. Two fingers at any moment make the
  // whole contact a pinch or nothing: the one left behind as they lift is no tap.
  Gesture update(uint8_t fingers, int x, int y, int x2, int y2, uint32_t nowMs) {
    if (fingers >= 2) {
      const int d = spread(x, y, x2, y2);
      if (!two_) spread0_ = d;
      two_ = true;
      spread_ = d;
    }
    if (fingers > 0) {
      if (!active_) {
        active_ = true;
        longFired_ = false;
        x0_ = x_ = x;
        y0_ = y_ = y;
        t0_ = nowMs;
        return Gesture::None;
      }
      x_ = x;
      y_ = y;
      if (!two_ && !longFired_ && isStill() && nowMs - t0_ >= c_.longPressMs) {
        longFired_ = true;
        return Gesture::LongPress;
      }
      return Gesture::None;
    }

    if (!active_) return Gesture::None;
    active_ = false;
    const bool two = two_;
    two_ = false;
    if (longFired_) return Gesture::None;
    // Closed to half the start, and by a real distance: two still fingers that wobble are not one.
    if (two) return spread_ * 2 <= spread0_ && spread0_ - spread_ >= c_.pinchMinPx ? Gesture::Pinch : Gesture::None;
    if (isStill()) return Gesture::Tap;

    const int dx = x_ - x0_;
    const int dy = y_ - y0_;
    const int adx = dx < 0 ? -dx : dx;
    const int ady = dy < 0 ? -dy : dy;
    if ((adx > ady ? adx : ady) < c_.swipeMinPx) return Gesture::None;
    if (adx >= ady) return dx < 0 ? Gesture::SwipeLeft : Gesture::SwipeRight;
    return dy < 0 ? Gesture::SwipeUp : Gesture::SwipeDown;  // screen y grows downwards
  }

 private:
  bool isStill() const {
    const int dx = x_ - x0_;
    const int dy = y_ - y0_;
    return dx <= c_.tapMaxPx && dx >= -c_.tapMaxPx && dy <= c_.tapMaxPx && dy >= -c_.tapMaxPx;
  }

  // Manhattan: a threshold needs no square root.
  static int spread(int x, int y, int x2, int y2) {
    const int dx = x2 - x;
    const int dy = y2 - y;
    return (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
  }

  GestureConfig c_;
  bool active_ = false;
  bool longFired_ = false;
  bool two_ = false;
  int x0_ = 0, y0_ = 0, x_ = 0, y_ = 0;
  int spread0_ = 0, spread_ = 0;  // between the two fingers: when the second landed, and the last
  uint32_t t0_ = 0;
};

// Tap = OSD, left/right = channel, up/down = volume, hold = menu, pinch = off (the CRT closing).
inline InputEvent gestureToEvent(Gesture g) {
  switch (g) {
    case Gesture::Tap: return InputEvent::ToggleOsd;
    case Gesture::SwipeLeft: return InputEvent::ChPrev;
    case Gesture::SwipeRight: return InputEvent::ChNext;
    case Gesture::SwipeUp: return InputEvent::VolUp;
    case Gesture::SwipeDown: return InputEvent::VolDown;
    case Gesture::LongPress: return InputEvent::Menu;
    case Gesture::Pinch: return InputEvent::Power;
    case Gesture::None: break;
  }
  return InputEvent::None;
}

// How the controller's native portrait frame maps onto the landscape screen.
// A capacitive panel needs no calibration: only these three flags.
struct TouchAxes {
  bool swapXY;
  bool invertX;
  bool invertY;
};

struct TouchPoint {
  int16_t x;
  int16_t y;
};

// Board flags describe rotation 1; rotation 3 is the same picture turned 180 degrees.
inline TouchAxes axesForRotation(TouchAxes rotation1, uint8_t rotation) {
  if (rotation != 3) return rotation1;
  return TouchAxes{rotation1.swapXY, !rotation1.invertX, !rotation1.invertY};
}

inline TouchPoint mapTouch(int rawX, int rawY, TouchAxes axes, int screenW, int screenH) {
  int x = axes.swapXY ? rawY : rawX;
  int y = axes.swapXY ? rawX : rawY;
  if (axes.invertX) x = screenW - 1 - x;
  if (axes.invertY) y = screenH - 1 - y;
  x = x < 0 ? 0 : (x >= screenW ? screenW - 1 : x);
  y = y < 0 ? 0 : (y >= screenH ? screenH - 1 : y);
  return TouchPoint{static_cast<int16_t>(x), static_cast<int16_t>(y)};
}
