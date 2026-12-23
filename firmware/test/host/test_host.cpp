// Host tests and benchmark for lib/fm1dsp. Build and run: firmware/test/host/run.sh
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "effects.hpp"
#include "fm_engine.hpp"
#include "keyscan.hpp"
#include "midi.hpp"
#include "sequencer.hpp"
using namespace fm1;

static int failures = 0, checks = 0;
#define CHECK(c, ...) do { ++checks; if (!(c)) { ++failures; printf("FAIL %s:%d %s  ", __FILE__, __LINE__, #c); printf(__VA_ARGS__); printf("\n"); } } while (0)

static std::vector<float> run(Engine& e, int blocks) {
    std::vector<float> out;
    int32_t mix[kBlock];
    for (int b = 0; b < blocks; ++b) { memset(mix, 0, sizeof mix); e.render(mix); for (int v : mix) out.push_back(v / 32768.f); }
    return out;
}
static float rms(const std::vector<float>& v, size_t from = 0) { double s = 0; for (size_t i = from; i < v.size(); ++i) s += double(v[i]) * v[i]; return float(sqrt(s / (v.size() - from))); }
// power of one frequency by correlation, amplitude of a sine
static double tone(const std::vector<float>& v, double hz) { double c = 0, s = 0; for (size_t i = 0; i < v.size(); ++i) { const double w = 6.283185307 * hz * i / kSampleRate; c += v[i] * cos(w); s += v[i] * sin(w); } return 2 * sqrt(c * c + s * s) / v.size(); }

static Patch plain(int alg) {
    Patch p; p.algorithm = uint8_t(alg);
    for (auto& o : p.op) { o.level = 99; o.velocity = 0; o.rate[0] = o.rate[1] = o.rate[2] = 99; o.rate[3] = 80; o.egLevel[0] = o.egLevel[1] = o.egLevel[2] = 99; }
    return p;
}

static void algorithms() {
    // carriers and modulators of the 32 routings, from the published chart: number of carriers, and of modulation paths
    const int carriers[32] = {2,2,2,2,3,3,2,2,2,2,2,2,2,2,2,1,1,1,3,3,4,4,4,5,5,3,3,3,4,4,5,6};
    const int fbOp[32] = {6,2,6,4,6,5,6,4,2,3,6,2,6,6,2,6,2,3,6,3,3,6,6,6,6,6,3,5,6,5,6,6};
    for (int a = 0; a < 32; ++a) {
        const Algorithm& g = kAlgorithmTable[a];
        int reach = g.carriers, paths = 0;
        for (int i = 0; i < kOps; ++i) {  // carriers have low numbers, so one pass upward finds everything that is heard
            CHECK((g.mods[i] & ((2u << i) - 1)) == 0, "algorithm %d operator %d is modulated by a lower one", a + 1, i + 1);
            if (reach >> i & 1) reach |= g.mods[i];
            paths += __builtin_popcount(g.mods[i]);
        }
        CHECK(reach == 0x3f, "algorithm %d leaves an operator unheard", a + 1);
        CHECK(__builtin_popcount(g.carriers) == carriers[a], "algorithm %d", a + 1);
        CHECK(g.fbFrom + 1 == fbOp[a], "algorithm %d", a + 1);
        CHECK(paths >= 6 - carriers[a], "algorithm %d", a + 1);
        CHECK(g.mods[g.fbTo] == 0, "algorithm %d: the feedback operator has another modulator", a + 1);
        for (int fb : {0, 7}) {
            Engine e; Patch p = plain(a); p.feedback = uint8_t(fb); e.setPatch(p); e.noteOn(60, 100);
            const auto v = run(e, 300); const float r = rms(v, 4800);
            float peak = 0; for (float x : v) peak = fmaxf(peak, fabsf(x));
            CHECK(r > .2f && r < 1.8f, "algorithm %d feedback %d rms %.3f", a + 1, fb, r);
            CHECK(peak < 6.1f, "algorithm %d peak %.2f", a + 1, peak);
            e.noteOff(60); run(e, 1500); CHECK(e.activeVoices() == 0, "algorithm %d does not end", a + 1);
        }
    }
}

static void pitchAndSpectrum() {
    Engine e; Patch p = plain(31);  // algorithm 32: six carriers; only the first is on
    for (int i = 1; i < kOps; ++i) p.op[i].level = 0;
    e.setPatch(p); e.noteOn(69, 100); run(e, 150);
    auto v = run(e, 1500);  // one second
    const double a = tone(v, 440), off = tone(v, 441), total = rms(v) * sqrt(2.0);
    CHECK(fabs(a - total) / total < .001 && off < .01 * a, "440 Hz: %.4f of %.4f", a, total);
    const double residue = sqrt(fmax(0, total * total - a * a)) / total;
    CHECK(20 * log10(residue + 1e-9) < -60, "sine residue %.1f dB", 20 * log10(residue + 1e-9));
    printf("  A4 sine: residue %.1f dB\n", 20 * log10(residue + 1e-9));
    // two operators, ratio 1:1, against the Bessel functions the theory gives
    p = plain(4); for (int i = 2; i < kOps; ++i) p.op[i].level = 0;
    p.op[1].level = 79;  // -15 dB: index 4 pi x 0.178 = 2.235
    Engine f; f.setPatch(p); f.noteOn(69, 100); run(f, 150); v = run(f, 1500);
    const double index = 4 * M_PI * pow(10, -15 / 20.), trim = pow(10, -4.8 / 20);
    for (int n = 1; n <= 5; ++n) {  // sin(x + I sin x): the sidebands of negative frequency fold back onto the harmonics
        const double want = fabs(jn(n - 1, index) + (n % 2 ? -1 : 1) * jn(n + 1, index)) * trim, got = tone(v, 440. * n);
        CHECK(fabs(got - want) < .005, "harmonic %d: %.4f, theory %.4f", n, got, want);
        printf("  FM harmonic %d: %.4f, theory %.4f\n", n, got, want);
    }
}

