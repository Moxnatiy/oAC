// Which single input of SCTM::solve, moved by up to ±400 ulps, gives the
// original's ndSlip (page wheelSlip) bit for bit. With --scan: for each
// input, the relative change within ±5 % (20 001 steps) whose ndSlip comes
// closest to the target — which input is off, and by how much.
#include "physics/tyre.h"
#include "oracle_case.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
using namespace oac;
float nudge(float x, int k) { std::int32_t i; std::memcpy(&i, &x, 4); i += (x < 0 ? -k : k); float y; std::memcpy(&y, &i, 4); return y; }
int main(int argc, char** argv) {
    if (argc != 3 && argc != 4) { std::fprintf(stderr, "usage: sctm_search <op-7 case> <target ndSlip> [--scan]\n"); return 2; }
    oracle::Blob b; oracle::readBlob(argv[1], b); const float target = std::strtof(argv[2], nullptr);
    physics::SCTM s; const float* h = b.arrays[0].f();
    s.lsMultY=h[0]; s.lsExpY=h[1]; s.lsMultX=h[2]; s.lsExpX=h[3]; s.Fz0=h[4]; s.maxSlip0=h[5]; s.maxSlip1=h[6]; s.asy=h[7];
    s.falloffSpeed=h[8]; s.speedSensitivity=h[9]; s.camberGain=h[10]; s.dcamber0=h[11]; s.dcamber1=h[12]; s.cfXmult=h[13];
    s.pressureCfGain=b.arrays[1].f()[0]; s.brakeDXMod=b.arrays[1].f()[1]; s.dCamberBlend=b.arrays[2].f()[0]; s.combinedFactor=b.arrays[2].f()[1];
    physics::SCTM::Input in{}; float w[12]; std::memcpy(w, b.arrays[10].raw.data(), 44);
    in.load=w[0]; in.slipAngleRAD=w[1]; in.slipRatio=w[2]; in.camberRAD=w[3]; in.speed=w[4]; in.u=w[5]; std::memcpy(&in.tyreIndex,&w[6],4);
    in.cpLength=w[7]; in.grain=w[8]; in.blister=w[9]; in.pressureRatio=w[10]; in.useSimpleModel=false;
    std::printf("ours ndSlip %.9g target %.9g (Fx %.9g Fy %.9g)\n", s.solve(in).ndSlip, target, s.solve(in).Fx, s.solve(in).Fy);
    const char* names[] = {"load","slipAngle","slipRatio","camber","speed","u","cpLength","pressureRatio"};
    float* f[] = {&in.load,&in.slipAngleRAD,&in.slipRatio,&in.camberRAD,&in.speed,&in.u,&in.cpLength,&in.pressureRatio};
    if (argc == 4 && std::string(argv[3]) == "--scan") {
        for (int v = 0; v < 8; ++v) {
            const float keep = *f[v];
            double bestErr = 1e30, bestRel = 0.0;
            float bestVal = keep, bestNd = 0.0f;
            for (int k = -10000; k <= 10000; ++k) {
                const double rel = k * 5e-6;
                *f[v] = static_cast<float>(keep * (1.0 + rel));
                const float nd = s.solve(in).ndSlip;
                const double err = std::fabs(static_cast<double>(nd) - target);
                if (err < bestErr) { bestErr = err; bestRel = rel; bestVal = *f[v]; bestNd = nd; }
            }
            *f[v] = bestVal;
            const auto o = s.solve(in);
            *f[v] = keep;
            std::printf("  %-13s %.9g -> %.9g (%+.4f %%): ndSlip %.9g, off %.3g, Fx %.9g Fy %.9g\n", names[v], keep, bestVal, bestRel * 100.0,
                        bestNd, bestErr, o.Fx, o.Fy);
        }
        return 0;
    }
    for (int v = 0; v < 8; ++v) { const float keep = *f[v]; int hits = 0, lo = 0, hi = 0;
        for (int k = -400; k <= 400; ++k) { *f[v] = nudge(keep, k); if (s.solve(in).ndSlip == target) { if (!hits++) lo = k; hi = k; } }
        *f[v] = keep; if (hits) std::printf("  %-13s %d hits, ulps %d..%d\n", names[v], hits, lo, hi); }
}
