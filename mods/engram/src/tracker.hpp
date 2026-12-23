#pragma once

#include "level.hpp"

#include <engram/analysis.hpp>
#include <engram/config.hpp>
#include <engram/import.hpp>
#include <engram/log.hpp>
#include <engram/recorder.hpp>
#include <engram/scheduler.hpp>

#include <chrono>
#include <optional>
#include <string>

namespace engram::gd {

// What the panel and the practice label show for a level.
struct Guidance {
    Config config;
    SchedulerMode mode = SchedulerMode::Blocked;
    Analysis analysis;
    Recommendation recommendation;
};

// Analyses a log with the current settings and the level's own schedule.
// `levelLength` is the level's length in world units when known.
Guidance computeGuidance(const LevelLog& log, const LevelRef& level, std::optional<double> levelLength);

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
    // off when the log cannot be read or opened: ask tracking() afterwards.
    void setTracking(bool on);
    bool tracking() const { return m_file.isOpen(); }

    bool attemptOpen() const { return m_recorder.isOpen(); }
    void spawn(Mode mode, Position at, double levelLength);
    void died(Position at);
    void completed(Position at);
    void aborted(Position at);
    // Where the player is, told every frame of an open attempt. An attempt
    // still open when the visit ends is recorded as aborted there.
    void seen(Position at) { m_lastSeen = at; }
    void flagSpeedhack();
    void flagNoclip();
    bool speedhackFlagged() const { return m_speedhack; }

    const LevelLog& log() const { return m_file.log(); }
    // Appends the records of a history import to the log.
    bool appendImport(const ImportResult& result, const ImportMarker& marker);
    // Attempts that could not be written since the log was opened.
    int lostAttempts() const { return m_file.lostAttempts(); }

    // Analysed afresh on every call, with the settings and the schedule as
    // they are now: for the panel.
    const Guidance& guidance();
    // For the practice label at every respawn. A log short enough to analyse
    // unnoticed is analysed here as often as refreshWhileIdle would. A longer
    // one is left to refreshWhileIdle, and analysed here only when there is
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
    AttemptRecorder m_recorder;

    std::optional<Guidance> m_guidance;
    bool m_stale = true;
    std::chrono::steady_clock::duration m_lastCost{};   // of the last analysis
    std::chrono::steady_clock::duration m_pace{};       // the cost the waits are measured in
    std::chrono::steady_clock::time_point m_refreshed{};
};

} // namespace engram::gd
