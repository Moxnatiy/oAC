#pragma once

// PPFX::CDepthOfField — YEBIS's depth of field (GPUDepthOfField.cpp;
// docs/functions/yebis.md, "CDepthOfField"). Ported so far: DOFPARAM,
// Initialize with CreateSystemObjects and the aperture-filter level
// parameters, InitializeDevice with CreateDeviceResources — the textures —
// for every aperture shape but the composite scatter (shape 5).

#include "yebis/gpu_device.h"
#include "yebis/post_effect_image.h"
#include "yebis/render_texture.h"
#include "yebis/texture_pool.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace oac::yebis {

// DOFPARAM (0x84 bytes; CDepthOfField keeps it at +0x38 as given and at
// +0xbc worked on — the object's offsets are the param's + 0xbc). acs.pdb
// has no layout: the names are by use.
struct DofParam {
    std::uint32_t flags = 0;              // 0x00: bit 0 into every texture's flags
    std::uint32_t width = 0, height = 0;  // 0x04, 0x08
    std::uint32_t edgeType = 0;           // 0x0c: EDOF_EDGEQUALITY bits (2, 4, 8 read)
    std::int32_t levels = 0;              // 0x10: 1..7
    d3d::Format filterFormat = 0;         // 0x14
    std::int32_t shapeType = 0;           // 0x18: 0..7 (5 the composite scatter)
    std::int32_t levelCombination = 0;    // 0x1c: 0..6, < 0 the table at 0x20
    std::int32_t levelBuffers[7][2] = {{-1, -1}, {-1, -1}, {-1, -1}, {-1, -1}, {-1, -1}, {-1, -1}, {-1, -1}}; // 0x20
    std::int32_t factorStore = -1;        // 0x58: SetDepthOfFieldFactorStore's argument
    std::uint32_t smallWidth = 0;         // 0x5c: a level this narrow counts as small (160)
    float smallScale = 0.0f;              // 0x60: … or this fraction of the effect width (0.125)
    bool resultBlurModify = false;        // 0x64
    bool reduce = false;                  // 0x65
    std::uint32_t reduceRatio = 0;        // 0x68
    bool b6c = false;                     // 0x6c: the device byte +0x8c0 — purpose not established
    bool compositeScatter = false;        // 0x6d: aperture shape 5
    float aspect = 0.0f;                  // 0x70
    float eclipseAspect = 0.0f;           // 0x74
    float corrugation = 0.0f;             // 0x78
    float corrugationShift = 0.0f;        // 0x7c
    bool b80 = false;                     // 0x80: purpose not established
};

// DOFLEVELPARAM (0x108 bytes; +0x470 per level).
struct DofLevel {
    std::uint32_t width = 0, height = 0;             // +0x00, +0x04
    std::uint32_t filterWidth = 0, filterHeight = 0; // +0x08, +0x0c: twice the size with a widening factor
    std::int32_t shapeType = 0;                      // +0x10
    std::int32_t combination = 0;                    // +0x14: the level's {a, b}'s b
    std::int32_t diameter = 0;                       // +0x18: the table at SetApertureFilterDiameter
    std::int32_t diameterInt = 0;                    // +0x1c
    float radius = 0.0f;                             // +0x20
    float radiusTotal = 0.0f;                        // +0x24
    std::uint32_t widened = 0;                       // +0x28: factor > 0
    float widenFactor = 0.0f;                        // +0x2c: {0, 0.5, 0.75, 1} at 0x14052dce8
    float radiusPerHeight = 0.0f;                    // +0x30
    RenderTexture* own = nullptr;                    // +0x38: from the depth of field's pool
    bool b40 = false;                                // +0x40
    RenderTexture* edge[2] = {};                     // +0x48, +0x50 (edge type bit 2)
    RenderTexture* p58 = nullptr;                    // +0x58 = +0x50
    std::int32_t sharedCount = 0;                    // +0x60
    std::vector<RenderTexture*> shared;              // +0x68: from CTextureUtil's pool
    std::int32_t filterSharedCount = 0;              // +0x70
    std::vector<RenderTexture*> filterShared;        // +0x78
    RenderTexture* m80 = nullptr;                    // +0x80 (result blur modify)
    RenderTexture* m88 = nullptr;                    // +0x88
    RenderTexture* m90 = nullptr;                    // +0x90
    RenderTexture* m98 = nullptr;                    // +0x98
    RenderTexture* result = nullptr;                 // +0xa0
    RenderTexture* ma8 = nullptr;                    // +0xa8
    // +0xb0, +0xb8 (composite scatter) and the pass constants +0xc0..+0xf4
    // (UpdateApertureFilterLevelParams 0x14041fdb0): not ported.
};

