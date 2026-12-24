#pragma once

#include <engram/patterns.hpp>

#include <optional>
#include <span>
#include <vector>

namespace engram::lab {

// A steady beat in song time: one every `periodMs`, one of them at
// `phaseMs`.
struct Beat {
    double periodMs = 0;
    double phaseMs = 0;
};

// The song times of the presses of every section's most used pattern.
std::vector<double> pressTimes(const ClickAnalysis& analysis);

// The beat that the presses keep, when nearly all of them fall on one: the
// slowest such beat from 60 to 300 a minute. No mod here hears the song, so
// this is the rhythm of the player's own clicks, which a level built on its
// song shares with it. Nothing for fewer presses than would rule chance out,
// and nothing for presses that keep no one beat, as in a song that changes
// tempo. Only the first 400 presses are read, and none later than four
// minutes after the first, which bounds the time the search takes.
std::optional<Beat> findBeat(std::span<const double> songMs);

// Whether a click at this song time falls on the beat: within an eighth of
// the beat's period, and 25 ms at most.
bool onBeat(const Beat& beat, double songMs);

} // namespace engram::lab
