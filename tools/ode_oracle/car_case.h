#pragma once

// Op 9 cases on the Car (call_case.h): the Car in acs.pdb's layout with what
// its methods reach — the body's RigidBodyODE wrapper (+0x118), ksPhysics
// (+0x138, a PhysicsEngine with its wind at +0x158), the four tyres inline
// (+0xb28, Tyre::acsImage each), the AeroMap inline (+0xab8) with its wings
// on a block of their own.

#include "call_case.h"
#include "tyre_case.h"

#include "physics/car.h"

namespace oac::oracle {

struct CarCase {
    CallCase c;
    int car = -1, wings = -1;
};

// Wing (acs.pdb, 0x310): data 0x0 (WingData: name 0x0, chord 0x20, span
// 0x24, position 0x28, lutAOA_CL 0x38, lutAOA_CD 0xb8, lutGH_CL 0x138,
// lutGH_CD 0x1b8, clGain 0x238, cdGain 0x23c, hasController 0x240, yawGain
// 0x244, area 0x248, isVertical 0x24c), status 0x250 (WingState 0x44),
// dynamicControllers 0x298 (empty here), car 0x2b0, engineer 0x2b8
// (RaceEngineer: vtable, car), damageCL 0x2d0, damageCD 0x2e4, hasDamage
// 0x2f8, overrideStatus 0x2fc, SPEED_DAMAGE_COEFF 0x304,
// SURFACE_DAMAGE_COEFF 0x308.
inline void wingImage(CallCase& c, int block, int off, const physics::Wing& w, int car) {
    auto& b = c.blocks[static_cast<std::size_t>(block)];
    auto put = [&b, off](std::size_t o, const void* p, std::size_t n) { std::memcpy(b.data() + off + o, p, n); };
    put(0x20, &w.data.chord, 4);
    put(0x24, &w.data.span, 4);
    put(0x28, &w.data.position, 12);
    put(0x238, &w.data.clGain, 4);
    put(0x23c, &w.data.cdGain, 4);
    b[off + 0x240] = w.data.hasController ? 1 : 0;
    put(0x244, &w.data.yawGain, 4);
    put(0x248, &w.data.area, 4);
    b[off + 0x24c] = w.data.isVertical ? 1 : 0;
    const auto& s = w.status;
    const float st[] = {s.aoa, s.cd, s.cl, s.angle, s.inputAngle, s.groundHeight, s.frontShare, s.dragKG, s.liftKG,
                        s.angleMult, s.groundEffectLift, s.groundEffectDrag, s.yawAngle};
    put(0x250, st, sizeof st);
    b[off + 0x250 + 0x34] = s.isVertical ? 1 : 0;
    put(0x250 + 0x38, &s.liftVector, 12);
    put(0x2d0, w.damageCL, 20);
    put(0x2e4, w.damageCD, 20);
    b[off + 0x2f8] = w.hasDamage ? 1 : 0;
    put(0x2fc, &w.overrideStatus.overrideAngle, 4);
    b[off + 0x300] = w.overrideStatus.isActive ? 1 : 0;
    put(0x304, &w.SPEED_DAMAGE_COEFF, 4);
    put(0x308, &w.SURFACE_DAMAGE_COEFF, 4);
    c.curve(block, off + 0x38, w.data.lutAOA_CL);
    c.curve(block, off + 0xb8, w.data.lutAOA_CD);
    c.curve(block, off + 0x138, w.data.lutGH_CL);
    c.curve(block, off + 0x1b8, w.data.lutGH_CD);
    c.pointToBlock(block, off + 0x2b0, car);
    c.pointToVA(block, off + 0x2b8, 0x4f7f50); // ??_7RaceEngineer@@6B@
    c.pointToBlock(block, off + 0x2c0, car);   // RaceEngineer::car
}

inline CarCase carImage(dWorldID w, physics::Car& car, const physics::PhysicsEngine& e) {
    CarCase k;
    CallCase& c = k.c;
    std::vector<std::uint8_t> cb(0x3f00, 0);
    for (int i = 0; i < 4; ++i) {
        const auto t = car.tyre(i).acsImage();
        std::memcpy(cb.data() + 0xb28 + 0x858 * i, t.data(), t.size());
    }
    const float speed = car.getSpeed();
    std::memcpy(cb.data() + 0x3e90, &speed, 4); // valueCache.speed
    // AeroMap at 0xab8: referenceArea 0x0, CD, CL, frontShare, CDX, CDY, CDA
    // 0x18, carBody 0x20, dynamicCD 0x28, dynamicCL 0x2c, airDensity 0x30,
    // wings 0x38, frontApplicationPoint 0x50, rearApplicationPoint 0x5c, car 0x68.
    const physics::AeroMap& a = car.aeroMap();
    const float am[] = {a.referenceArea, a.CD, a.CL, a.frontShare, a.CDX, a.CDY, a.CDA};
    std::memcpy(cb.data() + 0xab8, am, sizeof am);
    std::memcpy(cb.data() + 0xab8 + 0x28, &a.dynamicCD, 4);
    std::memcpy(cb.data() + 0xab8 + 0x2c, &a.dynamicCL, 4);
    std::memcpy(cb.data() + 0xab8 + 0x30, &a.airDensity, 4);
    std::memcpy(cb.data() + 0xab8 + 0x50, &a.frontApplicationPoint, 12);
    std::memcpy(cb.data() + 0xab8 + 0x5c, &a.rearApplicationPoint, 12);
    k.car = c.addBlock(std::move(cb));
    std::vector<std::uint8_t> eng(0x200, 0);
    std::memcpy(eng.data() + 0x158, &e.wind.vector, 12);
    std::memcpy(eng.data() + 0x164, &e.wind.speed, 4);
    std::memcpy(eng.data() + 0x168, &e.wind.directionDeg, 4);
    std::memcpy(eng.data() + 0x108, &e.mechanicalDamageRate, 4);
    const int engine = c.addBlock(std::move(eng));
    const int body = bodyIndex(w, car.body().id());
    c.pointToWrapper(k.car, 0x118, body);
    c.pointToBlock(k.car, 0x138, engine);
    c.pointToWrapper(k.car, 0xab8 + 0x20, body);
    c.pointToBlock(k.car, 0xab8 + 0x68, k.car);
    if (!a.wings.empty()) {
        k.wings = c.addBlock(std::vector<std::uint8_t>(a.wings.size() * 0x310, 0));
        for (std::size_t i = 0; i < a.wings.size(); ++i) wingImage(c, k.wings, static_cast<int>(i * 0x310), a.wings[i], k.car);
        const int n = static_cast<int>(a.wings.size() * 0x310);
        c.pointToBlock(k.car, 0xab8 + 0x38, k.wings);
        c.pointToBlock(k.car, 0xab8 + 0x40, k.wings, n);
        c.pointToBlock(k.car, 0xab8 + 0x48, k.wings, n);
    }
    return k;
}

// AeroMap::step (0x1402b7150): (this = &car->aeroMap, float dt).
inline CarCase aeroStepCase(dWorldID w, physics::Car& car, const physics::PhysicsEngine& e, float dt) {
    CarCase k = carImage(w, car, e);
    // `this` is the AeroMap inside the car block (argument kind 4).
    k.c.setCall(0x2b7150, 0, {{4, k.car | (0xab8 << 16)}, {1, CallCase::floatArg(dt)}});
    return k;
}

// RaceEngineer::getOptimalBrake (0x14027c320): `this` a RaceEngineer
// (vtable 0x4f7f50, car +0x8) on a block of its own; the car image with its
// BrakeSystem (+0x2ca0: frontBias 0x0, brakePowerMultiplier 0x4,
// electronicOverride 0x8, brakePower 0x270). Returns a float.
inline CarCase optimalBrakeCase(dWorldID w, physics::Car& car, const physics::PhysicsEngine& e) {
    CarCase k = carImage(w, car, e);
    auto& cb = k.c.blocks[static_cast<std::size_t>(k.car)];
    const physics::BrakeSystem& b = car.brakeSystem();
    std::memcpy(cb.data() + 0x2ca0, &b.frontBias, 4);
    std::memcpy(cb.data() + 0x2ca4, &b.brakePowerMultiplier, 4);
    std::memcpy(cb.data() + 0x2ca8, &b.electronicOverride, 4);
    std::memcpy(cb.data() + 0x2ca0 + 0x270, &b.brakePower, 4);
    const int re = k.c.addBlock(std::vector<std::uint8_t>(0x18, 0));
    k.c.pointToVA(re, 0x0, 0x4f7f50); // ??_7RaceEngineer@@6B@
    k.c.pointToBlock(re, 0x8, k.car);
    k.c.setCall(0x27c320, 1, {{0, re}});
    return k;
}

} // namespace oac::oracle
