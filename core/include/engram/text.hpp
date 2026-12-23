#pragma once

#include "engram/analysis.hpp"
#include "engram/config.hpp"
#include "engram/scheduler.hpp"

#include <string>
#include <string_view>

namespace engram {

// The short pieces of English the mod shows, kept here so they are tested.
// Anchors are numbered from 1 for people: anchor 1 is the level start.

// "62.4%", "7%": one decimal, dropped when it is zero.
std::string formatPct(double pct);

// A mastery state as a table cell: "New", "Acquiring", "Review", "Maintenance".
std::string_view masteryLabel(Mastery mastery);

// "Start at 62.4% (anchor 5 of 9) and play to 71%."
std::string headline(const Analysis& analysis, const Recommendation& recommendation);

// The practice-mode label. `spawnPct` is where the current attempt started:
// when that is already the recommended anchor the label says to stay.
std::string practiceLabel(
    const Analysis& analysis, const Recommendation& recommendation, double spawnPct, const Config& config
);

} // namespace engram
