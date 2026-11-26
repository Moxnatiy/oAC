#pragma once

// ksTimer.obj (ksCommon): the engine's clocks (docs/functions/ksCommon.md
// "Time"). The original reads QueryPerformanceCounter / timeGetTime /
// GetTickCount; ours reads std::chrono::steady_clock for all three (the
// counter in its own ticks, the two millisecond clocks truncated to 32
// bits as the Win32 ones are) — the arithmetic on them is the original's.

#include <cstdint>

namespace oac::ks {

// ksInitTimer (0x140238aa0): timeBeginPeriod(1); frequency; prints
// "QueryPerformanceFrequency: %f\n" with (double)frequency · 0.001
// (0x1404abb00) — the counter's kHz; startTime = the counter, startGTC =
// GetTickCount, startTGT = timeGetTime. Game::Game calls it.
void ksInitTimer();
// ksShutdownTimer (0x140238b10): timeEndPeriod(1) (nothing on ours).
void ksShutdownTimer();
// ksGetQPTTime (0x1402389d0): (double)(counter − startTime) · 1000.0
// (0x408f400000000000) / (double)frequency — ms since ksInitTimer.
double ksGetQPTTime();
// ksGetSystemTime (0x140238a10): (double)timeGetTime() — absolute ms.
double ksGetSystemTime();
// ksGetTime (0x140238a30): isUsingQPT → ksGetQPTTime's expression; else
// (double)(uint32)(timeGetTime() − startTGT).
double ksGetTime();
// ksSleep(ms) (0x140238b20): Sleep(ms).
void ksSleep(int ms);
// ksTimeSyncAndCheck (0x140238b30): with isUsingQPT, the two clocks'
// difference — (double)(uint32)(timeGetTime() − startTGT) minus the QPT
// time — in absolute value (ANDPD with 0x7fff…) below 500.0
// (0x407f400000000000) keeps isUsingQPT, else clears it for good.
// Returns isUsingQPT. Callers: not established (rule 18: not-ported.md).
bool ksTimeSyncAndCheck();
// ksTimerForceTGT(force) (0x140238bc0): isUsingQPT = !force.
void ksTimerForceTGT(bool force);

// The globals (acs.pdb): isUsingQPT (0x14151d140, initialised 1),
// startTime (0x14155a590), frequency (0x14155a598), startGTC
// (0x14155a5a4), startTGT (0x14155a5a8).
extern bool isUsingQPT;

} // namespace oac::ks
