#pragma once

#include "engram/config.hpp"
#include "engram/scheduler.hpp"
#include "engram/types.hpp"

#include <cstdint>
#include <string>
#include <string_view>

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

// Everything known about a level: anchors, per-section and per-range
// statistics, the current recommendation and the raw records.
std::string exportLevel(const LevelLog& log, const Config& config, const ExportInfo& info);

// The same shape for one session: the level's anchors, with statistics and
// records limited to that session's attempts.
std::string exportSession(
    const LevelLog& log, const Config& config, const ExportInfo& info, std::string_view session
);

// The file name of a session export. The session ID is read from the log,
// which a person may have edited or been given: anything but letters, digits
// and dashes in it could name a file outside the export folder, so such an ID
// is replaced by `fallback`.
std::string sessionExportName(std::string_view session, std::string_view fallback);

} // namespace engram
