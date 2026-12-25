#include "engram/scheduler.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace engram {

namespace {

std::string format(const char* pattern, auto... args) {
    char buffer[200];
    std::snprintf(buffer, sizeof buffer, pattern, args...);
    return buffer;
}

Recommendation span(const Analysis& analysis, SchedulerMode mode, int firstSection, int lastSection) {
    Recommendation result;
    result.mode = mode;
    result.startAnchor = firstSection;
    result.endBoundary = lastSection + 1;
    result.startPct = analysis.boundaryPct(firstSection);
    result.endPct = analysis.boundaryPct(lastSection + 1);
    return result;
}

Recommendation fullRuns(const Analysis& analysis, SchedulerMode mode, std::string reason) {
    Recommendation result = span(analysis, mode, 0, analysis.sectionCount() - 1);
    result.complete = true;
    result.reason = std::move(reason);
    return result;
}

Recommendation blocked(const Analysis& analysis, const Config& config) {
    const int count = analysis.sectionCount();
    for (int i = 0; i < count; ++i) {
        const SpanStats& section = analysis.sections[static_cast<std::size_t>(i)];
        // Acquired is for good and can be one lucky streak, so the section
        // also has to pass that often among its latest attempts.
        const Tally recent = recentTally(analysis, i, i, config.acquireWindow);
        if (section.acquired() && recent.passes >= config.acquirePasses) continue;

        Recommendation result = span(analysis, SchedulerMode::Blocked, i, i);
        if (section.all.total == 0) {
            result.reason = format("Section %d is new.", i + 1);
        } else if (!section.acquired()) {
            result.reason = format(
                "Section %d is not acquired yet: it needs %d passes in %d attempts.",
                i + 1, config.acquirePasses, config.acquireWindow
            );
        } else {
            result.reason = format(
                "Section %d is acquired, but only %d of its last %d attempts passed: it needs %d.",
                i + 1, recent.passes, recent.total, config.acquirePasses
            );
        }
        return result;
    }
    for (int i = 0; i < count; ++i) {
        const SpanStats& section = analysis.sections[static_cast<std::size_t>(i)];
        if (section.mastery == Mastery::Maintenance) continue;
        Recommendation result = span(analysis, SchedulerMode::Blocked, i, i);
        result.reason = format(
            "Section %d is acquired but not in maintenance: cold held on %d of the last %d judged days"
            " (%d needed), warm %d of %d (%d needed).",
            i + 1, section.recentColdDays.passes, section.recentColdDays.total, config.coldDays,
            section.rolling.passes, section.rolling.total, config.warmPasses
        );
        return result;
    }
    return fullRuns(analysis, SchedulerMode::Blocked, "Every section is in maintenance. Play full runs.");
}

// The section the most recent attempts all started on, when there have been
// at least `length` of them in a row.
int repeatedStartSection(const Analysis& analysis, int length) {
    if (length <= 0) return -1;
    int section = -1;
    int seen = 0;
    for (auto run = analysis.runs.rbegin(); run != analysis.runs.rend() && seen < length; ++run) {
        const Traversal& t = run->traversal;
        if (!t.entered() || t.firstKind != EntryKind::Started) continue;
        if (seen > 0 && t.firstSection != section) return -1;
        section = t.firstSection;
        ++seen;
    }
    return seen == length ? section : -1;
}

Recommendation interleaved(const Analysis& analysis, const Config& config, std::int64_t nowMs) {
    const int count = analysis.sectionCount();
    const int avoid = count > 1 ? repeatedStartSection(analysis, config.interleaveRun) : -1;

    // How long ago a section was practiced, in days and in attempts.
    struct Staleness {
        double value = 1;
        double days = 0;
        int attempts = 0;
        bool byAttempts = false;
    };
    const auto stalenessOf = [&](const SpanStats& section) {
        Staleness stale;
        if (!section.lastPracticedMs) return stale;
        stale.days = static_cast<double>(nowMs - *section.lastPracticedMs) / 86'400'000.0;
        stale.attempts = section.attemptsSincePracticed;
        const double byTime = config.recencyHalfLifeDays > 0
            ? 1.0 - std::pow(0.5, stale.days / config.recencyHalfLifeDays)
            : 1.0;
        // Time alone leaves every section of a visit equally fresh after one
        // attempt each, and the ranking then never moves. Attempts elsewhere
        // make a section stale again within the visit. They also stand in
        // when the clock is behind the last attempt and the time is negative.
        const double byAttempts = 1.0 - std::pow(0.5, stale.attempts / kRecencyHalfLifeAttempts);
        stale.byAttempts = byAttempts > byTime;
        stale.value = std::max(byTime, byAttempts);
        return stale;
    };

    int best = -1;
    double bestWeight = -1;
    Staleness bestStaleness;
    for (int i = 0; i < count; ++i) {
        if (i == avoid) continue;
        const SpanStats& section = analysis.sections[static_cast<std::size_t>(i)];

        const double coldGap = section.recentCold.total > 0 ? 1.0 - section.recentCold.rate() : 1.0;
        const Staleness staleness = stalenessOf(section);
        const double nearEnd = section.toPct / 100.0;
        // A negative weight would reward the opposite of what it is named for.
        const double weight = std::max(0.0, config.weightCold) * coldGap
            + std::max(0.0, config.weightRecency) * staleness.value
            + std::max(0.0, config.weightEnd) * nearEnd;
        // Later sections win ties: they are the ones a full run reaches last.
        if (weight >= bestWeight) {
            best = i;
            bestWeight = weight;
            bestStaleness = staleness;
        }
    }

    Recommendation result = span(analysis, SchedulerMode::Interleaved, std::max(best, 0), std::max(best, 0));
    const SpanStats& section = analysis.sections[static_cast<std::size_t>(std::max(best, 0))];
    if (section.all.total == 0) {
        result.reason = format("Section %d has not been practiced yet.", best + 1);
    } else if (bestStaleness.byAttempts) {
        result.reason = format(
            "Section %d: cold %d of %d on recent days, last practiced %d attempt%s ago.",
            best + 1, section.recentCold.passes, section.recentCold.total,
            bestStaleness.attempts, bestStaleness.attempts == 1 ? "" : "s"
        );
    } else {
        result.reason = format(
            "Section %d: cold %d of %d on recent days, last practiced %.1f days ago.",
            best + 1, section.recentCold.passes, section.recentCold.total, bestStaleness.days
        );
    }
    return result;
}

Recommendation backwardChain(const Analysis& analysis, const Config& config) {
    const int count = analysis.sectionCount();
    for (int start = count - 1; start >= 0; --start) {
        const RunStability run = runStability(analysis, start, count - 1, config);
        if (run.stable) continue;

        Recommendation result = span(analysis, SchedulerMode::BackwardChain, start, count - 1);
        result.reason = format(
            "Runs from %.1f%% to the end are not stable yet: %d of the last %d, %d needed.",
            result.startPct, run.recent.passes, run.recent.total, config.stablePasses
        );
        return result;
    }
    return fullRuns(
        analysis, SchedulerMode::BackwardChain,
        "The chain has reached the level start. Play full runs."
    );
}

Recommendation growingWindows(const Analysis& analysis, const Config& config) {
    const int count = analysis.sectionCount();
    const auto passes = rangePassCounts(analysis);
    for (int size = 1; size <= count; ++size) {
        for (int first = 0; first + size <= count; ++first) {
            const int last = first + size - 1;
            const int done = passes[static_cast<std::size_t>(first)][static_cast<std::size_t>(last)];
            if (done >= config.windowPasses) continue;

            Recommendation result = span(analysis, SchedulerMode::GrowingWindows, first, last);
            result.reason = format(
                "Stage %d of %d: a window of %d section%s, passed %d of %d times.",
                size, count, size, size == 1 ? "" : "s", done, config.windowPasses
            );
            return result;
        }
    }
    return fullRuns(
        analysis, SchedulerMode::GrowingWindows, "Every window is passed. Play full runs."
    );
}

} // namespace

