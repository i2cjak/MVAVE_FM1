// Byte-wise MIDI parser: running status, real-time bytes inside messages, SysEx skipped.
#pragma once
#include <cstdint>

namespace fm1 {

struct MidiMessage { uint8_t status, d1, d2; };

class MidiParser {
public:
    // True when `out` holds a complete message.
    bool feed(uint8_t b, MidiMessage& out) {
        if (b >= 0xF8) { out = {b, 0, 0}; return true; }
        if (b & 0x80) { status_ = b; have_ = 0; sysex_ = b == 0xF0; if (b == 0xF7) status_ = 0; if (b == 0xF6) { status_ = 0; out = {b, 0, 0}; return true; } return false; }
        if (sysex_ || !status_) return false;
        const uint8_t hi = status_ & 0xF0;
        const int need = status_ >= 0xF0 ? (status_ == 0xF2 ? 2 : 1) : (hi == 0xC0 || hi == 0xD0) ? 1 : 2;
        data_[have_++] = b;
        if (have_ < need) return false;
        out = {status_, data_[0], need == 2 ? data_[1] : uint8_t(0)};
        have_ = 0;
        if (status_ >= 0xF0) status_ = 0;
        return true;
    }
    void reset() { status_ = 0; have_ = 0; sysex_ = false; }

private:
    uint8_t status_ = 0, data_[2] = {}, have_ = 0;
    bool sysex_ = false;
};

}  // namespace fm1
