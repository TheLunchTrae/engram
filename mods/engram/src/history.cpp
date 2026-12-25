#include "history.hpp"

#include "clock.hpp"
#include "paths.hpp"
#include "store.hpp"
#include "tracker.hpp"

#include <Geode/Geode.hpp>

#include <engram/file.hpp>
#include <engram/import.hpp>
#include <engram/log.hpp>

#include <nlohmann/json.hpp>

#include <exception>
#include <filesystem>
#include <optional>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

using namespace geode::prelude;

namespace engram::gd {

namespace {

constexpr const char* kDeathTrackerId = "elohmrow.death_tracker";

std::filesystem::path fromUtf8(const std::string& text) {
    return std::filesystem::path(std::u8string(text.begin(), text.end()));
}

// Death Tracker keeps its levels in a folder of the player's choosing: its
// "save-path-new" setting, which defaults to `levels` in its save directory.
std::filesystem::path deathTrackerDirectory() {
    // While Death Tracker is loaded, its own answer is the current one.
    if (auto* mod = Loader::get()->getLoadedMod(kDeathTrackerId)) {
        const auto chosen = stdPath(mod->getSettingValue<asp::fs::Path>("save-path-new"));
        if (!chosen.empty()) return chosen;
    }

    // Otherwise its files may still be there: read the setting it saved.
    const auto modDirectory = stdPath(dirs::getModsSaveDir()) / kDeathTrackerId;
    const auto fallback = modDirectory / "levels";

    const auto settings = readFile(modDirectory / "settings.json");
    if (!settings) return fallback;
    const auto root = nlohmann::json::parse(*settings, nullptr, false);
    if (!root.is_object()) return fallback;
    const auto chosen = root.find("save-path-new");
    if (chosen == root.end() || !chosen->is_string()) return fallback;

    std::string text = chosen->get<std::string>();
    if (text.empty()) return fallback;
    constexpr std::string_view placeholder = "{mod_save_dir}";
    if (const auto at = text.find(placeholder); at != std::string::npos) {
        const auto base = modDirectory.u8string();
        text.replace(at, placeholder.size(), std::string(base.begin(), base.end()));
    }
    return fromUtf8(text);
}

NativeData nativeData(GJGameLevel* level) {
    NativeData data;
    data.deathsPerPercent = level->m_deathsPerPercent;
    data.startPosDeathCounts = level->m_startPosDeathCounts;
    data.currentSessionAttempts = level->m_currentSessionAttempts;
    data.startPosAttemptHistory = level->m_startPosAttemptHistory;
    data.completions = level->m_completions;
    // The session log is kept compressed until the game needs it. Unpack a
    // copy rather than asking the level to, so the level object is untouched.
    data.sessionLog = level->m_sessionLog;
    if (data.sessionLog.empty() && !level->m_compressedSessionLog.empty()) {
        data.sessionLog = ZipUtils::decompressString(level->m_compressedSessionLog, false, 0);
    }
    return data;
}

// The text of every general.dt that Death Tracker has for the level, or
// nothing when one of them cannot be read: an import is done once, so it does
// not go ahead with a part of the history.
std::optional<std::vector<std::string>> deathTrackerFiles(GJGameLevel* level) {
    std::vector<std::string> files;
    // Its keys for editor levels come from another mod's IDs.
    if (level->m_levelType == GJLevelType::Editor) return files;

    const auto directory = deathTrackerDirectory();
    for (const auto& key : deathTrackerKeys(level->m_levelID.value(), level->m_levelType == GJLevelType::Main)) {
        const auto path = directory / key / "general.dt";
        std::error_code error;
        if (!std::filesystem::is_regular_file(path, error)) continue;
        auto text = readFile(path);
        if (!text) {
            log::error("Could not read Death Tracker's file {}/general.dt", key);
            return std::nullopt;
        }
        files.push_back(std::move(*text));
    }
    return files;
}

// What an import into `log` would bring in now, or why there is nothing.
struct Found {
    History history;
    std::string problem;
};

Found findHistory(GJGameLevel* level, std::int64_t levelId, const LevelLog& log) {
    Found found;
    try {
        const auto files = deathTrackerFiles(level);
        if (!files) {
            found.problem = "Could not read Death Tracker's file for this level.";
            return found;
        }
        found.history = readHistory(*files, nativeData(level), levelId, log);
        found.problem = nothingToImport(found.history, log);
        if (!found.history.result.ok()) log::error("History import failed: {}", found.history.result.error);
    } catch (const std::exception& error) {
        log::error("History import failed: {}", error.what());
        found.problem = "The history could not be read.";
    }
    return found;
}

} // namespace

ImportOffer offerImport(GJGameLevel* level, const LevelRef& ref, const LevelLog& log) {
    if (!level || !ref.valid()) return {Source::GdNative, "There is no level to import history for."};
    auto found = findHistory(level, ref.id, log);
    return {found.history.source, std::move(found.problem)};
}

std::string importHistory(GJGameLevel* level, const LevelRef& ref) {
    if (!level || !ref.valid()) return "There is no level to import history for.";

    // While the level is being played the log is the tracker's. Otherwise
    // the file is opened for this import alone.
    auto* tracker = Tracker::active();
    if (tracker && tracker->level().key != ref.key) tracker = nullptr;
    LogFile file;
    const LevelLog* log = nullptr;
    if (tracker) {
        if (tracker->tracking()) log = &tracker->log();
    } else if (file.open(logPath(ref))) {
        log = &file.log();
    }
    if (!log) return "Engram's log for this level could not be opened.";
    if (log->hasImport()) return "History was already imported for this level.";

    Found found = findHistory(level, ref.id, *log);
    if (!found.problem.empty()) return found.problem;
    ImportResult& result = found.history.result;
    // Each run gets the local offset of its own date, so daylight saving
    // changes since then do not move it to another day.
    for (auto& attempt : result.attempts) attempt.tzOffsetMin = tzOffsetMinutes(attempt.timeMs);

    ImportMarker marker = makeImportMarker(result, found.history.source, nowMs());
    marker.note = found.history.source == Source::DeathTracker ? "general.dt" : "GJGameLevel";

    // An import that fails part way leaves no marker, so it can be run again:
    // the log skips the records it already holds.
    const bool written = tracker ? tracker->appendImport(result, marker) : file.appendImport(result, marker);
    if (!written) return "The history could not be written to Engram's log. You can try again.";
    return importSummary(found.history);
}

} // namespace engram::gd
