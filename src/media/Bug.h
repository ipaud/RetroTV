#pragma once

// A channel's "mosca" (TV station bug): a small logo blended over a corner of the picture while
// it plays. Pure header: tested on the host.
//
// File /retrotv/logos/<channel id>.bug, made by tools/make_bug.py:
//   "BUG1", width u16 LE, height u16 LE, then width*height RGB565 pixels as the panel takes them
//   (high byte first), then width*height alpha bytes.

#include <stddef.h>
#include <stdint.h>

constexpr size_t BUG_HEADER_SIZE = 8;
constexpr uint16_t BUG_MAX_W = 128;
constexpr uint16_t BUG_MAX_H = 64;

struct Bug {
  uint16_t w = 0;
  uint16_t h = 0;
  const uint16_t* rgb = nullptr;   // panel order, like VideoBlock::pixels
  const uint8_t* alpha = nullptr;
  bool valid() const { return w != 0 && h != 0 && rgb != nullptr && alpha != nullptr; }
};

inline size_t bugBodySize(uint16_t w, uint16_t h) { return static_cast<size_t>(w) * h * 3; }

inline bool parseBugHeader(const uint8_t* head, size_t len, uint16_t& w, uint16_t& h) {
  if (len < BUG_HEADER_SIZE || head[0] != 'B' || head[1] != 'U' || head[2] != 'G' || head[3] != '1') return false;
  w = static_cast<uint16_t>(head[4] | head[5] << 8);
  h = static_cast<uint16_t>(head[6] | head[7] << 8);
  return w >= 1 && w <= BUG_MAX_W && h >= 1 && h <= BUG_MAX_H;
}

inline uint16_t swap565(uint16_t v) { return static_cast<uint16_t>(v >> 8 | v << 8); }

// src over dst, both plain RGB565, a = 0..255.
inline uint16_t blend565(uint16_t dst, uint16_t src, unsigned a) {
  const unsigned inv = 255 - a;
  const unsigned r = (((src >> 11) & 31) * a + ((dst >> 11) & 31) * inv + 127) / 255;
  const unsigned g = (((src >> 5) & 63) * a + ((dst >> 5) & 63) * inv + 127) / 255;
  const unsigned b = ((src & 31) * a + (dst & 31) * inv + 127) / 255;
  return static_cast<uint16_t>(r << 11 | g << 5 | b);
}

// Blends the part of the bug (top-left at ox, oy on the screen) that falls inside a decoded block
// (top-left bx, by, bw x bh pixels in panel order). `opacity` scales the bug's own alpha.
inline void blendBug(uint16_t* px, int bx, int by, int bw, int bh, const Bug& bug, int ox, int oy, uint8_t opacity) {
  const int x0 = bx > ox ? bx : ox;
  const int y0 = by > oy ? by : oy;
  const int x1 = bx + bw < ox + bug.w ? bx + bw : ox + bug.w;
  const int y1 = by + bh < oy + bug.h ? by + bh : oy + bug.h;
  for (int y = y0; y < y1; ++y) {
    for (int x = x0; x < x1; ++x) {
      const size_t i = static_cast<size_t>(y - oy) * bug.w + static_cast<size_t>(x - ox);
      const unsigned a = (bug.alpha[i] * opacity + 127u) / 255u;
      if (a == 0) continue;
      uint16_t& p = px[static_cast<size_t>(y - by) * bw + static_cast<size_t>(x - bx)];
      p = swap565(blend565(swap565(p), swap565(bug.rgb[i]), a));
    }
  }
}
