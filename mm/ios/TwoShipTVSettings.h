#pragma once

#include <functional>
#include <string>
#include <vector>

namespace TVSettings {
struct Row {
    std::string name, value, help, group;
    int toggle = -1;
    struct Pair {
        std::string first = "OFF", second = "ON";
        bool operator==(const Pair&) const = default;
    };
    bool disabled = false;
    Pair labels;
    struct Range {
        std::string low, high;
        double fraction = 0;
        bool operator==(const Range&) const = default;
    } range;
    bool operator==(const Row&) const = default;
};
// A group of editable rows shown in the detail column. These callbacks
// are consumed synchronously on the game thread, never by UIKit.
struct Option {
    std::string name;
    int selected;
    std::vector<std::string> values;
    std::function<void(int)> set;
};
std::vector<Option> ControllerHudOptions();

struct Screen {
    std::vector<std::string> tabs, subTabs;
    int subTab = 0;
    std::vector<Row> rows;
    std::vector<std::string> choices;
    std::vector<Row> details;
    int tab = 0, row = 0, choice = 0;
    bool editing = false;
    bool savePage = false;
    bool inGroup = false;
    int applied = -1;
    bool operator==(const Screen&) const = default;
};
// Immutable snapshots only. The UIKit main queue must never touch game memory or CVars.
void BeginNameEntry(const std::string& text, const std::string& setting = {});
bool PollNameEntry(std::string& text, bool& accepted);
void CancelNameEntry();
void Present(const Screen& screen);
void Hide();
}
