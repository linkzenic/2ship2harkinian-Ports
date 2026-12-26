// Included inside namespace Ship on Apple TV. UIKit owns the presentation;
// evaluation, callbacks and all game state stay on the game thread.
namespace {
struct TVControl {
    TVSettings::Row row;
    std::vector<std::pair<int, std::string>> choices;
    int selection = 0;
    bool needsConfirmation = false;
    int stepMedium=10, stepLarge=100;
    bool movingClock=false;
    std::function<void(int)> apply;
    std::function<void()> action;
    std::function<void(int,TVSettings::Row&)> adjust;
    std::vector<TVSettings::Option> options;
};
#include "TVBindings.inc"
struct TVTab {
    std::string title;
    std::vector<std::pair<std::string, std::string>> sections;
};
// Map the shared settings registry to Apple TV pages, without changing Classic's order.
enum TVPage { TVGeneral, TVVideo, TVInput, TVGameplay, TVModes, TVCheats, TVSaves, TVAudio, TVMods, TVRando, TVTools, TVPageCount };
int TVTabFor(const std::string& header, const std::string& section) {
    if (header=="Rando") return TVRando;
    if (header=="Settings") {
        if (section=="Graphics" || section=="Overlay") return TVVideo;
        if (section=="Controls" || section=="Controller HUD" || section=="Input Viewer") return TVInput;
        if (section=="iCloud") return TVSaves;
        if (section=="Audio") return TVAudio;
        if (section=="Presets") return TVModes;
        if (section=="Mod Menu") return TVMods;
        return TVGeneral;
    }
    if (header=="Enhancements") {
        if (section=="Graphics" || section=="HUD Editor" || section=="Cosmetic Editor") return TVVideo;
        if (section=="Camera") return TVInput;
        if (section=="Cheats") return TVCheats;
        if (section=="Difficulty Options") return TVModes;
        if (section=="Audio Editor") return TVAudio;
        if (section=="Time Splits") return TVTools;
        return TVGameplay;
    }
    return TVTools;
}

// Use registry sections and their separator headings, not row offsets: disabled
// options, platform-specific columns and conditional enhancements can move.
std::string TVSubTab(const std::string& key,const std::string& section,const std::string& group,
                     const std::string& label) {
    if (key=="Rando") {
        if (section.ends_with(" Tracker")) return "Trackers";
        if (section=="General" || section=="Hints") return "Setup";
        if (section.starts_with("Check ")) return "Checks";
        if (section=="Item Pool" || section=="Starting Items") return "Items";
        return "Logic";
    }
    if (section=="Quick access") return "General";
    if (section=="General") {
        if (key=="Dev Tools") return "Developer";
        if (group=="Save Bridge" || group=="Apple TV File Transfer") return "Transfers";
        return "General";
    }
    if (section=="Graphics") {
        if (key=="Settings") return "Display";
        if (group=="Clock") return "HUD & Alerts";
        if (label=="Use Alternate Assets") return "Graphics Packs";
        return "Visuals";
    }
    if (section=="Overlay") return "HUD & Alerts";
    if (section=="Camera") {
        if (label.find("Gyro")!=std::string::npos) return "Gyro";
        return group=="First Person" ? "Aiming" : "Camera";
    }
    if (section=="Controls") return "Controllers";
    if (section=="Gameplay") {
        if (group=="Saving") return "Saving";
        if (group=="Time Cycle") return "Three-Day Cycle";
        if (group=="Modes") return "Game Modes";
        if (group=="Explosives") return "Items";
        if (group=="Accessibility") return "Accessibility";
        return "Quality of Life";
    }
    if (section=="Items/Songs") {
        if (group=="Masks") return "Masks";
        if (group=="Ocarina") return "Songs";
        return "Items";
    }
    if (section=="Fixes" || section=="Restorations") return "Fixes & Restorations";
    if (section=="Difficulty Options") return group=="Minigames"?"Minigames":"Difficulty";
    if (section=="Cheats") {
        if (label.starts_with("Infinite ")) return "Resources";
        if (group=="Speed Modifier" || label.starts_with("Stop Time") || label=="Easy Frame Advance") return "Time & Speed";
        return "Abilities";
    }
    if (section=="Audio") return "Volume";
    if (section=="Mod Menu") return "Graphics Packs";
    return section;
}

std::string TVName(std::string name) {
    // Strip the ImGui suffix and printf placeholder, not the human-readable units.
    name = name.substr(0, name.find("##"));
    auto pos = name.find('%');
    if (pos != std::string::npos) name.resize(pos);
    while (!name.empty() && (name.back()==' ' || name.back()==':' || name.back()=='\n')) name.pop_back();
    return name;
}

#include "TVSaveControls.inc"

struct TVNavigation {
    TVSaveNavigation save;
    int tab = 0;
    std::map<std::string,std::string> subTabs;
    std::map<std::pair<std::string,std::string>,int> positions;
    int searchRow = 0;
    int choice = 0;
    std::string editor;
    ImGuiKey held = ImGuiKey_None;
    double next = 0;
    std::string group;
    std::string letter;
    int detail = 0;
    int move() {
        static constexpr ImGuiKey keys[] = {
            ImGuiKey_GamepadDpadUp, ImGuiKey_GamepadDpadDown, ImGuiKey_GamepadDpadLeft, ImGuiKey_GamepadDpadRight,
            ImGuiKey_GamepadLStickUp, ImGuiKey_GamepadLStickDown, ImGuiKey_GamepadLStickLeft, ImGuiKey_GamepadLStickRight,
            ImGuiKey_UpArrow, ImGuiKey_DownArrow, ImGuiKey_LeftArrow, ImGuiKey_RightArrow
        };
        const double now = ImGui::GetTime();
        for (int i=0;i<IM_ARRAYSIZE(keys);++i) {
            if (!ImGui::IsKeyDown(keys[i])) continue;
            if (held == keys[i] && now < next) return -1;
            next = now + (held==keys[i] ? .14 : .42);
            held = keys[i];
            return i%4;
        }
        held = ImGuiKey_None;
        return -1;
    }
};

void TVWidgetControl(WidgetInfo& item, TVControl& c) {
    const char* key = item.cVar;
    auto commit = [&item,key]() {
        if (key && *key) {
            Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
            ShipInit::Init(key);
        }
        if (item.callback) item.callback(item);
    };
    if (item.type==WIDGET_CVAR_CHECKBOX || item.type==WIDGET_CHECKBOX) {
        auto* opt=static_cast<UIWidgets::CheckboxOptions*>(item.options.get());
        auto* ptr=item.type==WIDGET_CHECKBOX?std::get<bool*>(item.valuePointer):nullptr;
        if (!ptr && item.type==WIDGET_CHECKBOX) { c.row.disabled=true; return; }
        c.row.toggle=ptr ? *ptr : CVarGetInteger(key,opt->defaultValue)!=0;
        c.row.value=c.row.toggle?"On":"Off";
        c.choices={{0,"Off"},{1,"On"}};
        c.selection=c.row.toggle;
        c.apply=[=](int value) {
            if (ptr) *ptr=value!=0;
            else CVarSetInteger(key,value);
            commit();
        };
    } else if (item.type==WIDGET_CVAR_COMBOBOX || item.type==WIDGET_COMBOBOX) {
        auto* opt=static_cast<UIWidgets::ComboboxOptions*>(item.options.get());
        auto* ptr=item.type==WIDGET_COMBOBOX?std::get<int32_t*>(item.valuePointer):nullptr;
        if (!ptr && item.type==WIDGET_COMBOBOX) { c.row.disabled=true; return; }
        const int value=ptr?*ptr:CVarGetInteger(key,opt->defaultIndex);
        if (auto opts=std::get_if<UIWidgets::ComboMap_t>(&opt->comboVariant);opts && *opts) {
            for (auto& [id,label]:**opts) if (label && *label) c.choices.emplace_back(id,label);
            std::sort(c.choices.begin(),c.choices.end());
        } else if (auto vec=std::get_if<UIWidgets::ComboVec_t>(&opt->comboVariant);vec && *vec) {
            for (int i=0;i<(int)(*vec)->size();++i) if (auto label=(*vec)->at(i);label && *label)
                c.choices.emplace_back(i,label);
        }
        for (int i=0;i<(int)c.choices.size();++i) if (c.choices[i].first==value) c.selection=i;
        if (c.choices.empty()) { c.row.disabled=true;return; }
        c.row.value=c.choices[c.selection].second;
        c.apply=[=](int selected) {
            if (ptr) *ptr=selected;
            else CVarSetInteger(key,selected);
            commit();
        };
    } else if (item.type==WIDGET_CVAR_SLIDER_INT || item.type==WIDGET_SLIDER_INT) {
        auto* opt=static_cast<UIWidgets::IntSliderOptions*>(item.options.get());
        auto* ptr=item.type==WIDGET_SLIDER_INT?std::get<int32_t*>(item.valuePointer):nullptr;
        if (!ptr && item.type==WIDGET_SLIDER_INT) { c.row.disabled=true;return; }
        const int32_t v=ptr?*ptr:CVarGetInteger(key,opt->defaultValue);
        auto display=[=](TVSettings::Row& row, int32_t value) {
            row.value=std::to_string(value);
            row.range={std::to_string(opt->min),std::to_string(opt->max),
                       (double(value)-opt->min)/std::max(1.,double(opt->max)-opt->min)};
        };
        display(c.row,v);
        c.adjust=[=](int step,TVSettings::Row& row) {
            int32_t value=(int32_t)std::clamp<int64_t>((int64_t)v+(int64_t)step*opt->step,opt->min,opt->max);
            if (value==v) return;
            if (ptr) *ptr=value;
            else CVarSetInteger(key,value);
            commit();
            display(row,value);
        };
    } else if (item.type==WIDGET_CVAR_SLIDER_FLOAT || item.type==WIDGET_SLIDER_FLOAT) {
        auto* opt=static_cast<UIWidgets::FloatSliderOptions*>(item.options.get());
        auto* ptr=item.type==WIDGET_SLIDER_FLOAT?std::get<float*>(item.valuePointer):nullptr;
        if (!ptr && item.type==WIDGET_SLIDER_FLOAT) { c.row.disabled=true;return; }
        const float v=ptr?*ptr:CVarGetFloat(key,opt->defaultValue);
        auto format=[=](float n) {
            return opt->isPercentage?fmt::format("{:.0f}%",n*100):fmt::format("{:.2f}",n);
        };
        auto display=[=](TVSettings::Row& row,float value) {
            row.value=format(value);
            row.range={format(opt->min),format(opt->max),
                       opt->max>opt->min?(value-opt->min)/(opt->max-opt->min):0.};
        };
        display(c.row,v);
        c.adjust=[=](int step,TVSettings::Row& row) {
            float value=std::clamp(v+step*opt->step,opt->min,opt->max);
            if (value==v) return;
            if (ptr) *ptr=value;
            else CVarSetFloat(key,value);
            commit();
            display(row,value);
        };
    } else if (item.type==WIDGET_CVAR_BTN_SELECTOR) {
        auto* opt=static_cast<UIWidgets::BtnSelectorOptions*>(item.options.get());
        const int mask=CVarGetInteger(key,opt->defaultValue);
        for (const auto& [name,bit]:UIWidgets::buttonMap) {
            if (!bit) continue;
            if (mask & bit) {
                if (!c.row.value.empty()) c.row.value+=" + ";
                c.row.value+=name;
            }
            c.options.push_back({name, (mask & bit)!=0, {"Off","On"}, [=](int enabled) {
                const int current=CVarGetInteger(key,opt->defaultValue);
                CVarSetInteger(key,enabled ? current|bit : current&~bit);
                commit();
            }});
        }
        if (c.row.value.empty()) c.row.value="None";
    } else if (item.type==WIDGET_BUTTON && item.callback) {
        c.action=[&item]{item.callback(item);};
        c.row.value="Select";
    } else {
        c.row.disabled=true;
        c.row.value="Classic only";
        c.row.help="Use General → Menu Style → Classic for this editor.";
    }
}
} // namespace

