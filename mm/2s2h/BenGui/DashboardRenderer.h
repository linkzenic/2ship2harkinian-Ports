#pragma once
#ifdef __ANDROID__
#include <array>
#include <cstdint>
#include <memory>
namespace DashboardRenderer {
// Detailed artwork stays at 4x; alpha layers are bounded and fitted at 2x.
constexpr int Scale=4, Width=320*Scale, Height=240*Scale;
constexpr int LayerWidth=640, LayerHeight=480;
// Vulkan produces staging buffers; only the presentation thread waits on their fences.
struct Staging {
    virtual ~Staging() = default;
    virtual bool wait() = 0;
    const uint8_t* pixels = nullptr;
    bool bgra = false;
};
struct Frame {
    enum Layer { Hud, Map, Doll, Clock, Book, Count };
    std::array<unsigned, Count> textures{};
    std::shared_ptr<Staging> staging;
    int page, session, paperKey;
    unsigned paperTexture=0;
    bool dungeon;
    const uint16_t* paper;
};
bool Submit(const Frame& frame);
int Latest(int& page, int& session);
void Reset();
}
#endif
