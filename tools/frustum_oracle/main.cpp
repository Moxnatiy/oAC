// frustum_oracle: render/frustum.h against acs.exe's own code, bit for bit,
// through ode_oracle's op 9 (any function on memory laid out as acs.pdb
// lays it out).
//
//   frustum_oracle gen <dir> <n>   n cases of each function -> <dir>/*.case,
//                                  ours -> *.ours, the pair list -> list.txt
//   wine ode_oracle.exe <acs.exe> --batch <dir>/list.txt   (in the bottle)
//   frustum_oracle cmp <dir>       every case's result against ours
//
// The functions (docs/functions/KunosSim.md "BoundingFrustum"):
//   BoundingFrustum::setMatrix 0x140229290 — the frustum's bytes 0x8..0xe8
//     (matViewProj, planes, invViewProj: XMMatrixInverse 0x14006c280);
//   BoundingFrustum::intersect 0x140229220 — the bool in AL;
//   sphere::transform 0x140218c00 — the returned sphere;
//   mat44f::getScale 0x1401f9b80 — the returned vec3f;
//   Triangle::Triangle 0x14020ba60 — points and plane;
//   transform(p, m, true) 0x1400243c0 — the returned vec3f;
//   Node::worldToLocal 0x14020e730, worldToLocalNormal 0x14020e8d0 (and
//     with them XMMatrixInverse) — the returned vec3f.
// Inputs: perspective · rigid view matrices as Camera::renderCamera makes
// them, and random matrices and spheres (a fixed-seed generator).

#include "call_case.h"
#include "core/xm_inverse.h"
#include "render/frustum.h"
#include "render/scene.h"

#include <ode/ode.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <random>
#include <string>

using namespace oac;
using oracle::Blob;
using oracle::CallCase;

namespace {

constexpr std::uint32_t kSetMatrix = 0x229290;
constexpr std::uint32_t kIntersect = 0x229220;
constexpr std::uint32_t kSphereTransform = 0x218c00;
constexpr std::uint32_t kGetScale = 0x1f9b80;
constexpr std::uint32_t kVtableFrustum = 0x4edee8; // ??_7BoundingFrustum@@6B@
constexpr std::uint32_t kTriangle = 0x20ba60;      // Triangle::Triangle(a, b, c) (writes its own vtable)
constexpr std::uint32_t kTransform = 0x243c0;      // transform(p, m, divideW)
constexpr std::uint32_t kWorldToLocal = 0x20e730;  // Node::worldToLocal
constexpr std::uint32_t kWorldToLocalNormal = 0x20e8d0;
constexpr std::uint32_t kVtableNode = 0x4eb558;    // ??_7Node@@6B@

std::vector<std::uint8_t> bytesOf(const void* p, std::size_t n) {
    std::vector<std::uint8_t> v(n);
    std::memcpy(v.data(), p, n);
    return v;
}

// BoundingFrustum's image (0xe8): vtable (fixed up), matViewProj 0x8,
// planes 0x48, invViewProj 0xa8.
std::vector<std::uint8_t> frustumImage(const render::BoundingFrustum& f) {
    std::vector<std::uint8_t> v(0xe8, 0);
    std::memcpy(v.data() + 0x8, &f.matViewProj, 0x40);
    std::memcpy(v.data() + 0x48, f.planes, 0x60);
    std::memcpy(v.data() + 0xa8, &f.invViewProj, 0x40);
    return v;
}

struct Gen {
    std::mt19937 rng{20261122};
    float u(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); }

