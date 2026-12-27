#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace MobileGyro {
bool Read(uint8_t port, float& pitch, float& yaw);
// Returns true when the legacy mapping controls should be hidden.
bool Draw(uint8_t port);
struct Picker {
    bool enabled, calibrationAvailable;
    std::string current, calibrationKey;
    int selected=-1;
    std::vector<std::string> labels;
    std::function<void(int)> choose;
};
Picker Options(uint8_t port);
void SetEnabled(uint8_t port,bool enabled);
void Recalibrate(uint8_t port);
}
