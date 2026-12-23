// FM1 firmware starter: glue between the portable synth core (lib/fm1dsp) and the mainboard.
//   core 1, highest priority : audio task (engine -> effects -> I2S and USB)
//   core 0                   : key scan and encoders at 1 kHz, MIDI inputs, USB and BLE stacks
//   core 1, loop()           : display and slow housekeeping
#include <Arduino.h>
#include <SPI.h>
#include "audio.h"
#include "ble_midi.h"
#include "board.h"
#include "display.h"
#include "effects.hpp"
#include "fm_engine.hpp"
#include "keyscan.hpp"
#include "midi.hpp"
#include "sequencer.hpp"
#include "usb_device.h"

using namespace fm1;

namespace {
enum Button { OctDown, OctUp, Shift, Menu, Mode, FxKey, Arp, Seq, Rec, Play };
enum class Page : uint8_t { Patch, Operator, Effect, Arp, Seq, Setup };

Engine engine;
Effects* effects;
Sequencer sequencer;
KeyScanner keys;
SemaphoreHandle_t lock;  // guards engine, effects and sequencer; the audio task holds it for one block at most
struct Guard { Guard() { xSemaphoreTake(lock, portMAX_DELAY); } ~Guard() { xSemaphoreGive(lock); } };

SPIClass keyBus(FSPI);
Page page = Page::Patch;
int preset = 0, opIndex = 0, fxIndex = 0, octave = 0, recStep = 0, midiChannel = 0, brightness = 80, encoderPick = 0;
bool shifted = false, recording = false;
uint8_t playedNote[KeyScanner::kFirstButton] = {};
volatile float volume = 0.f;
volatile bool redraw = true;
float batteryVolts = 0.f;
int chargerMilliamps = 0;

// ---------------------------------------------------------------- notes and MIDI
void soundNote(uint8_t note, uint8_t velocity) {  // with the lock held
    if (velocity) engine.noteOn(note, velocity); else engine.noteOff(note);
}
void sendAll(uint8_t status, uint8_t d1, uint8_t d2) { usb_device::sendMidi(status, d1, d2); ble_midi::send(status, d1, d2); }

void keyPressed(int key, bool down) {
    const uint8_t note = down ? uint8_t(constrain(48 + 12 * octave + key, 0, 127)) : playedNote[key];
    playedNote[key] = note;  // so that a release matches its press after an octave change
    {
        Guard g;
        if (recording && down) {
            sequencer.steps[recStep] = {note, 100, false};
            recStep = (recStep + 1) % sequencer.length;
        }
        if (sequencer.arp != ArpMode::Off) { if (down) sequencer.hold(note); else sequencer.unhold(note, soundNote); }
        else soundNote(note, down ? 100 : 0);
    }
    sendAll(uint8_t((down ? 0x90 : 0x80) | midiChannel), note, down ? 100 : 0);
    if (recording) redraw = true;
}

void midiIn(uint8_t status, uint8_t d1, uint8_t d2) {
    Guard g;
    if (status >= 0xF8) {
        if (status == 0xF8 && sequencer.externalClock) sequencer.clock(soundNote);
        if (status == 0xFA) { sequencer.externalClock = true; sequencer.start(); }
        if (status == 0xFC) { sequencer.stop(soundNote); sequencer.externalClock = false; }
        return;
    }
    if (status >= 0xF0 || (status & 0x0F) != midiChannel) return;
    switch (status & 0xF0) {
        case 0x80: engine.noteOff(d1); break;
        case 0x90: engine.noteOn(d1, d2); break;
        case 0xB0:
            if (d1 == 1) engine.modWheel(d2);
            if (d1 == 64) engine.sustain(d2 >= 64);
            if (d1 == 120) engine.panic();
            if (d1 == 123) engine.allNotesOff();
            break;
        case 0xC0: preset = d1 % kPresetCount; engine.setPatch(kPresets[preset]); redraw = true; break;
        case 0xE0: engine.pitchBend((d2 << 7 | d1) - 8192); break;
    }
}

// ---------------------------------------------------------------- panel
int moved(int value, int delta, int low, int high) { return constrain(value + delta, low, high); }

void buttonPressed(int b, bool down) {
    if (b == Shift) { shifted = down; return; }
    if (!down) return;
    Guard g;
    switch (b) {
        case OctDown: octave = moved(octave, -1, -3, 4); break;
        case OctUp: octave = moved(octave, 1, -3, 4); break;
        case Menu: page = page == Page::Patch ? Page::Setup : Page::Patch; break;
        case Mode: if (page == Page::Operator) opIndex = (opIndex + (shifted ? kOps - 1 : 1)) % kOps; else page = Page::Operator; break;
        case FxKey: if (page == Page::Effect) fxIndex = (fxIndex + (shifted ? FxCount - 1 : 1)) % FxCount; else page = Page::Effect; break;
        case Arp: page = Page::Arp; break;
        case Seq: page = Page::Seq; break;
        case Rec:
            if (shifted) for (auto& s : sequencer.steps) s = Step();
            recording = !recording; recStep = 0; page = Page::Seq; break;
        case Play: if (shifted) engine.panic(); else if (sequencer.playing()) sequencer.stop(soundNote); else sequencer.start(); break;
    }
    redraw = true;
}

void encoderPressed(int e) {
    Guard g;
    if (page == Page::Effect) effects->fx[fxIndex].on ^= true;
    if (page == Page::Arp) sequencer.arp = sequencer.arp == ArpMode::Off ? ArpMode::Up : ArpMode::Off;
    if (page == Page::Seq && e == 0) { sequencer.steps[recStep] = Step(); recStep = (recStep + 1) % sequencer.length; }  // a rest
    if (page == Page::Seq && e == 1) { sequencer.steps[recStep].tie = true; recStep = (recStep + 1) % sequencer.length; }
    redraw = true;
}

void encoderTurned(int e, int d) {
    if (shifted) d *= 10;
    Guard g;
    Patch p = engine.patch();
    OpParams& o = p.op[opIndex];
    FxParams& f = effects->fx[fxIndex];
    static int bright = 0;
    auto unit = [d](float& v) { v = constrain(v + d * .02f, 0.f, 1.f); };
    switch (page) {
        case Page::Patch:
            if (e == 0) { preset = (preset + d % kPresetCount + kPresetCount) % kPresetCount; p = kPresets[preset]; }
            if (e == 1) p.algorithm = uint8_t(moved(p.algorithm, d, 0, kAlgorithms - 1));
            if (e == 2) p.feedback = uint8_t(moved(p.feedback, d, 0, 7));
            if (e == 3) { bright = moved(bright, d, -40, 40); engine.setBrightness(bright); }
            break;
        case Page::Operator:
            if (e == 0) o.coarse = uint8_t(moved(o.coarse, d, 0, 31));
            if (e == 1) o.level = uint8_t(moved(o.level, d, 0, 99));
            if (e == 2) o.rate[0] = uint8_t(moved(o.rate[0], d, 0, 99));
            if (e == 3) o.rate[1] = o.rate[2] = uint8_t(moved(o.rate[1], d, 0, 99));
            break;
        case Page::Effect:
            if (e == 0) fxIndex = (fxIndex + d % FxCount + FxCount) % FxCount;
            if (e == 1) unit(f.mix);
            if (e == 2) unit(f.a);
            if (e == 3) unit(f.b);
            break;
        case Page::Arp:
        case Page::Seq:
            if (e == 0) { if (page == Page::Arp) sequencer.arp = ArpMode(moved(int(sequencer.arp), d, 0, int(ArpMode::Count) - 1)); else recStep = moved(recStep, d, 0, sequencer.length - 1); }
            if (e == 1) { if (page == Page::Arp) sequencer.ticksPerStep = moved(sequencer.ticksPerStep, d, 2, 24); else sequencer.length = moved(sequencer.length, d, 1, Sequencer::kSteps); }
            if (e == 2) sequencer.gate = constrain(sequencer.gate + d * .05f, .05f, 1.f);
            if (e == 3) sequencer.tempo = moved(sequencer.tempo, d, 30, 300);
            break;
        case Page::Setup:
            if (e == 0) midiChannel = moved(midiChannel, d, 0, 15);
            if (e == 1) p.transpose = int8_t(moved(p.transpose, d, -24, 24));
            if (e == 2) { brightness = moved(brightness, 5 * d, 5, 100); display::backlight(brightness); }
            break;
    }
    engine.setPatch(p);
    encoderPick = e;
    redraw = true;
}

// ---------------------------------------------------------------- 1 kHz input task
volatile int32_t encoderCount[4];
void IRAM_ATTR encoderEdge(void* arg) {
    static uint8_t last[4] = {3, 3, 3, 3};
    static const int8_t kStep[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};
    const int e = int(intptr_t(arg));
    const uint8_t now = uint8_t(gpio_get_level(gpio_num_t(board::ENC_A[e])) << 1 | gpio_get_level(gpio_num_t(board::ENC_B[e])));
    encoderCount[e] = encoderCount[e] + kStep[last[e] << 2 | now];
    last[e] = now;
}

void inputTask(void*) {
    MidiParser serialMidi;
    MidiMessage m;
    int32_t seen[4] = {};
    TickType_t wake = xTaskGetTickCount();
    for (;;) {
        for (int i = 0; i < KeyScanner::kColumns; ++i) {
            const uint8_t tx = keys.nextTx();
            keyBus.beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE0));
            digitalWrite(board::KB_LATCH, HIGH);  // columns change, rows of the column before are frozen
            const uint8_t rx = keyBus.transfer(tx);
            digitalWrite(board::KB_LATCH, LOW);
            keyBus.endTransaction();
            keys.received(rx, [](int key, bool down) {
                if (key < KeyScanner::kFirstButton) keyPressed(key, down);
                else if (key < KeyScanner::kFirstEncoder) buttonPressed(key - KeyScanner::kFirstButton, down);
                else if (down) encoderPressed(key - KeyScanner::kFirstEncoder);
            });
            delayMicroseconds(5);  // the pulled-up rows settle in about 2 us
        }
        for (int e = 0; e < 4; ++e) {
            const int32_t detents = (encoderCount[e] - seen[e]) / 4;  // four edges a detent
            if (detents) { seen[e] += detents * 4; encoderTurned(e, detents); }
        }
        while (Serial1.available()) if (serialMidi.feed(uint8_t(Serial1.read()), m)) midiIn(m.status, m.d1, m.d2);
        usb_device::pollMidi(midiIn);
        vTaskDelayUntil(&wake, 1);
    }
}

