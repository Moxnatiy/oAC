#pragma once

// The user's folders, as the original asks Windows for them.

#include <filesystem>

namespace oac::core {

// Path::getDocumentPath (acs.exe 0x140230890): SHGetFolderPathW(CSIDL_PERSONAL)
// — "My Documents". On macOS that is ~/Documents, which is also what the
// CrossOver bottle's `drive_c/users/crossover/Documents` links to, so the
// original and ours read the same cfg/ files there.
std::filesystem::path documentsPath();

} // namespace oac::core
