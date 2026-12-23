#pragma once

#include "engram/config.hpp"
#include "engram/types.hpp"

#include <optional>
#include <vector>

namespace engram {

// A place attempts repeatedly start from. Anchors are found by clustering the
// start positions in the log; nothing declares them.
struct Anchor {
    double pct = 0;
    std::optional<double> x;
    int support = 0;        // attempts that started here
    bool levelStart = false;
};

// Anchors in level order. The first is always the level start at 0%.
std::vector<Anchor> discoverAnchors(const LevelLog& log, const Config& config);

// The anchor a start position belongs to, or nothing for a start in the middle
// of a section. `resolution` is the width of the bucket `startPct` was floored
// into (0 for an exact value).
std::optional<int> snapToAnchor(
    const std::vector<Anchor>& anchors, double startPct, double resolution, double tolerancePct
);

} // namespace engram
