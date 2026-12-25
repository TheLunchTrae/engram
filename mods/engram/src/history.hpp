#pragma once

#include "level.hpp"

#include <engram/types.hpp>

#include <string>

class GJGameLevel;

namespace engram::gd {

// What the player is asked before an import: where it would read the level's
// history, or, in `problem`, why it would bring in nothing.
struct ImportOffer {
    Source source = Source::GdNative;
    std::string problem;
};

// What an import into `log` would do now. Reads the history and writes nothing.
ImportOffer offerImport(GJGameLevel* level, const LevelRef& ref, const LevelLog& log);

// Imports the level's history into its log, once, and returns what to tell
// the player. Needs tracking to be on for the level; the caller checks that.
std::string importHistory(GJGameLevel* level, const LevelRef& ref);

} // namespace engram::gd
