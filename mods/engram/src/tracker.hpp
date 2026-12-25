#pragma once

#include "level.hpp"

#include <engram/analysis.hpp>
#include <engram/clicks.hpp>
#include <engram/config.hpp>
#include <engram/cues.hpp>
#include <engram/export.hpp>
#include <engram/import.hpp>
#include <engram/log.hpp>
#include <engram/patterns.hpp>
#include <engram/recorder.hpp>
#include <engram/scheduler.hpp>
#include <engram/seeds.hpp>

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace engram::gd {

// What the panel and the practice label show for a level.
struct Guidance {
    Config config;
    SchedulerMode mode = SchedulerMode::Blocked;
    Analysis analysis;
    Recommendation recommendation;
    ClickAnalysis clicks;
    std::vector<Cue> cues;      // one per killer click, before any fading
};

// Analyzes a level's records with the current settings and the level's own
// schedule. `levelLength` is the level's length in world units when known.
Guidance computeGuidance(const LevelRecords& records, const LevelRef& level, std::optional<double> levelLength);

// A new random seed for the game's generator.
std::uint64_t freshSeed();

// The newest level length an attempt in the log recorded.
std::optional<double> loggedLevelLength(const LevelLog& log);

// One visit to a level: the session, its log and the attempt in progress.
// The play layer owns it and tells it what happened; it draws nothing and
// never touches the game.
class Tracker {
public:
    // The tracker of the level being played, if there is one.
    static Tracker* active();

    explicit Tracker(LevelRef level);
    ~Tracker();
    Tracker(const Tracker&) = delete;
    Tracker& operator=(const Tracker&) = delete;

    const LevelRef& level() const { return m_level; }
    const std::string& session() const { return m_session; }
    std::optional<double> levelLength() const { return m_levelLength; }

    // Follows the level's opt-in. Turning tracking on reads the log and opens
    // it for appending; the first attempt recorded is the next spawn. Turning
    // it off drops the attempt in progress and closes the log. Tracking stays
    // off when the log cannot be read or opened: ask tracking() afterward.
    void setTracking(bool on);
    bool tracking() const { return m_file.isOpen(); }

    bool attemptOpen() const { return m_recorder.isOpen(); }
    // `seed` is what planSeed gave the attempt and what the game's random
    // state was once it was set.
    void spawn(Mode mode, Position at, double levelLength, AttemptSeed seed);
    void died(Position at);
    void completed(Position at);
    void aborted(Position at);
    // Where the player is, told every frame of an open attempt. An attempt
    // still open when the visit ends is recorded as aborted there.
    void seen(Position at) { m_lastSeen = at; }
    void flagSpeedhack();
    void flagNoclip();
    bool speedhackFlagged() const { return m_speedhack; }
    // The lab played inputs back in the attempt in progress.
    void flagPlayback() { m_recorder.flagPlayback(); }

    // Whether the attempt in progress keeps its inputs: every practice and
    // start-position attempt does, a normal-mode attempt when the player
    // chose so.
    bool loggingClicks() const { return m_recorder.isOpen() && m_recorder.track(); }
    void click(const Click& click) { m_recorder.click(click); }
    // The inputs of the attempt in progress, or of the one that ended last.
    // Null when that attempt keeps none.
    const ClickTrack* attemptClicks() const { return m_recorder.track(); }

    // The level's seed option and saved cases, read when tracking is turned
    // on. An empty book that saves nowhere while it is off.
    SeedBook& seeds() { return m_seeds; }
    // What the seed of the attempt that is starting at `startPct` is to be.
    // Nothing is planned for an untracked level or outside practice mode,
    // and a spawn outside practice mode ends the lab's hold.
    // `afterFixed` says that the last seed Engram gave the game was a fixed
    // one.
    SeedPlan planSeed(Mode mode, double startPct, double levelLength, bool afterFixed);
    // The lab's seed for its replays, which goes before the player's option
    // from the next spawn on. It lasts until it is released, practice mode
    // is left or tracking is turned off.
    void holdSeed(std::uint64_t seed) { m_labSeed = seed; }
    void releaseSeed() { m_labSeed.reset(); }
    bool seedHeld() const { return m_labSeed.has_value(); }
    // Where the attempt that started last began, and its seed. Null until an
    // attempt has started since tracking was turned on.
    struct Spawned {
        double startPct = 0;
        AttemptSeed seed;
    };
    const Spawned* spawned() const { return m_spawned ? &*m_spawned : nullptr; }
    // The case that attempt is on. Nothing when it started outside practice
    // mode, where its seed was not read.
    std::optional<CaseKey> attemptCase() const {
        if (!m_spawned || !m_spawned->seed.state) return std::nullopt;
        return CaseKey{m_spawned->startPct, *m_spawned->seed.state};
    }

    const LevelLog& log() const { return m_file.log(); }
    LevelRecords records() const {
        return {m_file.log(), m_clicks.log(), m_lab.timings(), m_lab.cueTags(), m_seeds.cases()};
    }
    // Click statistics of one case alone, analyzed afresh.
    ClickAnalysis caseClicks(const CaseKey& key);
    // Keeps timings the lab found and writes them out. False when tracking
    // is off, a timing is unusable, or the file could not be written; the
    // usable ones then last until the level is left.
    bool addLabTimings(const std::vector<LabTiming>& timings);
    // Keeps the player's cue tag for a click of the section that starts at
    // `anchorPct`, or removes it when the tag is unset, and writes the tags
    // out. False under the same conditions.
    bool tagCue(double anchorPct, std::span<const ClickStat> clicks, std::size_t click, CueSense sense);
    // Appends the records of a history import to the log.
    bool appendImport(const ImportResult& result, const ImportMarker& marker);
    // Attempts that could not be written since the log was opened.
    int lostAttempts() const { return m_file.lostAttempts(); }

    // Analyzed afresh on every call, with the settings and the schedule as
    // they are now: for the panel.
    const Guidance& guidance();
    // For the practice label at every respawn. A log short enough to analyze
    // unnoticed is analyzed here as often as refreshWhileIdle would. A longer
    // one is left to refreshWhileIdle, and analyzed here only when there is
    // nothing to show yet, or when the last analysis lies five times as far
    // back as an idle refresh waits: a player who only restarts by hand never
    // dies.
    const Guidance& guidanceForLabel();
    // Brings the label's guidance up to date when the log has changed and the
    // last analysis lies at least 200 times its cost back. For the moment
    // after a death or a completion, when the player cannot act and a stall
    // goes unnoticed.
    void refreshWhileIdle();

private:
    void write(const Attempt& attempt);
    void refresh();

    LevelRef m_level;
    std::string m_session;
    std::optional<double> m_levelLength;
    Position m_lastSeen;
    bool m_speedhack = false;

    // Open exactly while the level is tracked.
    LogFile m_file;
    // Open while the level is tracked, unless the click log could not be
    // opened: attempts are then logged without their clicks.
    ClickFile m_clicks;
    bool m_clickWriteFailed = false;
    LabNotes m_lab;
    SeedBook m_seeds;
    std::optional<std::uint64_t> m_labSeed;
    std::optional<Spawned> m_spawned;
    AttemptRecorder m_recorder;

    std::optional<Guidance> m_guidance;
    bool m_stale = true;
    std::chrono::steady_clock::duration m_lastCost{};   // of the last analysis
    std::chrono::steady_clock::duration m_pace{};       // the cost the waits are measured in
    std::chrono::steady_clock::time_point m_refreshed{};
};

} // namespace engram::gd
