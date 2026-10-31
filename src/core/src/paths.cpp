#include "core/paths.h"

#include "core/platform.h"

#include <cstdlib>

namespace oac::core {

std::filesystem::path documentsPath() {
#if OAC_PLATFORM_WINDOWS
    // CSIDL_PERSONAL without pulling shell32 in: the profile's Documents.
    const char* profile = std::getenv("USERPROFILE");
#else
    const char* profile = std::getenv("HOME");
#endif
    if (profile == nullptr) return {};
    return std::filesystem::path(profile) / "Documents";
}

} // namespace oac::core
