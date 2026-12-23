// The six effects, in signal order: drive, crush, filter, chorus, delay, reverb.
#pragma once
#include <cstdint>
#include <cstddef>

namespace fm1 {

enum Fx : uint8_t { FxDrive, FxCrush, FxFilter, FxChorus, FxDelay, FxReverb, FxCount };
struct FxParams { bool on = false; float mix = .4f, a = .5f, b = .5f; };  // all 0..1; what a and b do is in kFxNames
struct FxName { const char *name, *a, *b; };
extern const FxName kFxNames[FxCount];

class Effects {
public:
    static constexpr size_t kDelayMax = 32768;  // samples, 0.68 s
    static constexpr size_t kChorusLen = 2048;
    static constexpr size_t kReverbLen = 1557 + 1617 + 1491 + 1422 + 2 * (225 + 556);
    static constexpr size_t bytesNeeded() { return (kDelayMax + kChorusLen) * sizeof(int16_t) + kReverbLen * sizeof(float); }
    explicit Effects(void* memory);  // bytesNeeded() bytes, 4-byte aligned; PSRAM is fine
    FxParams fx[FxCount];
    void process(const int32_t* mono, float gain, float* left, float* right, int n);

private:
    int16_t *delay_, *chorus_;
    float* reverb_;
    float hold_ = 0, low_ = 0, band_ = 0, lfo_ = 0, damp_[4] = {}, dcX_ = 0, dcY_ = 0, delayTone_ = 0;
    int holdCount_ = 0;
    uint32_t dw_ = 0, cw_ = 0;
    uint16_t comb_[4] = {}, ap_[4] = {};
};

}  // namespace fm1
