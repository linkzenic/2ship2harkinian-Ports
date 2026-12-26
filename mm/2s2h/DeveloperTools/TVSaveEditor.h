#pragma once

#include <cstdint>
#include <functional>
#include <utility>
#include <string>
#include <vector>

namespace TVSave {
// Values and short-lived game-thread callbacks. No game pointers enter UIKit.
struct Field {
    std::string group, name, value, help;
    std::vector<std::pair<int, std::string>> choices;
    int selection = 0;
    int current = 0, low = 0, high = 0, units = 1;
    std::function<void(int)> write;
    std::function<void(const std::string&)> rename;
    std::function<std::string(int)> display;
    bool toggle=false, movingClock=false;
    int medium=10, large=100;
};
struct Session {
    uintptr_t play, player;
    int file, scene, form;
    bool operator==(const Session&) const = default;
};
bool Loaded();
Session CurrentSession();
std::vector<std::string> Categories();
std::vector<Field> Fields(const std::string& category);
} // namespace TVSave
