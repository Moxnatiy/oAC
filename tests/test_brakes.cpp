// BrakeSystem (docs/functions/ksPhysicsAC.md, "BrakeSystem") on synthetic
// brakes.ini / setup.ini text: loadINI's keys and defaults, the bias limits,
// the torques step hands to the four tyres (BrakeSystem::torques).

#include "check.h"
#include "physics/brakes.h"

using namespace oac;
using namespace oac::physics;

int main() {
    const auto brakes = ks::INIReader::fromText("[DATA]\nMAX_TORQUE=2400\nFRONT_SHARE=0.72\nHANDBRAKE_TORQUE=1600\n"
                                           "COCKPIT_ADJUSTABLE=0\nADJUST_STEP=0.5\n");
    {
        BrakeSystem b(brakes, nullptr);
        CHECK(b.brakePower == 2400.0f);
        CHECK(b.frontBias == 0.72f);
        CHECK(b.handBrakeTorque == 1600.0f);
        CHECK(!b.hasCockpitBias);
        CHECK(b.biasStep == 0.5f * 0.01f);
        CHECK(b.electronicOverride == 0.0f); // init clears the ctor's 1.0
        CHECK(b.limitDown == 0.0f && b.limitUp == 1.0f);
        CHECK(b.ebbMode == EBBMode::Disabled);
        CHECK(b.getFrontBias() == 0.72f);
    }

    // [EBB]: the multiplier is at least 1.1.
    {
        const auto ebb = ks::INIReader::fromText("[DATA]\nMAX_TORQUE=1000\n[EBB]\nFRONT_SHARE_MULTIPLIER=1.05\n");
        BrakeSystem b(ebb, nullptr);
        CHECK(b.ebbMode == EBBMode::Internal);
        CHECK(b.ebbFrontMultiplier == 1.1f);
        const auto ebb2 = ks::INIReader::fromText("[DATA]\nMAX_TORQUE=1000\n[EBB]\nFRONT_SHARE_MULTIPLIER=1.3\n");
        CHECK(BrakeSystem(ebb2, nullptr).ebbFrontMultiplier == 1.3f);
    }

    // setup.ini [FRONT_BIAS] MIN/MAX in percent.
    {
        const auto setup = ks::INIReader::fromText("[FRONT_BIAS]\nMIN=55\nMAX=80\n");
        BrakeSystem b(brakes, &setup);
        CHECK(b.limitDown == 55.0f * 0.01f);
        CHECK(b.limitUp == 80.0f * 0.01f);
    }

    // The torques: (brakePower · mult) · max(brake, electronicOverride), split
    // by the bias; the rear less rearCorrectionTorque, never negative.
    {
        BrakeSystem b(brakes, nullptr);
        const float loads[4] = {2110, 2110, 2920, 2920};
        BrakeTorques t = b.torques(loads, {1.0f, 0.0f, 0.0f});
        CHECK(t.front == 2400.0f * 1.0f * 1.0f * 0.72f);
        CHECK(t.rear == (1.0f - 0.72f) * 2400.0f);
        CHECK(t.handBrake == 0.0f);
        t = b.torques(loads, {0.0f, 1.0f, 0.0f});
        CHECK(t.front == 0.0f && t.rear == 0.0f && t.handBrake == 1600.0f);
        b.electronicOverride = 0.5f; // ABS-style floor on the input
        t = b.torques(loads, {0.2f, 0.0f, 0.0f});
        CHECK(t.front == 2400.0f * 0.5f * 0.72f);
        b.rearCorrectionTorque = 5000.0f;
        CHECK(b.torques(loads, {1.0f, 0.0f, 0.0f}).rear == 0.0f);
        // The bias is clamped to the setup's limits.
        b.limitUp = 0.6f;
        CHECK(b.torques(loads, {1.0f, 0.0f, 0.0f}).front == 2400.0f * 0.6f);
    }

    // EBB: the front's share of the load × the multiplier above 10 km/h,
    // frontBias below.
    {
        const auto ebb = ks::INIReader::fromText("[DATA]\nMAX_TORQUE=1000\nFRONT_SHARE=0.6\n[EBB]\nFRONT_SHARE_MULTIPLIER=1.2\n");
        BrakeSystem b(ebb, nullptr);
        const float loads[4] = {1000, 1000, 1500, 1500};
        b.torques(loads, {1.0f, 0.0f, 20.0f});
        CHECK(b.ebbInstant == (2000.0f / 5000.0f) * 1.2f);
        b.torques(loads, {1.0f, 0.0f, 2.0f});
        CHECK(b.ebbInstant == 0.6f);
    }

    return CHECK_RESULT();
}
