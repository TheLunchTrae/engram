#include "engram/recorder.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

namespace engram {

AttemptRecorder::AttemptRecorder(std::int64_t levelId, std::string session)
    : m_levelId(levelId), m_session(std::move(session)) {}

void AttemptRecorder::begin(const Start& start) {
    m_current = Attempt{};
    m_current.levelId = m_levelId;
    m_current.session = m_session;
    // The spawn's number names the attempt within its session.
    m_current.id = m_session + "-" + std::to_string(++m_spawns);
    m_current.timeMs = start.timeMs;
    m_current.tzOffsetMin = start.tzOffsetMin;
    m_current.mode = start.mode;
    m_current.startPct = start.at.pct;
    m_current.startX = start.at.x;
    m_current.levelLength = start.levelLength;
    m_current.levelVersion = start.levelVersion;
    m_current.source = Source::Live;
    m_current.seed = start.seed;
    m_open = true;

    m_logClicks = start.logClicks;
    m_track.attempt = m_current.id;
    m_track.clicks.clear();
    m_track.truncated = false;
    m_inputSeen = false;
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

void AttemptRecorder::flagPlayback() {
    if (m_open) {
        m_current.playback = true;
    }
}

void AttemptRecorder::click(Click click) {
    if (!m_open || !m_logClicks) {
        return;
    }
    const bool first = !std::exchange(m_inputSeen, true);
    if (first && click.kind == kRespawnRelease) {
        return;
    }
    if (m_track.clicks.size() >= kMaxTrackClicks) {
        m_track.truncated = true;
        return;
    }
    m_track.clicks.push_back(storable(click));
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
