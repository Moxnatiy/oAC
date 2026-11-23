// shm_log_info: what an ac_shm_log file holds — and the measurement's own
// limits (rule 13): how many physics packets, at what rate, how many were
// missed, how the graphics page advances.
//
//   shm_log_info <log.oacshm> [--channels] [--stats <field> [--from <s>]]
//     --channels  first/last value of every physics field
//     --dump n    with --stats: the field's values record by record instead
//     --packet k  with --dump: start at packetId k instead of a time
//     --physics-at  with --dump: after each record's packetId, the packetId of
//                 the last physics record logged before it (the loggers'
//                 QPC) — which step a graphics-page value belongs to
//     --stats     mean, standard deviation, min, max and exact zeros of each element of a
//                 physics field over the records from <s> seconds after the
//                 first one (default 0): a settled value and its spread

#include "telemetry/shm_log.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <string>

using namespace oac::telemetry;

namespace {

int stats(const ShmLog& log, const char* field, double from) {
    // The field is looked up in the physics page, then graphics, then static.
    const FieldInfo* info = nullptr;
    PageKind kind = PageKind::Physics;
    for (auto k : {PageKind::Physics, PageKind::Graphics, PageKind::Static}) {
        for (const auto& f : fieldsOf(k)) {
            if (!info && std::strcmp(f.name, field) == 0) {
                info = &f;
                kind = k;
            }
        }
    }
    if (!info) {
        std::fprintf(stderr, "no field '%s' in any page\n", field);
        return 1;
    }
    const auto pages = log.pages(kind);
    if (pages.empty()) return 0;
    const double freq = static_cast<double>(log.header.qpcFrequency);
    const auto start = pages.front()->qpc;
    for (int i = 0; i < info->count; ++i) {
        double sum = 0, sum2 = 0, lo = std::numeric_limits<double>::infinity(), hi = -lo;
        long long n = 0, zeros = 0;
        for (const auto* p : pages) {
            if (static_cast<double>(p->qpc - start) / freq < from) continue;
            const double v = fieldValue(p->bytes, *info, i);
            sum += v;
            sum2 += v * v;
            lo = v < lo ? v : lo;
            hi = v > hi ? v : hi;
            if (v == 0.0) ++zeros;
            ++n;
        }
        if (n == 0) continue;
        const double mean = sum / static_cast<double>(n);
        const double var = sum2 / static_cast<double>(n) - mean * mean;
        std::printf("  %-22s[%2d]  n %-6lld mean %-12.6g sd %-10.4g min %-12.6g max %-12.6g zeros %lld\n", info->name, i, n,
                    mean, std::sqrt(var > 0 ? var : 0), lo, hi, zeros);
    }
    return 0;
}

// --dump n: the field's values record by record (packetId first), n records
// from <s> seconds on — for patterns a mean cannot show.
int dump(const ShmLog& log, const char* field, double from, int count, long fromPacket, bool physicsAt) {
    const FieldInfo* info = nullptr;
    PageKind kind = PageKind::Physics;
    for (auto k : {PageKind::Physics, PageKind::Graphics, PageKind::Static}) {
        for (const auto& f : fieldsOf(k)) {
            if (!info && std::strcmp(f.name, field) == 0) {
                info = &f;
                kind = k;
            }
        }
    }
    if (!info) {
        std::fprintf(stderr, "no field '%s' in any page\n", field);
        return 1;
    }
    const auto pages = log.pages(kind);
    if (pages.empty()) return 0;
    const double freq = static_cast<double>(log.header.qpcFrequency);
    const auto start = pages.front()->qpc;
    int shown = 0;
    const auto physics = log.pages(PageKind::Physics);
    std::size_t ph = 0;
    for (const auto* p : pages) {
        if (static_cast<double>(p->qpc - start) / freq < from) continue;
        if (p->packetId() < fromPacket) continue;
        if (shown++ == count) break;
        std::printf("%d", p->packetId());
        if (physicsAt) {
            // The last physics record the logger read before this one (by
            // the logger's own QPC stamps; -1 before the first).
            while (ph < physics.size() && physics[ph]->qpc <= p->qpc) ++ph;
            std::printf(" %d", ph == 0 ? -1 : physics[ph - 1]->packetId());
        }
        // %.9g: every float printed round-trips to its exact bits.
        for (int i = 0; i < info->count; ++i) std::printf(" %.9g", fieldValue(p->bytes, *info, i));
        std::printf("\n");
    }
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: shm_log_info <log.oacshm> [--channels] [--stats <field> [--from <s>]]\n");
        return 2;
    }
    bool channels = false;
    const char* statsField = nullptr;
    int dumpCount = 0;
    double from = 0.0;
    long fromPacket = -1;
    bool physicsAt = false;
    for (int i = 2; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--channels") channels = true;
        else if (a == "--stats" && i + 1 < argc) statsField = argv[++i];
        else if (a == "--from" && i + 1 < argc) from = std::atof(argv[++i]);
        else if (a == "--dump" && i + 1 < argc) dumpCount = std::atoi(argv[++i]);
        else if (a == "--packet" && i + 1 < argc) fromPacket = std::atol(argv[++i]);
        else if (a == "--physics-at") physicsAt = true;
        else {
            std::fprintf(stderr, "unknown argument %s\n", a.c_str());
            return 2;
        }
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
    if (channels) {
        const auto pages = log->pages(PageKind::Physics);
        if (pages.empty()) return 0;
        for (const auto& f : fieldsOf(PageKind::Physics)) {
            for (int i = 0; i < f.count; ++i) {
                std::printf("  %-22s[%2d]  first %-14.7g last %-14.7g\n", f.name, i, fieldValue(pages.front()->bytes, f, i),
                            fieldValue(pages.back()->bytes, f, i));
            }
        }
    }
    if (statsField && dumpCount > 0) return dump(*log, statsField, from, dumpCount, fromPacket, physicsAt);
    if (statsField) return stats(*log, statsField, from);
    return 0;
}
