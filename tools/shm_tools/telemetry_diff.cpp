// telemetry_diff: two shared-memory logs (the original's and ours, or two runs
// of either) → the first step and channel where they part.
//
//   telemetry_diff <a.oacshm> <b.oacshm> [--tolerance 0] [--skip field,field]
//                  [--by-order] [--offset N] [--steps M] [--summary] [--drop-a p1,p2] [--tolerate-stale]
//
// Physics pages are aligned by order from each log's first packet (step k of
// A against step k of B); a log with missed packets is reported, not
// silently re-aligned. Every numeric field element is compared; the default
// tolerance is 0 — bit-for-bit is the goal (CLAUDE.md).

#include "telemetry/shm_log.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <sstream>
#include <string>

using namespace oac::telemetry;

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: telemetry_diff <a.oacshm> <b.oacshm> [--tolerance x] [--skip f1,f2]\n");
        return 2;
    }
    double tolerance = 0.0;
    std::set<std::string> skip = {"packetId"};
    for (int i = 3; i + 1 < argc; ++i) {
        const std::string opt = argv[i];
        if (opt == "--tolerance") tolerance = std::atof(argv[++i]);
        else if (opt == "--skip") {
            ++i;
            std::stringstream ss(argv[i]);
            std::string item;
            while (std::getline(ss, item, ',')) skip.insert(item);
        }
    }
    std::string error;
    const auto a = ShmLog::load(argv[1], &error);
    const auto b = a ? ShmLog::load(argv[2], &error) : std::nullopt;
    if (!a || !b) {
        std::fprintf(stderr, "%s\n", error.c_str());
        return 1;
    }
    const auto pa = a->pages(PageKind::Physics);
    const auto pb = b->pages(PageKind::Physics);
    auto gaps = [](const std::vector<const ShmRecord*>& p) {
        long long g = 0;
        for (std::size_t i = 1; i < p.size(); ++i) {
            const long long d = static_cast<long long>(p[i]->packetId()) - p[i - 1]->packetId();
            if (d > 1) g += d - 1;
        }
        return g;
    };
    std::printf("A: %zu physics pages (missed %lld); B: %zu (missed %lld)\n", pa.size(), gaps(pa), pb.size(), gaps(pb));
    // packetId counts physics steps since the page was first published (300
    // steps into the session — acs.md), so equal packetIds are the same step
    // of two sessions. Pairs are made by packetId where the logs overlap;
    // with --by-order, by position from each log's start instead. --offset N
    // pairs A's packetId p with B's p − N (a respawn at A's packet N against
    // B's step 0); --steps M stops after M pairs.
    // --drop-a p1,p2: A's packets left out of the pairs — torn reads, a page
    // the logger caught while the game was writing it (part of it from the
    // next step, the rest from the step before; 03-car-at-rest.md,
    // nineteenth pass). Each one is printed, never dropped silently.
    bool byOrder = false;
    long long offset = 0, maxSteps = -1;
    std::set<long long> dropA;
    for (int i = 3; i < argc; ++i) {
        const std::string opt = argv[i];
        byOrder |= opt == "--by-order";
        if (opt == "--offset" && i + 1 < argc) offset = std::atoll(argv[i + 1]);
        if (opt == "--steps" && i + 1 < argc) maxSteps = std::atoll(argv[i + 1]);
        if (opt == "--drop-a" && i + 1 < argc) {
            std::stringstream ss(argv[i + 1]);
            std::string id;
            while (std::getline(ss, id, ',')) dropA.insert(std::atoll(id.c_str()));
        }
    }
    for (long long id : dropA) std::printf("dropped: A's packet %lld\n", id);
    std::vector<std::pair<const ShmRecord*, const ShmRecord*>> pairs;
    if (byOrder) {
        for (std::size_t k = 0; k < pa.size() && k < pb.size(); ++k) pairs.emplace_back(pa[k], pb[k]);
    } else {
        std::size_t i = 0, j = 0;
        while (i < pa.size() && j < pb.size()) {
            if (dropA.count(pa[i]->packetId())) {
                ++i;
                continue;
            }
            const long long ia = static_cast<long long>(pa[i]->packetId()) - offset;
            const long long jb = pb[j]->packetId();
            if (ia < jb) ++i;
            else if (jb < ia) ++j;
            else pairs.emplace_back(pa[i++], pb[j++]);
        }
    }
    if (maxSteps >= 0 && pairs.size() > static_cast<std::size_t>(maxSteps)) pairs.resize(static_cast<std::size_t>(maxSteps));
    std::printf("compared steps: %zu (%s)\n", pairs.size(), byOrder ? "by order" : "by packetId");
    // --tolerate-stale: A's element also counts as equal when it is the
    // previous step's value in both logs — what a torn read of A's page shows
    // (the logger caught the page while the game was writing it: part from
    // this step, part still from the one before). Counted and printed.
    bool tolerateStale = false;
    for (int i = 3; i < argc; ++i) tolerateStale |= std::string(argv[i]) == "--tolerate-stale";
    const std::size_t n = pairs.size();
    std::size_t diverged = 0, stale = 0;
    std::set<int> stalePackets;
    bool first = true;
    for (std::size_t k = 0; k < n; ++k) {
        const ShmRecord* ra = pairs[k].first;
        const ShmRecord* rb = pairs[k].second;
        for (const auto& f : fieldsOf(PageKind::Physics)) {
            if (skip.count(f.name)) continue;
            for (int i = 0; i < f.count; ++i) {
                const double va = fieldValue(ra->bytes, f, i);
                const double vb = fieldValue(rb->bytes, f, i);
                const bool same = (std::isnan(va) && std::isnan(vb)) || std::fabs(va - vb) <= tolerance;
                if (same) continue;
                if (tolerateStale && k > 0 && va == fieldValue(pairs[k - 1].first->bytes, f, i) &&
                    va == fieldValue(pairs[k - 1].second->bytes, f, i)) {
                    ++stale;
                    stalePackets.insert(ra->packetId());
                    continue;
                }
                ++diverged;
                if (first) {
                    std::printf("first divergence: pair %zu (packetId A %d, B %d), %s[%d]: A %.9g  B %.9g\n", k, ra->packetId(),
                                rb->packetId(), f.name, i, va, vb);
                    first = false;
                }
            }
        }
    }
    if (tolerateStale) std::printf("stale elements tolerated: %zu, in %zu of A's packets\n", stale, stalePackets.size());
    if (first) std::printf("no divergence over %zu steps (tolerance %g)\n", n, tolerance);
    else std::printf("%zu differing field elements in %zu steps\n", diverged, n);

    // --summary: per channel, the largest |A - B| over all compared steps and
    // the first pair where it differs at all.
    bool summary = false;
    for (int i = 3; i < argc; ++i) summary |= std::string(argv[i]) == "--summary";
    if (summary && n > 0) {
        for (const auto& f : fieldsOf(PageKind::Physics)) {
            if (skip.count(f.name)) continue;
            for (int i = 0; i < f.count; ++i) {
                double maxDiff = 0, maxAbs = 0;
                long long firstPair = -1;
                for (std::size_t k = 0; k < n; ++k) {
                    const double va = fieldValue(pairs[k].first->bytes, f, i);
                    const double vb = fieldValue(pairs[k].second->bytes, f, i);
                    const double d = std::fabs(va - vb);
                    if (d > 0 && firstPair < 0) firstPair = static_cast<long long>(k);
                    if (d > maxDiff) maxDiff = d;
                    if (std::fabs(va) > maxAbs) maxAbs = std::fabs(va);
                }
                if (maxDiff > 0) {
                    std::printf("  %-22s[%2d]  max |A-B| %-12.6g (max |A| %-12.6g)  first at pair %lld\n", f.name, i, maxDiff, maxAbs,
                                firstPair);
                }
            }
        }
    }
    return first ? 0 : 1;
}
