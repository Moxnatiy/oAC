// telemetry::RecordedControls on a synthetic log: each physics page's gas,
// brake and steerAngle by its packetId; a missing packet gives nothing;
// graphics pages and short records are ignored.

#include "check.h"
#include "telemetry/recorded_controls.h"

#include <cstring>

using namespace oac::telemetry;

namespace {

ShmRecord physicsPage(std::int32_t id, float gas, float brake, float steer) {
    SPageFilePhysics p{};
    p.packetId = id;
    p.gas = gas;
    p.brake = brake;
    p.steerAngle = steer;
    ShmRecord r{PageKind::Physics, 0, std::vector<std::uint8_t>(sizeof p)};
    std::memcpy(r.bytes.data(), &p, sizeof p);
    return r;
}

} // namespace

int main() {
    ShmLog log;
    log.records.push_back(physicsPage(10, 0.5f, 0.0f, -0.25f));
    log.records.push_back(physicsPage(12, 0.0f, 1.0f, 0.0f));
    log.records.push_back({PageKind::Graphics, 0, std::vector<std::uint8_t>(sizeof(SPageFileGraphic))});
    log.records.push_back({PageKind::Physics, 0, std::vector<std::uint8_t>(8)});
    const RecordedControls rc(log);
    CHECK(rc.size() == 2);
    const auto a = rc.at(10);
    CHECK(a && a->gas == 0.5f && a->brake == 0.0f && a->steer == -0.25f);
    CHECK(!rc.at(11));
    const auto b = rc.at(12);
    CHECK(b && b->gas == 0.0f && b->brake == 1.0f && b->steer == 0.0f);
    return CHECK_RESULT();
}
