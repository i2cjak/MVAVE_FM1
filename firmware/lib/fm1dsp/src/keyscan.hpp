// Scanner for the 7 x 6 key matrix behind one 74HC595 (columns, active low) and one 74HC165 (rows, pulled up).
// Both chips share one LATCH line: its rising edge puts the byte shifted last on the columns and, in the same moment,
// freezes the rows as they were. So the byte read in transfer n shows the column sent in transfer n - 2.
#pragma once
#include <cstdint>

namespace fm1 {

class KeyScanner {
public:
    static constexpr int kColumns = 7, kRows = 6, kKeys = kColumns * kRows;
    static constexpr int kDebounceScans = 5;  // full scans a key is ignored for after it changed (5 ms at 1 kHz)
    // Key numbers are column x 6 + row: 0..26 the piano keys, 27..36 the ten buttons, 37..40 the encoder switches.
    static constexpr int kFirstButton = 27, kFirstEncoder = 37, kUsed = 41;

    void setFastCharge(bool on) { fast_ = on; }
    bool phonesPlugged() const { return phones_; }
    bool charging() const { return charging_; }
    bool down(int key) const { return state_ >> key & 1; }

    uint8_t nextTx() {  // the byte to send in the coming transfer, MSB first
        tx_ = tx_ + 1 >= kColumns ? 0 : tx_ + 1;
        return uint8_t((fast_ ? 0x80 : 0) | (~(1u << tx_) & 0x7F));
    }
    // The byte read back in that transfer. Calls event(key, pressed) for each change.
    template <class F> void received(uint8_t rx, F&& event) {
        const int column = older_; older_ = old_; old_ = tx_;
        if (column < 0) return;
        phones_ = rx & 0x40; charging_ = !(rx & 0x80);
        for (int row = 0; row < kRows; ++row) {
            const int key = column * kRows + row;
            const bool now = !(rx >> row & 1);
            if (wait_[key]) { --wait_[key]; continue; }
            if (now != down(key)) { state_ ^= 1ull << key; wait_[key] = kDebounceScans; if (key < kUsed) event(key, now); }
        }
    }

private:
    int tx_ = -1, old_ = -1, older_ = -1;
    uint64_t state_ = 0;
    uint8_t wait_[kKeys] = {};
    bool fast_ = false, phones_ = false, charging_ = false;
};

}  // namespace fm1
