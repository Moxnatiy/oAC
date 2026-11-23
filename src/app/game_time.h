#pragma once

// GameTime (acs.pdb 0x38; docs/functions/acs.md, "The clock"): the frame
// clock Game::onIdle updates first in every frame; its deltaT is the `dt`
// of the tree's update (and of the render/HUD passes).

namespace oac::app {

struct GameTime {
    double now = 0.0;          // 0x8: ksGetTime ms of the last update
    float deltaT = 0.0f;       // 0x10
    float smoothDeltaT = 0.0f; // 0x14
    float fps = 0.0f;          // 0x18
    bool useStabilizer = false; // 0x1c (ctor false; who sets it, not read)
    double cappedFPS = 0.0;    // 0x20: Game's ctor, video.ini [VIDEO] FPS_CAP_MS
    double startTime = 0.0;    // 0x28: ksGetTime at the ctor (Game's ctor again)
    bool isUsingHRT = true;    // 0x30

    // GameTime::update (0x14044c250), with `nowMs` standing for ksGetTime():
    // the first call (now == 0) only sets now. Else (ksTimeSyncAndCheck's
    // low-res timer warning not ported): with a cap, ksGetTime is polled
    // until (t − now) ≥ cappedFPS (`waitUntil` does it; null: no wait);
    // d = max(t − now, 0); deltaT = (float)(d · 0.001 (0x1404abb00)), then
    // min(deltaT, 0.2 (0x1404ada48)) (COMISS/JA); smoothDeltaT = deltaT ·
    // 0.01 + smoothDeltaT · 0.99 (0x1404ae7d8, 0x1404e0fcc); with the
    // stabilizer deltaT = smoothDeltaT; smoothDeltaT = smoothDeltaT · 0.9 +
    // deltaT · 0.1 (0x1404ae7e8, 0x1414196e0); now = t; fps = 1 when
    // smoothDeltaT is 0, else 1 / smoothDeltaT.
    template <class Clock> void update(Clock ksGetTime) {
        if (now == 0.0) {
            now = ksGetTime();
            return;
        }
        double t = ksGetTime();
        if (cappedFPS != 0.0) {
            while (t - now < cappedFPS) t = ksGetTime();
        }
        double d = t - now;
        if (d < 0.0) d = 0.0;
        const float raw = static_cast<float>(d * 0.001);
        float dt = 0.200000003f;
        if (!(raw > dt)) dt = raw;
        deltaT = dt;
        smoothDeltaT = dt * 0.00999999978f + smoothDeltaT * 0.99000001f;
        if (useStabilizer) deltaT = smoothDeltaT;
        smoothDeltaT = smoothDeltaT * 0.899999976f + deltaT * 0.100000001f;
        now = t;
        fps = smoothDeltaT == 0.0f ? 1.0f : 1.0f / smoothDeltaT;
    }
};

} // namespace oac::app
