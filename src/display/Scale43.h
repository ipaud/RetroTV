#pragma once

// 320 x 240 -> 426 x 320: what the 4 inch panel (480 x 320) shows of the TV's picture, 4/3 the size. Three source
// pixels become four, each the average of the area it covers, so a group of three needs no neighbour outside it and
// video blocks can be scaled one by one. Pure C++: tested on the host (test/scale_tests.cpp).

#include <stdint.h>

#include "display/BlockClip.h"

namespace scale43 {

// First panel pixel of a source column or row. Rectangles that touch in the source touch on the panel.
constexpr int edge(int v) { return v * 4 / 3; }

constexpr ClipRect rect(int x, int y, int w, int h) {
  return ClipRect{edge(x), edge(y), edge(x + w) - edge(x), edge(y + h) - edge(y)};
}

// Source pixel under a panel pixel (touch); the caller takes the picture's offset off first and clamps.
constexpr int source(int v) { return v * 3 / 4; }

constexpr uint16_t swap(uint16_t c) { return static_cast<uint16_t>(c << 8 | c >> 8); }

// a/3 + 2b/3 in RGB565 (11/32 and 21/32), the three channels at once.
constexpr uint16_t mix(uint16_t a, uint16_t b) {
  constexpr uint32_t MASK = 0x07E0F81F;
  const uint32_t sa = (a | static_cast<uint32_t>(a) << 16) & MASK;
  const uint32_t sb = (b | static_cast<uint32_t>(b) << 16) & MASK;
  const uint32_t m = (sa * 11 + sb * 21) >> 5 & MASK;
  return static_cast<uint16_t>(m | m >> 16);
}

// The two source pixels a panel pixel mixes: a third of `far` and two of `near` (the same one = no mix).
struct Pair {
  int far;
  int near;
};
constexpr Pair pairAt(int panel, int first, int last) {
  const int base = panel / 4 * 3;
  const int phase = panel & 3;
  const int near = phase == 0 ? base : phase == 3 ? base + 2 : base + 1;
  const int far = phase == 1 ? base : phase == 2 ? base + 2 : near;
  const auto clamp = [first, last](int v) { return v < first ? first : v > last ? last : v; };
  return Pair{clamp(far), clamp(near)};
}

// Panel row `panelY` of the block `src` (rows src.w apart), big endian for the panel. `line` holds src.w pixels.
inline void row(const uint16_t* pixels, bool bigEndian, const ClipRect& src, int panelY, uint16_t* line, uint16_t* out) {
  const Pair rows = pairAt(panelY, src.y, src.y + src.h - 1);
  const uint16_t* a = pixels + (rows.far - src.y) * src.w;
  const uint16_t* b = pixels + (rows.near - src.y) * src.w;
  for (int i = 0; i < src.w; ++i) {
    const uint16_t pa = bigEndian ? swap(a[i]) : a[i];
    const uint16_t pb = bigEndian ? swap(b[i]) : b[i];
    line[i] = a == b ? pb : mix(pa, pb);
  }

  int x = edge(src.x);
  const int end = edge(src.x + src.w);
  const int last = src.x + src.w - 1;
  const auto single = [&](int px) {
    const Pair p = pairAt(px, src.x, last);
    *out++ = swap(p.far == p.near ? line[p.near - src.x] : mix(line[p.far - src.x], line[p.near - src.x]));
  };
  while (x < end && (x & 3) != 0) single(x++);
  const uint16_t* in = line + (x / 4 * 3 - src.x);
  for (; x + 4 <= end; x += 4, in += 3) {  // whole groups: nearly every pixel of a video block
    *out++ = swap(in[0]);
    *out++ = swap(mix(in[0], in[1]));
    *out++ = swap(mix(in[2], in[1]));
    *out++ = swap(in[2]);
  }
  while (x < end) single(x++);
}

}  // namespace scale43
