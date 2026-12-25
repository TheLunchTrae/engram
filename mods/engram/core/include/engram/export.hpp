#pragma once

#include "engram/clicks.hpp"
#include "engram/config.hpp"
#include "engram/cues.hpp"
#include "engram/scheduler.hpp"
#include "engram/seeds.hpp"
#include "engram/types.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace engram {

// Bump when a field changes meaning or goes away; adding fields does not need
// it. docs/developer/formats.md describes the schema.
inline constexpr int kExportSchemaVersion = 1;

struct ExportInfo {
    std::string levelKey;
    std::string levelName;
    std::int64_t levelId = 0;
    std::int64_t generatedAtMs = 0;
    std::string modVersion;
    SchedulerMode schedulerMode = SchedulerMode::Blocked;
};

// What is on record for a level.
struct LevelRecords {
    const LevelLog& log;
    const ClickLog& clicks;
    const std::vector<LabTiming>& labTimings;
    const std::vector<CueTag>& cueTags;
    std::span<const SavedCase> savedCases = {};
};

// Everything known about a level: anchors, per-section and per-range
// statistics, the current recommendation, click statistics, cues, lab
// timings, cue tags, saved cases and the raw records.
std::string exportLevel(const LevelRecords& records, const Config& config, const ExportInfo& info);

// The same shape for one session: the level's anchors, with statistics and
// records limited to that session's attempts. Click statistics need more
// passes than a session has and are left out; the session's click tracks
// are in.
std::string exportSession(
    const LevelRecords& records, const Config& config, const ExportInfo& info, std::string_view session
);

// The file name of a session export. The session ID is read from the log,
// which a person may have edited or been given: anything but letters, digits
// and dashes in it could name a file outside the export folder, so such an ID
// is replaced by `fallback`.
std::string sessionExportName(std::string_view session, std::string_view fallback);

} // namespace engram
