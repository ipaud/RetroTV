// Host tests: the 4/3 scaling of the 4 inch panel.

#include <vector>

#include "check.h"
#include "display/Scale43.h"

namespace {

using scale43::edge;

// Scales a block of a W x H picture and pastes it on the panel canvas, counting how often each pixel is written.
struct Canvas {
  static constexpr int W = 320, H = 240, PW = 426, PH = 320;
  std::vector<uint16_t> px = std::vector<uint16_t>(PW * PH, 0);
  std::vector<int> writes = std::vector<int>(PW * PH, 0);

  void draw(const std::vector<uint16_t>& picture, const ClipRect& b, bool bigEndian) {
    std::vector<uint16_t> block(b.w * b.h), line(b.w), out(edge(b.x + b.w) - edge(b.x));
    for (int y = 0; y < b.h; ++y) {
      for (int x = 0; x < b.w; ++x) {
        const uint16_t c = picture[(b.y + y) * W + b.x + x];
        block[y * b.w + x] = bigEndian ? scale43::swap(c) : c;
      }
    }
    for (int y = edge(b.y); y < edge(b.y + b.h); ++y) {
      scale43::row(block.data(), bigEndian, b, y, line.data(), out.data());
      for (size_t i = 0; i < out.size(); ++i) {
        px[y * PW + edge(b.x) + i] = scale43::swap(out[i]);
        ++writes[y * PW + edge(b.x) + i];
      }
    }
  }
};

void testEdges() {
  CHECK(edge(0) == 0 && edge(3) == 4 && edge(Canvas::W) == Canvas::PW && edge(Canvas::H) == Canvas::PH);
  for (int x = 0; x < Canvas::W; ++x) {
    CHECK(edge(x + 1) > edge(x));  // a one pixel line never vanishes
    const int back = scale43::source(edge(x));
    CHECK(back == x || back == x - 1);
  }
}

void testMix() {
  bool same = true;
  for (int c = 0; c <= 0xFFFF; ++c) same = same && scale43::mix(c, c) == c;
  CHECK(same);  // flat areas keep their exact colour
  CHECK(scale43::mix(0xFFFF, 0x0000) == ((10 << 11) | (21 << 5) | 10));
  CHECK(scale43::mix(0x0000, 0xFFFF) == ((20 << 11) | (41 << 5) | 20));
}

void testGroup() {  // three pixels, one row: first, 1/3+2/3, 2/3+1/3, last
  const uint16_t in[3] = {0xF800, 0x07E0, 0x001F};
  uint16_t line[3], out[4];
  scale43::row(in, false, ClipRect{0, 0, 3, 1}, 0, line, out);
  CHECK(scale43::swap(out[0]) == in[0] && scale43::swap(out[3]) == in[2]);
  CHECK(scale43::swap(out[1]) == scale43::mix(in[0], in[1]) && scale43::swap(out[2]) == scale43::mix(in[2], in[1]));
}

// Blocks as the JPEG decoder and the OSD clipping cut them: every panel pixel once, flat colour untouched.
void testBlocksTile() {
  std::vector<uint16_t> flat(Canvas::W * Canvas::H, 0x5ACB);
  Canvas c;
  for (int y = 0; y < Canvas::H; y += 16) {
    for (int x = 0; x < Canvas::W; x += 128) {
      const ClipRect block{x, y, x + 128 > Canvas::W ? Canvas::W - x : 128, 16};
      forEachVisibleSpan(block, ClipRect{197, 11, 115, 34}, [&](const ClipRect& s, int) { c.draw(flat, s, true); });
    }
  }
  c.draw(flat, ClipRect{197, 11, 115, 34}, false);
  bool once = true, colour = true;
  for (size_t i = 0; i < c.px.size(); ++i) {
    once = once && c.writes[i] == 1;
    colour = colour && c.px[i] == 0x5ACB;
  }
  CHECK(once);
  CHECK(colour);
}

// Every position and size: no source pixel outside the block is read (the sanitizers watch the exact-size buffers).
void testAnyAlignment() {
  std::vector<uint16_t> picture(Canvas::W * Canvas::H);
  for (size_t i = 0; i < picture.size(); ++i) picture[i] = static_cast<uint16_t>(i * 31);
  Canvas c;
  for (int x = 0; x < 6; ++x) {
    for (int w = 1; w < 12; ++w) {
      for (int h = 1; h < 5; ++h) c.draw(picture, ClipRect{x, x, w, h}, (w & 1) != 0);
    }
  }
  CHECK(c.px[0] == picture[0]);
}

}  // namespace

void runScaleTests() {
  testEdges();
  testMix();
  testGroup();
  testBlocksTile();
  testAnyAlignment();
}
