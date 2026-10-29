// Autoclutch (init 0x1402b87d0, step 0x1402b9590, onGearRequest 0x1402b9350)
// on synthetic drivetrain.ini text: the rpm window in 1st, neutral, the
// approach rate, a profile's sequence.

#include "check.h"
#include "physics/autoclutch.h"

using namespace oac;
using namespace oac::physics;

int main() {
    const auto ini = config::Ini::parse("[HEADER]\nVERSION=3\n[AUTOCLUTCH]\nUPSHIFT_PROFILE=UP\nDOWNSHIFT_PROFILE=NONE\n"
                                        "USE_ON_CHANGES=1\nMIN_RPM=2000\nMAX_RPM=3000\nFORCED_ON=0\n"
                                        "[UP]\nPOINT_0=10\nPOINT_1=40\nPOINT_2=100\n",
                                        "drivetrain.ini");
    Autoclutch a;
    a.init(&ini);
    CHECK(a.rpmMin == 2000.0f && a.rpmMax == 3000.0f && a.useAutoOnChange && !a.isForced);
    CHECK(a.upshiftProfile.getCount() == 4 && a.downshiftProfile.getCount() == 0);
    const double toRad = 1.0 / (0.15915494309189535 * 60.0);
    float clutch = -1.0f;
    // 1st gear (index 2) at 2500 rpm: half engaged at once (signal = target).
    a.step(0.003f, {2, 2500.0 * toRad, 0.0f, 1.0f}, clutch);
    CHECK(std::fabs(clutch - 0.5f) < 1e-4f);
    // Below MIN_RPM: released.
    a.step(0.003f, {2, 1000.0 * toRad, 0.0f, 1.0f}, clutch);
    CHECK(clutch == 0.0f);
    // Neutral, standing, gas above 0.2: engaged.
    a.step(0.003f, {1, 900.0 * toRad, 0.0f, 0.5f}, clutch);
    CHECK(clutch == 1.0f);
    // Above MAX_RPM in 4th: approaches 1 by dt · clutchSpeed per step.
    a.clutchValueSignal = 0.9f;
    a.step(0.003f, {5, 5000.0 * toRad, 100.0f, 1.0f}, clutch);
    CHECK(clutch == 0.003f + 0.9f);
    // An upshift request starts the profile; above 5 km/h it drives the clutch:
    // 1 at t = 0, 0 from 10 ms to 40 ms, back to 1 at 100 ms, then done.
    a.onGearRequest(true);
    CHECK(!a.clutchSequence.isDone);
    a.step(0.003f, {1, 5000.0 * toRad, 100.0f, 1.0f}, clutch);
    CHECK(clutch == 1.0f);
    for (int i = 0; i < 5; ++i) a.step(0.003f, {1, 5000.0 * toRad, 100.0f, 1.0f}, clutch);
    CHECK(clutch == 0.0f);
    for (int i = 0; i < 40; ++i) a.step(0.003f, {1, 5000.0 * toRad, 100.0f, 1.0f}, clutch);
    CHECK(a.clutchSequence.isDone);
    return CHECK_RESULT();
}
