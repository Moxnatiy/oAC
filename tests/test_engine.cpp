// Engine (docs/functions/ksPhysicsAC.md, "Engine") on a synthetic engine.ini:
// the coast coefficients from [COAST_REF], the limiter cycles, the idle
// torque below MINIMUM, the coast drag above it, the air density.

#include "check.h"
#include "physics/ac_engine.h"
#include "physics/core.h"
#include "physics/engine.h"

#include <cmath>

using namespace oac;
using namespace oac::physics;

int main() {
    PhysicsCore core;
    PhysicsEngine physics(core);
    physics.ambientTemperature = 26.0f;
    const CurveReader noCurves = [](const std::string&) -> std::optional<config::Curve> { return std::nullopt; };

    const auto ini = ks::INIReader::fromText("[HEADER]\nVERSION=1\nCOAST_CURVE=FROM_COAST_REF\n"
                                        "[ENGINE_DATA]\nINERTIA=0.16\nMINIMUM=850\nLIMITER=8500\nLIMITER_HZ=40\n"
                                        "[COAST_REF]\nRPM=8500\nTORQUE=60\nNON_LINEARITY=0\n");
    Engine e(physics, ini, noCurves);
    CHECK(e.inertia == 0.16f);
    CHECK(e.data.minimum == 850);
    CHECK(e.data.limiterCycles == (1000 / 40) / 3); // 8
    CHECK(e.data.coast1 == -(60.0f / ((1.0f - 0.0f) * 8500.0f - 850.0f)));
    CHECK(e.data.coast2 == 0.0f);
    CHECK(e.lifeLeft == 1000.0);
    CHECK(e.rpmDamageThreshold == 8500.0f * 1.05f && e.rpmDamageK == 10.0f);

    // Below MINIMUM with no gas: at least 15 N·m (stall disabled).
    e.step({0.0f, 0.0f, 0.0f, 800.0f}, 0.003f);
    CHECK(e.status.outTorque == 15.0);
    // At MINIMUM: no coast, no power curve (empty) → 0, not below MINIMUM → 0.
    e.step({0.0f, 0.0f, 0.0f, 850.0f}, 0.003f);
    CHECK(e.status.outTorque == 0.0);
    // Above: the coast drag, times the air factor.
    e.step({0.0f, 0.0f, 0.0f, 852.0f}, 0.003f);
    const float air = (1.2922f - 26.0f * 0.0041f) * 0.82630974f;
    CHECK(e.status.outTorque == static_cast<double>(((0.0f - (852.0f - 850.0f) * e.data.coast1) * 0.0f +
                                                     (852.0f - 850.0f) * e.data.coast1) * air));
    CHECK(e.status.outTorque < 0.0);

    // The limiter: above it, gas is cut for limiterCycles steps.
    e.step({1.0f, 0.0f, 0.0f, 8600.0f}, 0.003f);
    CHECK(e.limiterOn == 7 && e.lastInput.gasInput == 0.0f && e.status.isLimiterOn);

    // [COAST_REF] with NON_LINEARITY: the quadratic term.
    const auto ini2 = ks::INIReader::fromText("[HEADER]\nCOAST_CURVE=FROM_COAST_REF\n[ENGINE_DATA]\nMINIMUM=1000\n"
                                         "[COAST_REF]\nRPM=8000\nTORQUE=50\nNON_LINEARITY=0.5\n");
    Engine e2(physics, ini2, noCurves);
    CHECK(e2.data.coast1 == -(50.0f / (0.5f * 8000.0f - 1000.0f)));
    CHECK(e2.data.coast2 == 50.0f / ((0.5f * 8000.0f) * (0.5f * 8000.0f)));

    return CHECK_RESULT();
}
