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
    m_liveActivity.reserve(static_cast<std::size_t>(kMaxSteps) + 1);
    m_livePicks.reserve(kMaxPicks);
    m_order.reserve(kMaxInputs);
    m_buffered.reserve(kMaxInputs);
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
    m_pauseWanted = why == Notice::Done || why == Notice::NotReproduced || why == Notice::LayoutChanged
        || why == Notice::SeedLost || why == Notice::WrongStart || why == Notice::NotFlagged || why == Notice::Noclip;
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
    m_liveActivity.clear();
    m_liveActivity.push_back(m_activity);
    m_livePicks.clear();
    m_liveFirstUpdate = -1;
    m_liveNoclip = false;
    m_liveHeld = false;
    m_liveInputSeen = false;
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
    m_inUpdate = false;
    m_activity = 0;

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
    if (m_target < m_targets.size()) this->beginSweep();
}

void Session::beginSweep() {
    const Target& target = m_targets[m_target];
    const int radius = target.clicks.size() > 1 ? m_limits.jointRadius : m_limits.radius;
    m_sweep.emplace(m_recording, target, radius, m_limits.maxRuns);
}

void Session::beginRun() {
    const std::vector<int> none;
    const std::vector<int>& clicks = m_state == State::Sweeping ? m_sweep->target().clicks : none;
    // The sweep only hands out shifts that plan.
    plan(m_recording, clicks, std::span<const int>(m_shifts.data(), clicks.size()), m_schedule);

    // Where each of the sweep's clicks was, and where it is now.
    m_firstMoved = {m_recording.steps(), Slot::BeforeStep};
    const auto note = [&](const std::vector<Planned>& inputs, Place place) {
        for (const Planned& input : inputs) {
            if (std::find(clicks.begin(), clicks.end(), input.source) == clicks.end()) continue;
            m_firstMoved = std::min(m_firstMoved, Moment{input.step, this->slotOf(place)});
        }
    };
    note(m_schedule.onStep, Place::OnStep);
    note(m_schedule.inStep, Place::InStep);
    for (const int click : clicks) {
        const Input& recorded = m_recording.inputs[static_cast<std::size_t>(click)];
        m_firstMoved = std::min(m_firstMoved, Moment{recorded.step, this->slotOf(recorded.place)});
    }

    m_next = 0;
    m_nextInStep = 0;
    m_handed = 0;
    m_buffered.assign(m_recording.inputs.size(), 0);
    m_order.clear();
    m_step = 0;
    m_updated = false;
    m_picks = 0;
    m_otherLayout = false;
    m_running = true;
    m_ended = false;
    m_markWanted = true;
}

Session::Slot Session::slotOf(Place place) const {
    if (place == Place::InStep) return Slot::InUpdate;
    return m_phase == Phase::After ? Slot::AfterStep : Slot::BeforeStep;
}

void Session::applied(const Planned& input) {
    m_held[buttonOf(input.kind)] = input.kind.push;
    // Room for every input of a recording was taken when the lab was armed.
    m_order.push_back(input.source);
}

std::span<const Planned> Session::due(int step) {
    const std::size_t from = m_next;
    while (m_next < m_schedule.onStep.size() && m_schedule.onStep[m_next].step <= step) {
        this->applied(m_schedule.onStep[m_next++]);
    }
    return {m_schedule.onStep.data() + from, m_next - from};
}

void Session::updateBegan(float whole) {
    m_inUpdate = true;
    m_whole = whole;
    m_part1 = 0;
    m_part2 = 0;
    m_seen1 = false;
    m_seen2 = false;
    m_reference = 0;
    m_updateInputs = 0;
    m_updated = true;
    if (m_state == State::Armed && m_live && m_liveFirstUpdate < 0) {
        m_liveFirstUpdate = static_cast<int>(m_liveFrames.size()) - 1;
    }
}

