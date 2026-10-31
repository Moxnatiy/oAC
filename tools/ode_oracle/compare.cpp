// ode_oracle_cmp — our ODE against acs.exe's on the same case.
//
//   ode_oracle_cmp <case> <oracle result>
//
// Runs our vendored ODE on the case as the op says (oracle_case.h), then
// compares each output with what ode_oracle.exe got from acs.exe's own
// functions, bit for bit: per output, the number of differing elements, the
// worst distance in ulps and the first few.

#include "oracle_case.h"
#include "raycast_case.h"
#include "collide_case.h"
#include "kernel_case.h"

#include <ode/ode.h>

// ODE's internals: dSolveLCP and the stepper's memory arena, the matrix
// kernels.
#include "lcp.h"
#include "matrix.h"
#include "util.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>

using namespace oac::oracle;

namespace {

long long ulps(std::uint32_t a, std::uint32_t b) {
    auto key = [](std::uint32_t u) {
        const std::int32_t i = static_cast<std::int32_t>(u);
        return static_cast<long long>(i < 0 ? INT32_MIN - i : i);
    };
    return std::llabs(key(a) - key(b));
}

// `rowStride` > 0: a matrix compared on its strict lower triangle only (the
// factor L; the rest is scratch).
int compare(const char* what, const Array& ours, const Array& theirs, int rowStride = 0, int rows = 0) {
    if (ours.raw.size() != theirs.raw.size()) {
        std::printf("%s: sizes differ (%zu, %zu)\n", what, ours.raw.size(), theirs.raw.size());
        return 1;
    }
    int diff = 0, shown = 0;
    long long worst = 0;
    for (std::size_t k = 0; k < ours.raw.size(); ++k) {
        if (rowStride > 0) {
            const int r = static_cast<int>(k) / rowStride, c = static_cast<int>(k) % rowStride;
            if (r >= rows || c >= r) continue;
        }
        if (ours.raw[k] == theirs.raw[k]) continue;
        ++diff;
        const long long u = ulps(ours.raw[k], theirs.raw[k]);
        if (u > worst) worst = u;
        if (shown++ < 6) {
            float a, b;
            std::memcpy(&a, &ours.raw[k], 4);
            std::memcpy(&b, &theirs.raw[k], 4);
            std::printf("  %s[%zu]: ours %.9g  acs.exe %.9g  (%lld ulp)\n", what, k, a, b, u);
        }
    }
    std::printf("%s: %d differing element(s), worst %lld ulp\n", what, diff, worst);
    return diff;
}

Blob runLdlt(const Blob& in) {
    const int n = in.arrays.at(0).value(), nskip = in.arrays.at(1).value();
    Array L = in.arrays.at(2), x = in.arrays.at(3);
    std::vector<float> d(static_cast<std::size_t>(n), 0.0f);
    dFactorLDLT(L.f(), d.data(), n, nskip);
    dSolveLDLT(L.f(), d.data(), x.f(), n, nskip);
    Blob out;
    out.op = kOpLdlt;
    out.arrays = {L, Array::f32(d.data(), d.size()), x};
    return out;
}

Blob runLcp(const Blob& in) {
    const int n = in.arrays.at(0).value(), nub = in.arrays.at(1).value();
    Array A = in.arrays.at(2), b = in.arrays.at(3), lo = in.arrays.at(4), hi = in.arrays.at(5), findex = in.arrays.at(6);
    std::vector<float> x(static_cast<std::size_t>(n), 0.0f);
    dxWorldProcessMemArena* arena = dxAllocateTemporaryWorldProcessMemArena(64u << 20, nullptr, nullptr);
    arena->ResetState(); // the allocation pointer starts unset (ODE's callers reset it too)
    dSolveLCP(arena, n, A.f(), x.data(), b.f(), nullptr, nub, lo.f(), hi.f(), findex.raw.empty() ? nullptr : findex.i());
    dxFreeTemporaryWorldProcessMemArena(arena);
    Blob out;
    out.op = kOpLcp;
    out.arrays = {Array::f32(x.data(), x.size()), A, b, lo, hi};
    return out;
}

KernelApi oursKernels() {
    KernelApi api;
    api.solveL1 = _dSolveL1;
    api.solveL1T = _dSolveL1T;
    api.factorLDLT = _dFactorLDLT;
    api.solveLDLT = _dSolveLDLT;
    api.addTL = _dLDLTAddTL;
    api.remove = _dLDLTRemove;
    api.dot = _dDot;
    return api;
}

// --gen-kernels <dir> <count>: op-11 cases on random symmetric positive
// definite systems of n 1..64 (a fixed seed, so the set is the same each
// time), every kernel in turn; L and d are our factorisation of the matrix
// (the kernels' inputs, whichever side made them).
int generateKernelCases(const char* dir, int count) {
    std::mt19937 rng(20261031);
    std::uniform_real_distribution<float> u(-1.0f, 1.0f);
    for (int c = 0; c < count; ++c) {
        const int kernel = c % 7;
        const int n = 1 + static_cast<int>(rng() % 64);
        const int extra = kernel == kLDLTRemove ? static_cast<int>(rng() % 8) : 0;
        const int n1 = n + extra, nskip = dPAD(n1);
        // A = M M^T + n1 I: symmetric positive definite.
        std::vector<float> M(static_cast<std::size_t>(n1 * n1)), A(static_cast<std::size_t>(n1 * nskip), 0.0f);
        for (float& x : M) x = u(rng);
        for (int i = 0; i < n1; ++i)
            for (int j = 0; j < n1; ++j) {
                float s = i == j ? static_cast<float>(n1) : 0.0f;
                for (int k = 0; k < n1; ++k) s += M[static_cast<std::size_t>(i * n1 + k)] * M[static_cast<std::size_t>(j * n1 + k)];
                A[static_cast<std::size_t>(i * nskip + j)] = s;
            }
        // p: n distinct rows of the n1 (identity when n1 == n).
        std::vector<std::int32_t> p(static_cast<std::size_t>(n1));
        for (int i = 0; i < n1; ++i) p[static_cast<std::size_t>(i)] = i;
        if (extra) std::shuffle(p.begin(), p.end(), rng);
        p.resize(static_cast<std::size_t>(n));
        // L, d: our factorisation of A(p, p).
        std::vector<float> L(static_cast<std::size_t>(n * nskip), 0.0f), d(static_cast<std::size_t>(n), 0.0f);
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j)
                L[static_cast<std::size_t>(i * nskip + j)] = A[static_cast<std::size_t>(p[i] * nskip + p[j])];
        _dFactorLDLT(L.data(), d.data(), n, nskip);
        std::vector<float> b(static_cast<std::size_t>(n));
        for (float& x : b) x = u(rng) * (kernel == kLDLTAddTL ? 0.01f : 1.0f);
        const std::int32_t q[4] = {n, nskip, static_cast<std::int32_t>(rng() % static_cast<unsigned>(n)), n1};
        Blob blob;
        blob.op = kOpKernel;
        Array first;
        switch (kernel) {
        case kFactorLDLT_: {
            std::vector<float> a(static_cast<std::size_t>(n * nskip), 0.0f);
            for (int i = 0; i < n; ++i)
                for (int j = 0; j < n; ++j) a[static_cast<std::size_t>(i * nskip + j)] = A[static_cast<std::size_t>(i * nskip + j)];
            first = Array::f32(a.data(), a.size());
            std::fill(d.begin(), d.end(), 0.0f);
            break;
        }
        case kLDLTRemove: first = Array::f32(A.data(), A.size()); break;
        case kDot: first = Array::f32(M.data(), static_cast<std::size_t>(n)); break;
        default: first = Array::f32(L.data(), L.size()); break;
        }
        blob.arrays = {Array::scalar(kernel), Array::i32(q, 4), first, Array::f32(d.data(), d.size()), Array::f32(b.data(), b.size()),
                       Array::i32(p.data(), p.size()), Array::f32(L.data(), L.size())};
        char path[1024];
        std::snprintf(path, sizeof path, "%s/k_%04d.case", dir, c);
        if (!writeBlob(path, blob)) {
            std::fprintf(stderr, "cannot write %s\n", path);
            return 1;
        }
    }
    std::printf("%d kernel cases -> %s\n", count, dir);
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    if (argc == 4 && std::strcmp(argv[1], "--gen-kernels") == 0) return generateKernelCases(argv[2], std::atoi(argv[3]));
    if (argc != 3 && argc != 4) {
        std::fprintf(stderr, "usage: ode_oracle_cmp <case> <oracle result> [<ours> for op 3]\n");
        return 2;
    }
    Blob in, theirs;
    if (!readBlob(argv[1], in) || !readBlob(argv[2], theirs) || in.op != theirs.op) {
        std::fprintf(stderr, "cannot read %s / %s, or their ops differ\n", argv[1], argv[2]);
        return 1;
    }
    dInitODE2(0);
    int diff = 0;
    if (in.op == kOpLdlt) {
        const Blob ours = runLdlt(in);
        const int n = in.arrays[0].value(), nskip = in.arrays[1].value();
        std::printf("LDLT n %d nskip %d\n", n, nskip);
        diff += compare("L", ours.arrays[0], theirs.arrays.at(0), nskip, n);
        diff += compare("d", ours.arrays[1], theirs.arrays.at(1));
        diff += compare("x", ours.arrays[2], theirs.arrays.at(2));
    } else if (in.op == kOpLcp) {
        const Blob ours = runLcp(in);
        std::printf("LCP n %d nub %d\n", in.arrays[0].value(), in.arrays[1].value());
        const char* names[] = {"x", "A after", "b after", "lo after", "hi after"};
        for (int k = 0; k < 5; ++k) diff += compare(names[k], ours.arrays[k], theirs.arrays.at(k));
    } else if (in.op == kOpWorldStep) {
        // Ours is not recomputed here: rest_probe --world-case wrote our real
        // step's result next to the case (<prefix>.ours), given as argv[3].
        Blob ours;
        if (argc < 4 || !readBlob(argv[3], ours) || ours.arrays.size() != theirs.arrays.size()) {
            std::fprintf(stderr, "op 3 needs our result: ode_oracle_cmp <case> <oracle result> <ours>\n");
            return 1;
        }
        // Each body's patch is [0xc0, 0x150): words 2.. are pos(4) R(12) q(4)
        // lvel(4) avel(4) facc(4) tacc(4).
        const char* names[] = {"pos", "R", "q", "lvel", "avel", "facc", "tacc"};
        const int sizes[] = {4, 12, 4, 4, 4, 4, 4};
        for (std::size_t b = 0; b < ours.arrays.size(); ++b) {
            int at = 2;
            for (int f = 0; f < 7; ++f) {
                Array x, y;
                x.raw.assign(ours.arrays[b].raw.begin() + at, ours.arrays[b].raw.begin() + at + sizes[f]);
                y.raw.assign(theirs.arrays[b].raw.begin() + at, theirs.arrays[b].raw.begin() + at + sizes[f]);
                at += sizes[f];
                if (x.raw == y.raw) continue;
                const std::string label = "body " + std::to_string(b) + " " + names[f];
                diff += compare(label.c_str(), x, y);
            }
        }
        std::printf("world step: %zu bodies, %s\n", ours.arrays.size(), diff ? "differs" : "identical bit for bit");
    } else if (in.op == kOpBodyMass) {
        // Ours: the case's own body patches (arrays 2, 3); acs.exe's: its
        // result's 0, 1. Word 0..2 of a patch: offset, count, flags.
        const char* names[] = {"car body", "fuel tank"};
        for (int a = 0; a < 2; ++a) {
            const auto& x = in.arrays.at(2 + a).raw;
            const auto& y = theirs.arrays.at(a).raw;
            for (std::size_t w = 0; w < x.size() && w < y.size(); ++w) {
                if (x[w] == y[w]) continue;
                ++diff;
                float fx, fy;
                std::memcpy(&fx, &x[w], 4);
                std::memcpy(&fy, &y[w], 4);
                std::printf("  %s word %zu: ours %.9g (0x%08x)  acs.exe %.9g (0x%08x)\n", names[a], w, fx, x[w], fy, y[w]);
            }
        }
        std::printf("body mass: %s\n", diff ? "differs" : "identical bit for bit");
    } else if (in.op == kOpRaycast) {
        dAllocateODEDataForThread(dAllocateMaskAll);
        RayApi api;
        api.dataCreate = [] { return static_cast<void*>(dGeomTriMeshDataCreate()); };
        api.buildSingle = [](void* d, const void* v, int vs, int vc, const void* i, int ic, int is) {
            dGeomTriMeshDataBuildSingle(static_cast<dTriMeshDataID>(d), v, vs, vc, i, ic, is);
        };
        api.createTriMesh = [](void* s, void* d, void*, void*, void*) {
            return static_cast<void*>(dCreateTriMesh(static_cast<dSpaceID>(s), static_cast<dTriMeshDataID>(d), nullptr, nullptr, nullptr));
        };
        api.createRay = [](void* s, float l) { return static_cast<void*>(dCreateRay(static_cast<dSpaceID>(s), l)); };
        api.setFirstContact = [](void* r, int on) { dGeomRaySetFirstContact(static_cast<dGeomID>(r), on); };
        api.setBackfaceCull = [](void* r, int on) { dGeomRaySetBackfaceCull(static_cast<dGeomID>(r), on); };
        api.setLength = [](void* r, float l) { dGeomRaySetLength(static_cast<dGeomID>(r), l); };
        api.set = [](void* r, float px, float py, float pz, float dx, float dy, float dz) {
            dGeomRaySet(static_cast<dGeomID>(r), px, py, pz, dx, dy, dz);
        };
        api.collide = [](void* a, void* b, int f, void* c, int s) {
            return dCollide(static_cast<dGeomID>(a), static_cast<dGeomID>(b), f, static_cast<dContactGeom*>(c), s);
        };
        static_assert(sizeof(dContactGeom) == kContactGeomSize);
        const Blob ours = runRaycast(in, api);
        const char* names[] = {"mesh-ray count", "mesh-ray pos normal depth", "ray-mesh count", "ray-mesh pos normal depth"};
        for (std::size_t a = 0; a < ours.arrays.size(); ++a) diff += compare(names[a], ours.arrays[a], theirs.arrays.at(a));
        std::printf("raycast: %s\n", diff ? "differs" : "identical bit for bit");
    } else if (in.op == kOpCollideBox) {
        dAllocateODEDataForThread(dAllocateMaskAll);
        CollideApi api;
        api.dataCreate = [] { return static_cast<void*>(dGeomTriMeshDataCreate()); };
        api.buildSingle = [](void* d, const void* v, int vs, int vc, const void* i, int ic, int is) {
            dGeomTriMeshDataBuildSingle(static_cast<dTriMeshDataID>(d), v, vs, vc, i, ic, is);
        };
        api.createTriMesh = [](void* s, void* d, void*, void*, void*) {
            return static_cast<void*>(dCreateTriMesh(static_cast<dSpaceID>(s), static_cast<dTriMeshDataID>(d), nullptr, nullptr, nullptr));
        };
        api.worldCreate = [] { return static_cast<void*>(dWorldCreate()); };
        api.bodyCreate = [](void* w) { return static_cast<void*>(dBodyCreate(static_cast<dWorldID>(w))); };
        api.bodySetPosition = [](void* b, float x, float y, float z) { dBodySetPosition(static_cast<dBodyID>(b), x, y, z); };
        api.bodySetRotation = [](void* b, const float* R) { dBodySetRotation(static_cast<dBodyID>(b), R); };
        api.createBox = [](void* s, float x, float y, float z) { return static_cast<void*>(dCreateBox(static_cast<dSpaceID>(s), x, y, z)); };
        api.geomSetBody = [](void* g, void* b) { dGeomSetBody(static_cast<dGeomID>(g), static_cast<dBodyID>(b)); };
        api.geomSetOffsetPosition = [](void* g, float x, float y, float z) { dGeomSetOffsetPosition(static_cast<dGeomID>(g), x, y, z); };
        api.geomSetOffsetRotation = [](void* g, const float* R) { dGeomSetOffsetRotation(static_cast<dGeomID>(g), R); };
        api.collide = [](void* a, void* b, int f, void* c, int s) {
            return dCollide(static_cast<dGeomID>(a), static_cast<dGeomID>(b), f, static_cast<dContactGeom*>(c), s);
        };
        const Blob ours = runCollideBox(in, api);
        diff += compare("contact count", ours.arrays[0], theirs.arrays.at(0));
        diff += compare("contacts pos normal depth", ours.arrays[1], theirs.arrays.at(1));
        std::printf("box-mesh collide: %s\n", diff ? "differs" : "identical bit for bit");
    } else if (in.op == kOpKernel) {
        const Blob ours = runKernel(in, oursKernels());
        const char* names[] = {"L/A after", "d after", "b after", "result", "L after"};
        static const char* kernels[] = {"_dSolveL1", "_dSolveL1T", "_dFactorLDLT", "_dSolveLDLT", "_dLDLTAddTL", "_dLDLTRemove", "_dDot"};
        for (std::size_t a = 0; a < ours.arrays.size(); ++a) diff += compare(names[a], ours.arrays[a], theirs.arrays.at(a));
        std::printf("%s n %d: %s\n", kernels[in.arrays[0].value()], in.arrays[1].raw[0], diff ? "differs" : "identical bit for bit");
    } else if (in.op == kOpSctm) {
        Blob ours;
        if (argc < 4 || !readBlob(argv[3], ours) || ours.arrays.empty()) {
            std::fprintf(stderr, "op 7 needs our result: ode_oracle_cmp <case> <oracle result> <ours>\n");
            return 1;
        }
        diff += compare("Fy Fx Mz trail ndSlip Dy Dx", ours.arrays[0], theirs.arrays.at(0));
        std::printf("SCTM::solve: %s\n", diff ? "differs" : "identical bit for bit");
    } else if (in.op == kOpSuspensionBuild) {
        Blob ours;
        if (argc < 4 || !readBlob(argv[3], ours) || ours.arrays.size() != theirs.arrays.size()) {
            std::fprintf(stderr, "op 5 needs our result: ode_oracle_cmp <case> <oracle result> <ours>\n");
            return 1;
        }
        const char* names[] = {"car body", "hub", "suspension", "joint 0", "joint 1", "joint 2", "joint 3", "joint 4"};
        for (std::size_t a = 0; a < ours.arrays.size(); ++a) {
            const auto& x = ours.arrays[a].raw;
            const auto& y = theirs.arrays[a].raw;
            for (std::size_t w = 0; w < x.size() && w < y.size(); ++w) {
                if (x[w] == y[w]) continue;
                ++diff;
                float fx, fy;
                std::memcpy(&fx, &x[w], 4);
                std::memcpy(&fy, &y[w], 4);
                // Patches: word index within the patch (offset words included);
                // the image: byte offset in acs.pdb's Suspension.
                std::printf("  %s word %zu%s: ours %.9g (0x%08x)  acs.exe %.9g (0x%08x)\n", names[a], w,
                            a == 2 ? (" (+0x" + std::to_string(w * 4) + " dec)").c_str() : "", fx, x[w], fy, y[w]);
            }
        }
        std::printf("suspension build: %s\n", diff ? "differs" : "identical bit for bit");
    } else if (in.op == kOpComponents) {
        Blob ours;
        if (argc < 4 || !readBlob(argv[3], ours) || ours.arrays.size() != theirs.arrays.size()) {
            std::fprintf(stderr, "op 4 needs our result: ode_oracle_cmp <case> <oracle result> <ours>\n");
            return 1;
        }
        const int nb = in.arrays.at(1).i()[0];
        for (std::size_t a = 0; a < ours.arrays.size(); ++a) {
            const auto& x = ours.arrays[a].raw;
            const auto& y = theirs.arrays[a].raw;
            if (x == y) continue;
            const bool body = static_cast<int>(a) < nb;
            const char* const forceNames[] = {"facc.x", "facc.y", "facc.z", "facc.w", "tacc.x", "tacc.y", "tacc.z", "tacc.w"};
            for (std::size_t w = body ? 2 : 0; w < x.size() && w < y.size(); ++w) {
                if (x[w] == y[w]) continue;
                ++diff;
                float fx, fy;
                std::memcpy(&fx, &x[w], 4);
                std::memcpy(&fy, &y[w], 4);
                if (body)
                    std::printf("  body %zu %s: ours %.9g  acs.exe %.9g  (%lld ulp)\n", a, forceNames[w - 2], fx, fy, ulps(x[w], y[w]));
                else
                    std::printf("  component %zu +0x%zx: ours %.9g (0x%08x)  acs.exe %.9g (0x%08x)\n", a - nb, w * 4, fx, x[w], fy, y[w]);
            }
        }
        std::printf("components: %s\n", diff ? "differ" : "identical bit for bit");
    } else if (in.op == kOpCall) {
        // Ours from rest_probe (<prefix>.ours) in the result's format: the
        // blocks, then a patch per body, then the result's three words.
        Blob ours;
        if (argc < 4 || !readBlob(argv[3], ours) || ours.arrays.size() != theirs.arrays.size()) {
            std::fprintf(stderr, "op 9 needs our result: ode_oracle_cmp <case> <oracle result> <ours>\n");
            return 1;
        }
        const int nbodies = in.arrays.at(1).i()[0], njoints = in.arrays.at(1).i()[1];
        const std::size_t nblocks = ours.arrays.size() - static_cast<std::size_t>(nbodies + njoints) - 1;
        const std::size_t firstJoint = nblocks + static_cast<std::size_t>(nbodies);
        const char* const dyn[] = {"pos", "R", "q", "lvel", "avel", "facc", "tacc"};
        const int dynSize[] = {4, 12, 4, 4, 4, 4, 4};
        for (std::size_t a = 0; a < ours.arrays.size(); ++a) {
            const auto& x = ours.arrays[a].raw;
            const auto& y = theirs.arrays[a].raw;
            if (x == y) continue;
            const bool body = a >= nblocks && a < nblocks + static_cast<std::size_t>(nbodies);
            for (std::size_t w = body ? 2 : 0; w < x.size() && w < y.size(); ++w) {
                if (x[w] == y[w]) continue;
                ++diff;
                float fx, fy;
                std::memcpy(&fx, &x[w], 4);
                std::memcpy(&fy, &y[w], 4);
                if (body) {
                    int f = 0, at2 = static_cast<int>(w) - 2;
                    while (f < 6 && at2 >= dynSize[f]) at2 -= dynSize[f++];
                    std::printf("  body %zu %s[%d]: ours %.9g  acs.exe %.9g  (%lld ulp)\n", a - nblocks, dyn[f], at2, fx, fy,
                                ulps(x[w], y[w]));
                } else if (a < nblocks) {
                    std::printf("  block %zu +0x%zx: ours %.9g (0x%08x)  acs.exe %.9g (0x%08x)\n", a, w * 4, fx, x[w], fy, y[w]);
                } else if (a < firstJoint + static_cast<std::size_t>(njoints)) {
                    std::printf("  joint %zu patch word %zu: ours %.9g  acs.exe %.9g  (%lld ulp)\n", a - firstJoint, w, fx, fy,
                                ulps(x[w], y[w]));
                } else {
                    std::printf("  result word %zu: ours 0x%08x  acs.exe 0x%08x\n", w, x[w], y[w]);
                }
            }
        }
        std::printf("call: %s (%d differing words)\n", diff ? "differs" : "identical bit for bit", diff);
    } else {
        std::fprintf(stderr, "unknown op %u\n", in.op);
        return 1;
    }
    dCloseODE();
    return diff == 0 ? 0 : 1;
}
