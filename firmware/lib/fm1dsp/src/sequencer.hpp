// Arpeggiator and 16-step sequencer on one 24-ppqn clock, internal or MIDI.
#pragma once
#include <cstdint>
#include "fm_engine.hpp"

namespace fm1 {

enum class ArpMode : uint8_t { Off, Up, Down, UpDown, Random, Count };
struct Step { uint8_t note = 60, velocity = 0; bool tie = false; };  // velocity 0: rest

class Sequencer {
public:
    static constexpr int kSteps = 16;
    Step steps[kSteps];
    int length = 16, tempo = 120, ticksPerStep = 6;  // 6 ticks = a sixteenth note
    float gate = .5f;
    ArpMode arp = ArpMode::Off;
    bool externalClock = false;

    bool playing() const { return playing_; }
    int position() const { return step_; }
    void start() { playing_ = true; step_ = -1; tick_ = ticksPerStep - 1; phase_ = 0; }
    template <class F> void stop(F&& note) { playing_ = false; release(note); }

    void hold(uint8_t n) { for (int i = 0; i < held_; ++i) if (notes_[i] == n) return; if (held_ < 16) { int i = held_++; while (i > 0 && notes_[i - 1] > n) { notes_[i] = notes_[i - 1]; --i; } notes_[i] = n; } }
    template <class F> void unhold(uint8_t n, F&& note) {
        for (int i = 0; i < held_; ++i) if (notes_[i] == n) { for (--held_; i < held_; ++i) notes_[i] = notes_[i + 1]; break; }
        if (!held_ && !playing_) { release(note); arpIndex_ = -1; tick_ = ticksPerStep - 1; }
    }
    // Moves the internal clock by a block of samples; note(number, velocity) is called for each note on (velocity > 0) and off.
    template <class F> void advance(int samples, F&& note) {
        if (externalClock) return;
        phase_ += float(samples) * tempo * (24.f / 60.f / kSampleRate);
        while (phase_ >= 1.f) { phase_ -= 1.f; clock(note); }
    }
    template <class F> void clock(F&& note) {  // one of 24 ticks a quarter note
        const bool arping = arp != ArpMode::Off && held_ > 0;
        if (!playing_ && !arping) { release(note); return; }
        if (sounding_ >= 0 && --gateTicks_ <= 0 && !(playing_ && !arping && steps[(step_ + 1) % length].tie)) release(note);
        if (++tick_ < ticksPerStep) return;
        tick_ = 0;
        if (playing_) step_ = (step_ + 1) % length;
        if (arping) { play(nextArp(), 100, note); return; }
        const Step& s = steps[step_];
        if (s.tie) { gateTicks_ = gateLength(); return; }
        if (s.velocity) play(s.note, s.velocity, note); else release(note);
    }

private:
    int gateLength() const { const int t = int(ticksPerStep * gate + .5f); return t < 1 ? 1 : t; }
    template <class F> void play(uint8_t n, uint8_t v, F&& note) { release(note); note(n, v); sounding_ = n; gateTicks_ = gateLength(); }
    template <class F> void release(F&& note) { if (sounding_ >= 0) note(uint8_t(sounding_), uint8_t(0)); sounding_ = -1; }
    uint8_t nextArp() {
        const int span = arp == ArpMode::UpDown && held_ > 2 ? 2 * held_ - 2 : held_;
        arpIndex_ = (arpIndex_ + 1) % span;
        int i = arpIndex_;
        if (arp == ArpMode::Down) i = held_ - 1 - i;
        if (arp == ArpMode::UpDown && i >= held_) i = 2 * held_ - 2 - i;
        if (arp == ArpMode::Random) { seed_ = seed_ * 1103515245u + 12345u; i = int((seed_ >> 16) % uint32_t(held_)); }
        return notes_[i];
    }
    bool playing_ = false;
    int step_ = -1, tick_ = 5, sounding_ = -1, gateTicks_ = 0, arpIndex_ = -1, held_ = 0;
    float phase_ = 0;
    uint8_t notes_[17] = {};
    uint32_t seed_ = 1;
};

}  // namespace fm1