std::span<const Planned> Session::updating(int player, float by) {
    if (!m_inUpdate) return {};
    (player == 1 ? m_part1 : m_part2) += by;
    (player == 1 ? m_seen1 : m_seen2) = true;
    // The first player's update arrives whole unless Click Between Frames is
    // splitting it, and then the lab does not split it as well.
    if (!m_running || player != 1 || by != m_whole) return {};

    const std::vector<Planned>& inputs = m_schedule.inStep;
    m_handed = m_nextInStep;
    while (m_nextInStep < inputs.size() && inputs[m_nextInStep].step == m_step) ++m_nextInStep;
    return {inputs.data() + m_handed, m_nextInStep - m_handed};
}

bool Session::applyInStep(const Planned& input) {
    if (!m_running) return false;
    this->applied(input);
    return true;
}

void Session::splitting(bool first, bool second, bool twoPlayerDual) {
    if (!m_running) return;
    for (std::size_t i = m_handed; i < m_nextInStep; ++i) {
        const Planned& input = m_schedule.inStep[i];
        // The click's x says where inside the step it was only when the
        // player it is logged at moves in parts.
        const bool atSecond = playerMoved(input.kind, twoPlayerDual, twoPlayerDual) == 2;
        m_buffered[static_cast<std::size_t>(input.source)] = !(atSecond ? second : first);
    }
}

void Session::updateEnded() {
    if (!m_inUpdate) return;
    m_inUpdate = false;
    if (m_state != State::Armed || !m_live || m_updateInputs == 0) return;
    // The update's last input is the run's last so far.
    Input& last = m_liveInputs.back();
    if (last.split) last.after = shareOf(m_reference == 1 ? m_part1 : m_part2, m_whole);
}

