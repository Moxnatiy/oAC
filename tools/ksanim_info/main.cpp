// ksanim_info <file.ksanim>: one animation's version, sets and frame counts.
// ksanim_info --all <dir>: every .ksanim under <dir> read with
// model/ksanim.h; each must end exactly at its last byte.

#include "core/file.h"
#include "model/ksanim.h"

#include <cstdio>
#include <filesystem>
#include <map>
#include <string>

namespace fs = std::filesystem;
using namespace oac;

namespace {

bool readOne(const fs::path& p, model::KsAnimResult& r, std::size_t& size) {
    const auto bytes = core::readFile(p);
    if (!bytes) return false;
    size = bytes->size();
    r = model::parseKsAnim(*bytes);
    return true;
}

} // namespace

int main(int argc, char** argv) {
    if (argc == 3 && std::string(argv[1]) == "--all") {
        int total = 0, ok = 0;
        std::map<std::uint32_t, int> versions;
        std::error_code ec;
        for (fs::recursive_directory_iterator it(argv[2], ec), end; !ec && it != end; it.increment(ec)) {
            if (!it->is_regular_file() || it->path().extension() != ".ksanim") continue;
            ++total;
            model::KsAnimResult r;
            std::size_t size = 0;
            if (!readOne(it->path(), r, size)) {
                std::printf("UNREADABLE %s\n", it->path().string().c_str());
                continue;
            }
            if (!r.file) {
                std::printf("ERROR %s: %s at %zu of %zu\n", it->path().string().c_str(), r.error.c_str(), r.endOffset, size);
            } else if (r.endOffset != size) {
                std::printf("TRAILING %s: ends at %zu of %zu\n", it->path().string().c_str(), r.endOffset, size);
            } else {
                ++ok;
                ++versions[r.file->version];
            }
        }
        for (const auto& [v, n] : versions) std::printf("version %u: %d files\n", v, n);
        std::printf("%d/%d files read to their end\n", ok, total);
        return ok == total ? 0 : 1;
    }
    if (argc != 2) {
        std::fprintf(stderr, "usage: ksanim_info <file.ksanim> | --all <dir>\n");
        return 2;
    }
    model::KsAnimResult r;
    std::size_t size = 0;
    if (!readOne(argv[1], r, size)) {
        std::fprintf(stderr, "cannot read %s\n", argv[1]);
        return 1;
    }
    if (!r.file) {
        std::printf("ERROR: %s at %zu of %zu\n", r.error.c_str(), r.endOffset, size);
        return 1;
    }
    std::printf("version %u, %zu sets, %zu of %zu bytes\n", r.file->version, r.file->sets.size(), r.endOffset, size);
    for (const auto& s : r.file->sets) {
        const std::size_t n = s.matrices.empty() ? s.frames.size() : s.matrices.size();
        std::printf("  %-40s %zu frames\n", s.targetName.c_str(), n);
    }
    return r.endOffset == size ? 0 : 1;
}
