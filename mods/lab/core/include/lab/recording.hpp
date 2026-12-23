#pragma once

#include <engram/clicks.hpp>

#include <cstddef>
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

// One input and the step it belongs to: how many steps the attempt had
// completed when the game applied it.
struct Input {
    ClickKind kind;
    int step = 0;

    bool operator==(const Input&) const = default;
};

// The most a recording holds. A run that goes past either is not recorded.
inline constexpr int kMaxSteps = 14'400;
inline constexpr std::size_t kMaxInputs = 4'096;

// A run of the player's own, from a respawn to the moment it was captured,
// which playback can repeat.
struct Recording {
    std::vector<Input> inputs;      // in the order the game applied them
    // Engram's record of the same inputs, index for index: where each was.
    std::vector<Click> clicks;
    // frames[0] is the respawn and frames[n] the players after n steps.
    std::vector<Frame> frames;

    int steps() const { return static_cast<int>(frames.size()) - 1; }
};

// Why the lab does not start.
enum class Refusal {
    None,
    NotRecording,       // no run is recorded from a respawn to here
    NoInputs,           // the run has no input to move
    HeldAtStart,        // a button was already down when the run began
    TrackMismatch,      // Engram's click track is not this run's inputs
    NothingFlagged,     // Engram flags no click that the run contains
};

// The recording of a run with these inputs and frames, whose click track
// Engram logged as `track`. Playback starts with every button up, so a run
// whose first input on a button is a release cannot be repeated.
Refusal makeRecording(
    std::vector<Input> inputs, std::vector<Frame> frames, const ClickTrack& track, Recording& out
);

// The inputs of one playback run.
struct Schedule {
    std::vector<Input> inputs;      // in the order playback applies them
    // position[i] is where the recording's input i is in `inputs`.
    std::vector<int> position;
};

// The recording's inputs with input clicks[i] moved by shifts[i] steps, later
// when positive. False when the move is not a run: an input would land
// outside the recording, or pass another input of its own button, which
// would swap a press with its release.
bool plan(
    const Recording& recording, std::span<const int> clicks, std::span<const int> shifts, Schedule& out
);

} // namespace engram::lab
