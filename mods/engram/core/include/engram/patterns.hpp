#pragma once

#include "engram/analysis.hpp"
#include "engram/clicks.hpp"
#include "engram/config.hpp"
#include "engram/types.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace engram {

// Click statistics measure every click in the player's x: the same click of
// two runs is at the same x whatever the game's speed or time warp was, and
// wherever the run started. docs/developer/architecture.md gives the reasons.

// Why a death is put down to a click.
enum class DeathCause {
    Early,      // the click came before every click of a pass
    Late,       // the click came after every click of a pass
    Missing,    // the click never came, or the run was dead before it did
    Extra,      // an input came where the pattern has none
    InRange,    // nothing was out of range and this was the last input
};

struct DeathTally {
    int early = 0;
    int late = 0;
    int missing = 0;
    int extra = 0;
    int inRange = 0;

    int total() const { return early + late + missing + extra + inRange; }
    void add(DeathCause cause);
};

// One click of a click pattern.
struct ClickStat {
    ClickKind kind;

    // Over the passes that follow the pattern: the range the click survived
    // in and its center. The center is the middle of the range where deaths
    // mark both of its ends, and the median of the surviving timings
    // otherwise: an end that no death marks is only where the player clicks.
    double lowX = 0;
    double highX = 0;
    double centerX = 0;
    // The click's median percent, song time and x speed in those passes. The
    // speed is 0 when no pass knew it.
    double pct = 0;
    double songMs = 0;
    double speed = 0;

    // Over every entry that got as far as this click on the pattern, passes
    // and deaths alike: where the player typically clicks and how much that
    // varies. The spread is the median distance from the typical x, scaled
    // to read as a standard deviation.
    double typicalX = 0;
    double spreadX = 0;
    int samples = 0;

    DeathTally deaths;
    // Those of them among the section's latest deaths, which is as many as
    // `Config::killerWindow`, and their share of all of those. They make a
    // killer click, so that one the player has mastered stops being one.
    DeathTally latestDeaths;
    double deathShare = 0;
    bool killer = false;

    // Negative when the player typically clicks before the center: early.
    double biasX() const { return typicalX - centerX; }
};

// A distance in x as milliseconds at `speed` units a second. Nothing when
// the speed is not known.
std::optional<double> toMs(double distance, double speed);

// Two neighboring clicks of a pattern, taken together.
struct ClickLink {
    // The x from the first click to the second, over the passes.
    double lowGap = 0;
    double highGap = 0;
    // How the two clicks' x move together over the passes, from -1 to 1.
    double correlation = 0;
    // How much that x varies over every entry that made both clicks on the
    // pattern, passes and deaths alike, as a click's spread is measured.
    double spreadGap = 0;
    int gapSamples = 0;
    // Deaths in which every input was in range and the second click was the
    // last input, and those of them with a gap that no pass has.
    int inRangeDeaths = 0;
    int offGapDeaths = 0;
    // The second click's success depends on where the first one was.
    bool dependent = false;
};

// Clicks `first` to `last` of a pattern, joined by dependent links.
struct ClickChain {
    int first = 0;
    int last = 0;
};

// One run on a pattern: a pass, or a death judged against it.
struct PatternOutcome {
    bool passed = false;
    // The run's place among the section's entries, in the order they were
    // played, whatever pattern each was on.
    int entry = 0;
    // For a death, the patterns of the section that it does not tell this
    // one from: it ended among the clicks the two have in common, or the
    // other explains it as well. A bit for each by its place in the
    // section's patterns followed by its other patterns, for the first 32.
    std::uint32_t sharedWith = 0;

    // Whether the run says which of this pattern and the pattern at place
    // `other` the player was on: the section's patterns have their places
    // first, and its other patterns come after them.
    bool tellsFrom(int other) const {
        return other < 0 || other >= 32 || (sharedWith & (std::uint32_t{1} << other)) == 0;
    }
    bool operator==(const PatternOutcome&) const = default;
};

