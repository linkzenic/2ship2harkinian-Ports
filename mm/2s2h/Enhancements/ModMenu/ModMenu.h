#pragma once

#include <libultraship/libultraship.h>

#ifdef __cplusplus
void ModMenu_LoadArchives();
#if defined(__TVOS__) || defined(__ANDROID__) || defined(__IOS__)
enum class TVPackAction { Enable, Earlier, Later, Disable };
std::vector<std::string>& GetModFiles(bool enabled);
bool TVChangeMod(const std::string& name, TVPackAction action);
bool ModMenuEditingPacks();
#endif

class ModMenuWindow : public Ship::GuiWindow {
  public:
    using GuiWindow::GuiWindow;

    void InitElement() override;
    void DrawElement() override;
    void UpdateElement() override{};
};
#endif
