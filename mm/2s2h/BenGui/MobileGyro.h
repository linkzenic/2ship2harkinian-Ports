#pragma once

#include <cstdint>

namespace MobileGyro {
bool Read(uint8_t port, float& pitch, float& yaw);
// Returns true when the legacy mapping controls should be hidden.
bool Draw(uint8_t port);
}
