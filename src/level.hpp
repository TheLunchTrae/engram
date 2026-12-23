#pragma once

#include <cstdint>
#include <string>

class GJGameLevel;

namespace engram::gd {

// How Engram names a level on disk and in its records.
struct LevelRef {
    std::string key;        // directory name under the mod's save directory
    std::int64_t id = 0;    // the game's level ID; 0 for an unpublished editor level
    std::string name;

    bool valid() const { return !key.empty(); }
};

LevelRef describeLevel(GJGameLevel* level);

// Classic levels only: a platformer level has no percent to cut into sections.
bool isSupported(GJGameLevel* level);

// The key Death Tracker files a level under, or empty when it cannot be
// derived here (its editor-level keys come from another mod's IDs).
std::string deathTrackerKey(GJGameLevel* level);

} // namespace engram::gd
