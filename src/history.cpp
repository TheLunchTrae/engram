#include "history.hpp"

#include "clock.hpp"
#include "paths.hpp"
#include "store.hpp"
#include "tracker.hpp"

#include <Geode/Geode.hpp>

#include <engram/import.hpp>
#include <engram/log.hpp>

#include <nlohmann/json.hpp>

#include <exception>
#include <fstream>
#include <iterator>
#include <system_error>

using namespace geode::prelude;

namespace engram::gd {

namespace {

constexpr const char* kDeathTrackerId = "elohmrow.death_tracker";

std::filesystem::path fromUtf8(const std::string& text) {
    return std::filesystem::path(std::u8string(text.begin(), text.end()));
}

std::optional<std::string> readFile(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return std::nullopt;
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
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

std::string plural(int count, const char* one, const char* many) {
    return fmt::format("{} {}", count, count == 1 ? one : many);
}

std::string summary(const ImportResult& result, Source source) {
    std::string text = fmt::format(
        "Imported {} and {} from {}.",
        plural(static_cast<int>(result.attempts.size()), "attempt", "attempts"),
        plural(result.aggregateRuns(), "counted run", "counted runs"),
        source == Source::DeathTracker ? "Death Tracker" : "Geometry Dash"
    );
    if (result.skippedCheated > 0) {
        text += fmt::format(" Skipped {}.", plural(result.skippedCheated, "cheated run", "cheated runs"));
    }
    if (result.skippedOverlap > 0) {
        text += fmt::format(
            " Skipped {} Engram had already logged.", plural(result.skippedOverlap, "run", "runs")
        );
    }
    if (result.skippedInvalid > 0) {
        text += fmt::format(
            " Skipped {} that could not be read.", plural(result.skippedInvalid, "entry", "entries")
        );
    }
    return text;
}

} // namespace

HistorySource findHistory(GJGameLevel* level) {
    HistorySource found;
    const auto key = deathTrackerKey(level);
    if (key.empty()) return found;

    const auto file = deathTrackerDirectory() / key / "general.dt";
    std::error_code error;
    if (std::filesystem::is_regular_file(file, error)) {
        found.source = Source::DeathTracker;
        found.file = file;
    }
    return found;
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

    const auto now = nowMs();
    HistorySource history = findHistory(level);
    // An import that failed part way is finished from the source it began
    // with, so that the two sources never end up in one log.
    if (const auto begun = log->importedSource(); begun && *begun != history.source) {
        if (*begun == Source::DeathTracker) {
            return "An earlier import from Death Tracker did not finish, and its file for this level is gone.";
        }
        history = {};
    }

    ImportResult result;
    try {
        if (history.source == Source::DeathTracker) {
            const auto text = readFile(history.file);
            if (!text) return "Could not read Death Tracker's file for this level.";
            result = importDeathTracker(*text, ref.id, 0, log->firstLiveMs());
            // Each run gets the local offset of its own date, so daylight
            // saving changes since then do not move it to another day.
            for (auto& attempt : result.attempts) attempt.tzOffsetMin = tzOffsetMinutes(attempt.timeMs);
        } else {
            result = importNative(nativeData(level), ref.id);
        }
    } catch (const std::exception& error) {
        log::error("History import failed: {}", error.what());
        return "The history could not be read.";
    }

    if (!result.ok()) {
        log::error("History import failed: {}", result.error);
        return "Death Tracker's file for this level could not be read.";
    }
    if (result.empty()) return "There is no earlier history to import for this level.";

    ImportMarker marker = makeImportMarker(result, history.source, now);
    marker.note = history.source == Source::DeathTracker ? "general.dt" : "GJGameLevel";

    // An import that fails part way leaves no marker, so it can be run again:
    // the log skips the records it already holds.
    const bool written = tracker ? tracker->appendImport(result, marker) : file.appendImport(result, marker);
    if (!written) return "The history could not be written to Engram's log. You can try again.";
    return summary(result, history.source);
}

} // namespace engram::gd
