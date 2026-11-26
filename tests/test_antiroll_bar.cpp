// AntirollBar::step (0x1402bb640; docs/functions/ksPhysicsAC.md,
// "AntirollBar") on a synthetic axle: the hubs are pushed toward each other's
// height by k · Δy along the body's up, the body takes the opposite forces at
// the hubs' local positions, and a bar with k = 0 does nothing.

#include "check.h"
#include "kscommon/ini_reader.h"
#include "physics/antiroll_bar.h"
#include "physics/core.h"
#include "physics/rigid_body.h"
#include "physics/suspension.h"

#include <cmath>

using namespace oac::physics;

namespace {

bool near(float a, float b) { return std::fabs(a - b) < 1e-4f; }

} // namespace

int main() {
    PhysicsCore core;
    RigidBody body(core);
    body.setMassBox(1000.0f, 1.0f, 1.0f, 1.0f);
    const auto ini = oac::ks::INIReader::fromText("[HEADER]\nVERSION=3\n[BASIC]\nWHEELBASE=2\nCG_LOCATION=0.5\n"
                                             "[FRONT]\nTYPE=DWB\nBASEY=0\nTRACK=1.5\nHUB_MASS=20\nSPRING_RATE=50000\n"
                                             "[REAR]\nTYPE=DWB\nBASEY=0\nTRACK=1.5\nHUB_MASS=20\nSPRING_RATE=50000\n");
    Suspension left(core, body, ini, 0);
    Suspension right(core, body, ini, 1);

    // The left hub 1 cm above the right one, the body level at the origin.
    const auto pl = left.getHubWorldMatrix();
    const auto pr = right.getHubWorldMatrix();
    left.hub().setPosition({pl.M41, pl.M42 + 0.01f, pl.M43});
    right.hub().setPosition({pr.M41, pr.M42, pr.M43});

    {
        AntirollBar off;
        off.init(body, left, right);
        off.step(0.003f);
        const dReal* f = dBodyGetForce(left.hub().id());
        CHECK(f[0] == 0.0f && f[1] == 0.0f && f[2] == 0.0f);
    }

    AntirollBar arb;
    arb.init(body, left, right);
    CHECK(arb.k == 0.0f);
    arb.k = 1000.0f;
    arb.step(0.003f);
    // d = right.y − left.y = −0.01: the higher hub is pulled down, the lower
    // one up, 10 N each.
    const dReal* fl = dBodyGetForce(left.hub().id());
    const dReal* fr = dBodyGetForce(right.hub().id());
    CHECK(near(fl[1], -10.0f) && near(fl[0], 0.0f) && near(fl[2], 0.0f));
    CHECK(near(fr[1], 10.0f) && near(fr[0], 0.0f) && near(fr[2], 0.0f));
    // The body: +10 N at the left hub, −10 N at the right: no net force, a
    // rolling couple about z of 10 · track.
    const dReal* fb = dBodyGetForce(body.id());
    const dReal* tb = dBodyGetTorque(body.id());
    CHECK(near(fb[0], 0.0f) && near(fb[1], 0.0f) && near(fb[2], 0.0f));
    CHECK(std::fabs(std::fabs(tb[2]) - 10.0f * std::fabs(pl.M41 - pr.M41)) < 1e-3f);

    return CHECK_RESULT();
}
