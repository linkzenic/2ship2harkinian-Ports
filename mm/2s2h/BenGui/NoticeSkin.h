#pragma once
#include "NoticePalette.h"
#include "UIWidgets.hpp"
#include <libultraship/bridge/consolevariablebridge.h>
#include <imgui.h>
#include <imgui_internal.h>
#include <algorithm>

namespace NoticeSkin {
struct Palette {
    ImVec4 top, bottom, accent;
};

inline const ImVec4 top{ .125f, .063f, .18f, 1 }, bottom{ .30f, .133f, .43f, 1 }, trim{ 1, 1, 1, .8f };

inline Palette current() {
    const bool follow = CVarGetInteger("gSettings.Menu.MobileFollowColors", 0) != 0;
    const auto theme = static_cast<UIWidgets::Colors>(CVarGetInteger("gSettings.Menu.Theme", UIWidgets::LightBlue));
    const auto found = UIWidgets::ColorValues.find(theme);
    const bool valid = found != UIWidgets::ColorValues.end();
    const auto c = valid ? found->second : ImVec4(0, 0, 0, 1);
    const auto resolved = NoticePalette::Resolve(follow, valid, c.x, c.y, c.z);
    return {
        { resolved.top.r, resolved.top.g, resolved.top.b, resolved.top.a },
        { resolved.bottom.r, resolved.bottom.g, resolved.bottom.b, resolved.bottom.a },
        { resolved.accent.r, resolved.accent.g, resolved.accent.b, resolved.accent.a },
    };
}

inline void backdrop(float opacity) {
    auto* w = ImGui::GetCurrentWindow();
    auto* dl = w->DrawList;
    auto p = w->Pos;
    ImVec2 end{ p.x + w->Size.x, p.y + w->Size.y };
    p.y += w->TitleBarHeight; // Do not paint over a modal's title or close control.
    if (w->Size.x <= 2 || w->Size.y <= 2 || opacity <= 0.f) return;
    const auto palette = current();
    dl->PushClipRectFullScreen();
    const int start = dl->VtxBuffer.Size;
    auto color = [opacity](ImVec4 c) {
        c.w *= opacity;
        return ImGui::GetColorU32(c);
    };
    dl->AddRectFilled(p, end, color(palette.top), w->WindowRounding);
    ImGui::ShadeVertsLinearColorGradientKeepAlpha(dl, start, dl->VtxBuffer.Size, p, { p.x, end.y },
                                                  color(palette.top), color(palette.bottom));
    dl->AddRect(p, end, color(trim), w->WindowRounding, 0, 1.5f);
    dl->PopClipRect();
}
} // namespace NoticeSkin
