#include "fm_engine.hpp"
#include <cmath>
#include <cstring>

#if defined(ESP_PLATFORM)
#include <esp_attr.h>
#define FM_HOT IRAM_ATTR
#else
#define FM_HOT
#endif

namespace fm1 {

#define M(n) (1u << ((n) - 1))
// {modulators of 1..6}, carriers, feedback from, to (0-based)
const Algorithm kAlgorithmTable[kAlgorithms] = {
    {{M(2), 0, M(4), M(5), M(6), 0}, M(1) | M(3), 5, 5},                      // 1
    {{M(2), 0, M(4), M(5), M(6), 0}, M(1) | M(3), 1, 1},                      // 2
    {{M(2), M(3), 0, M(5), M(6), 0}, M(1) | M(4), 5, 5},                      // 3
    {{M(2), M(3), 0, M(5), M(6), 0}, M(1) | M(4), 3, 5},                      // 4
    {{M(2), 0, M(4), 0, M(6), 0}, M(1) | M(3) | M(5), 5, 5},                  // 5
    {{M(2), 0, M(4), 0, M(6), 0}, M(1) | M(3) | M(5), 4, 5},                  // 6
    {{M(2), 0, M(4) | M(5), 0, M(6), 0}, M(1) | M(3), 5, 5},                  // 7
    {{M(2), 0, M(4) | M(5), 0, M(6), 0}, M(1) | M(3), 3, 3},                  // 8
    {{M(2), 0, M(4) | M(5), 0, M(6), 0}, M(1) | M(3), 1, 1},                  // 9
    {{M(2), M(3), 0, M(5) | M(6), 0, 0}, M(1) | M(4), 2, 2},                  // 10
    {{M(2), M(3), 0, M(5) | M(6), 0, 0}, M(1) | M(4), 5, 5},                  // 11
    {{M(2), 0, M(4) | M(5) | M(6), 0, 0, 0}, M(1) | M(3), 1, 1},              // 12
    {{M(2), 0, M(4) | M(5) | M(6), 0, 0, 0}, M(1) | M(3), 5, 5},              // 13
    {{M(2), 0, M(4), M(5) | M(6), 0, 0}, M(1) | M(3), 5, 5},                  // 14
    {{M(2), 0, M(4), M(5) | M(6), 0, 0}, M(1) | M(3), 1, 1},                  // 15
    {{M(2) | M(3) | M(5), 0, M(4), 0, M(6), 0}, M(1), 5, 5},                  // 16
    {{M(2) | M(3) | M(5), 0, M(4), 0, M(6), 0}, M(1), 1, 1},                  // 17
    {{M(2) | M(3) | M(4), 0, 0, M(5), M(6), 0}, M(1), 2, 2},                  // 18
    {{M(2), M(3), 0, M(6), M(6), 0}, M(1) | M(4) | M(5), 5, 5},               // 19
    {{M(3), M(3), 0, M(5) | M(6), 0, 0}, M(1) | M(2) | M(4), 2, 2},           // 20
    {{M(3), M(3), 0, M(6), M(6), 0}, M(1) | M(2) | M(4) | M(5), 2, 2},        // 21
    {{M(2), 0, M(6), M(6), M(6), 0}, M(1) | M(3) | M(4) | M(5), 5, 5},        // 22
    {{0, M(3), 0, M(6), M(6), 0}, M(1) | M(2) | M(4) | M(5), 5, 5},           // 23
    {{0, 0, M(6), M(6), M(6), 0}, M(1) | M(2) | M(3) | M(4) | M(5), 5, 5},    // 24
    {{0, 0, 0, M(6), M(6), 0}, M(1) | M(2) | M(3) | M(4) | M(5), 5, 5},       // 25
    {{0, M(3), 0, M(5) | M(6), 0, 0}, M(1) | M(2) | M(4), 5, 5},              // 26
    {{0, M(3), 0, M(5) | M(6), 0, 0}, M(1) | M(2) | M(4), 2, 2},              // 27
    {{M(2), 0, M(4), M(5), 0, 0}, M(1) | M(3) | M(6), 4, 4},                  // 28
    {{0, 0, M(4), 0, M(6), 0}, M(1) | M(2) | M(3) | M(5), 5, 5},              // 29
    {{0, 0, M(4), M(5), 0, 0}, M(1) | M(2) | M(3) | M(6), 4, 4},              // 30
    {{0, 0, 0, 0, M(6), 0}, M(1) | M(2) | M(3) | M(4) | M(5), 5, 5},          // 31
    {{0, 0, 0, 0, 0, 0}, 0x3f, 5, 5},                                         // 32
};
#undef M

namespace {
constexpr int kSineBits = 12, kSineSize = 1 << kSineBits;
constexpr float kFloorDb = -96.f, kBlockSec = float(kBlock) / kSampleRate;
int16_t sine[kSineSize];

struct Tables { Tables() { for (int i = 0; i < kSineSize; ++i) sine[i] = int16_t(lrintf(32767.f * sinf(6.2831853f * (i + .5f) / kSineSize))); } } tables;

inline float levelDb(int level) { return level <= 0 ? kFloorDb : (level - 99) * .75f; }
inline int32_t dbToGain(float db) { return db <= kFloorDb + .5f ? 0 : int32_t(powf(10.f, db * .05f) * float(1 << 30)); }  // Q30
inline float rateDbPerSec(float rate) { return .28f * exp2f((rate < 0 ? 0 : rate > 99 ? 99 : rate) * (41.f / 64.f) * .25f); }

// phase + modulation -> sample. A modulator at full level swings the phase by +-2 cycles.
inline int32_t osc(uint32_t phase, int32_t mod, int32_t gain) {
    return (int32_t(sine[(phase + (uint32_t(mod) << 18)) >> (32 - kSineBits)]) * (gain >> 15)) >> 15;
}
}  // namespace

Engine::Engine() { setPatch(kPresets[0]); }

void Engine::setPatch(const Patch& p) { patch_ = p; patch_.algorithm %= kAlgorithms; if (patch_.feedback > 7) patch_.feedback = 7; }

void Engine::startVoice(Voice& v, uint8_t note, uint8_t velocity) {
    const bool restart = !v.active;
    v.active = v.held = true; v.sustained = false;
    v.note = note; v.velocity = velocity; v.age = ++clock_;
    if (restart) v.fb[0] = v.fb[1] = 0;
    for (int i = 0; i < kOps; ++i) {
        const OpParams& p = patch_.op[i];
        OpState& s = v.op[i];
        s.stage = 0;
        if (restart) { s.phase = 0; s.egDb = kFloorDb; s.gain = 0; }  // a stolen voice keeps its phase and level, so it does not click
        const float vel = p.velocity * (velocity - 100) * (1.f / 27.f) * .5f;  // about +-0.5 dB per step near full velocity
        s.baseDb = levelDb(p.level) + vel + p.levelScale * (note - 60) * (1.f / 12.f);
        if (p.level == 0) s.baseDb = kFloorDb;
        s.rateMul = exp2f(p.rateScale * (note - 36) * (1.f / 84.f));
    }
}

void Engine::noteOn(uint8_t note, uint8_t velocity) {
    if (velocity == 0) return noteOff(note);
    Voice* pick = nullptr;
    for (auto& v : voices_) if (v.active && v.note == note) { pick = &v; break; }         // the same key again
    if (!pick) for (auto& v : voices_) if (!v.active) { pick = &v; break; }
    if (!pick) for (auto& v : voices_) if (!v.held && (!pick || v.age < pick->age)) pick = &v;  // the oldest released one
    if (!pick) for (auto& v : voices_) if (!pick || v.age < pick->age) pick = &v;
    startVoice(*pick, note, velocity);
}

void Engine::noteOff(uint8_t note) {
    for (auto& v : voices_) if (v.active && v.held && v.note == note) {
        v.held = false;
        if (pedal_) v.sustained = true; else for (auto& s : v.op) s.stage = 3;
    }
}

void Engine::sustain(bool on) {
    pedal_ = on;
    if (!on) for (auto& v : voices_) if (v.sustained) { v.sustained = false; for (auto& s : v.op) s.stage = 3; }
}

void Engine::allNotesOff() { for (auto& v : voices_) { v.held = v.sustained = false; for (auto& s : v.op) s.stage = 3; } }
void Engine::panic() { for (auto& v : voices_) v = Voice(); pedal_ = false; }
int Engine::activeVoices() const { int n = 0; for (auto& v : voices_) n += v.active; return n; }

float Engine::lfo() {
    const float hz = .06f * exp2f(patch_.lfoRate * (9.7f / 99.f));
    const uint32_t before = lfoPhase_;
    lfoPhase_ += uint32_t(hz * kBlockSec * 4294967296.f);
    if (lfoPhase_ < before) { noise_ = noise_ * 1664525u + 1013904223u; lfoHold_ = float(int32_t(noise_)) * (1.f / 2147483648.f); }
    const float t = lfoPhase_ * (1.f / 4294967296.f);
    switch (patch_.lfoWave) {
        case LfoWave::Triangle: return t < .5f ? 4.f * t - 1.f : 3.f - 4.f * t;
        case LfoWave::SawDown: return 1.f - 2.f * t;
        case LfoWave::Square: return t < .5f ? 1.f : -1.f;
        case LfoWave::SampleHold: return lfoHold_;
        default: return sine[lfoPhase_ >> (32 - kSineBits)] * (1.f / 32767.f);
    }
}

void Engine::updatePitch(Voice& v, float cents) {
    const float base = 440.f * exp2f((v.note + patch_.transpose - 69) * (1.f / 12.f) + cents * (1.f / 1200.f));
    for (int i = 0; i < kOps; ++i) {
        const OpParams& p = patch_.op[i];
        static const float decade[4] = {1.f, 10.f, 100.f, 1000.f};
        float hz = p.fixed ? decade[p.coarse & 3] * (1.f + p.fine * (1.f / 11.f))
                           : base * (p.coarse ? float(p.coarse) : .5f) * (1.f + p.fine * .01f);
        hz *= 1.f + p.detune * .00058f;
        if (hz > kSampleRate * .49f) hz = kSampleRate * .49f;
        v.op[i].inc = uint32_t(hz * (4294967296.f / kSampleRate));
    }
}

// Moves one envelope by a block, in dB. False when it has finished its release.
bool Engine::stepEnvelope(OpState& s, const OpParams& p) {
    const float target = s.stage == 3 && p.egLevel[3] == 0 ? kFloorDb : levelDb(p.egLevel[s.stage]);
    const float step = rateDbPerSec(p.rate[s.stage]) * s.rateMul * kBlockSec;
    if (s.egDb < target) {  // rising: fast at first, then easing in, as the ear expects of an attack
        if (s.egDb < -57.f) s.egDb = -57.f;
        s.egDb += step * (1.f - s.egDb * (1.f / 6.f));
        if (s.egDb >= target) s.egDb = target;
    } else {
        s.egDb -= step;
        if (s.egDb <= target) s.egDb = target;
    }
    if (s.egDb == target && s.stage < 2) ++s.stage;
    return !(s.stage == 3 && s.egDb <= kFloorDb);
}

FM_HOT void Engine::renderVoice(Voice& v, int32_t* mix, float amDb) {
    const Algorithm& alg = kAlgorithmTable[patch_.algorithm];
    static const float carrierDb[7] = {0, 0, -3.f, -4.8f, -6.f, -7.f, -7.8f};
    const float trim = carrierDb[__builtin_popcount(alg.carriers)];
    int32_t bus[kOps][kBlock];
    int32_t g0[kOps], dg[kOps];
    bool alive = false;
    for (int i = 0; i < kOps; ++i) {
        OpState& s = v.op[i];
        const OpParams& p = patch_.op[i];
        const bool carrier = alg.carriers >> i & 1;
        if (stepEnvelope(s, p) && carrier && s.baseDb > kFloorDb) alive = true;
        float db = s.egDb <= kFloorDb || s.baseDb <= kFloorDb ? kFloorDb : s.egDb + s.baseDb - amDb * p.ampMod;
        if (carrier) db += trim; else if (db > kFloorDb) db += brightness_ * .75f;
        if (db > 0.f) db = 0.f;
        const int32_t target = dbToGain(db);
        g0[i] = s.gain; dg[i] = (target - s.gain) / kBlock; s.gain = target;
    }
    const int fbShift = 7 - patch_.feedback;
    for (int i = kOps - 1; i >= 0; --i) {
        OpState& s = v.op[i];
        int32_t* out = bus[i];
        uint32_t phase = s.phase;
        const uint32_t inc = s.inc;
        int32_t g = g0[i];
        const int32_t d = dg[i];
        if (patch_.feedback && i == alg.fbTo) {
            if (alg.fbFrom == alg.fbTo) {
                int32_t y1 = v.fb[0], y2 = v.fb[1];
                for (int n = 0; n < kBlock; ++n) {
                    phase += inc; g += d;
                    // the mean of the last two samples, a quarter of a full modulator's swing at most
                    const int32_t y = osc(phase, (y1 + y2) >> (3 + fbShift), g);
                    y2 = y1; y1 = y; out[n] = y;
                }
                v.fb[0] = y1; v.fb[1] = y2;
                s.phase = phase;
            } else {  // algorithms 4 and 6: the loop runs through two or three operators, so they go sample by sample
                int32_t y1 = v.fb[0], y2 = v.fb[1];
                for (int n = 0; n < kBlock; ++n) {
                    int32_t y = (y1 + y2) >> (3 + fbShift);
                    for (int k = alg.fbTo; k >= alg.fbFrom; --k) {
                        v.op[k].phase += v.op[k].inc; g0[k] += dg[k];
                        y = bus[k][n] = osc(v.op[k].phase, y, g0[k]);
                    }
                    y2 = y1; y1 = y;
                }
                v.fb[0] = y1; v.fb[1] = y2;
                for (int k = alg.fbTo; k >= alg.fbFrom; --k)
                    if (alg.carriers >> k & 1) for (int n = 0; n < kBlock; ++n) mix[n] += bus[k][n];
                i = alg.fbFrom;
                continue;
            }
        } else if (g == 0 && d == 0) {
            memset(out, 0, sizeof bus[i]);
            s.phase = phase + inc * kBlock;
        } else {
            int32_t* in[3]; int nin = 0;
            for (int m = i + 1; m < kOps; ++m) if (alg.mods[i] >> m & 1) in[nin++] = bus[m];
            switch (nin) {
                case 0: for (int n = 0; n < kBlock; ++n) { phase += inc; g += d; out[n] = osc(phase, 0, g); } break;
                case 1: { const int32_t* a = in[0]; for (int n = 0; n < kBlock; ++n) { phase += inc; g += d; out[n] = osc(phase, a[n], g); } break; }
                case 2: { const int32_t *a = in[0], *b = in[1]; for (int n = 0; n < kBlock; ++n) { phase += inc; g += d; out[n] = osc(phase, a[n] + b[n], g); } break; }
                default: { const int32_t *a = in[0], *b = in[1], *c = in[2]; for (int n = 0; n < kBlock; ++n) { phase += inc; g += d; out[n] = osc(phase, a[n] + b[n] + c[n], g); } }
            }
            s.phase = phase;
        }
        if (alg.carriers >> i & 1) for (int n = 0; n < kBlock; ++n) mix[n] += out[n];
    }
    if (!alive) { v.active = v.held = v.sustained = false; for (auto& s : v.op) s.gain = 0; }
}

void Engine::render(int32_t* mix) {
    const float l = lfo();
    const float cents = bend_ * (200.f / 8192.f) + l * (patch_.lfoPitch * .5f + wheel_ * .4f);
    const float amDb = (1.f + l) * .5f * patch_.lfoAmp * .12f;
    for (auto& v : voices_) if (v.active) { updatePitch(v, cents); renderVoice(v, mix, amDb); }
}

// ---------------------------------------------------------------- factory sounds
namespace {
constexpr OpParams op(uint8_t coarse, uint8_t level, uint8_t a, uint8_t d1, uint8_t d2, uint8_t r, uint8_t l1, uint8_t l2, uint8_t vel = 2, uint8_t fine = 0, int8_t detune = 0, uint8_t scale = 1) {
    OpParams p; p.coarse = coarse; p.fine = fine; p.detune = detune; p.level = level;
    p.rate[0] = a; p.rate[1] = d1; p.rate[2] = d2; p.rate[3] = r;
    p.egLevel[0] = 99; p.egLevel[1] = l1; p.egLevel[2] = l2; p.egLevel[3] = 0; p.velocity = vel; p.rateScale = scale; return p;
}
constexpr Patch make(const char* name, int alg, int fb, OpParams a, OpParams b, OpParams c, OpParams d, OpParams e, OpParams f, int8_t transpose = 0, uint8_t lfoRate = 60, uint8_t lfoPitch = 0) {
    Patch p; for (int i = 0; i < 12 && name[i]; ++i) { p.name[i] = name[i]; p.name[i + 1] = 0; }
    p.algorithm = uint8_t(alg - 1); p.feedback = uint8_t(fb); p.op[0] = a; p.op[1] = b; p.op[2] = c; p.op[3] = d; p.op[4] = e; p.op[5] = f;
    p.transpose = transpose; p.lfoRate = lfoRate; p.lfoPitch = lfoPitch; return p;
}
}  // namespace

const Patch kPresets[] = {
    make("TINE PIANO", 5, 5, op(1, 99, 96, 30, 22, 62, 88, 0, 2), op(14, 62, 96, 58, 40, 70, 60, 0, 6), op(1, 99, 95, 26, 20, 62, 86, 0, 2, 0, 2), op(1, 82, 95, 30, 22, 60, 80, 0, 5), op(1, 92, 95, 28, 22, 62, 84, 0, 2, 0, -3), op(1, 74, 95, 30, 24, 60, 78, 0, 5)),
    make("SOLID BASS", 16, 6, op(1, 99, 97, 40, 25, 70, 90, 70, 2), op(1, 84, 97, 48, 30, 70, 74, 50, 5), op(1, 78, 97, 52, 30, 70, 66, 40, 4), op(3, 70, 97, 60, 30, 70, 50, 0, 4), op(2, 72, 97, 56, 30, 70, 60, 20, 4), op(1, 80, 97, 50, 30, 70, 70, 40, 3), -12),
    make("BRASS STAB", 22, 7, op(1, 99, 72, 45, 30, 62, 96, 92, 2), op(1, 82, 62, 45, 30, 60, 90, 84, 5), op(1, 96, 70, 45, 30, 62, 96, 92, 2, 0, 3), op(1, 96, 71, 45, 30, 62, 96, 92, 2, 0, -3), op(2, 92, 70, 45, 30, 62, 95, 90, 2), op(1, 80, 58, 42, 30, 60, 92, 86, 5), 0, 62, 4),
    make("GLASS BELL", 5, 2, op(1, 99, 97, 24, 18, 38, 80, 0, 2), op(3, 80, 97, 26, 18, 40, 74, 0, 4, 50), op(2, 92, 97, 26, 20, 40, 78, 0, 2, 0, 3), op(7, 74, 97, 30, 20, 42, 68, 0, 4, 8), op(4, 84, 97, 32, 22, 42, 70, 0, 2, 0, -2), op(11, 66, 97, 36, 24, 44, 60, 0, 4, 20)),
    make("MARIMBA", 7, 0, op(1, 99, 98, 44, 36, 60, 70, 0, 3), op(4, 66, 98, 60, 48, 70, 30, 0, 5), op(1, 94, 98, 42, 36, 60, 70, 0, 3), op(10, 60, 98, 70, 55, 70, 20, 0, 5), op(3, 58, 98, 64, 50, 70, 30, 0, 5), op(1, 40, 98, 60, 50, 70, 30, 0, 3)),
    make("DRAWBARS", 32, 3, op(0, 90, 92, 50, 50, 82, 99, 99, 0), op(1, 94, 92, 50, 50, 82, 99, 99, 0), op(1, 88, 92, 50, 50, 82, 99, 99, 0, 50), op(2, 86, 92, 50, 50, 82, 99, 99, 0), op(4, 80, 92, 50, 50, 82, 99, 99, 0), op(3, 76, 94, 66, 60, 82, 60, 0, 0), 0, 72, 5),
    make("SLOW STRINGS", 2, 6, op(1, 96, 46, 40, 30, 46, 97, 94, 2, 0, 4), op(1, 76, 44, 40, 30, 46, 95, 90, 3, 0, -4), op(1, 96, 44, 40, 30, 46, 97, 94, 2, 0, -5), op(1, 72, 42, 40, 30, 46, 94, 90, 3, 0, 5), op(2, 60, 42, 40, 30, 46, 92, 86, 3), op(1, 56, 42, 40, 30, 46, 92, 86, 2), 0, 66, 6),
    make("CLAV", 3, 6, op(1, 99, 98, 36, 30, 78, 82, 0, 3), op(3, 84, 98, 40, 30, 78, 78, 0, 5), op(1, 74, 98, 44, 30, 78, 74, 0, 4), op(1, 96, 98, 38, 30, 78, 80, 0, 3, 0, 2), op(5, 76, 98, 42, 30, 78, 72, 0, 5), op(1, 78, 98, 44, 30, 78, 74, 0, 4)),
};
const int kPresetCount = sizeof kPresets / sizeof kPresets[0];

}  // namespace fm1
