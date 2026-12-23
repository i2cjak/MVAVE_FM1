// MIDI uses TinyUSB's own class driver. The Arduino core's TinyUSB is built without an audio class, so the small part
// a 48 kHz stereo source needs (one alternate setting, one isochronous IN endpoint) is a TinyUSB application driver here.
#include "usb_device.h"
#include <Arduino.h>
#include <USB.h>
#include <atomic>
#include "esp32-hal-tinyusb.h"
#include "device/usbd_pvt.h"

namespace {
constexpr int kFrameBytes = 4, kNominal = 48, kMaxPacket = (kNominal + 1) * kFrameBytes, kAudioDescLen = 99;
constexpr uint32_t kRing = 1024;  // frames, a power of two
int16_t ring[kRing * 2];
std::atomic<uint32_t> head{0}, tail{0};
std::atomic<bool> open_{false};
uint8_t controlItf = 0xFF, audioEp = 0, altSetting = 0;
bool armed = false;
CFG_TUSB_MEM_ALIGN uint8_t packet[kMaxPacket];
CFG_TUSB_MEM_ALIGN uint8_t rateReply[3] = {0x80, 0xBB, 0x00};  // 48000
CFG_TUSB_MEM_ALIGN uint8_t altReply[1];
tusb_desc_endpoint_t const* epDesc = nullptr;

uint16_t midiDescriptor(uint8_t* dst, uint8_t* itf) {
    const uint8_t str = tinyusb_add_string_descriptor("FM1 MIDI"), ep = tinyusb_get_free_duplex_endpoint();
    TU_VERIFY(ep != 0, 0);
    const uint8_t d[] = {TUD_MIDI_DESCRIPTOR(*itf, str, ep, uint8_t(0x80 | ep), 64)};
    *itf += 2;
    memcpy(dst, d, sizeof d);
    return sizeof d;
}

uint16_t audioDescriptor(uint8_t* dst, uint8_t* itf) {
    const uint8_t str = tinyusb_add_string_descriptor("FM1 Audio"), ep = tinyusb_get_free_in_endpoint();
    TU_VERIFY(ep != 0, 0);
    controlItf = *itf; audioEp = 0x80 | ep;
    const uint8_t c = *itf, s = c + 1;
    const uint8_t d[] = {
        8, 0x0B, c, 2, 0x01, 0x01, 0x00, str,                          // interface association: audio
        9, 0x04, c, 0, 0, 0x01, 0x01, 0x00, str,                       // audio control
        9, 0x24, 0x01, 0x00, 0x01, 30, 0, 1, s,                        //   header, UAC 1.0
        12, 0x24, 0x02, 1, 0x03, 0x06, 0, 2, 0x03, 0x00, 0, 0,         //   input terminal 1: line, stereo
        9, 0x24, 0x03, 2, 0x01, 0x01, 0, 1, 0,                         //   output terminal 2: USB stream, from 1
        9, 0x04, s, 0, 0, 0x01, 0x02, 0x00, 0,                         // streaming, alternate 0: no bandwidth
        9, 0x04, s, 1, 1, 0x01, 0x02, 0x00, 0,                         // alternate 1: running
        7, 0x24, 0x01, 2, 1, 0x01, 0x00,                               //   from terminal 2, PCM
        11, 0x24, 0x02, 0x01, 2, 2, 16, 1, 0x80, 0xBB, 0x00,           //   2 channels, 2 bytes, 16 bits, 48000 Hz
        9, 0x05, audioEp, 0x05, kMaxPacket & 0xFF, kMaxPacket >> 8, 1, 0, 0,  //   isochronous, asynchronous, every frame
        7, 0x25, 0x01, 0x00, 0, 0, 0,
    };
    static_assert(sizeof d == kAudioDescLen, "audio descriptor length");
    *itf += 2;
    memcpy(dst, d, sizeof d);
    return sizeof d;
}

// One packet per USB frame. The synth runs on its own clock, so 47, 48 or 49 frames go out, keeping the ring near a quarter full.
bool sendPacket(uint8_t rhport) {
    const uint32_t t = tail.load(std::memory_order_relaxed), fill = head.load(std::memory_order_acquire) - t;
    const uint32_t n = fill > kRing / 4 + 64 ? kNominal + 1 : fill < kRing / 4 - 64 ? kNominal - 1 : kNominal;
    if (fill < n) memset(packet, 0, n * kFrameBytes);
    else {
        for (uint32_t i = 0; i < n; ++i) memcpy(packet + i * kFrameBytes, &ring[((t + i) & (kRing - 1)) * 2], kFrameBytes);
        tail.store(t + n, std::memory_order_release);
    }
    armed = usbd_edpt_xfer(rhport, audioEp, packet, uint16_t(n * kFrameBytes));
    return armed;
}

void drvInit() {}
void drvReset(uint8_t) { open_ = false; altSetting = 0; armed = false; epDesc = nullptr; }
uint16_t drvOpen(uint8_t, tusb_desc_interface_t const* itf, uint16_t maxLen) {
    if (itf->bInterfaceNumber != controlItf || itf->bInterfaceClass != TUSB_CLASS_AUDIO) return 0;  // the MIDI function is not ours
    const uint16_t len = kAudioDescLen - 8;  // without the association descriptor
    TU_VERIFY(maxLen >= len, 0);
    for (auto p = reinterpret_cast<uint8_t const*>(itf), end = p + len; p < end; p = tu_desc_next(p))
        if (tu_desc_type(p) == TUSB_DESC_ENDPOINT) epDesc = reinterpret_cast<tusb_desc_endpoint_t const*>(p);
    return len;
}
bool drvControl(uint8_t rhport, uint8_t stage, tusb_control_request_t const* r) {
    if (stage != CONTROL_STAGE_SETUP) return true;
    if (r->bmRequestType_bit.type == TUSB_REQ_TYPE_STANDARD && r->bmRequestType_bit.recipient == TUSB_REQ_RCPT_INTERFACE && tu_u16_low(r->wIndex) == controlItf + 1) {
        if (r->bRequest == TUSB_REQ_GET_INTERFACE) { altReply[0] = altSetting; return tud_control_xfer(rhport, r, altReply, 1); }
        if (r->bRequest != TUSB_REQ_SET_INTERFACE) return false;
        const uint8_t alt = tu_u16_low(r->wValue);
        TU_VERIFY(alt <= 1 && epDesc);
        if (altSetting && !alt) { open_ = false; usbd_edpt_close(rhport, audioEp); }
        if (alt && !altSetting) {
            TU_ASSERT(usbd_edpt_open(rhport, epDesc));
            tail.store(head.load()); open_ = true; sendPacket(rhport);
        }
        altSetting = alt;
        return tud_control_status(rhport, r);
    }
    if (r->bmRequestType_bit.type == TUSB_REQ_TYPE_CLASS && r->bmRequestType_bit.recipient == TUSB_REQ_RCPT_ENDPOINT && r->bRequest == 0x81)
        return tud_control_xfer(rhport, r, rateReply, 3);  // GET_CUR sampling frequency
    return false;
}
bool drvXfer(uint8_t rhport, uint8_t ep, xfer_result_t, uint32_t) { armed = false; return ep != audioEp || !open_ || sendPacket(rhport); }

usbd_class_driver_t makeDriver() {
    usbd_class_driver_t d = {};
    d.init = drvInit; d.reset = drvReset; d.open = drvOpen; d.control_xfer_cb = drvControl; d.xfer_cb = drvXfer;
    return d;
}
}  // namespace

