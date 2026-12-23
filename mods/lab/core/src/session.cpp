#include "lab/session.hpp"

#include <algorithm>
#include <limits>
#include <utility>

namespace engram::lab {

namespace {

std::size_t buttonOf(const ClickKind& kind) {
    return static_cast<std::size_t>((kind.player - 1) * 3 + (kind.button - 1));
}

bool known(const ClickKind& kind) {
    return kind.button >= 1 && kind.button <= 3 && kind.player >= 1 && kind.player <= 2;
}

} // namespace

void Session::arm() {
    if (m_state != State::Disarmed) return;
    // Recording happens inside the game's step, which must not allocate, so
    // the room for a whole recording is taken here.
    m_liveInputs.reserve(kMaxInputs);
    m_liveFrames.reserve(static_cast<std::size_t>(kMaxSteps) + 1);
    m_state = State::Armed;
    m_notice = Notice::None;
    // The attempt in progress was not watched from its respawn.
    m_live = false;
}

void Session::disarm() {
    if (m_state == State::Disarmed) return;
    m_running = false;
    this->letGo();
    m_state = State::Disarmed;
    m_notice = Notice::None;
    m_live = false;
    m_sweep.reset();
    m_wantsTrack = false;
    m_resetWanted = false;
    m_pauseWanted = false;
}

void Session::stop(Notice why) {
    if (!this->playing()) return;
    m_running = false;
    this->letGo();
    m_state = State::Armed;
    m_notice = why;
    m_live = false;
    m_sweep.reset();
    m_wantsTrack = false;
    m_resetWanted = false;
    // The player was watching the level play itself: say why it stopped. At
    // the level's end the game shows its own screen.
    m_pauseWanted = why == Notice::Done || why == Notice::NotReproduced || why == Notice::WrongStart
        || why == Notice::NotFlagged;
}

void Session::letGo() {
    // Added to the releases that wait to be taken: a stop right after a
    // replay's end must not lose the ones the end asked for.
    for (int player = 1; player <= 2; ++player) {
        for (int button = 1; button <= 3; ++button) {
            const ClickKind release{false, button, player};
            bool& held = m_held[buttonOf(release)];
            if (held && m_releases.count < m_releases.kinds.size()) m_releases.kinds[m_releases.count++] = release;
            held = false;
        }
    }
}

void Session::beginLive(const Frame& at) {
    m_liveInputs.clear();
    m_liveFrames.clear();
    m_liveFrames.push_back(at);
    m_live = true;
}

void Session::spawned(const Frame& at) {
    // The attempt whose click track was still wanted is gone, and its pass
    // with it: the next attempt's track is not that replay's.
    if (m_wantsTrack) this->runTrack(nullptr);
    // A respawn lets go of every button, and is the restart a finished
    // replay was waiting for.
    m_held.fill(false);
    m_releases.count = 0;
    m_dead = false;
    m_resetWanted = false;

    if (m_state == State::Disarmed) return;
    if (this->playing()) {
        if (m_running) {
            this->stop(Notice::Restarted);
        } else if (at != m_recording.frames.front()) {
            this->stop(Notice::WrongStart);
        } else if (m_state == State::Sweeping && !this->nextShifts()) {
            this->stop(Notice::Done);
        } else {
            this->beginRun();
            return;
        }
    }
    this->beginLive(at);
}

bool Session::nextShifts() {
    while (m_sweep) {
        if (const auto shifts = m_sweep->next(m_recording)) {
            m_shifts = *shifts;
            return true;
        }
        this->closeSweep();
    }
    return false;
}

void Session::closeSweep() {
    m_findings.push_back({m_sweep->result(), Handover::Waiting});
    m_sweep.reset();
    ++m_target;
    if (m_target >= m_targets.size()) return;
    const Target& target = m_targets[m_target];
    m_sweep.emplace(
        m_recording, target, target.clicks.size() > 1 ? m_limits.jointRadius : m_limits.radius, m_limits.maxRuns
    );
}

void Session::beginRun() {
    const std::vector<int> none;
    const std::vector<int>& clicks = m_state == State::Sweeping ? m_sweep->target().clicks : none;
    // The sweep only hands out shifts that plan.
    plan(m_recording, clicks, std::span<const int>(m_shifts.data(), clicks.size()), m_schedule);

    m_trustedUntil = m_recording.steps();
    for (std::size_t i = 0; i < clicks.size(); ++i) {
        const int recorded = m_recording.inputs[static_cast<std::size_t>(clicks[i])].step;
        m_trustedUntil = std::min({m_trustedUntil, recorded, recorded + m_shifts[i]});
    }
    m_next = 0;
    m_step = 0;
    m_running = true;
    m_ended = false;
    m_markWanted = true;
}

std::span<const Input> Session::due(int step) {
    const std::size_t from = m_next;
    while (m_next < m_schedule.inputs.size() && m_schedule.inputs[m_next].step <= step) {
        const ClickKind& kind = m_schedule.inputs[m_next].kind;
        m_held[buttonOf(kind)] = kind.push;
        ++m_next;
    }
    return {m_schedule.inputs.data() + from, m_next - from};
}

std::span<const Input> Session::beforeStep() {
    if (!m_running) return {};
    if (m_ended) {
        // Alive after the recording's last step, as the recorded run was.
        // What is left of the schedule was made at this count and belongs
        // to no later step.
        const auto rest = this->due(std::numeric_limits<int>::max());
        this->passed();
        return rest;
    }
    // Before the first step there is no step to come after.
    if (m_phase == Phase::Before || m_step == 0) return this->due(m_step);
    return {};
}

std::span<const Input> Session::afterStep(const Frame& frame) {
    if (m_state == State::Armed) {
        if (!m_live) return {};
        if (m_liveFrames.size() > static_cast<std::size_t>(kMaxSteps)) {
            m_live = false;
        } else {
            m_liveFrames.push_back(frame);
        }
        return {};
    }
    // Past the recording's last step there is no frame to compare with. The
    // replay is concluded in beforeStep.
    if (!m_running || m_ended) return {};

    ++m_step;
    const bool mustMatch = m_state == State::Verifying || m_step <= m_trustedUntil;
    if (mustMatch && frame != m_recording.frames[static_cast<std::size_t>(m_step)]) {
        if (m_state == State::Verifying) {
            this->verified(false);
        } else {
            m_sweep->report(RunOutcome::Untrusted, {});
            this->endRun();
        }
        return {};
    }

    if (m_step == m_recording.steps()) m_ended = true;
    return m_phase == Phase::After ? this->due(m_step) : std::span<const Input>{};
}

void Session::passed() {
    m_ended = false;
    if (m_state == State::Verifying) {
        this->verified(true);
        return;
    }
    m_running = false;
    this->letGo();
    m_wantsTrack = true;
}

void Session::endRun() {
    m_running = false;
    this->letGo();
    m_resetWanted = true;
}

void Session::verified(bool same) {
    if (same) {
        this->endRun();
        if (++m_verified < 2) return;
        m_state = State::Sweeping;
        m_target = 0;
        const Target& target = m_targets.front();
        m_sweep.emplace(
            m_recording, target, target.clicks.size() > 1 ? m_limits.jointRadius : m_limits.radius,
            m_limits.maxRuns
        );
        return;
    }
    // A recording that repeated once and then did not is not one that
    // repeats, wherever its inputs are applied.
    if (m_phase == Phase::Before && m_verified == 0) {
        m_phase = Phase::After;
        this->endRun();
        return;
    }
    this->stop(Notice::NotReproduced);
}

void Session::died() {
    m_dead = true;
    if (m_state == State::Armed) {
        m_live = false;
        return;
    }
    if (!m_running) return;
    if (m_state == State::Verifying) {
        // The recorded run was alive at every step.
        this->verified(false);
        return;
    }
    // An input of step T is applied before the game's work between steps T
    // and T + 1 when inputs go in right after a step, and after that work
    // when they go in before the next one. A death at count T is therefore
    // the moved input's doing in the first case and not in the second.
    const bool beforeMoved = m_phase == Phase::After ? m_step < m_trustedUntil : m_step <= m_trustedUntil;
    m_sweep->report(beforeMoved ? RunOutcome::Untrusted : RunOutcome::Died, {});
    this->endRun();
}

void Session::ownInput(const ClickKind& kind) {
    if (m_state == State::Armed) {
        if (!m_live) return;
        if (!known(kind) || m_liveInputs.size() >= kMaxInputs) {
            m_live = false;
            return;
        }
        m_liveInputs.push_back({kind, static_cast<int>(m_liveFrames.size()) - 1});
        return;
    }
    if (!m_running) return;
    // The player has taken over, and the run is no longer a replay of
    // anything. Playback lets go of its buttons before the player's input
    // reaches the game, so that the input meets the buttons as the player
    // left them.
    this->stop(Notice::Interrupted);
}

Refusal Session::start(
    const ClickTrack& track, const ClickAnalysis& analysis, Scope scope, const Limits& limits
) {
    if (m_state != State::Armed || !m_live) return Refusal::NotRecording;

    Recording recording;
    const Refusal refusal = makeRecording(m_liveInputs, m_liveFrames, track, recording);
    if (refusal != Refusal::None) return refusal;
    std::vector<Target> targets = planTargets(recording, analysis, scope);
    if (targets.empty()) return scope == Scope::Flagged ? Refusal::NothingFlagged : Refusal::NoInputs;

    m_recording = std::move(recording);
    m_targets = std::move(targets);
    m_limits = limits;
    m_findings.clear();
    m_sweep.reset();
    m_target = 0;
    m_phase = Phase::Before;
    m_verified = 0;
    m_shifts = {};
    m_state = State::Verifying;
    m_notice = Notice::None;
    m_live = false;
    m_running = false;
    m_resetWanted = true;
    return Refusal::None;
}

void Session::runTrack(const ClickTrack* track) {
    if (!m_wantsTrack) return;
    m_wantsTrack = false;
    m_resetWanted = true;
    if (m_state != State::Sweeping || !m_sweep) return;

    // Engram logged the replay's inputs as playback applied them, so its
    // track holds the schedule, input for input, and then the releases that
    // ended the run.
    const std::vector<int>& clicks = m_sweep->target().clicks;
    bool matches = track && !track->truncated && track->clicks.size() >= m_schedule.inputs.size();
    for (std::size_t i = 0; matches && i < m_schedule.inputs.size(); ++i) {
        matches = track->clicks[i].kind == m_schedule.inputs[i].kind;
    }
    if (!matches) {
        m_sweep->report(RunOutcome::Untrusted, {});
        return;
    }
    std::array<double, kMaxSweepClicks> xs{};
    for (std::size_t i = 0; i < clicks.size(); ++i) {
        const auto at = static_cast<std::size_t>(m_schedule.position[static_cast<std::size_t>(clicks[i])]);
        xs[i] = track->clicks[at].x;
    }
    m_sweep->report(RunOutcome::Passed, std::span<const double>(xs.data(), clicks.size()));
}

bool Session::takeMark() {
    return std::exchange(m_markWanted, false) && m_running;
}

bool Session::takeReset() {
    // The game respawns a dead player by itself, and a restart on top of
    // that would cut the next replay short when the game's own arrives.
    if (m_dead) return false;
    return std::exchange(m_resetWanted, false);
}

bool Session::takePause() {
    return std::exchange(m_pauseWanted, false);
}

Releases Session::takeReleases() {
    Releases releases = m_releases;
    m_releases.count = 0;
    return releases;
}

void Session::handOver(std::int64_t nowMs, const std::function<bool(std::vector<LabTiming>)>& send) {
    const auto waiting = [](const Finding& finding) {
        return finding.handover == Handover::Waiting && finding.result.trusted();
    };
    std::vector<LabTiming> timings;
    for (const Finding& finding : m_findings) {
        if (!waiting(finding)) continue;
        const auto found = toTimings(m_recording, finding.result, nowMs);
        timings.insert(timings.end(), found.begin(), found.end());
    }
    if (timings.empty()) return;
    const Handover outcome = send(std::move(timings)) ? Handover::Sent : Handover::Refused;
    for (Finding& finding : m_findings) {
        if (waiting(finding)) finding.handover = outcome;
    }
}

Progress Session::progress() const {
    Progress progress;
    progress.state = m_state;
    progress.notice = m_notice;
    progress.recording = m_state == State::Armed && m_live;
    if (m_state == State::Sweeping) {
        progress.target = static_cast<int>(m_target) + 1;
        progress.targets = static_cast<int>(m_targets.size());
        progress.runs = m_sweep ? m_sweep->runs() : 0;
    }
    return progress;
}

} // namespace engram::lab