// Passes of a section in which each player made the same inputs in the same
// order. The clicks are in the order of the first of those passes.
struct ClickPattern {
    std::vector<ClickStat> clicks;
    std::vector<ClickLink> links;       // links[i] joins clicks i and i + 1
    std::vector<ClickChain> chains;
    int passes = 0;
    int deaths = 0;                     // deaths judged against this pattern
    // Those of the deaths that do not tell this pattern from another one.
    int sharedDeaths = 0;
    // The passes and the deaths, in the order they were played.
    std::vector<PatternOutcome> outcomes;
};

// How many leading clicks two patterns have in common: the same input, with
// surviving ranges that meet. Up to there a run on one pattern cannot be
// told from a run on the other.
int sharedClicks(const ClickPattern& a, const ClickPattern& b);

enum class ClickState {
    TooFewPasses,   // nothing is shown yet
    Backward,       // x does not rise through the section, so x is no clock
    NoPattern,      // enough passes, and no pattern that enough of them share
    Ready,
};

std::string_view nameOf(ClickState state);

struct SectionClicks {
    int section = 0;
    double fromPct = 0;
    double toPct = 100;
    ClickState state = ClickState::TooFewPasses;
    // Counted entries that have a click track.
    int passes = 0;
    int deaths = 0;
    // Deaths that no click answers for: no input came before them.
    int unattributed = 0;
    // Passes whose inputs too few other passes share.
    int otherPasses = 0;
    std::vector<ClickPattern> patterns;     // most passes first; empty unless Ready
    // What those other passes did, as patterns of their own. No death is
    // read against them, so they have passes only. Empty unless Ready.
    std::vector<ClickPattern> otherPatterns;
};

// A click by where it is in the analysis.
struct ClickRef {
    int section = 0;
    int pattern = 0;
    int click = 0;
};

struct ClickAnalysis {
    std::vector<SectionClicks> sections;    // one per section, in level order
    // The tolerance the sections' anchors were found with, in percent: a
    // start belongs to an anchor that is this near. A cue tag is kept by
    // where its section starts, and is matched to a section by the same
    // distance.
    double tolerancePct = 0;
    // The one case the statistics are of. Nothing for the level as the game
    // deals it: every attempt that is not on a fixed seed.
    std::optional<CaseKey> ofCase;
    // Every click that one of its section's latest deaths was put down to,
    // most of them first.
    std::vector<ClickRef> ranked;

    const ClickStat& at(const ClickRef& ref) const;
};

// Where one input of a run is among the clicks that click statistics count:
// the section it belongs to, by the percent of the section's anchor, and its
// place among the inputs that its player made in that section, counted from 0.
struct ClickPlace {
    double anchorPct = 0;
    int place = 0;
    // Where the first of those inputs was, which says where the places are
    // counted from.
    double firstX = 0;

    bool operator==(const ClickPlace&) const = default;
};

// The same of a click of a pattern: its place among the clicks of its
// player, and which click of the pattern the first of those is.
struct ClickOrder {
    int place = 0;
    std::size_t first = 0;
};

ClickOrder orderOf(std::span<const ClickStat> clicks, std::size_t click);

// The places of a run's `inputs`, one for each, for a run that started at
// `startPct`. Nothing for an input before the first section that the run
// entered: click statistics do not count a stretch that begins inside a
// section.
std::vector<std::optional<ClickPlace>> placesOf(
    const ClickAnalysis& analysis, double startPct, std::span<const Click> inputs
);

// Click statistics for every section of `analysis`, from the attempts that
// count toward statistics and have a click track. Statistics cover the whole
// log, apart from killer clicks, which follow the latest deaths. With `only`,
// they are the statistics of that one case instead: from the attempts that
// ran it and that anchors count, whatever set their seed. Attempts on
// different cases are never read together that way.
ClickAnalysis analyzeClicks(
    const LevelLog& log, const ClickLog& clicks, const Analysis& analysis, const Config& config,
    const CaseKey* only = nullptr
);

} // namespace engram