class DepthOfField {
public:
    // CDepthOfField::Initialize (0x14042b7c0): ValidateInitParam
    // (0x14041f1c0), the effect buffer texture (+0x200), the two param
    // copies, CreateSystemObjects (0x1404200a0). `sharedPool` is
    // CTextureUtil's (+0x21608). False on a refusal or a path not ported
    // (`notPorted()`).
    bool initialize(RenderTexture& effect, const DofParam& p, GPUDevice& device, TexturePool& sharedPool);
    // InitializeDevice (0x140430090) → CreateDeviceResources (0x140422750).
    bool initializeDevice(GPUDevice& device);
    // ClearAllGPUResources (0x14042b930).
    bool clearAllGPUResources(const float* colour);

    // The optical parameters (depth_of_field_optics.cpp), on the object's
    // bytes (+0x164..+0x3c0; the fields named by offset).
    void setScatterIndirectBokehAberrationType(std::int32_t type, float a, float b, float c, float d);
    void setMaximumApertureAdaptive(float a, float b, float c);
    void setApertureStopUnit(float v) { params_.f32(0x388, v); }
    std::int32_t setDepthOfFieldParameters(float nearZ, float farZ, float tanHalfFov, float offX, float offY,
                                           float focal, float diameter, float aperture, std::int32_t apertureParam,
                                           float a10, float a11, float a12, float a13, float a14);
    float getAiryDiscDiameterToScreenRatio(float a, float b) const;
    // SetDepthOfFieldFactorStore with an explicit store (0x14042bd90).
    void setFactorStore(std::int32_t v) { setDepthOfFieldFactorStore(v); }
    Bytes<0x478>& params() { return params_; }
    const Bytes<0x478>& params() const { return params_; }

    const DofParam& param() const { return p_; }
    const std::vector<DofLevel>& levels() const { return levels_; }
    std::int32_t reduceLevels() const { return reduceLevels_; }
    const TexturePool& pool() const { return pool_; }
    const std::string& notPorted() const { return notPorted_; }

private:
    bool createSystemObjects(GPUDevice& device, TexturePool& sharedPool);
    void createApertureFilterLevelParams();
    void setDepthOfFieldFactorStore(std::int32_t v);
    void setResultBlurScale(float v);
    RenderTexture* member(const RenderTexParam& p);
    bool refuse(const char* what) {
        notPorted_ = what;
        return false;
    }

    DofParam given_;   // +0x38
    DofParam p_;       // +0xbc
    RenderTexture* effect_ = nullptr; // +0x200
    std::uint32_t effectWidth_ = 0, effectHeight_ = 0; // +0x144, +0x148
    d3d::Format effectFormat_ = 0;                     // +0x14c
    d3d::Format filterFormat150_ = 0;                  // +0x150
    std::uint32_t factorStoreOn_ = 0;                  // +0x154
    std::int32_t factorStore_ = 0;                     // +0x158
    float f160_ = 0.25f;                               // +0x160 (0x3e800000) — purpose not established
    float f194_ = -3.40282347e+38f;                    // +0x194 (0xff7fffff) — purpose not established
    float resultBlurScale_ = 1.0f;                     // +0x1a8
    bool effectPosted_ = false;                        // +0x208
    RenderTexture* t220_ = nullptr;                    // +0x220
    std::int32_t reduceLevels_ = 0;                    // +0x460
    std::vector<RenderTexture*> reduce_;               // +0x458: shared pool
    TexturePool pool_;                                 // +0x468
    std::vector<DofLevel> levels_;                     // +0x470
    std::uint32_t activeEdge_ = 0;                     // +0x140
    std::vector<std::unique_ptr<RenderTexture>> members_;
    std::string notPorted_;
    Bytes<0x478> params_; // the optical parameters by offset
    std::int32_t calculateOpticalParameters(float fov, float focal, float diameter, float aperture,
                                            std::int32_t apertureParam, float a6, float a7, float a8, float a9,
                                            float a10);
    float calculateMaximumAperture(float fov, float focal, float diameter) const;
};

// The aperture-filter level combinations CreateApertureFilterLevelParams
// lays on its stack (0x14041f750..0x14041f960): 7 tables of 7 {a, b}; a
// level whose a differs from the previous one's halves the size; {-1, -1}
// ends a table. Combination 3's first b is 1 when the effect buffer is less
// than 1.2 (0x1404ae7ec) times the depth of field's width, else 0.
void dofLevelCombination(int index, bool narrowEffect, std::int32_t out[7][2]);

} // namespace oac::yebis
