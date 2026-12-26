#pragma once

#include <engram/clicks.hpp>
#include <engram/patterns.hpp>
#include <engram/types.hpp>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <vector>

namespace engram::lab {

// Where the players are after one step. Two runs took the same course
// exactly when their frames are equal step for step, so frames are compared
// for equality and never within a tolerance.
struct Frame {
    float x1 = 0;
    float y1 = 0;
    // The second player, 0 outside dual mode.
    float x2 = 0;
    float y2 = 0;

    bool operator==(const Frame&) const = default;
};

// Where in the game's step an input is applied.
enum class Place : std::uint8_t {
    // Between two steps, where the game itself applies inputs.
    OnStep,
    // Inside a step's update of the players, where Click Between Frames
    // applies them: the update is split into parts around the input.
    InStep,
};

// How the player's inputs reach the game while a run is recorded, which is
// how playback applies them again.
enum class Timing : std::uint8_t {
    OnSteps,    // every input between two steps
    InSteps,    // inputs inside steps, as Click Between Frames in its normal mode applies them
};

// The game runs this many steps in a second of its own time. Under a time
// warp above 1 it runs more of them in a second of the player's.
inline constexpr double kStepsPerSecond = 240.0;

// A shift is counted in units. A recording with every input on a step has
// one unit to a step; one with inputs inside steps has this many.
inline constexpr int kUnitsInStep = 8;

// The least share of a step that Click Between Frames gives a part.
inline constexpr double kLeastShare = std::numeric_limits<float>::min();

// The share of a step's update that one part of it is, and the part that a
// share of the update is. A part is a float, and the share is kept so that
// the same update gives back the same part to the last bit.
inline double shareOf(float part, float whole) {
    return whole != 0 ? static_cast<double>(part) / static_cast<double>(whole) : 0;
}
inline float partOf(float whole, double share) {
    return static_cast<float>(static_cast<double>(whole) * share);
}

// One input and the step it belongs to: how many steps the attempt had
// completed when the game applied it.
struct Input {
    ClickKind kind;
    int step = 0;
    Place place = Place::OnStep;
    // For an input inside a step. The players were updated in parts around
    // it: `before` is the share of the step between the input before it in
    // the same step, or the step's start, and this input. `after` is the
    // share that followed the step's last input, and 0 on every other. A
    // player that buffers the input is not updated in parts, and then the
    // input's place inside the step is not known and `split` is false.
    bool split = false;
    double before = 0;
    double after = 0;

    bool operator==(const Input&) const = default;
};

// The most a recording holds. A run that goes past either is not recorded.
inline constexpr int kMaxSteps = 14'400;
inline constexpr std::size_t kMaxInputs = 4'096;
inline constexpr std::size_t kMaxPicks = 16'384;

// One thing the level picked at random in a run.
struct Pick {
    // How many steps the attempt had completed.
    int step = 0;
    // The trigger that picked, as the level numbers it.
    int trigger = 0;
    // The part of the game's random state that decides the pick: the low 31
    // bits before it. Of a state's bits only 16 to 30 of the next one reach
    // a draw, and no bit above them has a part in those.
    std::uint32_t state = 0;
};

// What decides the random picks of a run: where it started, and the random
// state it started from.
struct RunSeed {
    CaseKey key;
    // Engram repeats the seed from attempt to attempt: the player practices
    // this one case.
    bool fixed = false;
};

// A run of the player's own, from a respawn to the moment it was captured,
// which playback can repeat.
struct Recording {
    Timing timing = Timing::OnSteps;
    std::vector<Input> inputs;      // in the order the game applied them
    // The player was holding the jump button at the respawn, and the first
    // input is the press that the game began the run with. Playback makes it
    // like any other, and no sweep moves it: the player timed nothing by it.
    bool heldAtStart = false;
    // Engram's record of the same inputs, index for index: where each was.
    std::vector<Click> clicks;
    // Where each input is among the clicks of its section, index for index.
    std::vector<std::optional<ClickPlace>> places;
    // frames[0] is the respawn and frames[n] the players after n steps.
    std::vector<Frame> frames;
    // How many steps the attempt had completed when the game first updated
    // the players: no input is inside a step before that one.
    int firstUpdate = 0;
    RunSeed seed;
    // What the level's triggers had done by the end of each step, as a
    // number that is the same for the same groups in the same order:
    // activity[n] after n steps.
    std::vector<std::uint64_t> activity;
    // What the level picked at random before the run's last step was over.
    std::vector<Pick> picks;

