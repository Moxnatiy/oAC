#include "documents.h"

#include "kscommon/ini_reader.h"
#include "core/paths.h"

namespace oac::app {

std::filesystem::path documentsBase(const std::filesystem::path& root) {
    const auto ini = ks::INIReader::open((root / "system" / "cfg" / "inireaderdocuments.ini").string());
    // A missing file or key is "" (INIReader::getString), which leaves
    // Documents + "/" + "/".
    const std::string program = ini ? ini->getString("FOLDER", "PROGRAM_NAME") : std::string();
    return core::documentsPath() / program;
}

} // namespace oac::app