std::string_view nameOf(SchedulerMode mode) {
    switch (mode) {
        case SchedulerMode::Blocked: return "blocked";
        case SchedulerMode::Interleaved: return "interleaved";
        case SchedulerMode::BackwardChain: return "backward-chain";
        case SchedulerMode::GrowingWindows: return "growing-windows";
    }
    return "blocked";
}

std::optional<SchedulerMode> schedulerModeFromString(std::string_view text) {
    if (text == "blocked") return SchedulerMode::Blocked;
    if (text == "interleaved") return SchedulerMode::Interleaved;
    if (text == "backward-chain") return SchedulerMode::BackwardChain;
    if (text == "growing-windows") return SchedulerMode::GrowingWindows;
    return std::nullopt;
}

Recommendation recommend(
    const Analysis& analysis, SchedulerMode mode, const Config& config, std::int64_t nowMs
) {
    if (analysis.sectionCount() == 0) return {};
    switch (mode) {
        case SchedulerMode::Blocked: return blocked(analysis, config);
        case SchedulerMode::Interleaved: return interleaved(analysis, config, nowMs);
        case SchedulerMode::BackwardChain: return backwardChain(analysis, config);
        case SchedulerMode::GrowingWindows: return growingWindows(analysis, config);
    }
    return {};
}

} // namespace engram
