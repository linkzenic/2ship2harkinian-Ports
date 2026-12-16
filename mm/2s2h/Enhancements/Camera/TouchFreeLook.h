#pragma once

#include <mutex>

namespace TouchFreeLook {
constexpr const char* Mode = "gSettings.TouchControls.FreeLookMode";
struct Delta {
    float x = 0, y = 0;
};

// UIKit/Android can deliver several moves (or none) between game updates.
// Keep physical stick state separate; swipe distance is never a held axis.
class Input {
  public:
    bool Move(float dx, float dy) {
        std::lock_guard lock(mutex);
        if (!enabled) return false;
        pending.x += dx;
        pending.y += dy;
        return true;
    }
    void BeginFrame(bool allow) {
        std::lock_guard lock(mutex);
        frame = allow ? pending : Delta{};
        pending = {};
        enabled = allow;
    }
    Delta Take() {
        std::lock_guard lock(mutex);
        Delta result = frame;
        frame = {};
        return result;
    }
    void Clear() {
        std::lock_guard lock(mutex);
        pending = frame = {};
    }
  private:
    std::mutex mutex;
    bool enabled = false;
    Delta pending, frame;
};
inline Input input;
bool CameraEligible();
}
