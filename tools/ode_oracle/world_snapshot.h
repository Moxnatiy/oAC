#pragma once

// Our ODE world as an op-3 case (oracle_case.h): read through ODE's
// internals, so only tools include this (with third_party/ode/ode/src on the
// include path).

#include "oracle_case.h"

#include <ode/ode.h>

#include "config.h"
#include "objects.h"
#include "joints/joint.h"

#include <algorithm>
#include <cstdio>
#include <vector>

namespace oac::oracle {

// ODE puts new objects at the head of the world's lists: reversed, a list is
// the creation order.
inline std::vector<dxBody*> bodiesInCreationOrder(dWorldID w) {
    std::vector<dxBody*> v;
    for (dxBody* b = w->firstbody; b; b = static_cast<dxBody*>(b->next)) v.push_back(b);
    std::reverse(v.begin(), v.end());
    return v;
}

inline std::vector<dxJoint*> jointsInCreationOrder(dWorldID w) {
    std::vector<dxJoint*> v;
    for (dxJoint* j = w->firstjoint; j; j = static_cast<dxJoint*>(j->next)) v.push_back(j);
    std::reverse(v.begin(), v.end());
    return v;
}

// The case: the world right before dWorldStep. Returns false (and says why)
// for a joint type the oracle does not rebuild yet.
inline bool snapshotWorld(dWorldID w, float dt, Blob& out) {
    out = Blob{};
    out.op = kOpWorldStep;
    const float world[6] = {w->gravity[0], w->gravity[1], w->gravity[2], w->global_erp, w->global_cfm, dt};
    out.arrays.push_back(Array::f32(world, 6));
    const auto bodies = bodiesInCreationOrder(w);
    const auto joints = jointsInCreationOrder(w);
    const std::int32_t counts[2] = {static_cast<std::int32_t>(bodies.size()), static_cast<std::int32_t>(joints.size())};
    out.arrays.push_back(Array::i32(counts, 2));
    for (dxBody* b : bodies) out.arrays.push_back(makePatch(b, kBodyIn));
    auto index = [&bodies](dxBody* b) -> std::int32_t {
        if (!b) return -1;
        return static_cast<std::int32_t>(std::find(bodies.begin(), bodies.end(), b) - bodies.begin());
    };
    for (dxJoint* j : joints) {
        const std::int32_t type = j->type();
        const std::int32_t head[3] = {type, index(j->node[0].body), index(j->node[1].body)};
        out.arrays.push_back(Array::i32(head, 3));
        if (type == dJointTypeDBall) out.arrays.push_back(makePatch(j, kDBallIn));
        else if (type == dJointTypeFixed) out.arrays.push_back(makePatch(j, kFixedIn));
        else {
            std::fprintf(stderr, "world snapshot: joint type %d not rebuilt by the oracle yet\n", type);
            return false;
        }
    }
    return true;
}

// The result: every body after the step, in creation order.
inline Blob worldAfter(dWorldID w) {
    Blob out;
    out.op = kOpWorldStep;
    for (dxBody* b : bodiesInCreationOrder(w)) out.arrays.push_back(makePatch(b, kBodyOut));
    return out;
}

} // namespace oac::oracle
