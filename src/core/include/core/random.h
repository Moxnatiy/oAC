#pragma once

// The original's random numbers: MSVCR120's rand/srand and ksCommon's ksRand.
// rand's state is per thread in the CRT: the main thread is seeded by
// Sim::Sim (srand(ksGetSystemTime()), docs/functions/acs.md) and the physics
// thread by PhysicsDriveThread::run (the same, once) — so a session needs
// two of these. Tests seed them with fixed values; the original's seeds are
// the clock (not reproducible, not measured).

#include <cstdint>

namespace oac::core {

// MSVCR120 rand (Wine's builtin msvcr120, the bottle's reference CRT):
// seed = seed · 214013 + 2531011, rand = (seed >> 16) & 0x7fff; a new
// thread's seed is 1. Not yet checked against the bottle's DLL by
// tools/crt_probe — not measured.
class CrtRandom {
public:
    void srand(std::uint32_t seed) { seed_ = seed; }
    int rand() {
        seed_ = seed_ * 214013u + 2531011u;
        return static_cast<int>((seed_ >> 16) & 0x7fffu);
    }
    std::uint32_t seed() const { return seed_; }

private:
    std::uint32_t seed_ = 1;
};

// ksRand() (acs.exe 0x1400337c0): (float)rand() · 3.0518509e-5f (0x1404a6860).
inline float ksRand(CrtRandom& r) { return static_cast<float>(r.rand()) * 3.0518509e-5f; }

// ksRand(min, max) (0x140033770): ((float)rand() · 3.0518509e-5f) · (max − min)
// + min — the grouping of 0x14003378a..0x1400337a6.
inline float ksRand(CrtRandom& r, float min, float max) {
    const float range = max - min;
    return static_cast<float>(r.rand()) * 3.0518509e-5f * range + min;
}

} // namespace oac::core
