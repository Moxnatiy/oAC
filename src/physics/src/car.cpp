#include "physics/car.h"

#include <cmath>

namespace oac::physics {

Car::Car(PhysicsCore& core, PhysicsEngine& engine, const TrackSurfaces& track, const CarFiles& files) : core_(core), engine_(engine) {
    // Car::initCarData (0x140272b30): the body and its mass.
    body_ = std::make_unique<RigidBody>(core);
    mass_ = initBodyMass(*files.car, *body_);
    if (files.car->hasSection("FUEL_EXT")) fuelKG_ = files.car->getFloat("FUEL_EXT", "KG_PER_LITER").value_or(0.0f);
    fuel_ = files.car->getFloat("FUEL", "FUEL").value_or(0.0f);
    if (fuel_ == 0.0) fuel_ = 30.0;
    // The fuel tank: a 1 kg box of 0.5 m at [FUELTANK] POSITION (given as a
    // world position while the car is still at the origin), on a fixed joint.
    const auto tank = files.car->getVector3("FUELTANK", "POSITION").value_or(core::vec3f{});
    fuelTankBody_ = std::make_unique<RigidBody>(core);
    fuelTankBody_->setMassBox(1.0f, 0.5f, 0.5f, 0.5f);
    fuelTankBody_->setPosition(tank);
    fuelTankJoint_ = dJointCreateFixed(core.world(), nullptr);
    dJointAttach(fuelTankJoint_, fuelTankBody_->id(), body_->id());
    dJointSetFixed(fuelTankJoint_);

    // BrakeSystem::init, after initCarData.
    brakeSystem_ = std::make_unique<BrakeSystem>(*files.brakes, files.setup);

    // Car::Car: suspensions by [FRONT]/[REAR] TYPE, then Tyre::init.
    const std::string traction = files.drivetrain->getString("TRACTION", "TYPE");
    for (int i = 0; i < 4; ++i) {
        suspensions_[i] = std::make_unique<Suspension>(core, *body_, *files.suspensions, i);
        const bool rear = i >= 2;
        const bool driven = (traction == "RWD" && rear) || (traction == "FWD" && !rear) || traction == "AWD";
        tyres_[i] = std::make_unique<Tyre>(*suspensions_[i], track, *files.tyres, i, driven, engine, files.curves);
    }
    // Drivetrain::init (Engine::init inside), after Tyre::init and the
    // steering (Car::Car's order, docs/functions/ksPhysicsAC.md).
    {
        Tyre* t4[4] = {tyres_[0].get(), tyres_[1].get(), tyres_[2].get(), tyres_[3].get()};
        drivetrain_ = std::make_unique<Drivetrain>(engine_, *files.drivetrain, *files.engine, files.curves, t4);
    }
    // SetupManager::init, near the end of Car::Car (after updateBodyMass and
    // CarColliderManager::init).
    Suspension* s[4] = {suspensions_[0].get(), suspensions_[1].get(), suspensions_[2].get(), suspensions_[3].get()};
    Tyre* t[4] = {tyres_[0].get(), tyres_[1].get(), tyres_[2].get(), tyres_[3].get()};
    setupManager_ = std::make_unique<SetupManager>();
    setupManager_->initItems(s, t, brakeSystem_.get());
}

void Car::applySetupScreen(const config::Ini& setupIni, const config::Ini& tyresIni) {
    Tyre* t[4] = {tyres_[0].get(), tyres_[1].get(), tyres_[2].get(), tyres_[3].get()};
    applySetupScreenAtSessionStart(*setupManager_, setupIni, tyresIni, t);
}

Car::~Car() {
    if (fuelTankJoint_) dJointDestroy(fuelTankJoint_);
}

void Car::place(const core::mat44f& pose) {
    // new = old · inverse(bodyNow) · pose, for every body (rigid move).
    const core::mat44f now = body_->getWorldMatrix();
    auto inverseRigid = [](const core::mat44f& m) {
        core::mat44f r;
        r.M11 = m.M11; r.M12 = m.M21; r.M13 = m.M31; r.M14 = 0;
        r.M21 = m.M12; r.M22 = m.M22; r.M23 = m.M32; r.M24 = 0;
        r.M31 = m.M13; r.M32 = m.M23; r.M33 = m.M33; r.M34 = 0;
        r.M41 = -(m.M41 * r.M11 + m.M42 * r.M21 + m.M43 * r.M31);
        r.M42 = -(m.M41 * r.M12 + m.M42 * r.M22 + m.M43 * r.M32);
        r.M43 = -(m.M41 * r.M13 + m.M42 * r.M23 + m.M43 * r.M33);
        r.M44 = 1;
        return r;
    };
    const core::mat44f delta = core::mul(inverseRigid(now), pose);
    auto move = [&](RigidBody& b) {
        const core::mat44f m = core::mul(b.getWorldMatrix(), delta);
        b.setRotation(m);
        b.setPosition({m.M41, m.M42, m.M43});
        b.stop();
    };
    move(*body_);
    move(*fuelTankBody_);
    for (auto& s : suspensions_) move(s->hub());
}

void Car::stepPreCacheValues(float) {
    // Car::stepPreCacheValues (0x1402768c0): valueCache.speed = |body velocity|,
    // (x² + y²) + z², SQRTSS only when non-zero. powerClassIndex: not ported
    // (the engine is not).
    const core::vec3f v = body_->getVelocity();
    const float sq = v.x * v.x + v.y * v.y + v.z * v.z;
    speed_ = sq != 0.0f ? std::sqrt(sq) : 0.0f;
}

void Car::updateBodyMass() {
    // Car::updateBodyMass (0x140276c70).
    float hubMasses[4];
    for (int i = 0; i < 4; ++i) hubMasses[i] = suspensions_[i]->getMass();
    if (physics::updateBodyMass(mass_, *body_, engine_.physicsTime(), hubMasses, 0.0f)) {
        float fuelMass = static_cast<float>(static_cast<double>(fuelKG_) * fuel_);
        if (fuelMass <= 0.1f) fuelMass = 0.1f;
        fuelTankBody_->setMassBox(fuelMass, 0.1f, 0.5f, 0.5f);
    }
}

void Car::step(float dt) {
    // Car::step (0x140275da0): the suspension joints' ERP/CFM by speed.
    const core::vec3f v = body_->getVelocity();
    float erp;
    if (1.0f <= v.x * v.x + v.y * v.y + v.z * v.z) {
        erp = 0.3f;
        for (auto& s : suspensions_) s->setERPCFM(0.3f, s->baseCFM());
    } else {
        erp = 0.9f;
        for (auto& s : suspensions_) s->setERPCFM(0.9f, 1e-7f);
    }
    // fuelTankJoint->setERPCFM(erp, -1): only the ERP (cfm <= 0 is skipped).
    if (0.0f < erp) dJointSetFixedParam(fuelTankJoint_, dParamERP, erp);
    updateBodyMass();
    // Autoclutch::step: not ported. Sleeping (docs/functions/ksPhysicsAC.md,
    // Car::step 8): at rest the body and the fuel tank are stopped every step.
    {
        bool allLoaded = true;
        for (auto& t : tyres_) {
            if (t->status().load <= 0.0f) {
                allLoaded = false;
                break;
            }
        }
        const core::vec3f w = body_->getAngularVelocity();
        if (0.5f <= speed_ || 1.0f <= w.x * w.x + w.y * w.y + w.z * w.z) {
            sleepingFrames_ = 0;
        } else {
            if ((0.01f < controls.gas && 0.01f < controls.clutch && drivetrain_->currentGear != 1) || !allLoaded) {
                sleepingFrames_ = 0;
            } else {
                sleepingFrames_ = sleepingFrames_ + 1;
            }
            if (framesToSleep_ < sleepingFrames_) {
                body_->stop();
                fuelTankBody_->stop();
            }
        }
    }
    // stepThermalObjects: not ported. stepComponents (0x1402764d0), the
    // reversed parts in their order.
    Tyre* t[4] = {tyres_[0].get(), tyres_[1].get(), tyres_[2].get(), tyres_[3].get()};
    brakeSystem_->step(dt, {controls.brake, controls.handBrake, speed_}, t);
    for (auto& s : suspensions_) s->step(dt);
    for (auto& t : tyres_) t->step(dt);
    // … SteeringSystem, AutoBlip, AutoShifter, GearChanger (not ported), then:
    drivetrain_->step(dt, {controls.gas, controls.clutch, speed_});
    // AntirollBar, ABS, TC, … (not ported), CarColliderManager, then:
    setupManager_->step();
}

} // namespace oac::physics
