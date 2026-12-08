#pragma once

// JsonOutputFile (acs.pdb, 0xc0 bytes): the GameObject "JSON_OUTPUT_FILE"
// that collects each finished session and, at Sim::shutdown, writes
// Documents/Assetto Corsa/out/race_out.json — the results the launcher
// shows. docs/functions/acs.md, "JsonOutputFile".

#include "kscommon/json_writer.h"
#include "kscommon/string_utility.h"
#include "race_manager.h"

#include <vector>

namespace oac::app {

// What JsonOutputFile reads of each Sim::getCar(i), in Sim::cars order.
struct JsonOutputCar {
    int guid = 0;                // CarAvatar::getGuid (0x1400d3500)
    ks::wstring driverName;      // CarAvatar::driverInfo.name
    ks::wstring unixName;        // CarAvatar::unixName (+0x138)
    ks::wstring currentSkin;     // CarAvatar::getCurrentSkin (0x140096eb0)
};

class JsonOutputFile {
public:
    // JsonOutputFile(sim) (0x14010c0e0): sessionCounter sized to
    // RaceManager::getSessionCount; root "track" = the TrackAvatar's name,
    // or name + "-" + config when TrackAvatar::getConfig is not empty (not
    // escaped); "number_of_sessions"; then a handler on
    // RaceManager::evOnSessionEnd (lambda 3b84ba4a, _Do_call 0x14010c4f0 →
    // endSession).
    JsonOutputFile(RaceManager& rm, const ks::wstring& trackName, const ks::wstring& trackConfig);

    // endSession(ev) (0x14010d310): an Object with "event" (this session
    // index's counter), "name" (escaped), "type", "lapsCount", "duration"
    // (Value(float)); then offlineEndSession (Sim::client null — ours
    // always; onlineEndSession 0x14010e1b0 not ported); the counter + 1;
    // the Object appended to `sessions`.
    void endSession(const RaceManager::OnSessionEndEvent& ev);
    // offlineEndSession(o, ev) (0x14010d730).
    void offlineEndSession(ks::jsonwriter::Object& o, const RaceManager::OnSessionEndEvent& ev);
    // writeOutputFile (0x14010ecc0): writePlayers, root "sessions",
    // addExtraSessionInfo, then jsonwriter::FileWriter::WriteFile(
    // getDocumentPath() + L"\\Assetto Corsa\\out\\race_out.json").
    void writeOutputFile();
    // writePlayers (0x14010edb0): root "players", one Object per car:
    // "name" (driverInfo.name), "car" (unixName), "skin"
    // (Path::getFileName(getCurrentSkin())), each escaped.
    void writePlayers();
    // addExtraSessionInfo (0x14010c5e0): root "extras". The TimeAttack /
    // Drift / Drag objects and the GameMode ("special_event") are not
    // ported (docs/not-ported.md): getGameObject finds none, so only
    // {"name": "bestlap", "time": RaceManager::getInstanceBestLap(car 0)}.
    void addExtraSessionInfo();

    std::vector<JsonOutputCar> cars; // Sim::cars as the functions read them
    // 0x58 sim: not kept (its RaceManager is rm_, its cars `cars`).
    SessionType currentSessionType = SessionType::Pratice; // 0x60 — not used yet (none of the functions read writes it)
    ks::jsonwriter::Object root;     // 0x68
    ks::jsonwriter::Array sessions;  // 0x88
    std::vector<int> sessionCounter; // 0xa8

private:
    RaceManager& rm_;
};

} // namespace oac::app
