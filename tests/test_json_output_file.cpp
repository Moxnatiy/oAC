// JsonOutputFile (docs/functions/acs.md, "JsonOutputFile"): the ctor's root
// keys, endSession's session object and offlineEndSession's laps, totals,
// best laps and race result (0x14010d730), writePlayers (0x14010edb0).

#include "check.h"
#include "json_output_file.h"

#include <string>

using namespace oac;
namespace jw = ks::jsonwriter;

namespace {

ks::wstring dump(const jw::Node& n) {
    jw::Writer w(n);
    w.writeNode(n, 0);
    return w.result;
}

bool has(const ks::wstring& s, const char16_t* part) { return s.find(part) != ks::wstring::npos; }

app::Lap lap(std::uint32_t time, bool valid, std::uint32_t cuts) {
    app::Lap l;
    l.time = time;
    l.isValid = valid;
    l.cuts = cuts;
    l.splits = {time / 3, time / 3};
    l.compound = "SM";
    return l;
}

} // namespace

int main() {
    double now = 0.0;
    app::Session practice;
    practice.name = "Practice \"A\"";
    app::Session race;
    race.sessionType = app::SessionType::Race;
    race.laps = 2;
    app::RaceManager rm({practice, race}, [&] { return now; }, [&] { return now; }, nullptr, nullptr);
    rm.setCurrentSession(0);
    app::JsonOutputFile out(rm, u"magione", u"");
    out.cars.push_back({0, u"Ann", u"lotus_elise_sc", u"0_racing_green"});
    out.cars.push_back({1, u"Bob", u"abarth500", u"red"});
    CHECK(out.sessionCounter.size() == 2 && rm.evOnSessionEnd.size() == 1);
    CHECK(has(dump(out.root), u"\"track\": \"magione\"") && has(dump(out.root), u"\"number_of_sessions\": 2"));

    // Practice: an invalid lap is −1, the best is the fastest valid one.
    app::RaceManager::OnSessionEndEvent ev;
    ev.currentSession = rm.getCurrentSession();
    ev.result.laps = {{lap(90000, true, 0), lap(85000, false, 2), lap(88000, true, 0)}, {}};
    for (const auto& h : rm.evOnSessionEnd) h(ev);
    const ks::wstring p = dump(out.sessions);
    CHECK(has(p, u"\"event\": 0") && has(p, u"\"name\": \"Practice \\\"A\\\"\"") && has(p, u"\"type\": 1"));
    CHECK(has(p, u"\"time\": -1") && has(p, u"\"cuts\": 2") && has(p, u"\"tyre\": \"SM\""));
    CHECK(has(p, u"\"sectors\": [30000, 30000]"));
    CHECK(has(p, u"\"lapstotal\": [3, 0]"));
    CHECK(has(p, u"\"bestLaps\": [\n\t\t\t{\n\t\t\t\t\"car\": 0,\n\t\t\t\t\"time\": 88000,\n\t\t\t\t\"lap\": 2\n\t\t\t}]"));
    CHECK(!has(p, u"raceResult") && out.sessionCounter[0] == 1);

    // Race of 2 laps: only the first two of three written, an invalid lap
    // keeps its time, the result's order.
    rm.setCurrentSession(1);
    ev.currentSession = rm.getCurrentSession();
    ev.result.positions = {1, 0};
    for (const auto& h : rm.evOnSessionEnd) h(ev);
    const ks::wstring r = dump(out.sessions);
    CHECK(has(r, u"\"time\": 85000") && has(r, u"\"lapstotal\": [2, 0]") && has(r, u"\"raceResult\": [1, 0]"));
    CHECK(out.sessionCounter[1] == 1);

    out.writePlayers();
    const ks::wstring pl = dump(out.root);
    CHECK(has(pl, u"\"name\": \"Ann\"") && has(pl, u"\"car\": \"abarth500\"") && has(pl, u"\"skin\": \"0_racing_green\""));
    return CHECK_RESULT();
}
