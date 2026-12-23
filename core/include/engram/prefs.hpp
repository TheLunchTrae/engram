#pragma once

#include "engram/scheduler.hpp"

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace engram {

// What the player chose for one level. A level nobody chose anything for is
// not tracked.
struct LevelPrefs {
    bool tracked = false;
    std::optional<SchedulerMode> scheduler;
    std::string name;   // last known level name, for people reading the file
};

// The per-level opt-in, kept in one small JSON file that is rewritten whole
// on every change.
class PrefsStore {
public:
    // A missing file is an empty store. A file that is not what this version
    // writes is moved aside as `<name>.corrupt` and also gives an empty
    // store: tracking is opt-in, so the safe reading of a broken file is
    // "nothing is tracked". If it cannot be moved either, the store never
    // saves, so that it cannot replace a file it did not read.
    static PrefsStore load(const std::filesystem::path& path);

    LevelPrefs get(std::string_view levelKey) const;
    bool tracked(std::string_view levelKey) const { return get(levelKey).tracked; }
    void setTracked(std::string_view levelKey, bool tracked, std::string_view levelName = {});
    void setScheduler(std::string_view levelKey, SchedulerMode mode);

    // Writes to a temporary file and renames it over the old one. False when
    // the choices could not be saved: they then last until the game closes.
    bool save() const;

private:
    std::filesystem::path m_path;
    std::map<std::string, LevelPrefs, std::less<>> m_levels;
};

} // namespace engram
