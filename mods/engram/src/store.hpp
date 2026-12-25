#pragma once

#include "level.hpp"

#include <engram/cues.hpp>
#include <engram/prefs.hpp>
#include <engram/scheduler.hpp>
#include <engram/seeds.hpp>

#include <filesystem>

namespace engram::gd {

// Everything Engram writes lives under the mod's save directory:
//   levels.json                      the per-level opt-in
//   levels/<level key>/attempts.jsonl
//   levels/<level key>/clicks.jsonl
//   levels/<level key>/lab.json
//   levels/<level key>/seeds.json
//   exports/<level key>/*.json
std::filesystem::path logPath(const LevelRef& level);
std::filesystem::path clickLogPath(const LevelRef& level);
std::filesystem::path exportDirectory(const LevelRef& level);

// The opt-in store, read from disk on first use. This and the two below say
// in Geode's log when their file could not be read or understood.
PrefsStore& prefs();
LabNotes loadLabNotes(const LevelRef& level);
SeedBook loadSeeds(const LevelRef& level);

bool isTracked(const LevelRef& level);
// Record a choice and write it out. False when the file could not be written;
// the choice still holds until the game closes.
bool setTracked(const LevelRef& level, bool tracked);
bool setSchedule(const LevelRef& level, SchedulerMode mode);
// The level's own schedule, or the default from the settings.
SchedulerMode schedulerFor(const LevelRef& level);

} // namespace engram::gd
