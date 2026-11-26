#include "kscommon/ks_timer.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <thread>

namespace oac::ks {

bool isUsingQPT = true; // 0x14151d140: 1 in .data

namespace {
std::int64_t startTime = 0;  // 0x14155a590
std::int64_t frequency = 0;  // 0x14155a598
std::uint32_t startGTC = 0;  // 0x14155a5a4: not read by anything ported
std::uint32_t startTGT = 0;  // 0x14155a5a8

// The platform's stand-ins for QueryPerformanceCounter /
// QueryPerformanceFrequency / timeGetTime / GetTickCount.
std::int64_t counter() { return std::chrono::steady_clock::now().time_since_epoch().count(); }
std::int64_t counterFrequency() {
    using P = std::chrono::steady_clock::period;
    return static_cast<std::int64_t>(P::den / P::num);
}
std::uint32_t timeGetTime() {
    using namespace std::chrono;
    return static_cast<std::uint32_t>(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

// (double)(counter − startTime) · 1000.0 / (double)frequency — CVTSI2SD of
// the 64-bit difference, MULSD, DIVSD.
double qptTime() { return static_cast<double>(counter() - startTime) * 1000.0 / static_cast<double>(frequency); }
} // namespace

void ksInitTimer() {
    frequency = counterFrequency();
    std::printf("QueryPerformanceFrequency: %f\n", static_cast<double>(frequency) * 0.001);
    startTime = counter();
    startGTC = timeGetTime();
    startTGT = timeGetTime();
}

void ksShutdownTimer() {}

double ksGetQPTTime() { return qptTime(); }

double ksGetSystemTime() { return static_cast<double>(timeGetTime()); }

double ksGetTime() {
    if (isUsingQPT) return qptTime();
    // The 32-bit difference converted as unsigned (MOV EAX; CVTSI2SD RAX).
    return static_cast<double>(timeGetTime() - startTGT);
}

void ksSleep(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

bool ksTimeSyncAndCheck() {
    if (isUsingQPT) {
        // timeGetTime first, then the counter (the instructions' order).
        const std::uint32_t tgt = timeGetTime() - startTGT;
        const double d = static_cast<double>(tgt) - qptTime();
        // COMISD + SETC (0x140238b9a): below 500, or unordered (a NaN).
        isUsingQPT = !(std::fabs(d) >= 500.0);
    }
    return isUsingQPT;
}

void ksTimerForceTGT(bool force) { isUsingQPT = !force; }

} // namespace oac::ks
