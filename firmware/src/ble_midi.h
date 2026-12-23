#pragma once
#include <cstdint>
#include <functional>
namespace ble_midi {
void begin(const char* name, std::function<void(uint8_t status, uint8_t d1, uint8_t d2)> onMessage);  // called from the BLE task
void send(uint8_t status, uint8_t d1, uint8_t d2);
bool connected();
}
