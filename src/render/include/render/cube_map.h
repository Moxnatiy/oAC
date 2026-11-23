#pragma once

// CubeMap (acs.pdb 0x10: vtable, `void* kid` 0x8; docs/functions/
// KunosSim.md "Cube maps"): KunosSim's handle over kgl's KGLCubeMap.

#include "kgl/kgl.h"

namespace oac::render {

class CubeMap {
public:
    // CubeMap(size, format, mips) (0x14022b400): kid = kglCreateCubeMap.
    CubeMap(unsigned size, unsigned format, unsigned mips) : kid(kgl::kglCreateCubeMap(size, format, mips)) {}
    // ~CubeMap (0x14022b440): kglDestroyCubeMap(kid).
    ~CubeMap() { kgl::kglDestroyCubeMap(kid); }
    CubeMap(const CubeMap&) = delete;
    CubeMap& operator=(const CubeMap&) = delete;

    // apply(slot) (0x14022b480): kglSetTextureCubeMap(kid, slot).
    void apply(int slot) const { kgl::kglSetTextureCubeMap(kid, static_cast<unsigned>(slot)); }
    // beginFace(face) (0x14022b490): kglCubeMapBeginFace(kid, face).
    void beginFace(int face) const { kgl::kglCubeMapBeginFace(kid, static_cast<unsigned>(face)); }
    // endFace() (0x14022b4a0): folded into a bare RET — nothing.
    void endFace() const {}
    // generateMips(level) (0x14022b4b0): kglCubeMapGenerateMips(kid, level).
    void generateMips(int level) const { kgl::kglCubeMapGenerateMips(kid, static_cast<unsigned>(level)); }

    kgl::KGLCubeMap* kid; // 0x8
};

} // namespace oac::render
