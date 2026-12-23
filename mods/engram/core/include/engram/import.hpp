#pragma once

#include "engram/types.hpp"

#include <cstdint>
#include <optional>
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
    int skippedOverlap = 0;     // runs dated inside the time the mod's own log already covers
    int skippedInvalid = 0;     // entries that could not be read
    std::string error;      // set when the input could not be read at all

    bool ok() const { return error.empty(); }
    bool empty() const { return attempts.empty() && aggregates.empty(); }
    int aggregateRuns() const;
};

// The session label imported attempts carry.
inline constexpr std::string_view kImportedSession = "imported";

// Reads a Death Tracker `general.dt` file: the current `entries` format and
// the older percent-keyed maps. Session files are not needed: they repeat or
// derive from what general.dt holds. `tzOffsetMin` dates the replayed
// attempts, which the file stores in UTC seconds. Death Tracker keeps
// recording while Engram does, so runs stamped at or after `beforeMs` (the
// first attempt of Engram's own log) are skipped as already logged; counts
// with no timestamp cannot be dated and are always kept.
ImportResult importDeathTracker(
    std::string_view generalJson,
    std::int64_t levelId,
    int tzOffsetMin,
    std::optional<std::int64_t> beforeMs = std::nullopt
);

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

// The marker that records an import in the log.
ImportMarker makeImportMarker(const ImportResult& result, Source source, std::int64_t nowMs);

} // namespace engram
