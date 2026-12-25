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

std::filesystem::path levelDirectory(const LevelRef& level) {
    return saveDirectory() / "levels" / level.key;
}

// Says in Geode's log when a store's file was not taken in.
template <class Store>
void logIntake(const Store& store, const std::string& file) {
    if (!store.savable()) {
        log::error("Could not read {}; it is left as it is and nothing is saved over it", file);
    } else if (store.movedAside()) {
        log::error("{} could not be understood and was kept as a .corrupt file beside it", file);
    }
}

} // namespace

std::filesystem::path logPath(const LevelRef& level) {
    return levelDirectory(level) / "attempts.jsonl";
}

std::filesystem::path clickLogPath(const LevelRef& level) {
    return levelDirectory(level) / "clicks.jsonl";
}

std::filesystem::path exportDirectory(const LevelRef& level) {
    return saveDirectory() / "exports" / level.key;
}

PrefsStore& prefs() {
    static PrefsStore store = [] {
        PrefsStore loaded = PrefsStore::load(saveDirectory() / "levels.json");
        logIntake(loaded, "levels.json");
        return loaded;
    }();
    return store;
}

LabNotes loadLabNotes(const LevelRef& level) {
    LabNotes notes = LabNotes::load(levelDirectory(level) / "lab.json");
    logIntake(notes, level.key + "/lab.json");
    return notes;
}

SeedBook loadSeeds(const LevelRef& level) {
    SeedBook seeds = SeedBook::load(levelDirectory(level) / "seeds.json");
    logIntake(seeds, level.key + "/seeds.json");
    return seeds;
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
