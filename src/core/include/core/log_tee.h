#pragma once

// stdout into a log file *and* the terminal. The original's DebugLog
// (acs.exe 0x140217ef0) reopens stdout onto log.txt (`_wfreopen(…, L"w",
// stdout)`), so everything the program prints goes there and nowhere else;
// ours keeps the terminal too. Every printf of every module is caught, which
// is why this works on the file descriptor and not on a logging API.

#include <filesystem>
#include <memory>
#include <string>

namespace oac::core {

class StdoutTee {
public:
    // Truncates `file` ("w", as the original) and starts copying stdout's
    // bytes into it and into the terminal. nullptr when it cannot be opened.
    static std::unique_ptr<StdoutTee> start(const std::filesystem::path& file, std::string* error = nullptr);
    // Flushes stdout, waits for every byte to reach both, restores stdout.
    ~StdoutTee();

    StdoutTee(const StdoutTee&) = delete;
    StdoutTee& operator=(const StdoutTee&) = delete;

    struct Impl;

private:
    explicit StdoutTee(std::unique_ptr<Impl> impl);
    std::unique_ptr<Impl> impl_;
};

} // namespace oac::core
