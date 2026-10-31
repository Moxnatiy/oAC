// shm_log_merge: two ac_shm_log captures of the same run, taken by two
// loggers at once, into one. A logger drops a packet when every copy it took
// was torn (it was preempted for most of the 3 ms step); two loggers rarely
// drop the same one. The physics pages are the union by packetId; a packet
// both hold must be byte-identical (counted and reported if not — the
// confirmation in ac_shm_log would then be wrong). Graphics and static pages
// are taken from the first capture.
//
//   shm_log_merge <a.oacshm> <b.oacshm> <out.oacshm>

#include "telemetry/shm_log.h"

#include <cstdio>
#include <map>

using namespace oac::telemetry;

int main(int argc, char** argv) {
    if (argc != 4) {
        std::fprintf(stderr, "usage: shm_log_merge <a.oacshm> <b.oacshm> <out.oacshm>\n");
        return 2;
    }
    std::string error;
    const auto a = ShmLog::load(argv[1], &error);
    if (!a) {
        std::fprintf(stderr, "%s: %s\n", argv[1], error.c_str());
        return 1;
    }
    const auto b = ShmLog::load(argv[2], &error);
    if (!b) {
        std::fprintf(stderr, "%s: %s\n", argv[2], error.c_str());
        return 1;
    }
    std::map<std::int32_t, const ShmRecord*> physics;
    for (const ShmRecord* r : a->pages(PageKind::Physics)) physics.emplace(r->packetId(), r);
    const std::size_t fromA = physics.size();
    std::size_t fromB = 0, both = 0, differ = 0;
    for (const ShmRecord* r : b->pages(PageKind::Physics)) {
        const auto [it, added] = physics.emplace(r->packetId(), r);
        if (added) {
            ++fromB;
        } else {
            ++both;
            if (it->second->bytes != r->bytes) {
                ++differ;
                std::printf("packet %d differs between the two captures\n", r->packetId());
            }
        }
    }
    std::FILE* f = std::fopen(argv[3], "wb");
    if (!f) {
        std::fprintf(stderr, "cannot write %s\n", argv[3]);
        return 1;
    }
    std::fwrite(&a->header, sizeof a->header, 1, f);
    auto write = [f](const ShmRecord& r) {
        ShmLogRecordHeader h{r.qpc, static_cast<std::uint32_t>(r.bytes.size()), static_cast<std::uint8_t>(r.page), {0, 0, 0}};
        std::fwrite(&h, sizeof h, 1, f);
        std::fwrite(r.bytes.data(), 1, r.bytes.size(), f);
    };
    for (const ShmRecord& r : a->records)
        if (r.page != PageKind::Physics) write(r);
    std::int32_t last = INT32_MIN;
    std::size_t gaps = 0;
    for (const auto& [id, r] : physics) {
        if (last != INT32_MIN && id > last + 1) gaps += static_cast<std::size_t>(id - last - 1);
        last = id;
        write(*r);
    }
    std::fclose(f);
    std::printf("physics: %zu from %s, %zu more from %s (%zu in both, %zu differing); %zu packets missing from both\n", fromA, argv[1],
                fromB, argv[2], both, differ, gaps);
    return differ == 0 ? 0 : 1;
}
