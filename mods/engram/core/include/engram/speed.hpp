#pragma once

#include <array>
#include <cstddef>

namespace engram {

// Spots a speedhack from frame timing alone: over a short window of frames,
// game time should advance at the level's own time warp relative to real time.
// The approach and its thresholds follow Blitzkrieg's detector (MIT, see
// THIRD_PARTY_NOTICES.md); it only observes, and a detection is sticky until
// reset(). It runs every frame, so it never allocates.
class SpeedMonitor {
public:
    // Start of an attempt.
    void reset();
    // The level changed its time warp, or frames were skipped: earlier
    // samples no longer compare with later ones.
    void clearSamples();
    // One frame. `realDelta` is wall-clock seconds since the previous frame,
    // `gameDelta` the game seconds the frame advanced.
    void sample(double realDelta, double gameDelta, double expectedWarp);
    bool detected() const { return m_detected; }

private:
    struct Frame {
        double real = 0;
        double game = 0;
    };

    static constexpr std::size_t kWindow = 30;

    std::array<Frame, kWindow> m_frames{};
    std::size_t m_next = 0;     // where the next frame goes, overwriting the oldest
    std::size_t m_count = 0;
    int m_violations = 0;
    bool m_detected = false;
};

// How fast the player's x advances in real time, over the last twentieth of
// a second: long enough to even out frames, and short enough to follow a
// speed portal at any frame rate. Click statistics use it to turn a distance
// in x into milliseconds. It runs every frame, so it never allocates.
class TravelSpeed {
public:
    // Start of an attempt, or a stall: earlier frames say nothing about the
    // speed from here on.
    void reset();
    // One frame: wall-clock seconds since the previous frame, and the
    // player's x after it. A frame too long to be a measurement resets.
    void sample(double realDelta, double x);
    // Units a second, never negative. 0 until the frames held span long
    // enough to measure.
    double unitsPerSecond() const;

private:
    struct Frame {
        double real = 0;
        double x = 0;
    };

    static constexpr std::size_t kWindow = 32;

    std::array<Frame, kWindow> m_frames{};
    std::size_t m_next = 0;
    std::size_t m_count = 0;
};

} // namespace engram
