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

ImportReport importHistory(GJGameLevel* level, const LevelRef& ref) {
    using Status = ImportReport::Status;
    if (!level || !ref.valid()) return {Status::Failed, "There is no level to import history for."};

    auto* tracker = Tracker::active();
    if (tracker && (tracker->level().key != ref.key || !tracker->tracking())) tracker = nullptr;

    const auto path = logPath(ref);
    const LevelLog fromDisk = tracker ? LevelLog{} : readLogFile(path);
    const LevelLog& log = tracker ? tracker->log() : fromDisk;
    if (log.hasImport()) return {Status::AlreadyImported, "History was already imported for this level."};

    const auto now = nowMs();
    const HistorySource history = findHistory(level);
    ImportResult result;
    try {
        if (history.source == Source::DeathTracker) {
            const auto text = readFile(history.file);
            if (!text) return {Status::Failed, "Could not read Death Tracker's file for this level."};
            result = importDeathTracker(*text, ref.id, 0, log.firstLiveMs());
            // Each run gets the local offset of its own date, so daylight
            // saving changes since then do not move it to another day.
            for (auto& attempt : result.attempts) attempt.tzOffsetMin = tzOffsetMinutes(attempt.timeMs);
        } else {
            result = importNative(nativeData(level), ref.id);
        }
    } catch (const std::exception& error) {
        log::error("History import failed: {}", error.what());
        return {Status::Failed, "The history could not be read."};
    }

    if (!result.ok()) {
        log::error("History import failed: {}", result.error);
        return {Status::Failed, "Death Tracker's file for this level could not be read."};
    }
    if (result.empty()) return {Status::NothingFound, "There is no earlier history to import for this level."};

    ImportMarker marker = makeImportMarker(result, history.source, now);
    marker.note = history.source == Source::DeathTracker ? "general.dt" : "GJGameLevel";

    bool written = false;
    if (tracker) {
        written = tracker->appendImport(result, marker);
    } else {
        std::vector<std::string> lines;
        lines.reserve(result.attempts.size() + result.aggregates.size() + 1);
        for (const auto& attempt : result.attempts) lines.push_back(encodeLine(attempt));
        for (const auto& aggregate : result.aggregates) lines.push_back(encodeLine(aggregate));
        lines.push_back(encodeLine(marker));
        written = appendLines(path, lines);
    }
    if (!written) return {Status::Failed, "The history could not be written to Engram's log."};
    return {Status::Imported, summary(result, history.source)};
}

} // namespace engram::gd