    // The one case that what the lab finds on this run is of. Nothing when
    // the run says nothing about a case: the seed was the game's to deal,
    // and the level picked nothing in it.
    std::optional<CaseKey> ofCase() const {
        if (seed.fixed || !picks.empty()) return seed.key;
        return std::nullopt;
    }

    int steps() const { return static_cast<int>(frames.size()) - 1; }
    int unitsInStep() const { return timing == Timing::InSteps ? kUnitsInStep : 1; }
    bool sweepable(int input) const { return !heldAtStart || input != 0; }
    // Whether the lab moves this input by units finer than a step: one whose
    // place inside its step is known.
    bool fine(int input) const {
        const Input& at = inputs[static_cast<std::size_t>(input)];
        return timing == Timing::InSteps && at.place == Place::InStep && at.split;
    }
};

// Why the lab does not start.
enum class Refusal {
    None,
    NotRecording,       // no run is recorded from a respawn to here
    NoInputs,           // the run has no input to move
    TrackMismatch,      // Engram's click track is not this run's inputs
    NothingFlagged,     // Engram flags no click that the run contains
    PhysicsBypass,      // Click Between Frames' physics bypass is on
    ClickBetweenSteps,  // the game's own Click Between Steps is on
    NoStepHooks,        // the lab's hooks for inputs inside steps are not in place
    TimingChanged,      // an input is inside a step, and inputs are on steps now
    IgnoreDamage,       // the game's Ignore Damage is on
    Noclip,             // the player was hit in the run and lived
};

// The settings of the game and of Click Between Frames that a replay depends
// on, as the mod layer reads them.
struct GameSetup {
    // The game's own Ignore Damage: nothing kills the player.
    bool ignoreDamage = false;
    // The game's own Click Between Steps, as the level being played has it.
    bool clickBetweenSteps = false;
    // Click Between Frames is loaded, and what its settings say.
    bool cbfLoaded = false;
    bool cbfDisabled = false;       // "Disable CBF"
    bool cbfClickOnSteps = false;   // "Click on Steps"
    bool cbfPhysicsBypass = false;  // "Enable Physics Bypass"
    // The lab's hooks that record and replay inputs inside steps are on.
    bool stepHooks = false;
};

// How inputs reach the game with this setup, or why the lab cannot measure a
// run made with it.
Refusal timingOf(const GameSetup& setup, Timing& out);

// The recording of a run with these inputs and frames, whose click track
// Engram logged as `track`.
Refusal makeRecording(
    Timing timing, std::vector<Input> inputs, std::vector<Frame> frames, int firstUpdate, const ClickTrack& track,
    Recording& out
);

// One input of a playback run.
struct Planned {
    ClickKind kind;
    int step = 0;
    int source = 0;     // the recording's input it is
    // For an input inside a step: the shares of the step to update the
    // players by before it, and after it when it is the step's last.
    double before = 0;
    double after = 0;
};

// The inputs of one playback run, each list in the order playback applies
// it.
struct Schedule {
    std::vector<Planned> onStep;
    std::vector<Planned> inStep;
};

// Whether a recording's clicks can be moved some way.
enum class Move : std::uint8_t {
    Possible,
    // An input would pass another of its own button, which would swap a
    // press with its release, or an input on a step would move by part of
    // one.
    Blocked,
    // An input would land before the recording's start or after its end.
    // That is where the player respawned and paused, and no limit of the
    // click's.
    OutsideRecording,
};

// The recording's inputs with input clicks[i] moved by shifts[i] units,
// later when positive. An input on a step moves by whole steps and stays on
// a step. An input inside a step moves to the place inside a step that is
// that much later. `out` is a run only when the move is possible.
Move plan(
    const Recording& recording, std::span<const int> clicks, std::span<const int> shifts, Schedule& out
);

// Goes through one update of the players by `whole` in the parts that a
// replay's inputs for inside that step split it into: `part` gets each part,
// and whether it is the first and the last, and `apply` each input, between
// two parts. There is at least one input.
template <class Part, class Apply>
void eachPart(float whole, std::span<const Planned> inputs, Part&& part, Apply&& apply) {
    for (std::size_t i = 0; i < inputs.size(); ++i) {
        part(partOf(whole, inputs[i].before), i == 0, false);
        apply(inputs[i]);
    }
    part(partOf(whole, inputs.back().after), false, true);
}

} // namespace engram::lab
