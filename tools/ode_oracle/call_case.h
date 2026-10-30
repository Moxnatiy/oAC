#pragma once

// Op 9's case on our side (oracle_case.h): blocks of memory in acs.pdb's
// layout, the pointers to patch into them, and the call — so that any
// function of acs.exe can be run on our state by ode_oracle.exe, and ours
// on the same state written in the result's format (`ours`).

#include "oracle_case.h"
#include "world_snapshot.h"

#include "config/curve.h"

#include <cstdint>
#include <cstring>
#include <vector>

namespace oac::oracle {

struct CallCase {
    // acs.exe's vtables used by the images (acs.pdb ??_7…@@6B@).
    static constexpr std::uint32_t kVtableCurve = 0x4be520;       // ??_7Curve@@6B@
    static constexpr std::uint32_t kVtableCubicSpline = 0x4be510; // ??_7?$CubicSpline@MM@@6B@
    static constexpr std::uint32_t kVtableSCTM = 0x1416580;       // ??_7SCTM@@6B@
    static constexpr std::uint32_t kVtableSuspension = 0x4ff870;  // ??_7Suspension@@6B@

    std::vector<std::vector<std::uint8_t>> blocks;
    std::vector<std::int32_t> fixups;                 // 5 per entry, as oracle_case.h
    std::vector<std::int32_t> call;                   // rva, result kind, argument count, then kind/value pairs

    int addBlock(std::vector<std::uint8_t> bytes) {
        bytes.resize((bytes.size() + 3) / 4 * 4, 0);
        blocks.push_back(std::move(bytes));
        return static_cast<int>(blocks.size()) - 1;
    }
    int addFloats(const float* p, std::size_t n) {
        std::vector<std::uint8_t> b(n * 4);
        if (n) std::memcpy(b.data(), p, n * 4);
        return addBlock(std::move(b));
    }
    void fix(int block, int offset, int kind, int value, int addend = 0) {
        fixups.insert(fixups.end(), {block, offset, kind, value, addend});
    }
    void pointToBlock(int block, int offset, int target, int addend = 0) { fix(block, offset, 0, target, addend); }
    void pointToVA(int block, int offset, std::uint32_t rva) { fix(block, offset, 1, static_cast<std::int32_t>(rva)); }
    void pointToWrapper(int block, int offset, int body) { fix(block, offset, 2, body); }
    void pointToJoint(int block, int offset, int joint) { fix(block, offset, 4, joint); }
    void pointToCore(int block, int offset) { fix(block, offset, 5, 0); }
    // A Curve (acs.pdb, 0x80) at `offset` of `block`: its vtable, the
    // references and values vectors ({first, last, end}) on blocks of their
    // own, the cubic spline's vtable at +0x40 (not built: cubicSplineReady 0).
    void curve(int block, int offset, const config::Curve& c) {
        pointToVA(block, offset, kVtableCurve);
        pointToVA(block, offset + 0x40, kVtableCubicSpline);
        const auto& refs = c.references();
        const auto& vals = c.values();
        if (refs.empty()) return;
        const int r = addFloats(refs.data(), refs.size()), v = addFloats(vals.data(), vals.size());
        const int nr = static_cast<int>(refs.size() * 4), nv = static_cast<int>(vals.size() * 4);
        pointToBlock(block, offset + 0x8, r);
        pointToBlock(block, offset + 0x10, r, nr);
        pointToBlock(block, offset + 0x18, r, nr);
        pointToBlock(block, offset + 0x20, v);
        pointToBlock(block, offset + 0x28, v, nv);
        pointToBlock(block, offset + 0x30, v, nv);
    }
    void setCall(std::uint32_t rva, int resultKind, std::initializer_list<std::pair<int, std::int32_t>> args) {
        call = {static_cast<std::int32_t>(rva), resultKind, static_cast<std::int32_t>(args.size())};
        for (const auto& a : args) call.insert(call.end(), {a.first, a.second});
    }
    static std::int32_t floatArg(float f) {
        std::int32_t i;
        std::memcpy(&i, &f, 4);
        return i;
    }

    // The case: the world (snapshotWorld) then the blocks, fixups, call.
    Blob toBlob(dWorldID w, float dt) const {
        Blob b;
        snapshotWorld(w, dt, b);
        b.op = kOpCall;
        b.arrays.push_back(Array::scalar(static_cast<std::int32_t>(blocks.size())));
        for (const auto& bl : blocks) b.arrays.push_back(bytesArray(bl));
        b.arrays.push_back(Array::i32(fixups.data(), fixups.size()));
        b.arrays.push_back(Array::i32(call.data(), call.size()));
        return b;
    }

    // Ours after the call, in the result's format: the blocks given (the
    // images ours produces after its own call, padded as the case's), every
    // body's pose and accumulators, and the result.
    Blob ours(dWorldID w, const std::vector<std::vector<std::uint8_t>>& after, float resultF = 0.0f,
              std::uint64_t resultI = 0) const {
        Blob b;
        b.op = kOpCall;
        for (std::size_t i = 0; i < blocks.size(); ++i) {
            std::vector<std::uint8_t> v = i < after.size() && !after[i].empty() ? after[i] : blocks[i];
            v.resize(blocks[i].size(), 0);
            b.arrays.push_back(bytesArray(v));
        }
        for (dxBody* body : bodiesInCreationOrder(w)) b.arrays.push_back(makePatch(body, kBodyOut));
        for (dxJoint* j : jointsInCreationOrder(w))
            b.arrays.push_back(j->type() == dJointTypeDBall ? makePatch(j, kDBallIn) : makePatch(j, kFixedIn));
        std::int32_t r[3];
        std::memcpy(&r[0], &resultF, 4);
        r[1] = static_cast<std::int32_t>(resultI & 0xffffffffu);
        r[2] = static_cast<std::int32_t>(resultI >> 32);
        b.arrays.push_back(Array::i32(r, 3));
        return b;
    }
};

} // namespace oac::oracle
