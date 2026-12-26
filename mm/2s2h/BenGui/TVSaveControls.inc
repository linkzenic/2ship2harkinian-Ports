// Included in the native settings adapter. Build only the current game-thread
// page. Screen snapshots copy strings, not callbacks or engine addresses.
struct TVSaveNavigation {
    std::string category, identity;
    int index = 0;
    int pending = 0;
    int first = 0;
    TVSave::Session session{};
    bool active = false;

    static bool advanced(const std::string& name) {
        return name=="Reg Editor" || name=="Flags" || name=="Heart Flags" || name=="Player Diagnostics";
    }
    void parent() {
        if (advanced(category)) { category="Advanced"; cancel(); index=0; }
        else back();
    }
    bool naming=false;
    std::string originalName;
    void back() {
        if (naming) TVSettings::CancelNameEntry();
        naming=false;
        category.clear();
        identity.clear();
        index = 0;
        active = false;
    }
    void cancel() {
        identity.clear();
        active = false;
    }
    static std::string format(int value, int units) {
        return units == 1 ? std::to_string(value) : fmt::format("{:.2f}", double(value) / units);
    }
    void rows(std::vector<TVControl>& list) {
        auto categories = TVSave::Categories();
        if (session != TVSave::CurrentSession()) {
            back();
            return;
        }
        if (!TVSave::Loaded() || (!advanced(category) && std::find(categories.begin(), categories.end(), category) == categories.end())) {
            back();
            return;
        }
        list.clear();
        TVControl backRow;
        backRow.row = { "Back to Save Editor", category, "B also returns to the categories.", "Save Editor" };
        if (advanced(category)) backRow.row.name="Back to Advanced";
        backRow.action = [this] { parent(); };
        list.emplace_back(std::move(backRow));
        if (category=="Advanced") {
            for (const char* title:{"Player Diagnostics","Reg Editor","Flags","Heart Flags"}) {
                TVControl link; link.row={title,"Open","Advanced game data. Changes can affect progression.","Advanced"};
                link.action=[this,title]{category=title;index=0;cancel();};list.push_back(std::move(link));
            }
            return;
        }
        for (auto& field : TVSave::Fields(category)) {
            TVControl c;
            auto& r = c.row;
            r.name = std::move(field.name);
            r.group = std::move(field.group);
            r.value = std::move(field.value);
            r.help = std::move(field.help);
            c.selection = field.selection;
            c.choices = std::move(field.choices);
            c.apply = std::move(field.write);
            c.needsConfirmation = true;
            if (field.rename) {
                if (naming && originalName!=r.value) {
                    TVSettings::CancelNameEntry();
                    naming=false;
                }
                if (naming) {
                    std::string text;
                    bool accepted=false;
                    if (TVSettings::PollNameEntry(text,accepted)) {
                        naming=false;
                        if (accepted && text!=originalName) field.rename(text);
                    }
                }
                c.action=[this,name=r.value] {
                    if (naming) return;
                    naming=true;
                    originalName=name;
                    TVSettings::BeginNameEntry(name);
                };
            } else if (field.toggle) {
                r.toggle=c.selection;
                r.help="A switches this setting.";
            } else if (!c.apply) {
                r.disabled = true;
                if (r.help.empty())
                    r.help = "Read-only game information.";
            } else if (c.choices.empty()) {
                auto low = field.low, high = field.high, units = field.units;
                auto show=field.display;
                if (!show) show=[units](int n){return format(n,units);};
                r.value=show(field.current);
                r.range = { show(low), show(high), 0. };
                c.stepMedium=field.medium; c.stepLarge=field.large; c.movingClock=field.movingClock;
                c.selection = field.current;
                r.range.fraction = high > low ? std::clamp(double(field.current - low) / (high - low), 0., 1.) : 0.;
                c.adjust = [this, low, high, show](int delta, TVSettings::Row& row) {
                    pending = std::clamp(pending + delta, low, high);
                    row.range.fraction = high > low ? double(pending - low) / (high - low) : 0.;
                    row.value = show(pending);
                };
                if (high <= low)
                    r.disabled = true;
            }
            if (!r.disabled && r.help.empty())
                r.help = "A to edit. Only A on the right applies your change. B cancels.";
            list.push_back(std::move(c));
        }
    }

    // Rebuild the callback every frame, and invalidate a pending edit if its
    // target (slot, form, scene, register group, etc.) or source value changes.
    void handle(TVControl& c, TVSettings::Screen& screen, int selected, int upDown, int leftRight, bool ok,
                bool backPressed, int jump) {
        screen.savePage = true;
        auto& row = c.row;
        const auto id = fmt::format("{}:{}:{}:{}:{}:{}", category, selected, row.group, row.name, c.movingClock ? "" : row.value, row.help);
        if (active && (identity != id || row.disabled || !c.apply)) {
            cancel();
            return;
        }
        if (!active) {
            if (backPressed) {
                parent();
                return;
            }
            if (row.disabled)
                return;
            if (row.toggle>=0 && c.apply && (ok || leftRight)) {
                c.apply(ok ? !row.toggle : leftRight>0); return;
            }
            if (c.action && ok) {
                c.action();
                return;
            }
            if (!c.apply || !(ok || leftRight > 0))
                return;
            identity = id;
            first = pending = c.selection;
            active = true;
        } else if (backPressed) {
            cancel();
            return;
        } else if (ok) {
            // Do not dispatch an unchanged value or write from a stale game context.
            if (TVSave::Loaded() && session == TVSave::CurrentSession() && pending != first) {
                if (c.adjust)
                    c.apply(pending);
                else if (pending >= 0 && size_t(pending) < c.choices.size())
                    c.apply(c.choices[pending].first);
            }
            cancel();
            return;
        } else if (c.adjust) {
            c.adjust(leftRight + c.stepMedium * upDown + c.stepLarge * jump, row);
        } else {
            pending = std::clamp(pending + upDown + 10 * jump, 0, int(c.choices.size()) - 1);
        }
        screen.editing = active;
        if (c.adjust) {
            c.adjust(0, row);
            row.help = c.movingClock ? "← / →  One minute     ↑ / ↓  15 minutes     ZL / ZR  One hour. A applies; B cancels."
                : row.name=="Current Hearts" ? "← / →  Quarter heart     ↑ / ↓  One heart. A applies; B cancels."
                : fmt::format("← / →  One step     ↑ / ↓  {} steps     ZL / ZR  {} steps. A applies; B cancels.",c.stepMedium,c.stepLarge);
        } else {
            for (const auto& [_, label] : c.choices)
                screen.choices.push_back(label);
            screen.choice = pending;
            screen.applied = first;
            row.help = "A applies the highlighted value. B cancels. ZL / ZR move by ten entries.";
        }
    }
};
