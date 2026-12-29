#pragma once
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

struct TVRandoNavigation {
    struct Tab { std::string name; std::vector<std::string> sources; bool listSources; };
    static const std::vector<Tab>& tabs() {
        static const std::vector<Tab> all{
            {"Play & Seed", {"General"}, false},
            {"World & Logic", {"Logic/Conditions"}, false},
            {"Shuffles & Hints", {"Check Pool", "Hints"}, false},
            {"Pools & Filters", {"Item Pool", "Starting Items", "Check Exclusions"}, true},
            {"Trackers & Tools", {"Item Tracker", "Check Tracker"}, true},
        };
        return all;
    }
    std::vector<std::pair<std::string,std::string>> path;
    int select(const std::string& current, int direction) {
        const auto& all=tabs();
        const int n=static_cast<int>(all.size());
        auto it=std::find_if(all.begin(),all.end(),[&](const Tab& tab){return tab.name==current;});
        int index=it==all.end()?0:static_cast<int>(it-all.begin());
        if (direction) path.clear();
        return (index+n+direction)%n;
    }
    bool back() {
        if (path.empty()) return false;
        path.pop_back();
        return true;
    }
};
