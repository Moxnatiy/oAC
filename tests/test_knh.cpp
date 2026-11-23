// .knh reader against small files built here: the recursive records, the
// depth each entry gets, a name that is not found (the reader keeps every
// record, found or not — see loadDriverBasePos 0x1400fb0a0), truncation at
// every field, and the "MODEL:" → "MODEL:..._B" retargeting.

#include "check.h"
#include "model/knh.h"

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

using namespace oac;
using namespace oac::model;

namespace {

struct Writer {
    std::vector<std::uint8_t> bytes;

    Writer& i32(std::int32_t v) {
        const auto* p = reinterpret_cast<const std::uint8_t*>(&v);
        bytes.insert(bytes.end(), p, p + 4);
        return *this;
    }
    Writer& f32(float v) {
        const auto* p = reinterpret_cast<const std::uint8_t*>(&v);
        bytes.insert(bytes.end(), p, p + 4);
        return *this;
    }
    // One record: the name, 16 floats (m0..m15 distinct so a wrong order of
    // reading shows up), the child count.
    Writer& record(const std::string& name, float base, std::int32_t children) {
        i32(static_cast<std::int32_t>(name.size()));
        bytes.insert(bytes.end(), name.begin(), name.end());
        for (int i = 0; i < 16; ++i) f32(base + static_cast<float>(i));
        return i32(children);
    }
};

core::mat44f mat(float base) {
    core::mat44f m;
    auto* v = &m.M11;
    for (int i = 0; i < 16; ++i) v[i] = base + static_cast<float>(i);
    return m;
}

} // namespace

int main() {
    // The shape of driver_base_pos.knh: a root with children, each with its
    // own children — the depths follow the recursion, not the file order.
    {
        Writer w;
        w.record("SCENE_ROOT", 0.0f, 2);
        w.record("MODEL: steer", 16.0f, 1);
        w.record("wheel", 48.0f, 0);
        w.record("neck", 64.0f, 0);
        const auto r = parseKnh(w.bytes);
        CHECK(r.file.has_value());
        CHECK(r.error.empty());
        CHECK(r.endOffset == w.bytes.size());
        CHECK(r.file->entries.size() == 4);
        CHECK(r.file->entries[0].name == "SCENE_ROOT");
        CHECK(r.file->entries[0].depth == 0);
        CHECK(r.file->entries[1].name == "MODEL: steer");
        CHECK(r.file->entries[1].depth == 1);
        CHECK(r.file->entries[2].name == "wheel");
        CHECK(r.file->entries[2].depth == 2);
        CHECK(r.file->entries[3].name == "neck");
        CHECK(r.file->entries[3].depth == 1);
        // The 16 floats land in mat44f in the order they are stored.
        const auto want = mat(16.0f);
        CHECK(std::memcmp(&r.file->entries[1].matrix.M11, &want.M11,
                          sizeof(core::mat44f)) == 0);
    }

    // Truncation: a file cut anywhere reports and stops there, with no file.
    {
        Writer w;
        w.record("SCENE_ROOT", 0.0f, 1);
        w.record("a", 16.0f, 0);
        for (std::size_t cut = 1; cut < w.bytes.size(); ++cut) {
            const auto r = parseKnh({w.bytes.data(), cut});
            CHECK(!r.file.has_value());
            CHECK(!r.error.empty());
            CHECK(r.endOffset <= cut);
        }
        // The whole file parses.
        CHECK(parseKnh(w.bytes).file.has_value());
    }

    // A negative name length or child count is an error, not a huge size.
    {
        Writer w;
        w.i32(-1);
        CHECK(!parseKnh(w.bytes).file.has_value());
    }
    {
        Writer w;
        w.record("x", 0.0f, -3);
        CHECK(!parseKnh(w.bytes).file.has_value());
    }

    // Empty file: nothing to read.
    CHECK(!parseKnh({}).file.has_value());

    // The retargeting loadDriverBasePos does to names (0x1400fb0a0): only the
    // non-HR driver, only names starting with "MODEL:", `insert(length - 4,
    // "_B", 2)`. The install's names carry a 4-character extension, which is
    // what the insert lands before: "MODEL: steer.fbx" → "MODEL: steer_B.fbx"
    // (the driver kn5's external-view node, lotus_elise_sc's first file).
    CHECK(knhTargetName("MODEL: steer.fbx", false) == "MODEL: steer_B.fbx");
    CHECK(knhTargetName("MODEL: steer.fbx", true) == "MODEL: steer.fbx");
    CHECK(knhTargetName("DRIVER:RIG_Nek", false) == "DRIVER:RIG_Nek");
    CHECK(knhTargetName("NOT MODEL: x.fbx", false) == "NOT MODEL: x.fbx");
    // A shorter name inserts four characters from its end all the same — the
    // original does not special-case it.
    CHECK(knhTargetName("MODEL:", false) == "MO_BDEL:");
    // The position counts code points, not bytes: here the insert lands
    // before ".fbx" although the name's byte length is 4 more.
    CHECK(knhTargetName("MODEL: \xC3\xA9.fbx", false) == "MODEL: \xC3\xA9_B.fbx");

    return CHECK_RESULT();
}
