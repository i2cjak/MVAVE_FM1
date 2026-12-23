// Pins of the FM1 mainboard rev A, as in boards/fm1_main (sheet MCU).
#pragma once
#include <cstdint>

namespace board {
// key scanner: 74HC595 + 74HC165 on one SPI bus; LATCH idles low and is high during a transfer
constexpr int KB_SCK = 4, KB_MOSI = 5, KB_MISO = 6, KB_LATCH = 7;
// rotary encoders 1..4, 10k pull-ups and 10 nF on the board; the push switches are in the key matrix
constexpr int ENC_A[4] = {48, 21, 13, 11}, ENC_B[4] = {47, 14, 12, 9};
constexpr int VOLUME = 10;                      // ADC1 channel 9, 0..3.3 V
// audio: the DAC (headphones) and the class-D amplifier (speaker) share one I2S bus
constexpr int I2S_MCLK = 15, I2S_BCLK = 16, I2S_LRCK = 17, I2S_DOUT = 18;
constexpr int SPK_EN = 45;                      // high: speaker on, unless a plug mutes it in hardware
constexpr int HP_EN = 46;                       // high: headphone amplifier on
// display ER-TFT013-1, ST7789, 240 x 240
constexpr int TFT_RST = 3, TFT_BL = 38, TFT_CS = 39, TFT_SCLK = 40, TFT_DC = 41, TFT_MOSI = 42;
constexpr int MIDI_RX = 8;                      // from the opto-isolator, idle high
constexpr int VBAT_SENSE = 1;                   // half the cell voltage (1M / 1M)
constexpr int CC_SENSE = 2;                     // half of the active CC line: 0.2 V default, 0.46 V 1.5 A, 0.84 V 3 A
constexpr int UART_TX = 43, UART_RX = 44, BOOT = 0;
}  // namespace board
