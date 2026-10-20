// Damper::getForce (0x1402b3280; docs/functions/ksPhysicsAC.md) on synthetic
// rates: the sign convention and the continuity at both thresholds.

#include "check.h"
#include "physics/suspension.h"

#include <cmath>

using namespace oac::physics;

int main() {
    Damper d;
    d.bumpSlow = 3000.0f;
    d.bumpFast = 1200.0f;
    d.reboundSlow = 6000.0f;
    d.reboundFast = 2500.0f;
    d.fastThresholdBump = 0.1f;
    d.fastThresholdRebound = 0.12f;

    // Compression (v > 0) pushes back with a negative force, extension with a
    // positive one; nothing at rest.
    CHECK(d.getForce(0.05f) < 0.0f);
    CHECK(d.getForce(-0.05f) > 0.0f);
    CHECK(d.getForce(0.0f) == 0.0f);

    // Slow ranges are linear in v.
    CHECK(d.getForce(0.05f) == -(0.05f * 3000.0f));
    CHECK(d.getForce(-0.05f) == -(-0.05f * 6000.0f));

    // Continuous at the thresholds; the fast slope beyond.
    CHECK(std::fabs(d.getForce(0.1f) - d.getForce(0.1f + 1e-6f)) < 0.01f);
    CHECK(std::fabs(d.getForce(-0.12f) - d.getForce(-0.12f - 1e-6f)) < 0.01f);
    CHECK(std::fabs((d.getForce(0.3f) - d.getForce(0.2f)) / 0.1f + 1200.0f) < 0.1f);
    CHECK(std::fabs((d.getForce(-0.3f) - d.getForce(-0.2f)) / -0.1f + 2500.0f) < 0.1f);

    return CHECK_RESULT();
}
