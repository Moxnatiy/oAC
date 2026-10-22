#pragma once

// Op 7's case from our SCTM and one solve's input, and our output
// (tools/ode_oracle/oracle_case.h).

#include "oracle_case.h"
#include "physics/tyre.h"

namespace oac::oracle {

inline Blob sctmCase(const physics::SCTM& s, const physics::SCTM::Input& in) {
    Blob b;
    b.op = kOpSctm;
    const float head[14] = {s.lsMultY, s.lsExpY, s.lsMultX, s.lsExpX, s.Fz0, s.maxSlip0, s.maxSlip1,
                            s.asy, s.falloffSpeed, s.speedSensitivity, s.camberGain, s.dcamber0, s.dcamber1, s.cfXmult};
    b.arrays.push_back(Array::f32(head, 14));
    const float mid[2] = {s.pressureCfGain, s.brakeDXMod};
    b.arrays.push_back(Array::f32(mid, 2));
    const float tail[2] = {s.dCamberBlend, s.combinedFactor};
    b.arrays.push_back(Array::f32(tail, 2));
    b.arrays.push_back(Array::scalar(s.useSmoothDCamberCurve ? 1 : 0));
    for (const config::Curve* c : {&s.dyLoadCurve, &s.dxLoadCurve, &s.dCamberCurve}) {
        b.arrays.push_back(Array::f32(c->references().data(), c->references().size()));
        b.arrays.push_back(Array::f32(c->values().data(), c->values().size()));
    }
    std::uint32_t words[12];
    std::memcpy(&words[0], &in.load, 4);
    std::memcpy(&words[1], &in.slipAngleRAD, 4);
    std::memcpy(&words[2], &in.slipRatio, 4);
    std::memcpy(&words[3], &in.camberRAD, 4);
    std::memcpy(&words[4], &in.speed, 4);
    std::memcpy(&words[5], &in.u, 4);
    std::memcpy(&words[6], &in.tyreIndex, 4);
    std::memcpy(&words[7], &in.cpLength, 4);
    std::memcpy(&words[8], &in.grain, 4);
    std::memcpy(&words[9], &in.blister, 4);
    std::memcpy(&words[10], &in.pressureRatio, 4);
    words[11] = 0;
    Array w;
    w.raw.assign(words, words + 12);
    b.arrays.push_back(w);
    b.arrays.push_back(Array::scalar(in.useSimpleModel ? 1 : 0));
    return b;
}

inline Blob sctmOurs(const physics::SCTM::Output& o) {
    Blob b;
    b.op = kOpSctm;
    const float v[7] = {o.Fy, o.Fx, o.Mz, o.trail, o.ndSlip, o.Dy, o.Dx};
    b.arrays.push_back(Array::f32(v, 7));
    return b;
}

} // namespace oac::oracle
