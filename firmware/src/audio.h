#pragma once
#include <functional>
namespace audio {
// Starts I2S and the render task on core 1. `render` fills n stereo frames of -1..1 floats.
void begin(std::function<void(float* left, float* right, int n)> render);
float load();  // share of the time budget the last blocks took, 0..1
}
