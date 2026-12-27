// Shared presentation conventions from the Ship mobile settings presenter.
namespace MobileSkin {
static constexpr ImU32 white = IM_COL32_WHITE, paper = IM_COL32(237, 231, 250, 255),
                       muted = IM_COL32(205, 193, 226, 255);
struct Palette {
    ImVec4 top, bottom, accent;
};
class MobileDialog {
    ImFont* font;
    float previousScale;
    Palette palette;

  public:
    explicit MobileDialog(ImFont* preferred, Palette colors, bool settings = true)
        : font(preferred ? preferred : ImGui::GetFont()), previousScale(font->Scale), palette(colors) {
        const ImVec2 area = ImGui::GetMainViewport()->WorkSize;
        const float unit = std::clamp(std::min(area.x, area.y) / 32.0f *
                                          (settings ? std::clamp(ImGui::GetIO().FontGlobalScale, 0.75f, 1.35f) : 1.0f),
                                      16.0f, 48.0f);
        font->Scale = unit / (font->FontSize * ImGui::GetIO().FontGlobalScale);
        ImGui::PushFont(font);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(unit, unit * 0.8f));
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(unit * 0.5f, unit * 0.4f));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(unit * 0.6f, unit * 0.75f));
        // Keep confirmation dialogs opaque even when the settings panel is transparent.
        if (!settings)
            palette.top.w = palette.bottom.w = 1.f;
        ImGui::PushStyleColor(ImGuiCol_PopupBg, palette.top);
        ImGui::PushStyleColor(ImGuiCol_TitleBg, palette.top);
        ImGui::PushStyleColor(ImGuiCol_TitleBgActive, palette.top);
        ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(234, 244, 255, 255));
        ImGui::PushStyleColor(ImGuiCol_Border, IM_COL32(255, 255, 255, 204));
        ImGui::PushStyleColor(ImGuiCol_Button, palette.accent);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImLerp(palette.accent, ImVec4(1, 1, 1, 1), .12f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(palette.bottom.x, palette.bottom.y, palette.bottom.z, 1.f));
        ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(palette.top.x, palette.top.y, palette.top.z, .75f));
        ImGui::PushStyleColor(ImGuiCol_PlotHistogram, palette.accent);
        ImGui::PushStyleColor(ImGuiCol_ChildBg, IM_COL32(0, 0, 0, 0));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, unit * 0.65f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, std::max(1.0f, unit * 0.075f));
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, unit * 0.45f);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, std::max(1.0f, unit * 0.045f));
        if (settings)
            return;
        float width = std::min(area.x * 0.9f, unit * 30);
        ImGui::SetNextWindowSizeConstraints(ImVec2(width, 0), ImVec2(width, area.y * 0.88f));
    }
    // Paint only the interior below the native title, leaving the rounded trim intact.
    void drawBackdrop() const {
        auto* window = ImGui::GetCurrentWindow();
        auto* draw = window->DrawList;
        const float inset = window->WindowBorderSize;
        const ImVec2 top(window->Pos.x + inset, window->Pos.y + window->TitleBarHeight);
        const ImVec2 bottom(window->Pos.x + window->Size.x - inset, window->Pos.y + window->Size.y - inset);
        if (palette.top.w == 0.f || bottom.y <= top.y)
            return;
        draw->PushClipRectFullScreen();
        const int start = draw->VtxBuffer.Size;
        draw->AddRectFilled(top, bottom, ImGui::GetColorU32(ImGuiCol_PopupBg), window->WindowRounding - inset,
                            window->TitleBarHeight > 0 ? ImDrawFlags_RoundCornersBottom : ImDrawFlags_RoundCornersAll);
        ImGui::ShadeVertsLinearColorGradientKeepAlpha(draw, start, draw->VtxBuffer.Size, top, ImVec2(top.x, bottom.y),
                                                      ImGui::GetColorU32(palette.top),
                                                      ImGui::GetColorU32(palette.bottom));
        draw->PopClipRect();
    }

    ~MobileDialog() {
        font->Scale = previousScale;
        ImGui::PopFont();
        ImGui::PopStyleVar(7);
        ImGui::PopStyleColor(11);
    }
};
static void label(const std::string& text, ImVec2 pos, float width, float size, ImU32 color, bool center = false) {
    auto font = ImGui::GetFont();
    float length = font->CalcTextSizeA(size, FLT_MAX, 0, text.c_str()).x;
    if (length > width && length > 0)
        size *= width / length;
    if (center)
        pos.x += (width - std::min(width, length)) * .5f;
    pos.y -= size * .5f;
    ImGui::GetWindowDrawList()->AddText(font, size, pos, color, text.c_str());
}

static bool cell(const char* id, ImVec2 size, bool selected, bool subtle = false, bool nav = false,
                 bool isTab = false) {
    ImGui::PushID(id);
    auto p = ImGui::GetCursorScreenPos();
    bool pressed = ImGui::InvisibleButton("##cell", size, nav ? ImGuiButtonFlags_EnableNav : ImGuiButtonFlags_None);
    // A swipe that starts on a row scrolls its pane; releasing it must never flip a switch.
    if (ImGui::IsItemActive() && ImGui::IsMouseDragging(0) && ImGui::GetScrollMaxY() > 0 &&
        std::abs(ImGui::GetMouseDragDelta().y) > ImGui::GetFontSize() * .35f) {
        ImGui::ClearActiveID();
        pressed = false;
    }
    bool focus = nav && ImGui::IsItemFocused() && ImGui::GetIO().NavVisible;
    // SDL retains the last fingertip position after release. It isn't a hovering pointer.
    const bool hovered = ImGui::IsItemHovered() &&
                         (!isTab || ImGui::GetIO().MouseSource != ImGuiMouseSource_TouchScreen ||
                          ImGui::IsMouseDown(ImGuiMouseButton_Left));
    auto dl = ImGui::GetWindowDrawList();
    float rounding = ImGui::GetFontSize() * .25f;
    ImVec2 end(p.x + size.x, p.y + size.y);
    dl->AddRectFilled(p, end,
                      IM_COL32(255, 255, 255,
                               selected                 ? 39
                               : hovered                ? 24
                               : subtle                 ? 0
                                                        : 8),
                      rounding);
    if (selected || focus)
        dl->AddRect(p, end, white, rounding, 0, focus ? 3 : 1.6f);
    ImGui::PopID();
    return pressed;
}

static void pill(ImVec2 p, float u, bool on) {
    auto* dl = ImGui::GetWindowDrawList();
    float half = u * 2.35f, h = u * 1.25f;
    dl->AddRect(p, { p.x + half * 2, p.y + h }, IM_COL32(220, 235, 255, 90), u * .23f);
    float x = p.x + (on ? half : 0);
    dl->AddRectFilled({ x + 2, p.y + 2 }, { x + half - 2, p.y + h - 2 },
                      on ? ImGui::GetColorU32(ImGuiCol_Button) : IM_COL32(220, 235, 255, 48), u * .18f);
    label("OFF", { p.x, p.y + h / 2 }, half, u * .68f, on ? IM_COL32(220, 235, 255, 120) : white, true);
    label("ON", { p.x + half, p.y + h / 2 }, half, u * .68f, on ? white : IM_COL32(220, 235, 255, 120), true);
}

} // namespace MobileSkin