static void voices() {
    Engine e;
    for (int n = 0; n < 12; ++n) e.noteOn(uint8_t(48 + n), 100);
    CHECK(e.activeVoices() == 12, "%d", e.activeVoices());
    e.noteOff(50); run(e, 1); e.noteOn(80, 100);
    bool has50 = false, has48 = false, has80 = false;
    for (int v = 0; v < kVoices; ++v) { has50 |= e.voiceNote(v) == 50; has48 |= e.voiceNote(v) == 48; has80 |= e.voiceNote(v) == 80; }
    CHECK(!has50 && has48 && has80, "the released voice is stolen first");
    e.sustain(true); e.noteOff(80); run(e, 3000); has80 = false;
    for (int v = 0; v < kVoices; ++v) has80 |= e.voiceNote(v) == 80;
    CHECK(has80 || kPresets[0].op[0].egLevel[2] == 0, "the pedal holds");
    e.sustain(false); e.allNotesOff(); run(e, 6000); CHECK(e.activeVoices() == 0, "%d left", e.activeVoices());
    for (int i = 0; i < kPresetCount; ++i) {
        Engine q; q.setPatch(kPresets[i]); for (int n : {48, 60, 64, 67}) q.noteOn(uint8_t(n), 110);
        const auto v = run(q, 750); float peak = 0; for (float x : v) peak = fmaxf(peak, fabsf(x));
        CHECK(rms(v) > .05f && peak < 6.f, "%s rms %.3f peak %.2f", kPresets[i].name, rms(v), peak);
    }
}

static void effectsRun() {
    std::vector<float> memory(Effects::bytesNeeded() / 4 + 1);
    for (int k = 0; k <= FxCount; ++k) {
        Effects fx(memory.data()); Engine e; e.noteOn(60, 110);
        for (int i = 0; i < FxCount; ++i) fx.fx[i] = {k == FxCount || i == k, .8f, .7f, .95f};
        float l[kBlock], r[kBlock], peak = 0, diff = 0, mid = 0, late = 0; int32_t mix[kBlock];
        for (int b = 0; b < 15000; ++b) {  // 10 s, the key goes up after 0.5 s
            if (b == 750) e.noteOff(60);
            memset(mix, 0, sizeof mix); e.render(mix); fx.process(mix, .5f, l, r, kBlock);
            for (int i = 0; i < kBlock; ++i) {
                CHECK(std::isfinite(l[i]) && std::isfinite(r[i]), "effect %d", k); if (failures) return;
                peak = fmaxf(peak, fmaxf(fabsf(l[i]), fabsf(r[i])));
                diff = fmaxf(diff, fabsf(l[i] - mix[i] / 32768.f * .5f));
                if (b > 6500 && b <= 7500) mid = fmaxf(mid, fabsf(l[i]));
                if (b > 14000) late = fmaxf(late, fabsf(l[i]));
            }
        }
        CHECK(peak <= 1.f && peak > .05f && diff > .01f, "effect %d peak %.3f change %.3f", k, peak, diff);
        CHECK(late < .002f || late < .6f * mid, "effect %d does not decay: %.3f, then %.3f", k, mid, late);  // 5 s and 10 s after the start
    }
}

