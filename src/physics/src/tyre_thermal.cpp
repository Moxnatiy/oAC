#include "physics/tyre_thermal.h"

#include <cstdio>
#include <cstdlib>

namespace oac::physics {

namespace {
// 26.0f (0x41d00000 / 0x1404dd5e8): the temperature the model uses without a car.
constexpr float kNoCarTemperature = 26.0f;
} // namespace

float TyreThermalModel::ambient() const {
    // car->ksPhysics->ambientTemperature (PhysicsEngine +0x100), or 26 without a car.
    return physics_ ? physics_->ambientTemperature : kNoCarTemperature;
}

void TyreThermalModel::init(int elementCount, int stripeCount, const PhysicsEngine* physics, const float* carSpeed) {
    // TyreThermalModel::init (0x1402ae170): car, elements, stripes, phase 0;
    // coreTemp = ambient (26 without a car); isActive = true; buildTyre.
    physics_ = physics;
    carSpeed_ = carSpeed;
    elements = elementCount;
    stripes = stripeCount;
    phase = 0.0;
    coreTemp = ambient();
    isActive = true;
    buildTyre();
}

TyreThermalPatch& TyreThermalModel::getPatchAt(int stripe, int element) {
    return const_cast<TyreThermalPatch&>(static_cast<const TyreThermalModel*>(this)->getPatchAt(stripe, element));
}

const TyreThermalPatch& TyreThermalModel::getPatchAt(int stripe, int element) const {
    // TyreThermalModel::getPatchAt (0x1402adfb0): patches[elements · stripe +
    // element]; out of range the original prints "ERROR, CANNOT FIND PATCH AT:"
    // and calls ksGenerateCrash.
    if (stripe < 0 || stripes <= stripe || element < 0 || elements <= element) {
        std::printf("Kunos Simulazioni: CRITICAL ERROR\nERROR, CANNOT FIND PATCH AT:%d %d\n", stripe, element);
        std::abort();
    }
    return patches[static_cast<std::size_t>(elements * stripe + element)];
}

void TyreThermalModel::buildTyre() {
    // TyreThermalModel::buildTyre (0x1402ad300): resize to elements · stripes;
    // for every stripe, every element: its indices, T = ambient (26 without a
    // car), and two-way connections — to the patch of the stripe before, to
    // the element before, and the last element to element 0 (the ring). The
    // order of `connections` is the order step visits them.
    patches.resize(static_cast<std::size_t>(elements * stripes));
    auto link = [this](int a, int b) {
        patches[static_cast<std::size_t>(a)].connections.push_back(b);
        patches[static_cast<std::size_t>(b)].connections.push_back(a);
    };
    for (int s = 0; s < stripes; ++s) {
        for (int e = 0; e < elements; ++e) {
            const int i = elements * s + e;
            TyreThermalPatch& p = patches[static_cast<std::size_t>(i)];
            p.elementIndex = e;
            p.stripeIndex = s;
            p.T = ambient();
            if (0 < s) link(i, elements * (s - 1) + e);
            if (0 < e) link(i, elements * s + (e - 1));
            if (e == elements - 1) link(i, elements * s);
        }
    }
}

void TyreThermalModel::reset() {
    // TyreThermalModel::reset (0x1402ae1c0): coreTemp = ambient (26 without a
    // car), every patch's T = coreTemp, phase = 0. inputT and coreTInput are
    // left as they are.
    coreTemp = ambient();
    for (TyreThermalPatch& p : patches) p.T = coreTemp;
    phase = 0.0;
}

void TyreThermalModel::setTemperature(float t) {
    // TyreThermalModel::setTemperature (0x1402ae310): coreTemp and every patch.
    coreTemp = t;
    for (TyreThermalPatch& p : patches) p.T = t;
}

int TyreThermalModel::contactElement() const {
    // addThermalInput / getCurrentCPTemp: phase · 0.15915494309644432
    // (0x1404fd7b8, double) · (double)elements, converted to unsigned 64 bits
    // the way MSVC does (values ≥ 2^63 (0x1404fd7c8) are taken down by 2^63
    // and get the top bit back), then the unsigned remainder by elements.
    constexpr double k2p63 = 9223372036854775808.0;
    double v = phase * 0.15915494309644432 * static_cast<double>(elements);
    std::uint64_t top = 0;
    if (k2p63 <= v) {
        v = v - k2p63;
        if (v < k2p63) top = 0x8000000000000000ull;
    }
    const std::uint64_t u = static_cast<std::uint64_t>(static_cast<std::int64_t>(v)) + top;
    return static_cast<int>(u % static_cast<std::uint64_t>(static_cast<std::int64_t>(elements)));
}

namespace {
// The camber clamp of addThermalInput and getCurrentCPTemp: x = camber ·
// camberSpreadK; above 1 → 1, otherwise not ≥ −1 (NaN too) → −1
// (0x1404abb9c), otherwise x.
float spreadClamp(float x) {
    if (x > 1.0f) return 1.0f;
    if (!(x >= -1.0f)) return -1.0f;
    return x;
}
} // namespace

void TyreThermalModel::addThermalInput(float camberRAD, float pressureRatio, float input) {
    // TyreThermalModel::addThermalInput (0x1402ad090). The heat goes to the
    // element under the contact patch in each of the three stripes:
    //   h = input + roadTemperature (PhysicsEngine +0x104; 26 without a car)
    //   c = clamp(camber · camberSpreadK, −1, 1)
    //   w = pressureRatio · −0.5f (0x1404ae808) + 1
    //   r = pressureRatio · 0.1f (0x1414196e0), q = r · 0.5f (0x1414196ec)
    //   inner  += ((c + 1) − q) · w · h
    //   middle += (r + 1) · w · h
    //   outer  += ((1 − c) − q) · w · h
    // (each product left to right, as the instructions do it).
    const float h = input + (physics_ ? physics_->roadTemperature : kNoCarTemperature);
    const float c = spreadClamp(camberRAD * camberSpreadK);
    const float a = c + 1.0f;
    const float w = pressureRatio * -0.5f + 1.0f;
    const float r = pressureRatio * 0.1f;
    const float q = r * 0.5f;
    const int e = contactElement();
    TyreThermalPatch& p0 = getPatchAt(0, e);
    p0.inputT = (a - q) * w * h + p0.inputT;
    TyreThermalPatch& p1 = getPatchAt(1, e);
    p1.inputT = (r + 1.0f) * w * h + p1.inputT;
    TyreThermalPatch& p2 = getPatchAt(2, e);
    p2.inputT = ((1.0f - c) - q) * w * h + p2.inputT;
}

float TyreThermalModel::getCurrentCPTemp(float camberRAD) const {
    // TyreThermalModel::getCurrentCPTemp (0x1402adbe0): the contact element's
    // three stripes weighed by the camber, ((c + 1) · inner + middle +
    // (1 − c) · outer) · 0.33333334f (0x1404afeb4).
    const float c = spreadClamp(camberRAD * camberSpreadK);
    const int e = contactElement();
    const float inner = (c + 1.0f) * getPatchAt(0, e).T;
    const float outer = (1.0f - c) * getPatchAt(2, e).T;
    return ((inner + getPatchAt(1, e).T) + outer) * 0.33333334f;
}

float TyreThermalModel::getPracticalTemp(float camberRAD) const {
    // TyreThermalModel::getPracticalTemp (0x1402ae140): (cp − core) · 0.25f + core.
    return (getCurrentCPTemp(camberRAD) - coreTemp) * 0.25f + coreTemp;
}

void TyreThermalModel::getIMO(float out[3]) const {
    // TyreThermalModel::getIMO (0x1402addb0): per stripe (3, an immediate),
    // the sum of 12 elements (an immediate, not `elements`) in order, times
    // 0.083333336f (0x3daaaaab).
    for (int s = 0; s < 3; ++s) {
        float sum = 0.0f;
        for (int e = 0; e < 12; ++e) sum = getPatchAt(s, e).T + sum;
        out[s] = sum * 0.083333336f;
    }
}

void TyreThermalModel::step(float dt, float angularSpeed, float camberRAD) {
    // TyreThermalModel::step (0x1402ae340).
    // A NaN angular speed is printed, not handled (_fdtest > 0).
    if (angularSpeed != angularSpeed) std::printf("TyreThermalModel::step: angularSpeed is NaN\n");
    // The rotation: phase += (double)(dt · angularSpeed), wrapped into
    // [0, 100000] (0x1404fd7c0) — not 2π; the element index divides by 2π.
    phase = static_cast<double>(dt * angularSpeed) + phase;
    if (phase > 100000.0) phase = phase - 100000.0;
    if (!(phase >= 0.0)) phase = phase + 100000.0;
    // The core input, floored at the ambient temperature (26 without a car),
    // pulls the core: core += (in − core) · (dt · internalCoreTransfer); the
    // input is then cleared.
    if (physics_) {
        const float amb = physics_->ambientTemperature;
        coreTInput = amb > coreTInput ? amb : coreTInput;
    } else {
        coreTInput = kNoCarTemperature < coreTInput ? coreTInput : kNoCarTemperature;
    }
    const float in = coreTInput;
    coreTInput = 0.0f;
    coreTemp = (in - coreTemp) * (dt * patchData.internalCoreTransfer) + coreTemp;

    const float patchK = dt * patchData.patchTransfer;
    if (physics_) {
        // With a car: the cooling rate grows with the speed,
        // ((speed² · coolFactorGain + 1) · surfaceTransfer) · dt; the ambient
        // temperature is read again for every patch.
        const float speed = *carSpeed_;
        const float coolK = ((speed * speed * patchData.coolFactorGain + 1.0f) * patchData.surfaceTransfer) * dt;
        const float coreK = dt * patchData.patchCoreTransfer;
        for (TyreThermalPatch& p : patches) {
            const float amb = physics_->ambientTemperature;
            if (p.inputT > amb) p.T = (p.inputT - p.T) * (dt * patchData.surfaceTransfer) + p.T;
            else p.T = (amb - p.T) * coolK + p.T;
            p.inputT = 0.0f;
            for (int c : p.connections) p.T = p.T + (patches[static_cast<std::size_t>(c)].T - p.T) * patchK;
            p.T = (coreTemp - p.T) * coreK + p.T;
            coreTemp = (p.T - coreTemp) * coreK + coreTemp;
        }
    } else {
        // Without a car: 26 for the ambient and 300.0f (0x1404afee0) in place
        // of the speed² term.
        for (TyreThermalPatch& p : patches) {
            if (p.inputT > kNoCarTemperature) {
                p.T = (p.inputT - p.T) * (dt * patchData.surfaceTransfer) + p.T;
            } else {
                const float coolK = (patchData.coolFactorGain * 300.0f + 1.0f) * patchData.surfaceTransfer * dt;
                p.T = coolK * (kNoCarTemperature - p.T) + p.T;
            }
            p.inputT = 0.0f;
            for (int c : p.connections) p.T = p.T + (patches[static_cast<std::size_t>(c)].T - p.T) * patchK;
            p.T = (coreTemp - p.T) * (dt * patchData.patchCoreTransfer) + p.T;
            coreTemp = (p.T - coreTemp) * (dt * patchData.patchCoreTransfer) + coreTemp;
        }
    }
    // The grip factor: practicalTemp = (cp − core) · 0.25f (0x1404ada50) +
    // core, thermalMultD = performanceCurve(practicalTemp) — when active and
    // the curve has points.
    if (isActive && performanceCurve.getCount() > 0) {
        practicalTemp = (getCurrentCPTemp(camberRAD) - coreTemp) * 0.25f + coreTemp;
        thermalMultD = performanceCurve.getValue(practicalTemp);
    }
}

} // namespace oac::physics
