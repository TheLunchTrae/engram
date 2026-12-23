#pragma once

#include "level.hpp"

#include <engram/types.hpp>

#include <filesystem>
#include <string>

class GJGameLevel;

namespace engram::gd {

// Where a level's earlier history would be imported from. Death Tracker's
// file wins when it exists: it already holds the game's own counts, so the
// two are never read together.
struct HistorySource {
    Source source = Source::GdNative;
    // Death Tracker's general.dt. Empty for Death Tracker when an import
    // from it is unfinished and the file is gone.
    std::filesystem::path file;
};

// Where an import into `log` reads the level's history from: Death Tracker's
// file when there is one, otherwise the game's own counts. An unfinished
// import in the log is finished from the source it began with, so that the
// two never end up in one log.
HistorySource findHistory(GJGameLevel* level, const LevelLog& log);

// Imports the level's history into its log, once, and returns what to tell
// the player. Needs tracking to be on for the level; the caller checks that.
std::string importHistory(GJGameLevel* level, const LevelRef& ref);

} // namespace engram::gd
