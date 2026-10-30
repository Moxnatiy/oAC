#pragma once

// Op 9 cases for the tyre: Tyre::addTyreForcesV10 (acs.exe 0x14027ed60) on
// our tyre's state — the kinematics, the slips' relaxation, the tyre model,
// the forces on the hub, the wear, the dirt (call_case.h).

#include "call_case.h"

#include "physics/engine.h"
#include "physics/tyre.h"

#include <algorithm>
#include <string>

namespace oac::oracle {

struct TyreV10Case {
    CallCase c;
    int tyre = -1, suspension = -1;
};

// Body index (creation order) of a RigidBody in the world.
inline int bodyIndex(dWorldID w, dBodyID id) {
    const auto bodies = bodiesInCreationOrder(w);
    return static_cast<int>(std::find(bodies.begin(), bodies.end(), id) - bodies.begin());
}

// The tyre with everything it points to (the case's blocks) and the two
// vec3f arguments Tyre::step passes (contact, normal) on blocks `pos`, `nrm`.
inline TyreV10Case tyreImage(dWorldID w, const physics::Tyre& t, const physics::PhysicsEngine& e, const core::vec3f& contact,
                             const core::vec3f& n, const physics::SurfaceDef* sd, int& surface, int& pos, int& nrm) {
    TyreV10Case k;
    CallCase& c = k.c;
    physics::Suspension& s = t.hubSuspension();
    k.tyre = c.addBlock(t.acsImage());
    k.suspension = c.addBlock(s.acsImage());
    // The car: ksPhysics (+0x138), valueCache.speed (+0x3e90, Car::getSpeed).
    std::vector<std::uint8_t> carBytes(0x3f00, 0);
    const float speed = t.carSpeed();
    std::memcpy(carBytes.data() + 0x3e90, &speed, 4);
    const int car = c.addBlock(std::move(carBytes));
    std::vector<std::uint8_t> eng(0x200, 0);
    const double pt = e.physicsTime();
    std::memcpy(eng.data() + 0x20, &pt, 8);                       // physicsTime
    eng[0xb8] = e.allowTyreBlankets ? 1 : 0;                      // allowTyreBlankets
    std::memcpy(eng.data() + 0x100, &e.ambientTemperature, 4);    // ambientTemperature
    std::memcpy(eng.data() + 0x104, &e.roadTemperature, 4);       // roadTemperature
    std::memcpy(eng.data() + 0xcc, &e.tyreConsumptionRate, 4);    // tyreConsumptionRate
    std::memcpy(eng.data() + 0x108, &e.mechanicalDamageRate, 4);  // mechanicalDamageRate
    const int engine = c.addBlock(std::move(eng));
    std::vector<std::uint8_t> trk(0x130, 0);
    const float grip = 1.0f; // Track::dynamicGripLevel (+0x128): Track::step not ported, 1.0 (tyre.cpp)
    std::memcpy(trk.data() + 0x128, &grip, 4);
    const int track = c.addBlock(std::move(trk));
    // SurfaceDef (acs.pdb, 0xc4): gripMod 0x90, sectorID 0x94, dirtAdditiveK
    // 0x98, collisionCategory 0x9c, isValidTrack 0xa0, blackFlagTime 0xa4,
    // sinHeight 0xa8, sinLength 0xac, isPitlane 0xb0, damping 0xb4,
    // granularity 0xb8, vibrationGain 0xbc, vibrationLength 0xc0.
    surface = -1;
    if (sd) {
        std::vector<std::uint8_t> sb(0xc4, 0);
        auto put = [&sb](std::size_t off, const void* p, std::size_t n2) { std::memcpy(sb.data() + off, p, n2); };
        put(0x90, &sd->gripMod, 4);
        put(0x94, &sd->sectorID, 4);
        put(0x98, &sd->dirtAdditiveK, 4);
        put(0x9c, &sd->collisionCategory, 4);
        sb[0xa0] = sd->isValidTrack ? 1 : 0;
        put(0xa4, &sd->blackFlagTime, 4);
        put(0xa8, &sd->sinHeight, 4);
        put(0xac, &sd->sinLength, 4);
        sb[0xb0] = sd->isPitlane ? 1 : 0;
        put(0xb4, &sd->damping, 4);
        put(0xb8, &sd->granularity, 4);
        put(0xbc, &sd->vibrationGain, 4);
        put(0xc0, &sd->vibrationLength, 4);
        surface = c.addBlock(std::move(sb));
    }
    pos = c.addFloats(&contact.x, 3);
    nrm = c.addFloats(&n.x, 3);
    // The tyre's pointers.
    c.pointToBlock(k.tyre, 0x3a0, k.suspension);
    if (t.hasCar()) {
        c.pointToBlock(k.tyre, 0x640, car);           // Tyre::car
        c.pointToBlock(k.tyre, 0x420 + 0xd0, car);    // thermalModel.car
    }
    c.pointToBlock(k.tyre, 0x658, k.tyre, 0x660);
    c.pointToVA(k.tyre, 0x660, CallCase::kVtableSCTM);
    if (surface >= 0) c.pointToBlock(k.tyre, 0x410, surface);
    c.curve(k.tyre, 0x58 + 0x58, t.wearCurve());                       // modelData.wearCurve
    c.curve(k.tyre, 0x58 + 0xe0, config::Curve{});                     // modelData.dyLoadCurve (not held)
    c.curve(k.tyre, 0x58 + 0x160, config::Curve{});                    // modelData.dxLoadCurve (not held)
    c.curve(k.tyre, 0x58 + 0x208, config::Curve{});                    // modelData.dCamberCurve (not held)
    c.curve(k.tyre, 0x420 + 0x40, t.thermalModel().performanceCurve); // thermalModel.performanceCurve
    c.curve(k.tyre, 0x660 + 0x40, t.sctm().dyLoadCurve);
    c.curve(k.tyre, 0x660 + 0xc0, t.sctm().dxLoadCurve);
    c.curve(k.tyre, 0x660 + 0x148, t.sctm().dCamberCurve);
    // thermalModel.patches (+0x8, a vector of TyreThermalPatch, 0x28 each:
    // connections 0x0 — a vector of TyreThermalPatch* —, T 0x18, inputT 0x1c,
    // elementIndex 0x20, stripeIndex 0x24): one block for the patches, one
    // per patch for its connections' pointers.
    {
        const auto& ps = t.thermalModel().patches;
        if (!ps.empty()) {
            std::vector<std::uint8_t> pb(ps.size() * 0x28, 0);
            for (std::size_t i = 0; i < ps.size(); ++i) {
                std::memcpy(pb.data() + i * 0x28 + 0x18, &ps[i].T, 4);
                std::memcpy(pb.data() + i * 0x28 + 0x1c, &ps[i].inputT, 4);
                std::memcpy(pb.data() + i * 0x28 + 0x20, &ps[i].elementIndex, 4);
                std::memcpy(pb.data() + i * 0x28 + 0x24, &ps[i].stripeIndex, 4);
            }
            const int patches = c.addBlock(std::move(pb));
            const int n = static_cast<int>(ps.size()) * 0x28;
            c.pointToBlock(k.tyre, 0x420 + 0x8, patches);
            c.pointToBlock(k.tyre, 0x420 + 0x10, patches, n);
            c.pointToBlock(k.tyre, 0x420 + 0x18, patches, n);
            for (std::size_t i = 0; i < ps.size(); ++i) {
                const auto& cn = ps[i].connections;
                if (cn.empty()) continue;
                const int cb = c.addBlock(std::vector<std::uint8_t>(cn.size() * 8, 0));
                for (std::size_t j = 0; j < cn.size(); ++j) c.pointToBlock(cb, static_cast<int>(j * 8), patches, cn[j] * 0x28);
                const int o = static_cast<int>(i * 0x28), m = static_cast<int>(cn.size() * 8);
                c.pointToBlock(patches, o, cb);
                c.pointToBlock(patches, o + 0x8, cb, m);
                c.pointToBlock(patches, o + 0x10, cb, m);
            }
        }
    }
    // The suspension: its vtable and the two bodies' RigidBodyODE wrappers.
    c.pointToVA(k.suspension, 0x0, CallCase::kVtableSuspension);
    c.pointToWrapper(k.suspension, 0x38, bodyIndex(w, s.carBody().id()));
    c.pointToWrapper(k.suspension, 0x40, bodyIndex(w, s.hub().id()));
    // The car's ksPhysics (+0x138), the engine's track (+0x198).
    c.pointToBlock(car, 0x138, engine);
    c.pointToBlock(engine, 0x198, track);
    return k;
}

// Tyre::step's calls, by acs.pdb name: addTyreForcesV10 (0x14027ed60: this,
// const vec3f& pos, const vec3f& normal, SurfaceDef*, float dt),
// addGroundContact (0x14027d980: this, const vec3f& pos, const vec3f&
// normal). An unknown name gives a case without a call (rva 0).
inline TyreV10Case tyreCallCase(const char* fn, dWorldID w, const physics::Tyre& t, const physics::PhysicsEngine& e,
                                const core::vec3f& contact, const core::vec3f& n, const physics::SurfaceDef* sd, float dt) {
    int surface = -1, pos = -1, nrm = -1;
    TyreV10Case k = tyreImage(w, t, e, contact, n, sd, surface, pos, nrm);
    const std::string name = fn;
    if (name == "addTyreForcesV10")
        k.c.setCall(0x27ed60, 0,
                    {{0, k.tyre}, {0, pos}, {0, nrm}, {surface >= 0 ? 0 : 2, surface >= 0 ? surface : 0}, {1, CallCase::floatArg(dt)}});
    else if (name == "addGroundContact")
        k.c.setCall(0x27d980, 0, {{0, k.tyre}, {0, pos}, {0, nrm}});
    // (this, float dt): updateAngularSpeed 0x140284fa0, updateLockedState
    // 0x140285070, stepThermalModel 0x140284ca0; (this, float dt, float hv):
    // stepGrainBlister 0x140284600, stepFlatSpot 0x140284500 — hv is
    // totalHubVelocity, as Tyre::step passes it.
    else if (name == "updateAngularSpeed") k.c.setCall(0x284fa0, 0, {{0, k.tyre}, {1, CallCase::floatArg(dt)}});
    else if (name == "updateLockedState") k.c.setCall(0x285070, 0, {{0, k.tyre}, {1, CallCase::floatArg(dt)}});
    else if (name == "stepThermalModel") k.c.setCall(0x284ca0, 0, {{0, k.tyre}, {1, CallCase::floatArg(dt)}});
    else if (name == "stepGrainBlister" || name == "stepFlatSpot") {
        float hv;
        std::memcpy(&hv, k.c.blocks[k.tyre].data() + 0x614, 4);
        k.c.setCall(name == "stepFlatSpot" ? 0x284500 : 0x284600, 0,
                    {{0, k.tyre}, {1, CallCase::floatArg(dt)}, {1, CallCase::floatArg(hv)}});
    }
    return k;
}

} // namespace oac::oracle
