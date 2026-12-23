# FM1 firmware starter

Builds for the ESP32-S3-WROOM-1-N16R8 with PlatformIO (Arduino core 2.0.17). The synth core has no platform dependencies and is tested on the PC. **It has not run on hardware yet.**

| Command | Does |
|---|---|
| `uv tool run platformio run` | builds the firmware |
| `uv tool run platformio run -t upload` | flashes over USB-C; the first time, hold BOOT (rear pinhole) while switching on |
| `test/host/run.sh` | tests and benchmarks the core on the PC |

## Layout

- `lib/fm1dsp`: FM engine (6 operators, 32 algorithms, 12 voices, 48 kHz), six effects, sequencer and arpeggiator, MIDI parser, key-matrix scanner
- `src/board.h`: pins, as on the mainboard
- `src/audio.cpp`: I2S output, and the task that renders 32-sample blocks on core 1
- `src/usb_device.cpp`: USB MIDI, plus the synth's output as a USB Audio Class 1 stereo input of the computer
- `src/ble_midi.cpp`, `src/display.cpp`, `src/main.cpp`: BLE MIDI, ST7789 display, and the panel

## Panel

| Button | Page | Encoders 1 to 4 |
|---|---|---|
| MENU | patch, setup | preset, algorithm, feedback, brightness; channel, transpose, backlight |
| MODE | operator 1 to 6 | ratio, level, attack, decay |
| FX | drive, crush, filter, chorus, delay, reverb | effect, mix, two parameters; push switches it on or off |
| ARP / SEQ | arpeggiator, 16-step sequencer | type or step, rate or length, gate, tempo |

SHIFT makes encoders move ten at a time. SHIFT + REC clears the sequence, SHIFT + PLAY stops all sound.

## Key scanner timing

LATCH drives both shift registers: its rising edge puts the last byte on the columns and freezes the rows in the same moment. A byte read in transfer *n* therefore shows the column sent in transfer *n* - 2. `keyscan.hpp` handles this, and the test models the real wiring.

## Still to do

- Measure CPU load on hardware. From the compiled inner loops (11 to 21 instructions per operator and sample) I expect roughly half to two thirds of core 1 with 12 voices and all effects.
- Test USB audio with Windows, macOS and Linux: the core's USB stack has no audio class, so the driver here is new.
- Store patches and settings in flash, and add low-battery shutdown.
