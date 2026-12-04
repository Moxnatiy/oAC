#include "ksgame/localization_manager.h"

#include <cstdio>
#include <fstream>
#include <vector>

namespace oac::ksgame {

Localization& localization() {
    // The five globals' dynamic initialisers (`strings`: 0x140011090).
    static Localization l;
    return l;
}

wstring acLocaleGetCurrentLocale() { return localization().currentLocale; }

wstring acLocaleGetSetupHelpText(const wstring& name) { return localization().setupHelp.getText(name).text; }

wstring acLocaleGetString(const wstring& key) { return localization().strings[key]; }

std::string wofstreamBytes(const wstring& text) {
    std::string out;
    out.reserve(text.size());
    for (char16_t c : text) {
        if (c > 0xFF) break; // the "C" locale's wcrtomb fails: the stream goes bad
        if (c == u'\n') out += '\r';
        out += static_cast<char>(c);
    }
    return out;
}

namespace {

// The two writers' common shape: a wofstream(file, ios::out (2), prot 0x40)
// — "[STRINGS]" endl, then each `strings` entry in map order.
void saveStrings(const wstring& file, bool withValues) {
    std::ofstream f(ks::narrow(file), std::ios::binary | std::ios::trunc);
    if (!f) return; // the wofstream did not open: every << is a no-op
    wstring text = u"[STRINGS]\n";
    for (const auto& [key, value] : localization().strings) {
        text += key;
        text += u"=";
        if (withValues) text += value;
        text += u"\n";
    }
    f << wofstreamBytes(text);
}

// The "\\n" → "\n" replacement loadMainINI runs on the key and the value:
// find from pos, replace, pos += 1 (the replacement's length).
void replaceEscapedNewlines(wstring& s) {
    const wstring from = u"\\n", to = u"\n";
    std::size_t pos = 0;
    while ((pos = s.find(from, pos)) != wstring::npos) {
        s.replace(pos, from.size(), to);
        pos += to.size();
    }
}

} // namespace

void acLocaleSaveDefault(const wstring& file) { saveStrings(file, true); }

void acLocaleSaveTemplate(const wstring& file) { saveStrings(file, false); }

void addStr(const wstring& key, const wstring& value) { localization().strings[key] = value; }

bool loadMainINI(const ks::INIReader& ini) {
    if (!ini.ready) {
        std::printf("ERROR: CANNOT OPEN LOCALIZATION FILE: %s\n", ks::narrow(ini.getFileName()).c_str());
        return false;
    }
    std::vector<wstring> keys;
    ini.getKeyes(u"STRINGS", keys);
    for (const wstring& k : keys) {
        wstring key = k;
        wstring value = ini.getString(u"STRINGS", key);
        replaceEscapedNewlines(key);
        replaceEscapedNewlines(value);
        localization().translatedText[key] = value;
    }
    return true;
}

bool loadSetupINI(const ks::INIReader& ini) {
    if (!ini.ready) return false; // no message of its own
    std::vector<wstring> sections;
    ini.getSections(sections);
    for (const wstring& section : sections) {
        std::vector<wstring> keys;
        ini.getKeyes(section, keys);
        for (const wstring& key : keys) addStr(key, ini.getString(section, key));
    }
    return true;
}

bool acLocaleSetLocale(const wstring& locale, const std::string& root) {
    Localization& l = localization();
    // "chs" / "cht": kglSetFontLocale(L"zh-CN" / L"zh-HK") — the font locale
    // kglCreateFont passes on (not ported: docs/not-ported.md).
    l.currentLocale = locale;
    std::printf("CURRENT LOCALE %s\n", ks::narrow(locale).c_str());
    const wstring base = ks::widen(root);
    ks::INIReader mainIni(base + u"system/locales/" + locale + u".ini");
    ks::INIReader setupIni(base + u"system/locales/setup/" + locale + u".ini");
    // INIReader::crashAtError off while the two are read, then put back.
    const bool crashAtError = ks::INIReader::crashAtError;
    ks::INIReader::crashAtError = false;
    if (loadMainINI(mainIni) && loadSetupINI(setupIni)) {
        l.setupHelp.load(base + u"system/locales/setup/" + locale + u".tag");
        l.tutorial.load(base + u"system/locales/tutorial/" + locale + u".tag");
        ks::INIReader::crashAtError = crashAtError;
        return true;
    }
    ks::INIReader::crashAtError = crashAtError;
    std::printf("WARNING: Set locale failed\n");
    return false;
}

wstring acTranslate(const wstring& key) {
    const auto& map = localization().translatedText;
    const auto it = map.find(key);
    return it != map.end() ? it->second : key;
}

} // namespace oac::ksgame
