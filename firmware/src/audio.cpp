#include "audio.h"
#include <Arduino.h>
#include <driver/i2s.h>
#include "board.h"
#include "fm_engine.hpp"
#include "usb_device.h"

namespace {
constexpr i2s_port_t kPort = I2S_NUM_0;
std::function<void(float*, float*, int)> renderer;
volatile float cpuLoad = 0;

void task(void*) {
    static float left[fm1::kBlock], right[fm1::kBlock];
    static int32_t frames[2 * fm1::kBlock];
    static int16_t usb[2 * fm1::kBlock];
    constexpr float budgetUs = 1e6f * fm1::kBlock / fm1::kSampleRate;
    for (;;) {
        const uint32_t t0 = micros();
        renderer(left, right, fm1::kBlock);
        for (int i = 0; i < fm1::kBlock; ++i) {
            frames[2 * i] = int32_t(left[i] * 8388607.f) << 8;  // 24 bits, left-justified in the 32-bit slot
            frames[2 * i + 1] = int32_t(right[i] * 8388607.f) << 8;
            usb[2 * i] = int16_t(left[i] * 32767.f);
            usb[2 * i + 1] = int16_t(right[i] * 32767.f);
        }
        usb_device::pushAudio(usb, fm1::kBlock);
        cpuLoad += .02f * ((micros() - t0) / budgetUs - cpuLoad);
        size_t written;
        i2s_write(kPort, frames, sizeof frames, &written, portMAX_DELAY);
    }
}
}  // namespace

void audio::begin(std::function<void(float*, float*, int)> render) {
    renderer = std::move(render);
    i2s_config_t c = {};
    c.mode = i2s_mode_t(I2S_MODE_MASTER | I2S_MODE_TX);
    c.sample_rate = fm1::kSampleRate;
    c.bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT;
    c.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
    c.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    c.intr_alloc_flags = ESP_INTR_FLAG_LEVEL2;
    c.dma_buf_count = 6;  // 6 x 32 frames: 4 ms
    c.dma_buf_len = fm1::kBlock;
    c.tx_desc_auto_clear = true;
    c.mclk_multiple = I2S_MCLK_MULTIPLE_256;  // 12.288 MHz for the DAC
    ESP_ERROR_CHECK(i2s_driver_install(kPort, &c, 0, nullptr));
    const i2s_pin_config_t pins = {board::I2S_MCLK, board::I2S_BCLK, board::I2S_LRCK, board::I2S_DOUT, I2S_PIN_NO_CHANGE};
    ESP_ERROR_CHECK(i2s_set_pin(kPort, &pins));
    xTaskCreatePinnedToCore(task, "audio", 8192, nullptr, configMAX_PRIORITIES - 3, nullptr, 1);
}
float audio::load() { return cpuLoad; }
