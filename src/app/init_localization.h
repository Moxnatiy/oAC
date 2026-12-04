#pragma once

// initLocalization (acs.exe 0x1400c15c0), wWinMain's step 11
// (docs/functions/acs.md): Documents/Assetto Corsa/dblocales/ and
// …/templates made (Path::createFolder), templates/template.ini
// (acLocaleSaveTemplate) and en.ini (acLocaleSaveDefault) written from the
// setup strings (empty this early: the files are "[STRINGS]\r\n", as the
// original's own), then acLocaleSetLocale(cfg/launcher.ini [WINDOW]
// LANGUAGE through INIReaderDocuments; not opened → L"en"). The Documents
// path is Path::getDocumentPath's, "/Assetto Corsa" written in, not
// INIReaderDocuments' PROGRAM_NAME. `root`: the install (the original's
// working directory), with its trailing '/'.

#include <filesystem>
#include <string>

namespace oac::app {

void initLocalization(const std::filesystem::path& documentsBase, const std::string& root);

} // namespace oac::app
