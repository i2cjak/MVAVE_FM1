// Minimal ST7789 driver for the 240 x 240 module: filled boxes and 5 x 7 text, drawn directly.
#pragma once
#include <cstdint>
namespace display {
constexpr uint16_t rgb(int r, int g, int b) { return uint16_t((r & 0xF8) << 8 | (g & 0xFC) << 3 | b >> 3); }
constexpr uint16_t kBlack = 0, kWhite = 0xFFFF, kRed = rgb(230, 50, 40), kGrey = rgb(110, 115, 125), kDark = rgb(28, 32, 40),
                   kBlue = rgb(60, 190, 255), kAmber = rgb(255, 176, 50), kGreen = rgb(110, 230, 130);
void begin();
void backlight(int percent);
void box(int x, int y, int w, int h, uint16_t colour);
// Text in cells of 6 x 8 pixels times `scale`; padded with the background up to `cells` characters.
void text(int x, int y, const char* s, int scale, uint16_t colour, uint16_t background = kBlack, int cells = 0);
}
