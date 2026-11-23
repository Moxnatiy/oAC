#include "telemetry/recorded_driver.h"

#include <cmath>

namespace oac::telemetry {

void RecordedDriver::apply(physics::Car& c, std::int32_t packet) {
    const auto rc = inputs_.at(packet);
    if (!rc) {
        ++missedInputs;
        return;
    }
    // The page's gas is written after AutoShifter::step, which zeroes
    // controls.gas while its gasCutoff runs (0x1402ba7f0) — after
    // Autoclutch::step has read the provider's gas. A released key gives 0
    // at once too (KeyboardCarControl::acquireControls, 0x14010f2e0). A drop
    // to 0 is the cutoff when ours' cutoff is running (gasCutoff > 0: the
    // original's is the same while the two agree), or when it starts here:
    // the shifter starts it only with an upshift and the gas above 0.2f
    // (0x1402ba7f0), so the recorded gear must rise above the one before
    // this step within the cutoff's length (GAS_CUTOFF_TIME / 3 ms + 1
    // steps; a downshift, which cuts nothing, ends lower). Then the
    // provider's gas is held (06-driven-case.md). A key released inside a
    // cutoff is not seen: counted.
    auto cutoff = [&]() {
        if (rc->gas != 0.0f || !(0.0f < providerGas_)) return false;
        if (0.0f < c.autoShift().gasCutoff) return true;
        if (!(0.2f < providerGas_)) return false;
        const auto before = inputs_.at(packet - 1);
        if (!before) return false;
        const long n = static_cast<long>(c.autoShift().gasCutoffTime / 0.003f) + 1;
        for (long k = 0; k <= n; ++k) {
            const auto ahead = inputs_.at(packet + static_cast<std::int32_t>(k));
            if (ahead && ahead->gear > before->gear) return true;
        }
        return false;
    };
    if (cutoff()) {
        c.controls.gas = providerGas_;
        ++heldGas;
    } else {
        if (heldGas > 0 && rc->gas != providerGas_ && 0.0121f < std::fabs(rc->gas - providerGas_)) ++heldMismatch;
        providerGas_ = rc->gas;
        c.controls.gas = rc->gas;
    }
    c.controls.brake = rc->brake;
    c.controls.steer = rc->steer;
    // The keyboard provider writes the paddles from the keys every step
    // (KeyboardCarControl::acquireControls, 0x14010f2e0): none pressed in
    // these cases — false. AutoShifter::step returns early while either is
    // set (0x1402ba7f0), so a request it made must not outlive the step.
    c.controls.gearUp = false;
    c.controls.gearDn = false;
}

} // namespace oac::telemetry
