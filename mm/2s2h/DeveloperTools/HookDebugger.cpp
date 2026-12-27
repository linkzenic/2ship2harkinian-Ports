#include "HookDebugger.h"
#include "2s2h/GameInteractor/GameInteractor.h"
#include "2s2h/BenGui/UIWidgets.hpp"
#include <string>
#include <ship/window/gui/ConsoleWindow.h>
#include <ship/debug/Console.h>
#include <libultraship/window/gui/GfxDebuggerWindow.h>
#include <fast/Fast3dWindow.h>
#include <fast/debug/GfxDebugger.h>
#include "2s2h/BenGui/MobileRandoFields.h"

static std::map<const char*, std::map<HOOK_ID, HookInfo>*> hookData;

const ImVec4 grey = ImVec4(0.75, 0.75, 0.75, 1);
const ImVec4 yellow = ImVec4(1, 1, 0, 1);
const ImVec4 red = ImVec4(1, 0, 0, 1);

void DrawHookRegisteringInfos(const char* hookName) {
    size_t numHooks = (*hookData[hookName]).size();

    if (numHooks == 0) {
        ImGui::TextColored(grey, "No hooks found");
        return;
    }

    ImGui::Text("Total Registered: %d", numHooks);

    if (ImGui::BeginTable(("Table##" + std::string(hookName)).c_str(), 4,
                          ImGuiTableFlags_Resizable | ImGuiTableFlags_Reorderable | ImGuiTableFlags_Hideable |
                              ImGuiTableFlags_Borders | ImGuiTableFlags_SizingFixedFit)) {
        ImGui::TableSetupColumn("ID", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn("Type", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableSetupColumn("Registration Info", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("# Calls", ImGuiTableColumnFlags_WidthFixed);
        ImGui::TableHeadersRow();
        for (auto& [id, hookInfo] : (*hookData[hookName])) {
            ImGui::TableNextRow();

            ImGui::TableNextColumn();
            ImGui::Text("%d", id);

            ImGui::TableNextColumn();
            switch (hookInfo.registering.type) {
                case HOOK_TYPE_NORMAL:
                    ImGui::Text("Normal");
                    break;
                case HOOK_TYPE_ID:
                    ImGui::Text("ID");
                    break;
                case HOOK_TYPE_PTR:
                    ImGui::Text("Ptr");
                    break;
                case HOOK_TYPE_FILTER:
                    ImGui::Text("Filter");
                    break;
                default:
                    ImGui::TextColored(red, "[UNKNOWN]");
                    break;
            }

            ImGui::TableNextColumn();
            if (hookInfo.registering.valid) {
                // Replace the space after the return type of the parent function with a non-breaking space
                std::string parentFunction = std::string(hookInfo.registering.function);
                size_t pos = parentFunction.find_first_of(" ");
                if (pos != std::string::npos) {
                    parentFunction.replace(pos, 1, "\u00A0");
                }
                // Non breaking space to keep the arrow with the parent function
                ImGui::TextWrapped("%s(%d:%d) <-\u00A0%s", hookInfo.registering.file, hookInfo.registering.line,
                                   hookInfo.registering.column, parentFunction.c_str());
            } else {
                ImGui::TextColored(yellow, "[Unavailable]");
            }

            ImGui::TableNextColumn();
            ImGui::Text("%d", hookInfo.calls);
        }
        ImGui::EndTable();
    }
}

void HookDebuggerWindow::DrawElement() {
#ifndef __cpp_lib_source_location
    ImGui::TextColored(yellow, "Some features of the Hook Debugger are unavailable because SoH was compiled "
                               "without \"<source_location>\" support "
                               "(\"__cpp_lib_source_location\" not defined in \"<version>\").");
#endif

    for (auto& [hookName, _] : hookData) {
        if (ImGui::TreeNode(hookName)) {
            DrawHookRegisteringInfos(hookName);
            ImGui::TreePop();
        }
    }
}

std::vector<MobileSettingField> MobileHookFields() {
    MobileRandoPage p;
    p.section = "Game hooks";
    static std::string filter;
    auto& search = p.field("Filter hooks");
    search.value = filter;
    search.setText = [](const std::string& s) { filter = s; };
    for (auto& [name, data] : hookData) {
        if (!filter.empty() && !ImStristr(name, nullptr, filter.c_str(), nullptr))
            continue;
        auto& f = p.field(name);
        f.value = std::to_string(data->size()) + " registered";
        f.draw = [hooks = data] {
            if (hooks->empty())
                ImGui::TextDisabled("No registrations.");
            for (const auto& [id, h] : *hooks) {
                ImGui::Text("Hook %u   |   %llu calls", unsigned(id), (unsigned long long)h.calls);
                const char* kind = h.registering.type == HOOK_TYPE_NORMAL ? "Normal"
                                   : h.registering.type == HOOK_TYPE_ID   ? "ID"
                                   : h.registering.type == HOOK_TYPE_PTR  ? "Pointer"
                                                                          : "Filter";
                ImGui::TextUnformatted(kind);
                if (h.registering.valid)
                    ImGui::TextWrapped("%s:%d:%d  %s", h.registering.file, h.registering.line, h.registering.column,
                                       h.registering.function);
                ImGui::Separator();
            }
        };
    }
    return std::move(p.rows);
}

std::vector<MobileSettingField> MobileConsoleFields() {
    MobileRandoPage p;
    p.section = "Console";
    auto ctx = Ship::Context::GetRawInstance();
    auto win = std::dynamic_pointer_cast<Ship::ConsoleWindow>(ctx->GetWindow()->GetGui()->GetGuiWindow("Console"));
    if (!win) {
        p.field("Console unavailable");
        return p.rows;
    }
    static std::string draft, filter;
    static int channel = 0, level = 0;
    // Use Dispatch so history, built-in commands and output are shared with Classic.
    auto& command = p.field("Command", "Enter a command, then choose Run command.");
    command.value = draft;
    command.setText = [](const std::string& value) { draft = value; };
    p.action("Run command", "Run", [win] {
         auto start = draft.find_first_not_of(" \t");
         if (start != std::string::npos)
             win->Dispatch(draft.substr(start));
     }).disabled = draft.find_first_not_of(" \t") == std::string::npos;
    auto& commands =
        p.field("Available commands", "Select a command to prepare it. Nothing runs until you choose Run command.");
    for (const auto& [name, entry] : ctx->GetConsole()->GetCommands())
        commands.choices.push_back(name + "  —  " + entry.Description);
    commands.write = [names = commands.choices](int i) { draft = names.at(i).substr(0, names.at(i).find("  —  ")); };
    auto& history = p.field("History");
    auto& h = win->GetHistory();
    history.choices.assign(h.rbegin(), h.rend());
    history.disabled = h.empty();
    history.write = [win](int i) {
        auto& h = win->GetHistory();
        draft = h.at(h.size() - 1 - i);
    };
    p.section = "Output";
    auto& c = p.field("Channel");
    c.choices = { "Console", "Logs" };
    c.selected = channel;
    c.write = [](int i) { channel = i; };
    auto& l = p.field("Minimum severity");
    l.choices = { "Trace", "Debug", "Info", "Warning", "Error", "Critical", "Off" };
    l.selected = level;
    l.write = [](int i) { level = i; };
    auto& find = p.field("Filter output");
    find.value = filter;
    find.setText = [](const std::string& v) { filter = v; };
    p.field("Output").draw = [win] { win->DrawLogLines(channel ? "Logs" : "Console", level, filter); };
    p.action("Clear channel", "Clear output", [win] { win->ClearLogs(channel ? "Logs" : "Console"); }, true);
    return std::move(p.rows);
}

std::vector<MobileSettingField> MobileGraphicsFields() {
    MobileRandoPage p;
    p.section = "Frame capture";
    auto win = std::dynamic_pointer_cast<Fast::Fast3dWindow>(Ship::Context::GetRawInstance()->GetWindow());
    auto view = std::dynamic_pointer_cast<LUS::GfxDebuggerWindow>(win->GetGui()->GetGuiWindow("Gfx Debugger"));
    auto dbg = win->GetGfxDebugger();
    if (!dbg || !view) {
        p.field("Debugger unavailable");
        return p.rows;
    }
    if (!dbg->IsDebugging()) {
        auto& f = p.action("Capture frame", "Pause and inspect", [dbg] { dbg->RequestDebugging(); });
        f.help = "Pause rendering at the next display list to inspect its commands.";
        f.disabled = dbg->IsDebuggingRequested();
    } else {
        p.action("Resume game", "Resume", [dbg] { dbg->ResumeGame(); });
        const char* sections[] = { "Display list commands", "Call stack and breakpoint", "Renderer colors", "Texture" };
        for (int i = 0; i < 4; ++i)
            p.field(sections[i]).draw = [view, i] { view->DrawInspectorPanel(i); };
    }
    return std::move(p.rows);
}

void HookDebuggerWindow::InitElement() {
#define DEFINE_HOOK(name, _) hookData.insert({ #name, GameInteractor::Instance->GetHookData<GameInteractor::name>() });

#include "2s2h/GameInteractor/GameInteractor_HookTable.h"

#undef DEFINE_HOOK
}
