// Damper::getForce (0x1402b3280; docs/functions/ksPhysicsAC.md) on synthetic
// rates: the sign convention and the continuity at both thresholds. The
// suspension's damage (ksPhysicsAC.md, "The damage's other functions").

#include "check.h"
#include "kscommon/ini_reader.h"
#include "physics/core.h"
#include "physics/rigid_body.h"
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

    // Suspension::setDamage (0x1402c31e0), getDamage (0x1402c1500),
    // resetDamage (0x1402c31d0) on a synthetic suspensions.ini.
    {
        PhysicsCore core;
        RigidBody body(core);
        body.setMassBox(1000.0f, 1.0f, 1.0f, 3.0f);
        const auto ini = oac::ks::INIReader::fromText(u"[HEADER]\nVERSION=1\n[BASIC]\nWHEELBASE=2.4\nCG_LOCATION=0.5\n"
                                                 u"[FRONT]\nTRACK=1.5\nBASEY=0.3\nHUB_MASS=20\n"
                                                 u"[DAMAGE]\nMIN_VELOCITY=20\nGAIN=0.001\nMAX_DAMAGE=0.05\nDEBUG_LOG=1\n");
        Suspension s(core, body, ini, 0);
        const auto& dd = s.damageData;
        CHECK(dd.minVelocity == 20.0f && dd.damageGain == 0.001f && dd.maxDamage == 0.05f && dd.isDebug);
        s.setDamage(10.0f); // not above MIN_VELOCITY: no damage, but logged
        CHECK(dd.damageAmount == 0.0f && dd.lastAmount == 10.0f && s.getDamage() == 0.0f);
        s.setDamage(40.0f); // (40 − 20) · 0.001
        CHECK(dd.damageAmount == (40.0f - 20.0f) * 0.001f);
        CHECK(s.getDamage() == dd.damageAmount / 0.05f);
        s.setDamage(500.0f); // clamped to MAX_DAMAGE
        CHECK(dd.damageAmount == 0.05f && s.getDamage() == 1.0f);
        s.setDamage(30.0f); // an assignment: a smaller hit lowers it
        CHECK(dd.damageAmount == (30.0f - 20.0f) * 0.001f);
        s.resetDamage();
        CHECK(dd.damageAmount == 0.0f);
    }

    return CHECK_RESULT();
}
