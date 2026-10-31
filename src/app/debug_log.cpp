#include "debug_log.h"

#include "config/ini.h"
#include "core/paths.h"

#include <cstdio>
#include <system_error>

namespace oac::app {

DebugLog::DebugLog(const std::filesystem::path& root) {
    const auto ini = config::Ini::load((root / "system" / "cfg" / "assetto_corsa.ini").string());
    // [LOG] present and SUPPRESS non-zero; an empty value is 0 (INIReader::getInt).
    suppressed_ = ini && ini->hasSection("LOG") && ini->getInt("LOG", "SUPPRESS").value_or(0) != 0;
    if (suppressed_) return;

    // The three folders, created as Path::createFolder does (an existing one is fine).
    const auto base = core::documentsPath() / "Assetto Corsa";
    std::error_code ec;
    std::filesystem::create_directories(base, ec);
    std::filesystem::create_directories(base / "logs", ec);
    std::filesystem::create_directories(base / "out", ec);
    file_ = base / "logs" / "openasetto_log.txt";
    std::string error;
    tee_ = core::StdoutTee::start(file_, &error);
    if (!tee_) std::printf("WARNING: %s; the log goes to the terminal only\n", error.c_str());
}

} // namespace oac::app