    core::mat44f randomMatrix(float scale) {
        core::mat44f m;
        float* p = &m.M11;
        for (int i = 0; i < 16; ++i) p[i] = u(-scale, scale);
        return m;
    }
    // A camera's view · projection: getPerspectiveMatrix's shape (M34 −1,
    // M44 0) times a rotation and translation, multiplied as renderCamera
    // multiplies them.
    core::mat44f viewProj() {
        const float t = 1.0f / std::tan(u(0.2f, 1.4f));
        const float aspect = u(0.5f, 2.5f), n = u(0.05f, 2.0f), f = u(50.0f, 5000.0f);
        core::mat44f proj;
        proj.M11 = t / aspect;
        proj.M22 = t;
        proj.M33 = f / (n - f);
        proj.M34 = -1.0f;
        proj.M43 = n * f / (n - f);
        proj.M44 = 0.0f;
        const float yaw = u(-3.1f, 3.1f), pitch = u(-1.2f, 1.2f);
        const float cy = std::cos(yaw), sy = std::sin(yaw), cp = std::cos(pitch), sp = std::sin(pitch);
        core::mat44f view;
        view.M11 = cy;
        view.M12 = sy * sp;
        view.M13 = -sy * cp;
        view.M21 = 0.0f;
        view.M22 = cp;
        view.M23 = sp;
        view.M31 = sy;
        view.M32 = -cy * sp;
        view.M33 = cy * cp;
        view.M41 = u(-500, 500);
        view.M42 = u(-50, 50);
        view.M43 = u(-500, 500);
        return core::mulXM(view, proj);
    }
    core::sphere sphere() { return {{u(-600, 600), u(-60, 60), u(-600, 600)}, u(0.0f, 40.0f)}; }
};

struct Pending {
    std::string name;
    CallCase c;
    std::vector<std::vector<std::uint8_t>> after;
    std::uint64_t resultI = 0;
};

