// Compile once with the upstream 5.0.1 BenJsonConversions.hpp and once with the port's.
// Input and output are scratch copies, never live save slots.
#include <fstream>
#include "BenJsonConversions.hpp"

char gGitCommitHash[] = "8a24047"; // used by the unmodified upstream reader

int main(int argc, char** argv) {
    if (argc != 4) return 1;
    std::string mode = argv[1];
    json file;
    std::ifstream(argv[2]) >> file;
    auto exercise = [&](Save& save) {
        auto& info = save.shipSaveInfo;
        if (mode == "fixture") {
            // Build a codec fixture on a copy of a desktop slot, not a playable shuffled seed.
            info.saveType = SAVETYPE_RANDO;
            memcpy(info.commitHash, gGitCommitHash, sizeof(info.commitHash));
            info.rando.finalSeed = 501;
            info.rando.randoSaveChecks[1].price = 42;
        }
        if (info.saveType != SAVETYPE_RANDO) throw std::runtime_error("Expected a randomizer save");
        if (mode == "advance") ++info.filePlaytime;
    };
    if (file.contains("newCycleSave")) {
        Save save{};
        file.at("newCycleSave").at("save").get_to(save);
        exercise(save);
        file["newCycleSave"]["save"] = save;
    }
    if (file.contains("owlSave")) {
        SaveContext owl{};
        file.at("owlSave").get_to(owl);
        exercise(owl.save);
        file["owlSave"] = owl;
    }
    std::ofstream out(argv[3]);
    out << file;
    return out ? 0 : 2;
}
