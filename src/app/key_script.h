#pragma once

// An instrument: a timed input script in tools/ac_input's format, played
// into the app instead of the keyboard — the same script that drives the
// original in the bottle (`<ms> down <vk>`, `<ms> up <vk>`, `<ms> click
// <x> <y>` in client pixels, `<ms> front` ignored; `#` comments). Times
// count from the script's start (here: TIME TO INIT).

#include <filesystem>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace oac::app {

struct KeyScriptEvent {
    double ms = 0.0;
    enum class Kind { Down, Up, Click, Front } kind = Kind::Front;
    int vk = 0;
    int x = 0, y = 0;
};

class KeyScript {
public:
    // nullopt with `error` set when a line does not parse.
    static std::optional<KeyScript> load(const std::filesystem::path& file, std::string* error);
    // The events due at `elapsedMs` since the start: keys pressed and
    // released here, clicks returned for the caller to deliver.
    std::vector<KeyScriptEvent> advance(double elapsedMs);
    bool isDown(int vk) const { return held_.count(vk) != 0; }
    bool finished() const { return next_ >= events_.size(); }

private:
    std::vector<KeyScriptEvent> events_;
    std::size_t next_ = 0;
    std::set<int> held_;
};

} // namespace oac::app
