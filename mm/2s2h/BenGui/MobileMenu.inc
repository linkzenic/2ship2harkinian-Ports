// Phone/handheld presenter; all callbacks run on the game thread.
namespace {
#include "SharedSettingsRows.inc"
#include "MobileMenuSkin.inc"
struct MobileRow : TVControl {
    std::string section;
    WidgetInfo* widget = nullptr;
    std::function<void(const std::string&)> rename;
 
    bool save = false;
    bool openChoices = false;
    std::function<void()> panel;
    int low = 0, high = 0;
    std::function<std::string(int)> format;
};
#include "MobileMenuIcons.inc"
struct MobileMenuState {
    int tab = 0, lastFrame = -1, amount = 0;
    std::map<int, std::string> pages;
    std::string selected, saveGroup, draft, confirm;
    std::vector<std::pair<std::string,std::string>> randoHistory;
    std::string randoGroup, restoreRandoRow, lastRandoPane, lastRandoDetail;
    char textValue[1024]{};
    void resetRando() { randoGroup.clear(); randoHistory.clear(); restoreRandoRow.clear(); }
    void randoBack() {
        if(randoHistory.empty())return;
        auto parent=randoHistory.back();randoHistory.pop_back();
        randoGroup=parent.first;restoreRandoRow=parent.second;resetDetail();
    }
    TVSave::Session session{};
    TVBindings bindings;
    bool search = false;
    bool inDetail = false, focusDetail = false;
    char query[96]{}, name[9]{};
    void resetDetail() {
        inDetail = focusDetail = false;
        selected.clear();
        draft.clear();
        confirm.clear();
    }
};
static void MobilePan() {
    auto* w = ImGui::GetCurrentWindow();
    auto id = ImGui::GetActiveID();
    if ((!id || id == w->MoveId || id == w->RootWindow->MoveId) &&
        ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) && ImGui::IsMouseDragging(0))
        ImGui::SetScrollY(ImGui::GetScrollY() - ImGui::GetIO().MouseDelta.y);
}
static bool MobileCell(const char* label, bool on, float u) {
    auto p = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x;
    bool hit = MobileSkin::cell(label, { w, 2 * u }, on, false, true);
    MobileSkin::label(label, { p.x + .55f * u, p.y + u }, w - u, .92f * u, MobileSkin::paper);
    return hit;
}
} // namespace
void Menu::DrawMobileSettings() {
    static MobileMenuState m;
    if (m.lastFrame != ImGui::GetFrameCount() - 1) {
        m.resetDetail();
        m.search = false;
        m.query[0] = 0;
        m.bindings.capture = {};
        m.bindings.draining = false;
    }
    m.lastFrame = ImGui::GetFrameCount();
    auto session = TVSave::CurrentSession();
    if (!(session == m.session)) {
        m.session = session;
        m.saveGroup.clear();
        m.resetDetail();
    }
    const bool capturing = m.bindings.poll();
    auto* vp = ImGui::GetMainViewport();
    const bool follow = CVarGetInteger("gSettings.Menu.MobileFollowColors", 0);
    auto theme = follow ? GetMenuThemeColor() : UIWidgets::Purple;
    const auto found = UIWidgets::ColorValues.find(theme);
    ImVec4 accent = found != UIWidgets::ColorValues.end() ? found->second : ImVec4(.45f, .24f, .61f, 1);
    const float alpha = follow ? std::clamp(CVarGetFloat("gSettings.Menu.BackgroundOpacity", .85f), 0.f, 1.f) : .97f;
    using namespace MobileSkin;
    MobileDialog card(OTRGlobals::Instance->fontStandardLargest,
                      { { .025f + .25f * accent.x, .025f + .25f * accent.y, .025f + .25f * accent.z, alpha },
                        { .045f + .63f * accent.x, .045f + .63f * accent.y, .045f + .63f * accent.z, alpha },
                        accent });
    const float u = ImGui::GetFontSize() * .9f, h = u * 2.1f;
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, { u * .28f, u * .32f });
    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, u * .55f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, IM_COL32(0, 0, 0, 0));
    ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Always, { .5f, .5f });
    ImGui::SetNextWindowSize({ vp->WorkSize.x * .9167f, vp->WorkSize.y * .898f });
    ImGui::Begin("2 Ship Settings##mobile", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoDocking);
    card.drawBackdrop();
    auto p = ImGui::GetCursorScreenPos();
    float width = ImGui::GetContentRegionAvail().x;
    label("2 Ship 2 Harkinian Settings", { p.x, p.y + .87f * u }, width * .65f, u * 1.15f, white);
    ImGui::SetCursorScreenPos({ p.x + width - 6 * u, p.y });
    bool searchPressed = cell("Search", { 2.8f * u, 1.75f * u }, m.search, false, true);
    label(ICON_FA_SEARCH, { p.x + width - 6 * u, p.y + .87f * u }, 2.8f * u, u, white, true);
    if (searchPressed) {
        m.search = !m.search;
        m.query[0] = 0;
        m.resetDetail();
    }
    ImGui::SameLine();
    auto closeMenu = [this]() {
        ToggleVisibility();
        if (!Ship::Context::GetRawInstance()->GetWindow()->GetGui()->GetMenuOrMenubarVisible()) {
            ImGui::GetIO().ConfigFlags &= ~ImGuiConfigFlags_NavEnableGamepad;
        }
    };
    auto closePos = ImGui::GetCursorScreenPos();
    if (cell("Close", { 2.8f * u, 1.75f * u }, false, false, true, true))
        closeMenu();
    label(ICON_FA_TIMES, { closePos.x, closePos.y + .87f * u }, 2.8f * u, u, white, true);
    if (m.search) {
        if (searchPressed)
            ImGui::SetKeyboardFocusHere();
        ImGui::SetNextItemWidth(-1);
        ImGui::InputTextWithHint("##search", "Search settings", m.query, sizeof(m.query));
    }
    using Page = std::pair<std::string, std::string>;
    std::array<std::vector<Page>, TVPageCount> catalog;
    // Group the Modern presentation only. Classic and the underlying randomizer pages
    // retain their names, callbacks, save keys and tracker configuration.
    static constexpr std::pair<std::string_view, std::string_view> randoSections[]{
        {"General", "Play & Seed"}, {"Logic/Conditions", "World & Logic"},
        {"Check Pool", "Shuffles & Hints"}, {"Hints", "Shuffles & Hints"},
        {"Item Pool", "Pools & Filters"}, {"Starting Items", "Pools & Filters"},
        {"Check Exclusions", "Pools & Filters"}, {"Item Tracker", "Trackers & Tools"},
        {"Check Tracker", "Trackers & Tools"},
    };
    for (auto& header : menuOrder)
        for (auto& section : menuEntries.at(header).sidebarOrder) {
            if (section == "Search" || (header == "Dev Tools" && section == "Save Editor"))
                continue;
            if (header == "Rando") {
                auto match = std::find_if(std::begin(randoSections), std::end(randoSections),
                                          [&](auto entry) { return entry.first == section; });
                if (match != std::end(randoSections)) {
                    Page group{header, std::string(match->second)};
                    auto& pages = catalog[TVRando];
                    if (std::find(pages.begin(), pages.end(), group) == pages.end())
                        pages.push_back(std::move(group));
                    continue;
                }
            }
            int t = section == "Touch Controls" ? TVInput
                    : section == "Dual Screen"  ? TVVideo
                                                : TVTabFor(header, section);
            if (t == TVMods || (header == "Settings" && section == "iCloud"))
                t = TVGeneral;
            catalog[t].emplace_back(header, section);
        }
    catalog[TVSaves].insert(catalog[TVSaves].begin(), { "", "Save Editor" });
    const auto& tabs = portMenuTabs;
    auto pageTitle = [](const Page& page) -> const char* {
        const auto& [header, section] = page;
        if (section == "Graphics") return header == "Settings" ? "Display" : "Visuals";
        if (section == "Controls") return "Bindings";
        if (section == "Audio") return "Volumes";
        if (section == "Mod Menu") return "Mods";
        if (section == "Difficulty Options") return "Difficulty";
        return section.c_str();
    };
    auto prioritize = [&](TVPage tab, std::initializer_list<std::string_view> order) {
        auto rank = [&](const Page& page) { return std::find(order.begin(), order.end(), pageTitle(page)); };
        std::stable_sort(catalog[tab].begin(), catalog[tab].end(),
                         [&](const Page& a, const Page& b) { return rank(a) < rank(b); });
    };
    prioritize(TVGeneral, {"General","Mods","iCloud"});
    prioritize(TVVideo, {"Display","Dual Screen","Visuals","Overlay"});
    prioritize(TVRando, {"Play & Seed","World & Logic","Shuffles & Hints","Pools & Filters","Trackers & Tools"});
    prioritize(TVGameplay, {"Gameplay","Items/Songs","Fixes","Time Savers"});
    prioritize(TVModes, {"Difficulty","Presets"});
    auto switchTab = [&](int t) {
        m.tab = t;
        m.resetRando();
        m.resetDetail();
        m.search = false;
    };
    bool shortcuts = !capturing && !ImGui::IsAnyItemActive() && !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup);
    auto strip = [&](const char* id, int n, int current, auto label, auto available, auto select, ImGuiKey prev,
                     ImGuiKey next) {
        int count = 0;
        for (int i = 0; i < n; ++i)
            if (available(i))
                ++count;
        if (count < 2)
            return;
        float gap = ImGui::GetStyle().ItemSpacing.x;
        const bool sections = std::string_view(id) == "Pages";
        const float tabHeight = sections ? 1.88f * u : h;
        // The five Rando destinations share one strip; labels fit their cell width.
        const bool wrap = sections && m.tab != TVRando && count * (5.8f * u + gap) > width + gap;
        const int columns = wrap ? (count + 1) / 2 : count;
        float w = (width - gap * (columns - 1)) / columns;
        ImGui::PushID(id);
        int shown = 0;
        int dir = shortcuts ? int(ImGui::IsKeyPressed(next, false)) - int(ImGui::IsKeyPressed(prev, false)) : 0;
        int target = current;
        if (dir)
            for (int k = 0; k < n; ++k) {
                target = (target + dir + n) % n;
                if (available(target)) {
                    select(target);
                    break;
                }
            }
 
        for (int i = 0; i < n; ++i)
            if (available(i)) {
 
                if (shown++ % columns)
                    ImGui::SameLine();
                ImGui::PushID(i);
                auto pos = ImGui::GetCursorScreenPos();
                const char* title = label(i);
                if (cell(title, { w, tabHeight }, i == target, true, true, true))
                    select(i);
                const char* glyph=std::string_view(id)=="Pages" && w>7*u?MobilePageIcon(title):nullptr;
                MobileSkin::label(glyph?std::string(glyph)+"  "+title:std::string(title), { pos.x + .2f * u, pos.y + tabHeight * .5f }, w - .4f * u, .83f * u,
                                  i == target ? white : muted, true);
                ImGui::PopID();
            }
 
        ImGui::PopID();
    };
    int visibleTab = 0;
    for (int i = 0; i < int(std::size(tabs)); ++i)
        if (tabs[i].id == m.tab) visibleTab = i;
    strip("Tabs", std::size(tabs), visibleTab, [&](int i) { return tabs[i].title; },
          [&](int i) { return !catalog[tabs[i].id].empty(); }, [&](int i) { switchTab(tabs[i].id); },
          ImGuiKey_GamepadL1, ImGuiKey_GamepadR1);
    auto& pages = catalog[m.tab];
    int pi = 0;
    auto pageKey = [](const Page& q) { return q.first + "/" + q.second; };
    for (int i = 0; i < int(pages.size()); ++i)
        if (m.pages[m.tab] == pageKey(pages[i]))
            pi = i;
    strip(
        "Pages", pages.size(), pi, [&](int i) { return pageTitle(pages[i]); }, [](int) { return true; },
        [&](int i) {
            pi = i;
            m.pages[m.tab] = pageKey(pages[i]);
            m.resetRando();
            m.resetDetail();
            m.search = false;
        },
        ImGuiKey_GamepadL2, ImGuiKey_GamepadR2);
    std::vector<MobileRow> rows;
    auto from = [&](TVControl c) {
        MobileRow r;
        static_cast<TVControl&>(r) = std::move(c);
        rows.push_back(std::move(r));
    };
    auto fields = [&](std::vector<MobileSettingField> items, bool search) {
        for (auto& f : items) {
            if (search && !ImStristr(f.name.c_str(), nullptr, m.query, nullptr))
                continue;
            MobileRow r;
            r.row = { f.name, f.value, f.help, f.group, f.toggle ? f.selected : -1, f.disabled };
            r.panel = std::move(f.draw);
            r.selection = f.selected;
            r.needsConfirmation=f.confirm;
            r.openChoices = true;
            r.apply = std::move(f.write);
            if (r.row.value.empty() && f.selected >= 0 && f.selected < int(f.choices.size()))
                r.row.value = f.choices[f.selected];
            for (int i = 0; i < int(f.choices.size()); ++i)
                r.choices.emplace_back(i, std::move(f.choices[i]));
            r.action = std::move(f.run);
            if (r.action) {
                // Actions and destructive confirmations stay in the detail pane.
                auto fn = std::move(r.action);
                r.action = {};
                r.choices = { { 1, f.actionLabel.empty() ? (f.confirm ? "Reset" : "Select") : f.actionLabel } };
                r.selection = -1;
                r.needsConfirmation = f.confirm;
                r.apply = [fn](int) { fn(); };
            }
            if (f.setNumber) {
                r.number=f.number; r.minimum=f.minimum; r.maximum=f.maximum; r.increment=f.step;
                r.setNumber=std::move(f.setNumber);
            }
            if (f.setText) {
                r.panel=[value=f.value,write=f.setText,u] {
                    if(m.draft!=m.selected){snprintf(m.textValue,sizeof(m.textValue),"%s",value.c_str());m.draft=m.selected;}
                    ImGui::SetNextItemWidth(-1);
                    ImGui::InputText("##edit",m.textValue,sizeof(m.textValue));
                    if(MobileCell("Apply",false,u))write(m.textValue);
                };
            }
            if (!f.destination.empty() && !search) {
                r.action=[to=f.destination]{m.randoHistory.emplace_back(m.randoGroup,m.selected);
                    m.randoGroup=to;m.resetDetail();};
            } else if (!f.destination.empty()) continue;
            rows.push_back(std::move(r));
        }
    };
    auto widgets = [&](const Page& q, bool search) {
        if (q.first.empty())
            return;
        if(q.second=="Time Splits"){fields(::MobileTimeSplitFields(),search);return;}
        if(q.first=="Dev Tools" && q.second=="Stats"){
            auto info=[&](std::string name,std::string value,std::string help){
                if(search && !ImStristr(name.c_str(),nullptr,m.query,nullptr))return;
                MobileRow r;r.row={name,value,help,"Live statistics"};rows.push_back(std::move(r));
            };
            info("Frame rate",fmt::format("{:.1f} FPS",ImGui::GetIO().Framerate),"Average frame rate reported by the interface.");
            info("Frame time",fmt::format("{:.2f} ms",1000.f*ImGui::GetIO().DeltaTime),"Time taken by the most recent frame.");
            info("Platform",SDL_GetPlatform(),"Operating system running 2 Ship.");return;
        }
        if(q.first=="Dev Tools" && q.second=="Event Log"){fields(::MobileEventLogFields(),search);return;}
        if(q.first=="Dev Tools" && q.second=="Collision Viewer"){
            fields(::MobileCollisionFields(),search);return;
        }
        bool inspector=q.first=="Dev Tools" && (q.second=="Console" || q.second=="Message Viewer" || q.second=="Actor Viewer" || q.second=="Hook Debugger" || q.second=="Gfx Debugger" || q.second=="DL Viewer");
        if(inspector || q.first=="Rando"){
            // Search indexes roots only, never thousands of individual checks.
            if(!search && !m.randoGroup.empty()){
                MobileRow back;back.row={"Back to "+q.second,"","","Navigation"};
                back.action=[]{m.randoBack();};rows.push_back(std::move(back));
            }
            const auto group=search?std::string{}:m.randoGroup;
            if(inspector && search) return; // Inspectors contain live objects; only enumerate on their page.
            if(q.second=="Console")fields(MobileConsoleFields(),false);
            else if(q.second=="Hook Debugger")fields(MobileHookFields(),false);
            else if(q.second=="DL Viewer")fields(MobileDLFields(group),false);
            else if(q.second=="Actor Viewer")fields(MobileActorFields(group),false);
            else if(q.second=="Gfx Debugger")fields(MobileGraphicsFields(),false);
            else if(q.second=="Message Viewer"){
                auto w=std::dynamic_pointer_cast<::MessageViewerWindow>(Ship::Context::GetRawInstance()->GetWindow()->GetGui()->GetGuiWindow("Message Viewer"));
                if(w)fields(w->MobileFields(),false);
            } else {
                bool grouped = false;
                for (auto [source, tab] : randoSections) {
                    if (tab != q.second) continue;
                    grouped = true;
                    const std::string name(source);
                    const std::string prefix = name + "/";
                    const bool subdivisions = tab == "Pools & Filters" || tab == "Trackers & Tools";
                    if (!search && subdivisions && group.empty()) {
                        MobileSettingField entry{};
                        entry.name = name;
                        entry.group = q.second;
                        entry.destination = prefix;
                        fields({std::move(entry)}, false);
                        continue;
                    }
                    if (!search && !group.empty() && !group.starts_with(prefix)) continue;
                    auto items = MobileRandoFields(name, group.empty() ? "" : group.substr(prefix.size()));
                    for (auto& item : items)
                        if (!item.destination.empty()) item.destination = prefix + item.destination;
                    fields(std::move(items), search);
                }
                if (!grouped) fields(MobileRandoFields(q.second,group),search);
            }
            return;
        }
        if(q.second=="Presets"){
            auto add=[&](MobileRow r){if(!search || ImStristr(r.row.name.c_str(),nullptr,m.query,nullptr)){
                r.section="Presets";rows.push_back(std::move(r));}};
            for(const auto& name:PresetManager_GetPresetNames()){
                MobileRow r;
                const auto categories=PresetManager_Categories(name);
                r.row={name,categories,categories.empty()?"Apply the settings stored in this preset.":"Changes settings in: "+categories+".","Available presets"};
                r.selection=-1;r.openChoices=r.needsConfirmation=true;r.choices={{1,"Apply preset"}};
                r.apply=[name](int){PresetManager_ApplyPresetByName(name);};add(std::move(r));
            }
            MobileRow create;
            create.row={"Create preset","","Save the current configuration under a new name. Existing presets are not overwritten.","Manage presets"};
            create.panel=[u]{
                static char name[97]{};static std::string message;
                ImGui::SetNextItemWidth(-1);
                if(ImGui::InputTextWithHint("##presetName","Preset name",name,sizeof(name)))message.clear();
                ImGui::BeginDisabled(!name[0]);
                if(MobileCell("Save new preset",false,u)){
                    message=PresetManager_CreateNew(name);
                    if(message.empty()){message="Preset saved.";name[0]=0;}
                }
                ImGui::EndDisabled();if(!message.empty())ImGui::TextWrapped("%s",message.c_str());
            };add(std::move(create));
            MobileRow files;
            files.row={"Preset files","","Place a 2 Ship preset JSON in this folder, then refresh the list.","Manage presets"};
            files.panel=[u]{
                static std::string status;
                auto path=PresetManager_Folder(); ImGui::TextWrapped("%s",path.c_str());
                if(MobileCell("Open presets folder",false,u)){
                    status=SDL_OpenURL(("file://"+path).c_str())==0?"":"Open your file manager and use the folder shown above.";
                }
                if(MobileCell("Refresh presets",false,u)){
                    try{PresetManager_RefreshPresets();status="Preset list refreshed.";}catch(const std::exception&){status="Could not read the presets folder.";}
                }
                if(!status.empty())ImGui::TextWrapped("%s",status.c_str());
            };add(std::move(files));return;
        }
        if (q.second == "Mod Menu") {
            constexpr auto key = "gEnhancements.Mods.AlternateAssets";
            MobileSettingField f{ "Enable Mods",
                                  "Switch between original and modded graphics. Pack order is unchanged.", "Mods" };
            f.toggle = true;
            f.selected = CVarGetInteger(key, 0) != 0;
            f.disabled = ::ModMenuEditingPacks();
            f.write = [key](int on) {
                CVarSetInteger(key, on != 0);
                Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
                ShipInit::Init(key);
            };
            fields({ f }, search);
            return;
        }
#ifdef __ANDROID__
        if (q.second == "Dual Screen") {
            fields(::MobileDualScreenFields(), search);
            return;
        }
#endif
#ifdef __IOS__
        if (q.second == "iCloud") {
            std::vector<MobileSettingField> cloud;
            bool sync = TwoShipICloudSync_Enabled();
            auto toggle = [&](const char* name, bool state, const char* help, auto set, bool disabled) {
                MobileSettingField f{ name, help, "iCloud" };
                f.toggle = true;
                f.selected = state;
                f.disabled = disabled;
                f.write = set;
                cloud.push_back(std::move(f));
            };
            toggle(
                "Sync", sync, "Sync selected files between your Apple devices.",
                [](int on) { TwoShipICloudSync_SetEnabled(on); }, false);
            using Cat = TwoShipCloud::Category;
            for (auto c : { Cat::JSON, Cat::Saves, Cat::Mods })
                toggle(
                    c == Cat::JSON    ? "JSON"
                    : c == Cat::Saves ? "Saves"
                                      : "Mods",
                    TwoShipICloudSync_CategoryEnabled(c),
                    c == Cat::Mods ? "Includes graphic packs, which may use substantial iCloud storage."
                                   : "Sync this category when Sync is on.",
                    [c](int on) { TwoShipICloudSync_SetCategoryEnabled(c, on); }, !sync);
            MobileSettingField now{ "Check iCloud Now",
                                    "Incoming files apply on restart. Deleting a synced file in iCloud Drive removes "
                                    "it from both devices after iPhone sync and restart.",
                                    "iCloud" };
            now.disabled = !sync;
            now.run = [] { TwoShipICloudSync_SyncNow(); };
            cloud.push_back(std::move(now));
            char status[1024] = {};
            if (sync)
                TwoShipCloudDriveStatus(status, sizeof(status));
            cloud.push_back({ "iCloud Drive", sync ? status : "Sync is off.", "Status" });
            TwoShipICloudSync_GetStatus(status, sizeof(status));
            cloud.push_back({ "Apple TV Sync", status, "Status" });
            fields(std::move(cloud), search);
            for (const auto& c : TwoShipICloudSync_GetConflicts()) {
                MobileRow r;
                auto slot = TwoShipCloud::SaveSlotGroup(c.path);
                r.row.name = slot.size() > 10                   ? fmt::format("Save Slot {} and backup", slot[10])
                             : c.path == "2ship2harkinian.json" ? "Game Settings"
                                                                : c.path;
                if (search && !ImStristr(r.row.name.c_str(), nullptr, m.query, nullptr))
                    continue;
                r.row.group = "Conflicts";
                r.row.help = "Choose which copy to keep. Both versions remain backed up.";
                r.row.value = c.queued ? "Restart to apply" : "Review conflict";
                r.row.disabled = !sync || c.queued;
                r.selection = -1;
                r.openChoices = r.needsConfirmation = true;
                if (c.canKeepLocal)
                    r.choices.emplace_back(0, "Keep this device’s copy");
                if (c.canUseCloud)
                    r.choices.emplace_back(1, "Use the iCloud copy");
                r.apply = [c](int useCloud) { TwoShipICloudSync_ChooseConflict(c.path, c.revision, useCloud != 0); };
                rows.push_back(std::move(r));
            }
            return;
        }
#endif
        auto& sec = menuEntries.at(q.first).sidebars.at(q.second);
        auto& updates = MenuInit::GetUpdateFuncs();
        if (updates.contains(q.first) && updates.at(q.first).contains(q.second))
            for (auto& fn : updates.at(q.first).at(q.second))
                fn();
        std::string group = q.second;
        for (auto& column : sec.columnWidgets)
            for (auto& item : column) {
                if (item.type == WIDGET_SEPARATOR_TEXT) {
                    group = item.name;
                    continue;
                }
                if (item.name.empty() || item.type == WIDGET_SEARCH || item.type == WIDGET_SEPARATOR)
                    continue;
                if (item.name == "Touch Appearance and Sticks" || item.name == "Assign Touch Buttons") {
                    fields(::MobileTouchFields(item.name == "Assign Touch Buttons"), search);
                    continue;
                }
                if (item.name == "Popout Menu" || item.name == "Popout Mod Menu Window" || item.name == "Popout Save Editor" ||
                    item.name == "Popout Bindings Window" || item.name == "Menu Controller Navigation" ||
                    item.name == "Cursor Always Visible" || item.name == "Search In Sidebar")
                    continue;
                if (search && (item.hideInSearch || !ImStristr(item.name.c_str(), nullptr, m.query, nullptr)))
                    continue;
                if (item.preFunc) {
                    item.ResetDisables();
                    item.preFunc(item);
                }
                if (item.isHidden)
                    continue;
                MobileRow r;
                r.row.name = item.name.substr(0, item.name.find(": %"));
                r.row.group = search ? q.second : group;
                r.widget = &item;
                r.section=q.second;
                if (item.options && item.options->tooltip)
                    r.row.help = item.options->tooltip;
                if (item.options)
                    TVWidgetControl(item, r);
                // Custom pages and backend pickers retain their original callbacks and current ranges.
                if (r.row.value == "Classic only") {
                    r.row.disabled = false;
                    r.row.value.clear();
                    r.row.help = item.options && item.options->tooltip ? item.options->tooltip : "";
                }
                if (item.type == WIDGET_VIDEO_BACKEND || item.type == WIDGET_AUDIO_BACKEND) {
                    const bool video = item.type == WIDGET_VIDEO_BACKEND;
                    const auto audio = Ship::Context::GetRawInstance()->GetAudio();
                    int current = video ? configWindowBackend : int(audio->GetCurrentAudioBackend());
                    r.openChoices = true;
                    r.selection = -1;
                    r.row.help = "Choose an available API. Restart to apply the change.";
                    if (video) {
                        for (auto [id, name] : availableWindowBackendsMap)
                            r.choices.emplace_back(id, name);
                    } else {
                        for (auto backend : *audio->GetAvailableAudioBackends())
                            if (audioBackendsMap.contains(backend))
                                r.choices.emplace_back(int(backend), audioBackendsMap.at(backend));
                    }
                    std::sort(r.choices.begin(), r.choices.end());
                    for (int i = 0; i < int(r.choices.size()); ++i)
                        if (r.choices[i].first == current) {
                            r.selection = i;
                            r.row.value = r.choices[i].second;
                        }
                    r.row.disabled = r.choices.size() < 2;
                    r.apply = [this, video, audio](int id) {
                        if (!video) {
                            audio->SetCurrentAudioBackend(static_cast<decltype(audio->GetCurrentAudioBackend())>(id));
                            return;
                        }
                        configWindowBackend = id;
                        auto cfg = Ship::Context::GetRawInstance()->GetConfig();
                        cfg->SetInt("Window.Backend.Id", id);
                        cfg->SetString("Window.Backend.Name", windowBackendsMap.at(id));
                        cfg->Save();
                        UpdateWindowBackendObjects();
                    };
                }
                if (!item.activeDisables.empty() || (item.options && item.options->disabled)) {
                    r.row.disabled = true;
                    if (!item.activeDisables.empty())
                        r.row.help = disabledMap.at(item.activeDisables.front()).reason;
                    else if (item.options && item.options->disabledTooltip && *item.options->disabledTooltip)
                        r.row.help = item.options->disabledTooltip;
                }
                if (item.type == WIDGET_WINDOW_BUTTON && (q.second == "HUD Editor" || q.second == "Cosmetic Editor")) {
                    auto w = Ship::Context::GetRawInstance()->GetWindow()->GetGui()->GetGuiWindow(item.windowName);
                    if (auto hud = std::dynamic_pointer_cast<HudEditorWindow>(w))
                        r.panel = [hud] { hud->DrawElement(); };
                    if (auto cosmetics = std::dynamic_pointer_cast<CosmeticEditorWindow>(w))
                        r.panel = [cosmetics] { cosmetics->DrawElement(); };
                    if (r.panel)
                        r.row.name = q.second;
                }
                if (item.type == WIDGET_WINDOW_BUTTON && item.name.starts_with("Popout") && !r.panel) {
                    auto win = Ship::Context::GetRawInstance()->GetWindow()->GetGui()->GetGuiWindow(item.windowName);
                    if (win) {
                        r.row.name = item.windowName;
                        r.panel = [win] { win->DrawElement(); };
 
                    }
                }
                rows.push_back(std::move(r));
            }
    };
    auto page = pages[pi];
    if (m.search) {
        if (*m.query)
            for (auto& tab : catalog)
                for (auto& q : tab)
                    widgets(q, true);
    } else if (page.first.empty()) {
        if (!TVSave::Loaded()) {
            MobileRow r;
            r.row = { "Load a save first", "", "Enter gameplay to edit the active slot.", "Save Editor", -1, true };
            rows.push_back(r);
        } else if (m.saveGroup.empty()) {
            for (auto& n : TVSave::Categories()) {
                MobileRow r;
                r.row = { n, "", "Edit the loaded game. Save in-game to keep changes.", "Save Editor" };
                r.action = [n] {
                    m.saveGroup = n;
                    m.resetDetail();
                };
                rows.push_back(r);
            }
        } else {
            MobileRow back;
            back.row = { "Back to categories", "", "", "Save Editor" };
            back.action = [] {
                m.saveGroup.clear();
                m.resetDetail();
            };
            rows.push_back(back);
            if (m.saveGroup == "Advanced") {
                for (auto n : { "Player Diagnostics", "Reg Editor", "Flags", "Heart Flags" }) {
                    MobileRow r;
                    r.row = { n, "", "", "Advanced" };
                    r.action = [n] {
                        m.saveGroup = n;
                        m.resetDetail();
                    };
                    rows.push_back(r);
                }
            } else
                for (auto& f : TVSave::Fields(m.saveGroup)) {
                    MobileRow r;
                    r.save = true;
                    r.row = { f.name, f.value, f.help, f.group };
                    r.selection = f.choices.empty() ? f.current : f.selection;
                    r.choices = std::move(f.choices);
                    r.apply = std::move(f.write);
                    r.rename = std::move(f.rename);
                    r.format = f.display ? f.display : [units = f.units](int n) {
                        return units == 1 ? std::to_string(n) : fmt::format("{:.2f}", double(n) / units);
                    };
                    r.low = f.low;
                    r.high = f.high;
                    if (f.toggle)
                        r.row.toggle = f.selection;
                    if (r.apply && r.choices.empty())
                        r.row.value = r.format(f.current);
                    rows.push_back(std::move(r));
                }
        }
    } else if (page.second == "Controller HUD") {
        for (auto& o : TVSettings::ControllerHudOptions()) {
            MobileRow r;
            r.row.name = o.name;
            r.row.group = page.second;
            r.selection = o.selected;
            r.apply = o.set;
            if (o.values.size() == 2 && o.values[0] == "Off" && o.values[1] == "On")
                r.row.toggle = o.selected;
            for (int i = 0; i < int(o.values.size()); ++i)
                r.choices.emplace_back(i, o.values[i]);
            if (o.selected >= 0 && o.selected < int(o.values.size()))
                r.row.value = o.values[o.selected];
            rows.push_back(std::move(r));
        }
    } else if (page.second == "Mod Menu") {
        widgets(page, false);
        for (bool enabled : { true, false }) {
            const auto& packs = ::GetModFiles(enabled);
            for (int j = 0; j < int(packs.size()); ++j) {
                int i = enabled ? int(packs.size()) - 1 - j : j;
                auto file = packs[i];
                MobileRow r;
                r.row.name = file;
                r.row.group = enabled ? "Enabled packs" : "Disabled packs";
                r.row.value = enabled ? "Priority #" + std::to_string(j + 1) : "Disabled";
                r.row.help = "Higher priority overrides lower priority. Restart to apply.";
                if (enabled) {
                    if (j)
                        r.choices.emplace_back(int(TVPackAction::Later), "Move Up");
                    if (i)
                        r.choices.emplace_back(int(TVPackAction::Earlier), "Move Down");
                    r.choices.emplace_back(int(TVPackAction::Disable), "Disable");
                } else
                    r.choices.emplace_back(int(TVPackAction::Enable), "Enable");
                r.selection = -1;
                r.apply = [file](int n) { ::TVChangeMod(file, static_cast<TVPackAction>(n)); };
                rows.push_back(std::move(r));
            }
        }
    } else {
        if (page.second == "Controls") {
            const auto port = m.bindings.port;
            auto gyro = MobileGyro::Options(port);
            MobileRow source;
            source.row = { "Gyro Source", gyro.current, "Choose the motion source for this controller port.",
                           "Motion" };
            source.row.disabled = !gyro.enabled;
            source.openChoices = true;
            source.selection = gyro.selected;
            source.apply = std::move(gyro.choose);
            for (int i = 0; i < int(gyro.labels.size()); ++i)
                source.choices.emplace_back(i, gyro.labels[i]);
            rows.push_back(std::move(source));
            MobileRow enabled;
            enabled.row = { "Enable Gyro", "", "Allow motion input on this controller port.", "Motion" };
            enabled.row.toggle = gyro.enabled;
            enabled.apply = [port](int value) { MobileGyro::SetEnabled(port, value != 0); };
            rows.push_back(std::move(enabled));
            if (gyro.enabled && gyro.calibrationAvailable) {
                for (auto axis : { "Horizontal", "Vertical" }) {
                    MobileRow gain;
                    auto key = gyro.calibrationKey + "." + axis;
                    int amount = CVarGetInteger(key.c_str(), 100);
                    gain.row = { std::string(axis) + " Sensitivity", std::to_string(amount) + "%", "", "Motion" };
                    gain.panel = [key, amount]() mutable {
                        ImGui::SetNextItemWidth(-1);
                        bool changed = ImGui::SliderInt("##sensitivity", &amount, 0, 300, "%d%%",
                                                        ImGuiSliderFlags_NoInput | ImGuiSliderFlags_AlwaysClamp);
                        if (ImGui::Button("Reset to Default")) {
                            amount = 100;
                            changed = true;
                        }
                        if (changed) {
                            CVarSetInteger(key.c_str(), amount);
                            Ship::Context::GetRawInstance()->GetConsoleVariables()->Save();
                        }
                    };
                    rows.push_back(std::move(gain));
                }
                MobileRow calibration;
                calibration.row = { "Recalibrate Gyro", "", "Keep the selected device still during calibration.",
                                    "Motion" };
                calibration.panel = [port] {
                    if (ImGui::Button("Recalibrate Gyro"))
                        MobileGyro::Recalibrate(port);
                };
                rows.push_back(std::move(calibration));
            }
            std::vector<TVControl> c;
            m.bindings.rows(c);
            for (auto& r : c)
                from(std::move(r));
            MobileRow extra;
            extra.row = { "Additional controller settings", "", "Rumble, sensitivity and advanced mappings.",
                          "Controllers" };
            extra.panel = [] {
                auto w = Ship::Context::GetRawInstance()->GetWindow()->GetGui()->GetGuiWindow("2S2H Input Editor");
                if (auto editor = std::dynamic_pointer_cast<BenInputEditorWindow>(w))
                    editor->DrawFullContents();
            };
            rows.push_back(std::move(extra));
        }
        widgets(page, false);
    }
    ImGui::Separator();
    const float paneHeight = std::max(2 * u, ImGui::GetContentRegionAvail().y - u * 1.6f);
    // As in SOH, full editors get the whole working area, not a duplicate
    // selector at left and a cramped version of the editor at right.
    const bool editor =
        !m.search && rows.size() == 1 && rows.front().widget &&
        (rows.front().panel || (rows.front().widget->type == WIDGET_CUSTOM &&
                                (page.first == "Rando" || page.second == "Presets" || page.second == "Warp Point")));
    if (editor) {
        ImGui::BeginChild("MobileEditor", { 0, paneHeight }, ImGuiChildFlags_None);
        ImGui::PushID(page.second.c_str());
        ImGui::PushTextWrapPos(0);
        auto& r = rows.front();
        ImGui::BeginDisabled(r.row.disabled);
 
        if (r.panel)
            r.panel();
        else {
            auto item = *r.widget;
            item.sameLine = false;
            MenuDrawItem(item, ImGui::GetContentRegionAvail().x, theme);
        }
        ImGui::EndDisabled();
        ImGui::PopTextWrapPos();
        ImGui::PopID();
        MobilePan();
        if (!ImGui::GetIO().WantTextInput && !ImGui::IsAnyItemActive() &&
            !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup) &&
            ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false))
            closeMenu();
        ImGui::EndChild();
    } else {
        std::string paneKey = !m.search && (page.first=="Rando" || m.tab==TVTools) ? pageKey(page)+"/"+m.randoGroup : "";
        if(!paneKey.empty() && paneKey!=m.lastRandoPane) ImGui::SetNextWindowScroll({-1,0});
        m.lastRandoPane=paneKey;
        const ImVec2 paneOrigin = ImGui::GetCursorScreenPos();
        ImGui::BeginChild("Options", { width * .505f, paneHeight }, ImGuiChildFlags_None);
        std::string group;
        MobileRow* chosen = nullptr;
        auto rowKey = [&](int i) {
            const auto& r = rows[i];
            return pageKey(page) + "/" + m.saveGroup + "/" + r.row.group + "/" + r.row.name + "##" + std::to_string(i);
        };
        bool returning=!m.restoreRandoRow.empty();
        if(returning){m.selected=std::move(m.restoreRandoRow);m.restoreRandoRow.clear();}
        int index = 0;
        while (index < int(rows.size()) && m.selected != rowKey(index))
            ++index;
        if (index == int(rows.size()))
            index = 0;
        bool focusRow = returning, enter = false;
        if (!capturing && !ImGui::GetIO().WantTextInput && !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup)) {
            if (ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false)) {
                if (!m.confirm.empty()) {
                    m.confirm.clear();
                } else if (m.inDetail) {
                    m.inDetail = m.focusDetail = false;
                    focusRow = true;
                    m.confirm.clear();
                } else if (!m.search && !m.randoHistory.empty()) {
                    m.randoBack();
                } else if (m.search) {
                    m.search = false;
                    m.resetDetail();
                } else
                    closeMenu();
                ImGui::NavMoveRequestCancel();
            } else if (!m.inDetail && !rows.empty()) {
                int step =
                    int(ImGui::IsKeyPressed(ImGuiKey_GamepadDpadDown) ||
                        ImGui::IsKeyPressed(ImGuiKey_GamepadLStickDown)) -
                    int(ImGui::IsKeyPressed(ImGuiKey_GamepadDpadUp) || ImGui::IsKeyPressed(ImGuiKey_GamepadLStickUp));
                if (step) {
                    index = std::clamp(index + step, 0, int(rows.size()) - 1);
                    m.selected = rowKey(index);
                    focusRow = true;
                    m.confirm.clear();
                    m.draft.clear();
                    ImGui::NavMoveRequestCancel();
                }
                enter = ImGui::IsKeyPressed(ImGuiKey_GamepadFaceDown, false) ||
                        ImGui::IsKeyPressed(ImGuiKey_GamepadDpadRight, false);
            }
        }
        for (int i = 0; i < int(rows.size()); ++i) {
            auto& r = rows[i];
            if (group != r.row.group) {
                group = r.row.group;
                ImGui::TextDisabled("%s", group.c_str());
            }
            std::string k =
                pageKey(page) + "/" + m.saveGroup + "/" + r.row.group + "/" + r.row.name + "##" + std::to_string(i);
            if (m.selected.empty())
                m.selected = k;
            ImGui::PushID(i);
            auto pos = ImGui::GetCursorScreenPos();
            float w = ImGui::GetContentRegionAvail().x, rh = 2.55f * u;
            bool click = cell(k.c_str(), { w, rh }, m.selected == k, false, true);
            if (focusRow && i == index) {
                ImGui::SetWindowFocus();
                ImGui::SetFocusID(ImGui::GetItemID(), ImGui::GetCurrentWindow());
                if (!ImGui::IsItemVisible())
                    ImGui::SetScrollHereY(.5f);
            }
            ImGui::PopID();
            auto color = r.row.disabled ? muted : paper;
            const char* icon=MobileRowIcon(r,r.section.empty()?(m.search?r.row.group:page.second):r.section);
            bool toggle = r.row.toggle >= 0;
            std::string sub = r.row.disabled ? "Unavailable" : toggle ? "" : r.row.value;
            label(icon, { pos.x + .28f * u, pos.y + rh * .5f }, 1.45f * u, u * 1.08f, color, true);
            label(r.row.name, { pos.x + 2 * u, pos.y + rh * (sub.empty() ? .5f : .32f) },
                  std::max(u, w - (toggle ? 7.6f : 2.5f) * u), .97f * u, color);
            if (!sub.empty())
                label(sub, { pos.x + 2 * u, pos.y + rh * .75f }, w - 2.6f * u, .7f * u, muted);
            if (toggle)
                pill({ pos.x + w - 5.2f * u, pos.y + .65f * u }, u, r.row.toggle != 0);
            if ((click || (enter && index == i)) && !capturing) {
                m.selected = k;
                m.draft.clear();
                m.confirm.clear();
                if (r.row.disabled) {
                } else if (r.row.toggle >= 0 && r.apply)
                    r.apply(!r.row.toggle);
                else if (!r.row.disabled && !r.save && r.selection >= 0 && r.choices.size() == 2 && r.apply &&
                         !r.needsConfirmation && !r.openChoices)
                    r.apply(r.choices[1 - r.selection].first);
                else if (!r.widget && r.action)
                    r.action();
                else if (!r.row.disabled) {
                    m.inDetail = true;
                    m.focusDetail = enter || ImGui::GetIO().NavVisible;
                }
            }
            if (m.selected == k)
                chosen = &r;
        }
        if (!chosen && !rows.empty()) {
            m.selected.clear();
            chosen = &rows.front();
        }
        MobilePan();
        ImGui::EndChild();
        const float dividerX = paneOrigin.x + width * .52f;
        ImGui::GetWindowDrawList()->AddLine({ dividerX, paneOrigin.y }, { dividerX, paneOrigin.y + paneHeight },
                                            IM_COL32(255, 255, 255, 75), 1.5f);
        ImGui::SameLine(0, width * .035f);
        std::string detailKey=paneKey.empty()?"":paneKey+"/"+m.selected;
        if(!detailKey.empty() && detailKey!=m.lastRandoDetail)ImGui::SetNextWindowScroll({-1,0});
        m.lastRandoDetail=detailKey;
        ImGui::BeginChild("Detail", { 0, paneHeight }, ImGuiChildFlags_None);
        if (capturing)
            ImGui::TextWrapped("Press the controller input to bind. Capture times out automatically.");
        else if (chosen) {
            auto& r = *chosen;
            auto dp = ImGui::GetCursorScreenPos();
            float dw = ImGui::GetContentRegionAvail().x;
            label(MobileRowIcon(r,r.section.empty()?(m.search?r.row.group:page.second):r.section), { dp.x, dp.y + 1.6f * u }, 3 * u, 2.35f * u,
                  white, true);
            label(r.row.name, { dp.x + 3.6f * u, dp.y + 1.6f * u }, std::max(u, dw - 3.7f * u), 1.39f * u, white);
            ImGui::Dummy({ 0, 3.2f * u });
            ImGui::Separator();
            if (!r.row.help.empty())
                ImGui::TextWrapped("%s", r.row.help.c_str());
            ImGui::BeginDisabled(r.row.disabled);
            if (m.focusDetail) {
                ImGui::SetWindowFocus();
                ImGui::SetKeyboardFocusHere();
            }
            if (r.panel) {
                r.panel();
            } else if (r.rename) {
                if (m.draft != m.selected) {
                    snprintf(m.name, sizeof(m.name), "%s", r.row.value.c_str());
                    m.draft = m.selected;
                }
                ImGui::InputText("##name", m.name, sizeof(m.name));
                if (ImGui::Button("Apply name")) {
                    r.rename(m.name);
                    m.draft.clear();
                }
                ImGui::SameLine();
                if (ImGui::Button("Cancel"))
                    m.draft.clear();
            } else if (r.row.toggle >= 0 && r.apply) {
                // SOH switches are changed directly in the list; no second, competing switch.
            } else if (!r.choices.empty()) {
                for (int i = 0; i < int(r.choices.size()); ++i) {
                    auto& [v, label] = r.choices[i];
                    ImGui::PushID(i);
                    if (m.focusDetail && r.selection == i)
                        ImGui::SetKeyboardFocusHere();
                    if (MobileCell(label.c_str(), r.selection == i, u) && r.apply) {
                        if ((r.needsConfirmation && r.openChoices) || label == "Disable" ||
                            label.starts_with("Remove "))
                            m.confirm = std::to_string(v);
                        else
                            r.apply(v);
                    }
                    ImGui::PopID();
                }
                if (!m.confirm.empty()) {
                    if (ImGui::Button("Confirm")) {
                        r.apply(std::stoi(m.confirm));
                        m.confirm.clear();
                    }
                    ImGui::SameLine();
                    if (ImGui::Button("Cancel"))
                        m.confirm.clear();
                }
            } else if (!r.options.empty()) {
                for (int i = 0; i < int(r.options.size()); ++i) {
                    auto& opt = r.options[i];
                    ImGui::PushID(i);
                    if (MobileCell(opt.name.c_str(), opt.selected != 0, u) && opt.set)
                        opt.set(!opt.selected);
                    ImGui::PopID();
                }
            } else if (r.setNumber) {
                ImGui::TextUnformatted(r.row.value.c_str());
                double v = r.number;
                ImGui::SetNextItemWidth(-1);
                // Keep ImGui's drag, focus and gamepad semantics. Draw a track rather
                // than the default framed field, and never enter text-input mode.
                for(auto color:{ImGuiCol_FrameBg,ImGuiCol_FrameBgHovered,ImGuiCol_FrameBgActive,
                                ImGuiCol_SliderGrab,ImGuiCol_SliderGrabActive,ImGuiCol_Border})
                    ImGui::PushStyleColor(color,IM_COL32(0,0,0,0));
                const double step=r.increment>0?r.increment:1.;
                int ticks=int(std::clamp(std::ceil((r.maximum-r.minimum)/step),1.,double(INT_MAX-1)));
                int tick=int(std::clamp(std::round((v-r.minimum)/step),0.,double(ticks)));
                if(ImGui::SliderInt("##value",&tick,0,ticks," ",ImGuiSliderFlags_NoInput|ImGuiSliderFlags_AlwaysClamp)){
                    v=std::clamp(r.minimum+tick*step,r.minimum,r.maximum);r.setNumber(v);
                }
                ImGui::PopStyleColor(6);
                auto a=ImGui::GetItemRectMin(),b=ImGui::GetItemRectMax();auto* dl=ImGui::GetWindowDrawList();
                float radius=std::min(u*.44f,(b.x-a.x)*.25f), y=(a.y+b.y)*.5f;
                float left=a.x+radius+2,right=b.x-radius-2;
                float x=left+std::max(0.f,right-left)*float(tick)/ticks;
                dl->AddLine({left,y},{right,y},IM_COL32(190,174,208,175),u*.23f);
                const ImU32 fillColor = ImGui::GetColorU32(ImLerp(accent, ImVec4(1, 1, 1, 1), 0.25f));
                dl->AddLine({left,y},{x,y},fillColor,u*.23f);
                dl->AddCircleFilled({x,y},radius,IM_COL32_WHITE,24);
                if(r.row.name!="Menu Scale"){
                const auto half = (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * .5f;
                if (ImGui::Button("-", { half, 2 * u }))
                    r.setNumber(r.number - r.increment);
                ImGui::SameLine();
                if (ImGui::Button("+", { half, 2 * u }))
                    r.setNumber(r.number + r.increment);
                }
                if (r.showReset && MobileCell("Reset to default", false, u))
                    r.setNumber(r.resetNumber);
            } else if (r.action && r.widget) {
                if (MobileCell(r.row.name.c_str(), false, u))
                    r.action();
            } else if (r.save && r.apply) {
                if (m.draft != m.selected) {
                    m.amount = r.selection;
                    m.draft = m.selected;
                }
                ImGui::TextUnformatted(r.format(m.amount).c_str());
                ImGui::SetNextItemWidth(-1);
                ImGui::SliderInt("##amount", &m.amount, r.low, r.high, " ",
                                 ImGuiSliderFlags_NoInput | ImGuiSliderFlags_AlwaysClamp);
                if (ImGui::Button("-"))
                    m.amount = std::max(r.low, m.amount - 1);
                ImGui::SameLine();
                if (ImGui::Button("+"))
                    m.amount = std::min(r.high, m.amount + 1);
                if (ImGui::Button("Apply")) {
                    r.apply(m.amount);
                    m.draft.clear();
                }
                ImGui::SameLine();
                if (ImGui::Button("Cancel"))
                    m.draft.clear();
            } else if (r.widget) {
                auto item = *r.widget;
                item.sameLine = false;
                MenuDrawItem(item, std::max(1.f, ImGui::GetContentRegionAvail().x - 8), theme);
            } else if (!r.row.value.empty())
                ImGui::TextWrapped("%s", r.row.value.c_str());
            ImGui::EndDisabled();
        } else
            ImGui::TextWrapped("%s", m.search ? "Type a setting name to search." : "No settings available.");
        MobilePan();
        m.focusDetail = false;
        ImGui::EndChild();
    }
    auto footer = ImGui::GetCursorScreenPos();
    label("L / R: tabs      ZL / ZR: sub-tabs      D-pad: navigate      A: select      B: back",
          { footer.x, footer.y + .7f * u }, width, .76f * u, muted, true);
    ImGui::End();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();
}
