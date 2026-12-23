#pragma once

// The 4 inch panel (FNK0104S: ST7796, 480 x 320) behind the TV's 320 x 240 screen: everything drawn here comes out 4/3
// the size and centred, 426 x 320, which is what the case's 4:3 window shows. The rest of the firmware never knows.

#include <Arduino_GFX_Library.h>

#include "config.h"
#include "display/Scale43.h"

class Panel40 : public Arduino_GFX {
 public:
  static constexpr int LEFT = (PANEL_W - scale43::edge(SCREEN_W)) / 2;  // black column each side, behind the case

  Panel40(Arduino_DataBus* bus, int8_t rst, uint8_t rotation, bool ips)
      : Arduino_GFX(SCREEN_W, SCREEN_H), panel_(bus, rst, rotation, ips) {}

  bool begin(int32_t speed) override {
    if (!panel_.begin(speed)) return false;
    setRotation(0);  // this screen is landscape already: sets the text bounds
    panel_.fillScreen(RGB565_BLACK);  // the sides too: nothing draws there again
    return true;
  }
  void displayOff() override { panel_.displayOff(); }

  void startWrite() override { panel_.startWrite(); }
  void endWrite() override { panel_.endWrite(); }

  // The base class clips and turns text, circles, triangles and frames into these.
  void writePixelPreclipped(int16_t x, int16_t y, uint16_t color) override { writeFillRectPreclipped(x, y, 1, 1, color); }
  void writeFillRectPreclipped(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color) override {
    const ClipRect r = scale43::rect(x, y, w, h);
    panel_.writeFillRectPreclipped(LEFT + r.x, r.y, r.w, r.h, color);
  }
  void writeFastVLine(int16_t x, int16_t y, int16_t h, uint16_t color) override { writeFillRect(x, y, 1, h, color); }
  void writeFastHLine(int16_t x, int16_t y, int16_t w, uint16_t color) override { writeFillRect(x, y, w, 1, color); }

  // The TV's own bitmaps always lie inside the screen; one that does not is dropped, never drawn out of bounds.
  void draw16bitRGBBitmap(int16_t x, int16_t y, uint16_t* bitmap, int16_t w, int16_t h) override {
    drawScaled(ClipRect{x, y, w, h}, bitmap, false);
  }
  void draw16bitBeRGBBitmap(int16_t x, int16_t y, uint16_t* bitmap, int16_t w, int16_t h) override {
    drawScaled(ClipRect{x, y, w, h}, bitmap, true);
  }

 private:
  static constexpr int OUT_ROWS = 8;  // full-width rows sent in one go

  void drawScaled(const ClipRect& src, const uint16_t* pixels, bool bigEndian) {
    if (src.empty() || src.x < 0 || src.y < 0 || src.x + src.w > SCREEN_W || src.y + src.h > SCREEN_H) return;
    const ClipRect dst = scale43::rect(src.x, src.y, src.w, src.h);
    const int rowsPerGo = static_cast<int>(sizeof(out_) / sizeof(out_[0])) / dst.w;
    for (int y = 0; y < dst.h; y += rowsPerGo) {
      const int rows = dst.h - y < rowsPerGo ? dst.h - y : rowsPerGo;
      for (int r = 0; r < rows; ++r) {
        scale43::row(pixels, bigEndian, src, dst.y + y + r, line_, out_ + r * dst.w);
      }
      panel_.draw16bitBeRGBBitmap(LEFT + dst.x, dst.y + y, out_, dst.w, rows);
    }
  }

  Arduino_ST7796 panel_;
  uint16_t line_[SCREEN_W];                             // display task only, like every call here
  uint16_t out_[scale43::edge(SCREEN_W) * OUT_ROWS + 8];
};
