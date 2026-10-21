// ode_inverse — which extra force and torque on the car body, applied before
// one dWorldStep, turn our step into the original's.
//
//   ode_inverse <op-3 world case> dvx dvy dvz dwx dwy dwz
//
// The case is a world right before dWorldStep (rest_probe --world-case); its
// first body is the car body. dv is the original's world velocity minus ours
// after the step, dw its local angular velocity minus ours (the physics page:
// `velocity`, `localAngularVel`). The step is rebuilt in our ODE — which the
// oracle showed to compute acs.exe's bits — and, being linear in the applied
// forces for a joints-only island, probed column by column: the response of
// (v, w_local) to 1 N / 1 N·m on each axis of the body's facc / tacc. The
// 6×6 system is then solved for the force and torque that explain dv, dw.
// The answer is a wrench, not a cause: it says how big and where.

#include "oracle_case.h"

#include <ode/ode.h>

#include "config.h"
#include "objects.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>

using namespace oac::oracle;

namespace {

using Vec6 = std::array<double, 6>;

// Op 3's world rebuilt in our ODE (as ode_oracle.exe does in acs.exe's),
// with `extra` added to body 0's facc (0..2) and tacc (3..5); one step.
Vec6 stepWith(Blob& in, const Vec6& extra) {
    const float* wp = in.arrays.at(0).f();
    dWorldID world = dWorldCreate();
    dWorldSetGravity(world, wp[0], wp[1], wp[2]);
    dWorldSetERP(world, wp[3]);
    dWorldSetCFM(world, wp[4]);
    const int nb = in.arrays.at(1).i()[0], nj = in.arrays.at(1).i()[1];
    std::vector<dBodyID> bodies;
    std::size_t k = 2;
    for (int i = 0; i < nb; ++i) {
        dBodyID b = dBodyCreate(world);
        applyPatch(b, in.arrays.at(k++));
        bodies.push_back(b);
    }
    for (int i = 0; i < nj; ++i) {
        const std::int32_t* head = in.arrays.at(k++).i();
        dJointID j = head[0] == dJointTypeDBall ? dJointCreateDBall(world, nullptr) : dJointCreateFixed(world, nullptr);
        dJointAttach(j, head[1] < 0 ? nullptr : bodies[head[1]], head[2] < 0 ? nullptr : bodies[head[2]]);
        applyPatch(j, in.arrays.at(k++));
    }
    dxBody* b = bodies[0];
    for (int a = 0; a < 3; ++a) {
        b->facc[a] += static_cast<float>(extra[a]);
        b->tacc[a] += static_cast<float>(extra[3 + a]);
    }
    dWorldStep(world, wp[5]);
    const dReal* v = dBodyGetLinearVel(b);
    const dReal* w = dBodyGetAngularVel(b);
    dVector3 wl;
    dBodyVectorFromWorld(b, w[0], w[1], w[2], wl);
    Vec6 out{v[0], v[1], v[2], wl[0], wl[1], wl[2]};
    dWorldDestroy(world);
    return out;
}

// Gaussian elimination with partial pivoting.
bool solve(std::array<Vec6, 6> a, Vec6 b, Vec6& x) {
    for (int c = 0; c < 6; ++c) {
        int p = c;
        for (int r = c + 1; r < 6; ++r)
            if (std::fabs(a[r][c]) > std::fabs(a[p][c])) p = r;
        if (std::fabs(a[p][c]) < 1e-30) return false;
        std::swap(a[p], a[c]);
        std::swap(b[p], b[c]);
        for (int r = c + 1; r < 6; ++r) {
            const double f = a[r][c] / a[c][c];
            for (int k = c; k < 6; ++k) a[r][k] -= f * a[c][k];
            b[r] -= f * b[c];
        }
    }
    for (int r = 5; r >= 0; --r) {
        double s = b[r];
        for (int k = r + 1; k < 6; ++k) s -= a[r][k] * x[k];
        x[r] = s / a[r][r];
    }
    return true;
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 8) {
        std::fprintf(stderr, "usage: ode_inverse <op-3 world case> dvx dvy dvz dwx dwy dwz\n");
        return 2;
    }
    Blob in;
    if (!readBlob(argv[1], in) || in.op != kOpWorldStep) {
        std::fprintf(stderr, "cannot read an op-3 case from %s\n", argv[1]);
        return 1;
    }
    Vec6 d;
    for (int i = 0; i < 6; ++i) d[i] = std::atof(argv[2 + i]);
    dInitODE2(0);
    const Vec6 base = stepWith(in, {});
    // Columns: the response to 1 N / 1 N·m (large against rounding; the step
    // is linear in them).
    std::array<Vec6, 6> J{}; // J[row][col]
    const char* names[6] = {"Fx", "Fy", "Fz", "Tx", "Ty", "Tz"};
    for (int c = 0; c < 6; ++c) {
        Vec6 e{};
        e[c] = 1.0;
        const Vec6 r = stepWith(in, e);
        for (int row = 0; row < 6; ++row) J[row][c] = r[row] - base[row];
    }
    std::printf("response of (v world, w local) after one step to 1 N / 1 N*m on the body:\n");
    for (int c = 0; c < 6; ++c)
        std::printf("  %s: % .4e % .4e % .4e | % .4e % .4e % .4e\n", names[c], J[0][c], J[1][c], J[2][c], J[3][c], J[4][c], J[5][c]);
    Vec6 x{};
    if (!solve(J, d, x)) {
        std::fprintf(stderr, "singular response\n");
        return 1;
    }
    std::printf("the extra wrench on the body that explains the difference (world axes):\n");
    std::printf("  force  (% .4e, % .4e, % .4e) N\n  torque (% .4e, % .4e, % .4e) N*m\n", x[0], x[1], x[2], x[3], x[4], x[5]);
    // The same in the body's frame.
    dWorldID w = nullptr;
    (void)w;
    const Array& body = in.arrays.at(2);
    // body patch: range 1 (0x48..0x160) holds R at 0xd0: words 3 + 2 + (0xd0-0x48)/4.
    float R[12];
    std::memcpy(R, body.raw.data() + 3 + 2 + (0xd0 - 0x48) / 4, sizeof R);
    auto toLocal = [&R](double a, double b, double c, double out[3]) {
        for (int i = 0; i < 3; ++i) out[i] = R[0 * 4 + i] * a + R[1 * 4 + i] * b + R[2 * 4 + i] * c;
    };
    double fl[3], tl[3];
    toLocal(x[0], x[1], x[2], fl);
    toLocal(x[3], x[4], x[5], tl);
    std::printf("in the body's frame:\n  force  (% .4e, % .4e, % .4e) N\n  torque (% .4e, % .4e, % .4e) N*m\n", fl[0], fl[1], fl[2],
                tl[0], tl[1], tl[2]);
    dCloseODE();
    return 0;
}
