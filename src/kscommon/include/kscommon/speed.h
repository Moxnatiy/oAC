#pragma once

// Speed (ksCommon, Speed.obj; acs.pdb 0x4) — a speed held in m/s
// (docs/functions/ksCommon.md "Speed").

namespace oac::ks {

class Speed {
public:
    // Speed::Speed() (0x140239960): value 0.
    Speed() = default;
    // Speed::Speed(float) (0x140239990, folded with fromMS): value = v.
    explicit Speed(float v) : value(v) {}

    // fromKMH(kmh) (0x140239970): kmh · 0.277777791f (0x3e8e38e4 at
    // 0x1404efa18).
    static Speed fromKMH(float kmh) { return Speed(kmh * 0.277777791f); }
    // fromMPH(mph) (0x140239980): mph · 0.44703999f (0x3ee4e26d at
    // 0x1404efa1c).
    static Speed fromMPH(float mph) { return Speed(mph * 0.44703999f); }
    // fromMS(ms) (0x140239990): value = ms.
    static Speed fromMS(float ms) { return Speed(ms); }

    // kmh() (0x140058f50, inlined into the users' objects): value ·
    // 3.5999999f (0x40666666 at 0x1404acd78).
    float kmh() const { return value * 3.5999999f; }
    // ms(): value (the users read the field).
    float ms() const { return value; }
    // operator*(f) (0x140262e50): Speed(f · value).
    Speed operator*(float f) const { return Speed(f * value); }

    // useMPH (static bool, acs.pdb): the display unit; who sets it is not
    // read (the HUD's units, phase 3).
    static inline bool useMPH = false;

    float value = 0.0f; // 0x0
};

} // namespace oac::ks
