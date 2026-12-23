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
    std::filesystem::path file;     // Death Tracker's general.dt
};

HistorySource findHistory(GJGameLevel* level);

// Imports the level's history into its log, once, and returns what to tell
// the player. Needs tracking to be on for the level; the caller checks that.
std::string importHistory(GJGameLevel* level, const LevelRef& ref);

} // namespace engram::gd
