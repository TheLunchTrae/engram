#pragma once

#include "lab/recording.hpp"
#include "lab/sweep.hpp"

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <vector>

namespace engram::lab {

enum class State {
    Disarmed,
    Armed,      // watching the player's own runs, playing nothing back
    Verifying,  // replaying the recording unchanged, to see that it repeats
    Sweeping,   // replaying it with clicks moved
};

// Why the lab went back to watching.
enum class Notice {
    None,
    Done,               // every sweep is finished
    NotReproduced,      // the unchanged recording did not replay the same way twice
    WrongStart,         // a replay did not respawn where the recording began
    Interrupted,        // the player made an input during playback
    Restarted,          // the level restarted in the middle of a replay
    NotFlagged,         // Engram could not mark a replay as a playback attempt
    LevelEnded,         // a replay reached the end of the level
};

struct Limits {
    int radius = 12;        // steps either way, for a click on its own
    int jointRadius = 4;    // steps either way, for clicks moved together
    int maxRuns = 300;      // replays one sweep may make
};

// Where a finished sweep's timings are. Only a trusted result is handed to
// Engram.
enum class Handover {
    Waiting,    // not handed over yet
    Sent,       // Engram has them
    Refused,    // Engram did not keep them
};

// One sweep that is finished.
struct Finding {
    SweepResult result;
    Handover handover = Handover::Waiting;
};

// What the indicator and the panel say.
struct Progress {
    State state = State::Disarmed;
    Notice notice = Notice::None;
    bool recording = false;     // armed, with a run recorded from its respawn
    int target = 0;             // the sweep in progress, counted from 1
    int targets = 0;
    int runs = 0;               // replays the sweep in progress has made

    bool operator==(const Progress&) const = default;
};

// The buttons playback has down and must let go of.
struct Releases {
    std::array<ClickKind, 6> kinds;
    std::size_t count = 0;
};

// The lab of one visit to a level. The mod layer tells it what the game
// does, applies the inputs it hands back, and carries out what it asks for;
// the session itself touches nothing.
//
// Steps are counted from the respawn. An input the player makes belongs to
// the number of steps completed when it arrives, and playback applies it at
// that count again, either before the next step or right after the step that
// reached the count: which of the two repeats the run depends on where in a
// step the game applies inputs, so verification tries both.
class Session {
public:
    bool armed() const { return m_state != State::Disarmed; }
    // Replays are being made. The attempts they run in are playback attempts.
    bool playing() const { return m_state == State::Verifying || m_state == State::Sweeping; }

    void arm();
    void disarm();

    // The level respawned and the players are at `at`.
    void spawned(const Frame& at);
    // Around every step, in this order. Each returns the inputs to apply
    // now, valid until the next call on the session. A replay has passed
    // when the step after the recording's last one begins and no player has
    // died: the recorded run lived through its last step too.
    std::span<const Input> beforeStep();
    std::span<const Input> afterStep(const Frame& frame);
    // A player died.
    void died();
    // An input of the player's own, not one playback applied.
    void ownInput(const ClickKind& kind);

    // Starts verification and then the sweeps, from the run recorded since
    // the last respawn. `track` is Engram's click track of that run.
    Refusal start(const ClickTrack& track, const ClickAnalysis& analysis, Scope scope, const Limits& limits);
    // Ends the replays for a reason the session cannot see.
    void stop(Notice why);

    // A replay reached the recording's end alive, and the session needs
    // Engram's click track of it: where the moved clicks were.
    bool wantsTrack() const { return m_wantsTrack; }
    void runTrack(const ClickTrack* track);

    // What the session asks of the game. Each reads and clears its request.
    // A replay is about to play in the attempt at hand, which Engram must
    // mark as a playback attempt first. Asked before the attempt's first
    // step, and not at all when the player took the attempt over by then.
    bool takeMark();
    bool takeReset();
    bool takePause();
    Releases takeReleases();
    // Gives `send` the timings of finished, trusted sweeps that were not
    // handed over before, if there are any. `send` returns whether Engram
    // kept them. They are offered once.
    void handOver(std::int64_t nowMs, const std::function<bool(std::vector<LabTiming>)>& send);

    Progress progress() const;
    const Recording& recording() const { return m_recording; }
    const std::vector<Finding>& findings() const { return m_findings; }

private:
    enum class Phase { Before, After };

    void beginLive(const Frame& at);
    void beginRun();
    bool nextShifts();
    void closeSweep();
    std::span<const Input> due(int step);
    void endRun();
    void passed();
    void verified(bool same);
    void letGo();

    State m_state = State::Disarmed;
    Notice m_notice = Notice::None;

    // The player's own run since the last respawn, while armed.
    bool m_live = false;
    std::vector<Input> m_liveInputs;
    std::vector<Frame> m_liveFrames;

    Recording m_recording;
    Limits m_limits;
    std::vector<Target> m_targets;
    std::size_t m_target = 0;
    std::optional<Sweep> m_sweep;
    std::vector<Finding> m_findings;

    Phase m_phase = Phase::Before;
    int m_verified = 0;

    // The replay in progress.
    bool m_running = false;
    // It has reached the recording's last step and waits to have lived
    // through it.
    bool m_ended = false;
    Schedule m_schedule;
    std::size_t m_next = 0;
    int m_step = 0;
    // The earliest step a moved input is applied at, recorded or moved.
    // Frames up to this step must equal the recording's: no moved input can
    // have had an effect yet.
    int m_trustedUntil = 0;
    Shifts m_shifts{};

    std::array<bool, 6> m_held{};
    Releases m_releases;
    // A player has died since the last respawn. The game then respawns by
    // itself, and the session asks for no restart of its own.
    bool m_dead = false;
    bool m_markWanted = false;
    bool m_wantsTrack = false;
    bool m_resetWanted = false;
    bool m_pauseWanted = false;
};

} // namespace engram::lab
