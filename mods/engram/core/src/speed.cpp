#include "engram/speed.hpp"

#include <cmath>

namespace engram {

namespace {

constexpr std::size_t kMinSamples = 12;
constexpr double kLongFrame = 0.2;      // a stall, not a measurement
constexpr double kSoftTolerance = 0.05;
constexpr double kHardTolerance = 0.15;
constexpr int kViolationsNeeded = 4;

} // namespace

void SpeedMonitor::reset() {
    clearSamples();
    m_detected = false;
}

void SpeedMonitor::clearSamples() {
    m_next = 0;
    m_count = 0;
    m_violations = 0;
}

void SpeedMonitor::sample(double realDelta, double gameDelta, double expectedWarp) {
    // Written so that a NaN is dropped too. A bad game time needs no guard:
    // it leaves the window with its frame and decides nothing while there.
    if (m_detected || !(realDelta > 0)) return;
    if (realDelta > kLongFrame) {
        clearSamples();
        return;
    }

    m_frames[m_next] = {realDelta, gameDelta};
    m_next = (m_next + 1) % kWindow;
    if (m_count < kWindow) ++m_count;
    if (m_count < kMinSamples) return;

    double real = 0;
    double game = 0;
    for (std::size_t i = 0; i < m_count; ++i) {
        real += m_frames[i].real;
        game += m_frames[i].game;
    }

    const double difference = std::abs(game / real - expectedWarp);
    if (difference > kHardTolerance) {
        m_violations += 2;
    } else if (difference > kSoftTolerance) {
        m_violations += 1;
    } else {
        m_violations = 0;
    }
    if (m_violations >= kViolationsNeeded) m_detected = true;
}

void TravelSpeed::reset() {
    m_next = 0;
    m_count = 0;
}

void TravelSpeed::sample(double realDelta, double x) {
    if (!(realDelta > 0) || realDelta > kLongFrame || !std::isfinite(x)) {
        reset();
        return;
    }
    m_frames[m_next] = {realDelta, x};
    m_next = (m_next + 1) % kWindow;
    if (m_count < kWindow) ++m_count;
}

double TravelSpeed::unitsPerSecond() const {
    constexpr double kMinSpan = 0.02;
    constexpr double kSpan = 0.05 - 1e-9;
    if (m_count < 2) return 0;
    const std::size_t newest = (m_next + kWindow - 1) % kWindow;
    // Back from the newest frame, a frame's delta at a time.
    std::size_t oldest = newest;
    double span = 0;
    for (std::size_t held = 1; held < m_count && span < kSpan; ++held) {
        span += m_frames[oldest].real;
        oldest = (oldest + kWindow - 1) % kWindow;
    }
    if (span < kMinSpan) return 0;
    const double speed = (m_frames[newest].x - m_frames[oldest].x) / span;
    return speed > 0 ? speed : 0;
}

} // namespace engram
