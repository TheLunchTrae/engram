#include "tracker.hpp"

#include "clock.hpp"
#include "settings.hpp"
#include "store.hpp"

#include <Geode/Geode.hpp>

#include <algorithm>
#include <exception>
#include <random>

using namespace geode::prelude;

namespace engram::gd {

namespace {

Tracker* s_active = nullptr;

std::string newSessionId() {
    std::random_device device;
    return fmt::format("{}-{:04x}", nowMs(), device() & 0xffffu);
}

} // namespace

Guidance computeGuidance(const LevelLog& log, const LevelRef& level, std::optional<double> levelLength) {
    Guidance guidance;
    guidance.config = readConfig(levelLength);
    guidance.mode = schedulerFor(level);
    // The core does not throw on any log it can read, but nothing may escape
    // into the game's own call stack.
    try {
        guidance.analysis = analyze(log, guidance.config);
        guidance.recommendation = recommend(guidance.analysis, guidance.mode, guidance.config, nowMs());
    } catch (const std::exception& error) {
        log::error("Analysis failed: {}", error.what());
        guidance.analysis = {};
        guidance.recommendation = {};
    }
    return guidance;
}

std::optional<double> loggedLevelLength(const LevelLog& log) {
    for (auto it = log.attempts.rbegin(); it != log.attempts.rend(); ++it) {
        if (it->levelLength && *it->levelLength > 0) return it->levelLength;
    }
    return std::nullopt;
}

Tracker* Tracker::active() {
    return s_active;
}

Tracker::Tracker(LevelRef level)
    : m_level(std::move(level)), m_session(newSessionId()), m_recorder(m_level.id, m_session) {
    s_active = this;
    if (isTracked(m_level)) setTracking(true);
}

Tracker::~Tracker() {
    if (s_active == this) s_active = nullptr;
    m_writer.close();
}

bool Tracker::setTracking(bool on) {
    if (on == m_tracking) return m_tracking;

    m_recorder.discard();
    m_guidance.reset();
    m_stale = true;
    m_writeFailed = false;
    if (!on) {
        m_writer.close();
        m_log = {};
        m_tracking = false;
        return false;
    }

    const auto path = logPath(m_level);
    m_log = readLogFile(path);
    if (!m_writer.open(path)) {
        log::error("Could not open the attempt log for level {}", m_level.key);
        m_log = {};
        return false;
    }
    if (m_log.malformedLines > 0) {
        log::warn("Skipped {} unreadable lines in the attempt log of level {}", m_log.malformedLines, m_level.key);
    }
    if (!m_levelLength) m_levelLength = loggedLevelLength(m_log);
    m_tracking = true;
    return true;
}

void Tracker::spawn(Mode mode, Position at, double levelLength) {
    if (!m_tracking) return;
    if (levelLength > 0) m_levelLength = levelLength;

    AttemptRecorder::Start start;
    start.mode = mode;
    start.at = at;
    start.timeMs = nowMs();
    start.tzOffsetMin = tzOffsetMinutes(start.timeMs);
    start.levelLength = m_levelLength;
    m_recorder.begin(start);
    m_speedhack = false;
}

void Tracker::died(Position at) {
    if (const auto attempt = m_recorder.die(at, nowMs())) write(*attempt);
}

void Tracker::completed(Position at) {
    if (const auto attempt = m_recorder.complete(at, nowMs())) write(*attempt);
}

void Tracker::aborted(Position at) {
    if (const auto attempt = m_recorder.abort(at, nowMs())) write(*attempt);
}

void Tracker::flagSpeedhack() {
    m_speedhack = true;
    m_recorder.flagSpeedhack();
}

void Tracker::flagNoclip() {
    m_recorder.flagNoclip();
}

void Tracker::write(const Attempt& attempt) {
    if (!m_tracking) return;
    if (!m_writer.append(encodeLine(attempt)) && !m_writeFailed) {
        m_writeFailed = true;
        log::error("Could not write to the attempt log of level {}", m_level.key);
    }
    m_log.attempts.push_back(attempt);
    m_stale = true;
}

bool Tracker::appendImport(const ImportResult& result, const ImportMarker& marker) {
    if (!m_tracking) return false;

    bool written = true;
    for (const auto& attempt : result.attempts) written = m_writer.append(encodeLine(attempt)) && written;
    for (const auto& aggregate : result.aggregates) written = m_writer.append(encodeLine(aggregate)) && written;
    written = m_writer.append(encodeLine(marker)) && written;

    m_log.attempts.insert(m_log.attempts.end(), result.attempts.begin(), result.attempts.end());
    m_log.aggregates.insert(m_log.aggregates.end(), result.aggregates.begin(), result.aggregates.end());
    m_log.imports.push_back(marker);
    m_stale = true;
    return written;
}

const Guidance& Tracker::guidance() {
    // Recomputed on every call: the settings may have changed since the last
    // one, and the panel opens rarely enough not to care about the cost.
    refresh();
    return *m_guidance;
}

const Guidance& Tracker::guidanceForLabel() {
    if (!m_guidance || (m_stale && std::chrono::steady_clock::now() >= m_nextRefresh)) refresh();
    return *m_guidance;
}

void Tracker::refresh() {
    const auto began = std::chrono::steady_clock::now();
    m_guidance = computeGuidance(m_log, m_level, m_levelLength);
    m_stale = false;
    const auto finished = std::chrono::steady_clock::now();
    // Spend at most half a percent of play time on analysis for the label.
    m_nextRefresh = finished + std::max<std::chrono::steady_clock::duration>(
        std::chrono::seconds(1), (finished - began) * 200
    );
}

} // namespace engram::gd
