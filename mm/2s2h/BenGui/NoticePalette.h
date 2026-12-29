#pragma once

namespace NoticePalette {
struct Color4 {
    float r, g, b, a;
};

struct Colors {
    Color4 top;
    Color4 bottom;
    Color4 accent;
};

constexpr Colors DefaultPurple() {
    return {
        { 0.125f, 0.063f, 0.18f, 1.0f },
        { 0.30f, 0.133f, 0.43f, 1.0f },
        { 0.45f, 0.24f, 0.61f, 1.0f },
    };
}

constexpr Colors FromClassicAccent(float r, float g, float b) {
    return {
        { 0.025f + 0.25f * r, 0.025f + 0.25f * g, 0.025f + 0.25f * b, 1.0f },
        { 0.045f + 0.63f * r, 0.045f + 0.63f * g, 0.045f + 0.63f * b, 1.0f },
        { r, g, b, 1.0f },
    };
}

constexpr Colors Resolve(bool followClassic, bool validTheme, float r, float g, float b) {
    if (!followClassic || !validTheme) {
        return DefaultPurple();
    }
    return FromClassicAccent(r, g, b);
}
} // namespace NoticePalette