std::span<const Planned> Session::beforeStep() {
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

std::span<const Planned> Session::afterStep(const Frame& frame) {
    if (m_state == State::Armed) {
        if (!m_live) return {};
        if (m_liveFrames.size() > static_cast<std::size_t>(kMaxSteps)) {
            m_live = false;
        } else {
            m_liveFrames.push_back(frame);
            m_liveActivity.push_back(m_activity);
        }
        return {};
    }
    // Past the recording's last step there is no frame to compare with. The
    // replay is concluded in beforeStep.
    if (!m_running || m_ended) return {};

    ++m_step;
    m_updated = false;
    const bool mustMatch = m_state == State::Verifying || m_step <= m_firstMoved.step;
    // An input for inside a step that the game never updated the players in
    // was not applied, and the replay is not the run that was planned.
    const bool missed = m_nextInStep < m_schedule.inStep.size() && m_schedule.inStep[m_nextInStep].step < m_step;
    const bool elsewhere = mustMatch && frame != m_recording.frames[static_cast<std::size_t>(m_step)];
    if (mustMatch && this->actedOtherwise()) m_otherLayout = true;
    if (missed || elsewhere || m_otherLayout) {
        this->strayed();
        return {};
    }

    if (m_step == m_recording.steps()) m_ended = true;
    return m_phase == Phase::After ? this->due(m_step) : std::span<const Planned>{};
}

bool Session::actedOtherwise() const {
    return m_activity != m_recording.activity[static_cast<std::size_t>(m_step)];
}

void Session::acted(std::uint64_t what) {
    if (m_state == State::Disarmed) return;
    // Each step of splitmix64, over what came before and this: the order
    // counts, and a number that stands for little does too.
    std::uint64_t mixed = m_activity + 0x9E3779B97F4A7C15u + what;
    mixed = (mixed ^ (mixed >> 30)) * 0xBF58476D1CE4E5B9u;
    mixed = (mixed ^ (mixed >> 27)) * 0x94D049BB133111EBu;
    m_activity = mixed ^ (mixed >> 31);
}

void Session::picked(int trigger, std::uint64_t state) {
    const auto deciding = static_cast<std::uint32_t>(state & 0x7FFF'FFFFu);
    if (m_state == State::Armed) {
        if (!m_live) return;
        if (m_livePicks.size() >= kMaxPicks) {
            m_live = false;
            return;
        }
        m_livePicks.push_back({static_cast<int>(m_liveFrames.size()) - 1, trigger, deciding});
        return;
    }
    // What the level picks once the recording's last step is over is not in
    // the recording.
    if (!m_running || m_ended) return;
    // A moved click can move the moment of a pick, and not what is picked.
    // Where it does change what is picked, the replay met another layout and
    // says nothing about the recorded one.
    const std::vector<Pick>& recorded = m_recording.picks;
    if (m_picks >= recorded.size() || recorded[m_picks].trigger != trigger
        || recorded[m_picks].state != deciding) {
        m_otherLayout = true;
        return;
    }
    ++m_picks;
}

void Session::strayed() {
    if (m_state == State::Verifying) {
        this->verified(false);
        return;
    }
    m_sweep->report(RunOutcome::Untrusted, {});
    this->endRun();
}

void Session::passed() {
    m_ended = false;
    // A pick that the recording has and the replay does not is another
    // layout as well.
    if (m_picks < m_recording.picks.size()) m_otherLayout = true;
    if (m_nextInStep < m_schedule.inStep.size() || m_otherLayout) {
        this->strayed();
        return;
    }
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
        this->beginSweep();
        return;
    }
    if (m_otherLayout) m_layoutDiffered = true;
    // A recording that repeated once and then did not is not one that
    // repeats, wherever its inputs are applied. The other place is worth a
    // try only for an input that is applied between steps.
    const bool onStep = std::any_of(m_recording.inputs.begin(), m_recording.inputs.end(), [](const Input& input) {
        return input.place == Place::OnStep;
    });
    if (m_phase == Phase::Before && m_verified == 0 && onStep) {
        m_phase = Phase::After;
        this->endRun();
        return;
    }
    this->stop(m_layoutDiffered ? Notice::LayoutChanged : Notice::NotReproduced);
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
    // and T + 1 when inputs go in right after a step, inside that work when
    // they go in inside the update, and after it when they go in before the
    // next step. A death at count T is therefore the moved input's doing in
    // the first case, in the second once the update has begun, and not in
    // the third.
    const bool reached = m_firstMoved.step < m_step
        || (m_firstMoved.step == m_step
            && (m_firstMoved.slot == Slot::AfterStep || (m_firstMoved.slot == Slot::InUpdate && m_updated)));
    m_sweep->report(reached && !m_otherLayout ? RunOutcome::Died : RunOutcome::Untrusted, {});
    this->endRun();
}

void Session::noclip() {
    if (m_state == State::Armed) m_liveNoclip = true;
    this->stop(Notice::Noclip);
}

void Session::ownInput(const ClickKind& kind) {
    if (m_state == State::Armed) {
        if (!m_live) return;
        const bool first = !std::exchange(m_liveInputSeen, true);
        if (m_liveInputs.empty() && kind == kRespawnRelease) return;
        if (!known(kind) || m_liveInputs.size() >= kMaxInputs) {
            m_live = false;
            return;
        }
        Input input{kind, static_cast<int>(m_liveFrames.size()) - 1};
        m_liveHeld = m_liveHeld || (first && kind.push && input.step == 0);
        if (m_inUpdate) {
            // The update is split around the input when a player was moved
            // by a part of it first. A player that buffers the input is
            // moved by the whole afterward.
            if (m_updateInputs == 0) m_reference = m_seen1 ? 1 : m_seen2 ? 2 : 0;
            input.place = Place::InStep;
            input.split = m_reference == 1 ? m_seen1 : m_reference == 2 && m_seen2;
            if (input.split) input.before = shareOf(m_reference == 1 ? m_part1 : m_part2, m_whole);
            ++m_updateInputs;
            m_part1 = 0;
            m_part2 = 0;
            m_seen1 = false;
            m_seen2 = false;
        }
        m_liveInputs.push_back(input);
        return;
    }
    if (!m_running) return;
    // The game begins a replay's attempt with it too. After an input of the
    // replay's it could let go of a button that playback holds.
    if (m_order.empty() && kind == kRespawnRelease) return;
    // The player has taken over, and the run is no longer a replay of
    // anything. Playback lets go of its buttons before the player's input
    // reaches the game, so that the input meets the buttons as the player
    // left them.
    this->stop(Notice::Interrupted);
}

RunSeed Session::runSeed(const CaseKey& key, const AttemptSeed& started) const {
    if (started.source == SeedSource::Lab) return {key, m_recording.seed.fixed};
    return {key, started.fixed()};
}

Refusal Session::start(
    const ClickTrack& track, const ClickAnalysis& analysis, Scope scope, const Limits& limits, Timing timing,
    const RunSeed& seed
) {
    if (m_state != State::Armed || !m_live) return Refusal::NotRecording;
    if (m_liveNoclip) return Refusal::Noclip;

    Recording recording;
    const Refusal refusal =
        makeRecording(timing, m_liveInputs, m_liveFrames, std::max(m_liveFirstUpdate, 0), track, recording);
    if (refusal != Refusal::None) return refusal;
    recording.heldAtStart = m_liveHeld;
    recording.places = placesOf(analysis, seed.key.startPct, recording.clicks);
    std::vector<Target> targets = planTargets(recording, analysis, scope);
    if (targets.empty()) return scope == Scope::Flagged ? Refusal::NothingFlagged : Refusal::NoInputs;

    recording.seed = seed;
    recording.activity = m_liveActivity;
    // One made after the last step is of a step that the recording does not
    // have.
    for (const Pick& pick : m_livePicks) {
        if (pick.step < recording.steps()) recording.picks.push_back(pick);
    }

    m_recording = std::move(recording);
    m_targets = std::move(targets);
    m_limits = limits;
    m_layoutDiffered = false;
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

void Session::seeded(std::optional<std::uint64_t> state) {
    if (m_running && state != m_recording.seed.key.seed) this->stop(Notice::SeedLost);
}

void Session::runTrack(const ClickTrack* track) {
    if (!m_wantsTrack) return;
    m_wantsTrack = false;
    m_resetWanted = true;
    if (m_state != State::Sweeping || !m_sweep) return;

    // Engram logged the replay's inputs as playback applied them, so its
    // track holds every input of the recording in the order the replay
    // applied them, and then the releases that ended the run.
    const std::vector<int>& clicks = m_sweep->target().clicks;
    bool matches = track && !track->truncated && m_order.size() == m_recording.inputs.size()
        && track->clicks.size() >= m_order.size();
    for (std::size_t i = 0; matches && i < m_order.size(); ++i) {
        matches = track->clicks[i].kind == m_recording.inputs[static_cast<std::size_t>(m_order[i])].kind;
    }
    if (!matches) {
        m_sweep->report(RunOutcome::Untrusted, {});
        return;
    }
    std::array<Landing, kMaxSweepClicks> landings{};
    for (std::size_t i = 0; i < clicks.size(); ++i) {
        const auto at = std::find(m_order.begin(), m_order.end(), clicks[i]) - m_order.begin();
        landings[i] = {
            track->clicks[static_cast<std::size_t>(at)].x, m_buffered[static_cast<std::size_t>(clicks[i])] != 0
        };
    }
    m_sweep->report(RunOutcome::Passed, std::span<const Landing>(landings.data(), clicks.size()));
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
    progress.timing = m_recording.timing;
    if (m_state == State::Sweeping) {
        progress.target = static_cast<int>(m_target) + 1;
        progress.targets = static_cast<int>(m_targets.size());
        progress.runs = m_sweep ? m_sweep->runs() : 0;
    }
    return progress;
}

} // namespace engram::lab
