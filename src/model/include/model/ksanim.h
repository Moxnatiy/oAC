#pragma once

// The .ksanim format as Animation::load (acs.exe 0x140207b30) reads it
// (docs/functions/KunosSim.md, "Animations"): u32 version, i32 set count;
// per set i32 name length, the name's bytes, i32 frame count, then the
// frames — version < 2 a mat44f each (64 bytes, converted to quatpos by
// the loader), version ≥ 2 a quatpos each (40 bytes: quat xyzw, pos xyz,
// scale xyz). The original reads with std::ifstream and checks nothing;
// this reader stops at the first short read and says where.

#include "core/math.h"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace oac::model {

// quatpos (acs.pdb 0x28) as stored in a version ≥ 2 file.
struct KsAnimQuatPos {
    core::vec4f quat;
    core::vec3f pos;
    core::vec3f scale;
};
static_assert(sizeof(KsAnimQuatPos) == 0x28);

struct KsAnimSet {
    std::string targetName;           // the bytes as stored (string2wstring widens them)
    std::vector<core::mat44f> matrices; // version < 2
    std::vector<KsAnimQuatPos> frames;  // version ≥ 2
};

struct KsAnimFile {
    std::uint32_t version = 0;
    std::vector<KsAnimSet> sets;
};

struct KsAnimResult {
    std::optional<KsAnimFile> file;
    std::string error;         // empty on success
    std::size_t endOffset = 0; // where reading stopped
};

KsAnimResult parseKsAnim(std::span<const std::uint8_t> data);

} // namespace oac::model
