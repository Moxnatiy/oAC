// knh_info <file.knh>: a driver base-position file as model/knh.h reads it —
// every record's name, depth and matrix, and the name loadDriverBasePos looks
// up (the "_B" retargeting of "MODEL:" names on the external-view driver).
// knh_info --all <dir>: every .knh under <dir>; each must end exactly at its
// last byte (the measure of the reader).

#include "core/file.h"
#include "model/knh.h"

#include <cstdio>
#include <filesystem>
#include <string>

namespace fs = std::filesystem;
using namespace oac;

namespace {

bool readOne(const fs::path& p, model::KnhResult& r, std::size_t& size) {
    const auto bytes = core::readFile(p);
    if (!bytes) return false;
    size = bytes->size();
    r = model::parseKnh(*bytes);
    return true;
}

void printEntry(const model::KnhEntry& e, std::string_view target) {
    std::printf("  %*s%s", static_cast<int>(e.depth) * 2, "", e.name.c_str());
    if (target != e.name) std::printf("  -> %s", std::string{target}.c_str());
    // core::mat44f is M11..M44 in row-major order, standard layout, so the
    // sixteen floats are read in the order the file holds them.
    const float* v = &e.matrix.M11;
    bool identity = true;
    for (int r = 0; r < 4 && identity; ++r)
        for (int c = 0; c < 4; ++c)
            if (v[r * 4 + c] != (r == c ? 1.0f : 0.0f)) identity = false;
    if (identity) {
        std::printf("  identity\n");
        return;
    }
    std::printf("  pos %.4f %.4f %.4f\n", v[12], v[13], v[14]);
}

} // namespace

int main(int argc, char** argv) {
    if (argc == 3 && std::string(argv[1]) == "--all") {
        int total = 0, ok = 0, nonAscii = 0;
        std::error_code ec;
        for (fs::recursive_directory_iterator it(argv[2], ec), end; !ec && it != end; it.increment(ec)) {
            if (!it->is_regular_file() || it->path().extension() != ".knh") continue;
            ++total;
            model::KnhResult r;
            std::size_t size = 0;
            if (!readOne(it->path(), r, size)) {
                std::printf("UNREADABLE %s\n", it->path().string().c_str());
                continue;
            }
            if (!r.file) {
                std::printf("ERROR %s: %s at %zu of %zu\n", it->path().string().c_str(),
                            r.error.c_str(), r.endOffset, size);
                continue;
            }
            if (r.endOffset != size) {
                std::printf("TRAILING %s: ends at %zu of %zu\n", it->path().string().c_str(),
                            r.endOffset, size);
                continue;
            }
            ++ok;
            for (const auto& e : r.file->entries) {
                bool ascii = true;
                for (const char c : e.name)
                    if (static_cast<unsigned char>(c) >= 0x80) ascii = false;
                if (!ascii) ++nonAscii;
            }
        }
        std::printf("%d/%d files read to their end, %d non-ASCII names\n", ok, total, nonAscii);
        return ok == total ? 0 : 1;
    }
    if (argc != 2) {
        std::fprintf(stderr, "usage: knh_info <file.knh> | --all <dir>\n");
        return 2;
    }
    model::KnhResult r;
    std::size_t size = 0;
    if (!readOne(argv[1], r, size)) {
        std::fprintf(stderr, "cannot read %s\n", argv[1]);
        return 1;
    }
    if (!r.file) {
        std::printf("ERROR: %s at %zu of %zu\n", r.error.c_str(), r.endOffset, size);
        return 1;
    }
    std::printf("%zu records, %zu of %zu bytes\n", r.file->entries.size(), r.endOffset, size);
    for (const auto& e : r.file->entries) printEntry(e, model::knhTargetName(e.name, false));
    return r.endOffset == size ? 0 : 1;
}
