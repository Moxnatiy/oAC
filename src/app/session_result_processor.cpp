#include "session_result_processor.h"

#include "race_cars.h"
#include "race_manager.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdint>

namespace oac::app {

namespace {

// CVTTSS2SI / CVTTSD2SI to 32 bits: truncation, 0x80000000 out of range
// or for a NaN.
int cvtt(double v) {
    if (!(v > -2147483649.0 && v < 2147483648.0)) return INT_MIN;
    return static_cast<int>(v);
}
// CVTTSS2SI to 64 bits, the low 32 bits kept.
std::uint32_t cvtt64(float v) {
    if (!(v > -9.2233720e18f && v < 9.2233720e18f)) return 0u;
    return static_cast<std::uint32_t>(static_cast<std::int64_t>(v));
}
// (float) of a size_t as the compiler converts it (+ 2⁶⁴ when "negative").
float sizeAsFloat(std::size_t n) { return static_cast<float>(static_cast<std::int64_t>(n)); }

constexpr float kRandScale = 3.0518509e-5f; // 0x38000100

} // namespace

SessionResult SessionResultProcessor::getCompleteAIResults() {
    switch (rm_.currentSession.sessionType) {
    case SessionType::Pratice:
    case SessionType::Qualify: processQualifyResults(); break;
    case SessionType::Race: processRaceResults(); break;
    case SessionType::Drag: break; // processDragResults (0x140166d70): DragMode not ported
    default: fetchBasicResults(); break;
    }
    return res;
}

void SessionResultProcessor::fetchBasicResults() {
    res.laps.clear();
    res.positions.assign(static_cast<std::size_t>(cars_.count()), -1);
    for (int i = 0; i < cars_.count(); ++i) res.laps.push_back(rm_.getLaps(i));
    const auto lb = rm_.getLeaderboard();
    // The original writes positions[k] for every leaderboard entry, past the
    // car count when the leaderboard has more (updateLeaderboard appends).
    for (std::size_t k = 0; k < lb.size() && k < res.positions.size(); ++k)
        res.positions[k] = rm_.isRaceOver(lb[k].carIndex) ? lb[k].carIndex : -1;
}

void SessionResultProcessor::processQualifyResults() {
    res.laps.clear();
    res.positions.clear();
    res.lapCount.clear();
    res.bestLaps.clear();
    struct BestLap {
        int car = -1;
        Lap bestLap;
        std::vector<Lap> laps;
    };
    std::vector<BestLap> bl(static_cast<std::size_t>(cars_.count()));
    std::uint32_t smallest = 0x7fffffff;
    for (int i = 0; i < cars_.count(); ++i) {
        BestLap& b = bl[static_cast<std::size_t>(i)];
        b.car = i;
        b.bestLap = rm_.getBestLap(i);
        b.laps = rm_.getLaps(i);
        if (b.bestLap.time < smallest) smallest = b.bestLap.time;
    }
    Lap overall;
    overall.time = 0x7fffffff;
    int overallCar = -1;
    bool found = false;
    for (int i = 0; i < cars_.count(); ++i) {
        if (rm_.getLapCount(i) == 0) continue;
        const Lap b = rm_.getBestLap(i);
        if (b.time < overall.time) {
            overall = b;
            overallCar = i;
            found = true;
        }
    }
    if (static_cast<int>(smallest) < cvtt(rm_.getSessionTimeLeft()) && !bl.empty()) {
        for (BestLap& b : bl) {
            if (b.car == 0) continue;
            int n = b.laps.empty() ? 1 : cvtt(rm_.getSessionTimeLeft() / static_cast<double>(b.bestLap.time));
            while (n > 0) {
                Lap lap = overall;
                if (!found) {
                    lap.time = 600000;
                } else if (cars_.guiName(overallCar) != cars_.guiName(b.car)) {
                    // The fastest of this car's model, when faster.
                    for (int j = 0; j < cars_.count(); ++j) {
                        if (cars_.guiName(j) != cars_.guiName(b.car) || rm_.getLapCount(j) == 0) continue;
                        const Lap c = rm_.getBestLap(j);
                        if (c.time < lap.time) lap = c;
                    }
                }
                if (rm_.getLapCount(b.car) > 1) lap = b.bestLap;
                const std::uint32_t t0 = lap.time;
                const float r = static_cast<float>(rng_.rand());
                lap.time = lap.time + static_cast<std::uint32_t>(cvtt(((r * kRandScale) - 0.699999988f) * 100.0f));
                const float count = sizeAsFloat(lap.splits.size());
                for (auto& s : lap.splits)
                    s = s - static_cast<std::uint32_t>(cvtt(static_cast<float>(static_cast<int>(t0 - lap.time)) / count));
                if (b.bestLap.time == 0 || lap.time < b.bestLap.time) b.bestLap = lap;
                b.laps.push_back(lap);
                --n;
            }
        }
    }
    for (const BestLap& b : bl) {
        res.bestLaps.push_back(b.bestLap);
        res.laps.push_back(b.laps);
        res.lapCount.push_back(static_cast<int>(b.laps.size()));
    }
    // Lambda 36ece0bc (0x1401640a0): a time before none, then the faster.
    std::stable_sort(bl.begin(), bl.end(), [](const BestLap& a, const BestLap& b) {
        return a.bestLap.time != 0 && (b.bestLap.time == 0 || a.bestLap.time < b.bestLap.time);
    });
    for (const BestLap& b : bl) res.positions.push_back(b.car);
}

void SessionResultProcessor::disqualifyCar(int car, std::vector<int>& positions) {
    const auto it = std::find(positions.begin(), positions.end(), car);
    if (it == positions.end()) return;
    positions.erase(it);
    positions.push_back(car);
}

Lap SessionResultProcessor::getAverageLap(int car) {
    std::vector<Lap> laps = rm_.getLaps(car);
    Lap out;
    out.splits.assign(rm_.getLastLap(car).splits.size(), 0u);
    if (laps.size() > 1) {
        laps.erase(laps.begin());
    } else if (laps.size() == 1) {
        const Lap cur = rm_.getCurrentLap(car);
        if (!cur.splits.empty()) {
            laps[0].splits[0] = cur.splits[0];
            laps[0].time = 0;
            for (std::uint32_t s : laps[0].splits) laps[0].time = laps[0].time + s;
        }
    }
    for (const Lap& l : laps) {
        out.time = out.time + l.time;
        for (std::size_t k = 0; k < out.splits.size(); ++k) out.splits[k] = out.splits[k] + l.splits[k];
    }
    const auto n = static_cast<std::uint64_t>(laps.size()); // 0: the original divides by zero
    if (n == 0) return out;
    out.time = static_cast<std::uint32_t>(static_cast<std::uint64_t>(out.time) / n);
    for (auto& s : out.splits) s = static_cast<std::uint32_t>(static_cast<std::uint64_t>(s) / n);
    return out;
}

void SessionResultProcessor::processRaceResults() {
    fetchBasicResults();
    for (int i = 0; i < cars_.count(); ++i)
        if (!rm_.isRaceOver(i)) res.positions[static_cast<std::size_t>(rm_.getCarRealTimePosition(i))] = i;
    if (!rm_.isRaceOver(0)) {
        const auto it = std::find(res.positions.begin(), res.positions.end(), 0);
        if (it != res.positions.end()) res.positions.erase(it);
        res.positions.push_back(0);
    }
    // A position without a car, or a running car without laps: the laps
    // emptied and only the lap counts given (cars 1.. — the session's laps
    // for those not retired), then done.
    auto earlyOut = [&] {
        res.laps.clear();
        if (cars_.count() < 2) return;
        for (int i = 1; i < cars_.count(); ++i)
            res.lapCount.push_back(!cars_.isRetired(i) ? rm_.currentSession.laps : static_cast<int>(rm_.getLapCount(i)));
    };
    for (std::size_t k = 0; k < res.positions.size(); ++k) {
        const int g = res.positions[k];
        if (g == 0) continue;
        if (g < 0 || g >= cars_.count()) {
            earlyOut();
            return;
        }
        if (!cars_.isRetired(g)) {
            if (rm_.getLapCount(g) == 0) {
                earlyOut();
                return;
            }
        } else {
            disqualifyCar(g, res.positions);
        }
    }
    std::vector<Lap> avg;
    for (int i = 0; i < cars_.count(); ++i) avg.push_back(rm_.getLapCount(i) == 0 ? Lap{} : getAverageLap(i));
    for (int i = 1; i < cars_.count(); ++i) {
        if (cars_.isRetired(i) || rm_.isRaceOver(i)) continue;
        int more = rm_.currentSession.laps - static_cast<int>(rm_.getLapCount(i));
        if (rm_.currentSession.isOver) more = 1;
        for (unsigned k = rm_.getLapCount(i); k < rm_.getLapCount(i) + static_cast<unsigned>(more); ++k) {
            Lap lap = avg[static_cast<std::size_t>(i)];
            const float r = static_cast<float>(rng_.rand());
            const float d = (((r * kRandScale) * 2.0f) - 1.0f) * g_resultDelta;
            lap.time = cvtt64(static_cast<float>(static_cast<std::int64_t>(lap.time)) + d);
            const float n = sizeAsFloat(lap.splits.size());
            for (auto& s : lap.splits) s = cvtt64(d / n + static_cast<float>(static_cast<std::int64_t>(s)));
            res.laps[static_cast<std::size_t>(i)].push_back(lap);
        }
    }
    struct Finisher {
        int guid;
        std::uint32_t totalTime, lapCount;
    };
    struct Retired {
        int guid;
        std::uint32_t lapCount;
    };
    std::vector<Finisher> fin;
    std::vector<Retired> ret;
    for (std::size_t i = 0; i < res.laps.size(); ++i) {
        const int car = static_cast<int>(i);
        if (!cars_.isRetired(car)) {
            std::uint32_t total = 0;
            for (const Lap& l : res.laps[i]) total = total + l.time;
            fin.push_back({car, total, static_cast<std::uint32_t>(res.laps[i].size())});
        } else {
            ret.push_back({car, rm_.getLapCount(car)});
        }
    }
    // Lambda f7bb001a: more laps first, then the smaller total; lambda
    // e351d569: fewer laps first. MSVC's sort below 33 = stable.
    std::stable_sort(fin.begin(), fin.end(), [](const Finisher& a, const Finisher& b) {
        return a.lapCount == b.lapCount ? a.totalTime < b.totalTime : b.lapCount < a.lapCount;
    });
    std::stable_sort(ret.begin(), ret.end(), [](const Retired& a, const Retired& b) { return a.lapCount < b.lapCount; });
    for (std::size_t k = 0; k < fin.size() && k < res.positions.size(); ++k) res.positions[k] = fin[k].guid;
    for (std::size_t k = 0; k < ret.size() && fin.size() + k < res.positions.size(); ++k) res.positions[fin.size() + k] = ret[k].guid;
}

} // namespace oac::app
