#include "physics/car.h"

#include <cmath>
#include <cstdio>

namespace oac::physics {

Car::Car(PhysicsCore& core, PhysicsEngine& engine, const TrackSurfaces& track, const CarFiles& files) : core_(core), engine_(engine) {
    // physicsGUID = the engine's car count (Car::Car, 0x14026c87b).
    physicsGUID_ = static_cast<unsigned>(engine.carCount());
    // Car::initCarData (0x140272b30): the body and its mass.
    body_ = std::make_unique<RigidBody>(core);
    mass_ = initBodyMass(*files.car, *body_);
    if (files.car->hasSection("FUEL_EXT")) fuelKG_ = files.car->getFloat("FUEL_EXT", "KG_PER_LITER");
    fuel_ = files.car->getFloat("FUEL", "FUEL");
    if (fuel_ == 0.0) fuel_ = 30.0;
    // [FUEL] CONSUMPTION, a float widened to double (initCarData; Car +0x3dc0).
    fuelConsumptionK_ = static_cast<double>(files.car->getFloat("FUEL", "CONSUMPTION"));
    requestedFuel_ = static_cast<float>(fuel_);
    steerLock_ = files.car->getFloat("CONTROLS", "STEER_LOCK");
    steerRatio_ = files.car->getFloat("CONTROLS", "STEER_RATIO");
    // Car::initCarData (car_initdata.c): [INFO] SCREEN_NAME into screenName.
    screenName = files.car->getString("INFO", "SCREEN_NAME");
    // Car::initCarData: [CONTROLS] FFMULT · 0.001f (0x3a83126f) into ffMult.
    ffMult = files.car->getFloat("CONTROLS", "FFMULT") * 0.00100000005f;
    // Car::steerLinearRatio (+0x17c): [CONTROLS] LINEAR_STEER_ROD_RATIO, 0
    // (or missing) → 0.003f (initCarData, 0x14027…; physics_all.c 17036..17047).
    // Car::Car copies it into SteeringSystem::linearRatio right after
    // SteeringSystem::init (Car::Car, the write after 0x1402b80d0's call) —
    // measured: the original's 0.00215 for lotus_elise_sc (tools/ac_car_dump).
    {
        const float r = files.car->getFloat("CONTROLS", "LINEAR_STEER_ROD_RATIO");
        steering_.linearRatio = r == 0.0f ? 0.003f : r;
    }
    // The fuel tank: a 1 kg box of 0.5 m at [FUELTANK] POSITION (given as a
    // world position while the car is still at the origin), on a fixed joint.
    const auto tank = files.car->getFloat3("FUELTANK", "POSITION");
    fuelTankBody_ = std::make_unique<RigidBody>(core);
    fuelTankBody_->setMassBox(1.0f, 0.5f, 0.5f, 0.5f);
    fuelTankBody_->setPosition(tank);
    fuelTankPos_ = tank; // the body is still at the origin: world = body-local
    fuelTankJoint_ = dJointCreateFixed(core.world(), nullptr);
    dJointAttach(fuelTankJoint_, fuelTankBody_->id(), body_->id());
    dJointSetFixed(fuelTankJoint_);

    // BrakeSystem::init, after initCarData.
    brakeSystem_ = std::make_unique<BrakeSystem>(*files.brakes, files.setup);

    // Car::Car: suspensions by [FRONT]/[REAR] TYPE, then Tyre::init.
    const std::string traction = files.drivetrain->getString("TRACTION", "TYPE");
    for (int i = 0; i < 4; ++i) {
        suspensions_[i] = std::make_unique<Suspension>(core, *body_, *files.suspensions, i, files.mainRandom);
        const bool rear = i >= 2;
        const bool driven = (traction == "RWD" && rear) || (traction == "FWD" && !rear) || traction == "AWD";
        tyres_[i] = std::make_unique<Tyre>(*suspensions_[i], track, *files.tyres, i, driven, engine, files.curves, &speed_,
                                           body_.get());
        tyres_[i]->setCarSleepState(&sleepingFrames_, &framesToSleep_); // Tyre::car (+0x640)
    }
    // initHeaveSprings (not ported), Car::initAeroMap (0x140272a80) →
    // AeroMap::init with aero.ini.
    aeroCar_.body = body_.get();
    aeroCar_.engine = &engine_;
    aeroCar_.damageZoneLevel = damageZoneLevel_;
    aeroCar_.brake = &controls.brake;
    aeroCar_.gas = &controls.gas;
    aeroCar_.steer = &controls.steer;
    aeroCar_.speed = &speed_;
    for (int i = 0; i < 4; ++i) {
        aeroCar_.tyres[i] = tyres_[i].get();
        aeroCar_.suspensions[i] = suspensions_[i].get();
    }
    if (files.aero) {
        aero_.init(aeroCar_, *files.aero, files.curves);
    } else {
        std::fprintf(stderr, "car: no aero.ini — the aero is not built\n");
    }
    // Drivetrain::init (Engine::init inside), after Tyre::init and the
    // steering (Car::Car's order, docs/functions/ksPhysicsAC.md).
    {
        Tyre* t4[4] = {tyres_[0].get(), tyres_[1].get(), tyres_[2].get(), tyres_[3].get()};
        drivetrain_ = std::make_unique<Drivetrain>(engine_, *files.drivetrain, *files.engine, files.curves, t4);
        // Autoclutch::init (after Drivetrain::init in Car::Car): drivetrain.ini
        // [AUTOCLUTCH], and its evOnGearRequest handler.
        autoClutch_.init(files.drivetrain);
        // AutoBlip::init, AutoShifter::init (in Car::Car's order); the gear
        // request reaches Autoclutch's handler, then AutoBlip's.
        autoBlip_.init(files.drivetrain);
        autoShift_.init(files.drivetrain, files.ai);
        drivetrain_->onGearRequest = [this](bool up) {
            autoClutch_.onGearRequest(up);
            autoBlip_.onGearRequest(up, controls.clutch, engine_.physicsTime());
        };
    }
    // Car::buildARBS (0x14026f750), after EDL::init: the front bar on hubs
    // 0, 1, the rear on 2, 3; k = suspensions.ini [ARB] FRONT / REAR
    // (INIReader::getFloat). ctrl_arb_front.ini / ctrl_arb_rear.ini: the
    // controllers are not ported.
    antirollBars_[0].init(*body_, *suspensions_[0], *suspensions_[1]);
    antirollBars_[1].init(*body_, *suspensions_[2], *suspensions_[3]);
    antirollBars_[0].k = files.suspensions->getFloat("ARB", "FRONT");
    antirollBars_[1].k = files.suspensions->getFloat("ARB", "REAR");
    // ABS::init (not ported), TractionControl::init (electronics.ini),
    // LapInvalidator init (not ported), then updateBodyMass: with
    // lastBodyMassUpdateTime at −1e8 it runs now — the body takes its sprung
    // mass at construction, not after the first second of physics.
    abs_.init(files.electronics, files.curves);
    tractionControl_.init(files.electronics, files.curves);
    updateBodyMass();
    // CarColliderManager::init (0x1402a3750) → loadINI (0x1402a37a0): for
    // [COLLIDER_0], [COLLIDER_1], … while the section exists, SIZE and
    // CENTRE (getFloat3), body->addBoxCollider(CENTRE, SIZE, category 4,
    // collide 1, subspace physicsGUID + 1) (the call at 0x1402a3b81). No
    // colliders.ini → no boxes. The live reload (isLive, FileChangeObserver)
    // is not ported.
    if (files.colliders) {
        for (int n = 0; files.colliders->hasSection("COLLIDER_" + std::to_string(n)); ++n) {
            const std::string s = "COLLIDER_" + std::to_string(n);
            const core::vec3f size = files.colliders->getFloat3(s, "SIZE");
            const core::vec3f centre = files.colliders->getFloat3(s, "CENTRE");
            body_->addBoxCollider(centre, size, 4, 1, physicsGUID_ + 1);
        }
    }
    // Car::Car (0x14026bf00), after the tyres' onStepCompleted handlers:
    // the four tyres' compound counts equal → each of tyres[0]'s names into
    // tyreCompounds, "TYRE COMPOUND: %S"; else "ERROR: Tyre compound count
    // does not match!". Then initHeaveSprings (not ported).
    {
        const std::size_t n = tyres_[0]->compounds().size();
        if (tyres_[1]->compounds().size() == n && tyres_[2]->compounds().size() == n && tyres_[3]->compounds().size() == n) {
            for (const TyreCompound& c : tyres_[0]->compounds()) {
                tyreCompounds.push_back(c.name);
                std::printf("TYRE COMPOUND: %s\n", c.name.c_str());
            }
        } else {
            std::printf("ERROR: Tyre compound count does not match!\n");
        }
    }
    // Each tyre's setCompound fires Car::evOnTyreCompoundChanged.
    for (auto& t : tyres_)
        t->onCompoundChanged = [this](int tyre, int compound) {
            for (auto& h : evOnTyreCompoundChanged) h(tyre, compound);
        };
    // Car::Car, after initHeaveSprings (0x14026bf00; car_ctor): the ride
    // height's pickup points take the front and rear suspensions' base z.
    ridePickupPoint_[0].z = suspensions_[0]->getBasePosition().z;
    ridePickupPoint_[1].z = suspensions_[2]->getBasePosition().z;
    // SetupManager::init, near the end of Car::Car (after updateBodyMass and
    // CarColliderManager::init).
    Suspension* s[4] = {suspensions_[0].get(), suspensions_[1].get(), suspensions_[2].get(), suspensions_[3].get()};
    Tyre* t[4] = {tyres_[0].get(), tyres_[1].get(), tyres_[2].get(), tyres_[3].get()};
    setupManager_ = std::make_unique<SetupManager>();
    AntirollBar* arbs[2] = {&antirollBars_[0], &antirollBars_[1]};
    setupManager_->initItems(s, t, brakeSystem_.get(), arbs, &aero_.wings, drivetrain_.get());
    setupManager_->initRules(*files.car);
    // Telemetry: not ported. SplineLocator::init (the call at 0x14026d33a)
    // on the track's best-lap spline, then StabilityControl::init (0x1402bfa30).
    splineLocator_.init(&engine_.trackAI.bestLapSpline);
    stabilityControl_.init();
    // DriftModeComponent, PerformanceMeter, LapInvalidator, PenaltyManager
    // inits (not ported), damageZoneLevel cleared, then TimeTransponder::init
    // (the call at 0x14026d3a8) on the track's timing lines.
    transponder_.init(engine_.trackTiming);
    // The handler on the engine's evOnStepCompleted (Car::Car's
    // Event<double>::addHandler after the evOnNewSessionPhysics one): Car::
    // postStep with dt 0.0f (lambda e472007d, 0x14026ef00).
    engine_.onStepCompleted.push_back([this](double) { postStep(0.0f); });
    // The end of Car::Car (0x14026d687..0x14026d717): powerClassIndex =
    // getMaxPowerW · (1.0f / getTotalMass(true)), printed with the power in
    // HP (· 0.00134102f, 0x1404f7864) and the mass. carHalfWidth (max of
    // RaceEngineer's front and rear track · 0.5f + 0.3f, below).
    {
        const float front = std::fabs(suspensions_[0]->getBasePosition().x * 2.0f); // 0x1404a6864
        const float rear = std::fabs(suspensions_[2]->getBasePosition().x * 2.0f);
        const float track = front <= rear ? rear : front;
        carHalfWidth_ = track * 0.5f + 0.300000012f; // 0x3e99999a
    }
    const float inv = 1.0f / getTotalMass(true);
    powerClassIndex_ = drivetrain_->acEngine.getMaxPowerW() * inv;
    std::printf("POWER CLASS INDEX: %f (%s) PW:%f (%f HP) W:%f\n", static_cast<double>(powerClassIndex_), files.unixName.c_str(),
                static_cast<double>(drivetrain_->acEngine.getMaxPowerW()),
                static_cast<double>(drivetrain_->acEngine.getMaxPowerW() * 0.00134102f), static_cast<double>(getTotalMass(true)));
}

float Car::getTotalMass(bool withFuel) const {
    float m = body_->getMass() + suspensions_[0]->getMass();
    m = suspensions_[1]->getMass() + m;
    m = suspensions_[2]->getMass() + m;
    m = suspensions_[3]->getMass() + m;
    if (withFuel) m = m + static_cast<float>(fuel_) * fuelKG_;
    return m;
}

void Car::applySetupScreen(const ks::INIReader& setupIni, const ks::INIReader& tyresIni) {
    Tyre* t[4] = {tyres_[0].get(), tyres_[1].get(), tyres_[2].get(), tyres_[3].get()};
    applySetupScreenAtSessionStart(*setupManager_, setupIni, tyresIni, t);
}

Car::~Car() {
    if (fuelTankJoint_) dJointDestroy(fuelTankJoint_);
}

float Car::getOptimalBrake() const {
    // RaceEngineer::getOptimalBrake (0x14027c320), as its instructions group
    // it: per axle ((cD₁·load₁ + cD₀·load₀) · 0.5f (0x1414196ec)) · the
    // axle's first tyre's loadedRadius, cD = getCorrectedD(getDX(load));
    // front / (brakePower · frontBias), rear / (brakePower · (1.0f −
    // frontBias)) — BrakeSystem's frontBias field, not getFrontBias. The
    // front unless it is not below the rear (COMISS + JNC, 0x14027c49a).
    auto cd = [this](int i) { return tyres_[i]->correctedD(tyres_[i]->getDX(tyres_[i]->status().load)); };
    const float c0 = cd(0);
    const float c1 = cd(1);
    const float front = ((c1 * tyres_[1]->status().load + c0 * tyres_[0]->status().load) * 0.5f) * tyres_[0]->status().loadedRadius;
    const float c2 = cd(2);
    const float c3 = cd(3);
    const float rear = ((c3 * tyres_[3]->status().load + c2 * tyres_[2]->status().load) * 0.5f) * tyres_[2]->status().loadedRadius;
    const float f = front / (brakeSystem_->getBrakePower() * brakeSystem_->frontBias);
    const float r = rear / (brakeSystem_->getBrakePower() * (1.0f - brakeSystem_->frontBias));
    return !(f >= r) ? f : r;
}

void Car::lockControlsUntil(double time, double start) {
    // Car::lockControlsUntil (0x140274600).
    if (time == 0.0) {
        lockControlsTime_ = 0.0;
        return;
    }
    const double now = engine_.physicsTime();
    if (now <= lockControlsTime_ && lockControlsTime_ != now) {
        lockControlsTime_ = lockControlsTime_ + time;
        return;
    }
    lockControlsTime_ = time + start;
}

void Car::pollControls(float dt) {
    // Car::pollControls (0x140274e70): CarControlsInput {steerLock,
    // getSpeed()}; nothing without a provider.
    if (!controlsProvider_) return;
    if (!isControlsLocked_ && !blackFlagged_) {
        controlsProvider_->acquireControls(controls, dt, {steerLock_, speed_});
        // Then the provider's setEngineRPM(rpm, (float)limiter · 0.75f) and
        // setVibrations(VibrationDef) from the surfaces' vibrationGain /
        // vibrationLength, the tyres' ndSlip, accG.y, the engine's
        // velocity and ABS: not ported (no ported provider uses them).
        // Their phases are Car state, kept: vibrationPhase += speed · dt
        // (0x140274f2f), slipVibrationPhase += dt.
        vibrationPhase_ = speed_ * dt + vibrationPhase_;
        slipVibrationPhase_ = dt + slipVibrationPhase_;
        return;
    }
    // Locked or black-flagged: gas, brake, steer, clutch 0, gearUp, gearDn,
    // kers false; then setVibrations(zero), sendFF(0, 0, 0),
    // setEngineRPM(0, 1000) (not ported, as above).
    controls.gas = 0.0f;
    controls.brake = 0.0f;
    controls.steer = 0.0f;
    controls.clutch = 0.0f;
    controls.gearUp = false;
    controls.gearDn = false;
    controls.kers = false;
}

float Car::getBaseCarHeight() const {
    // max(−(base₀.y − radius₀), −(base₂.y − radius₂)): the front and the rear
    // axle's wheel radius below the body's origin.
    const float front = -(suspensions_[0]->getBasePosition().y - tyres_[0]->radius());
    const float rear = -(suspensions_[2]->getBasePosition().y - tyres_[2]->radius());
    return rear < front ? front : rear;
}

void Car::reset() {
    // Car::reset (0x1402758e0): hasGridPosition, water temperature, penalties,
    // KERS/ERS, collisions — not ported; these are.
    framesToSleep_ = 50;
    fuel_ = static_cast<double>(requestedFuel_);
}

void Car::forceRotation(const core::vec3f& dir) {
    // right = dir × (0, 1, 0) as the binary writes it: (y·0 − z, z·0 − x·0, x − y·0).
    core::vec3f right{dir.y * 0.0f - dir.z, dir.z * 0.0f - dir.x * 0.0f, dir.x - dir.y * 0.0f};
    const float len = std::sqrt(right.y * right.y + right.x * right.x + right.z * right.z);
    if (len != 0.0f) {
        const float inv = 1.0f / len;
        right = {right.x * inv, right.y * inv, right.z * inv};
    }
    core::mat44f m;
    m.M11 = right.x; m.M12 = right.y; m.M13 = right.z; m.M14 = 0.0f;
    m.M21 = 0.0f;    m.M22 = 1.0f;    m.M23 = 0.0f;    m.M24 = 0.0f;
    m.M31 = -dir.x;  m.M32 = -dir.y;  m.M33 = -dir.z;  m.M34 = 0.0f;
    m.M41 = 0.0f;    m.M42 = 0.0f;    m.M43 = 0.0f;    m.M44 = 1.0f;
    body_->setRotation(m);
    fuelTankBody_->setRotation(m);
    for (auto& s : suspensions_) s->attach();
    body_->stop();
    fuelTankBody_->stop();
}

void Car::initColliderMesh(const model::Kn5Node& mesh, const core::mat44f& matrix) {
    // Car::initColliderMesh (0x140273b20): the vertex positions copied, their
    // min and max (starting from vertex 0; min if v <= min, max if max <= v),
    // both moved by the matrix's translation row; length = |max.z − min.z|,
    // width = |max.x − min.x|, lengthFront = |max.z|, lengthRear = |min.z|.
    std::vector<float> verts;
    verts.reserve(mesh.vertices.size() * 3);
    core::vec3f lo{}, hi{};
    if (!mesh.vertices.empty()) lo = hi = mesh.vertices[0].pos;
    for (const auto& v : mesh.vertices) {
        verts.push_back(v.pos.x);
        verts.push_back(v.pos.y);
        verts.push_back(v.pos.z);
        if (v.pos.x <= lo.x) lo.x = v.pos.x;
        if (v.pos.y <= lo.y) lo.y = v.pos.y;
        if (v.pos.z <= lo.z) lo.z = v.pos.z;
        if (hi.x <= v.pos.x) hi.x = v.pos.x;
        if (hi.y <= v.pos.y) hi.y = v.pos.y;
        if (hi.z <= v.pos.z) hi.z = v.pos.z;
    }
    bounds_.max = {matrix.M41 + hi.x, matrix.M42 + hi.y, matrix.M43 + hi.z};
    bounds_.min = {matrix.M41 + lo.x, matrix.M42 + lo.y, matrix.M43 + lo.z};
    bounds_.length = std::fabs(bounds_.max.z - bounds_.min.z);
    bounds_.width = std::fabs(bounds_.max.x - bounds_.min.x);
    bounds_.lengthFront = std::fabs(bounds_.max.z);
    bounds_.lengthRear = std::fabs(bounds_.min.z);
    std::printf("Car bounds L: %f W:%f , front: %f rear: %f\n", static_cast<double>(bounds_.length),
                static_cast<double>(bounds_.width), static_cast<double>(bounds_.lengthFront),
                static_cast<double>(bounds_.lengthRear));
    // body->addMeshCollider(verts, indices, matrix, category 4, collide
    // 0x1e, subspace physicsGUID + 1) (vtable +0x120).
    body_->addMeshCollider(verts, mesh.indices, matrix, 4, 0x1e, physicsGUID_ + 1);
}

void Car::forcePosition(const core::vec3f& p, bool invalidateLap) {
    core::vec3f pos = p;
    pos.y = pos.y + getBaseCarHeight() + 0.01f; // 0x3c23d70a
    reset();
    body_->stop();
    body_->setPosition(pos);
    fuelTankBody_->setPosition(body_->localToWorld(fuelTankPos_));
    for (auto& s : suspensions_) {
        s->stop();
        s->attach();
    }
    drivetrain_->reset();
    brakeSystem_->reset(engine_.ambientTemperature);
    for (auto& t : tyres_) t->reset();
    drivetrain_->setCurrentGear(1, true, controls.gas);
    // TimeTransponder::invalidate when asked (the call at 0x14026ff94);
    // evOnForcedPositionCompleted: not ported.
    if (invalidateLap) transponder_.invalidate();
    body_->stop();
    fuelTankBody_->stop();
    framesToSleep_ = 50;
    splineLocator_.reset(); // the call at 0x14027000c
}

void Car::onCollisionCallBack(RigidBody* b1, ICollisionObject* gd1, RigidBody* b2, ICollisionObject* gd2,
                              const core::vec3f& normal, const core::vec3f& pos, float depth) {
    // Car::onCollisionCallBack (0x140274650), from the disassembly
    // (ksPhysicsAC.md, "Collisions").
    RigidBody* body = body_.get();
    if (b1 != body && b2 != body) return;
    RigidBody* other = b1 == body ? b2 : b1; // CMOVZ
    // A geom of group 1 or 0x10 (getGroup, ICollisionObject +0x18).
    auto staticGroup = [](const ICollisionObject* g) {
        if (g == nullptr) return false;
        const std::uint32_t group = g->getGroup();
        return group == 1u || group == 0x10u;
    };
    const bool otherStatic = staticGroup(gd2); // R13B
    const bool ownStatic = staticGroup(gd1);   // R12B
    lastCollisionTime_ = engine_.physicsTime(); // ksPhysics->physicsTime (+0x20)
    const core::vec3f local = body->worldToLocal(pos); // IRigidBody +0x58
    core::vec3f o{0.0f, 0.0f, 0.0f};
    if (other != nullptr) o = other->getPointVelocity(pos); // IRigidBody +0x108
    const core::vec3f v = body->getPointVelocity(pos);
    // The relative speed along the normal in km/h: y, then x, then z; · 3.6f
    // (0x1404acd78, 0x40666666); the sign by XORPS.
    float s = (v.y - o.y) * normal.y;
    s = s + (v.x - o.x) * normal.x;
    s = s + (v.z - o.z) * normal.z;
    const float relativeSpeed = -(s * 3.5999999f);
    if (b1 != nullptr && b2 != nullptr && !otherStatic && !ownStatic) lastCollisionWithCarTime_ = engine_.physicsTime();

    if (relativeSpeed > 0.0f && !ownStatic && !otherStatic) {
        // > 150.0f (0x1404abb80) → Engine::blowUp (0x140285a30).
        if (relativeSpeed * engine_.mechanicalDamageRate > 150.0f) drivetrain_->acEngine.blowUp();
        // The zone from the hit's horizontal direction in the body frame.
        float hx = local.x, hy = 0.0f, hz = local.z;
        const float len = std::sqrt(local.z * local.z + local.x * local.x);
        if (!(len == 0.0f || std::isnan(len))) { // UCOMISS / JZ: a NaN skips too
            const float inv = 1.0f / len;
            hx = inv * hx;
            hy = 0.0f * inv;
            hz = hz * inv;
        }
        const float d = (hx * 0.0f + hy * 0.0f) + hz;
        int zone = 0;
        if (std::fabs(d) > 0.707f) { // 0x1404f7874 (0x3f34fdf4)
            zone = local.z > 0.0f ? 0 : 1;
        } else {
            zone = local.x >= 0.0f ? 2 : 3; // JNC: a NaN goes to 3
        }
        // Each level = v > level ? v : level (COMISS / JA); zone 4 always.
        const float lv = relativeSpeed * engine_.mechanicalDamageRate;
        damageZoneLevel_[zone] = lv > damageZoneLevel_[zone] ? lv : damageZoneLevel_[zone];
        damageZoneLevel_[4] = lv > damageZoneLevel_[4] ? lv : damageZoneLevel_[4];
    }

    // The suspensions' damage, every call (0x1402749dd): the mean of the two
    // zones by each wheel · 0.5f (0x1414196ec) through ISuspension +0x78.
    const float* z = damageZoneLevel_;
    if (z[0] > 0.0f && z[2] > 0.0f) suspensions_[0]->setDamage((z[2] + z[0]) * 0.5f);
    if (z[0] > 0.0f && z[3] > 0.0f) suspensions_[1]->setDamage((z[3] + z[0]) * 0.5f);
    if (z[1] > 0.0f && z[2] > 0.0f) suspensions_[2]->setDamage((z[2] + z[1]) * 0.5f);
    if (z[1] > 0.0f && z[3] > 0.0f) suspensions_[3]->setDamage((z[3] + z[1]) * 0.5f);

    // The event, every call, onto ksPhysics->eventQueue (+0x30). getGroup
    // is called on gd2 without a null test in the original; the ported
    // colliders always give gd2 here (a car's box meets only the track).
    const std::uint32_t group = gd2 != nullptr ? gd2->getGroup() : 0u;
    ACPhysicsEvent e;
    e.type = ACEventType::Collision;
    e.param1 = static_cast<float>(static_cast<std::int64_t>(physicsGUID_)); // CVTSI2SS of the zero-extended GUID
    e.param2 = depth;
    e.param3 = -1.0f; // 0x1404abb9c
    e.param4 = relativeSpeed;
    e.vParam1 = pos;
    e.vParam2 = normal;
    e.ulParam0 = group;
    engine_.eventQueue.push(e);

    if (relativeSpeed > 0.0f && !ownStatic && !otherStatic) {
        OnCollisionEvent ev;
        ev.body = other;
        ev.relativeSpeed = relativeSpeed;
        ev.worldPos = pos;
        ev.relPos = local;
        ev.colliderGroup = gd2 != nullptr ? gd2->getGroup() : 0u;
        for (auto& h : evOnCollisionEvent) h(ev);
    }
}

void Car::postStep(float dt) {
    // evOnStepComplete handlers, SlipStream::setPosition: not ported.
    const core::vec3f pos = body_->getPosition();
    splineLocatorData_.isOutsideTrackLimits = splineLocator_.isOutsideLimits;
    splineLocatorData_.lateralOffset = -splineLocator_.offset;
    splineLocatorData_.npos = splineLocator_.normalizedPos;
    splineLocatorData_.currentIndex = static_cast<std::uint32_t>(splineLocator_.currentIndex);
    splineLocatorData_.splineLength = splineLocator_.currentSpline->spline.length();
    float sides[2];
    splineLocator_.getSides(sides, splineLocatorData_.npos, pos);
    splineLocatorData_.sideVelocity = (sides[0] - splineLocatorData_.sides[0]) / dt;
    splineLocatorData_.sides[0] = sides[0];
    splineLocatorData_.sides[1] = sides[1];
    const AISplinePayload pl = engine_.trackAI.bestLapSpline.payloadAtPosition(splineLocator_.normalizedPos);
    splineLocatorData_.sidesFromIL[0] = pl.sides[0];
    splineLocatorData_.sidesFromIL[1] = pl.sides[1];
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
    if (physics::updateBodyMass(mass_, *body_, engine_.physicsTime(), hubMasses, ballastKG_)) {
        float fuelMass = static_cast<float>(static_cast<double>(fuelKG_) * fuel_);
        if (fuelMass <= 0.1f) fuelMass = 0.1f; // 0.1f at 0x1414196e0, CMOVBE
        // The box: 0.5 on every side (0x1414196ec, 0x140276db9 — the
        // decompiler's 0.1 was the clamp's local).
        fuelTankBody_->setMassBox(fuelMass, 0.5f, 0.5f, 0.5f);
    }
}

core::mat44f Car::physicsStateSuspensionMatrix(int i) const { return suspensions_[i]->getHubWorldMatrix(); }

core::mat44f Car::physicsStateTyreMatrix(int i) const {
    const core::mat44f hub = suspensions_[i]->getHubWorldMatrix();
    core::mat44f m = tyres_[i]->getFinalTyreRotation();
    m.M41 = hub.M41;
    m.M42 = hub.M42;
    m.M43 = hub.M43;
    return m;
}

Car::Plane Car::physicsStateGroundPlane() const {
    const core::vec3f& a = tyres_[0]->unmodifiedContactPoint();
    const core::vec3f& b = tyres_[1]->unmodifiedContactPoint();
    const core::vec3f& c = tyres_[2]->unmodifiedContactPoint();
    const float cy = c.y - a.y, cz = c.z - a.z, cx = c.x - a.x;
    const float bx = b.x - a.x, by = b.y - a.y, bz = b.z - a.z;
    const float nx = cz * by - cy * bz;
    const float ny = cx * bz - cz * bx;
    const float nz = cy * bx - cx * by;
    const float l2 = (ny * ny + nx * nx) + nz * nz;
    Plane p;
    if (!(l2 > 0.0f)) return p;
    const float inv = 1.0f / std::sqrt(l2);
    p.normal = {inv * nx, inv * ny, inv * nz};
    p.d = -((p.normal.y * a.y + p.normal.x * a.x) + p.normal.z * a.z);
    return p;
}

float Car::getCGHeight() const {
    float s = 0.0f;
    for (const auto& t : tyres_) s = s + t->contactPoint().y;
    return body_->getPosition().y - s * 0.25f;
}

void Car::setSlipStreamEffects(float receive, float speedFactor) {
    std::printf("Car::setSlipStreamEffects: receive:%f speed_factor:%f\n", static_cast<double>(receive),
                static_cast<double>(speedFactor));
    slipStreamEffectGain = 1.0f;
    slipStreamSpeedFactor = speedFactor * 0.5f;
}

void Car::setRestrictor(float value) {
    const float v = value * 0.00249999994f;
    float r = 1.0f;
    if (v <= 1.0f) {
        r = 0.0f;
        if (0.0f <= v) r = v;
    }
    drivetrain_->acEngine.restrictor = r;
}

float Car::computeRideHeight(int i, const Plane& plane) const {
    // Car::computeRideHeight (0x14026fc90), grouping from the disassembly:
    // the pickup point p through the body's world matrix M (row vectors),
    // then the plane's height under it along −y.
    const core::mat44f M = body_->getWorldMatrix();
    const core::vec3f& p = ridePickupPoint_[i];
    const float wx = ((p.y * M.M21 + p.x * M.M11) + p.z * M.M31) + M.M41;
    const float wy = ((p.x * M.M12 + p.y * M.M22) + p.z * M.M32) + M.M42;
    const float wz = ((p.x * M.M13 + p.y * M.M23) + p.z * M.M33) + M.M43;
    // n · (0, −1, 0) as ((n.x·0 + n.y·−1) + n.z·0) (−1.0f 0x1404abb9c);
    // UCOMISS/JZ: 0 (or a NaN) → t = 0.
    const float den = (plane.normal.x * 0.0f + plane.normal.y * -1.0f) + plane.normal.z * 0.0f;
    float t = 0.0f;
    if (!(den == 0.0f || std::isnan(den))) {
        t = -((((plane.normal.x * wx + plane.normal.y * wy) + plane.normal.z * wz) + plane.d) / den) * -1.0f + wy;
    }
    return wy - t;
}

void Car::getWingState(std::vector<WingState>& out) {
    out.clear();
    for (const Wing& w : aero_.wings) {
        WingState s = w.status;
        s.angle = w.overrideStatus.isActive ? w.overrideStatus.overrideAngle : w.status.angleMult * w.status.angle;
        s.isVertical = w.data.isVertical;
        out.push_back(s);
    }
}

void Car::getTyreThermalState(int i, TyreThermalState& s) const {
    // Car::getTyreThermalState (0x1402727b0): the 3 × 12 patches, the
    // stripes reversed on even tyres (stripe 2 − k) and in order on odd ones.
    const Tyre& t = *tyres_[i];
    const TyreThermalModel& th = t.thermalModel();
    for (int k = 0; k < 3; ++k) {
        const int stripe = (i % 2 == 0) ? 2 - k : k;
        for (int j = 0; j < 12; ++j) s.temps[k][j] = th.getPatchAt(stripe, j).T;
    }
    s.coreTemp = th.coreTemp;
    // (roadTemperature + status.thermalInput) · 0.0769230798f (0x3d9d89d9).
    s.thermalInput = (engine_.roadTemperature + t.thermalInput()) * 0.0769230798f;
    s.dynamicPressure = t.status().pressureDynamic;
    s.staticPressure = t.status().pressureStatic;
    s.cpTemperature = th.getCurrentCPTemp(t.status().camberRAD);
    // status.lastTempIMO: not ported (0).
    s.lastSetIMO[0] = s.lastSetIMO[1] = s.lastSetIMO[2] = 0.0f;
    s.lastGrain = t.status().lastGrain;
    s.lastBlister = t.status().lastBlister;
    s.mult = th.thermalMultD;
    s.isHot = t.blisterThreshold() <= th.practicalTemp;
}

void Car::getPhysicsState(CarPhysicsState& s) {
    // Car::getPhysicsState (0x140270d70). `s` is the caller's persistent
    // state (PhysicsAvatar::currentStates): the ride height's branch reads
    // s.speed before this call writes it — the previous step's speed.
    s.statusBytes = lightsOn ? 1u : 0u;  // DRS (bits 1, 2): not ported
    s.p2pStatus = 0;                     // push-to-pass: not ported
    s.lockControlsTime = static_cast<float>(lockControlsTime_ - engine_.physicsTime());
    s.physicsGUID = static_cast<unsigned char>(physicsGUID_);
    s.water = 0.0f;                      // water temperature: not ported
    s.fuel = static_cast<float>(fuel_);
    s.fuelLaps = 0.0f;                   // FuelLapEvaluator: not ported
    s.airDensity = aero_.airDensity;
    s.timeStamp = engine_.physicsTime();
    const Plane gp = physicsStateGroundPlane();
    s.groundPlane.normal = gp.normal;
    s.groundPlane.d = gp.d;
    // KERS / ERS (kersCharge, kersInput, kersCurrentKJ, kersIsCharging),
    // turboBoostLevel, turboBov: not ported, left at 0.
    s.engineLifeLeft = static_cast<float>(drivetrain_->acEngine.lifeLeft);
    // |getDrivetrainSpeed()| (0x140266b70: (float)drive.velocity), ANDPS.
    s.drivetrainSpeed = std::fabs(static_cast<float>(drivetrain_->drive.velocity));
    s.turboBoost = drivetrain_->acEngine.status.turboBoost;
    const float rpm = drivetrain_->getEngineRPM();
    s.engineRPM = 0.0f <= rpm ? drivetrain_->getEngineRPM() : 0.0f;
    // lastFF_Pure, lastFF_Final (the force feedback), the drift mode, the
    // performance meter, the gear grinding, getRpmWindowStatus: not ported.
    s.normalizedSplinePosition = splineLocatorData_.npos;
    for (int z = 0; z < 5; ++z) s.damageZoneLevel[z] = damageZoneLevel_[z];

    for (int i = 0; i < 4; ++i) {
        Tyre& t = *tyres_[i];
        const TyreStatus& st = t.status();
        getTyreThermalState(i, s.tyreThermalStates[i]);
        // modelData.maxWearKM 0 → wear −1 (wearMult left); else wear =
        // (float)min(virtualKM / (double)maxWearKM, 1.0) and wearMult =
        // status.wearMult (the compound's "MAX WEAR AT" vKM, tyre.cpp).
        if (t.maxWearKM() == 0.0f) {
            s.wear[i] = -1.0f;
        } else {
            double w = st.virtualKM / static_cast<double>(t.maxWearKM());
            if (1.0 <= w) w = 1.0;
            s.wear[i] = static_cast<float>(w);
            s.wearMult[i] = st.wearMult;
        }
        s.tyreFlatSpot[i] = static_cast<float>(st.flatSpot);
        s.susDamage[i] = suspensions_[i]->getDamage(); // ISuspension +0x88
        s.tyreInflation[i] = st.inflation;
        s.tyreGrain[i] = static_cast<float>(st.grain);
        s.tyreBlister[i] = static_cast<float>(st.blister);
        s.tyreMatrix[i] = physicsStateTyreMatrix(i);
        s.suspensionMatrix[i] = physicsStateSuspensionMatrix(i);
        s.wheelAngularSpeed[i] = (!st.isLocked && sleepingFrames_ <= framesToSleep_) ? st.angularVelocity : 0.0f;
        s.tyreSlip[i] = st.slipFactor;
        s.ndSlip[i] = st.ndSlip;
        s.load[i] = st.load;
        s.Dy[i] = st.Dy;
        s.camberRAD[i] = (i & 1) == 0 ? st.camberRAD : -st.camberRAD; // XORPS sign on odd tyres
        s.slipRatio[i] = st.slipRatio;
        s.Mz[i] = st.Mz;
        // The surface is copied only when the tyre has one; otherwise the
        // previous copy stays.
        if (t.surfaceDef()) {
            s.tyreSurfaceDef[i] = *t.surfaceDef();
            s.hasTyreSurfaceDef[i] = true;
        }
        s.tyreDirtyLevel[i] = st.dirtyLevel;
        s.slipAngle[i] = st.slipAngleRAD * 57.2957802f; // 0x42652ee1
        s.tyreContactPoint[i] = t.contactPoint();
        s.tyreContactNormal[i] = t.contactNormal();
        s.tyreRadius[i] = t.radius();
        s.tyreLoadedRadius[i] = t.radius() - st.depth;
        s.suspensionTravel[i] = suspensions_[i]->status().travel; // ISuspension +0x48
        s.tyreVirtualKM[i] = static_cast<float>(st.virtualKM);
        s.discTemps[i] = brakeSystem_->discs[i].t;
    }
    s.worldMatrix = body_->getWorldMatrix();
    // COMISS speed, 2.0f (0x1404a6864) / JNC, then minimumHeight_m vs 0 /
    // JBE: either → computeRideHeight; else RaceEngineer::evalFront/
    // RearRideHeight — not ported: the previous values stay.
    if (s.speed >= 2.0f || setupManager_->minimumHeight_m <= 0.0f) {
        for (int r = 0; r < 2; ++r) s.rideHeight[r] = computeRideHeight(r, gp);
    }
    s.accG = accG_;
    s.steer = controls.steer * steerLock_;
    s.gas = controls.gas;
    s.brake = controls.brake;
    s.clutch = controls.clutch;
    s.gear = drivetrain_->currentGear;
    s.speed = speed_;
    s.velocity = body_->getVelocity();
    s.localVelocity = body_->getLocalVelocity();
    s.angularVelocity = body_->getAngularVelocity();
    s.localAngularVelocity = body_->getLocalAngularVelocity();
    s.cgHeight = getCGHeight();
    s.isEngineLimiterOn = 0 < drivetrain_->acEngine.limiterOn; // Engine::isLimiterOn 0x140285e90
    s.lapTime = static_cast<std::uint32_t>(transponder_.t);
    s.lastLap = static_cast<std::uint32_t>(transponder_.lastLap);
    s.bestLap = static_cast<std::uint32_t>(transponder_.bestLap);
    s.lapCount = static_cast<std::uint32_t>(transponder_.lapCount);
    s.aero.CD = aero_.dynamicCD;
    s.aero.CL_Front = aero_.dynamicCL;
    s.aero.CL_Rear = aero_.dynamicCL;
    // Σ |(body velocity − suspension velocity) · the body matrix's row 2|,
    // grouped ((dy·M22 + dx·M21) + dz·M23) (the disassembly at 0x1402719b7).
    // Suspension::getVelocity (0x1402c1d70) is its hub's velocity.
    s.bodyWorkVolume = 0.0f;
    for (int i = 0; i < 4; ++i) {
        const core::mat44f M = body_->getWorldMatrix();
        const core::vec3f sv = suspensions_[i]->hub().getVelocity();
        const core::vec3f bv = body_->getVelocity();
        const float v = ((bv.y - sv.y) * M.M22 + (bv.x - sv.x) * M.M21) + (bv.z - sv.z) * M.M23;
        s.bodyWorkVolume = std::fabs(v) + s.bodyWorkVolume;
    }
    s.limiterRPM = drivetrain_->acEngine.getLimiterRPM();
    s.isRetired = isRetired.load();
    // setupManager.setupState: the rules check is not ported; it stays 0.
    s.actionsState = 0;
    if (!isControlsLocked_ && lockControlsTime_ < engine_.physicsTime()) {
        auto bit = [&s](int b, bool on) {
            if (on) s.actionsState |= (1 << b);
            else s.actionsState &= ~(1 << b);
        };
        // Provider actions (vtable +0x10), then the controls' flags, in the
        // original's order.
        if (controlsProvider_) {
            bit(0, controlsProvider_->getAction(DriverActions::LookingLeft));
            bit(1, controlsProvider_->getAction(DriverActions::LookingRight));
            bit(4, controlsProvider_->getAction(DriverActions::HeadlightsSwitch));
            bit(10, controlsProvider_->getAction(DriverActions::HeadlightsFlash));
            bit(5, controlsProvider_->getAction(DriverActions::ChangingCamera));
            bit(6, controlsProvider_->getAction(DriverActions::Horn));
            bit(9, controlsProvider_->getAction(DriverActions::LookingBack));
        }
        bit(7, controls.gearUp);
        bit(8, controls.gearDn);
        bit(11, controls.tcUp);
        bit(12, controls.tcDn);
        bit(13, controls.absUp);
        bit(14, controls.absDn);
        bit(15, controls.turboUp);
        bit(16, controls.turboDn);
        bit(17, controls.brakeBalanceUp);
        bit(18, controls.brakeBalanceDn);
        bit(19, controls.drs);
        bit(20, controls.kers);
        bit(21, controls.engineBrakeUp);
        bit(22, controls.engineBrakeDn);
        bit(27, controls.MGUHMode);
        bit(23, controls.MGUKDeliveryUp);
        bit(24, controls.MGUKDeliveryDn);
        bit(25, controls.MGUKRecoveryUp);
        bit(26, controls.MGUKRecoveryDn);
    }
    // physicsGUID 0: RaceEngineer::getAntiSquat, getCasterRAD · 57.29578 —
    // not ported, left 0.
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
    // The controls (0x140275f6b..): locked = isControlsLocked or a lock
    // time still ahead (physicsTime <= lockControlsTime, not equal) —
    // taken before pollControls, applied after updateBodyMass.
    const double physicsTime = engine_.physicsTime();
    const bool locked = isControlsLocked_ || (physicsTime <= lockControlsTime_ && lockControlsTime_ != physicsTime);
    pollControls(dt);
    // The lights: getAction(eHeadlightsSwitch) through the provider (the
    // original calls it unguarded: a car always has one there); a rising
    // edge toggles lightsOn.
    if (controlsProvider_) {
        const bool lights = controlsProvider_->getAction(DriverActions::HeadlightsSwitch);
        if (lights && !lastLigthSwitchState_) lightsOn = !lightsOn;
        lastLigthSwitchState_ = lights;
    }
    // A black-flagged car outside the pits is put back on its pit position
    // (forceRotation(−pitPosition row 3), forcePosition(row 4, true)):
    // blackFlagged is never set here (the penalty manager is not ported).
    // Then Car::updateAirPressure (0x140276ae0): PhysicsEngine::getAirDensity,
    // scaled by the other cars' slip streams when slipStreamEffectGain > 0.
    // With one car the loop skips its own stream and the result is
    // (ρ − 1·ρ)·k + 1·ρ = ρ bit for bit, so only ρ is ported.
    aero_.airDensity = engine_.getAirDensity();
    // Fuel consumption (Car::step, 0x14027604c..0x1402760f4): boost =
    // turboBoost >= 0 ? (double)turboBoost : 0 (COMISS/JNC: NaN gives 0);
    // fuel −= (((((double)((|rpm| · dt) · gasUsage) · (boost + 1.0)) ·
    // fuelConsumptionK) · 0.001 (0x1404abb00)) · (double)fuelConsumptionRate);
    // fuel > 0 → fuelPressure 1, else fuel 0 and fuelPressure 0.
    {
        const float tb = drivetrain_->acEngine.status.turboBoost;
        const double boost = 0.0f <= tb ? static_cast<double>(tb) : 0.0;
        const float rpm = drivetrain_->getEngineRPM();
        double x = static_cast<double>(std::fabs(rpm) * dt * drivetrain_->acEngine.gasUsage);
        x = x * (boost + 1.0);
        x = x * fuelConsumptionK_;
        x = x * 0.001;
        x = x * static_cast<double>(engine_.fuelConsumptionRate);
        fuel_ = fuel_ - x;
        if (0.0 < fuel_) {
            drivetrain_->acEngine.fuelPressure = 1.0f;
        } else {
            fuel_ = 0.0;
            drivetrain_->acEngine.fuelPressure = 0.0f;
        }
    }
    updateBodyMass();
    // With a provider: a locked car's gas 0, brake 1 (0x3f800000), steer 0,
    // clutch 0. Then isGentleStopping (CarAvatar::setGentleStop): gas 0,
    // brake 0.2f. The penalty time (CutGas, RecoverTime): not ported.
    if (controlsProvider_) {
        if (locked) {
            controls.gas = 0.0f;
            controls.brake = 1.0f;
            controls.steer = 0.0f;
            controls.clutch = 0.0f;
        }
        if (isGentleStopping) {
            controls.gas = 0.0f;
            controls.brake = 0.2f;
        }
    }
    // Car::step 7a (0x140276250): (steerLock · controls.steer) / steerRatio,
    // a DIVSS; _fdtest > 0 (infinite or NaN) gives 0.
    {
        const float s = steerLock_ * controls.steer / steerRatio_;
        finalSteerAngleSignal_ = std::isfinite(s) ? s : 0.0f;
    }
    // Autoclutch::step (0x1402b9590): controls.clutch from the rpm or a
    // gear-change sequence. Then sleeping (docs/functions/ksPhysicsAC.md,
    // Car::step 8): at rest the body and the fuel tank are stopped every step.
    autoClutch_.step(dt, {drivetrain_->currentGear, drivetrain_->engine.velocity, speed_ * 3.6f, controls.gas}, controls.clutch);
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
    // accG (Car::step, 0x1402763a7..0x14027644a): a = ((v − lastVelocity) ·
    // (1.0f / dt)) · 0.101978384f per axis — the float at 0x1404c7164, bits
    // 0x3dd0da0b, 1 / 9.806 (the literal 0.10197838f would round to 0x3dd0da0a);
    // lastVelocity = v; accG = body->worldToLocalNormal(a) (vtable +0x68).
    {
        const core::vec3f v = body_->getVelocity();
        const float inv = 1.0f / dt;
        const core::vec3f a{(v.x - lastVelocity_.x) * inv * 0.101978384f, (v.y - lastVelocity_.y) * inv * 0.101978384f,
                            (v.z - lastVelocity_.z) * inv * 0.101978384f};
        lastVelocity_ = v;
        accG_ = body_->worldToLocalNormal(a);
    }
    // stepThermalObjects: not ported. stepComponents (0x1402764d0), the
    // reversed parts in their order.
    Tyre* t[4] = {tyres_[0].get(), tyres_[1].get(), tyres_[2].get(), tyres_[3].get()};
    brakeSystem_->step(dt, {controls.brake, controls.handBrake, speed_}, t);
    auto stage = [this](const char* group, bool after) {
        if (stageHook) stageHook(group, after);
    };
    stage("suspensions", false);
    for (auto& s : suspensions_) s->step(dt);
    stage("suspensions", true);
    stage("tyres", false);
    for (auto& ty : tyres_) ty->step(dt);
    stage("tyres", true);
    // HeaveSpring, DRS (not ported), AeroMap::step, Kers, ERS (not ported),
    // then SteeringSystem::step — the front steer links reseated every step.
    stage("aero", false);
    aero_.step(dt);
    stage("aero", true);
    stage("steering", false);
    steering_.step(finalSteerAngleSignal_, *suspensions_[0], *suspensions_[1]);
    stage("steering", true);
    // AutoBlip, AutoShifter, GearChanger (not ported), then:
    // AutoBlip::step (0x1402b9ef0: Car::isControlsLocked, the field alone),
    // AutoShifter::step (0x1402ba7f0).
    autoBlip_.step(engine_.physicsTime(), speed_ * 3.6f, isControlsLocked_, controls.gas);
    {
        AutoShifterInputs in;
        in.sessionStarted = engine_.hasSessionStarted(300.0);
        in.currentGear = drivetrain_->currentGear;
        in.gearCount = static_cast<int>(drivetrain_->gears.size());
        in.isChangingGear = drivetrain_->isChangingGear();
        in.engineRPM = drivetrain_->getEngineRPM();
        in.limiterRPM = drivetrain_->acEngine.getLimiterRPM();
        in.maxPowerRPM = drivetrain_->acEngine.maxPowerRPM;
        in.maxTorqueRPM = drivetrain_->acEngine.maxTorqueRPM;
        // RaceEngineer::getDrivingTyresSlip (0x14027bc20): FWD → tyres 0, 1, else 2, 3.
        const int a = drivetrain_->tractionType == TractionType::FWD ? 0 : 2;
        const float s0 = tyres_[a]->status().ndSlip, s1 = tyres_[a + 1]->status().ndSlip;
        in.drivingTyresSlip = s0 <= s1 ? s1 : s0;
        in.speed = speed_;
        autoShift_.step(dt, in, {controls.gearUp, controls.gearDn, controls.gas, controls.clutch});
    }
    // GearChanger::step (0x1402bab50).
    gearChanger_.wasGearUpTriggered = gearChanger_.wasGearDnTriggered = false;
    if (controls.requestedGearIndex == -1) {
        if (controls.gearUp && !gearChanger_.lastGearUp) gearChanger_.wasGearUpTriggered = drivetrain_->gearUp(isGearboxLocked_);
        if (controls.gearDn && !gearChanger_.lastGearDn)
            gearChanger_.wasGearDnTriggered = drivetrain_->gearDown(isGearboxLocked_, speed_ * 3.6f);
        gearChanger_.lastGearUp = controls.gearUp;
        gearChanger_.lastGearDn = controls.gearDn;
    } else {
        drivetrain_->setCurrentGear(controls.requestedGearIndex, false, controls.gas);
    }
    stage("drivetrain", false);
    drivetrain_->step(dt, {controls.gas, controls.clutch, speed_});
    stage("drivetrain", true);
    stage("antirollBars", false);
    for (auto& arb : antirollBars_) arb.step(dt);
    stage("antirollBars", true);
    // ABS::step: the tyres' absOverride for the next steps' brake torque.
    {
        float sr[4], o[4];
        for (int i = 0; i < 4; ++i) {
            sr[i] = tyres_[i]->status().slipRatio;
            o[i] = tyres_[i]->absOverride();
        }
        abs_.step(dt, speed_, sr, o);
        for (int i = 0; i < 4; ++i) tyres_[i]->absOverrideRef() = o[i];
    }
    // TractionControl::step: its cut lands in the engine's next step
    // (ACEngine::electronicOverride).
    stage("tractionControl", false);
    {
        TractionControlInputs in;
        in.velocity = body_->getVelocity();
        in.speed = speed_;
        for (int i = 0; i < 4; ++i) {
            in.driven[i] = tyres_[i]->driven();
            in.slipRatio[i] = tyres_[i]->status().slipRatio;
        }
        tractionControl_.step(dt, in, drivetrain_->acEngine.electronicOverride);
    }
    stage("tractionControl", true);
    // SpeedLimiter::step (0x1402bb910).
    {
        SpeedLimiterInputs in;
        for (int i = 0; i < 4; ++i) in.surfaces[static_cast<std::size_t>(i)] = tyres_[i]->surfaceDef();
        in.speedMS = speed_;
        in.optimalBrake = [this] { return getOptimalBrake(); };
        speedLimiter_.step(in, drivetrain_->acEngine.electronicOverride, brakeSystem_->electronicOverride);
    }
    // CarColliderManager (not ported), then:
    setupManager_->step();
    // Car 0 only (physicsGUID == 0, the one car ours runs): Telemetry,
    // DriftModeComponent, PerformanceMeter (not ported — none touches the
    // bodies), LapInvalidator::step (0x1402c0580), PenaltyManager (not
    // ported); then SplineLocator (not ported), StabilityControl::step
    // (0x1402bfa50); TimeTransponder (below); FuelLapEvaluator: not ported.
    {
        LapInvalidatorInputs in;
        in.physicsTime = engine_.physicsTime();
        in.lastCollisionWithCarTime = lastCollisionWithCarTime_;
        for (int i = 0; i < 4; ++i) in.surfaces[static_cast<std::size_t>(i)] = tyres_[i]->surfaceDef();
        in.penaltyMode = static_cast<PenaltyMode>(engine_.penaltyMode);
        in.allowedTyresOut = engine_.allowedTyresOut;
        // Car 0 always has a provider in the original (CarAvatar::
        // initControls); the tools that set controls directly (rest_probe,
        // --drive) have none and stand for the keyboard provider the
        // measured cases ran with (suppressPenalties false).
        in.hasControlsProvider = true;
        in.suppressPenalties = controlsProvider_ && controlsProvider_->suppressPenalties;
        in.speedMS = speed_;
        lapInvalidator_.step(in);
        for (int c = 0; c < lapInvalidator_.cutsRequested(); ++c) transponder_.addCut();
        if (lapInvalidator_.penaltyRequested() && !penaltyWarned_) {
            std::printf("WARNING: a penalty (PenaltyMode %d) is not ported\n", engine_.penaltyMode);
            penaltyWarned_ = true;
        }
    }
    // SplineLocator::step (the call at 0x140276737), every car.
    splineLocator_.step(body_->getPosition(), engine_.trackAI.startingBounds, carHalfWidth_);
    {
        StabilityControlInputs in;
        in.mass = body_->getMass();
        in.localVelocity = body_->getLocalVelocity();
        in.speed = speed_;
        for (int i = 0; i < 4; ++i) in.slipAngleRAD[i] = tyres_[i]->status().slipAngleRAD;
        if (const auto torque = stabilityControl_.step(dt, in)) body_->addLocalTorque(*torque);
    }
    {
        // TimeTransponder::step (the call at 0x140276755), every car.
        TimeTransponderInputs in;
        in.tyre0WorldPosition = tyres_[0]->worldPosition();
        in.sessionType = engine_.sessionInfo().type;
        in.sessionStartTimeMS = engine_.sessionInfo().startTimeMS;
        in.physicsTime = engine_.physicsTime();
        in.stepCounter = engine_.stepCounter();
        in.physicsGUID = physicsGUID_;
        transponder_.step(engine_.trackTiming, in);
    }
    // FuelLapEvaluator::step: not ported.
}

} // namespace oac::physics
