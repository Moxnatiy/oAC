#pragma once

// acTranslate (acs.exe 0x140240cf0; ksGame's LocalizationManager.obj,
// ported in ksgame/localization_manager.h): the text in the current locale
// — translatedText[key] when the key is there, else the key. The UI's
// strings are UTF-8; the map is UTF-16, as the original's.

#include "ksgame/localization_manager.h"

#include <string>

namespace oac::ui {

inline std::string acTranslate(const std::string& key) { return ks::narrow(ksgame::acTranslate(ks::widen(key))); }

} // namespace oac::ui
