#pragma once

// acTranslate (acs.exe 0x140240cf0; ksGame's LocalizationManager.obj): the
// text in the current locale. It looks the key up in the global
// `translatedText` map and returns the translation when the key is there,
// else the key itself. Filling the map (acLocaleSetLocale, from
// Documents/Assetto Corsa/dblocales — docs/functions/acs.md, the entry
// point's initLocalization) is not ported: the map is empty and every key
// comes back unchanged.

#include <map>
#include <string>

namespace oac::ui {

inline std::map<std::string, std::string>& translatedText() {
    static std::map<std::string, std::string> map;
    return map;
}

inline std::string acTranslate(const std::string& key) {
    const auto& map = translatedText();
    const auto it = map.find(key);
    return it != map.end() ? it->second : key;
}

} // namespace oac::ui
