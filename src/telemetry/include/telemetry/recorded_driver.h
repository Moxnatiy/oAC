#pragma once

// The original's recorded inputs fed into car 0 before each step — the
// driver of a replayed capture (docs/research/06-driven-case.md, third
// pass). Shared by tools/rest_probe (--inputs) and the app (--drive).
// RecordedControls gives the page's gas, brake, steer per packet; this
// adds what the page hides: the auto shifter's gas cutoff (the page's gas
// is zeroed while it runs — the provider's gas is held instead).

#include "physics/car.h"
#include "telemetry/recorded_controls.h"

#include <cstdint>

namespace oac::telemetry {

class RecordedDriver {
public:
    explicit RecordedDriver(const RecordedControls& inputs) : inputs_(inputs) {}
    // Before the step that pairs with `packet`: the car's controls from the
    // page; a missed page keeps the previous step's controls (counted).
    void apply(physics::Car& car, std::int32_t packet);

    long missedInputs = 0, heldGas = 0, heldMismatch = 0;

private:
    const RecordedControls& inputs_;
    float providerGas_ = 0.0f;
};

} // namespace oac::telemetry
