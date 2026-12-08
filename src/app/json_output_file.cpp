#include "json_output_file.h"

#include "kscommon/path.h"

#include <cassert>
#include <cstdint>

namespace oac::app {

namespace jw = ks::jsonwriter;
using ks::wstring;

JsonOutputFile::JsonOutputFile(RaceManager& rm, const wstring& trackName, const wstring& trackConfig) : rm_(rm) {
    sessionCounter.resize(rm.getSessionCount());
    if (trackConfig.empty()) root.Add(u"track", jw::Value(trackName));
    else root.Add(u"track", jw::Value(trackName + u"-" + trackConfig));
    root.Add(u"number_of_sessions", jw::Value(static_cast<int>(rm.getSessionCount())));
    rm.evOnSessionEnd.push_back([this](const RaceManager::OnSessionEndEvent& ev) { endSession(ev); });
}

void JsonOutputFile::endSession(const RaceManager::OnSessionEndEvent& ev) {
    jw::Object o;
    const int index = rm_.getCurrentSessionIndex();
    o.Add(u"event", jw::Value(sessionCounter[static_cast<std::size_t>(index)]));
    o.Add(u"name", jw::Value(ks::ksEscapeJsonDoubleQuotesAndBackslash(ks::widen(rm_.getCurrentSession().name))));
    o.Add(u"type", jw::Value(static_cast<int>(rm_.getCurrentSessionType())));
    o.Add(u"lapsCount", jw::Value(rm_.getCurrentSession().laps));
    o.Add(u"duration", jw::Value(rm_.getCurrentSession().durationMinutes));
    offlineEndSession(o, ev);
    ++sessionCounter[static_cast<std::size_t>(rm_.getCurrentSessionIndex())];
    sessions.Add(o);
}

void JsonOutputFile::offlineEndSession(jw::Object& o, const RaceManager::OnSessionEndEvent& ev) {
    // JSONLap (acs.pdb, 8 bytes): {lapCount, lapTime}; the vector's
    // default fill (_Uninit_def_fill_n 0x14010c000) writes 0 and
    // 0xffffffff.
    struct JSONLap {
        std::uint32_t lapCount = 0;
        std::uint32_t lapTime = 0xffffffffu;
    };
    jw::Array laps;
    const unsigned n = static_cast<unsigned>(cars.size());
    std::vector<int> lapTotals(n, 0);
    std::vector<JSONLap> best(n);
    for (unsigned i = 0; i < n; ++i) {
        const JsonOutputCar& car = cars[i];
        if (ev.result.laps.empty()) continue;
        // result.laps[i]: by the car's index, not its guid (0x14010d839).
        assert(i < ev.result.laps.size());
        const std::vector<Lap> carLaps = ev.result.laps[i];
        // The count: min(laps, session.laps) by a signed compare (CMP;
        // CMOVGE at 0x14010d883), all of them when that is 0.
        const int count = static_cast<int>(carLaps.size());
        int limit = count >= ev.currentSession.laps ? ev.currentSession.laps : count;
        if (limit == 0) limit = count;
        for (unsigned j = 0; j < static_cast<unsigned>(limit); ++j) {
            const Lap& lap = carLaps[j];
            jw::Object l;
            l.Add(u"lap", jw::Value(static_cast<int>(j)));
            l.Add(u"car", jw::Value(car.guid));
            jw::Array sectors;
            for (std::uint32_t s : lap.splits) sectors.Add(jw::Value(static_cast<int>(s)));
            l.Add(u"sectors", sectors);
            // An invalid lap's time is −1 (OR EDX,0xffffffff at 0x14010da4f)
            // outside a race.
            if (!lap.isValid && ev.currentSession.sessionType != SessionType::Race) l.Add(u"time", jw::Value(-1));
            else l.Add(u"time", jw::Value(static_cast<int>(lap.time)));
            l.Add(u"cuts", jw::Value(static_cast<int>(lap.cuts)));
            l.Add(u"tyre", jw::Value(ks::ksEscapeJsonDoubleQuotesAndBackslash(ks::widen(lap.compound))));
            laps.Add(l);
            // The best: a valid lap with a time, below the best's (an
            // unsigned compare), by the car's guid.
            JSONLap& b = best[static_cast<std::size_t>(car.guid)];
            if (lap.time < b.lapTime && lap.time != 0 && lap.isValid) {
                b.lapCount = j;
                b.lapTime = lap.time;
            }
            ++lapTotals[static_cast<std::size_t>(car.guid)];
        }
    }
    o.Add(u"laps", laps);
    jw::Array totals;
    for (int t : lapTotals) totals.Add(jw::Value(t));
    o.Add(u"lapstotal", totals);
    jw::Array bestLaps;
    for (unsigned i = 0; i < n; ++i) {
        const JSONLap& b = best[static_cast<std::size_t>(cars[i].guid)];
        jw::Object e;
        e.Add(u"car", jw::Value(static_cast<int>(i)));
        e.Add(u"time", jw::Value(static_cast<int>(b.lapTime)));
        e.Add(u"lap", jw::Value(static_cast<int>(b.lapCount)));
        if (b.lapTime != 0xffffffffu) bestLaps.Add(e);
    }
    o.Add(u"bestLaps", bestLaps);
    if (ev.currentSession.sessionType == SessionType::Race) {
        jw::Array result;
        for (int g : ev.result.positions) result.Add(jw::Value(g));
        o.Add(u"raceResult", result);
    }
}

void JsonOutputFile::writePlayers() {
    jw::Array players;
    for (const JsonOutputCar& car : cars) {
        jw::Object p;
        p.Add(u"name", jw::Value(ks::ksEscapeJsonDoubleQuotesAndBackslash(car.driverName)));
        p.Add(u"car", jw::Value(ks::ksEscapeJsonDoubleQuotesAndBackslash(car.unixName)));
        p.Add(u"skin", jw::Value(ks::ksEscapeJsonDoubleQuotesAndBackslash(ks::Path::getFileName(car.currentSkin))));
        players.Add(p);
    }
    root.Add(u"players", players);
}

void JsonOutputFile::addExtraSessionInfo() {
    jw::Array extras;
    jw::Object bestlap;
    bestlap.Add(u"name", jw::Value(u"bestlap"));
    // Sim::getCar(0): car 0's index into getInstanceBestLap.
    bestlap.Add(u"time", jw::Value(rm_.getInstanceBestLap(cars.empty() ? 0 : cars[0].guid)));
    extras.Add(bestlap);
    root.Add(u"extras", extras);
}

void JsonOutputFile::writeOutputFile() {
    writePlayers();
    root.Add(u"sessions", sessions);
    addExtraSessionInfo();
    jw::FileWriter::WriteFile(ks::Path::getDocumentPath() + u"\\Assetto Corsa\\out\\race_out.json", root);
}

} // namespace oac::app
