#include "mm/2s2h/BenGui/NoticePalette.h"
#include <cassert>
#include <cmath>

static bool near(float a, float b) {
    return std::fabs(a - b) < 1e-5f;
}

int main() {
    const auto def = NoticePalette::DefaultPurple();
    const auto off = NoticePalette::Resolve(false, true, 0.8f, 0.1f, 0.1f);
    assert(near(off.top.r, def.top.r) && near(off.bottom.b, def.bottom.b) && near(off.accent.r, def.accent.r));

    const auto invalid = NoticePalette::Resolve(true, false, 0.8f, 0.1f, 0.1f);
    assert(near(invalid.top.r, def.top.r) && near(invalid.bottom.b, def.bottom.b));

    const auto red = NoticePalette::Resolve(true, true, 0.8f, 0.1f, 0.2f);
    assert(near(red.top.r, 0.025f + 0.25f * 0.8f));
    assert(near(red.bottom.r, 0.045f + 0.63f * 0.8f));
    assert(near(red.accent.r, 0.8f) && near(red.accent.g, 0.1f) && near(red.accent.b, 0.2f));
    assert(near(red.top.a, 1.0f) && near(red.bottom.a, 1.0f) && near(red.accent.a, 1.0f));
    return 0;
}
