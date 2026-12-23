#include "effects.hpp"
#include "fm_engine.hpp"
#include <cmath>
#include <cstring>

namespace fm1 {

const FxName kFxNames[FxCount] = {{"DRIVE", "GAIN", "TONE"}, {"CRUSH", "RATE", "BITS"}, {"FILTER", "CUTOFF", "RESO"},
                                  {"CHORUS", "RATE", "DEPTH"}, {"DELAY", "TIME", "FEEDBK"}, {"REVERB", "SIZE", "DAMP"}};

Effects::Effects(void* memory) {
    memset(memory, 0, bytesNeeded());
    reverb_ = static_cast<float*>(memory);
    delay_ = reinterpret_cast<int16_t*>(reverb_ + kReverbLen);
    chorus_ = delay_ + kDelayMax;
}

namespace {
inline float softClip(float x) { if (x > 1.5f) return 1.f; if (x < -1.5f) return -1.f; return x - x * x * x * (4.f / 27.f); }
inline int16_t toQ(float x) { x *= 16000.f; return int16_t(x > 32767.f ? 32767.f : x < -32768.f ? -32768.f : x); }
constexpr float kQ = 1.f / 16000.f;
constexpr int kCombLen[4] = {1557, 1617, 1491, 1422}, kApLen[2] = {225, 556};
}  // namespace

void Effects::process(const int32_t* mono, float gain, float* left, float* right, int n) {
    const FxParams &dr = fx[FxDrive], &cr = fx[FxCrush], &fl = fx[FxFilter], &ch = fx[FxChorus], &de = fx[FxDelay], &rv = fx[FxReverb];
    const float drive = 1.f + 24.f * dr.a * dr.a, driveTrim = 1.f / (1.f + 1.6f * dr.a);
    const int holdLen = 1 + int(cr.a * 23.f);
    const float steps = exp2f(14.f - 11.f * cr.b);
    const float cut = 2.f * sinf(3.14159f * 40.f * exp2f(fl.a * 8.2f) / kSampleRate), res = 1.f - .93f * fl.b;
    const float lfoInc = (.05f + 4.f * ch.a * ch.a) / kSampleRate, depth = 20.f + 420.f * ch.b;
    const uint32_t delayLen = 480 + uint32_t(de.a * (kDelayMax - 1000));
    const float feedback = .92f * de.b, size = .72f + .25f * rv.a, damp = .05f + .75f * rv.b;
    for (int i = 0; i < n; ++i) {
        float x = float(mono[i]) * (1.f / 32768.f);
        // a one-pole DC block: feedback FM has a DC part that would eat headroom
        dcY_ = x - dcX_ + .9993f * dcY_; dcX_ = x; x = dcY_;
        if (dr.on) x += dr.mix * (softClip(x * drive) * driveTrim - x);
        if (cr.on) {
            if (++holdCount_ >= holdLen) { holdCount_ = 0; hold_ = floorf(x * steps + .5f) / steps; }
            x += cr.mix * (hold_ - x);
        }
        if (fl.on) {  // state-variable low pass, run twice a sample so that it stays stable up to 12 kHz
            for (int k = 0; k < 2; ++k) { const float high = x - low_ - res * band_; band_ += .5f * cut * high; low_ += .5f * cut * band_; }
            x += fl.mix * (low_ - x);
        }
        float l = x, r = x;
        if (ch.on) {
            chorus_[cw_ & (kChorusLen - 1)] = toQ(x);
            lfo_ += lfoInc; if (lfo_ >= 1.f) lfo_ -= 1.f;
            const float tri = lfo_ < .5f ? 4.f * lfo_ - 1.f : 3.f - 4.f * lfo_;
            for (int s = 0; s < 2; ++s) {
                const float t = 700.f + (s ? -tri : tri) * depth; const int ti = int(t); const float f = t - ti;
                const float a = chorus_[(cw_ - ti) & (kChorusLen - 1)], b = chorus_[(cw_ - ti - 1) & (kChorusLen - 1)];
                (s ? r : l) = x * (1.f - .5f * ch.mix) + ch.mix * (a + (b - a) * f) * kQ;
            }
            ++cw_;
        }
        if (de.on) {
            const float d = delay_[(dw_ - delayLen) & (kDelayMax - 1)] * kQ;
            delayTone_ += .45f * (d - delayTone_);
            delay_[dw_ & (kDelayMax - 1)] = toQ((l + r) * .5f + delayTone_ * feedback);
            const float early = delay_[(dw_ - delayLen / 2) & (kDelayMax - 1)] * kQ;
            l += de.mix * d; r += de.mix * (.6f * d + .4f * early);
            ++dw_;
        }
        if (rv.on) {
            const float in = (l + r) * .12f; float sum = 0; float* mem = reverb_;
            for (int c = 0; c < 4; ++c) {
                float& cell = mem[comb_[c]];
                const float y = cell; damp_[c] += (1.f - damp) * (y - damp_[c]);
                cell = in + damp_[c] * size + 1e-18f; sum += y;
                if (++comb_[c] >= kCombLen[c]) comb_[c] = 0;
                mem += kCombLen[c];
            }
            float out[2] = {sum, sum};
            for (int s = 0; s < 2; ++s) for (int a = 0; a < 2; ++a) {
                const int len = kApLen[a], idx = s * 2 + a; uint16_t& p = ap_[idx];
                float& cell = mem[p]; const float y = cell - .5f * out[s];
                cell = out[s] * (s ? .97f : 1.f) + .5f * cell + 1e-18f; out[s] = y;
                if (++p >= len) p = 0;
                mem += len;
            }
            l += rv.mix * out[0]; r += rv.mix * (.7f * out[1] - .3f * out[0]);
        }
        left[i] = softClip(l * gain); right[i] = softClip(r * gain);
    }
}

}  // namespace fm1
