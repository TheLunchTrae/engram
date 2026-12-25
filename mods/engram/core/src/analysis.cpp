#include "engram/analysis.hpp"

#include <algorithm>
#include <deque>
#include <map>

namespace engram {

std::string_view nameOf(Mastery mastery) {
    switch (mastery) {
        case Mastery::New: return "new";
        case Mastery::Acquiring: return "acquiring";
        case Mastery::Review: return "review";
        case Mastery::Maintenance: return "maintenance";
    }
    return "new";
}

double Analysis::boundaryPct(int index) const {
    if (index < 0) return 0;
    if (index >= static_cast<int>(anchors.size())) return 100;
    return anchors[static_cast<std::size_t>(index)].pct;
}

Traversal classify(
    double startPct,
    double endPct,
    double resolution,
    Outcome outcome,
    const std::vector<Anchor>& anchors,
    double tolerancePct
) {
    Traversal result;
    const int count = static_cast<int>(anchors.size());
    if (count == 0) return result;

    const bool completed = outcome == Outcome::Completed;
    // A floored percent stands for its whole bucket; the middle is the
    // unbiased guess for where the attempt really ended.
    const double end = endPct + resolution / 2;
    const auto boundary = [&](int index) {
        return index < count ? anchors[static_cast<std::size_t>(index)].pct : 100.0;
    };
    // The level end is only reached by completing: no death lands on 100%.
    const auto reached = [&](int index) {
        return completed || (index < count && end >= boundary(index));
    };

    int first = 0;
    if (const auto snapped = snapToAnchor(anchors, startPct, resolution, tolerancePct)) {
        first = *snapped;
        result.firstKind = EntryKind::Started;
    } else {
        // A start between anchors plays only part of its section, so that
        // section is not judged. Later sections are entered running.
        first = count;
        for (int i = 0; i < count; ++i) {
            if (boundary(i) > startPct) {
                first = i;
                break;
            }
        }
        if (first == count || !reached(first)) return result;
        result.firstKind = EntryKind::RanIn;
    }

    result.firstSection = first;
    result.lastPassed = first - 1;
    for (int section = first; section < count; ++section) {
        if (reached(section + 1)) {
            result.lastPassed = section;
            continue;
        }
        if (outcome == Outcome::Died) result.failed = section;
        break;
    }
    return result;
}

namespace {

struct Entry {
    std::int64_t timeMs = 0;
    std::int64_t day = 0;
    bool passed = false;
    EntryKind kind = EntryKind::Started;
    bool imported = false;
};

// Whether a traversal produced a result for sections first..last, and which.
bool spanEntry(const Traversal& t, int first, int last, bool& passed, EntryKind& kind) {
    if (!t.entered() || first < t.firstSection) return false;
    const bool passedAll = t.lastPassed >= last;
    const bool failedInside = t.failed >= first && t.failed <= last;
    // An abort inside the span proves nothing either way.
    if (!passedAll && !failedInside) return false;
    passed = passedAll;
    kind = first == t.firstSection ? t.firstKind : EntryKind::RanIn;
    return true;
}

// The most recent entries, as many as a rule's window holds.
class RecentWindow {
public:
    explicit RecentWindow(int size) : m_size(std::max(0, size)) {}

