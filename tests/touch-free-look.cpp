#include "../mm/2s2h/Enhancements/Camera/TouchFreeLook.h"
#include <cassert>

int main() {
    TouchFreeLook::Input input;
    assert(!input.Move(1, 0)); // Default mode leaves the stick in control.
    input.BeginFrame(true);
    assert(input.Move(0.25f, -0.5f));
    assert(input.Move(0.5f, 0.25f));
    input.BeginFrame(true);
    auto delta = input.Take();
    assert(delta.x == 0.75f && delta.y == -0.25f);
    assert(input.Take().x == 0); // Holding still must not repeat the drag.
    input.Move(1, 1);
    input.BeginFrame(false);
    assert(!input.Move(1, 1));
    input.BeginFrame(true);
    assert(input.Take().x == 0); // No movement carries through a menu or mode change.
    input.Move(1, 1);
    input.BeginFrame(true);
    input.Move(1, 1);
    input.Clear();
    assert(input.Take().y == 0);
    input.BeginFrame(true);
    assert(input.Take().y == 0); // Cancellation drops queued and unconsumed motion.
}
