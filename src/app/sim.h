#pragma once

// Sim (acs.exe 1.16.4, sim.obj): the session's root object. This file
// grows as sim.obj moves out of main.cpp (docs/acs-port.md); for now it
// holds Sim's channel of functions for the main thread.

#include "concurrent_queue.h"

#include <functional>
#include <utility>

namespace oac::app {

class Sim {
public:
    // Sim::executeOnMainThread (0x140199240): into chFunctions, from any
    // thread (the physics thread's PhysicsAvatar lambdas).
    void executeOnMainThread(std::function<void()> f) { chFunctions.push(std::move(f)); }
    // Sim::update (0x14019ef90), its drain of chFunctions: after the
    // connected-cars count and before CarNodeSorter::sort, every queued
    // function until the channel is empty.
    void runMainThreadFunctions() { chFunctions.drain(); }

    ConcurrentFunctionQueue chFunctions; // 0x288 (BufferedChannel<std::function<void()>>)
};

} // namespace oac::app
