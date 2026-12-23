#pragma once

#include <deque>

namespace engram {

// Spots a speedhack from frame timing alone: over a short window of frames,
// game time should advance at the level's own time warp relative to real time.
// The approach and its thresholds follow Blitzkrieg's detector (MIT, see
// THIRD_PARTY_NOTICES.md); it only observes, and a detection is sticky until
// reset().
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
    std::deque<double> m_real;
    std::deque<double> m_game;
    double m_realSum = 0;
    double m_gameSum = 0;
    int m_violations = 0;
    bool m_detected = false;
};

} // namespace engram
