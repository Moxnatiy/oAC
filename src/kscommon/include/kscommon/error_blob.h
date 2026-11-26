#pragma once

// ErrorBlob (ksCommon, ErrorBlob.obj; acs.pdb 0x20): a list of error
// lines (docs/functions/ksCommon.md "ErrorBlob"). ctor (0x14023ba10): the
// vtable, an empty vector; dtor (0x14023ba30): the vector freed (_Tidy).
// Nothing else is in the object: who fills `blob` and reads it is the
// user's (CarAvatar::initPhysics).

#include <string>
#include <vector>

namespace oac::ks {

class ErrorBlob {
public:
    virtual ~ErrorBlob() = default; // vfptr 0x0
    std::vector<std::string> blob;  // 0x8
};

} // namespace oac::ks
