// car_probe: builds a car's physics objects with our engine and prints what
// the original prints for the same car in log.txt, so the two can be diffed.
//
//   car_probe <content/cars/<car>>      one car
//   car_probe --all <content/cars>      every car, one line each
//
// Today: the body's LOCAL INERTIA (Car::initCarData). The original's line for
// lotus_elise_sc is "LOCAL INERTIA: 974.122742 1087.072754 315.423370".

#include "kscommon/folder_encrypter.h"
#include "kscommon/ini_reader.h"
#include "physics/car_body.h"
#include "physics/core.h"
#include "physics/rigid_body.h"
#include "vfs/dlc.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace oac;

namespace {

bool probe(const fs::path& carDir, const std::set<std::int32_t>& keys, physics::PhysicsCore& core) {
    // Car::initCarData's INIReader(carDataPath + "car.ini"): data.acd when
    // the archive exists (with FolderEncrypter::keys = the installed DLCs').
    ks::FolderEncrypter::keys.assign(keys.begin(), keys.end());
    const ks::INIReader ini((carDir / "data" / "car.ini").string());
    if (!ini.ready || ini.sections.empty()) {
        std::printf("%s: no car.ini\n", carDir.filename().string().c_str());
        return false;
    }
    physics::RigidBody body(core);
    std::printf("%s: ", carDir.filename().string().c_str());
    physics::initBodyMass(ini, body);
    return true;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: car_probe <content/cars/<car>> | car_probe --all <content/cars>\n");
        return 2;
    }
    const bool all = std::string(argv[1]) == "--all" && argc == 3;
    const fs::path path = all ? argv[2] : argv[1];
    const fs::path carsDir = all ? path : path.parent_path();
    const auto keys = vfs::installedDlcKeys(vfs::appManifestFor(fs::absolute(carsDir).parent_path().parent_path()));
    physics::PhysicsCore core;
    if (!all) return probe(path, keys, core) ? 0 : 1;
    std::vector<fs::path> cars;
    for (const auto& e : fs::directory_iterator(path)) {
        if (e.is_directory() && fs::exists(e.path() / "data.acd")) cars.push_back(e.path());
    }
    std::sort(cars.begin(), cars.end());
    int failed = 0;
    for (const auto& c : cars) failed += probe(c, keys, core) ? 0 : 1;
    return failed == 0 ? 0 : 1;
}
