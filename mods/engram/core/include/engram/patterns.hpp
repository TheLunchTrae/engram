#pragma once

#include "engram/analysis.hpp"
#include "engram/clicks.hpp"
#include "engram/config.hpp"
#include "engram/types.hpp"

#include <optional>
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
    Missing,    // the click never came
    Extra,      // an input came where the pattern has none
    InRange,    // nothing was out of range and this was the last input
};

std::string_view nameOf(DeathCause cause);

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
    // in and the middle of it, which is the median and so the centre of the
    // surviving timings.
    double lowX = 0;
    double highX = 0;
    double centreX = 0;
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
    double deathShare = 0;      // of the section's deaths that have a click track
    bool killer = false;

    // Negative when the player typically clicks before the centre of the
    // surviving timings: early.
    double biasX() const { return typicalX - centreX; }
};

// A distance in x as milliseconds at `speed` units a second. Nothing when
// the speed is not known.
std::optional<double> toMs(double distance, double speed);

// Two neighbouring clicks of a pattern, taken together.
struct ClickLink {
    // The x from the first click to the second, over the passes.
    double lowGap = 0;
    double highGap = 0;
    // How the two clicks' x move together over the passes, from -1 to 1.
    double correlation = 0;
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

// Passes of a section with the same inputs in the same order.
struct ClickPattern {
    std::vector<ClickStat> clicks;
    std::vector<ClickLink> links;       // links[i] joins clicks i and i + 1
    std::vector<ClickChain> chains;
    int passes = 0;
    int deaths = 0;                     // deaths judged against this pattern
};

enum class ClickState {
    TooFewPasses,   // nothing is shown yet
    Backwards,      // x does not rise through the section, so x is no clock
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
};

// A click by where it is in the analysis.
struct ClickRef {
    int section = 0;
    int pattern = 0;
    int click = 0;
};

struct ClickAnalysis {
    std::vector<SectionClicks> sections;    // one per section, in level order
    // Every click a death was put down to, most deaths first.
    std::vector<ClickRef> ranked;

    const ClickStat& at(const ClickRef& ref) const;
};

// Click statistics for every section of `analysis`, from the attempts that
// count and have a click track. Statistics cover the whole log.
ClickAnalysis analyzeClicks(
    const LevelLog& log, const ClickLog& clicks, const Analysis& analysis, const Config& config
);

} // namespace engram