int gen(const std::string& dir, int n) {
    std::filesystem::create_directories(dir);
    dInitODE();
    dWorldID w = dWorldCreate();
    Gen g;
    std::vector<Pending> all;
    for (int i = 0; i < n; ++i) {
        // setMatrix: half camera matrices, half random ones.
        {
            const core::mat44f m = i % 2 == 0 ? g.viewProj() : g.randomMatrix(i % 4 == 1 ? 2.0f : 300.0f);
            Pending p;
            p.name = "set_" + std::to_string(i);
            render::BoundingFrustum zero;
            const int fb = p.c.addBlock(frustumImage(zero));
            p.c.pointToVA(fb, 0, kVtableFrustum);
            const int mb = p.c.addBlock(bytesOf(&m, 0x40));
            p.c.setCall(kSetMatrix, 0, {{0, fb}, {0, mb}});
            render::BoundingFrustum ours;
            ours.setMatrix(m);
            p.after = {frustumImage(ours), {}};
            all.push_back(std::move(p));
        }
        // intersect: a camera frustum and a sphere.
        {
            render::BoundingFrustum f(g.viewProj());
            const core::sphere s = g.sphere();
            Pending p;
            p.name = "int_" + std::to_string(i);
            const int fb = p.c.addBlock(frustumImage(f));
            p.c.pointToVA(fb, 0, kVtableFrustum);
            const int sb = p.c.addBlock(bytesOf(&s, 0x10));
            p.c.setCall(kIntersect, 2, {{0, fb}, {0, sb}});
            p.resultI = f.intersect(s) ? 1 : 0;
            all.push_back(std::move(p));
        }
        // sphere::transform and getScale: random matrices; every fourth
        // with one row of length exactly 1 (the radius-kept branch).
        {
            core::mat44f m = g.randomMatrix(i % 3 == 0 ? 1.5f : 20.0f);
            if (i % 4 == 0) {
                m.M21 = 1.0f;
                m.M22 = 0.0f;
                m.M23 = 0.0f;
            }
            const core::sphere s = g.sphere();
            Pending p;
            p.name = "sph_" + std::to_string(i);
            const int sb = p.c.addBlock(bytesOf(&s, 0x10));
            const core::sphere zero{};
            const int rb = p.c.addBlock(bytesOf(&zero, 0x10));
            const int mb = p.c.addBlock(bytesOf(&m, 0x40));
            p.c.setCall(kSphereTransform, 0, {{0, sb}, {0, rb}, {0, mb}});
            const core::sphere r = render::transformSphere(s, m);
            p.after = {{}, bytesOf(&r, 0x10), {}};
            all.push_back(std::move(p));

            Pending q;
            q.name = "scl_" + std::to_string(i);
            const int mb2 = q.c.addBlock(bytesOf(&m, 0x40));
            const core::vec3f z{};
            const int ob = q.c.addBlock(bytesOf(&z, 0xc));
            q.c.setCall(kGetScale, 0, {{0, mb2}, {0, ob}});
            const core::vec3f sc = render::getScale(m);
            q.after = {{}, bytesOf(&sc, 0xc)};
            all.push_back(std::move(q));
        }
        // Triangle(a, b, c): points and plane (a tenth degenerate: b = a).
        {
            const core::vec3f a{g.u(-100, 100), g.u(-100, 100), g.u(-100, 100)};
            const core::vec3f b = i % 10 == 0 ? a : core::vec3f{g.u(-100, 100), g.u(-100, 100), g.u(-100, 100)};
            const core::vec3f c{g.u(-100, 100), g.u(-100, 100), g.u(-100, 100)};
            Pending p;
            p.name = "tri_" + std::to_string(i);
            const int tb = p.c.addBlock(std::vector<std::uint8_t>(0x40, 0));
            const int ab = p.c.addBlock(bytesOf(&a, 0xc)), bb = p.c.addBlock(bytesOf(&b, 0xc)),
                      cb = p.c.addBlock(bytesOf(&c, 0xc));
            p.c.setCall(kTriangle, 0, {{0, tb}, {0, ab}, {0, bb}, {0, cb}});
            const render::Triangle t(a, b, c);
            std::vector<std::uint8_t> img(0x40, 0);
            std::memcpy(img.data() + 0x8, t.points, 0x24);
            std::memcpy(img.data() + 0x2c, &t.plane, 0x10);
            p.after = {img, {}, {}, {}};
            all.push_back(std::move(p));
        }
        // transform(p, m, true): with the divide by w.
        {
            const core::mat44f m = i % 2 == 0 ? g.viewProj() : g.randomMatrix(10.0f);
            const core::vec3f pt{g.u(-300, 300), g.u(-30, 30), g.u(-300, 300)};
            Pending p;
            p.name = "xfm_" + std::to_string(i);
            const core::vec3f z{};
            const int ob = p.c.addBlock(bytesOf(&z, 0xc));
            const int pb = p.c.addBlock(bytesOf(&pt, 0xc));
            const int mb = p.c.addBlock(bytesOf(&m, 0x40));
            p.c.setCall(kTransform, 0, {{0, ob}, {0, pb}, {0, mb}, {2, 1}});
            const core::vec3f r = core::transform(pt, m, true);
            p.after = {bytesOf(&r, 0xc), {}, {}};
            all.push_back(std::move(p));
        }
        // Node::worldToLocal / worldToLocalNormal on a parentless node
        // (getWorldMatrix = its matrix: a rigid one or a random one).
        for (int k = 0; k < 2; ++k) {
            render::Node node("n");
            node.matrix = i % 2 == 0 ? g.randomMatrix(3.0f) : core::xmMatrixInverse(g.viewProj());
            const core::vec3f pt{g.u(-300, 300), g.u(-30, 30), g.u(-300, 300)};
            Pending p;
            p.name = std::string(k == 0 ? "w2l_" : "w2n_") + std::to_string(i);
            std::vector<std::uint8_t> img(0xe0, 0);
            std::memcpy(img.data() + 0x8, &node.matrix, 0x40);
            const int nb = p.c.addBlock(img);
            p.c.pointToVA(nb, 0, kVtableNode);
            const core::vec3f z{};
            const int ob = p.c.addBlock(bytesOf(&z, 0xc));
            const int pb = p.c.addBlock(bytesOf(&pt, 0xc));
            p.c.setCall(k == 0 ? kWorldToLocal : kWorldToLocalNormal, 0, {{0, nb}, {0, ob}, {0, pb}});
            const core::vec3f r = k == 0 ? node.worldToLocal(pt) : node.worldToLocalNormal(pt);
            p.after = {{}, bytesOf(&r, 0xc), {}};
            all.push_back(std::move(p));
        }
    }
    std::FILE* list = std::fopen((dir + "/list.txt").c_str(), "w");
    if (!list) return 1;
    auto win = [&](const std::string& p) {
        std::string s = "Y:\\Documents\\project\\OpenAsetto\\" + p;
        for (char& ch : s)
            if (ch == '/') ch = '\\';
        return s;
    };
    for (const Pending& p : all) {
        const std::string base = dir + "/" + p.name;
        oracle::writeBlob(base + ".case", p.c.toBlob(w, 0.003f));
        oracle::writeBlob(base + ".ours", p.c.ours(w, p.after, 0.0f, p.resultI));
        std::fprintf(list, "%s %s\n", win(base + ".case").c_str(), win(base + ".result").c_str());
    }
    std::fclose(list);
    std::printf("%zu cases in %s\n", all.size(), dir.c_str());
    dWorldDestroy(w);
    dCloseODE();
    return 0;
}