// ---------------------------------------------------------------- display and housekeeping
void row(int i, const char* label, const char* value, float bar) {
    const int y = 74 + i * 36;
    display::text(8, y, label, 2, display::kGrey, display::kBlack, 8);
    display::text(116, y, value, 2, i == encoderPick ? display::kWhite : display::kBlue, display::kBlack, 9);
    const int w = int(constrain(bar, 0.f, 1.f) * 224);
    display::box(8, y + 20, w, 5, i == encoderPick ? display::kRed : display::kAmber);
    display::box(8 + w, y + 20, 224 - w, 5, display::kDark);
}

void draw() {
    char title[16], v[4][12];
    const char* label[4] = {"", "", "", ""};
    float bar[4] = {};
    uint16_t dots = 0;
    {
        Guard g;
        const Patch& p = engine.patch();
        const OpParams& o = p.op[opIndex];
        const FxParams& f = effects->fx[fxIndex];
        static const char* arpName[] = {"OFF", "UP", "DOWN", "UP-DOWN", "RANDOM"};
        for (auto& s : v) s[0] = 0;
        auto set = [&](int i, const char* l, float b, const char* fmt, auto... a) { label[i] = l; bar[i] = b; snprintf(v[i], sizeof v[i], fmt, a...); };
        switch (page) {
            case Page::Patch:
                snprintf(title, sizeof title, "%s", p.name);
                set(0, "PRESET", float(preset + 1) / kPresetCount, "%d", preset + 1);
                set(1, "ALGO", (p.algorithm + 1) / 32.f, "%d", p.algorithm + 1);
                set(2, "FEEDBK", p.feedback / 7.f, "%d", p.feedback);
                set(3, "BRIGHT", .5f, "");
                break;
            case Page::Operator:
                snprintf(title, sizeof title, "OPERATOR %d", opIndex + 1);
                set(0, "RATIO", o.coarse / 31.f, "%.2f", double((o.coarse ? o.coarse : .5f) * (1.f + o.fine * .01f)));
                set(1, "LEVEL", o.level / 99.f, "%d", o.level);
                set(2, "ATTACK", o.rate[0] / 99.f, "%d", o.rate[0]);
                set(3, "DECAY", o.rate[1] / 99.f, "%d", o.rate[1]);
                break;
            case Page::Effect:
                snprintf(title, sizeof title, "%s %s", kFxNames[fxIndex].name, f.on ? "ON" : "OFF");
                set(0, "EFFECT", (fxIndex + 1) / float(FxCount), "%d", fxIndex + 1);
                set(1, "MIX", f.mix, "%d%%", int(f.mix * 100));
                set(2, kFxNames[fxIndex].a, f.a, "%d%%", int(f.a * 100));
                set(3, kFxNames[fxIndex].b, f.b, "%d%%", int(f.b * 100));
                break;
            case Page::Arp:
            case Page::Seq:
                snprintf(title, sizeof title, page == Page::Arp ? "ARPEGGIO" : recording ? "SEQ REC %d" : "SEQ STEP %d", recStep + 1);
                if (page == Page::Arp) { set(0, "TYPE", int(sequencer.arp) / 4.f, "%s", arpName[int(sequencer.arp)]); set(1, "TICKS", sequencer.ticksPerStep / 24.f, "%d", sequencer.ticksPerStep); }
                else { set(0, "NOTE", sequencer.steps[recStep].note / 127.f, sequencer.steps[recStep].tie ? "TIE" : sequencer.steps[recStep].velocity ? "%d" : "REST", sequencer.steps[recStep].note); set(1, "LENGTH", sequencer.length / 16.f, "%d", sequencer.length); }
                set(2, "GATE", sequencer.gate, "%d%%", int(sequencer.gate * 100));
                set(3, "TEMPO", sequencer.tempo / 300.f, "%d", sequencer.tempo);
                break;
            case Page::Setup:
                snprintf(title, sizeof title, "SETUP");
                set(0, "MIDI CH", (midiChannel + 1) / 16.f, "%d", midiChannel + 1);
                set(1, "TRANSP", (p.transpose + 24) / 48.f, "%d", p.transpose);
                set(2, "LIGHT", brightness / 100.f, "%d%%", brightness);
                set(3, "CPU", audio::load(), "%d%%", int(audio::load() * 100));
                break;
        }
        for (int i = 0; i < sequencer.length; ++i) if (sequencer.steps[i].velocity || sequencer.steps[i].tie) dots |= 1u << i;
    }
    char status[41];
    snprintf(status, sizeof status, "OCT%+d %s%s%s%s %.2fV", octave, usb_device::streaming() ? "USB-A " : "", ble_midi::connected() ? "BT " : "",
             keys.phonesPlugged() ? "PHONES " : "SPK ", keys.charging() ? "CHG" : "", double(batteryVolts));
    display::text(8, 6, status, 1, display::kGrey, display::kBlack, 38);
    display::text(8, 26, title, 3, display::kWhite, display::kBlack, 12);
    display::box(8, 56, 224, 3, display::kRed);
    for (int i = 0; i < 4; ++i) row(i, label[i], v[i], bar[i]);
    for (int i = 0; i < 16; ++i) display::box(8 + i * 14, 224, 11, 8, i == sequencer.position() && sequencer.playing() ? display::kRed : dots >> i & 1 ? display::kGreen : display::kDark);
}

