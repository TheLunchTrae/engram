#pragma once

#include "engram/analysis.hpp"
#include "engram/config.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace engram {

enum class SchedulerMode { Blocked, Interleaved, BackwardChain, GrowingWindows };

std::string_view nameOf(SchedulerMode mode);
std::optional<SchedulerMode> schedulerModeFromString(std::string_view text);

// What to practice next: spawn on `startAnchor` and reach `endBoundary`, which
// is another anchor or, when it equals the anchor count, the level end.
struct Recommendation {
    SchedulerMode mode = SchedulerMode::Blocked;
    int startAnchor = 0;
    int endBoundary = 1;
    double startPct = 0;
    double endPct = 100;
    // Every goal of the mode is met; the recommendation falls back to full runs.
    bool complete = false;
    std::string reason;
};

Recommendation recommend(
    const Analysis& analysis, SchedulerMode mode, const Config& config, std::int64_t nowMs
);

} // namespace engram
