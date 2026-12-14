#pragma once

#include <string_view>
#include <utility>

namespace MobileInputRules {
enum class Orientation { Normal, Inverted, Landscape, LandscapeFlipped };

constexpr std::pair<float, float> OrientGyro(float x, float y, Orientation orientation) {
    switch (orientation) {
        case Orientation::Inverted: return {-x, -y};
        case Orientation::Landscape: return {-y, x};
        case Orientation::LandscapeFlipped: return {y, -x};
        default: return {x, y};
    }
}

template <class Sources>
const typename Sources::value_type* ResolveGyro(const Sources& sources, std::string_view key,
                                             int pickedInstance, bool ambiguous) {
    const typename Sources::value_type* match = nullptr;
    int count = 0;
    for (const auto& source : sources) {
        if (source.key != key) continue;
        if (source.instance == pickedInstance) return &source;
        match = &source;
        ++count;
    }
    return count == 1 && !ambiguous ? match : nullptr;
}
}
