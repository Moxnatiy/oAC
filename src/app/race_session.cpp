#include "race_session.h"

#include <cstdio>

namespace oac::app {

std::vector<Session> readSessions(const config::Ini& ini) {
    // RaceManager::initOffline (0x14013a6c0), the loop over SESSION_n:
    // getInt is 0 for a missing key (INIReader::getInt, ksCommon.md).
    auto getInt = [&ini](const std::string& s, const std::string& k) { return ini.getInt(s, k).value_or(0); };
    std::vector<Session> sessions;
    for (int n = 0;; ++n) {
        const std::string sec = "SESSION_" + std::to_string(n);
        if (!ini.hasSection(sec)) break;
        Session s;
        s.name = ini.getString(sec, "NAME");
        const int type = getInt(sec, "TYPE");
        s.sessionType = static_cast<SessionType>(type);
        if (type > 0 && type < 3) {
            // Practice, qualify: the duration.
            s.durationMinutes = static_cast<float>(getInt(sec, "DURATION_MINUTES"));
        } else if (type == 3) {
            // Race: laps; none → a timed race, its duration and the extra lap
            // ("ADDITITIONAL_LAP", sic).
            s.laps = getInt(sec, "LAPS");
            s.durationMinutes = 0.0f;
            s.isTimedRace = false;
            s.hasAdditionalLap = false;
            if (s.laps == 0) {
                s.durationMinutes = static_cast<float>(getInt(sec, "DURATION_MINUTES"));
                s.isTimedRace = true;
                s.hasAdditionalLap = getInt(sec, "ADDITITIONAL_LAP") != 0;
            }
            s.forcedPosition = ini.hasKey(sec, "STARTING_POSITION") ? getInt(sec, "STARTING_POSITION") : getInt("RACE", "CARS");
        }
        // type 4 (hotlap) sets a flag of initOffline's own (not read).
        s.spawSet = ini.getString(sec, "SPAWN_SET");
        sessions.push_back(s);
    }
    return sessions;
}

std::string timeToWString(int ms, bool ticks, bool hours) {
    // timeToWString (0x1400b34c0): integer division by 1000, 3600, 60.
    const int seconds = ms / 1000;
    const int h = seconds / 3600;
    const int m = seconds / 60 - h * 60;
    const int s = seconds - (h * 60 + m) * 60;
    char buf[50];
    if (ms < 1) {
        std::snprintf(buf, sizeof buf, ticks ? "0'00\"" : "0:00");
    } else if (h < 1) {
        // Under an hour the minutes are seconds / 60 (h = 0).
        std::snprintf(buf, sizeof buf, ticks ? "%i'%02i\"" : "%i:%02i", m, s);
    } else if (hours) {
        std::snprintf(buf, sizeof buf, ticks ? "%i'%02i'%02i" : "%i:%02i:%02i", h, m, s);
    } else {
        std::snprintf(buf, sizeof buf, "%ih%02im", h, m);
    }
    return buf;
}

std::string toUpperC(std::string s) {
    for (char& c : s) {
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    }
    return s;
}

} // namespace oac::app
