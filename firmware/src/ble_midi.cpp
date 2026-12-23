#include "ble_midi.h"
#include <Arduino.h>
#include <BLE2902.h>
#include <BLEDevice.h>
#include <BLESecurity.h>
#include "midi.hpp"

namespace {
// the MIDI-over-BLE service of the MIDI Association's specification
constexpr char kService[] = "03B80E5A-EDE8-4B33-A751-6CE34EC4C700", kIo[] = "7772E5DB-3868-4112-A1A9-F2669D106BF3";
std::function<void(uint8_t, uint8_t, uint8_t)> handler;
BLECharacteristic* io = nullptr;
volatile bool linked = false;
fm1::MidiParser parser;

struct ServerEvents : BLEServerCallbacks {
    void onConnect(BLEServer*) override { linked = true; parser.reset(); }
    void onDisconnect(BLEServer*) override { linked = false; BLEDevice::startAdvertising(); }
};
struct IoEvents : BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic* c) override {
        const std::string v = c->getValue();
        fm1::MidiMessage m;
        // header byte, then messages, each status led by a timestamp byte (bit 7 set, directly before a byte with bit 7 set)
        for (size_t i = 1; i < v.size(); ++i) {
            const uint8_t b = v[i];
            const bool timestamp = (b & 0x80) && !stamped_;
            stamped_ = timestamp;
            if (!timestamp && parser.feed(b, m)) handler(m.status, m.d1, m.d2);
        }
        stamped_ = false;
    }
    bool stamped_ = false;
};
}  // namespace

void ble_midi::begin(const char* name, std::function<void(uint8_t, uint8_t, uint8_t)> onMessage) {
    handler = std::move(onMessage);
    BLEDevice::init(name);
    BLEDevice::setMTU(185);
    auto* server = BLEDevice::createServer();
    server->setCallbacks(new ServerEvents);
    auto* service = server->createService(kService);
    io = service->createCharacteristic(kIo, BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY | BLECharacteristic::PROPERTY_WRITE_NR);
    io->setAccessPermissions(ESP_GATT_PERM_READ_ENCRYPTED | ESP_GATT_PERM_WRITE_ENCRYPTED);  // hosts expect to bond
    io->addDescriptor(new BLE2902);
    io->setCallbacks(new IoEvents);
    service->start();
    BLESecurity security;
    security.setAuthenticationMode(ESP_LE_AUTH_REQ_SC_BOND);
    security.setCapability(ESP_IO_CAP_NONE);
    security.setInitEncryptionKey(ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK);
    auto* adv = BLEDevice::getAdvertising();
    adv->addServiceUUID(kService);
    adv->setScanResponse(true);
    BLEDevice::startAdvertising();
}

void ble_midi::send(uint8_t status, uint8_t d1, uint8_t d2) {
    if (!linked) return;
    const uint32_t t = millis();
    const uint8_t hi = status & 0xF0;
    uint8_t p[5] = {uint8_t(0x80 | (t >> 7 & 0x3F)), uint8_t(0x80 | (t & 0x7F)), status, d1, d2};
    io->setValue(p, status >= 0xF8 ? 3 : (hi == 0xC0 || hi == 0xD0) ? 4 : 5);
    io->notify();
}
bool ble_midi::connected() { return linked; }
