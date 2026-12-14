#include "../mm/2s2h/BenGui/MobileInputRules.h"

#include <array>
#include <cassert>

using namespace MobileInputRules;

int main() {
    static_assert(OrientGyro(2, 5, Orientation::Landscape) == std::pair{-5.0f, 2.0f});
    static_assert(OrientGyro(2, 5, Orientation::LandscapeFlipped) == std::pair{5.0f, -2.0f});
    static_assert(OrientGyro(2, 5, Orientation::Inverted) == std::pair{-2.0f, -5.0f});
    struct Source { int instance; std::string_view key; };
    const std::array sources{Source{7, "dualshock"}, Source{19, "dualshock"}, Source{44, "dual-sense"}};
    assert(ResolveGyro(sources, "dualshock", 19, true) == &sources[1]);
    assert(ResolveGyro(sources, "dualshock", -1, true) == nullptr);
    assert(ResolveGyro(sources, "dualshock", -1, false) == nullptr);
    assert(ResolveGyro(sources, "dual-sense", -1, false) == &sources[2]);
    assert(ResolveGyro(sources, "missing", 44, false) == nullptr);
    const std::array oneLeft{sources[0]};
    assert(ResolveGyro(oneLeft, "dualshock", 19, true) == nullptr);
}
