#pragma once

// Our car's components as an op-4 case (oracle_case.h): the ODE world plus
// the Suspension and AntirollBar objects in acs.pdb's layout, and our result
// of one component group. Tools only (ODE internals on the include path).

#include "world_snapshot.h"

#include "physics/car.h"

#include <cstring>
#include <string>

namespace oac::oracle {

inline std::int32_t bodyIndex(dWorldID w, physics::RigidBody& b) {
    const auto bodies = bodiesInCreationOrder(w);
    for (std::size_t i = 0; i < bodies.size(); ++i)
        if (bodies[i] == b.id()) return static_cast<std::int32_t>(i);
    return -1;
}

// `group`: which components are stepped — "suspensions" or "antirollBars".
// All four suspensions are always built (the bars point at them).
inline bool snapshotComponents(dWorldID w, float dt, physics::Car& car, const std::string& group, Blob& out) {
    if (!snapshotWorld(w, dt, out)) return false;
    out.op = kOpComponents;
    const std::int32_t carBody = bodyIndex(w, car.body());
    const std::int32_t nc = 6;
    out.arrays.push_back(Array::i32(&nc, 1));
    const std::int32_t callSusp = group == "suspensions" ? 1 : 0;
    for (int i = 0; i < 4; ++i) {
        auto& s = car.suspension(i);
        const std::int32_t head[5] = {kCompSuspension, callSusp, carBody, bodyIndex(w, s.hub()), 0};
        out.arrays.push_back(Array::i32(head, 5));
        out.arrays.push_back(bytesArray(s.acsImage()));
    }
    const std::int32_t callArb = group == "antirollBars" ? 1 : 0;
    for (int i = 0; i < 2; ++i) {
        const std::int32_t head[5] = {kCompAntirollBar, callArb, carBody, 2 * i, 2 * i + 1};
        out.arrays.push_back(Array::i32(head, 5));
        out.arrays.push_back(bytesArray(car.antirollBar(i).acsImage()));
    }
    return true;
}

// Our result: the bodies' facc/tacc and the components' images after.
inline Blob componentsAfter(dWorldID w, physics::Car& car) {
    Blob out;
    out.op = kOpComponents;
    for (dxBody* b : bodiesInCreationOrder(w)) out.arrays.push_back(makePatch(b, kBodyForces));
    for (int i = 0; i < 4; ++i) out.arrays.push_back(bytesArray(car.suspension(i).acsImage()));
    for (int i = 0; i < 2; ++i) out.arrays.push_back(bytesArray(car.antirollBar(i).acsImage()));
    return out;
}

// Op 6: the car's bodies and mass fields; our masses are the bodies' own.
inline Blob bodyMassCase(dWorldID w, physics::Car& car) {
    Blob out;
    out.op = kOpBodyMass;
    const float world[6] = {w->gravity[0], w->gravity[1], w->gravity[2], w->global_erp, w->global_cfm, 0.003f};
    out.arrays.push_back(Array::f32(world, 6));
    const std::int32_t counts[2] = {6, 0};
    out.arrays.push_back(Array::i32(counts, 2));
    out.arrays.push_back(makePatch(car.body().id(), kBodyIn));
    out.arrays.push_back(makePatch(car.fuelTankBody().id(), kBodyIn));
    for (int i = 0; i < 4; ++i) out.arrays.push_back(makePatch(car.suspension(i).hub().id(), kBodyIn));
    const auto& m = car.bodyMass();
    const float f[8] = {m.mass, m.bodyInertia.x, m.bodyInertia.y, m.bodyInertia.z, m.explicitInertia.x, m.explicitInertia.y,
                        m.explicitInertia.z, car.fuelKG()};
    out.arrays.push_back(Array::f32(f, 8));
    const double fuel = car.fuel();
    Array fw;
    fw.raw.resize(2);
    std::memcpy(fw.raw.data(), &fuel, 8);
    out.arrays.push_back(fw);
    return out;
}

// Op 5: a suspension right before attach (its car body and hub as bodies 0
// and 1), and ours at the end of its constructor.
inline Blob suspensionBuildCase(dWorldID w, physics::Suspension& s) {
    Blob out;
    out.op = kOpSuspensionBuild;
    const float world[6] = {w->gravity[0], w->gravity[1], w->gravity[2], w->global_erp, w->global_cfm, 0.003f};
    out.arrays.push_back(Array::f32(world, 6));
    const std::int32_t counts[2] = {2, 0};
    out.arrays.push_back(Array::i32(counts, 2));
    out.arrays.push_back(makePatch(s.carBody().id(), kBodyIn));
    out.arrays.push_back(makePatch(s.hub().id(), kBodyIn));
    out.arrays.push_back(bytesArray(s.acsImage()));
    return out;
}

inline Blob suspensionBuildOurs(physics::Suspension& s) {
    Blob out;
    out.op = kOpSuspensionBuild;
    out.arrays.push_back(makePatch(s.carBody().id(), kBodyOut));
    out.arrays.push_back(makePatch(s.hub().id(), kBodyOut));
    out.arrays.push_back(bytesArray(s.acsImage()));
    for (int j = 0; j < 5; ++j) out.arrays.push_back(makePatch(s.jointId(j), kDBallIn));
    return out;
}

} // namespace oac::oracle
