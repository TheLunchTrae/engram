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
        if (section.acquired()) continue;
        Recommendation result = span(analysis, SchedulerMode::Blocked, i, i);
        result.reason = section.all.total == 0
            ? format("Section %d is new.", i + 1)
            : format(
                "Section %d is not acquired yet: it needs %d passes in %d attempts.",
                i + 1, config.acquirePasses, config.acquireWindow
            );
        return result;
    }
    for (int i = 0; i < count; ++i) {
        const SpanStats& section = analysis.sections[static_cast<std::size_t>(i)];
        if (section.mastery == Mastery::Maintenance) continue;
        Recommendation result = span(analysis, SchedulerMode::Blocked, i, i);
        result.reason = format(
            "Section %d is acquired but not in maintenance: cold %d of %d, warm %d of %d.",
            i + 1, section.cold.passes, section.cold.total, section.rolling.passes, section.rolling.total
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

    int best = -1;
    double bestWeight = -1;
    double bestDays = 0;
    for (int i = 0; i < count; ++i) {
        if (i == avoid) continue;
        const SpanStats& section = analysis.sections[static_cast<std::size_t>(i)];

        const double coldGap = section.cold.total > 0 ? 1.0 - section.cold.rate() : 1.0;
        double days = -1;
        double recency = 1.0;
        if (section.lastPracticedMs) {
            days = std::max(0.0, static_cast<double>(nowMs - *section.lastPracticedMs) / 86'400'000.0);
            recency = config.recencyHalfLifeDays > 0
                ? 1.0 - std::pow(0.5, days / config.recencyHalfLifeDays)
                : 1.0;
        }
        const double nearEnd = section.toPct / 100.0;
        // A negative weight would reward the opposite of what it is named for.
        const double weight = std::max(0.0, config.weightCold) * coldGap
            + std::max(0.0, config.weightRecency) * recency + std::max(0.0, config.weightEnd) * nearEnd;
        // Later sections win ties: they are the ones a full run reaches last.
        if (weight >= bestWeight) {
            best = i;
            bestWeight = weight;
            bestDays = days;
        }
    }

    Recommendation result = span(analysis, SchedulerMode::Interleaved, std::max(best, 0), std::max(best, 0));
    const SpanStats& section = analysis.sections[static_cast<std::size_t>(std::max(best, 0))];
    if (section.all.total == 0) {
        result.reason = format("Section %d has not been practiced yet.", best + 1);
    } else {
        result.reason = format(
            "Section %d: cold %d of %d, last practiced %.1f days ago.",
            best + 1, section.cold.passes, section.cold.total, std::max(0.0, bestDays)
        );
    }
    return result;
}

Recommendation backwardChain(const Analysis& analysis, const Config& config) {
    const int count = analysis.sectionCount();
    for (int start = count - 1; start >= 0; --start) {
        const Tally recent = recentTally(analysis, start, count - 1, config.stableWindow);
        if (recent.passes >= config.stablePasses) continue;

        Recommendation result = span(analysis, SchedulerMode::BackwardChain, start, count - 1);
        result.reason = format(
            "Runs from %.1f%% to the end are not stable yet: %d of the last %d, %d needed.",
            result.startPct, recent.passes, recent.total, config.stablePasses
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