void Menu::DrawTVSettings(bool opening) {
    static TVNavigation nav;
    static TVBindings input;
    if (opening) {
        input.capture={};
        input.draining=false;
    }
    const bool capturing=input.poll() || nav.save.naming;
    static std::vector<TVTab> pages;
    if (opening || pages.empty()) {
        nav.save.back();
        nav.editor.clear();
        nav.held=ImGuiKey_None;
        nav.letter.clear();
        nav.group.clear();
        std::vector<TVTab> all={{"GENERAL"},{"VIDEO"},{"INPUT"},{"GAMEPLAY"},{"MODES"},
                                {"CHEATS"},{"SAVES"},{"AUDIO"},{"MODS"},{"RANDO"},{"TOOLS"}};
        IM_ASSERT(all.size()==TVPageCount);
        for (const auto& key:menuOrder) {
            auto& tab=menuEntries.at(key);
            for (auto& name:tab.sidebarOrder) {
                if (!tab.sidebars.contains(name) || name=="Search") continue;
                // The Classic editors only register standalone windows. Don't make empty TV pages.
                if (name.ends_with(" Editor") || name=="Time Splits" || name=="Touch Controls" || name=="Dual Screen") continue;
                if (key=="Dev Tools" && name!="General") continue;
                all.at(TVTabFor(key,name)).sections.emplace_back(key,name);
                if (key=="Settings" && name=="General") all[TVSaves].sections.emplace_back(key,name);
                if (key=="Enhancements" && name=="Gameplay") {
                    all[TVModes].sections.emplace_back(key,name);
                    all[TVSaves].sections.emplace_back(key,name);
                }
                if (key=="Enhancements" && name=="Graphics") all[TVMods].sections.emplace_back(key,name);
            }
        }
        pages.clear();
        for (auto& p:all) if (!p.sections.empty()) pages.emplace_back(std::move(p));
        if (pages.empty()) return;
        nav.tab=std::clamp(nav.tab,0,(int)pages.size()-1);
    }

    const bool dismiss=!capturing && (ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight,false) ||
                       ImGui::IsKeyPressed(ImGuiKey_Backspace,false));
    const bool confirm=!capturing && (ImGui::IsKeyPressed(ImGuiKey_GamepadFaceDown,false) ||
                       ImGui::IsKeyPressed(ImGuiKey_Enter,false));
    const int direction=capturing ? -1 : nav.move();
    int change=capturing ? 0 : int(ImGui::IsKeyPressed(ImGuiKey_GamepadR1,false))-
                     int(ImGui::IsKeyPressed(ImGuiKey_GamepadL1,false));
    // A local preview switches pages through the normal controller path, without
    // dispatching a single A press. Stop immediately if a tester starts navigating.
    static int tour=[] {
        const char* mode=std::getenv("TWO_SHIP_TVOS_MENU_PREVIEW");
        return mode && std::strcmp(mode,"saves-test")==0 ? 1 : 0;
    }();
    static double nextPage=0;
    if (change || confirm || dismiss || direction>=0) tour=0;
    const bool tourStep=tour && ImGui::GetTime()>=nextPage;
    if (tourStep) {
        nextPage=ImGui::GetTime()+.25;
        change=1;
        if (tour++>int(pages.size())*3) {tour=0;change=0;}
    }
    if (change) {
        nav.save.back();
        nav.group.clear();
        nav.letter.clear();
        nav.tab=(nav.tab+change+(int)pages.size())%pages.size();
        nav.editor.clear();
    }
    static bool previewRange=[] {
        const char* mode=std::getenv("TWO_SHIP_TVOS_MENU_PREVIEW");
        return mode && std::strcmp(mode,"resolution")==0;
    }();
    if (previewRange && pages.size()>1) nav.tab=1;
    // A local device smoke launch can visit the editor without sending input or editing game data.
    static bool previewSaves=[] {
        const char* mode=std::getenv("TWO_SHIP_TVOS_MENU_PREVIEW");
        return mode && std::strcmp(mode,"saves")==0;
    }();
    if (previewSaves || (tourStep && !tour)) {
        previewSaves=false;
        for (int i=0;i<int(pages.size());++i) if (pages[i].title=="SAVES") {
            nav.tab=i;
            nav.subTabs["SAVES"]="Save Editor";
            break;
        }
    }
    static bool previewMods=[] {
        const char* mode=std::getenv("TWO_SHIP_TVOS_MENU_PREVIEW");
        return mode && std::strcmp(mode,"mods")==0;
    }();
    if (previewMods) {
        for (int i=0;i<int(pages.size());++i) if (pages[i].title=="MODS") nav.tab=i;
        nav.subTabs["MODS"]="Graphics Packs";
    }
    static bool previewBindings=[] {
        const char* mode=std::getenv("TWO_SHIP_TVOS_MENU_PREVIEW");
        return mode && std::strcmp(mode,"bindings")==0;
    }();
    if (previewBindings) {
        for (int i=0;i<int(pages.size());++i) if (pages[i].title=="INPUT") nav.tab=i;
        nav.subTabs["INPUT"]="Controllers";
    }
    auto& page=pages[nav.tab];
    TVSettings::Screen screen;
    screen.tab=nav.tab;
    for (auto& p:pages) screen.tabs.push_back(p.title);
    std::vector<TVControl> controls;

    const bool browsing=!nav.letter.empty();
    std::vector<std::string> groups;
    auto add=[&](TVControl c, const std::string& key, const std::string& section) {
        const auto split=section.find("   /   ");
        const std::string source=section.substr(0,split);
        const std::string heading=split==std::string::npos ? source : section.substr(split+7);
        const auto sub=TVSubTab(key,source,heading,c.row.name);
        // Route shared sources exactly once, even in the A–Z index.
        if (!browsing) {
            if (source=="General" && key=="Settings" &&
                (page.title=="SAVES")!=(sub=="Transfers")) return;
            if (source=="Gameplay" && ((page.title=="SAVES")!=(sub=="Saving" || sub=="Three-Day Cycle") ||
                                      (page.title=="MODES")!=(sub=="Game Modes"))) return;
            if (source=="Graphics" && key=="Enhancements" &&
                (page.title=="MODS")!=(sub=="Graphics Packs")) return;
        }
        if (browsing) {
            if (c.row.name.empty() || c.row.disabled) return;
            unsigned char initial=std::toupper(static_cast<unsigned char>(c.row.name.front()));
            if (nav.letter=="#" ? (initial>='A' && initial<='Z') : initial!=nav.letter[0]) return;
        }
        // A two-entry list can have sparse CVar IDs. Store the highlighted
        // index separately from the actual value passed to the callback.
        if (!c.needsConfirmation && c.choices.size()==2 && c.row.toggle<0 && c.apply) {
            c.row.toggle=c.selection;
            c.row.labels={c.choices[0].second,c.choices[1].second};
            if (!c.row.disabled && c.row.help.empty()) c.row.help="Press A to switch between the two options.";
        }
        c.row.group=browsing?section:heading;
        groups.push_back(sub);
        controls.emplace_back(std::move(c));
    };

    auto sections=page.sections;
    if (browsing) {
        sections.clear();
        for (auto& tab:pages) for (auto& path:tab.sections)
            if (std::find(sections.begin(),sections.end(),path)==sections.end()) sections.push_back(path);
    }
    for (auto& [key,section]:sections) {
        auto& tab=menuEntries.at(key);
        auto& updates=MenuInit::GetUpdateFuncs();
        if (updates.contains(tab.label) && updates.at(tab.label).contains(section)) {
            for (auto& update:updates.at(tab.label).at(section)) update();
        }
        if (section=="Controls" && (browsing || page.title=="INPUT")) {
            std::vector<TVControl> bindings;
            input.rows(bindings);
            for (auto& entry:bindings) {
                const auto path="Controls   /   "+entry.row.group;
                add(std::move(entry),key,path);
            }
        }
        if (section=="Mod Menu") {
            // Read only the in-memory list. Scanning here would reset pending changes on focus.
            const auto& enabled=::GetModFiles(true);
            const auto& disabled=::GetModFiles(false);
            if (enabled.empty() && disabled.empty()) {
                TVControl empty;
                empty.row={"No packs installed","","Upload packs using General → Transfers, then relaunch 2 Ship.",section,-1,true};
                add(std::move(empty),key,section);
            }
            for (size_t i=0;i<enabled.size();++i) {
                TVControl pack;
                const auto& name=enabled[i];
                pack.row={name,"Enabled  •  Load order #"+std::to_string(i+1),
                          "Later packs override earlier ones. Changes are saved automatically. Quit and reopen 2 Ship to apply.","Enabled Packs"};
                pack.needsConfirmation=true;
                pack.selection=-1; // Actions, not a current value. No checkmark or instant two-way toggle.
                if (i>0) pack.choices.emplace_back(int(TVPackAction::Earlier),"Move Earlier in Load Order");
                if (i+1<enabled.size()) pack.choices.emplace_back(int(TVPackAction::Later),"Move Later in Load Order");
                pack.choices.emplace_back(int(TVPackAction::Disable),"Disable Pack");
                pack.apply=[name,i](int action) {
                    if (!::TVChangeMod(name,static_cast<TVPackAction>(action))) return;
                    if (nav.letter.empty()) {
                        auto& pos=nav.positions[{"MODS","Graphics Packs"}];
                        const auto& list=::GetModFiles(true);
                        const auto it=std::find(list.begin(),list.end(),name);
                        if (it!=list.end()) pos+=int(it-list.begin())-int(i);
                    }
                };
                add(std::move(pack),key,"Mod Menu   /   Enabled Packs");
            }
            for (const auto& name:disabled) {
                TVControl pack;
                pack.row={name,"Disabled","Press A to enable this pack first in the load order. Quit and reopen 2 Ship to apply.","Disabled Packs",0};
                pack.apply=[name](int on) { if (on) ::TVChangeMod(name,TVPackAction::Enable); };
                add(std::move(pack),key,"Mod Menu   /   Disabled Packs");
            }
            continue;
        }
        if (section=="Controller HUD") {
            auto options=TVSettings::ControllerHudOptions();
            for (auto& option:options) {
                TVControl hud;
                hud.row.name=option.name;
                hud.row.value=option.values.at(option.selected);
                hud.selection=option.selected;
                hud.apply=option.set;
                for (int i=0;i<int(option.values.size());++i) hud.choices.emplace_back(i,option.values[i]);
                if (option.name=="Controller HUD Style")
                    hud.row.help="Choose the original C-buttons or a modern layout with D-pad shortcuts.";
                else if (option.name=="HUD Button Labels")
                    hud.row.help="Choose face-button letters. Custom lets you set each label below.";
                else if (option.name=="Match Controller Buttons to HUD")
                    hud.row.help="On uses the HUD preset for face buttons and triggers. Turn off to use your own assignments in Controllers. Stick directions remain separate.";
                else if (option.name=="Ocarina on D-pad Right")
                    hud.row.help="Place the ocarina on D-pad Right. Tatl takes priority when she calls.";
                else hud.row.help="Choose the letter shown for this item. This does not remap the controller.";
                add(std::move(hud),key,section);
            }
            continue;
        }
        if (section=="iCloud") {
            auto toggle=[&](const char* title, bool value, const char* help, std::function<void(int)> write, bool disabled) {
                TVControl control;
                control.row={title,value?"On":"Off",help,section,(int)value,disabled};
                control.apply=write;
                control.selection=value;
                control.choices={{0,"Off"},{1,"On"}};
                add(std::move(control),key,section);
            };
            bool enabled=TwoShipICloudSync_Enabled();
            toggle("Sync",enabled,"Keep selected files in sync with your other devices using iCloud.",
                   [](int on){TwoShipICloudSync_SetEnabled(on!=0);},false);
            using Category=TwoShipCloud::Category;
            for (auto category:{Category::JSON,Category::Saves,Category::Mods}) {
                toggle(category==Category::JSON?"JSON":category==Category::Saves?"Saves":"Mods",
                       TwoShipICloudSync_CategoryEnabled(category),
                       category==Category::JSON?"Share your settings and presets.":category==Category::Saves?
                       "Share all save slots and their backups.":"Texture packs can take up substantial iCloud storage.",
                       [category](int on){TwoShipICloudSync_SetCategoryEnabled(category,on!=0);},!enabled);
            }
            char status[1024]={};
            TwoShipICloudSync_GetStatus(status,sizeof(status));
            TVControl sync;
            sync.row={"Check iCloud Now","Sync",status,section,-1,!enabled};
            sync.action=[] { TwoShipICloudSync_SyncNow(); };
            add(std::move(sync),key,section);
            for (const auto& conflict : TwoShipICloudSync_GetConflicts()) {
                TVControl resolve;
                resolve.row.name=conflict.path;
                resolve.row.value=conflict.queued?"Restart to apply":"Review conflict";
                resolve.row.help="Choose which copy to keep. Both copies stay backed up. Press A to confirm.";
                resolve.row.disabled=conflict.queued || (!conflict.canKeepLocal && !conflict.canUseCloud);
                resolve.choices={{0,"Cancel"}};
                if (conflict.canKeepLocal) resolve.choices.emplace_back(1,"Keep this Apple TV’s copy");
                if (conflict.canUseCloud) resolve.choices.emplace_back(2,"Use the iCloud copy");
                resolve.needsConfirmation=true;
                resolve.apply=[conflict](int choice) {
                    if (choice) TwoShipICloudSync_ChooseConflict(conflict.path,conflict.revision,choice==2);
                };
                add(std::move(resolve),key,section);
            }
            continue;
        }
        auto& group=tab.sidebars.at(section);
        for (auto& column:group.columnWidgets) {
            std::string grouping=section;
            for (auto& item:column) {
                if (!TVMenuSupportsWidget(item)) continue;
                // Never send standalone desktop windows through the native input path.
                if (item.type==WIDGET_WINDOW_BUTTON && item.name.starts_with("Popout")) continue;
                if (item.type==WIDGET_TEXT && item.name.starts_with("Opens a native Apple TV keypad")) continue;
                if (item.preFunc) {
                    item.ResetDisables();
                    item.preFunc(item);
                }
                if (item.type==WIDGET_SEPARATOR_TEXT) {
                    auto title=TVName(item.name);
                    grouping=title.empty()?section:section+"   /   "+title;
                    continue;
                }
                if (item.isHidden || item.type==WIDGET_SEPARATOR || item.type==WIDGET_SEARCH) continue;
                auto name=TVName(item.name);
                if (name.empty()) continue;
                TVControl c;
                c.row.name=name;
                c.row.disabled=(item.options && item.options->disabled)||!item.activeDisables.empty();
                if (item.options && item.options->tooltip) c.row.help=item.options->tooltip;
                if (!item.activeDisables.empty()) {
                    c.row.help="Unavailable: ";
                    for (auto why:item.activeDisables) c.row.help+=std::string(disabledMap.at(why).reason)+" ";
                }
                if (item.type==WIDGET_WINDOW_BUTTON) {
                    auto win=Ship::Context::GetRawInstance()->GetWindow()->GetGui()->GetGuiWindow(item.windowName);
                    if (!win) continue;
                    c.row.toggle=win->IsVisible();
                    c.row.value=c.row.toggle?"On":"Off";
                    c.apply=[win](int on){if (win->IsVisible()!=bool(on)) win->ToggleVisibility();};
                } else if (item.type==WIDGET_CUSTOM) {
                    char status[1024]={};
                    if (name=="Save Bridge Status") TwoShipSaveBridgeSync_GetStatus(status,sizeof(status));
                    else if (name=="File Transfer Status") TwoShipTVOSFileServer_GetStatus(status,sizeof(status));
                    else if (name=="Native Controller Status") TwoShipTVOS_GetNativeControllerStatus(status,sizeof(status));
                    else if (name=="about") {
                        name=c.row.name="About";
                        c.row.value=TwoShipTVReleaseTag();
                        c.row.help="2 Ship 2 Harkinian  •  Apple TV";
                    } else {
                        c.row.help="Use General → Menu Style → Classic for this editor.";
                        c.row.value="Classic only";
                    }
                    if (*status) c.row.help=status;
                    c.row.disabled=true;
                    if (c.row.value.empty()) c.row.value="Information";
                } else if (item.type==WIDGET_TEXT) {
                    c.row.disabled=true;
                    c.row.value="Information";
                } else if (item.options) {
                    TVWidgetControl(item,c);
                } else continue;
                if (!c.choices.empty() && c.row.toggle<0 && c.row.help.empty()) c.row.help="Press A or Right to choose a value.";
                if (!c.options.empty()) c.row.help="Select to edit the combination on the right.";
                if (c.row.help.empty()) c.row.help=
                    c.row.toggle>=0?"Press A to toggle, Left for Off or Right for On.":
                    c.apply?"Use Left and Right to adjust this setting.":"Press A to select this action.";
                add(std::move(c),key,grouping);
            }
        }
    }
    if (page.title=="SAVES" && !browsing) {
        const bool ready=TVSave::Loaded();
        if (!ready) nav.save.back();
        if (ready) {
            for (const auto& category:TVSave::Categories()) {
                TVControl entry;
                entry.row={category,"Edit","Edit the active save in memory. Use the game’s normal save system to keep changes. Back up before using advanced flags.","Save Editor"};
                entry.action=[category] { nav.save.session=TVSave::CurrentSession(); nav.save.category=category; nav.save.index=0; nav.save.cancel(); };
                add(std::move(entry),"Settings","Save Editor");
            }
        } else {
            TVControl notice;
            notice.row={"Save Editor","Load a game first","Choose a save and enter gameplay before using the editor. No file is opened from this menu.","Save Editor",-1,true};
            add(std::move(notice),"Settings","Save Editor");
        }
    }
    if (page.title=="GENERAL" && !browsing) {
        TVControl index;
        index.row={"Find Setting","A – Z","Choose the first letter to browse settings across every tab.","Quick access"};
        index.choices.emplace_back(0,"Cancel");
        for (char ch:std::string("ABCDEFGHIJKLMNOPQRSTUVWXYZ#")) index.choices.emplace_back(ch,std::string(1,ch));
        index.apply=[](int ch) {
            if (ch) { nav.letter=std::string(1,char(ch)); nav.searchRow=0; }
        };
        add(std::move(index),"Settings","Quick access");
    }
    const int trigger=capturing ? 0 : int(ImGui::IsKeyPressed(ImGuiKey_GamepadR2,false))-
                      int(ImGui::IsKeyPressed(ImGuiKey_GamepadL2,false));
    auto& sub=nav.subTabs[page.title];
    if (!browsing && !controls.empty()) {
        // Only advertise pages that contain visible settings. Keep a row per page, not per tab index.
        for (const auto& label:groups) {
            if (std::find(screen.subTabs.begin(),screen.subTabs.end(),label)==screen.subTabs.end())
                screen.subTabs.push_back(label);
        }
        static const std::vector<std::string> order={
            "Display","Visuals","HUD & Alerts","Controllers","Aiming","Gyro","Camera","Controller HUD","Input Viewer",
            "Quality of Life","Accessibility","Items","Masks","Songs","Time Savers","Fixes & Restorations","Game Modes","Difficulty",
            "Minigames","Presets","Resources","Abilities","Time & Speed","Saving","Three-Day Cycle","Save Editor","iCloud","Transfers",
            "Graphics Packs","File Transfer","Setup","Logic","Checks","Trackers"
        };
        std::stable_sort(screen.subTabs.begin(),screen.subTabs.end(),[](const auto& a,const auto& b){
            return std::find(order.begin(),order.end(),a)<std::find(order.begin(),order.end(),b);
        });
        int total=(int)screen.subTabs.size();
        auto current=std::find(screen.subTabs.begin(),screen.subTabs.end(),sub);
        screen.subTab=current==screen.subTabs.end()?0:int(current-screen.subTabs.begin());
        if (tourStep && tour && total>1) screen.subTab=(screen.subTab+1)%total;
        if (trigger && total>1 && !change && !nav.save.active) {
            nav.save.back();
            screen.subTab=(screen.subTab+total+trigger)%total;
            nav.editor.clear();
            nav.group.clear();
        }
        sub=screen.subTabs[screen.subTab];
        size_t out=0;
        for (size_t i=0;i<controls.size();++i) {
            if (groups[i]!=sub) continue;
            if (i!=out) controls[out]=std::move(controls[i]);
            ++out;
        }
        controls.resize(out);
    }
    if (browsing) {
        screen.tabs[nav.tab]="FIND: "+nav.letter;
        std::stable_sort(controls.begin(),controls.end(),[](const TVControl& a,const TVControl& b){
            return a.row.name<b.row.name;
        });
    }
    if (controls.empty()) {
        TVControl empty;
        empty.row={browsing?"No matching settings":"No options here","","Change tabs with the shoulder buttons.",page.title,-1,true};
        controls.push_back(std::move(empty));
    }
    if (sub!="Save Editor" || page.title!="SAVES" || browsing) nav.save.back();
    if (!nav.save.category.empty()) nav.save.rows(controls);
    const bool editingSave=!nav.save.category.empty();
    if (editingSave) screen.subTabs[screen.subTab]="Editor: "+nav.save.category;
    int& selected=editingSave ? nav.save.index : browsing?nav.searchRow:nav.positions[{page.title,sub}];
    int count=(int)controls.size();
    selected=std::clamp(selected,0,count-1);
    if (previewBindings) {
        previewBindings=false;
        for (int i=0;i<count;++i) if (controls[i].row.name=="C-Up") {
            selected=i;
            break;
        }
    }
    if (previewMods) {
        previewMods=false;
        for (int i=0;i<count;++i) if (controls[i].row.group=="Enabled Packs") {
            selected=i;
            break;
        }
    }
    if (previewRange) {
        previewRange=false;
        for (int i=0;i<count;++i) if (controls[i].row.name=="Internal Resolution" && controls[i].adjust) {
            selected=i;
            nav.editor=controls[i].row.name;
            break;
        }
    }
    if (nav.group.empty() && nav.editor!="" && nav.editor!=controls[selected].row.name) nav.editor.clear();
    int vertical=(direction==1)-(direction==0);
    int horizontal=(direction==3)-(direction==2);
    if (nav.editor.empty() && nav.group.empty() && !nav.save.active) {
        const int jump=screen.subTabs.size()<=1 ? trigger : 0;
        selected=std::clamp(selected+vertical+6*jump,0,count-1);
    }
    TVControl& control=controls[selected];
    auto& row=control.row;
    if (editingSave) {
        nav.save.handle(control,screen,selected,vertical,horizontal,confirm&&!opening,dismiss,trigger);
        screen.row=selected;
        for (auto& c:controls) screen.rows.push_back(std::move(c.row));
        TVSettings::Present(screen);
        return;
    }
    if (!nav.group.empty() && (row.disabled || nav.group!=row.name || control.options.empty())) {
        nav.group.clear();
        nav.editor.clear();
    }
    if (row.disabled) nav.editor.clear();
    if (!nav.group.empty()) {
        nav.detail=std::clamp(nav.detail,0,int(control.options.size())-1);
        auto& option=control.options[nav.detail];
        if (!nav.editor.empty() && nav.editor!=option.name) nav.editor.clear();
        if (!nav.editor.empty()) {
            nav.choice=std::clamp(nav.choice+vertical,0,int(option.values.size())-1);
            if (dismiss || horizontal<0) nav.editor.clear();
            else if (confirm) {
                if (nav.choice!=option.selected) option.set(nav.choice);
                nav.editor.clear();
            }
        } else if (dismiss) nav.group.clear();
        else if (vertical) nav.detail=std::clamp(nav.detail+vertical,0,int(control.options.size())-1);
        else if (option.values.size()==2 && (confirm || horizontal)) {
            const int next=horizontal ? int(horizontal>0) : 1-option.selected;
            if (next!=option.selected) option.set(next);
        } else if (confirm || horizontal>0) {
            nav.editor=option.name;
            nav.choice=option.selected;
        } else if (horizontal<0) nav.group.clear();
    } else if (!nav.editor.empty() && control.adjust) {
        if (dismiss || confirm) nav.editor.clear();
        else if (horizontal) control.adjust(horizontal,row);
    } else if (!nav.editor.empty()) {
        if (dismiss || horizontal<0) nav.editor.clear();
        else if (confirm && nav.choice>=0 && nav.choice<(int)control.choices.size()) {
            control.apply(control.choices[nav.choice].first);
            nav.editor.clear();
        } else nav.choice=std::clamp(nav.choice+vertical,0,std::max(0,(int)control.choices.size()-1));
    } else if (dismiss && browsing) {
        nav.letter.clear();
        return;
    } else if (dismiss) {
        TVSettings::Hide();
        ToggleVisibility();
        if (!CVarGetInteger(CVAR_IMGUI_CONTROLLER_NAV,0) ||
            !Ship::Context::GetRawInstance()->GetWindow()->GetGui()->GetMenuOrMenubarVisible())
            ImGui::GetIO().ConfigFlags &= ~ImGuiConfigFlags_NavEnableGamepad;
        return;
    } else if (!row.disabled && !opening) {
        if (!control.options.empty() && (confirm || horizontal>0)) {
            nav.group=row.name;
            nav.detail=0;
        } else if (control.adjust && (confirm || horizontal)) {
            nav.editor=row.name;
        } else if (control.apply) {
            if (row.toggle>=0 && (confirm||horizontal)) {
                const int next=horizontal ? int(horizontal>0) : 1-row.toggle;
                if (next!=row.toggle) control.apply(control.choices.empty()?next:control.choices[next].first);
            }
            else if (!control.choices.empty() && (confirm || horizontal>0)) {
                // Moving focus must not write a selection (especially a cloud conflict or menu style).
                nav.editor=row.name;
                nav.choice=std::max(0,control.selection);
            }
        } else if (control.action && confirm) control.action();
    }
    if (CVarGetInteger("gSettings.Menu.TVLayout",0)!=0) {
        TVSettings::Hide();
        return;
    }
    screen.row=selected;
    screen.editing=!nav.editor.empty();
    if (control.adjust && !row.disabled && row.help.empty()) row.help="Adjust the value in the right panel.";
    screen.inGroup=!nav.group.empty();
    if (!control.options.empty() && !row.disabled) {
        if (!screen.inGroup) nav.detail=0;
        const auto& option=control.options.at(nav.detail);
        if (screen.editing) {
            screen.choices=option.values;
            screen.choice=nav.choice;
            screen.applied=option.selected;
            row.help=option.name+" — A to apply, B to cancel.";
        } else {
            for (const auto& entry:control.options) {
                TVSettings::Row detail;
                detail.name=entry.name;
                detail.value=entry.values.at(entry.selected);
                if (entry.values.size()==2) {
                    detail.toggle=entry.selected;
                    detail.labels={entry.values[0],entry.values[1]};
                }
                screen.choices.push_back(entry.name);
                screen.details.push_back(std::move(detail));
            }
            screen.choice=nav.detail;
        }
    } else if (!control.choices.empty() && row.toggle<0 && !row.disabled) {
        screen.applied=control.selection;
        for (auto& [_,label]:control.choices) screen.choices.push_back(label);
        screen.choice=std::clamp(screen.editing?nav.choice:control.selection,0,std::max(0,(int)screen.choices.size()-1));
    }
    if (input.capture) {
        row.value=input.armed?"Listening for input…":"Release all buttons and sticks";
        row.help="Press a button or tilt a stick. Wait seven seconds without input to cancel.";
        screen.choices.clear();
        screen.editing=false;
    }
    for (auto& c:controls) screen.rows.push_back(std::move(c.row));
    TVSettings::Present(screen);
}
