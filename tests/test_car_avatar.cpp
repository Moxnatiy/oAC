// CarAvatar (CarAvatar.obj): checkACD (0x1400d2400 → FolderEncrypter::check
// 0x14023ba90) on a synthetic car folder with both data/ and data.acd — an
// equal file, a differing one and one the archive lacks — its log lines
// captured; and the spline-free getters that need no physics car.

#include "car_avatar.h"
#include "check.h"
#include "vfs/acd.h"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace oac;
namespace fs = std::filesystem;

namespace {

// The archive's layout as test_acd builds it (decryptFile's inverse).
struct Builder {
    std::vector<std::uint8_t> bytes;
    void i32(std::int32_t v) {
        const auto* p = reinterpret_cast<const std::uint8_t*>(&v);
        bytes.insert(bytes.end(), p, p + 4);
    }
    void entry(const std::string& name, const std::string& content, const std::string& key) {
        i32(static_cast<std::int32_t>(name.size()));
        bytes.insert(bytes.end(), name.begin(), name.end());
        i32(static_cast<std::int32_t>(content.size()));
        for (std::size_t i = 0; i < content.size(); ++i)
            i32(static_cast<std::uint8_t>(static_cast<std::uint8_t>(content[i]) + static_cast<std::uint8_t>(key[i % key.size()])));
    }
};

void writeText(const fs::path& p, const std::string& s) { std::ofstream(p, std::ios::binary) << s; }

} // namespace

int main() {
    const fs::path root = fs::temp_directory_path() / "oac_test_car_avatar";
    fs::remove_all(root);
    const fs::path car = root / "content/cars/c";
    fs::create_directories(car / "data");
    writeText(car / "data/a.ini", "[A]\nX=1\n");
    writeText(car / "data/b.ini", "[B]\nY=0123456789abcdefghij\n");
    writeText(car / "data/z.ini", "[Z]\n");
    const std::string key = vfs::acdKey("c");
    Builder acd;
    acd.entry("a.ini", "[A]\nX=1\n", key);
    acd.entry("b.ini", "[B]\nY=0123456789abcdefgXij\n", key);
    {
        std::ofstream out(car / "data.acd", std::ios::binary);
        out.write(reinterpret_cast<const char*>(acd.bytes.data()), static_cast<std::streamsize>(acd.bytes.size()));
    }

    const fs::path logFile = root / "out.txt";
    std::fflush(stdout);
    FILE* saved = std::freopen(logFile.string().c_str(), "w", stdout);
    CHECK(saved != nullptr);
    app::CarAvatar::checkACD(root, "c", {});
    std::fflush(stdout);
    std::stringstream got;
    got << std::ifstream(logFile).rdbuf();
    const std::string s = got.str();
    // a.ini equal; b.ini (27 characters) differing at 23 (the 'X' for 'h'):
    // the window from 23 − 10 = 13 to the end; z.ini absent.
    CHECK(s.find("Checking encryption on data file: content\\cars\\c\\data.acd file:a.ini agains:content/cars/c/data/a.ini\nok\n") !=
          std::string::npos);
    CHECK(s.find("CHECK FAILED. Size real: 27  encrypted:27\nDIFFERENCE AT:23\n") != std::string::npos);
    CHECK(s.find("REAL:\n789abcdefghij\n\n") != std::string::npos);
    CHECK(s.find("ENCR:\n789abcdefgXij\n\n") != std::string::npos);
    CHECK(s.find("file:z.ini agains:content/cars/c/data/z.ini\nFILE DOES NOT EXISTS IN DATA\n") != std::string::npos);

    // No data/ files: nothing at all.
    fs::remove_all(car / "data");
    std::freopen(logFile.string().c_str(), "w", stdout);
    app::CarAvatar::checkACD(root, "c", {});
    std::fflush(stdout);
    CHECK(fs::file_size(logFile) == 0);

    // The getters without a physics car.
    app::CarAvatar a;
    CHECK(a.getBallastKG() == 0.0f && !a.isAbsEnabled() && a.getABSMode() == std::make_pair(0u, 0u));
    CHECK(a.getTyreCompound(0, false).empty());
    CHECK(a.modifyUserFFGain(1.0f) == 1.0f); // no physics car: unchanged

    fs::remove_all(root);
    return CHECK_RESULT();
}
