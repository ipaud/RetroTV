#pragma once

// What the RetroTV MAX test shows (main.cpp). Drawn on the TV's 320 x 240 screen, like everything else.

#include <Arduino_GFX_Library.h>

#include "config.h"

namespace pages {

enum Page : uint8_t { SHAPE, COLOURS, STILL, VIDEO, TOUCH, PAGE_COUNT };
constexpr const char* TITLES[PAGE_COUNT] = {"FORMA", "COLORES", "IMAGEN QUIETA", "VIDEO", "TACTIL"};

struct Status {
  int spiMhz;
  int psramMb;
  bool touch;
  bool codec;
};

struct Target {
  int16_t x;
  int16_t y;
};
constexpr Target TARGETS[] = {{26, 26}, {293, 26}, {160, 120}, {26, 213}, {293, 213}};
constexpr int TARGET_COUNT = sizeof(TARGETS) / sizeof(TARGETS[0]);
constexpr int TARGET_R = 16;

// Target under a finger, -1 if none.
constexpr int targetAt(int x, int y) {
  for (int i = 0; i < TARGET_COUNT; ++i) {
    const int dx = x - TARGETS[i].x;
    const int dy = y - TARGETS[i].y;
    if (dx * dx + dy * dy <= TARGET_R * TARGET_R) return i;
  }
  return -1;
}
static_assert(targetAt(26, 26) == 0 && targetAt(300, 220) == 4 && targetAt(80, 80) == -1, "touch targets");

inline void centred(Arduino_GFX& g, int y, uint8_t size, uint16_t colour, const char* text) {
  g.setTextSize(size);
  g.setTextColor(colour);
  g.setCursor((SCREEN_W - static_cast<int>(strlen(text)) * 6 * size) / 2, y);
  g.print(text);
}

inline void footer(Arduino_GFX& g, int y, Page page, int spiMhz) {
  char line[54];
  snprintf(line, sizeof(line), "%d/%d %s  %d MHz  BOOT: siguiente", page + 1, PAGE_COUNT, TITLES[page], spiMhz);
  centred(g, y, 1, RGB565_YELLOW, line);
}

// Edges, orientation, proportions and text sizes.
inline void drawShape(Arduino_GFX& g, const Status& s) {
  g.fillScreen(RGB565_BLACK);
  g.drawRect(0, 0, SCREEN_W, SCREEN_H, RGB565_WHITE);  // the outermost pixels: all four sides must be seen
  g.drawRect(5, 5, SCREEN_W - 10, SCREEN_H - 10, RGB565_GREEN);
  g.drawCircle(160, 120, 76, RGB565_CYAN);  // round, not an egg
  g.fillTriangle(160, 14, 146, 34, 174, 34, RGB565_RED);
  centred(g, 50, 2, RGB565_WHITE, "ARRIBA");
  centred(g, 78, 3, RGB565_WHITE, "RETROTV");
  centred(g, 110, 2, RGB565_WHITE, "Texto medio");
  centred(g, 134, 1, RGB565_WHITE, "Texto fino: 0123456789");
  centred(g, 152, 1, s.touch ? RGB565_GREEN : RGB565_RED, s.touch ? "tactil: SI" : "tactil: NO");
  centred(g, 164, 1, s.codec ? RGB565_GREEN : RGB565_RED, s.codec ? "audio: SI" : "audio: NO");
  char ram[16];
  snprintf(ram, sizeof(ram), "PSRAM: %d MB", s.psramMb);
  centred(g, 176, 1, s.psramMb == 8 ? RGB565_GREEN : RGB565_RED, ram);
  g.setTextSize(2);
  g.setTextColor(RGB565_WHITE);
  g.setCursor(12, 12), g.print("1");
  g.setCursor(298, 12), g.print("2");
  g.setCursor(12, 200), g.print("3");
  g.setCursor(298, 200), g.print("4");
  footer(g, 208, SHAPE, s.spiMhz);
  centred(g, 220, 1, RGB565_YELLOW, "Mantener BOOT: cambiar de velocidad");
}

inline void drawColours(Arduino_GFX& g, const Status& s) {
  struct Bar {
    uint16_t colour;
    const char* name;
  };
  constexpr Bar BARS[] = {{RGB565_WHITE, "BLA"},   {RGB565_YELLOW, "AMA"}, {RGB565_CYAN, "CIA"}, {RGB565_GREEN, "VER"},
                          {RGB565_MAGENTA, "MAG"}, {RGB565_RED, "ROJ"},    {RGB565_BLUE, "AZU"}, {RGB565_BLACK, "NEG"}};
  g.fillScreen(RGB565_BLACK);
  g.setTextSize(2);
  for (int i = 0; i < 8; ++i) {
    g.fillRect(i * 40, 0, 40, 100, BARS[i].colour);
    g.setTextColor(RGB565_WHITE);
    g.setCursor(i * 40 + 3, 106);
    g.print(BARS[i].name);
  }
  for (int i = 0; i < 32; ++i) {  // grey, red, green, blue, dark to bright: smooth steps, black on the left
    const int v = i * 255 / 31;
    const int ramps[] = {RGB565(v, v, v), RGB565(v, 0, 0), RGB565(0, v, 0), RGB565(0, 0, v)};
    for (int r = 0; r < 4; ++r) g.fillRect(i * 10, 130 + r * 22, 10, 22, ramps[r]);
  }
  footer(g, 226, COLOURS, s.spiMhz);
}

// Blocks the size JPEGDEC hands over, sent the way the TV sends video.
constexpr int BLOCK_W = 128;
constexpr int BLOCK_H = 16;
static_assert(BLOCK_W * BLOCK_H == VIDEO_BLOCK_PIXELS, "not the decoder's block");

// Sends a whole frame of pixelAt(x, y) and returns the microseconds the panel took, without the pattern's own.
template <typename PixelFn>
uint32_t sendFrame(Arduino_GFX& g, PixelFn pixelAt) {
  static uint16_t block[VIDEO_BLOCK_PIXELS];
  uint32_t us = 0;
  for (int y = 0; y < SCREEN_H; y += BLOCK_H) {
    for (int x = 0; x < SCREEN_W; x += BLOCK_W) {
      const int w = SCREEN_W - x < BLOCK_W ? SCREEN_W - x : BLOCK_W;
      for (int r = 0; r < BLOCK_H; ++r) {
        for (int c = 0; c < w; ++c) {
          const uint16_t p = pixelAt(x + c, y + r);
          block[r * w + c] = static_cast<uint16_t>(p << 8 | p >> 8);
        }
      }
      const uint32_t t0 = micros();
      g.draw16bitBeRGBBitmap(x, y, block, w, BLOCK_H);
      us += micros() - t0;
    }
  }
  return us;
}

// The same picture over and over: anything that moves, sparkles or changes is a transfer error.
inline uint16_t stillPixel(int x, int y) {
  if (y < 80) return (x & 1) != 0 ? 0xFFFF : 0x0000;
  if (y < 160) return ((x ^ y) & 1) != 0 ? 0xAAAA : 0x5555;
  return RGB565(x * 255 / (SCREEN_W - 1), (y - 160) * 255 / 79, 128);
}

// Two bars crossing a gradient: steps, tears and blocks out of place show at the bars' edges.
inline uint16_t videoPixel(int x, int y, uint32_t frame) {
  const int bar = static_cast<int>(frame * 4 % SCREEN_W);
  if (x >= bar && x < bar + 12) return RGB565_WHITE;
  const int row = static_cast<int>(frame * 2 % SCREEN_H);
  if (y >= row && y < row + 8) return RGB565_ORANGE;
  return RGB565(x * 200 / SCREEN_W, 40, y * 200 / SCREEN_H);
}

constexpr uint32_t FRAME_BUDGET_US = 50000;  // a frame of a 20 fps video

inline void drawVideoResult(Arduino_GFX& g, const Status& s, uint32_t avgUs, uint32_t maxUs) {
  const bool ok = maxUs < FRAME_BUDGET_US;
  char line[40];
  g.fillScreen(RGB565_BLACK);
  centred(g, 30, 2, RGB565_WHITE, "UNA IMAGEN ENTERA");
  snprintf(line, sizeof(line), "%lu.%lu ms", static_cast<unsigned long>(avgUs / 1000),
           static_cast<unsigned long>(avgUs % 1000 / 100));
  centred(g, 64, 4, ok ? RGB565_GREEN : RGB565_RED, line);
  snprintf(line, sizeof(line), "la peor: %lu.%lu ms", static_cast<unsigned long>(maxUs / 1000),
           static_cast<unsigned long>(maxUs % 1000 / 100));
  centred(g, 112, 2, RGB565_WHITE, line);
  centred(g, 146, 2, ok ? RGB565_GREEN : RGB565_RED, ok ? "LLEGA A 20 FPS" : "NO LLEGA A 20 FPS");
  centred(g, 176, 1, RGB565_WHITE, "Solo el envio a la pantalla, sin SD ni JPEG");
  footer(g, 220, VIDEO, s.spiMhz);
}

inline void drawTarget(Arduino_GFX& g, int i, bool hit) {
  g.fillCircle(TARGETS[i].x, TARGETS[i].y, TARGET_R, hit ? RGB565_GREEN : RGB565_BLACK);
  g.drawCircle(TARGETS[i].x, TARGETS[i].y, TARGET_R, RGB565_WHITE);
}

inline void drawTouch(Arduino_GFX& g, const Status& s) {
  g.fillScreen(RGB565_BLACK);
  for (int i = 0; i < TARGET_COUNT; ++i) drawTarget(g, i, false);
  centred(g, 40, 2, s.touch ? RGB565_WHITE : RGB565_RED, s.touch ? "TOCA LOS CINCO" : "SIN TACTIL");
  centred(g, 160, 1, RGB565_WHITE, "El punto debe salir bajo el dedo");
  footer(g, 220, TOUCH, s.spiMhz);
}

inline void drawTouchLine(Arduino_GFX& g, const char* text, uint16_t colour) {
  g.fillRect(60, 180, 200, 10, RGB565_BLACK);
  centred(g, 181, 1, colour, text);
}

}  // namespace pages
