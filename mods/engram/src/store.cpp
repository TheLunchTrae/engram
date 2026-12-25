#include "store.hpp"

#include "paths.hpp"
#include "settings.hpp"

#include <Geode/Geode.hpp>

using namespace geode::prelude;

namespace engram::gd {

namespace {

std::filesystem::path saveDirectory() {
    return stdPath(Mod::get()->getSaveDir());
}

} // namespace

std::filesystem::path logPath(const LevelRef& level) {
    return saveDirectory() / "levels" / level.key / "attempts.jsonl";
}

std::filesystem::path clickLogPath(const LevelRef& level) {
    return saveDirectory() / "levels" / level.key / "clicks.jsonl";
}

std::filesystem::path labNotesPath(const LevelRef& level) {
    return saveDirectory() / "levels" / level.key / "lab.json";
}

std::filesystem::path seedsPath(const LevelRef& level) {
    return saveDirectory() / "levels" / level.key / "seeds.json";
}

std::filesystem::path exportDirectory(const LevelRef& level) {
    return saveDirectory() / "exports" / level.key;
}

PrefsStore& prefs() {
    static PrefsStore store = PrefsStore::load(saveDirectory() / "levels.json");
    return store;
}

bool isTracked(const LevelRef& level) {
    return level.valid() && prefs().tracked(level.key);
}

bool setTracked(const LevelRef& level, bool tracked) {
    prefs().setTracked(level.key, tracked, level.name);
    const bool saved = prefs().save();
    if (!saved) log::error("Could not write levels.json; the choice lasts until the game closes");
    return saved;
}

bool setSchedule(const LevelRef& level, SchedulerMode mode) {
    prefs().setScheduler(level.key, mode);
    const bool saved = prefs().save();
    if (!saved) log::error("Could not write levels.json; the choice lasts until the game closes");
    return saved;
}

SchedulerMode schedulerFor(const LevelRef& level) {
    return prefs().get(level.key).scheduler.value_or(defaultSchedulerMode());
}

} // namespace engram::gd