// The words compared per kind: set_ the frustum block's 0x8..0xe8;
// int_ the result's low byte (AL); sph_ the returned sphere; scl_ the
// returned vec3f.
int cmp(const std::string& dir) {
    int total = 0, bad = 0;
    for (const auto& e : std::filesystem::directory_iterator(dir)) {
        if (e.path().extension() != ".ours") continue;
        const std::string base = (e.path().parent_path() / e.path().stem()).string();
        const std::string name = e.path().stem().string();
        Blob ours, theirs;
        if (!oracle::readBlob(base + ".ours", ours) || !oracle::readBlob(base + ".result", theirs)) {
            std::printf("%s: no result\n", name.c_str());
            ++bad;
            continue;
        }
        ++total;
        auto word = [](const Blob& b, std::size_t a, std::size_t i) { return b.arrays[a].raw[i]; };
        bool same = true;
        std::string where;
        auto range = [&](std::size_t a, std::size_t from, std::size_t to) {
            for (std::size_t i = from; i < to; ++i) {
                if (word(ours, a, i) != word(theirs, a, i)) {
                    same = false;
                    if (where.empty()) {
                        char buf[96];
                        std::snprintf(buf, sizeof buf, "block %zu +0x%zx: ours %08x, acs.exe %08x", a, i * 4,
                                      word(ours, a, i), word(theirs, a, i));
                        where = buf;
                    }
                }
            }
        };
        if (name.rfind("set_", 0) == 0) range(0, 0x8 / 4, 0xe8 / 4);
        else if (name.rfind("sph_", 0) == 0) range(1, 0, 4);
        else if (name.rfind("scl_", 0) == 0) range(1, 0, 3);
        else if (name.rfind("tri_", 0) == 0) range(0, 0x8 / 4, 0x3c / 4);
        else if (name.rfind("xfm_", 0) == 0) range(0, 0, 3);
        else if (name.rfind("w2l_", 0) == 0 || name.rfind("w2n_", 0) == 0) range(1, 0, 3);
        else if (name.rfind("int_", 0) == 0) {
            const std::uint32_t a = word(ours, ours.arrays.size() - 1, 1) & 0xff;
            const std::uint32_t b = word(theirs, theirs.arrays.size() - 1, 1) & 0xff;
            if (a != b) {
                same = false;
                where = "intersect: ours " + std::to_string(a) + ", acs.exe " + std::to_string(b);
            }
        }
        if (!same) {
            ++bad;
            if (bad <= 10) std::printf("%s: %s\n", name.c_str(), where.c_str());
        }
    }
    std::printf("compared %d cases, %d differ\n", total, bad);
    return bad == 0 ? 0 : 1;
}

} // namespace

int main(int argc, char** argv) {
    if (argc >= 4 && std::strcmp(argv[1], "gen") == 0) return gen(argv[2], std::atoi(argv[3]));
    if (argc >= 3 && std::strcmp(argv[1], "cmp") == 0) return cmp(argv[2]);
    std::fprintf(stderr, "usage: frustum_oracle gen <dir> <n> | cmp <dir>\n");
    return 2;
}
