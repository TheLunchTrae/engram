#pragma once

#include "engram/analysis.hpp"
#include "engram/config.hpp"
#include "engram/patterns.hpp"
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

// An input by name: "Press", "Release". The button and the player are named
// when they are not the first: "Press left", "P2 release right".
std::string clickName(const ClickKind& kind);

// A length of x as a time at `speed` units a second: "24 ms". Where the
// speed is not known it stays a distance: "7.5 units".
std::string formatSpan(double distance, double speed);

// Where a click lies against a reference, `distance` after it: "6 ms late",
// "4 ms early", or "On time" within half a millisecond.
std::string formatOffset(double distance, double speed);

// What the deaths put down to a click were: "9 late, 2 early, 1 missing".
std::string deathBreakdown(const DeathTally& deaths);

// The panel's line of totals: "9 anchors    120 attempts    3 flagged (not
// counted)    40 imported runs    12 lab replays    2 not saved". The
// attempts are the player's own in this installation. Attempts the lab
// played in are named apart, flagged attempts are named so that a detector
// gone wrong hides nothing, and a part that is zero is left out. `lost` is
// the attempts the log refused.
std::string totalsLine(const Analysis& analysis, const LevelLog& log, const Config& config, int lost);

} // namespace engram
