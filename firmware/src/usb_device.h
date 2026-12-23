// Class-compliant USB: MIDI in and out, and the synth's stereo output as a 48 kHz 16-bit USB Audio Class 1 input of the host.
#pragma once
#include <cstdint>
#include <functional>
namespace usb_device {
void begin();
void pushAudio(const int16_t* stereo, int frames);  // from the audio task; dropped while the host is not recording
void pollMidi(const std::function<void(uint8_t status, uint8_t d1, uint8_t d2)>& onMessage);
void sendMidi(uint8_t status, uint8_t d1, uint8_t d2);
bool streaming();
}
