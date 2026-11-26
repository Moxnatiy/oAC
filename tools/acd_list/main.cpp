// acd_list: the cars' data, decoded in memory with the engine's rules, and
// every file inside read with the engine's readers.
//
//   acd_list <content/cars>             every car: archive or folder, entry counts,
//                                       and every file that does not read cleanly
//   acd_list <content/cars/<car>>       one car: its key and every entry
//
// A wrong key shows at once: decoded text is not UTF-8 and ini files parse to
// no sections. Nothing is written anywhere; only counts and names are printed.

#include "config/curve.h"
#include "kscommon/ini_reader.h"
#include "kscommon/string_utility.h"
#include "vfs/car_data.h"
#include "vfs/dlc.h"

#include <algorithm>
#include <set>

#include <cstdio>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace oac;

namespace {

bool validUtf8(const std::vector<std::uint8_t>& b) {
    std::size_t i = 0;
    while (i < b.size()) {
        const std::uint8_t c = b[i];
        const std::size_t extra = c < 0x80 ? 0 : (c >> 5) == 6 ? 1 : (c >> 4) == 14 ? 2 : (c >> 3) == 30 ? 3 : 99;
        if (extra == 99) return false;
        for (std::size_t k = 1; k <= extra; ++k) {
            if (i + k >= b.size() || (b[i + k] >> 6) != 2) return false;
        }
        i += extra + 1;
    }
    return true;
}

std::string extension(const std::string& name) {
    const auto dot = name.rfind('.');
    return dot == std::string::npos ? "" : name.substr(dot);
}

struct Totals {
    std::size_t cars = 0, archives = 0, folders = 0, entries = 0, bytes = 0;
    std::size_t ini = 0, iniEmpty = 0, lut = 0, lutEmpty = 0, notUtf8 = 0, other = 0, headerKeyed = 0, emptyFiles = 0, refused = 0;
    std::map<std::string, std::size_t> byExtension;
    std::map<std::string, std::size_t> byName;
    std::vector<std::string> problems;
};

// content/cars/<car> → the game root → its Steam manifest's installed DLCs.
std::set<std::int32_t> keysFor(const fs::path& carsDir) {
    const auto root = fs::absolute(carsDir).parent_path().parent_path();
    return vfs::installedDlcKeys(vfs::appManifestFor(root));
}

void checkCar(const fs::path& carDir, const std::set<std::int32_t>& keys, Totals& t, bool verbose) {
    const auto car = carDir.filename().string();
    const auto data = vfs::CarData::open(carDir, keys);
    ++t.cars;
    if (!data.archiveError().empty()) {
        t.problems.push_back(car + ": " + data.archiveError());
        return;
    }
    if (data.keyRefused()) {
        ++t.refused;
        t.problems.push_back(car + ": data.acd key id " + std::to_string(*data.archive()->headerKeyId()) +
                             " not registered (its DLC is not installed): every file reads empty");
    }
    if (data.fromArchive()) {
        ++t.archives;
        if (data.archive()->headerKeyId()) ++t.headerKeyed;
    } else {
        ++t.folders;
    }
    if (verbose) {
        std::printf("%s: %s, key %s%s\n", car.c_str(), data.fromArchive() ? "data.acd" : "data/ folder", data.key().c_str(),
                    data.fromArchive() && data.archive()->headerKeyId()
                        ? (", header key id " + std::to_string(*data.archive()->headerKeyId())).c_str()
                        : "");
    }
    for (const auto& name : data.names()) {
        ++t.entries;
        ++t.byName[name];
        const auto ext = extension(name);
        ++t.byExtension[ext];
        const auto bytes = data.read(name);
        if (!bytes) {
            t.problems.push_back(car + "/" + name + ": not readable");
            continue;
        }
        t.bytes += bytes->size();
        if (bytes->empty()) {
            ++t.emptyFiles; // a zero-length file: nothing to read, not a decoding problem
            if (verbose) std::printf("  %-32s %8zu bytes  (empty)\n", name.c_str(), bytes->size());
            continue;
        }
        const bool utf8 = validUtf8(*bytes);
        if (!utf8 && (ext == ".ini" || ext == ".lut" || ext == ".rto")) {
            ++t.notUtf8;
            t.problems.push_back(car + "/" + name + ": not UTF-8 after decoding");
        }
        // What the original's readers see: the valid UTF-8 prefix (ksDecodeUtf8).
        const std::string raw(bytes->begin(), bytes->end());
        const ks::wstring decoded = ks::ksDecodeUtf8(raw);
        const std::string text = ks::narrow(decoded);
        const bool isText = ext == ".ini" || ext == ".lut" || ext == ".rto";
        if (isText && text != raw) {
            t.problems.push_back(car + "/" + name + ": decoded text is " + std::to_string(text.size()) + " bytes again, of " +
                                 std::to_string(raw.size()) + " (ksDecodeUtf8 stopped or re-encodes differently)");
        }
        std::string detail;
        if (ext == ".ini") {
            ++t.ini;
            const auto ini = ks::INIReader::fromText(decoded);
            if (ini.sections.empty()) {
                ++t.iniEmpty;
                t.problems.push_back(car + "/" + name + ": ini with no sections");
            }
            detail = std::to_string(ini.sections.size()) + " sections";
        } else if (ext == ".lut" || ext == ".rto") {
            ++t.lut;
            std::string err;
            const auto curve = data.fromArchive() ? config::Curve::parseDecrypted(text, &err) : config::Curve::parseFile(text, &err);
            if (curve.getCount() == 0) {
                ++t.lutEmpty;
                t.problems.push_back(car + "/" + name + ": curve with no points");
            }
            if (!err.empty()) t.problems.push_back(car + "/" + name + ": " + err);
            detail = std::to_string(curve.getCount()) + " points";
        } else {
            ++t.other;
        }
        if (verbose) std::printf("  %-32s %8zu bytes  %s\n", name.c_str(), bytes->size(), detail.c_str());
    }
}

} // namespace

