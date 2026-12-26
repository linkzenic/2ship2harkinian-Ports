// Included in the native settings adapter. Build only the current game-thread
// page. Screen snapshots copy strings, not callbacks or engine addresses.
struct TVSaveNavigation {
    std::string category, identity;
    int index = 0;
    int pending = 0;
    int first = 0;
    TVSave::Session session{};
    bool active = false;

    void back() {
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
        if (!TVSave::Loaded() || std::find(categories.begin(), categories.end(), category) == categories.end()) {
            back();
            return;
        }
        list.clear();
        TVControl backRow;
        backRow.row = { "Back to Save Editor", category, "B also returns to the categories.", "Save Editor" };
        backRow.action = [this] { back(); };
        list.emplace_back(std::move(backRow));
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
            if (!c.apply) {
                r.disabled = true;
                if (r.help.empty())
                    r.help = "Read-only game information.";
            } else if (c.choices.empty()) {
                auto low = field.low, high = field.high, units = field.units;
                r.range = { format(low, units), format(high, units), 0. };
                c.selection = field.current;
                r.range.fraction = high > low ? std::clamp(double(field.current - low) / (high - low), 0., 1.) : 0.;
                c.adjust = [this, low, high, units](int delta, TVSettings::Row& row) {
                    pending = std::clamp(pending + delta, low, high);
                    row.range.fraction = high > low ? double(pending - low) / (high - low) : 0.;
                    row.value = format(pending, units);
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
        const auto id = fmt::format("{}:{}:{}:{}:{}:{}", category, selected, row.group, row.name, row.value, row.help);
        if (active && (identity != id || row.disabled || !c.apply)) {
            cancel();
            return;
        }
        if (!active) {
            if (backPressed) {
                back();
                return;
            }
            if (row.disabled)
                return;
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
            c.adjust(leftRight + 10 * upDown + 100 * jump, row);
        } else {
            pending = std::clamp(pending + upDown + 10 * jump, 0, int(c.choices.size()) - 1);
        }
        screen.editing = active;
        if (c.adjust) {
            c.adjust(0, row);
            row.help = "← / →  One step     ↑ / ↓  Ten steps     ZL / ZR  100 steps. Changes are not applied until you "
                       "press A.";
        } else {
            for (const auto& [_, label] : c.choices)
                screen.choices.push_back(label);
            screen.choice = pending;
            screen.applied = first;
            row.help = "A applies the highlighted value. B cancels. ZL / ZR move by ten entries.";
        }
    }
};
