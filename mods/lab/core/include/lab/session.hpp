#pragma once

#include "lab/recording.hpp"
#include "lab/sweep.hpp"

#include <array>
#include <compare>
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
    LayoutChanged,      // the level itself did something else in a replay of it
    SeedLost,           // a replay did not start from the recording's seed
    WrongStart,         // a replay did not respawn where the recording began
    Interrupted,        // the player made an input during playback
    Restarted,          // the level restarted in the middle of a replay
    NotFlagged,         // Engram could not mark a replay as a playback attempt
    LevelEnded,         // a replay reached the end of the level
    Noclip,             // the player was hit and lived, or nothing can hit them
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
    // How the inputs of the run that was last started reached the game.
    Timing timing = Timing::OnSteps;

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
// that count again.
//
// An input that arrives between two steps is applied either before the next
// step or right after the step that reached the count: which of the two
// repeats the run depends on where in a step the game applies inputs, so
// verification tries both.
//
// An input that arrives inside a step's update of the players, which is
// where Click Between Frames applies inputs, is applied inside the update at
// the same count, with the update split into the same parts. The game
// updates the players once between two steps, so such an input comes after
// the inputs applied right after a step and before the ones applied before
// the next.
class Session {
public:
    bool armed() const { return m_state != State::Disarmed; }
    // Replays are being made. The attempts they run in are playback attempts.
    bool playing() const { return m_state == State::Verifying || m_state == State::Sweeping; }
    // A replay is in progress: it began at the last respawn and has neither
    // ended nor died.
    bool replaying() const { return m_running; }

    void arm();
    void disarm();

    // The level respawned and the players are at `at`.
    void spawned(const Frame& at);
    // Around every step, in this order. Each returns the inputs to apply
    // now, valid until the next call on the session. A replay has passed
    // when the step after the recording's last one begins and no player has
    // died: the recorded run lived through its last step too.
    std::span<const Planned> beforeStep();
    std::span<const Planned> afterStep(const Frame& frame);

    // Around the game's update of the players in a step, which moves the
    // first player by `whole`. Reported only where inputs can arrive inside
    // it.
    void updateBegan(float whole);
    void updateEnded();
    // Inside that update, a player is about to be moved by `by`: the whole
    // of it, or a part when the update is being split around an input.
    //
    // During a replay this returns the inputs to apply inside this update,
    // when there are any and the first player's update arrives whole. The
    // caller then splits the update itself: it moves the players by each
    // input's `before` share and applies the input, and after the last by
    // its `after` share. An update that arrives in parts is being split for
    // an input of the player's, and the lab leaves it alone.
    std::span<const Planned> updating(int player, float by);
    // Whether one of those inputs is still to be applied when its place in
    // the update comes, which counts it as applied: a hit in an earlier part
    // can have ended the replay.
    bool applyInStep(const Planned& input);
    // Which players the caller moves in parts around the inputs `updating`
    // just returned. A player that buffers inputs gets them before one
    // whole update, and where inside the step such an input is makes no
    // difference to that player. `twoPlayerDual` is a two-player level in
    // dual mode, the one place where an input of the second player's key
    // moves the second player and Engram logs it there. Everywhere else
    // the input is the first player's, whichever key made it.
    void splitting(bool first, bool second, bool twoPlayerDual);

    // The level's triggers spawned or toggled a group, which `what` stands
    // for. Every layout a level can put in the player's way comes about like
    // this, however the level chooses it.
    void acted(std::uint64_t what);
    // The level is about to pick at random, with the game's random state as
    // it is before the pick.
    void picked(int trigger, std::uint64_t state);

    // A player died.
    void died();
    // The player cannot die: they were hit and lived, or the game's Ignore
    // Damage is on. A run then passes whatever its clicks do, so the replays
    // stop, and a run being recorded is none to measure.
    void noclip();
    // An input that playback did not apply: one of the player's own, or the
    // game's first of an attempt.
    void ownInput(const ClickKind& kind);