int main(int argc, char** argv) {
    if (argc == 4 && std::string(argv[2]) == "--show") {
        // One decoded file to stdout (to read in the terminal; never to disk).
        const auto data = vfs::CarData::open(argv[1], keysFor(fs::path(argv[1]).parent_path()));
        const auto bytes = data.read(argv[3]);
        if (!bytes) {
            std::fprintf(stderr, "NOT FOUND\n");
            return 1;
        }
        std::fwrite(bytes->data(), 1, bytes->size(), stdout);
        return 0;
    }
    if (argc != 2) {
        std::fprintf(stderr, "usage: acd_list <content/cars> | acd_list <content/cars/<car>> [--show <file>]\n");
        return 2;
    }
    const fs::path path = argv[1];
    Totals t;
    if (fs::exists(path / "data.acd") || fs::exists(path / "data")) {
        checkCar(path, keysFor(path.parent_path()), t, true);
    } else {
        std::vector<fs::path> cars;
        for (const auto& e : fs::directory_iterator(path)) {
            if (e.is_directory()) cars.push_back(e.path());
        }
        std::sort(cars.begin(), cars.end());
        const auto keys = keysFor(path);
        std::printf("registered DLC keys (installed per the Steam manifest): %zu of %zu\n", keys.size(), vfs::dlcTable().size());
        for (const auto& c : cars) checkCar(c, keys, t, false);
    }
    std::printf("cars %zu: data.acd %zu (with a -1111 key header %zu, key refused %zu), data/ folder only %zu\n", t.cars,
                t.archives, t.headerKeyed, t.refused, t.folders);
    std::printf("entries %zu (zero-length %zu), %zu bytes decoded; ini %zu (no sections %zu), lut/rto %zu (no points %zu), other %zu, "
                "text not UTF-8 %zu\n",
                t.entries, t.emptyFiles, t.bytes, t.ini, t.iniEmpty, t.lut, t.lutEmpty, t.other, t.notUtf8);
    std::printf("by extension:");
    for (const auto& [ext, n] : t.byExtension) std::printf(" %s=%zu", ext.empty() ? "(none)" : ext.c_str(), n);
    std::printf("\nproblems: %zu\n", t.problems.size());
    for (const auto& p : t.problems) std::printf("  %s\n", p.c_str());
    return t.problems.empty() ? 0 : 1;
}
