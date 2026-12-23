#include "engram/recorder.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace engram {

AttemptRecorder::AttemptRecorder(std::int64_t levelId, std::string session)
    : m_levelId(levelId), m_session(std::move(session)) {}

void AttemptRecorder::begin(const Start& start) {
    m_current = Attempt{};
    m_current.levelId = m_levelId;
    m_current.session = m_session;
    m_current.timeMs = start.timeMs;
    m_current.tzOffsetMin = start.tzOffsetMin;
    m_current.mode = start.mode;
    m_current.startPct = start.at.pct;
    m_current.startX = start.at.x;
    m_current.levelLength = start.levelLength;
    m_current.source = Source::Live;
    m_open = true;
}

void AttemptRecorder::flagSpeedhack() {
    if (m_open) {
        m_current.speedhack = true;
    }
}

void AttemptRecorder::flagNoclip() {
    if (m_open) {
        m_current.noclip = true;
    }
}

std::optional<Attempt> AttemptRecorder::die(Position at, std::int64_t timeMs) {
    if (!m_open) {
        return std::nullopt;
    }
    return close(Outcome::Died, at, timeMs);
}

std::optional<Attempt> AttemptRecorder::complete(Position at, std::int64_t timeMs) {
    if (!m_open) {
        return std::nullopt;
    }
    at.pct = 100;
    return close(Outcome::Completed, at, timeMs);
}

std::optional<Attempt> AttemptRecorder::abort(Position at, std::int64_t timeMs) {
    if (!m_open) {
        return std::nullopt;
    }
    if (std::abs(at.x - m_current.startX.value_or(at.x)) < kMinAbortTravel) {
        m_open = false;
        return std::nullopt;
    }
    return close(Outcome::Aborted, at, timeMs);
}

Attempt AttemptRecorder::close(Outcome outcome, Position at, std::int64_t timeMs) {
    m_open = false;
    m_current.outcome = outcome;
    m_current.endPct = at.pct;
    m_current.endX = at.x;
    m_current.durationMs = std::max<std::int64_t>(0, timeMs - m_current.timeMs);
    return m_current;
}

} // namespace engram
