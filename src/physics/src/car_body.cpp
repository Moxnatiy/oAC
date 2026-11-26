#include "physics/car_body.h"

#include <cstdio>

namespace oac::physics {
CarBodyMass initBodyMass(const ks::INIReader& carIni, RigidBody& body) {
    CarBodyMass m;
    m.mass = carIni.getFloat("BASIC", "TOTALMASS");
    m.explicitSection = carIni.hasSection("EXPLICIT_INERTIA");
    if (m.explicitSection) {
        m.explicitInertia = carIni.getFloat3("EXPLICIT_INERTIA", "INERTIA");
        body.setMassExplicitInertia(m.mass, m.explicitInertia.x, m.explicitInertia.y, m.explicitInertia.z);
    } else {
        m.bodyInertia = carIni.getFloat3("BASIC", "INERTIA");
        body.setMassBox(m.mass, m.bodyInertia.x, m.bodyInertia.y, m.bodyInertia.z);
    }
    const auto i = body.getLocalInertia();
    std::printf("LOCAL INERTIA: %f %f %f\n", i.x, i.y, i.z);
    return m;
}

float calcBodyMass(const CarBodyMass& m, const float suspensionMasses[4], float ballastKG) {
    float sum = 0.0f;
    for (int i = 0; i < 4; ++i) sum = sum + suspensionMasses[i];
    return (m.mass - sum) + ballastKG;
}

bool updateBodyMass(CarBodyMass& m, RigidBody& body, double physicsTime, const float suspensionMasses[4],
                    float ballastKG) {
    if (!(1000.0 < physicsTime - m.lastBodyMassUpdateTime)) return false;
    if (m.bodyInertia.x == 0.0f && m.bodyInertia.y == 0.0f && m.bodyInertia.z == 0.0f) {
        body.setMassExplicitInertia(m.mass, m.explicitInertia.x, m.explicitInertia.y, m.explicitInertia.z);
        std::printf("explicit\n");
    } else {
        body.setMassBox(calcBodyMass(m, suspensionMasses, ballastKG), m.bodyInertia.x, m.bodyInertia.y, m.bodyInertia.z);
    }
    // The fuel tank body's mass is updated here too in the original (block D).
    m.lastBodyMassUpdateTime = physicsTime;
    return true;
}

} // namespace oac::physics
