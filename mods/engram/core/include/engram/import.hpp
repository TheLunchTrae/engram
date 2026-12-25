#pragma once

#include "engram/types.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace engram {

// What an importer read. Attempts are runs with real start timestamps, ready
// to replay; everything else is a count-only aggregate.
struct ImportResult {
    std::vector<Attempt> attempts;
    std::vector<Aggregate> aggregates;
    int skippedCheated = 0;
    int skippedOverlap = 0;     // runs from times when the mod itself was recording
    int skippedInvalid = 0;     // parts of the source that could not be read
    std::string error;      // set when the input could not be read at all

    bool ok() const { return error.empty(); }
    bool empty() const { return attempts.empty() && aggregates.empty(); }
    int aggregateRuns() const;
};

// The session label imported attempts carry.
inline constexpr std::string_view kImportedSession = "imported";

// Reads a Death Tracker `general.dt` file: the current `entries` format and
// the older percent-keyed maps. Session files are not needed: they repeat or
// derive from what general.dt holds. Death Tracker keeps recording while
// Engram does, so runs from times when `log` was being recorded are skipped
// as already logged; counts with no timestamp cannot be dated and are always
// kept. The file stores UTC seconds and no local offset, so the attempts'
// offset is left for the caller to fill in.
ImportResult importDeathTracker(std::string_view generalJson, std::int64_t levelId, const LevelLog& log);

// Geometry Dash's own death data, as GJGameLevel stores it.
struct NativeData {
    std::string deathsPerPercent;        // "percent,count,..."
    std::string startPosDeathCounts;     // "start,end,count,..."
    std::string sessionLog;              // "unix:deaths:runs:playtime:best|..."
    std::string currentSessionAttempts;  // deaths of the session still open
    std::string startPosAttemptHistory;  // runs of the session still open
    int completions = 0;
};

// Counts only. The all-time totals and the session history describe the same
// deaths, so each run takes the larger of the two counts, never their sum.
ImportResult importNative(const NativeData& data, std::int64_t levelId);

// The names of the folders in which Death Tracker may keep one level's
// general.dt. It keeps an online level's own page, its daily or weekly page
// and its gauntlet page apart, and a run is in exactly one of them. Empty for
// a level without an ID.
std::vector<std::string> deathTrackerKeys(std::int64_t levelId, bool mainLevel);

// A level's earlier history, from the one source it is imported from.
struct History {
    Source source = Source::GdNative;
    ImportResult result;
};

// Reads the history that an import into `log` brings in. `deathTrackerFiles`
// holds the text of every general.dt there is for the level. They win over
// the game's own counts: the two describe many of the same runs and nothing
// says which, so they are never added up. The game's counts are read when
// Death Tracker's files hold nothing to import. They are not when nothing in
// the files could be read, because an import is done once and would lock out
// what a later version may read. An unfinished import in the log is finished
// from the source it began with.
History readHistory(
    const std::vector<std::string>& deathTrackerFiles,
    const NativeData& game,
    std::int64_t levelId,
    const LevelLog& log
);

// Why an import of `history` into `log` would bring in nothing, in the
// player's words. Empty when there is something to import.
std::string nothingToImport(const History& history, const LevelLog& log);

// What an import brought in and what it left out, in the player's words.
std::string importSummary(const History& history);

// The marker that records an import in the log.
ImportMarker makeImportMarker(const ImportResult& result, Source source, std::int64_t nowMs);

} // namespace engram
