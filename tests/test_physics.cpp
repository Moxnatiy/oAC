// The physics core against what was read from acs.exe (docs/functions/acs.md,
// ksPhysicsAC.md, ksPhysicsCoreODE.md): the 3 ms drive loop, the order of a
// PhysicsEngine step, the world's parameters, the rigid body's mass paths.

#include "check.h"
#include "physics/core.h"
#include "physics/drive_loop.h"
#include "physics/engine.h"
#include "physics/rigid_body.h"

#include <cmath>
#include <string>
#include <vector>

using namespace oac::physics;

namespace {

struct RecordingCar : ICarStep {
    std::vector<std::string>* log;
    std::string name;
    void stepPreCacheValues(float) override { log->push_back(name + ".pre"); }
    void step(float) override { log->push_back(name + ".step"); }
};

} // namespace

int main() {
    // --- PhysicsDriveThread::run timing ---
    {
        DriveLoop loop;
        int calls = 0;
        float lastDt = 0;
        double lastPhysics = 0, lastGame = 0;
        auto step = [&](float dt, double p, double g) {
            ++calls;
            lastDt = dt;
            lastPhysics = p;
            lastGame = g;
        };
        auto r = loop.run(10.0, step); // 0 → 10 ms: steps at 3, 6, 9, 12
        CHECK(r.steps == 4 && calls == 4 && lastDt == 0.003f && lastPhysics == 12.0 && lastGame == 10.0);
        CHECK(r.late && !r.lateCounted);
        r = loop.run(12.0, step); // currentTime 12 == now: no step
        CHECK(r.steps == 0 && !r.late);
        r = loop.run(12.5, step); // one step to 15
        CHECK(r.steps == 1 && !r.late && loop.currentTime() == 15.0);
        r = loop.run(2000.0, step); // more than 1000 ms behind: reset, no steps
        CHECK(r.reset && r.steps == 0 && loop.currentTime() == 2000.0);
        loop.setCurrentTime(30000.0);
        r = loop.run(30006.5, step); // late after 30 s is counted
        CHECK(r.steps == 3 && r.lateCounted && loop.physicsLateLoops() == 1);
    }

    // --- PhysicsEngine::step order ---
    {
        PhysicsCore core;
        PhysicsEngine engine(core);
        std::vector<std::string> log;
        RecordingCar a, b;
        a.log = b.log = &log;
        a.name = "a";
        b.name = "b";
        engine.addCar(&a);
        engine.addCar(&b);
        engine.onPreStep.push_back([&](double) { log.push_back("pre"); });
        engine.trackStep = [&](float) { log.push_back("track"); };
        engine.windStep = [&](float) { log.push_back("wind"); };
        engine.onStepCompleted.push_back([&](double t) { log.push_back("done@" + std::to_string(static_cast<int>(t))); });
        engine.step(0.003f, 3.0, 2.0);
        const std::vector<std::string> expected = {"pre", "track", "wind", "a.pre", "b.pre", "a.step", "b.step", "done@3"};
        CHECK(log == expected);
        CHECK(engine.stepCounter() == 1 && engine.physicsTime() == 3.0 && engine.gameTime() == 2.0);
        CHECK(core.currentFrame() == 1); // the collision half ran once
    }

    // --- the world's parameters (PhysicsCore::PhysicsCore) ---
    {
        PhysicsCore core;
        dVector3 g;
        dWorldGetGravity(core.world(), g);
        CHECK(g[0] == 0.0f && g[1] == -9.806f && g[2] == 0.0f);
        CHECK(dWorldGetERP(core.world()) == 0.3f && dWorldGetCFM(core.world()) == 1e-7f);
        CHECK(dWorldGetContactMaxCorrectingVel(core.world()) == 3.0f && dWorldGetContactSurfaceLayer(core.world()) == 0.0f);

        // A free body falls with -9.806 m/s² over one 3 ms dWorldStep.
        RigidBody body(core);
        body.setMassBox(1.0f, 1.0f, 1.0f, 1.0f);
        core.step(0.003f);
        CHECK(std::fabs(body.getVelocity().y - (-9.806f * 0.003f)) < 1e-7f);
    }

    // --- RigidBody mass paths ---
    {
        PhysicsCore core;
        RigidBody box(core);
        // lotus_elise_sc's car.ini: TOTALMASS 1004, INERTIA 1.6,1.1,3.23; the
        // original prints LOCAL INERTIA 974.122742 1087.072754 315.423370.
        box.setMassBox(1004.0f, 1.6f, 1.1f, 3.23f);
        const auto i = box.getLocalInertia();
        CHECK(i.x == 974.122742f && i.y == 1087.072754f && i.z == 315.423370f);
        CHECK(box.getMass() == 1004.0f);

        // setMassExplicitInertia's column: invI falls back to identity, so a
        // torque t gives dω = t·dt.
        RigidBody col(core);
        col.setMassExplicitInertia(1000.0f, 1500.0f, 2000.0f, 800.0f);
        dBodyAddTorque(col.id(), 1.0f, 2.0f, 3.0f);
        dBodySetGravityMode(col.id(), 0);
        dBodySetGravityMode(box.id(), 0);
        core.step(0.003f);
        const dReal* w = dBodyGetAngularVel(col.id());
        CHECK(std::fabs(w[0] - 0.003f) < 1e-7f && std::fabs(w[1] - 0.006f) < 1e-7f && std::fabs(w[2] - 0.009f) < 1e-7f);

        // setRotation / getWorldMatrix round trip (the transpose both ways).
        oac::core::mat44f m;
        m.M11 = 0.0f; m.M13 = 1.0f; m.M31 = -1.0f; m.M33 = 0.0f; // 90° about y
        box.setRotation(m);
        const auto back = box.getWorldMatrix();
        CHECK(back.M13 == 1.0f && back.M31 == -1.0f && back.M22 == 1.0f);
    }
    return CHECK_RESULT();
}
