// Host tests: the channel bug (mosca) file format and its blend over a decoded block.

#include <vector>

#include "check.h"
#include "media/Bug.h"

namespace {

constexpr uint16_t RED = 0xF800, BLUE = 0x001F;

// A w x h bug, all one colour (panel order) and one alpha.
struct TestBug {
  std::vector<uint16_t> rgb;
  std::vector<uint8_t> alpha;
  Bug bug;
  TestBug(uint16_t w, uint16_t h, uint16_t colour, uint8_t a) : rgb(w * h, swap565(colour)), alpha(w * h, a) {
    bug.w = w;
    bug.h = h;
    bug.rgb = rgb.data();
    bug.alpha = alpha.data();
  }
};

void testHeader() {
  const uint8_t good[8] = {'B', 'U', 'G', '1', 64, 0, 28, 0};
  uint16_t w = 0, h = 0;
  CHECK(parseBugHeader(good, sizeof(good), w, h) && w == 64 && h == 28);
  const uint8_t magic[8] = {'B', 'U', 'G', '2', 64, 0, 28, 0};
  CHECK(!parseBugHeader(magic, sizeof(magic), w, h));
  CHECK(!parseBugHeader(good, 7, w, h));  // short
  const uint8_t zero[8] = {'B', 'U', 'G', '1', 0, 0, 28, 0};
  CHECK(!parseBugHeader(zero, sizeof(zero), w, h));
  const uint8_t wide[8] = {'B', 'U', 'G', '1', 129, 0, 28, 0};
  CHECK(!parseBugHeader(wide, sizeof(wide), w, h));
  const uint8_t tall[8] = {'B', 'U', 'G', '1', 64, 0, 65, 0};
  CHECK(!parseBugHeader(tall, sizeof(tall), w, h));
  CHECK(bugBodySize(64, 28) == 64 * 28 * 3);
}

void testBlend565() {
  CHECK(blend565(BLUE, RED, 255) == RED);
  CHECK(blend565(BLUE, RED, 0) == BLUE);
  const uint16_t mid = blend565(0x0000, 0xFFFF, 128);  // half way between black and white
  CHECK(((mid >> 11) & 31) == 16 && ((mid >> 5) & 63) == 32 && (mid & 31) == 16);
}

// Block of `value`, w x h, panel order.
std::vector<uint16_t> block(int w, int h, uint16_t value) { return std::vector<uint16_t>(w * h, swap565(value)); }

void testBlendInsideBlock() {
  TestBug t(4, 2, RED, 255);
  auto px = block(8, 6, BLUE);  // block at (10, 20), bug at (12, 21): fully inside
  blendBug(px.data(), 10, 20, 8, 6, t.bug, 12, 21, 255);
  int red = 0;
  for (int y = 0; y < 6; ++y) {
    for (int x = 0; x < 8; ++x) {
      const bool inBug = x >= 2 && x < 6 && y >= 1 && y < 3;
      CHECK(px[y * 8 + x] == swap565(inBug ? RED : BLUE));
      red += inBug;
    }
  }
  CHECK(red == 8);
}

void testBlendClippedByBlock() {
  TestBug t(4, 4, RED, 255);
  auto px = block(4, 4, BLUE);  // block at (0, 0); bug at (2, 2) runs past the block's right and bottom edge
  blendBug(px.data(), 0, 0, 4, 4, t.bug, 2, 2, 255);
  CHECK(px[2 * 4 + 2] == swap565(RED) && px[3 * 4 + 3] == swap565(RED));
  CHECK(px[1 * 4 + 3] == swap565(BLUE) && px[3 * 4 + 1] == swap565(BLUE));
  auto left = block(2, 4, BLUE);  // a block that starts to the left of the bug: its columns 0-1 are x = 0-1
  blendBug(left.data(), 0, 0, 2, 4, t.bug, 2, 2, 255);
  for (uint16_t p : left) CHECK(p == swap565(BLUE));  // nothing of the bug is in it
}

void testBlendOutsideBlock() {
  TestBug t(4, 4, RED, 255);
  auto px = block(8, 8, BLUE);
  blendBug(px.data(), 0, 0, 8, 8, t.bug, 100, 100, 255);  // far away
  blendBug(px.data(), 0, 0, 8, 8, t.bug, 8, 0, 255);      // touching the right edge, not inside
  blendBug(px.data(), 0, 0, 8, 8, t.bug, -4, 0, 255);     // touching the left edge, not inside
  for (uint16_t p : px) CHECK(p == swap565(BLUE));
}

void testOpacityAndAlpha() {
  TestBug transparent(2, 2, RED, 0);
  auto a = block(2, 2, BLUE);
  blendBug(a.data(), 0, 0, 2, 2, transparent.bug, 0, 0, 255);
  for (uint16_t p : a) CHECK(p == swap565(BLUE));

  TestBug solid(2, 2, RED, 255);
  auto b = block(2, 2, BLUE);
  blendBug(b.data(), 0, 0, 2, 2, solid.bug, 0, 0, 0);  // opacity 0: not drawn
  for (uint16_t p : b) CHECK(p == swap565(BLUE));

  auto c = block(2, 2, BLUE);
  blendBug(c.data(), 0, 0, 2, 2, solid.bug, 0, 0, 128);  // half way between blue and red
  const uint16_t m = swap565(c[0]);
  CHECK(((m >> 11) & 31) > 10 && ((m >> 11) & 31) < 20 && (m & 31) > 10 && (m & 31) < 20);
}

}  // namespace

void runBugTests() {
  testHeader();
  testBlend565();
  testBlendInsideBlock();
  testBlendClippedByBlock();
  testBlendOutsideBlock();
  testOpacityAndAlpha();
}
