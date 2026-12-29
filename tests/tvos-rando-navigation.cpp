#include "../mm/2s2h/BenGui/TVRandoNavigation.h"
#include <cassert>
#include <set>

int main() {
    TVRandoNavigation n;
    const auto& tabs=n.tabs();
    assert(tabs.size()==5);
    std::set<std::string> pages;
    for (const auto& tab:tabs)
        for (const auto& source:tab.sources) assert(pages.insert(source).second);
    assert(pages.size()==9);
    assert(n.select("",0)==0 && n.select(tabs.front().name,-1)==4);
    assert(tabs.back().listSources);
    assert((tabs.back().sources==std::vector<std::string>{"Item Tracker","Check Tracker"}));
    for (const auto& source:tabs.back().sources) {
        n.path.emplace_back(source,"");
        n.path.emplace_back(source,"child");
        assert(n.select(tabs.back().name,0)==4 && n.path.size()==2);
        assert(n.back() && n.path.back().first==source);
        assert(n.back() && !n.back());
        n.path.emplace_back(source,"");
        assert(n.select(tabs.back().name,1)==0 && n.path.empty());
    }
}