    // What the attempt at hand started from, by Engram's record of it. An
    // attempt on the seed held for the last recording's replays, as the one
    // that begins when they are over, is as much practice of one case as the
    // recorded run was, and no more: nobody chose that case.
    RunSeed runSeed(const CaseKey& key, const AttemptSeed& started) const;

    // Starts verification and then the sweeps, from the run recorded since
    // the last respawn. `track` is Engram's click track of that run,
    // `timing` how inputs reach the game now, and `seed` what the run
    // started from. Every replay has to start from that seed too: while
    // `playing`, the caller has Engram hold it.
    Refusal start(
        const ClickTrack& track, const ClickAnalysis& analysis, Scope scope, const Limits& limits, Timing timing,
        const RunSeed& seed
    );
    // The random state the replay in progress started from, as Engram read
    // it. Stops the replays when it is not the recording's seed.
    void seeded(std::optional<std::uint64_t> state);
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
    // When within a count of steps an input is applied, in order.
    enum class Slot { AfterStep, InUpdate, BeforeStep };
    struct Moment {
        int step = 0;
        Slot slot = Slot::AfterStep;

        auto operator<=>(const Moment&) const = default;
    };

    void beginLive(const Frame& at);
    void beginRun();
    bool nextShifts();
    void closeSweep();
    void beginSweep();
    std::span<const Planned> due(int step);
    void applied(const Planned& input);
    Slot slotOf(Place place) const;
    void endRun();
    // The replay in progress did not keep to the recording where it had to.
    void strayed();
    // What the level has done in the replay by now is not what it had done in
    // the recording by the same step.
    bool actedOtherwise() const;
    void passed();
    void verified(bool same);
    void letGo();

    State m_state = State::Disarmed;
    Notice m_notice = Notice::None;

    // The player's own run since the last respawn, while armed.
    bool m_live = false;
    std::vector<Input> m_liveInputs;
    std::vector<Frame> m_liveFrames;
    // The count of steps at the run's first update of the players, -1
    // before it.
    int m_liveFirstUpdate = -1;
    bool m_liveNoclip = false;
    bool m_liveInputSeen = false;
    // The run's first input is the press of a hold from before the respawn.
    bool m_liveHeld = false;
    std::vector<std::uint64_t> m_liveActivity;
    std::vector<Pick> m_livePicks;

    // What the level has done since the respawn, in the player's run or a
    // replay.
    std::uint64_t m_activity = 0;

    // The update of the players in progress.
    bool m_inUpdate = false;
    float m_whole = 0;
    // What each player was moved by since the update's last input, or since
    // it began.
    float m_part1 = 0;
    float m_part2 = 0;
    bool m_seen1 = false;
    bool m_seen2 = false;
    // The player whose parts place the update's inputs: the first, or the
    // second when only the second is moved in parts. 0 when neither is.
    int m_reference = 0;
    int m_updateInputs = 0;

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
    std::size_t m_next = 0;         // into the schedule's inputs on steps
    std::size_t m_nextInStep = 0;   // into its inputs inside steps
    // The first of the inputs inside a step that were last handed out.
    std::size_t m_handed = 0;
    // For each input of the recording, whether the player it is logged at
    // buffered it in this replay.
    std::vector<std::uint8_t> m_buffered;
    // The recording's inputs in the order the replay has applied them.
    std::vector<int> m_order;
    int m_step = 0;
    // The players have been updated since the step that reached m_step.
    bool m_updated = false;
    // The earliest moment a moved input is applied at, recorded or moved.
    // Frames up to its step must equal the recording's: no moved input can
    // have had an effect yet.
    Moment m_firstMoved;
    // How many of the recording's picks the replay has made again.
    std::size_t m_picks = 0;
    // The level did something else in this replay than in the recording,
    // where no moved input can account for it, or picked something else.
    bool m_otherLayout = false;
    // The same of any replay that verified the recording, which is tried
    // again with its inputs in the other place.
    bool m_layoutDiffered = false;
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
