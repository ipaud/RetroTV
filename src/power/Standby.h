#pragma once

// What "switch off" does (pure C++, host-tested in test/battery_tests.cpp). App::enterStandby acts on it.
//
// With front keys or a touch screen, off is the deep sleep (AHORRO MAX, a key or a touch wakes it) or STANDBY
// VOZ if chosen in AJUSTES > VOZ > APAGADO. Without either (the button-less tele90 v10 on an A) nothing could
// wake a deep sleep, BOOT being inside the case: off is STANDBY VOZ (three claps switch it on); if that
// cannot listen (no voice build, microphone or claps off), the remote standby (Wi-Fi left on: the web
// remote switches it on); with neither, the TV stays on. A flat battery always ends in a deep sleep;
// without keys that sleep wakes itself now and then to see whether the cell is charging.

#include <stdint.h>

#include "config.h"

enum class StandbyMode : uint8_t { StayOn, Voice, Remote, Deep };

// keys: a key or the touch screen can wake the chip. userAsked: false for a flat battery. voicePossible: STANDBY VOZ can
// listen (voice build, microphone and claps on). voiceChosen: APAGADO = STANDBY VOZ. wifiOnline: the
// web remote can reach the TV now.
inline StandbyMode standbyMode(bool keys, bool userAsked, bool voicePossible, bool voiceChosen, bool wifiOnline) {
  if (!userAsked) return StandbyMode::Deep;
  if (voicePossible && (voiceChosen || !keys)) return StandbyMode::Voice;
  if (keys) return StandbyMode::Deep;
  return wifiOnline ? StandbyMode::Remote : StandbyMode::StayOn;
}

// Button-less, woken by the timer from a flat-battery sleep: switch on only once the reading says the
// cell is charging or charged; a flat cell resting without load reads ~3.5-3.6 V and sleeps again.
inline bool flatCheckSwitchOn(uint32_t batteryMv, uint32_t resumeMv) { return batteryMv >= resumeMv; }

// Below that: a cable went in since the previous wake (lastMv; 0 = none yet, the first wake after the
// sleep began: the cell is still recovering from the load).
inline bool flatPlugged(uint32_t batteryMv, uint32_t lastMv) {
  return lastMv != 0 && batteryMv >= lastMv + FLAT_PLUG_STEP_MV;
}

// Awake while a flat cell charges (the LED breathes), until it reads FLAT_RESUME_MV. A wrong guess must not
// drain it: charging ends when the reading falls a plug step below its peak (the cable came out) or does
// not climb FLAT_CLIMB_MV in FLAT_CLIMB_MS.
class FlatCharge {
 public:
  FlatCharge(uint32_t mv, uint32_t ms) : peakMv_(mv), baseMv_(mv), baseMs_(ms) {}
  bool charging(uint32_t mv, uint32_t ms) {
    if (mv > peakMv_) peakMv_ = mv;
    if (mv + FLAT_PLUG_STEP_MV <= peakMv_) return false;
    if (ms - baseMs_ < FLAT_CLIMB_MS) return true;
    if (mv < baseMv_ + FLAT_CLIMB_MV) return false;
    baseMv_ = mv;
    baseMs_ = ms;
    return true;
  }

 private:
  uint32_t peakMv_;
  uint32_t baseMv_;
  uint32_t baseMs_;
};
