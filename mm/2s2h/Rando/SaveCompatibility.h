#pragma once

#include <nlohmann/json.hpp>

namespace Rando::SaveCompatibility {
// The official 5.0.1 reader uses this exact eight-byte field, including the NUL.
// Re-audit the randomizer data and save layout before changing the upstream base.
inline constexpr char Upstream[] = "8a24047";

inline bool Matches(const nlohmann::json& field, const char (&stamp)[8]) {
    if (!field.is_array() || field.size() != sizeof(stamp)) {
        return false;
    }
    for (size_t i = 0; i < sizeof(stamp); ++i) {
        if (!field[i].is_number_integer() || field[i] != stamp[i]) {
            return false;
        }
    }
    return true;
}

inline bool IsCompatible(const nlohmann::json& field) {
    // Published 5.0.1 Android .1–.4 and unified .5, .6, .6.1.
    static constexpr char releases[][8] = {
        "11d8fb3", "f3b83e5", "c0b987f", "c860ec4", "f4c9201", "d31026d", "42d12b7",
    };
    if (Matches(field, Upstream)) {
        return true;
    }
    for (const auto& stamp : releases) {
        if (Matches(field, stamp)) {
            return true;
        }
    }
    return false;
}

// Saving at an owl preserves the old cycle snapshot as raw JSON, and vice versa.
// Normalize both, without relabeling vanilla saves or unknown randomizer data.
inline void NormalizeSnapshots(nlohmann::json& file, int randoType) {
    for (const char* snapshot : {"newCycleSave", "owlSave"}) {
        if (!file.contains(snapshot) || !file[snapshot].contains("save") ||
            !file[snapshot]["save"].contains("shipSaveInfo")) {
            continue;
        }
        auto& info = file[snapshot]["save"]["shipSaveInfo"];
        if (info.contains("saveType") && info["saveType"] == randoType && info.contains("commitHash") &&
            IsCompatible(info["commitHash"])) {
            info["commitHash"] = nlohmann::json::array_t(Upstream, Upstream + sizeof(Upstream));
        }
    }
}
} // namespace Rando::SaveCompatibility
