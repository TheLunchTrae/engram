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

} // namespace engram
