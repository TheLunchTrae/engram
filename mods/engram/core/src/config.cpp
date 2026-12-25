#include "engram/config.hpp"

#include <algorithm>

namespace engram {

Config consistent(Config config) {
    // Each of these is "passes out of a window": the window grows to fit.
    config.acquireWindow = std::max(config.acquireWindow, config.acquirePasses);
    config.warmWindow = std::max(config.warmWindow, config.warmPasses);
    config.stableWindow = std::max(config.stableWindow, config.stablePasses);
    // The day's cold attempts are what they are, so the passes shrink.
    config.coldPassesPerDay = std::min(config.coldPassesPerDay, config.coldAttemptsPerDay);
    // A fade that would end before it starts ends where it starts.
    config.cueFadeTo = std::max(config.cueFadeTo, config.cueFadeFrom);
    return config;
}

} // namespace engram
