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

std::uint64_t freshSeed() {
    // Seeded once from the system: asking it at every respawn could block.
    static std::mt19937_64 generator = [] {
        std::random_device device;
        const std::uint64_t high = device();
        return std::mt19937_64((high << 32) | device());
    }();
    return generator();
}

Guidance computeGuidance(const LevelRecords& records, const LevelRef& level, std::optional<double> levelLength) {
    Guidance guidance;
    guidance.config = readConfig(levelLength);
    guidance.mode = schedulerFor(level);
    // The core does not throw on any log it can read, but nothing may escape
    // into the game's own call stack.
    try {
        guidance.analysis = analyze(records.log, guidance.config);
        guidance.recommendation = recommend(guidance.analysis, guidance.mode, guidance.config, nowMs());
        guidance.clicks = analyzeClicks(records.log, records.clicks, guidance.analysis, guidance.config);
        guidance.cues = planCues(guidance.clicks, records.labTimings);
    } catch (const std::exception& error) {
        log::error("Analysis failed: {}", error.what());
        guidance.analysis = {};
        guidance.recommendation = {};
        guidance.clicks = {};
        guidance.cues.clear();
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
    // If the log cannot be opened nothing is recorded, and the panel says so
    // until switching tracking off and on opens it.
    if (isTracked(m_level)) setTracking(true);
}

Tracker::~Tracker() {
    // The layer is going away without having said how the attempt ended, as
    // when the player leaves for the editor. An exception leaving a
    // destructor ends the game, so none does.
    try {
        if (m_recorder.isOpen()) aborted(m_lastSeen);
    } catch (...) {
    }
    if (s_active == this) s_active = nullptr;
}

void Tracker::setTracking(bool on) {
    if (on == tracking()) return;

    m_recorder.discard();
    m_guidance.reset();
    m_stale = true;
    m_labSeed.reset();
    m_spawned.reset();
    if (!on) {
        m_file.close();
        m_clicks.close();
        m_lab = {};
        m_seeds = {};
        return;
    }

    if (!m_file.open(logPath(m_level))) {
        log::error("Could not open the attempt log for level {}", m_level.key);
        return;
    }
    m_clickWriteFailed = false;
    if (!m_clicks.open(clickLogPath(m_level))) {
        log::error("Could not open the click log for level {}; attempts are logged without clicks", m_level.key);
    } else if (m_clicks.log().malformedLines > 0) {
        log::warn(
            "Skipped {} unreadable lines in the click log of level {}", m_clicks.log().malformedLines, m_level.key
        );
    }
    m_lab = LabNotes::load(labNotesPath(m_level));
    m_seeds = SeedBook::load(seedsPath(m_level));
    if (m_seeds.movedAside()) {
        log::warn("The seeds file of level {} could not be understood and was kept as seeds.json.corrupt", m_level.key);
    } else if (!m_seeds.savable()) {
        log::error("Could not read the seeds file of level {}; seed choices last until the level is left", m_level.key);
    }
    if (m_file.log().malformedLines > 0) {
        log::warn(
            "Skipped {} unreadable lines in the attempt log of level {}", m_file.log().malformedLines, m_level.key
        );
    }
    if (!m_levelLength) m_levelLength = loggedLevelLength(m_file.log());
}

SeedPlan Tracker::planSeed(Mode mode, double startPct, double levelLength, bool afterFixed) {
    if (mode != Mode::Practice) {
        m_labSeed.reset();
        return {};
    }
    if (!tracking()) return {};
    // Only a case asks where the attempt starts.
    double tolerancePct = 0;
    if (m_seeds.option() == SeedOption::Case) {
        tolerancePct = anchorTolerancePct(levelLength > 0 ? std::optional<double>(levelLength) : m_levelLength);
    }
    return m_seeds.plan(mode, startPct, tolerancePct, m_labSeed, freshSeed(), afterFixed);
}

void Tracker::spawn(Mode mode, Position at, double levelLength, AttemptSeed seed) {
    if (!tracking()) return;
    if (levelLength > 0) m_levelLength = levelLength;
    m_spawned = Spawned{at.pct, seed};

    AttemptRecorder::Start start;
    start.mode = mode;
    start.at = at;
    start.timeMs = nowMs();
    start.tzOffsetMin = tzOffsetMinutes(start.timeMs);
    start.levelLength = m_levelLength;
    if (m_level.version > 0) start.levelVersion = m_level.version;
    start.logClicks = m_clicks.isOpen() && (mode != Mode::Normal || logNormalClicks());
    start.seed = std::move(seed);
    m_recorder.begin(start);
    m_lastSeen = at;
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
    if (!tracking()) return;
    // A failed write is counted by the log and shown in the panel. The log
    // says so once, not at every death.
    const bool written = m_file.append(attempt);
    if (!written && m_file.lostAttempts() == 1) {
        log::error("Could not write to the attempt log of level {}", m_level.key);
    }
    // A track goes in only behind its attempt: one without an attempt is
    // read by nothing.
    const ClickTrack* track = m_recorder.track();
    if (written && track && !m_clicks.append(*track) && !m_clickWriteFailed) {
        m_clickWriteFailed = true;
        log::error("Could not write to the click log of level {}", m_level.key);
    }
    m_stale = true;
}

bool Tracker::addLabTimings(const std::vector<LabTiming>& timings) {
    if (!tracking()) return false;
    // The tolerance that the lab's places were worked out with.
    const double tolerancePct = readConfig(m_levelLength).anchorTolerancePct;
    bool kept = true;
    for (const LabTiming& timing : timings) kept = m_lab.add(timing, tolerancePct) && kept;
    m_stale = true;
    const bool saved = m_lab.save();
    if (!saved) log::error("Could not write the lab timings of level {}", m_level.key);
    return kept && saved;
}

bool Tracker::tagCue(double anchorPct, std::span<const ClickStat> clicks, std::size_t click, CueSense sense) {
    if (!tracking()) return false;
    // The tolerance the click statistics are analyzed with, so that the tag
    // takes the place of the tags the lab read for the click.
    const double tolerancePct = readConfig(m_levelLength).anchorTolerancePct;
    const bool kept = m_lab.tag(anchorPct, tolerancePct, clicks, click, sense);
    const bool saved = m_lab.save();
    if (!saved) log::error("Could not write the cue tags of level {}", m_level.key);
    return kept && saved;
}

bool Tracker::appendImport(const ImportResult& result, const ImportMarker& marker) {
    if (!tracking()) return false;
    m_stale = true;
    return m_file.appendImport(result, marker);
}

ClickAnalysis Tracker::caseClicks(const CaseKey& key) {
    const Guidance& current = guidance();
    try {
        return analyzeClicks(m_file.log(), m_clicks.log(), current.analysis, current.config, &key);
    } catch (const std::exception& error) {
        log::error("Analysis of a case failed: {}", error.what());
        return {};
    }
}

const Guidance& Tracker::guidance() {
    // Recomputed on every call: the settings may have changed since the last
    // one, and the panel opens rarely enough not to care about the cost.
    refresh();
    return *m_guidance;
}

namespace {

// Analysis for the label may take half a percent of play time. Where it is
// long enough to notice and no death or completion led to it, it stalls a
// respawn, and may take a tenth of a percent.
constexpr int kIdleWait = 200;
constexpr int kRespawnWait = 1000;
constexpr auto kUnnoticed = std::chrono::milliseconds(1);

} // namespace

const Guidance& Tracker::guidanceForLabel() {
    if (!m_guidance) {
        refresh();
    } else if (m_stale) {
        // A respawn is when the player acts next. An analysis too short to
        // notice runs here as readily as anywhere. A longer one waits for an
        // idle moment, and runs here only when none has come for a long
        // while.
        const int wait = m_pace <= kUnnoticed ? kIdleWait : kRespawnWait;
        if (std::chrono::steady_clock::now() >= m_refreshed + m_pace * wait) refresh();
    }
    return *m_guidance;
}

void Tracker::refreshWhileIdle() {
    if (m_stale && std::chrono::steady_clock::now() >= m_refreshed + m_pace * kIdleWait) refresh();
}

void Tracker::refresh() {
    const bool first = !m_guidance;
    const auto began = std::chrono::steady_clock::now();
    m_guidance = computeGuidance(this->records(), m_level, m_levelLength);
    m_stale = false;
    m_refreshed = std::chrono::steady_clock::now();
    // The smaller of the last two costs sets the pace, so that one analysis
    // the system held up does not keep the label waiting.
    const auto cost = m_refreshed - began;
    m_pace = first ? cost : std::min(cost, m_lastCost);
    m_lastCost = cost;
}

} // namespace engram::gd
