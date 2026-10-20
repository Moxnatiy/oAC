// SCTM (ksTyreModel, acs.exe 1.16.4; docs/functions/ksPhysicsAC.md, "SCTM")
// on synthetic data: the branches and the properties the notes' formulas
// imply. No game file is used; the case against the original is the car at
// rest (tools/rest_probe, docs/research/03-car-at-rest.md).

#include "check.h"
#include "physics/tyre.h"

#include <cmath>

using namespace oac::physics;

namespace {

SCTM sample() {
    SCTM t;
    t.lsMultY = 1.6f;
    t.lsExpY = 0.8f;
    t.lsMultX = 1.7f;
    t.lsExpX = 0.82f;
    t.Fz0 = 3000.0f;
    t.maxSlip0 = 0.2f;
    t.maxSlip1 = 0.4f;
    t.asy = 0.8f;
    t.falloffSpeed = 2.0f;
    t.speedSensitivity = 0.002f;
    t.camberGain = 0.1f;
    t.dcamber0 = 0.1f;
    t.dcamber1 = -0.8f;
    return t;
}

SCTM::Input input(float load, float sa, float sr, float camber) {
    return {load, sa, sr, camber, 20.0f, 1.0f, 0, 0.1f, 0.0f, 0.0f, 0.0f, false};
}

} // namespace

int main() {
    const SCTM t = sample();

    // getStaticDY/DX without a load curve: powf(load, lsExp) * lsMult / load; 0 at load 0.
    CHECK(t.getStaticDY(2500.0f) == std::pow(2500.0f, 0.8f) * 1.6f / 2500.0f);
    CHECK(t.getStaticDX(2500.0f) == std::pow(2500.0f, 0.82f) * 1.7f / 2500.0f);
    CHECK(t.getStaticDY(0.0f) == 0.0f);

    // getPureFY: both branches give 1 at s = m (the peak); beyond it the
    // falloff tends to asy.
    {
        const float cf = 50.0f;
        const float k = cf * 2.0f * 0.0064f;
        const float m = 1.0f / (k / 3.0f);
        CHECK(std::fabs(t.getPureFY(0, cf, 0, m) - 1.0f) < 1e-6f);
        CHECK(std::fabs(t.getPureFY(0, cf, 0, m * 1.0001f) - 1.0f) < 1e-3f);
        CHECK(std::fabs(t.getPureFY(0, cf, 0, m * 1e6f) - t.asy) < 1e-3f);
        CHECK(t.getPureFY(0, cf, 0, 0.0f) == 0.0f);
    }

    // solve: no output without load, or with every slip and the camber zero.
    {
        SCTM s = sample();
        const auto none = s.solve(input(0.0f, 0.05f, 0.0f, 0.0f));
        CHECK(none.Fy == 0.0f && none.Fx == 0.0f && none.Mz == 0.0f);
        const auto still = s.solve(input(2500.0f, 0.0f, 0.0f, 0.0f));
        CHECK(still.Fy == 0.0f && still.Fx == 0.0f);
    }

    // Without camber the lateral force is odd in the slip angle, exactly, and
    // a pure slip angle gives no longitudinal force.
    {
        SCTM s = sample();
        const auto a = s.solve(input(2500.0f, 0.05f, 0.0f, 0.0f));
        const auto b = s.solve(input(2500.0f, -0.05f, 0.0f, 0.0f));
        CHECK(a.Fy != 0.0f);
        CHECK(a.Fy == -b.Fy);
        CHECK(a.Mz == -b.Mz);
        CHECK(a.Fx == 0.0f && b.Fx == 0.0f);
        CHECK(a.ndSlip == b.ndSlip);
    }

    // useSimpleModel sets asy to 1 for the call only.
    {
        SCTM s = sample();
        auto in = input(2500.0f, 0.5f, 0.0f, 0.0f);
        in.useSimpleModel = true;
        (void)s.solve(in);
        CHECK(s.asy == 0.8f);
    }

    // A braking slip ratio scales Dx by brakeDXMod; a driving one does not.
    {
        SCTM s = sample();
        s.brakeDXMod = 0.5f;
        const auto brake = s.solve(input(2500.0f, 0.0f, -0.05f, 0.0f));
        const auto drive = s.solve(input(2500.0f, 0.0f, 0.05f, 0.0f));
        CHECK(brake.Fx > 0.0f || brake.Fx < 0.0f);
        CHECK(std::fabs(brake.Dx - drive.Dx * 0.5f) <= 1e-6f * std::fabs(drive.Dx));
    }

    return CHECK_RESULT();
}
