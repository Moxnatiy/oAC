#pragma once

// DebugLog (acs.exe, DebugLog::DebugLog 0x140217ef0): unless
// system/cfg/assetto_corsa.ini [LOG] SUPPRESS is non-zero, creates
// Documents/Assetto Corsa, …/logs and …/out and sends stdout to the log.
//
// Two differences, both on purpose: the original's stdout goes only to the
// file, ours to the file and the terminal; and ours is
// `logs/openasetto_log.txt`, not `logs/log.txt` — the CrossOver bottle's
// Documents is this Mac's Documents, so log.txt is the original's own log
// (captures are taken from it).

#include "core/log_tee.h"

#include <filesystem>
#include <memory>

namespace oac::app {

class DebugLog {
public:
    explicit DebugLog(const std::filesystem::path& root);
    bool suppressed() const { return suppressed_; }
    const std::filesystem::path& file() const { return file_; }

private:
    bool suppressed_ = false;
    std::filesystem::path file_;
    std::unique_ptr<core::StdoutTee> tee_;
};

} // namespace oac::app
