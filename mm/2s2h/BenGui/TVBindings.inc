// Native tvOS controller assignments. Poll on the game thread, never in UIKit.
struct TVBindings {
    uint8_t port = 0;
    std::function<bool()> capture;
    double deadline = 0, releasedAt = 0;
    bool armed = false, draining = false;

    bool held() const {
        const auto pads = Ship::Context::GetRawInstance()
                              ->GetControlDeck()
                              ->GetConnectedPhysicalDeviceManager()
                              ->GetConnectedSDLGamepadsForPort(port);
        for (auto [id, pad] : pads) {
            if (!pad)
                continue;
            for (int i = 0; i < SDL_CONTROLLER_BUTTON_MAX; ++i)
                if (SDL_GameControllerGetButton(pad, SDL_GameControllerButton(i)))
                    return true;
            for (int i = 0; i < SDL_CONTROLLER_AXIS_MAX; ++i)
                if (std::abs(int(SDL_GameControllerGetAxis(pad, SDL_GameControllerAxis(i)))) > 18000)
                    return true;
        }
        return false;
    }

    bool poll() {
        if (!capture && !draining)
            return false;
        double now = ImGui::GetTime();
        if (draining) {
            if (!held() || now > deadline)
                draining = false;
        } else if (now >= deadline || ImGui::IsKeyPressed(ImGuiKey_Escape, false) || (armed && held() && capture())) {
            capture = {};
            draining = true;
            deadline = now + 1;
        } else if (!armed) {
            if (held())
                releasedAt = now;
            else if (now - releasedAt > .25) {
                armed = true;
                deadline = now + 7;
            }
        }
        return true;
    }

    static std::string label(std::string name) {
        // The desktop editor uses Font Awesome glyphs that UIKit cannot render.
        if (name == ICON_FA_BARS)
            return "Start";
        for (auto [icon, word] : { std::pair{ ICON_FA_ARROW_LEFT, "Left" },
                                   { ICON_FA_ARROW_RIGHT, "Right" },
                                   { ICON_FA_ARROW_UP, "Up" },
                                   { ICON_FA_ARROW_DOWN, "Down" } }) {
            if (name.ends_with(icon))
                return name.substr(0, name.size() - std::strlen(icon)) + word;
        }
        return name.empty() ? "Controller input" : name;
    }

    template <class Map>
    void binding(std::vector<TVControl>& rows, const char* group, const char* title, const Map& mappings,
                 std::function<bool(std::string)> bind, std::function<void(std::string)> remove) {
        std::vector<std::pair<std::string, std::string>> entries;
        for (const auto& [id, m] : mappings) {
            if (m && m->GetMappingType() == MAPPING_TYPE_GAMEPAD)
                entries.emplace_back(label(m->GetPhysicalInputName()), id);
        }
        std::sort(entries.begin(), entries.end());
        TVControl c;
        c.row.name = title;
        c.row.group = group;
        for (auto& [name, id] : entries) {
            if (!c.row.value.empty())
                c.row.value += "  /  ";
            c.row.value += name;
        }
        if (entries.empty())
            c.row.value = "Unbound";
        c.row.help = "A or Right opens actions. Remove Right Stick from C-buttons for Free Look. Keep the camera "
                     "directions assigned.";
        c.needsConfirmation = true;
        c.selection = -1;
        c.choices.emplace_back(0, entries.empty() ? "Bind Input" : "Add Binding");
        for (int i = 0; i < int(entries.size()); ++i) {
            c.choices.emplace_back(i + 1, "Replace " + entries[i].first);
            c.choices.emplace_back(-1 - i, "Remove " + entries[i].first);
        }
        c.apply = [this, entries, bind, remove](int action) {
            if (action < 0) {
                remove(entries.at(-1 - action).second);
                Ship::Context::GetRawInstance()->GetConsoleVariables()->Save();
                return;
            }
            const auto id = action ? entries.at(action - 1).second : std::string{};
            capture = [bind, id] { return bind(id); };
            armed = false;
            releasedAt = ImGui::GetTime();
            deadline = releasedAt + 8;
        };
        rows.push_back(std::move(c));
    }

