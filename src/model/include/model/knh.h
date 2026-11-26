#pragma once

// The `.knh` "driver base position" file as `loadDriverBasePos` (acs.exe
// 0x1400fb0a0, called by `DriverModel::DriverModel` 0x1400f76d0 at 0x1400f8073
// with `content/cars/<car>/driver_base_pos.knh`) reads it
// (docs/functions/ksCameraYebis.md, "`.knh`"). One recursive record:
//
//   i32  nameLength                     (bytes of the UTF-8 name)
//   nameLength bytes                    UTF-8; ksDecodeUtf8 → wstring
//   16 float                            a mat44f, the file's order = Node::matrix
//   i32  childCount                     then that many records, recursively
//
// The original looks each name up from the **root** it was given
// (`Node::findChildByName(name, 1)`, vtable +0x28) and writes the matrix to
// `Node::matrix` (+0x8); a name it does not find is read and dropped. So a
// `.knh` is a flat list of rest-matrix overrides for the driver kn5 the car
// chose — the hierarchy in the file is only a way to group them. This reader
// keeps the list (in file order, with each record's depth) and does not touch
// a scene graph; applying it is the caller's job.
//
// The original reads with `std::ifstream` and checks nothing: a truncated file
// just yields zeros for what it could not read. Here a short read is an error
// that says where, and `endOffset` is where reading stopped (the measure over
// the install is that it equals the file's size).

#include "core/math.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oac::model {

// One record: the name as stored (UTF-8 bytes — the original widens them with
// ksDecodeUtf8, kscommon/string_utility.h) and the matrix to give that node.
struct KnhEntry {
    std::string name;
    core::mat44f matrix{};
    std::uint32_t depth = 0; // 0 for the record the first call reads
};

struct KnhFile {
    std::vector<KnhEntry> entries;
};

struct KnhResult {
    std::optional<KnhFile> file;
    std::string error;         // empty on success
    std::size_t endOffset = 0; // where reading stopped
};

KnhResult parseKnh(std::span<const std::uint8_t> data);

// The retargeting `loadDriverBasePos` does to every name before looking it up:
// when the driver is **not** the HR (cockpit) one and the name starts with
// "MODEL:", "_B" is inserted four characters from its end — the external view
// uses the `_B` nodes of the driver mesh. The position counts *characters*
// (the original's `wstring::length()`), not bytes, so this counts UTF-8 code
// points. `isHR` leaves the name alone.
std::string knhTargetName(std::string_view name, bool isHR);

} // namespace oac::model
