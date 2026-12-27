
#ifndef PRESET_MANAGER_H
#define PRESET_MANAGER_H

#include <string>
#include <vector>

bool PresetManager_HandleFileDropped(const std::string& filePath);
void PresetManager_Draw();

std::vector<std::string> PresetManager_GetPresetNames();
bool PresetManager_ApplyPresetByName(const std::string& name);
std::string PresetManager_Categories(const std::string& name);
std::string PresetManager_Folder();
std::string PresetManager_CreateNew(const std::string& name);
void PresetManager_RefreshPresets();

#endif // PRESET_MANAGER_H
