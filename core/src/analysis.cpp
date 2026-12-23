#include "engram/analysis.hpp"

#include <algorithm>
#include <deque>

namespace engram {

std::string_view nameOf(EntryKind kind) {
    return kind == EntryKind::Started ? "started" : "ran-in";
}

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
            if (boundary(i) > startPct + resolution) {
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

enum class ColdDay { Met, Missed, Undecided };

ColdDay judgeColdDay(int passes, int total, const Config& config) {
    if (passes >= config.coldPassesPerDay) return ColdDay::Met;
    const int remaining = std::max(0, config.coldAttemptsPerDay - total);
    return passes + remaining < config.coldPassesPerDay ? ColdDay::Missed : ColdDay::Undecided;
}

void summarize(const std::vector<Entry>& entries, const Config& config, SpanStats& stats) {
    std::deque<bool> window;
    int windowPasses = 0;

    std::vector<Tally> coldByDay;
    std::int64_t currentDay = 0;

    for (std::size_t i = 0; i < entries.size(); ++i) {
        const Entry& entry = entries[i];
        stats.all.add(entry.passed);
        (entry.kind == EntryKind::Started ? stats.started : stats.ranIn).add(entry.passed);
        stats.lastPracticedMs = entry.timeMs;

        window.push_back(entry.passed);
        if (entry.passed) ++windowPasses;
        if (static_cast<int>(window.size()) > config.acquireWindow) {
            if (window.front()) --windowPasses;
            window.pop_front();
        }
        if (!stats.attemptsToCriterion && windowPasses >= config.acquirePasses) {
            stats.attemptsToCriterion = static_cast<int>(i) + 1;
        }

        if (coldByDay.empty() || entry.day != currentDay) {
            coldByDay.emplace_back();
            currentDay = entry.day;
        }
        if (coldByDay.back().total < config.coldAttemptsPerDay) {
            coldByDay.back().add(entry.passed);
            stats.cold.add(entry.passed);
        }
    }
    stats.daysPracticed = static_cast<int>(coldByDay.size());

    const std::size_t warmStart =
        entries.size() > static_cast<std::size_t>(std::max(0, config.warmWindow))
            ? entries.size() - static_cast<std::size_t>(config.warmWindow)
            : 0;
    for (std::size_t i = warmStart; i < entries.size(); ++i) stats.rolling.add(entries[i].passed);

    // Count back from the most recent day. A day with too few cold attempts
    // to decide either way is skipped; a missed day ends the streak.
    for (auto day = coldByDay.rbegin(); day != coldByDay.rend(); ++day) {
        const ColdDay verdict = judgeColdDay(day->passes, day->total, config);
        if (verdict == ColdDay::Undecided) continue;
        if (verdict == ColdDay::Missed) break;
        ++stats.coldDaysMet;
    }

    if (stats.all.total == 0) {
        stats.mastery = Mastery::New;
    } else if (!stats.acquired()) {
        stats.mastery = Mastery::Acquiring;
    } else if (stats.coldDaysMet >= config.coldDays && stats.rolling.passes >= config.warmPasses) {
        stats.mastery = Mastery::Maintenance;
    } else {
        stats.mastery = Mastery::Review;
    }
}

SpanStats spanStats(const Analysis& analysis, int first, int last, const Config& config) {
    SpanStats stats;
    stats.first = first;
    stats.last = last;
    stats.fromPct = analysis.boundaryPct(first);
    stats.toPct = analysis.boundaryPct(last + 1);

    std::vector<Entry> entries;
    for (const auto& run : analysis.runs) {
        Entry entry{run.timeMs, run.day, false, EntryKind::Started};
        if (spanEntry(run.traversal, first, last, entry.passed, entry.kind)) entries.push_back(entry);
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
        if (attempt.flagged() && !config.countFlagged) continue;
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
            localDay(attempt->timeMs, attempt->tzOffsetMin),
            classify(
                attempt->startPct, attempt->endPct, attempt->pctResolution, attempt->outcome,
                analysis.anchors, config.anchorTolerancePct
            ),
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
