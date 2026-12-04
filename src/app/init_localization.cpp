#include "init_localization.h"

#include "kscommon/ini_reader.h"
#include "kscommon/path.h"
#include "ksgame/localization_manager.h"

namespace oac::app {

void initLocalization(const std::filesystem::path& documentsBase, const std::string& root) {
    const ks::wstring docs = ks::Path::getDocumentPath();
    ks::Path::createFolder(docs + u"/Assetto Corsa/dblocales/");
    ks::Path::createFolder(docs + u"/Assetto Corsa/dblocales/templates");
    ksgame::acLocaleSaveTemplate(docs + u"/Assetto Corsa/dblocales/templates/template.ini");
    ksgame::acLocaleSaveDefault(docs + u"/Assetto Corsa/dblocales/en.ini");
    // INIReaderDocuments(L"cfg/launcher.ini", false): documentsBase + name.
    const ks::INIReader launcher(ks::widen((documentsBase / "cfg" / "launcher.ini").string()));
    if (!launcher.ready) ksgame::acLocaleSetLocale(u"en", root);
    else ksgame::acLocaleSetLocale(launcher.getString(u"WINDOW", u"LANGUAGE"), root);
}

} // namespace oac::app
