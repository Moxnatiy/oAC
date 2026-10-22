// AeroMap and plane4f (docs/functions/ksPhysicsAC.md, "AeroMap and Wing"):
// the plane through three points as plane4f's ctor builds it (0x140117ed0),
// and a car without wings — aero.ini [DATA] — pushed back by
// CD·v²·ρ·A/2 and lifted by CL·v_z²·ρ·A/2 split front/rear (0x1402b5860,
// 0x1402b5a90).

#include "check.h"
#include "config/ini.h"
#include "physics/aero.h"
#include "physics/core.h"
#include "physics/rigid_body.h"

#include <cmath>

using namespace oac::physics;

int main() {
    {
        // (p3 − p1) × (p2 − p1) for p1 (0,2,0), p2 (1,2,0), p3 (0,2,1): down.
        const Plane4f p({0, 2, 0}, {1, 2, 0}, {0, 2, 1});
        CHECK(p.normal.x == 0.0f && p.normal.y == -1.0f && p.normal.z == 0.0f);
        CHECK(p.d == 2.0f);
        // Three points on a line: no normal, d = 0.
        const Plane4f q({0, 0, 0}, {1, 0, 0}, {2, 0, 0});
        CHECK(q.normal.x == 0.0f && q.normal.y == 0.0f && q.normal.z == 0.0f && q.d == 0.0f);
    }
    {
        PhysicsCore core;
        RigidBody body(core);
        body.setMassBox(1000.0f, 1.0f, 1.0f, 1.0f);
        dBodySetLinearVel(body.id(), 0.0f, 0.0f, 10.0f);
        const auto ini = oac::config::Ini::parse("[HEADER]\nVERSION=1\n[DATA]\nREFERENCE_AREA=2\nCD=0.5\nCL=-1\n"
                                                 "FRONT_SHARE=0.5\nCDX=0\nCDY=0\n");
        AeroCar car;
        car.body = &body;
        AeroMap aero;
        aero.init(car, ini, [](const std::string&) { return std::optional<oac::config::Curve>{}; });
        CHECK(aero.wings.empty());
        CHECK(aero.CD == 0.5f && aero.CL == -1.0f && aero.referenceArea == 2.0f);
        aero.airDensity = 1.2f;
        aero.step(0.003f);
        const dReal* f = dBodyGetForce(body.id());
        // Drag: −(0.5 · 100 · 1.2 · 2 · 0.5) along z; lift: −(−120) = +120,
        // half at each application point.
        CHECK(std::fabs(f[2] + 60.0f) < 1e-4f);
        CHECK(std::fabs(f[1] - 120.0f) < 1e-4f);
        CHECK(f[0] == 0.0f);
        CHECK(aero.dynamicCD == 0.5f);
    }
    return CHECK_RESULT();
}
