#include "engram/speed.hpp"

#include <cmath>

namespace engram {

namespace {

constexpr std::size_t kMaxSamples = 30;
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
    m_real.clear();
    m_game.clear();
    m_realSum = 0;
    m_gameSum = 0;
    m_violations = 0;
}

void SpeedMonitor::sample(double realDelta, double gameDelta, double expectedWarp) {
    if (m_detected || realDelta <= 0) return;
    if (realDelta > kLongFrame) {
        clearSamples();
        return;
    }

    m_real.push_back(realDelta);
    m_game.push_back(gameDelta);
    m_realSum += realDelta;
    m_gameSum += gameDelta;
    if (m_real.size() > kMaxSamples) {
        m_realSum -= m_real.front();
        m_gameSum -= m_game.front();
        m_real.pop_front();
        m_game.pop_front();
    }
    if (m_real.size() < kMinSamples || m_realSum <= 0) return;

    const double difference = std::abs(m_gameSum / m_realSum - expectedWarp);
    if (difference > kHardTolerance) {
        m_violations += 2;
    } else if (difference > kSoftTolerance) {
        m_violations += 1;
    } else {
        m_violations = 0;
    }
    if (m_violations >= kViolationsNeeded) m_detected = true;
}

} // namespace engram