    void add(bool passed) {
        m_results.push_back(passed);
        if (passed) ++m_passes;
        if (m_results.size() > m_size) {
            if (m_results.front()) --m_passes;
            m_results.pop_front();
        }
    }
    Tally tally() const { return {m_passes, static_cast<int>(m_results.size())}; }

private:
    std::size_t m_size;
    std::deque<bool> m_results;
    int m_passes = 0;
};

enum class ColdDay { Met, Missed, Undecided };

ColdDay judgeColdDay(const Tally& cold, const Config& config) {
    if (cold.passes >= config.coldPassesPerDay) return ColdDay::Met;
    const int remaining = std::max(0, config.coldAttemptsPerDay - cold.total);
    return cold.passes + remaining < config.coldPassesPerDay ? ColdDay::Missed : ColdDay::Undecided;
}

// Cold attempts by practice day. Keyed by day, not by order: with a change of
// time zone an entry can fall on an earlier day than the entry before it.
using ColdDays = std::map<std::int64_t, Tally>;

// How many of the most recent decided days in a row met the cold bar, counted
// up to `limit`. A day with too few cold attempts to decide either way is
// skipped; a missed day ends the streak.
int coldStreak(const ColdDays& days, const Config& config, int limit) {
    int met = 0;
    for (auto day = days.rbegin(); day != days.rend() && met < limit; ++day) {
        const ColdDay verdict = judgeColdDay(day->second, config);
        if (verdict == ColdDay::Undecided) continue;
        if (verdict == ColdDay::Missed) break;
        ++met;
    }
    return met;
}

void summarize(const std::vector<Entry>& entries, const Config& config, SpanStats& stats) {
    RecentWindow acquiring(config.acquireWindow);
    RecentWindow warm(config.warmWindow);
    ColdDays days;
    int ownEntries = 0;
    bool holdsCold = config.coldDays <= 0;
    bool maintained = false;

    for (const Entry& entry : entries) {
        stats.all.add(entry.passed);
        (entry.kind == EntryKind::Started ? stats.started : stats.ranIn).add(entry.passed);
        stats.lastPracticedMs = entry.timeMs;
        warm.add(entry.passed);

        Tally& coldToday = days[entry.day];
        // An imported run is one of the runs its source timed, and the runs
        // of that day it only counted are not among the entries. Its place in
        // the day and in a row of attempts is therefore not known, so it is
        // no cold attempt and no step toward acquiring.
        if (!entry.imported) {
            ++ownEntries;
            acquiring.add(entry.passed);
            if (!stats.attemptsToCriterion && acquiring.tally().passes >= config.acquirePasses) {
                stats.attemptsToCriterion = ownEntries;
            }
            if (coldToday.total < config.coldAttemptsPerDay) {
                coldToday.add(entry.passed);
                stats.cold.add(entry.passed);
                holdsCold = coldStreak(days, config, config.coldDays) >= config.coldDays;
            }
        }

        // Maintenance is entered at the warm bar and kept until the warm
        // tally falls more than kKeepSlack under it, so that a section at
        // the bar does not change state with every attempt. The state is
        // replayed from the entries each time and stored nowhere.
        if (!stats.acquired()) continue;
        const int warmPasses = warm.tally().passes;
        if (holdsCold && warmPasses >= config.warmPasses) {
            maintained = true;
        } else if (!holdsCold || warmPasses < std::max(1, config.warmPasses - kKeepSlack)) {
            maintained = false;
        }
    }
    stats.daysPracticed = static_cast<int>(days.size());
    stats.rolling = warm.tally();
    stats.coldDaysMet = coldStreak(days, config, static_cast<int>(days.size()));

    for (auto day = days.rbegin(); day != days.rend() && stats.recentColdDays.total < config.coldDays; ++day) {
        const ColdDay verdict = judgeColdDay(day->second, config);
        if (verdict == ColdDay::Undecided) continue;
        stats.recentColdDays.add(verdict == ColdDay::Met);
        stats.recentCold.add(true, day->second.passes);
        stats.recentCold.add(false, day->second.total - day->second.passes);
    }

    if (stats.all.total == 0) {
        stats.mastery = Mastery::New;
    } else if (!stats.acquired()) {
        stats.mastery = Mastery::Acquiring;
    } else {
        stats.mastery = maintained ? Mastery::Maintenance : Mastery::Review;
    }
}

SpanStats spanStats(const Analysis& analysis, int first, int last, const Config& config) {
    SpanStats stats;
    stats.first = first;
    stats.last = last;
    stats.fromPct = analysis.boundaryPct(first);
    stats.toPct = analysis.boundaryPct(last + 1);

    std::vector<Entry> entries;
    for (std::size_t i = 0; i < analysis.runs.size(); ++i) {
        const Run& run = analysis.runs[i];
        Entry entry{run.timeMs, run.day, false, EntryKind::Started, run.imported};
        if (!spanEntry(run.traversal, first, last, entry.passed, entry.kind)) continue;
        entries.push_back(entry);
        stats.attemptsSincePracticed = static_cast<int>(analysis.runs.size() - 1 - i);
    }
    summarize(entries, config, stats);

    for (const auto& aggregate : analysis.aggregateRuns) {
        bool passed = false;
        EntryKind kind = EntryKind::Started;
        if (spanEntry(aggregate.traversal, first, last, passed, kind)) {
            stats.imported.add(passed, aggregate.count);
        }
    }
    return stats;
}

Analysis build(const LevelLog& log, const Config& config, const std::string_view* session) {
    Analysis analysis;
    analysis.anchors = discoverAnchors(log, config);

    std::vector<const Attempt*> counted;
    for (const auto& attempt : log.attempts) {
        if (!attempt.countedInStatistics(config.countFlagged)) continue;
        if (session && attempt.session != *session) continue;
        counted.push_back(&attempt);
    }
    // Imported attempts are appended long after they happened.
    std::stable_sort(counted.begin(), counted.end(), [](const Attempt* a, const Attempt* b) {
        return a->timeMs < b->timeMs;
    });

    analysis.runs.reserve(counted.size());
    for (const Attempt* attempt : counted) {
        analysis.runs.push_back({
            attempt->timeMs,
            practiceDay(attempt->timeMs, attempt->tzOffsetMin),
            classify(
                attempt->startPct, attempt->endPct, attempt->pctResolution, attempt->outcome,
                analysis.anchors, config.anchorTolerancePct
            ),
            attempt->imported(),
        });
    }

    if (!session) {
        for (const auto& aggregate : log.aggregates) {
            analysis.aggregateRuns.push_back({
                aggregate.count,
                classify(
                    aggregate.startPct, aggregate.endPct, aggregate.pctResolution, aggregate.outcome,
                    analysis.anchors, config.anchorTolerancePct
                ),
            });
        }
    }

    const int count = static_cast<int>(analysis.anchors.size());
    analysis.sections.reserve(static_cast<std::size_t>(count));
    for (int i = 0; i < count; ++i) analysis.sections.push_back(spanStats(analysis, i, i, config));
    return analysis;
}

} // namespace

Analysis analyze(const LevelLog& log, const Config& config) {
    return build(log, config, nullptr);
}

Analysis analyzeSession(const LevelLog& log, const Config& config, std::string_view session) {
    return build(log, config, &session);
}

SpanStats rangeStats(const Analysis& analysis, int first, int last, const Config& config) {
    const int count = analysis.sectionCount();
    first = std::clamp(first, 0, std::max(0, count - 1));
    last = std::clamp(last, first, std::max(first, count - 1));
    return spanStats(analysis, first, last, config);
}

Tally recentTally(const Analysis& analysis, int first, int last, int window) {
    Tally tally;
    for (auto run = analysis.runs.rbegin(); run != analysis.runs.rend() && tally.total < window; ++run) {
        bool passed = false;
        EntryKind kind = EntryKind::Started;
        if (spanEntry(run->traversal, first, last, passed, kind)) tally.add(passed);
    }
    return tally;
}

RunStability runStability(const Analysis& analysis, int first, int last, const Config& config) {
    RecentWindow window(config.stableWindow);
    bool stable = false;
    for (const auto& run : analysis.runs) {
        bool passed = false;
        EntryKind kind = EntryKind::Started;
        if (!spanEntry(run.traversal, first, last, passed, kind)) continue;
        window.add(passed);
        const int passes = window.tally().passes;
        if (passes >= config.stablePasses) {
            stable = true;
        } else if (passes < std::max(1, config.stablePasses - kKeepSlack)) {
            stable = false;
        }
    }
    return {stable, window.tally()};
}

std::vector<std::vector<int>> rangePassCounts(const Analysis& analysis) {
    const auto count = static_cast<std::size_t>(analysis.sectionCount());
    // histogram[f][p]: runs that entered at section f and last passed section p.
    std::vector<std::vector<int>> passes(count, std::vector<int>(count, 0));
    for (const auto& run : analysis.runs) {
        const Traversal& t = run.traversal;
        if (!t.entered() || t.lastPassed < t.firstSection) continue;
        ++passes[static_cast<std::size_t>(t.firstSection)][static_cast<std::size_t>(t.lastPassed)];
    }
    // A run from f to p passes every stretch i..j with f <= i and j <= p, so
    // sum the histogram over earlier entries and later last-passed sections.
    for (std::size_t i = 0; i < count; ++i) {
        for (std::size_t j = count; j-- > 0;) {
            if (j + 1 < count) passes[i][j] += passes[i][j + 1];
        }
    }
    for (std::size_t i = 1; i < count; ++i) {
        for (std::size_t j = 0; j < count; ++j) passes[i][j] += passes[i - 1][j];
    }
    return passes;
}

} // namespace engram