    void rows(std::vector<TVControl>& rows) {
        TVControl player;
        player.row = { "Controller Port", "Port " + std::to_string(port + 1),
                       "Port 1 controls Link. Choose a port to edit its assignments.", "Bindings" };
        for (int i = 0; i < 4; ++i)
            player.choices.emplace_back(i, "Port " + std::to_string(i + 1));
        player.selection = port;
        player.apply = [this](int n) { port = uint8_t(n); };
        rows.push_back(std::move(player));
        const auto pad = Ship::Context::GetRawInstance()->GetControlDeck()->GetControllerByPort(port);
        if (!pad)
            return;
        if (!port && ControllerHud_GetStyle() != CONTROLLER_HUD_ORIGINAL) {
            const char* key = "gHudEditor.Controller.UsePresetBindings";
            bool on = CVarGetInteger(key, 1);
            TVControl preset;
            preset.row = { "Match Controller Buttons to HUD", on ? "On" : "Off",
                           "Turn off to use your own button assignments instead of the Controller HUD preset. Your HUD "
                           "layout stays the same.",
                           "Bindings", int(on) };
            preset.apply = [key](int n) {
                CVarSetInteger(key, n);
                Ship::Context::GetRawInstance()->GetConsoleVariables()->Save();
            };
            rows.push_back(std::move(preset));
        }
        auto button = [&](const char* group, const char* title, CONTROLLERBUTTONS_T mask) {
            auto btn = pad->GetButton(mask);
            if (!btn)
                return;
            binding(
                rows, group, title, btn->GetAllButtonMappings(),
                [btn, mask](std::string id) { return btn->AddOrEditButtonMappingFromRawPress(mask, id); },
                [btn](std::string id) {
                    if (btn->GetAllButtonMappings().contains(id))
                        btn->ClearButtonMapping(id);
                });
        };
        button("C-Buttons", "C-Up", BTN_CUP);
        button("C-Buttons", "C-Down", BTN_CDOWN);
        button("C-Buttons", "C-Left", BTN_CLEFT);
        button("C-Buttons", "C-Right", BTN_CRIGHT);
        auto stick = [&](auto axis, const char* group, const char* prefix) {
            if (!axis)
                return;
            for (auto [dir, name] : { std::pair{ Ship::UP, "Up" },
                                      { Ship::DOWN, "Down" },
                                      { Ship::LEFT, "Left" },
                                      { Ship::RIGHT, "Right" } }) {
                binding(
                    rows, group, (std::string(prefix) + name).c_str(), axis->GetAllAxisDirectionMappingByDirection(dir),
                    [axis, dir](std::string id) { return axis->AddOrEditAxisDirectionMappingFromRawPress(dir, id); },
                    [axis, dir](std::string id) {
                        if (axis->GetAllAxisDirectionMappingByDirection(dir).contains(id))
                            axis->ClearAxisDirectionMapping(dir, id);
                    });
            }
        };
        stick(pad->GetRightStick(), "Camera", "Right Stick ");
        button("Buttons", "A", BTN_A);
        button("Buttons", "B", BTN_B);
        button("Buttons", "Start", BTN_START);
        button("Buttons", "Z", BTN_Z);
        button("Buttons", "L", BTN_L);
        button("Buttons", "R", BTN_R);
        button("D-Pad", "D-Pad Up", BTN_DUP);
        button("D-Pad", "D-Pad Down", BTN_DDOWN);
        button("D-Pad", "D-Pad Left", BTN_DLEFT);
        button("D-Pad", "D-Pad Right", BTN_DRIGHT);
        stick(pad->GetLeftStick(), "Movement", "Left Stick ");
        button("Ocarina", "Note D4", BTN_CUSTOM_OCARINA_NOTE_D4);
        button("Ocarina", "Note F4", BTN_CUSTOM_OCARINA_NOTE_F4);
        button("Ocarina", "Note A4", BTN_CUSTOM_OCARINA_NOTE_A4);
        button("Ocarina", "Note B4", BTN_CUSTOM_OCARINA_NOTE_B4);
        button("Ocarina", "Note D5", BTN_CUSTOM_OCARINA_NOTE_D5);
        button("Ocarina", "Disable Song Detection", BTN_CUSTOM_OCARINA_DISABLE_SONGS);
        button("Ocarina", "Pitch Up", BTN_CUSTOM_OCARINA_PITCH_UP);
        button("Ocarina", "Pitch Down", BTN_CUSTOM_OCARINA_PITCH_DOWN);
    }
};
