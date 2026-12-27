#pragma once
#include <functional>
#include <string>
#include <vector>

// A platform-backed setting. Building the snapshot never writes the preference.
struct MobileSettingField {
    std::string name, help, group, value;
    std::vector<std::string> choices;
    int selected = -1;
    bool toggle = false, disabled = false, confirm = false;
    std::function<void(int)> write;
    std::function<void()> run;
    double number = 0, minimum = 0, maximum = 0, step = 1;
    std::function<void(double)> setNumber;
    std::function<void(const std::string&)> setText;
    std::string actionLabel, destination;
    std::function<void()> draw;
};
std::vector<MobileSettingField> MobileRandoFields(const std::string& page, const std::string& group);
std::vector<MobileSettingField> MobileConsoleFields();
std::vector<MobileSettingField> MobileGraphicsFields();
std::vector<MobileSettingField> MobileHookFields();
std::vector<MobileSettingField> MobileDLFields(const std::string& group);
std::vector<MobileSettingField> MobileActorFields(const std::string& group);
std::vector<MobileSettingField> MobileTimeSplitFields();
std::vector<MobileSettingField> MobileEventLogFields();
std::vector<MobileSettingField> MobileCollisionFields();
std::vector<MobileSettingField> MobileTouchFields(bool assignments);
#ifdef __ANDROID__
std::vector<MobileSettingField> MobileDualScreenFields();
#endif
