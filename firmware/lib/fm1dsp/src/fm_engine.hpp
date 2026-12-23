// 6-operator FM synthesis engine: 32 algorithms, 12 voices, integer inner loops. No platform dependencies.
#pragma once
#include <cstdint>

namespace fm1 {

constexpr int kSampleRate = 48000;
constexpr int kBlock = 32;   // samples per control block (0.67 ms)
constexpr int kVoices = 12;
constexpr int kOps = 6;
constexpr int kAlgorithms = 32;

// One of the 32 classic six-operator routings. Operators are numbered 0..5 here and 1..6 on the panel.
struct Algorithm {
    uint8_t mods[kOps];  // bit m set: operator m modulates this one (always a higher-numbered operator)
    uint8_t carriers;    // bit c set: operator c is heard
    uint8_t fbFrom, fbTo;  // feedback path; equal for a plain self-feedback operator
};
extern const Algorithm kAlgorithmTable[kAlgorithms];

struct OpParams {
    uint8_t coarse = 1;     // frequency ratio: 0 = 0.5, 1..31
    uint8_t fine = 0;       // 0..99: ratio x (1 + fine / 100)
    int8_t detune = 0;      // -7..7, about 1 cent a step
    bool fixed = false;     // coarse/fine give a fixed frequency instead: 10^(coarse & 3) x (1 + fine / 11) Hz
    uint8_t level = 0;      // 0..99, 0.75 dB a step, 0 = off
    uint8_t rate[4] = {95, 50, 40, 60};   // attack, decay 1, decay 2, release, 0..99
    uint8_t egLevel[4] = {99, 90, 80, 0}; // the level each stage goes to
    uint8_t velocity = 2;   // 0..7
    uint8_t rateScale = 0;  // 0..7: envelopes get faster up the keyboard
    int8_t levelScale = 0;  // dB per octave above middle C
    uint8_t ampMod = 0;     // 0..3: how much the LFO's amplitude modulation reaches this operator
};

enum class LfoWave : uint8_t { Sine, Triangle, SawDown, Square, SampleHold };

struct Patch {
    char name[13] = "INIT";
    OpParams op[kOps];
    uint8_t algorithm = 0;  // 0..31
    uint8_t feedback = 0;   // 0..7
    LfoWave lfoWave = LfoWave::Sine;
    uint8_t lfoRate = 35, lfoPitch = 0, lfoAmp = 0;  // 0..99
    int8_t transpose = 0;
};

extern const Patch kPresets[];
extern const int kPresetCount;

class Engine {
public:
    Engine();
    void setPatch(const Patch& p);
    const Patch& patch() const { return patch_; }
    void setBrightness(int steps) { brightness_ = steps; }  // added to every modulator's level

    void noteOn(uint8_t note, uint8_t velocity);
    void noteOff(uint8_t note);
    void sustain(bool on);
    void pitchBend(int value) { bend_ = value; }   // -8192..8191, +-2 semitones
    void modWheel(uint8_t value) { wheel_ = value; }
    void allNotesOff();
    void panic();

    // Adds one block of kBlock samples to `mix` (32768 = one full-level carrier).
    void render(int32_t* mix);

    int activeVoices() const;
    int voiceNote(int v) const { return voices_[v].active ? voices_[v].note : -1; }
    float opLevelDb(int voice, int op) const { return voices_[voice].op[op].egDb; }

private:
    struct OpState { uint32_t phase = 0, inc = 0; float egDb = -96.f, baseDb = -96.f, rateMul = 1.f; int32_t gain = 0; uint8_t stage = 3; };
    struct Voice {
        OpState op[kOps];
        bool active = false, held = false, sustained = false;
        uint8_t note = 0, velocity = 0;
        uint32_t age = 0;
        int32_t fb[2] = {0, 0};
    };
    void startVoice(Voice& v, uint8_t note, uint8_t velocity);
    void updatePitch(Voice& v, float cents);
    bool stepEnvelope(OpState& s, const OpParams& p);
    void renderVoice(Voice& v, int32_t* mix, float amDb);
    float lfo();

    Patch patch_;
    Voice voices_[kVoices];
    uint32_t clock_ = 0, lfoPhase_ = 0, noise_ = 0x1234567;
    float lfoHold_ = 0.f;
    int bend_ = 0, brightness_ = 0;
    uint8_t wheel_ = 0;
    bool pedal_ = false;
};

}  // namespace fm1
