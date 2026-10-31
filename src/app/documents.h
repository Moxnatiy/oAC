#pragma once

// INIReaderDocuments' folder (acs.exe 0x140238350): Documents + "/" +
// system/cfg/inireaderdocuments.ini [FOLDER] PROGRAM_NAME + "/". The
// BYPASS_DOCUMENT_FOLDER and CUSTOM_PATH keys are not read (docs/functions/acs.md).

#include <filesystem>

namespace oac::app {

std::filesystem::path documentsBase(const std::filesystem::path& root);

} // namespace oac::app
