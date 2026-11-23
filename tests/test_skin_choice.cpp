// initOffline's skin choice (RaceManager::initOffline 0x14013a6c0,
// isSkinAvailable 0x14013ebc0, getModelSkins 0x140138c20) on a synthetic
// content/cars/<model>/skins folder.

#include "check.h"
#include "skin_choice.h"

#include <filesystem>
#include <fstream>

using namespace oac;
namespace fs = std::filesystem;

int main() {
    const fs::path root = fs::temp_directory_path() / "oac_test_skin_choice";
    fs::remove_all(root);
    const fs::path skins = root / "content/cars/m/skins";
    for (const char* s : {"c", "a", "b"}) fs::create_directories(skins / s);
    std::ofstream(skins / "file.txt") << "not a folder";

    // Folders only, sorted (the original's order is _wfindnext's).
    const auto list = app::getModelSkins(root, "m");
    CHECK(list.size() == 3 && list[0] == "a" && list[1] == "b" && list[2] == "c");
    CHECK(app::isSkinAvailable(root, "m", "b"));
    CHECK(!app::isSkinAvailable(root, "m", "file.txt"));
    CHECK(!app::isSkinAvailable(root, "m", "x"));

    // An existing skin draws nothing.
    std::map<std::string, int> counters;
    core::CrtRandom rng, ref;
    rng.srand(7);
    ref.srand(7);
    CHECK(app::chooseSkin(root, "m", "b", counters, rng) == "b");
    CHECK(counters.empty() && rng.rand() == ref.rand());

    // A missing (or empty) skin: the first draw seeds the model's counter
    // with (int)(3 · ksRand()), then the counter walks the list and wraps.
    rng.srand(11);
    ref.srand(11);
    const int first = static_cast<int>(3.0f * core::ksRand(ref));
    const char* names[3] = {"a", "b", "c"};
    CHECK(app::chooseSkin(root, "m", "x", counters, rng) == names[first]);
    CHECK(app::chooseSkin(root, "m", "", counters, rng) == names[(first + 1) % 3]);
    CHECK(app::chooseSkin(root, "m", "x", counters, rng) == names[(first + 2) % 3]);
    CHECK(app::chooseSkin(root, "m", "x", counters, rng) == names[first]);
    CHECK(rng.rand() == ref.rand()); // one draw in all

    // No skins folder: the name is kept, nothing drawn.
    CHECK(app::chooseSkin(root, "none", "x", counters, rng) == "x");
    CHECK(rng.rand() == ref.rand());

    fs::remove_all(root);
    return CHECK_RESULT();
}
