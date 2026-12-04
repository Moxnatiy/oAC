// ksGame's LocalizationManager (src/ksgame/localization_manager.h): the two
// readers, acLocaleSetLocale's paths and failure, the writers' bytes and
// acTranslate — on synthetic files of our own.

#include "check.h"

#include "ksgame/localization_manager.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

using namespace oac;
namespace fs = std::filesystem;

namespace {
void write(const fs::path& p, const std::string& text) {
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary) << text;
}
std::string read(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}
} // namespace

int main() {
    const fs::path dir = fs::temp_directory_path() / "oac_test_localization";
    fs::remove_all(dir);
    fs::create_directories(dir);
    const std::string root = (dir / "").string();
    auto& l = ksgame::localization();

    // The writers with no strings: the original's own en.ini bytes.
    ksgame::acLocaleSaveDefault(ks::widen((dir / "en.ini").string()));
    CHECK(read(dir / "en.ini") == "[STRINGS]\r\n");

    // A locale whose files are missing: false, nothing loaded, the locale
    // set all the same.
    CHECK(!ksgame::acLocaleSetLocale(u"", root));
    CHECK(ksgame::acLocaleGetCurrentLocale().empty());
    CHECK(l.translatedText.empty() && l.strings.empty());

    // A locale with both files: [STRINGS]' "\n" escapes undone in keys and
    // values; every section of the setup file into `strings`.
    write(dir / "system/locales/xx.ini", "[STRINGS]\nA\\nB=c\\nd\\n\nPlain=Tr\n");
    write(dir / "system/locales/setup/xx.ini", "[SETUP]\nARB_FRONT=ARB Front\n[OTHER]\nK=V\n");
    write(dir / "system/locales/setup/xx.tag", "[HELP]\nline one\nline two\n");
    CHECK(ksgame::acLocaleSetLocale(u"xx", root));
    CHECK(ksgame::acLocaleGetCurrentLocale() == u"xx");
    CHECK(ksgame::acTranslate(u"A\nB") == u"c\nd\n");
    CHECK(ksgame::acTranslate(u"Plain") == u"Tr");
    CHECK(ksgame::acTranslate(u"missing") == u"missing");
    CHECK(ksgame::acLocaleGetString(u"ARB_FRONT") == u"ARB Front");
    CHECK(ksgame::acLocaleGetString(u"K") == u"V");
    CHECK(!ksgame::acLocaleGetSetupHelpText(u"HELP").empty());

    // acLocaleGetString inserts a missing key (operator[]), so the writers
    // then list it.
    CHECK(ksgame::acLocaleGetString(u"NEW").empty());
    ksgame::acLocaleSaveTemplate(ks::widen((dir / "template.ini").string()));
    CHECK(read(dir / "template.ini") == "[STRINGS]\r\nARB_FRONT=\r\nK=\r\nNEW=\r\n");
    ksgame::acLocaleSaveDefault(ks::widen((dir / "en.ini").string()));
    CHECK(read(dir / "en.ini") == "[STRINGS]\r\nARB_FRONT=ARB Front\r\nK=V\r\nNEW=\r\n");

    // The "C" locale's narrow conversion: Latin-1 passes, a wider unit stops.
    CHECK(ksgame::wofstreamBytes(u"aéb") == "a\xe9" "b");
    CHECK(ksgame::wofstreamBytes(u"abĀcd") == "ab");

    fs::remove_all(dir);
    return CHECK_RESULT();
}