static void keyMatrix() {
    // the two shift registers, the latch and the diode matrix, as wired on the board
    uint64_t pressed = 0; uint8_t shift595 = 0xFF, columns = 0xFF; bool plug = false, charging = true;
    KeyScanner s; int events = 0; uint64_t seen = 0;
    auto scan = [&](int transfers) {
        while (transfers--) {
            const uint8_t tx = s.nextTx();
            uint8_t rows = 0x3F;  // frozen by the latch edge, with the old columns still driven
            for (int k = 0; k < 42; ++k) if ((pressed >> k & 1) && !(columns >> (k / 6) & 1)) rows &= uint8_t(~(1 << (k % 6)));
            const uint8_t rx = uint8_t(rows | (plug ? 0x40 : 0) | (charging ? 0 : 0x80));
            columns = shift595; shift595 = tx;
            s.received(rx, [&](int key, bool down) { ++events; seen = down ? seen | 1ull << key : seen & ~(1ull << key); });
        }
    };
    scan(21); CHECK(events == 0, "%d events at rest", events);
    for (int k = 0; k < 41; ++k) { pressed = 1ull << k; scan(70); CHECK(seen == pressed, "key %d read as %llx", k, (unsigned long long)seen); pressed = 0; scan(70); CHECK(seen == 0, "key %d stays", k); }
    pressed = (1ull << 41) - 1; scan(140); CHECK(seen == pressed, "all 41 at once: %llx", (unsigned long long)seen);
    srand(1); for (int t = 0; t < 500; ++t) { pressed = (uint64_t(rand()) << 20 ^ uint64_t(rand())) & ((1ull << 41) - 1); scan(140); CHECK(seen == pressed, "chord %llx read as %llx", (unsigned long long)pressed, (unsigned long long)seen); }
    pressed = 0; scan(140); events = 0;
    for (int i = 0; i < 20; ++i) { pressed = i % 2 ? 0 : 1; scan(7); } pressed = 1; scan(140); CHECK(events <= 5, "bounce: %d events", events);
    plug = true; charging = false; scan(21); CHECK(s.phonesPlugged() && !s.charging(), "status bits");
    s.setFastCharge(true); CHECK(s.nextTx() & 0x80, "fast charge bit");
}

static void midi() {
    MidiParser p; MidiMessage m; std::vector<MidiMessage> got;
    for (int b : {0x90, 60, 100, 62, 0xF8, 90, 0xF0, 1, 2, 3, 0xF7, 5, 0xC3, 7, 0xE0, 0, 64, 0x80, 60, 0}) if (p.feed(uint8_t(b), m)) got.push_back(m);
    const uint8_t want[][3] = {{0x90, 60, 100}, {0xF8, 0, 0}, {0x90, 62, 90}, {0xC3, 7, 0}, {0xE0, 0, 64}, {0x80, 60, 0}};
    CHECK(got.size() == 6, "%zu messages", got.size());
    for (size_t i = 0; i < got.size() && i < 6; ++i) CHECK(got[i].status == want[i][0] && got[i].d1 == want[i][1] && got[i].d2 == want[i][2], "message %zu", i);
}

static void sequencer() {
    Sequencer s; std::vector<int> on; int balance = 0; long now = 0; std::vector<long> at;
    auto note = [&](uint8_t n, uint8_t v) { if (v) { on.push_back(n); at.push_back(now); ++balance; } else --balance; CHECK(balance == 0 || balance == 1, "overlap"); };
    for (int i = 0; i < 16; ++i) s.steps[i] = {uint8_t(40 + i), uint8_t(i == 3 ? 0 : 100), i == 5};
    s.start(); while (now < 48000 * 4) { s.advance(kBlock, note); now += kBlock; }
    s.stop(note); CHECK(balance == 0, "a note hangs");
    CHECK(on.size() >= 28 && on[0] == 40 && on[3] == 44 && on[4] == 46, "%zu notes", on.size());  // 120 bpm: 32 steps in 4 s, less two rests and two ties
    CHECK(labs(at[1] - at[0] - 6000) <= kBlock, "step of %ld samples", at[1] - at[0]);
    Sequencer a; on.clear(); a.arp = ArpMode::UpDown; for (int n : {64, 60, 67}) a.hold(uint8_t(n));
    for (int i = 0; i < 3000; ++i) a.advance(kBlock, note);
    const int want[] = {60, 64, 67, 64, 60, 64}; for (int i = 0; i < 6; ++i) CHECK(on[i] == want[i], "arp note %d is %d", i, on[i]);
    for (int n : {64, 60, 67}) a.unhold(uint8_t(n), note);
    CHECK(balance == 0, "the arpeggio hangs");
}

static void benchmark() {
    Engine e; e.setPatch(plain(4)); for (int n = 0; n < 12; ++n) e.noteOn(uint8_t(40 + 3 * n), 100);
    std::vector<float> memory(Effects::bytesNeeded() / 4 + 1); Effects fx(memory.data()); for (auto& f : fx.fx) f.on = true;
    int32_t mix[kBlock]; float l[kBlock], r[kBlock], sink = 0;
    const int blocks = 15000; const auto t = std::chrono::steady_clock::now();
    for (int b = 0; b < blocks; ++b) { memset(mix, 0, sizeof mix); e.render(mix); fx.process(mix, .1f, l, r, kBlock); sink += l[0]; }
    const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count();
    CHECK(e.activeVoices() == 12, "%d", e.activeVoices());
    printf("  12 voices x 6 operators + 6 effects: %.0f x real time on this machine (%g)\n", blocks * double(kBlock) / kSampleRate / s, double(sink != sink));
}

int main() {
    struct { const char* name; void (*f)(); } all[] = {{"algorithms", algorithms}, {"pitch and spectrum", pitchAndSpectrum}, {"voices and presets", voices}, {"effects", effectsRun}, {"key matrix", keyMatrix}, {"midi parser", midi}, {"sequencer and arpeggiator", sequencer}, {"benchmark", benchmark}};
    for (auto& t : all) { const int before = failures; printf("%s\n", t.name); t.f(); if (failures != before) printf("  %d failed\n", failures - before); }
    printf("%d checks, %d failed\n", checks, failures);
    return failures != 0;
}