extern "C" usbd_class_driver_t const* usbd_app_driver_get_cb(uint8_t* count) {
    static const usbd_class_driver_t driver = makeDriver();
    *count = 1;
    return &driver;
}

void usb_device::begin() {
    tinyusb_enable_interface(USB_INTERFACE_MIDI, TUD_MIDI_DESC_LEN, midiDescriptor);
    tinyusb_enable_interface(USB_INTERFACE_CUSTOM, kAudioDescLen, audioDescriptor);
    USB.productName("FM1 Synthesizer");
    USB.manufacturerName("FM1");
    USB.begin();
}
void usb_device::pushAudio(const int16_t* stereo, int frames) {
    if (!open_) return;
    const uint32_t h = head.load(std::memory_order_relaxed);
    if (h - tail.load(std::memory_order_acquire) + frames > kRing) return;
    for (int i = 0; i < frames; ++i) memcpy(&ring[((h + i) & (kRing - 1)) * 2], stereo + 2 * i, kFrameBytes);
    head.store(h + frames, std::memory_order_release);
}
void usb_device::pollMidi(const std::function<void(uint8_t, uint8_t, uint8_t)>& onMessage) {
    uint8_t p[4];
    while (tud_midi_available() && tud_midi_packet_read(p)) {
        const uint8_t cin = p[0] & 0x0F;
        if ((cin >= 0x8 && cin <= 0xE) || cin == 0x2 || cin == 0x3 || (cin == 0xF && p[1] >= 0xF8)) onMessage(p[1], p[2], p[3]);  // SysEx packets are skipped
    }
}
void usb_device::sendMidi(uint8_t status, uint8_t d1, uint8_t d2) {
    if (!tud_midi_mounted()) return;
    const uint8_t p[4] = {uint8_t(status >= 0xF8 ? 0x0F : status >> 4), status, d1, d2};
    tud_midi_packet_write(p);
}
bool usb_device::streaming() { return open_; }
