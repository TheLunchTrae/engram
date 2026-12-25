#pragma once

#include "engram/anchors.hpp"
#include "engram/config.hpp"
#include "engram/types.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace engram {

// How an attempt came to a section: it spawned on the section's anchor, or it
// was already running when it crossed it.
enum class EntryKind { Started, RanIn };

enum class Mastery { New, Acquiring, Review, Maintenance };

std::string_view nameOf(Mastery mastery);

struct Tally {
    int passes = 0;
    int total = 0;

    double rate() const { return total > 0 ? static_cast<double>(passes) / total : 0.0; }
    // Imported counts are as large as a file makes them, so the sums stop at
    // the largest value instead of overflowing.
    void add(bool passed, int count = 1) {
        total = capped(total, count);
        if (passed) passes = capped(passes, count);
    }

private:
    static int capped(int sum, int count) {
        return static_cast<int>(std::min<std::int64_t>(INT32_MAX, static_cast<std::int64_t>(sum) + count));
    }
};

// What one attempt did, in sections. It entered `firstSection` (as
// `firstKind`), passed every section up to `lastPassed`, and died in `failed`
// unless that is -1. An attempt that spawned mid-section and never reached the
// next anchor enters nothing: firstSection is -1.
struct Traversal {
    int firstSection = -1;
    EntryKind firstKind = EntryKind::Started;
    int lastPassed = -1;
    int failed = -1;

    bool entered() const { return firstSection >= 0; }
};

Traversal classify(
    double startPct,
    double endPct,
    double resolution,
    Outcome outcome,
    const std::vector<Anchor>& anchors,
    double tolerancePct
);

// One counted attempt, in time order.
struct Run {
    std::int64_t timeMs = 0;
    std::int64_t day = 0;         // its practice day
    Traversal traversal;
    bool imported = false;
};

// An imported count-only run. It adds to `imported` tallies and nothing else.
struct AggregateRun {
    int count = 0;
    Traversal traversal;
};

// Statistics for a span of consecutive sections: one section, or a range.
struct SpanStats {
    int first = 0;
    int last = 0;
    double fromPct = 0;
    double toPct = 100;

    Tally all;
    Tally started;
    Tally ranIn;
    Tally rolling;            // the most recent warmWindow entries
    Tally cold;               // the first entries of every practice day, imported attempts left out
    Tally recentCold;         // the cold attempts of the most recent coldDays decided days
    Tally recentColdDays;     // of those days, the ones that met the cold bar
    Tally imported;           // count-only history, kept apart from the rest
    int daysPracticed = 0;
    int coldDaysMet = 0;      // most recent decided days in a row that met the cold bar
    // Entries of the player's own it took to become acquired. Imported
    // attempts are not among them.
    std::optional<int> attemptsToCriterion;
    std::optional<std::int64_t> lastPracticedMs;
    int attemptsSincePracticed = 0;   // counted attempts after the last entry
    Mastery mastery = Mastery::New;

    bool acquired() const { return attemptsToCriterion.has_value(); }
};

struct Analysis {
    std::vector<Anchor> anchors;
    std::vector<SpanStats> sections;      // one per anchor, in level order
    std::vector<Run> runs;
    std::vector<AggregateRun> aggregateRuns;

    int sectionCount() const { return static_cast<int>(sections.size()); }
    // Percent at boundary `index`: an anchor, or 100 for the level end.
    double boundaryPct(int index) const;
};

// Anchors always come from the whole log. With a session, only that session's
// attempts are counted and imported history is left out.
Analysis analyze(const LevelLog& log, const Config& config);
Analysis analyzeSession(const LevelLog& log, const Config& config, std::string_view session);

// Statistics for sections `first` to `last` inclusive, taken as one stretch.
SpanStats rangeStats(const Analysis& analysis, int first, int last, const Config& config);

// Results of the most recent `window` attempts at sections `first` to `last`.
Tally recentTally(const Analysis& analysis, int first, int last, int window);

// Whether runs through sections `first` to `last` are stable, for the
// backward chain. They become stable with stablePasses passes among the most
// recent stableWindow entries, and stay stable until the passes fall more
// than kKeepSlack under that. It is replayed from the entries in time order.
struct RunStability {
    bool stable = false;
    Tally recent;
};
RunStability runStability(const Analysis& analysis, int first, int last, const Config& config);

// passes[i][j] is how many counted runs passed sections i to j in one run.
std::vector<std::vector<int>> rangePassCounts(const Analysis& analysis);

} // namespace engram
