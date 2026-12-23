#pragma once

// The WS2812 behind the board glows with the picture, like a CRT lighting the inside of its cabinet
// (pure C++, host-tested in test/host_tests.cpp). The video task averages a grid of each decoded
// frame; the app loop eases the LED towards that colour.

#include <stdint.h>

#include "config.h"

// Average colour of a frame from every GLOW_SAMPLE_STEP-th pixel of every GLOW_SAMPLE_STEP-th row.
struct GlowSum {
  uint32_t r = 0, g = 0, b = 0, n = 0;

  // One decoded block, big-endian RGB565 rows `w` pixels apart (a VideoBlock).
  void addBlock(const uint16_t* pixels, int w, int h) {
    for (int row = 0; row < h; row += GLOW_SAMPLE_STEP) {
      for (int col = 0; col < w; col += GLOW_SAMPLE_STEP) {
        const uint16_t be = pixels[row * w + col];
        const uint32_t px = static_cast<uint16_t>(be >> 8 | be << 8);
        r += px >> 11;
        g += px >> 5 & 0x3F;
        b += px & 0x1F;
        ++n;
      }
    }
  }

  // 0xRRGGBB; black when nothing was added.
  uint32_t rgb() const {
    if (n == 0) return 0;
    return (r * 255 / (31 * n)) << 16 | (g * 255 / (63 * n)) << 8 | b * 255 / (31 * n);
  }
};

// Eases towards the frame colour by 1/GLOW_EASE_DIV each loop tick, so a cut fades over a few
// frames instead of flashing.
struct GlowFade {
  uint16_t level[3] = {};  // R, G, B in 8.8 fixed point

  // The LED's 0xRRGGBB for this tick: gamma 2 (the WS2812 is linear, the picture is not), white = max.
  uint32_t step(uint32_t target, uint8_t max) {
    uint32_t out = 0;
    for (int i = 0; i < 3; ++i) {
      const int shift = 16 - 8 * i;
      const int32_t to = static_cast<int32_t>(target >> shift & 0xFF) << 8;
      level[i] = static_cast<uint16_t>(level[i] + (to - level[i]) / GLOW_EASE_DIV);
      const uint32_t v = (level[i] + 128u) >> 8;  // rounded: truncation would stop one short
      out |= (v * v * max / (255u * 255u)) << shift;
    }
    return out;
  }
};
