// shm_log_info: what an ac_shm_log file holds — and the measurement's own
// limits (rule 13): how many physics packets, at what rate, how many were
// missed, how the graphics page advances.
//
//   shm_log_info <log.oacshm> [--channels]     --channels: first/last value of every physics field

#include "telemetry/shm_log.h"

#include <cstdio>
#include <string>

using namespace oac::telemetry;

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: shm_log_info <log.oacshm> [--channels]\n");
        return 2;
    }
    std::string error;
    const auto log = ShmLog::load(argv[1], &error);
    if (!log) {
        std::fprintf(stderr, "%s\n", error.c_str());
        return 1;
    }
    const double freq = static_cast<double>(log->header.qpcFrequency);
    for (auto kind : {PageKind::Physics, PageKind::Graphics, PageKind::Static}) {
        const auto pages = log->pages(kind);
        const char* name = kind == PageKind::Physics ? "physics" : kind == PageKind::Graphics ? "graphics" : "static";
        if (pages.empty()) {
            std::printf("%s: none\n", name);
            continue;
        }
        long long gaps = 0, backwards = 0, steps = 0;
        for (std::size_t i = 1; i < pages.size(); ++i) {
            const long long d = static_cast<long long>(pages[i]->packetId()) - pages[i - 1]->packetId();
            if (d <= 0) ++backwards;
            else {
                steps += d;
                if (kind == PageKind::Physics && d > 1) gaps += d - 1;
            }
        }
        const double span = static_cast<double>(pages.back()->qpc - pages.front()->qpc) / freq;
        std::printf("%s: %zu records, packetId %d .. %d over %.3f s", name, pages.size(), pages.front()->packetId(),
                    pages.back()->packetId(), span);
        if (pages.size() > 1 && span > 0) {
            std::printf(", %.1f records/s, %.1f packetId/s", static_cast<double>(pages.size() - 1) / span,
                        static_cast<double>(steps) / span);
        }
        if (kind == PageKind::Physics) std::printf(", missed packets %lld", gaps);
        std::printf(", non-increasing %lld\n", backwards);
    }
    if (argc > 2 && std::string(argv[2]) == "--channels") {
        const auto pages = log->pages(PageKind::Physics);
        if (pages.empty()) return 0;
        for (const auto& f : fieldsOf(PageKind::Physics)) {
            for (int i = 0; i < f.count; ++i) {
                std::printf("  %-22s[%2d]  first %-14.7g last %-14.7g\n", f.name, i, fieldValue(pages.front()->bytes, f, i),
                            fieldValue(pages.back()->bytes, f, i));
            }
        }
    }
    return 0;
}
