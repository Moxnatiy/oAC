#include "telemetry/recorded_controls.h"

#include <cstddef>
#include <cstring>

namespace oac::telemetry {

RecordedControls::RecordedControls(const ShmLog& log) {
    for (const ShmRecord* r : log.pages(PageKind::Physics)) {
        if (r->bytes.size() < sizeof(SPageFilePhysics)) continue;
        SPageFilePhysics p;
        std::memcpy(&p, r->bytes.data(), sizeof p);
        byPacket_[p.packetId] = {p.gas, p.brake, p.steerAngle, p.gear};
    }
}

std::optional<RecordedControl> RecordedControls::at(std::int32_t packetId) const {
    const auto it = byPacket_.find(packetId);
    if (it == byPacket_.end()) return std::nullopt;
    return it->second;
}

} // namespace oac::telemetry
