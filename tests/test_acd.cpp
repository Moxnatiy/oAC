// data.acd: the key function, an archive with and without the -1111 header,
// the exact-name lookup, the DLC gate and the folder fallback
// (docs/functions/ksCommon.md, ksSecurity.md). Archives are built here.

#include "check.h"
#include "vfs/acd.h"
#include "vfs/car_data.h"
#include "vfs/dlc.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace oac::vfs;
namespace fs = std::filesystem;

namespace {

struct Builder {
    std::vector<std::uint8_t> bytes;
    void i32(std::int32_t v) {
        const auto* p = reinterpret_cast<const std::uint8_t*>(&v);
        bytes.insert(bytes.end(), p, p + 4);
    }
    // The inverse of decryptFile: int32 = byte + key byte, high bytes left 0
    // (decryptFile only looks at the low byte).
    void entry(const std::string& name, const std::string& content, const std::string& key) {
        i32(static_cast<std::int32_t>(name.size()));
        bytes.insert(bytes.end(), name.begin(), name.end());
        i32(static_cast<std::int32_t>(content.size()));
        for (std::size_t i = 0; i < content.size(); ++i) {
            const auto b = static_cast<std::uint8_t>(static_cast<std::uint8_t>(content[i]) + static_cast<std::uint8_t>(key[i % key.size()]));
            i32(b | 0x5a00); // junk in the high bytes must not matter
        }
    }
};

void writeFile(const fs::path& p, const std::vector<std::uint8_t>& b) {
    std::ofstream out(p, std::ios::binary);
    out.write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
}

} // namespace

int main() {
    // The key of a real car folder name: with it every file of that car's
    // archive in the install decodes to valid text (acd_list, 00-install.md).
    CHECK(acdKey("abarth500") == "7-248-6-221-246-250-21-49");
    // Short names run the size_t-guarded loops without reading out of range.
    CHECK(!acdKey("a").empty());
    CHECK(!acdKey("").empty());

    const std::string key = acdKey("test_car");
    Builder plain;
    plain.entry("engine.ini", "[HEADER]\nVERSION=1\n", key);
    plain.entry("power.lut", "1000|100\n2000|150\n", key);
    std::string err;
    const auto a = AcdArchive::parse(plain.bytes, &err);
    CHECK(a && err.empty());
    if (a) {
        CHECK(!a->headerKeyId());
        CHECK(a->entries().size() == 2);
        const auto ini = a->decrypt("engine.ini", key);
        CHECK(ini && std::string(ini->begin(), ini->end()) == "[HEADER]\nVERSION=1\n");
        CHECK(!a->decrypt("ENGINE.INI", key)); // exact, case-sensitive
        CHECK(!a->decrypt("missing.ini", key));
    }

    Builder headed;
    headed.i32(-1111);
    headed.i32(912125);
    headed.entry("car.ini", "[INFO]\n", key);
    const auto h = AcdArchive::parse(headed.bytes);
    CHECK(h && h->headerKeyId() == 912125 && h->entries().size() == 1);

    Builder truncated = plain;
    truncated.bytes.resize(truncated.bytes.size() - 3);
    CHECK(!AcdArchive::parse(truncated.bytes, &err) && !err.empty());

    // CarData on disk: the archive wins over the folder; the DLC gate.
    const fs::path dir = fs::temp_directory_path() / "oac_test_acd" / "test_car";
    fs::remove_all(dir.parent_path());
    fs::create_directories(dir / "data");
    {
        std::ofstream(dir / "data" / "engine.ini") << "[FOLDER]\n";
    }
    writeFile(dir / "data.acd", plain.bytes);
    const auto fromArchive = CarData::open(dir, {});
    CHECK(fromArchive.fromArchive());
    const auto e = fromArchive.read("engine.ini");
    CHECK(e && std::string(e->begin(), e->end()) == "[HEADER]\nVERSION=1\n");

    writeFile(dir / "data.acd", headed.bytes);
    const auto refused = CarData::open(dir, {});
    CHECK(refused.keyRefused());
    const auto empty = refused.read("car.ini");
    CHECK(empty && empty->empty());
    const auto accepted = CarData::open(dir, {912125});
    CHECK(!accepted.keyRefused());
    const auto c = accepted.read("car.ini");
    CHECK(c && std::string(c->begin(), c->end()) == "[INFO]\n");

    fs::remove(dir / "data.acd");
    const auto folder = CarData::open(dir, {});
    CHECK(!folder.fromArchive());
    const auto f = folder.read("engine.ini");
    CHECK(f && std::string(f->begin(), f->end()) == "[FOLDER]\n");

    // The DLC table and the manifest.
    CHECK(dlcTable().size() == 11 && dlcTable()[0].appId == 347990 && dlcTable()[0].key == 673425);
    {
        std::ofstream(dir.parent_path() / "appmanifest_244210.acf")
            << "\"InstalledDepots\"\n{\n\t\"404430\"\n\t{\n\t\t\"dlcappid\"\t\t\"404430\"\n\t}\n\t\"999\"\n\t{\n\t\t\"dlcappid\"\t\t\"999\"\n\t}\n}\n";
    }
    const auto keys = installedDlcKeys(dir.parent_path() / "appmanifest_244210.acf");
    CHECK(keys.size() == 1 && keys.count(912125) == 1);
    fs::remove_all(dir.parent_path());
    return CHECK_RESULT();
}
