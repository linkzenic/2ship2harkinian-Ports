#include "Rando/SaveCompatibility.h"
#include <cassert>

using nlohmann::json;
using namespace Rando::SaveCompatibility;

int main() {
    auto stamp = [](const char (&value)[8]) { return json::array_t(value, value + 8); };
    for (const auto& release : {"11d8fb3", "f3b83e5", "c0b987f", "c860ec4", "f4c9201", "d31026d", "42d12b7"}) {
        assert(IsCompatible(json::array_t(release, release + 8)));
    }
    json field = stamp(Upstream);
    assert(IsCompatible(field));
    assert(!IsCompatible(stamp("ec2b6a4"))); // 5.0.0
    assert(!IsCompatible("8a24047"));
    field[7] = 256; // must not compare equal after narrowing
    assert(!IsCompatible(field));
    field[7] = 0.0;
    assert(!IsCompatible(field));
    field.erase(7);
    assert(!IsCompatible(field));

    const json info = {{"saveType", 1}, {"commitHash", stamp("42d12b7")}, {"rando", {{"finalSeed", 123}}}};
    json file;
    file["newCycleSave"]["save"]["shipSaveInfo"] = info;
    file["owlSave"]["save"]["shipSaveInfo"] = info;
    json expected = file;
    for (auto& snapshot : expected) snapshot["save"]["shipSaveInfo"]["commitHash"] = stamp(Upstream);
    NormalizeSnapshots(file, 1);
    assert(file == expected);
    file["owlSave"]["save"]["shipSaveInfo"]["commitHash"] = stamp("ec2b6a4");
    file["newCycleSave"]["save"]["shipSaveInfo"] = info;
    file["newCycleSave"]["save"]["shipSaveInfo"]["saveType"] = 0;
    expected = file;
    NormalizeSnapshots(file, 1);
    assert(file == expected);
}
