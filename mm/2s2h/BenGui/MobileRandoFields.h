#pragma once
#include "MobileSettingsFields.h"
#include "2s2h/ShipInit.hpp"
#include <algorithm>
#include <map>

// Data only: constructing a page must not change the seed, tracker layout or CVars.
struct MobileRandoPage {
    std::string section;
    std::vector<MobileSettingField> rows;
    MobileSettingField& field(std::string name, std::string help = {}) {
        return rows.emplace_back(MobileSettingField{ std::move(name), std::move(help), section });
    }
    static void persist(const char* key) {
        ShipInit::Init(key);
        Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
    }
    MobileSettingField& toggle(std::string name, const char* key, int def = 0, std::string help = {}) {
        auto& f = field(name, help);
        f.toggle = true;
        f.selected = CVarGetInteger(key, def) != 0;
        f.write = [key](int v) {
            CVarSetInteger(key, v);
            persist(key);
        };
        return f;
    }
    template <class Options>
    MobileSettingField& choice(std::string name, const char* key, const Options& opts, int def = 0) {
        auto& f = field(name);
        std::map<int, std::string> sorted(opts.begin(), opts.end());
        std::vector<int> ids;
        for (auto& [id, label] : sorted) {
            if (id == CVarGetInteger(key, def))
                f.selected = ids.size();
            ids.push_back(id);
            f.choices.push_back(label);
        }
        f.write = [key, ids](int i) {
            CVarSetInteger(key, ids.at(i));
            persist(key);
        };
        return f;
    }
    MobileSettingField& number(std::string name, const char* key, int lo, int hi, int def) {
        auto& f = field(name);
        f.minimum = lo;
        f.maximum = hi;
        f.number = CVarGetInteger(key, def);
        f.value = std::to_string(int(f.number));
        f.setNumber = [key](double v) {
            CVarSetInteger(key, int(v));
            persist(key);
        };
        return f;
    }
    void decimal(std::string name, const char* key, float lo, float hi, float def,
                 std::function<void(float)> apply = {}) {
        auto& f = field(name);
        f.number = CVarGetFloat(key, def);
        f.minimum = lo;
        f.maximum = hi;
        f.step = .1;
        char buf[24];
        snprintf(buf, sizeof(buf), "%.1f", f.number);
        f.value = buf;
        f.setNumber = [key, apply](double v) {
            CVarSetFloat(key, v);
            persist(key);
            if (apply)
                apply(v);
        };
    }
    void buttons(const char* key, int fallback) {
        for (auto& [label, mask] : UIWidgets::buttonMap) {
            auto& f = field(label);
            f.toggle = true;
            f.selected = (CVarGetInteger(key, fallback) & mask) != 0;
            f.write = [key, fallback, bit = mask](int on) {
                int v = CVarGetInteger(key, fallback);
                CVarSetInteger(key, on ? v | bit : v & ~bit);
                persist(key);
            };
        }
    }
    MobileSettingField& go(std::string name, std::string to) {
        auto& f = field(name);
        f.destination = to;
        return f;
    }
    MobileSettingField& action(std::string name, std::string label, std::function<void()> run, bool confirm = false) {
        auto& f = field(name);
        f.actionLabel = label;
        f.run = std::move(run);
        f.confirm = confirm;
        return f;
    }
};
std::vector<MobileSettingField> MobileItemTrackerFields(const std::string& group);
std::vector<MobileSettingField> MobileCheckTrackerFields();
