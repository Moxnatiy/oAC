#pragma once

// The driver's inputs the original used, step by step, as its physics page
// records them (SharedMemoryWriter::updatePhysics, 0x140186ef0: gas, brake,
// steerAngle ← car->controls.gas, .brake, .steer, written after the step;
// docs/research/06-driven-case.md). Fed back into our car before the same
// step, they drive ours with the original's inputs.
//
// What the page cannot give: the handbrake, the gear paddles (gearUp/gearDn)
// and the clutch the controls provider returned (the auto clutch overwrites
// it inside the step). The page's gas is the provider's raised by AutoBlip —
// max(gas, profile), which gives the same value when applied again.

#include "telemetry/shm_log.h"

#include <cstdint>
#include <optional>
#include <unordered_map>

namespace oac::telemetry {

struct RecordedControl {
    float gas = 0.0f, brake = 0.0f, steer = 0.0f;
    // The page's gear (0 reverse, 1 neutral, 2 first…) after the step: not an
    // input, but it tells the auto shifter's cutoff from a released key.
    std::int32_t gear = 0;
};

class RecordedControls {
public:
    explicit RecordedControls(const ShmLog& log);
    // The page with this packetId; nullopt when the logger missed it.
    std::optional<RecordedControl> at(std::int32_t packetId) const;
    std::size_t size() const { return byPacket_.size(); }

private:
    std::unordered_map<std::int32_t, RecordedControl> byPacket_;
};

} // namespace oac::telemetry
