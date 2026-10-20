// The shared-memory log format and the page field tables: a synthetic log is
// written in the logger's format and read back; channels come out by name.

#include "check.h"
#include "telemetry/shm_log.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>

using namespace oac::telemetry;

int main() {
    // The generated layouts are acs.pdb's (static_asserts in pages.h); spot
    // checks of what docs/functions/acs.md relies on.
    CHECK(sizeof(SPageFilePhysics) == 0x250 && offsetof(SPageFilePhysics, wheelLoad) == 0x48);
    CHECK(offsetof(SPageFilePhysics, tyreContactPoint) == 0x1a4 && sizeof(SPageFilePhysics::tyreContactPoint) == 48);
    CHECK(sizeof(SPageFileStatic) == 0x2ac && sizeof(SPageFileGraphic) == 0x130);

    const auto path = (std::filesystem::temp_directory_path() / "oac_test_telemetry.oacshm").string();
    {
        std::FILE* f = std::fopen(path.c_str(), "wb");
        ShmLogHeader h{};
        std::memcpy(h.magic, kShmLogMagic, 8);
        h.version = kShmLogVersion;
        h.physicsSize = sizeof(SPageFilePhysics);
        h.graphicSize = sizeof(SPageFileGraphic);
        h.staticSize = sizeof(SPageFileStatic);
        h.qpcFrequency = 1000;
        std::fwrite(&h, sizeof h, 1, f);
        for (int id = 7; id < 10; ++id) {
            SPageFilePhysics p{};
            p.packetId = id;
            p.wheelLoad[2] = 2900.5f + static_cast<float>(id);
            p.tyreContactPoint[1][2] = -3.25f;
            ShmLogRecordHeader r{id * 3, static_cast<std::uint32_t>(sizeof p), static_cast<std::uint8_t>(PageKind::Physics), {0, 0, 0}};
            std::fwrite(&r, sizeof r, 1, f);
            std::fwrite(&p, sizeof p, 1, f);
        }
        // A record cut off by the end of the file is dropped.
        ShmLogRecordHeader cut{99, 0x250, static_cast<std::uint8_t>(PageKind::Physics), {0, 0, 0}};
        std::fwrite(&cut, sizeof cut, 1, f);
        std::fclose(f);
    }
    std::string error;
    const auto log = ShmLog::load(path, &error);
    CHECK(log.has_value());
    if (log) {
        const auto pages = log->pages(PageKind::Physics);
        CHECK(pages.size() == 3 && pages[0]->packetId() == 7 && pages[2]->qpc == 27);
        const FieldInfo* load = nullptr;
        const FieldInfo* contact = nullptr;
        for (const auto& f : fieldsOf(PageKind::Physics)) {
            if (std::string(f.name) == "wheelLoad") load = &f;
            if (std::string(f.name) == "tyreContactPoint") contact = &f;
        }
        CHECK(load && load->count == 4 && load->kind == FieldKind::Float);
        CHECK(contact && contact->count == 12);
        if (load && contact) {
            CHECK(fieldValue(pages[1]->bytes, *load, 2) == 2908.5);
            CHECK(fieldValue(pages[1]->bytes, *contact, 1 * 3 + 2) == -3.25);
        }
    }
    std::filesystem::remove(path);
    return CHECK_RESULT();
}
