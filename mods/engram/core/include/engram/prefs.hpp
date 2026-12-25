#pragma once

#include "engram/scheduler.hpp"

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace engram {

// The level key of a level made in the editor, which has no ID of its own:
// `editor-<slug>-<hash>`, a readable slug of the name and a hash of all of it,
// so that names differing only in punctuation or case stay apart. The key
// names a folder and an entry of the opt-in file, so it holds only ASCII
// letters, digits and hyphens, whatever bytes the name holds and whatever
// locale the process runs under.
std::string editorLevelKey(std::string_view name);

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
    // A missing file is an empty store. A file that is read and is not what
    // this version writes is moved aside as `<name>.corrupt`, or
    // `<name>.corrupt.2` and so on when that name is taken, and also gives an
    // empty store: tracking is opt-in, so the safe reading of a broken file
    // is "nothing is tracked". A file that cannot be read to its end, or
    // cannot be moved aside, is left where it is, and the store never saves,
    // so that it cannot replace choices it did not take in.
    static PrefsStore load(const std::filesystem::path& path);

    // Whether load() moved the file aside.
    bool movedAside() const { return m_movedAside; }
    // False for a store whose file could not be read or moved aside: its
    // choices last until the game closes.
    bool savable() const { return !m_path.empty(); }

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
    bool m_movedAside = false;
};

} // namespace engram