void housekeeping() {
    // the pot, squared for an even feel; the plug and the amplifier enables
    const float pot = analogReadMilliVolts(board::VOLUME) * (1.f / 3100.f);
    const float want = constrain(pot * pot, 0.f, 1.f);
    volume = volume + .3f * ((want < .0005f ? 0.f : want) - volume);
    digitalWrite(board::HP_EN, keys.phonesPlugged());
    digitalWrite(board::SPK_EN, !keys.phonesPlugged());
    static uint32_t slow = 0;
    if (millis() - slow < 1000) return;
    slow = millis();
    batteryVolts = analogReadMilliVolts(board::VBAT_SENSE) * .002f;
    // Raise the charger's input limit from 500 mA to the resistor-set 1.3 A only when the source offers 1.5 A or 3 A.
    const int cc = analogReadMilliVolts(board::CC_SENSE);
    chargerMilliamps = cc > 660 ? 3000 : cc > 330 ? 1500 : cc > 100 ? 500 : 0;
    keys.setFastCharge(chargerMilliamps >= 1500);
    redraw = true;
}
}  // namespace

void setup() {
    pinMode(board::HP_EN, OUTPUT); digitalWrite(board::HP_EN, LOW);  // both amplifiers stay quiet until audio runs
    pinMode(board::SPK_EN, OUTPUT); digitalWrite(board::SPK_EN, LOW);
    Serial.begin(115200, SERIAL_8N1, board::UART_RX, board::UART_TX);
    lock = xSemaphoreCreateMutex();
    void* memory = ps_malloc(Effects::bytesNeeded());
    if (!memory) memory = malloc(Effects::bytesNeeded());
    if (!memory) { Serial.println("no memory for the effects"); abort(); }
    effects = new Effects(memory);
    effects->fx[FxChorus].on = effects->fx[FxReverb].on = true;
    effects->fx[FxReverb].mix = .25f;

    display::begin();
    pinMode(board::KB_LATCH, OUTPUT); digitalWrite(board::KB_LATCH, LOW);
    keyBus.begin(board::KB_SCK, board::KB_MISO, board::KB_MOSI, -1);
    for (int e = 0; e < 4; ++e) {
        pinMode(board::ENC_A[e], INPUT); pinMode(board::ENC_B[e], INPUT);
        attachInterruptArg(board::ENC_A[e], encoderEdge, reinterpret_cast<void*>(intptr_t(e)), CHANGE);
        attachInterruptArg(board::ENC_B[e], encoderEdge, reinterpret_cast<void*>(intptr_t(e)), CHANGE);
    }
    Serial1.begin(31250, SERIAL_8N1, board::MIDI_RX, -1);
    usb_device::begin();
    ble_midi::begin("FM1 Synth", midiIn);

    audio::begin([](float* left, float* right, int n) {
        static int32_t mix[kBlock];
        memset(mix, 0, sizeof mix);
        Guard g;
        sequencer.advance(n, soundNote);
        engine.render(mix);
        effects->process(mix, volume * .35f, left, right, n);
    });
    xTaskCreatePinnedToCore(inputTask, "input", 6144, nullptr, 10, nullptr, 0);
}

void loop() {
    housekeeping();
    static int shown = -1;
    if (sequencer.playing() && sequencer.position() != shown) { shown = sequencer.position(); redraw = true; }
    if (redraw) { redraw = false; draw(); }
    delay(20);
}
