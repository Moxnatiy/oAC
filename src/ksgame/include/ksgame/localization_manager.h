#pragma once

// LocalizationManager.obj (ksGame): the game's translations, as free
// functions over five globals (docs/functions/ksGame.md "LocalizationManager").
// The original's relative paths ("system/locales/...") are the install's,
// read from the working directory; ours take the install's folder as
// `root` (with its trailing '/'; empty: the working directory, the
// original's).

#include "kscommon/ini_reader.h"
#include "kscommon/string_utility.h"
#include "kscommon/tag_document_reader.h"

#include <map>
#include <string>

namespace oac::ksgame {

using ks::wstring;

// The globals (acs.pdb): currentLocale (0x14151d190), strings (0x14155a638,
// the setup screen's: loadSetupINI's keys), translatedText (the in-game
// texts: loadMainINI's [STRINGS], acTranslate's map), setupHelp
// (0x14155a618), tutorial (0x14155a628).
struct Localization {
    wstring currentLocale;
    std::map<wstring, wstring> strings;
    std::map<wstring, wstring> translatedText;
    ks::TagDocumentReader setupHelp;
    ks::TagDocumentReader tutorial;
};
Localization& localization();

// acLocaleGetCurrentLocale (0x1402403d0): currentLocale.
wstring acLocaleGetCurrentLocale();
// acLocaleGetSetupHelpText(name) (0x140240410): setupHelp.getText(name).text.
wstring acLocaleGetSetupHelpText(const wstring& name);
// acLocaleGetString(key) (0x1402404a0): strings[key] (operator[]: a missing
// key is inserted, empty).
wstring acLocaleGetString(const wstring& key);
// acLocaleSaveDefault(file) (0x1402404f0): a wofstream (ios::out, text) —
// "[STRINGS]" endl, then per `strings` entry in map order key "=" value
// endl.
void acLocaleSaveDefault(const wstring& file);
// acLocaleSaveTemplate(file) (0x140240740): the same with key "=" endl.
void acLocaleSaveTemplate(const wstring& file);
// acLocaleSetLocale(locale) (0x140240980). False: "WARNING: Set locale
// failed".
bool acLocaleSetLocale(const wstring& locale, const std::string& root = {});
// addStr(key, value) (0x140240e40): strings[key] = value.
void addStr(const wstring& key, const wstring& value);
// loadMainINI(ini) (0x140240ee0): [STRINGS] into translatedText.
bool loadMainINI(const ks::INIReader& ini);
// loadSetupINI(ini) (0x1402414e0): every section's keys into strings.
bool loadSetupINI(const ks::INIReader& ini);
// acTranslate(key) (0x140240cf0): translatedText[key] when the key is
// there, else the key.
wstring acTranslate(const wstring& key);

// The wofstream's bytes for `text` (ours, for the two writers and their
// test): MSVC's codecvt<wchar_t, char> in the "C" locale passes a code
// unit ≤ 0xFF as its byte and fails on any other (the stream goes bad: the
// rest is not written — where inside the buffer it stops is not measured);
// text mode writes '\n' as "\r\n".
std::string wofstreamBytes(const wstring& text);

} // namespace oac::ksgame
