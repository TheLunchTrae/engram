#pragma once

#include "lab/compare.hpp"
#include "lab/session.hpp"

#include <engram/seeds.hpp>

#include <string>
#include <string_view>
#include <vector>

namespace engram::lab {

// The short pieces of English the lab shows, kept here so they are tested.

// The two lines of the in-level indicator: "Lab armed" or "Lab playing back",
// and what the lab is doing.
std::string indicatorText(const Progress& progress);

// The panel's first line: "The lab is armed. This run is being recorded."
std::string stateText(const Progress& progress);

// Why the lab stopped, as a sentence for the panel. Empty for no notice.
// `timing` is how the inputs of the run it played reached the game.
std::string_view noticeText(Notice notice, Timing timing);

// Why the lab did not start, as a sentence for the panel.
std::string_view refusalText(Refusal refusal);

// The setting to change for a refusal over one, short enough for a
// notification. Empty for every other refusal.
std::string_view settingText(Refusal refusal);

// A shift of `units`, of which a step has `unitsInStep`. In whole steps
// where a unit is one: "3 steps early", "1 step late", "as recorded". In
// time where a unit is finer: "2.6 ms early".
std::string shiftText(int units, int unitsInStep);

// One click of a finished sweep.
struct FindingText {
    // "Press at 43.2%: 2 steps early to 4 steps late, best 1 step late", or
    // "Press at 43.2%: 3.1 ms early to 1.0 ms late, best 1.0 ms early" for a
    // recording with inputs inside steps.
    std::string title;
    // "Window 25 ms. Sent to Engram.", "... for this case only." for a
    // recording that is of one case, or "Window 4.2 ms." for a window whose
    // ends were found inside steps.
    std::string detail;
};

std::vector<FindingText> describe(const Recording& recording, const Finding& finding);

// What the panel's Patterns view says once the player has put the case on
// show in use: where an attempt has to start to be on it.
std::string caseInUseText(const SavedCase& used);

// A pattern by name: "pattern 2", numbered as Engram numbers a section's
// patterns, and "new pattern 1" for one with too few passes to be numbered.
std::string patternName(const Which& which);

// A section's comparison in one line: "Play pattern 2 (confident)", "Play
// pattern 2 (leaning)", "Close call", "Too early to tell".
std::string verdictText(const Comparison& comparison);

// Where two patterns stand, as a sentence: why the leader is ahead, as in
// "Less room, but you hit it more consistently.", or what is known when
// neither is.
std::string reasonText(const Duel& duel);

// The same with the leader named, for a place that does not name it:
// "Pattern 1 is ahead (confident). You pass it more often: ...".
std::string standingText(const Duel& duel);

// What would settle it, as a sentence or two. Empty when the lab is
// confident.
std::string settleText(const Duel& duel);

// One pattern's side of a comparison.
struct SideText {
    // "Pattern 2: passes 41 of the last 50, estimate 87%"
    std::string title;
    // "7 clicks, up to 5 presses a second. Tightest click: press at 43.2%,
    // 25 ms of room, spread 9 ms, cue visual."
    std::string parts;
};

SideText describe(const ClickPattern& pattern, const Side& side);

// One rated click.
struct ClickText {
    // "Press at 43.2%: 25 ms of room (lab sweep), spread 9 ms"
    std::string title;
    // "Goes right 92% of the time. Cue: visual."
    std::string detail;
};

// `onBeat` says that the click falls on the beat the player's clicks keep,
// which is worth a hint while the click has no cue tag.
ClickText describe(const ClickPattern& pattern, const ClickRating& rating, bool onBeat);

// "not set", "visual", "audio", "none".
std::string_view cueName(CueSense sense);

} // namespace engram::lab
