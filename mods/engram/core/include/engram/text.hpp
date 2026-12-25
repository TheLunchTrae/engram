#pragma once

#include "engram/analysis.hpp"
#include "engram/config.hpp"
#include "engram/patterns.hpp"
#include "engram/prefs.hpp"
#include "engram/scheduler.hpp"
#include "engram/seeds.hpp"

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
// when that is already the recommended anchor the label says to stay. An
// attempt on a seed the player fixed says so at the end, "- kept seed" or
// "- case Left path", so that a fixed seed is never on unseen.
std::string practiceLabel(
    const Analysis& analysis, const Recommendation& recommendation, double spawnPct, const Config& config,
    const AttemptSeed& seed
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
// counted)    15 on a fixed seed    80 on another version    40 imported runs
// 12 lab replays    2 not saved". The attempts are the player's own in this
// installation.
// Attempts the lab played in are named apart, flagged attempts are named so
// that a detector gone wrong hides nothing, attempts on a fixed seed are
// named because no section statistic counts them, attempts recorded on another
// version of the level than `levelVersion` are named because they count and
// may be about places that have changed, and a part that is zero is left out.
// `levelVersion` is 0 where the level has none. `lost` is the attempts the
// log refused.
std::string totalsLine(
    const Analysis& analysis, const LevelLog& log, const Config& config, int levelVersion, int lost
);

// What the panel says while tracking is off for the level. When the file of
// the player's choices was not taken in, no level is tracked, and that is
// said first.
std::string trackingOffNote(const PrefsStore& prefs);

// A seed option as the panel's button names it: "Game's own", "New every
// attempt", "Keep seed", "Saved case".
std::string_view seedOptionLabel(SeedOption option);

// What the seed option in effect does, in one sentence for the panel.
std::string seedOptionSummary(const SeedBook& book);

// What is known of the seed of the attempt in progress, in one sentence for
// the panel: "This attempt started at 12.3% from seed 42, the game's own."
// `seed` is null when no attempt has started since the level was entered or
// tracking was turned on, and `startPct` is where the attempt started.
// `labHolds` says that the lab is setting the seed for its replays.
// `tolerancePct` is how far from a case's starting point its seed is still
// set: a selected case that the attempt did not start at is named, because
// the seed is then not the case's.
std::string attemptSeedSummary(
    const SeedBook& book, const AttemptSeed* seed, double startPct, bool labHolds, double tolerancePct
);

// What else the seeds page has to say. A book whose file could not be read
// or understood says that first. Otherwise, with a kept seed or a saved case
// in use: what a fixed seed cannot promise, and that its attempts are left
// out of statistics. Otherwise: what a seed is, and what does not follow it.
std::string seedNote(const SeedBook& book);

// Why a case was not saved, as a sentence. Empty for no error.
std::string describe(CaseError error);

} // namespace engram
