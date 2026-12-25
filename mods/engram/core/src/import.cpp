#include "engram/import.hpp"

#include <algorithm>
#include <iterator>
#include <utility>

namespace engram {

namespace {

ImportResult importDeathTrackerFiles(
    const std::vector<std::string>& files, std::int64_t levelId, const LevelLog& log
) {
    ImportResult all;
    for (const auto& file : files) {
        ImportResult one = importDeathTracker(file, levelId, log);
        if (!one.ok()) return one;
        std::move(one.attempts.begin(), one.attempts.end(), std::back_inserter(all.attempts));
        std::move(one.aggregates.begin(), one.aggregates.end(), std::back_inserter(all.aggregates));
        all.skippedCheated += one.skippedCheated;
        all.skippedOverlap += one.skippedOverlap;
        all.skippedInvalid += one.skippedInvalid;
    }
    // Each file's attempts are in order already.
    std::stable_sort(all.attempts.begin(), all.attempts.end(), [](const Attempt& a, const Attempt& b) {
        return a.timeMs < b.timeMs;
    });
    return all;
}

bool skippedAny(const ImportResult& result) {
    return result.skippedCheated > 0 || result.skippedOverlap > 0 || result.skippedInvalid > 0;
}

// Whether the source held something, and none of it in a form known here.
bool unreadable(const ImportResult& result) {
    return !result.ok()
        || (result.empty() && result.skippedInvalid > 0 && result.skippedCheated == 0 && result.skippedOverlap == 0);
}

std::string_view sourceName(Source source) {
    return source == Source::DeathTracker ? "Death Tracker" : "Geometry Dash";
}

std::string counted(int count, const char* one, const char* many) {
    return std::to_string(count) + " " + (count == 1 ? one : many);
}

std::string skipped(const ImportResult& result) {
    std::string text;
    if (result.skippedCheated > 0) {
        text += " Skipped " + counted(result.skippedCheated, "cheated run", "cheated runs") + ".";
    }
    if (result.skippedOverlap > 0) {
        text += " Skipped " + counted(result.skippedOverlap, "run", "runs") + " from when Engram was recording.";
    }
    if (result.skippedInvalid > 0) {
        text += " Skipped " + counted(result.skippedInvalid, "entry", "entries") + " that could not be read.";
    }
    return text;
}

} // namespace

int ImportResult::aggregateRuns() const {
    std::int64_t total = 0;
    for (const auto& aggregate : aggregates) total += aggregate.count;
    return static_cast<int>(std::min<std::int64_t>(total, 2'000'000'000));
}

std::vector<std::string> deathTrackerKeys(std::int64_t levelId, bool mainLevel) {
    if (levelId <= 0) return {};
    const std::string id = std::to_string(levelId);
    if (mainLevel) return {id + "-local"};
    return {id, id + "-daily", id + "-gauntlet"};
}

History readHistory(
    const std::vector<std::string>& deathTrackerFiles, const NativeData& game, std::int64_t levelId, const LevelLog& log
) {
    const auto begun = log.importedSource();
    History tracked{Source::DeathTracker, {}};
    if (begun != Source::GdNative) {
        tracked.result = importDeathTrackerFiles(deathTrackerFiles, levelId, log);
        if (begun || !tracked.result.empty() || unreadable(tracked.result)) return tracked;
    }
    History counts{Source::GdNative, importNative(game, levelId)};
    // With nothing from either, the one that left something out can say why.
    return counts.result.empty() && skippedAny(tracked.result) ? tracked : counts;
}

std::string nothingToImport(const History& history, const LevelLog& log) {
    if (!history.result.ok()) return "Death Tracker's history for this level could not be read.";
    if (!history.result.empty()) return {};
    if (skippedAny(history.result)) {
        return "There is nothing to import from " + std::string(sourceName(history.source)) + "."
            + skipped(history.result);
    }
    if (log.importedSource() == Source::DeathTracker) {
        return "An earlier import from Death Tracker did not finish, and Death Tracker's file for this level "
               "is missing or empty. Put the file back to finish the import.";
    }
    return "There is no earlier history to import for this level.";
}

std::string importSummary(const History& history) {
    return "Imported " + counted(static_cast<int>(history.result.attempts.size()), "attempt", "attempts") + " and "
        + counted(history.result.aggregateRuns(), "counted run", "counted runs") + " from "
        + std::string(sourceName(history.source)) + "." + skipped(history.result);
}

ImportMarker makeImportMarker(const ImportResult& result, Source source, std::int64_t nowMs) {
    ImportMarker marker;
    marker.source = source;
    marker.timeMs = nowMs;
    marker.attempts = static_cast<int>(result.attempts.size());
    marker.aggregates = static_cast<int>(result.aggregates.size());
    marker.aggregateRuns = result.aggregateRuns();
    marker.skippedCheated = result.skippedCheated;
    marker.skippedOverlap = result.skippedOverlap;
    marker.skippedInvalid = result.skippedInvalid;
    return marker;
}

} // namespace engram
