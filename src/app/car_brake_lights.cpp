#include "car_brake_lights.h"

#include "render/graphics_manager.h"

#include <cstdio>
#include <memory>
#include <string>

namespace oac::app {

namespace {

// INIReader::getFloat3 (0x1402357a0): zeros, then getVector3 writes into them.
core::vec3f getFloat3(const config::Ini& ini, const std::string& section, const char* key) {
    return ini.getVector3(section, key).value_or(core::vec3f{0, 0, 0});
}

// vec3f::print (0x1400e02a0): "%s: (%f , %f , %f)\n" (0x1404c03c0).
void printVec(const core::vec3f& v, const char* label) {
    std::printf("%s: (%f , %f , %f)\n", label, static_cast<double>(v.x), static_cast<double>(v.y),
                static_cast<double>(v.z));
}

// vec3f::operator/= (0x1400dde00): r = 1/f (DIVSS), then three MULSS.
void divide(core::vec3f& v, float f) {
    const float r = 1.0f / f;
    v.x = r * v.x;
    v.y = r * v.y;
    v.z = r * v.z;
}

// The section's meshes: bodyTransform->findChildrenByName (vtable +0x30),
// each that is a Mesh (__RTDynamicCast).
std::vector<render::Mesh*> findMeshes(render::Node* body, const std::string& name) {
    std::vector<render::Node*> nodes;
    body->findChildrenByName(name, nodes);
    std::vector<render::Mesh*> meshes;
    for (render::Node* n : nodes)
        if (auto* m = dynamic_cast<render::Mesh*>(n)) meshes.push_back(m);
    return meshes;
}

// The mesh's material replaced by a fresh copy of it (Material(const
// Material*) into a new shared_ptr), and the copy's ksEmissive var.
render::MaterialVar* copyMaterial(render::Mesh* mesh) {
    mesh->material = std::make_shared<render::Material>(mesh->material.get());
    return mesh->material->getVar("ksEmissive");
}

const char* shaderName(const render::Mesh* mesh) {
    return mesh->material->shader ? mesh->material->shader->name.c_str() : "";
}

// ShaderVariable::set by the var's type after writing fValue3 (0x1400e04f8
// and its three copies): MaterialVar::setFloat3.
void setEmissive(CarLightsVars& v, const core::vec3f& c) {
    if (v.matvar) v.matvar->setFloat3(c);
}

// max(t − dt, 0) the way update counts its timers down: `t − dt ≤ 0 → 0`.
float countDown(float t, float dt) {
    const float r = t - dt;
    return r <= 0.0f ? 0.0f : r;
}

} // namespace

CarBrakeLights::CarBrakeLights(const config::Ini* lightsIni, render::Node* bodyTransform,
                               const render::GraphicsManager& graphics, core::CrtRandom& rng) {
    loadLights(lightsIni, bodyTransform, graphics, rng);
}

int CarBrakeLights::getVars(const render::Mesh* mesh) const {
    for (std::size_t i = 0; i < vars.size(); ++i)
        if (vars[i].mesh == mesh) return static_cast<int>(i);
    return -1;
}

CarLightsVars& CarBrakeLights::entryFor(render::Mesh* mesh) {
    const int i = getVars(mesh);
    if (i != -1) return vars[static_cast<std::size_t>(i)];
    vars.emplace_back();
    return vars.back();
}

void CarBrakeLights::loadLights(const config::Ini* ini, render::Node* body, const render::GraphicsManager& graphics,
                                core::CrtRandom& rng) {
    if (ini && body) {
        int version = 1;
        if (ini->hasSection("HEADER")) {
            version = ini->getInt("HEADER", "VERSION").value_or(0); // getInt: a missing key is 0
            if (ini->hasKey("HEADER", "FLASHING_BLINK_TIME"))
                flashingBlink = ini->getFloat("HEADER", "FLASHING_BLINK_TIME").value_or(0.0f);
            if (ini->hasKey("HEADER", "FLASHING_REPEAT"))
                flashingRepeat = static_cast<int>(ini->getFloat("HEADER", "FLASHING_REPEAT").value_or(0.0f));
            pitLightBlink = flashingBlink;
            kersLightBlink = flashingBlink;
            if (ini->hasKey("HEADER", "PITLINE_BLINK_TIME"))
                pitLightBlink = ini->getFloat("HEADER", "PITLINE_BLINK_TIME").value_or(0.0f);
            if (ini->hasKey("HEADER", "KERS_BLINK_TIME"))
                kersLightBlink = ini->getFloat("HEADER", "KERS_BLINK_TIME").value_or(0.0f);
            if (ini->hasKey("HEADER", "NO_LIGHT_SWITCH"))
                lockedLights = ini->getInt("HEADER", "NO_LIGHT_SWITCH").value_or(0) != 0;
        }

        // [BRAKE_i] while the section has NAME.
        for (int i = 0;; ++i) {
            const std::string section = "BRAKE_" + std::to_string(i);
            if (!ini->hasKey(section, "NAME")) break;
            for (render::Mesh* mesh : findMeshes(body, ini->getString(section, "NAME"))) {
                std::printf("ADDING BRAKE LIGHT: %s\n", mesh->name.c_str());
                render::MaterialVar* emissive = copyMaterial(mesh);
                if (emissive == nullptr) {
                    // (and the console line "ERROR: BRAKE LIGHT <NAME> CAN'T
                    // FIND ksEmissive var" — the console is not ported)
                    std::printf("ERROR MATERIAL BRAKE SHADER: %s\n", shaderName(mesh));
                    continue;
                }
                CarLightsVars& v = entryFor(mesh);
                v.mesh = mesh;
                v.colors = getFloat3(*ini, section, "COLOR");
                v.colorsOff = version < 2 ? core::vec3f{0, 0, 0} : getFloat3(*ini, section, "OFF_COLOR");
                v.brake = true;
                const float a = graphics.getLDRScale(v.colorsOff);
                const float b = graphics.getLDRScale(v.colors);
                const float f = a <= b ? b : a;
                if (1.0f < f) {
                    std::printf("Scaling down brake colors for PP off, factor: %f\n", static_cast<double>(f));
                    printVec(v.colors, "COLOR");
                    const float s = 1.0f / f;
                    v.colors = {s * v.colors.x, s * v.colors.y, s * v.colors.z};
                    v.colorsOff = {s * v.colorsOff.x, s * v.colorsOff.y, s * v.colorsOff.z};
                    printVec(v.colors, "COLOR scaled");
                }
            }
        }

        // [LIGHT_i] while the section has NAME.
        for (int i = 0;; ++i) {
            const std::string section = "LIGHT_" + std::to_string(i);
            if (!ini->hasKey(section, "NAME")) break;
            const std::string name = ini->getString(section, "NAME");
            for (render::Mesh* mesh : findMeshes(body, name)) {
                std::printf("ADDING LIGHT OBJECT %s\n", name.c_str());
                render::MaterialVar* emissive = copyMaterial(mesh);
                if (emissive == nullptr) {
                    // (and "ERROR: LIGHT LIGHT <NAME> CAN'T FIND ksEmissive
                    // var" on the console — not ported)
                    std::printf("ERROR MATERIAL LIGHT SHADER: %s\n", shaderName(mesh));
                    continue;
                }
                // One kind: the entry's mesh, COLOR, OFF_COLOR (the key when
                // present and version > 2, else the kn5's ksEmissive), the
                // flag, then the PP-off scale.
                auto add = [&](bool CarLightsVars::*flag) {
                    CarLightsVars& v = entryFor(mesh);
                    v.mesh = mesh;
                    v.colors = getFloat3(*ini, section, "COLOR");
                    if (ini->hasKey(section, "OFF_COLOR") && 2 < version)
                        v.colorsOff = getFloat3(*ini, section, "OFF_COLOR");
                    else
                        v.colorsOff = emissive->getFloat3();
                    v.*flag = true;
                    const float off = graphics.getLDRScale(v.colorsOff);
                    const float on = graphics.getLDRScale(v.colors);
                    const float f = on < off ? off : on; // std::max(on, off)
                    if (1.0f < f) {
                        std::printf("Scaling down light colors for PP off, factor: %f\n", static_cast<double>(f));
                        printVec(v.colors, "COLOR");
                        divide(v.colors, f);
                        divide(v.colorsOff, f);
                        printVec(v.colors, "COLOR scaled");
                    }
                };
                if (ini->hasKey(section, "FLASH") && ini->getInt(section, "FLASH").value_or(0) != 0)
                    add(&CarLightsVars::flash);
                if (ini->hasKey(section, "PITLINE") && ini->getInt(section, "PITLINE").value_or(0) != 0) {
                    hasPitLights = true;
                    add(&CarLightsVars::pitline);
                }
                if (ini->hasKey(section, "KERS") && ini->getInt(section, "KERS").value_or(0) != 0) {
                    hasKersLights = true;
                    add(&CarLightsVars::kers);
                }
                if (!ini->hasKey(section, "SPECIAL")) add(&CarLightsVars::normal);
            }
        }
    }
    // ksRand(2, 3) (0x140033770; 2.0 0x40000000, 3.0 0x40400000), whether
    // the file was read or not.
    pitLightTime = core::ksRand(rng, 2.0f, 3.0f);
}

void CarBrakeLights::update(float dt, const CarLightsInput& in) {
    // The ksEmissive vars, once: when vars[0].matvar is null, each entry's
    // from its mesh's (copied) material.
    if (!vars.empty() && vars[0].matvar == nullptr)
        for (CarLightsVars& v : vars) v.matvar = v.mesh->material->getVar("ksEmissive");

    frontLightsOn = !lockedLights && in.lightsOn;

    if (in.flashAction && flashingTime == 0.0f && flashingCount == 0.0f && flashingRepeat != 0 &&
        flashingBlink != 0.0f) {
        frontFlashLightsOn = !frontLightsOn;
        flashingTime = flashingBlink;
        flashingCount = static_cast<float>(flashingRepeat);
    }
    if (flashingTime != 0.0f) {
        flashingTime = countDown(flashingTime, dt);
        if (flashingTime == 0.0f) {
            bool again = frontFlashLightsOn != frontLightsOn;
            if (!again) {
                flashingCount = flashingCount - 1.0f; // 1.0 (0x3f800000)
                again = flashingCount != 0.0f;
            }
            if (again) {
                frontFlashLightsOn = !frontFlashLightsOn;
                flashingTime = flashingBlink;
            }
        }
    }

    const bool inPit = in.inPitlane;
    if (hasPitLights) {
        if (inPit && pitLightTime == 0.0f) {
            pitLightsOn = true;
            pitLightTime = pitLightBlink;
        }
        if (pitLightTime != 0.0f) {
            pitLightTime = countDown(pitLightTime, dt);
            if (pitLightTime == 0.0f && pitLightsOn) {
                pitLightsOn = false;
                pitLightTime = pitLightBlink;
            }
        }
    }
    if (hasKersLights) {
        if (!inPit && in.kersIsCharging && kersLightTime == 0.0f) {
            kersLightsOn = true;
            kersLightTime = kersLightBlink;
        }
        if (kersLightTime != 0.0f) {
            kersLightTime = countDown(kersLightTime, dt);
            if (kersLightTime == 0.0f && kersLightsOn) {
                kersLightsOn = false;
                kersLightTime = kersLightBlink;
            }
        }
    }

    for (CarLightsVars& v : vars) {
        if (v.brake) {
            // brake > 0.01 (0x3c23d70a): COLOR; else OFF_COLOR with the
            // front lights on, else black.
            if (in.brake <= 0.01f)
                setEmissive(v, frontLightsOn ? v.colorsOff : core::vec3f{0, 0, 0});
            else
                setEmissive(v, v.colors);
        }
        int which = 0; // 0 none, else the state that picks colors / colorsOff
        bool on = false;
        if (inPit) {
            if (v.kers) setEmissive(v, v.colorsOff);
            if (v.pitline) {
                on = pitLightsOn;
                which = 1;
            }
        } else {
            if (v.pitline) setEmissive(v, v.colorsOff);
            if (v.kers) {
                on = kersLightsOn;
                which = 1;
            }
        }
        if (which == 0) {
            if (v.flash && flashingCount != 0.0f) {
                on = frontFlashLightsOn;
                which = 1;
            } else if (v.normal) {
                on = frontLightsOn;
                which = 1;
            }
        }
        if (which != 0) setEmissive(v, on ? v.colors : v.colorsOff);
    }
}

} // namespace oac::app
