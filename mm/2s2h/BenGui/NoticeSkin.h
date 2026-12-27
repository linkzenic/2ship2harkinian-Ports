#pragma once
#include <imgui.h>
#include <imgui_internal.h>
#include <algorithm>

namespace NoticeSkin {
inline const ImVec4 top{.125f,.063f,.18f,1}, bottom{.30f,.133f,.43f,1}, trim{1,1,1,.8f};
inline void backdrop(float opacity) {
    auto* w = ImGui::GetCurrentWindow();
    auto* dl = w->DrawList;
    auto p = w->Pos;
    ImVec2 end{p.x+w->Size.x,p.y+w->Size.y};
    p.y += w->TitleBarHeight; // Do not paint over a modal’s title or close control.
    if (w->Size.x <= 2 || w->Size.y <= 2) return;
    dl->PushClipRectFullScreen();
    const int start = dl->VtxBuffer.Size;
    auto color = [opacity](ImVec4 c) { c.w *= opacity; return ImGui::GetColorU32(c); };
    dl->AddRectFilled(p,end,color(top),w->WindowRounding);
    ImGui::ShadeVertsLinearColorGradientKeepAlpha(dl,start,dl->VtxBuffer.Size,p,{p.x,end.y},color(top),color(bottom));
    dl->AddRect(p,end,color(trim),w->WindowRounding,0,1.5f);
    dl->PopClipRect();
}
}
