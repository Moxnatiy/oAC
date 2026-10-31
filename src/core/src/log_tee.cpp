#include "core/log_tee.h"

#include "core/platform.h"

#include <cstdio>
#include <thread>

#if OAC_PLATFORM_WINDOWS
#include <fcntl.h>
#include <io.h>
#define oac_pipe(fds) _pipe(fds, 4096, _O_BINARY)
#define oac_dup _dup
#define oac_dup2 _dup2
#define oac_read _read
#define oac_write _write
#define oac_close _close
#define oac_fileno _fileno
#else
#include <unistd.h>
#define oac_pipe(fds) pipe(fds)
#define oac_dup dup
#define oac_dup2 dup2
#define oac_read read
#define oac_write write
#define oac_close close
#define oac_fileno fileno
#endif

namespace oac::core {

struct StdoutTee::Impl {
    std::FILE* file = nullptr;
    int terminal = -1;   // the original stdout
    int readEnd = -1;    // the pipe stdout now writes into
    std::thread pump;
};

StdoutTee::StdoutTee(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}

std::unique_ptr<StdoutTee> StdoutTee::start(const std::filesystem::path& file, std::string* error) {
    auto impl = std::make_unique<Impl>();
    impl->file = std::fopen(file.string().c_str(), "wb");
    if (impl->file == nullptr) {
        if (error) *error = "cannot open " + file.string();
        return nullptr;
    }
    std::fflush(stdout);
    int fds[2];
    if (oac_pipe(fds) != 0) {
        std::fclose(impl->file);
        if (error) *error = "pipe failed";
        return nullptr;
    }
    const int out = oac_fileno(stdout);
    impl->terminal = oac_dup(out);
    oac_dup2(fds[1], out);
    oac_close(fds[1]);
    impl->readEnd = fds[0];
    // Line-buffered as a terminal would be, so the log keeps up with a crash.
    std::setvbuf(stdout, nullptr, _IOLBF, 4096);
    Impl* p = impl.get();
    impl->pump = std::thread([p] {
        char buffer[4096];
        for (;;) {
            const auto n = oac_read(p->readEnd, buffer, sizeof(buffer));
            if (n <= 0) break;
            (void)oac_write(p->terminal, buffer, static_cast<unsigned>(n));
            std::fwrite(buffer, 1, static_cast<std::size_t>(n), p->file);
            std::fflush(p->file);
        }
    });
    return std::unique_ptr<StdoutTee>(new StdoutTee(std::move(impl)));
}

StdoutTee::~StdoutTee() {
    std::fflush(stdout);
    // Putting the terminal back on stdout closes the pipe's last write end:
    // the pump reads to the end and stops.
    oac_dup2(impl_->terminal, oac_fileno(stdout));
    impl_->pump.join();
    oac_close(impl_->readEnd);
    oac_close(impl_->terminal);
    std::fclose(impl_->file);
}

} // namespace oac::core
