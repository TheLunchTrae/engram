#include "lab.hpp"

#include <engram/api.hpp>
#include <lab/text.hpp>

#include <chrono>
#include <exception>
#include <utility>

using namespace geode::prelude;

namespace engram::lab::gd {

namespace {

Lab* s_active = nullptr;

Limits readLimits() {
    auto* mod = Mod::get();
    Limits limits;
    limits.radius = static_cast<int>(mod->getSettingValue<int64_t>("sweep-radius"));
    limits.jointRadius = static_cast<int>(mod->getSettingValue<int64_t>("joint-radius"));
    limits.maxRuns = static_cast<int>(mod->getSettingValue<int64_t>("max-replays"));
    return limits;
}

// The weights of the pattern comparison: the lab's own, with the two the
// player sets.
Weights readWeights() {
    auto* mod = Mod::get();
    Weights weights;
    weights.comfortCps = mod->getSettingValue<double>("comfort-cps");
    weights.strainScale = static_cast<double>(mod->getSettingValue<int64_t>("strain-penalty")) / 100.0;
    return weights;
}

constexpr const char* kVersionsDiffer =
    "Engram and Engram Lab are not from the same release. Update both with the installer.";

constexpr const char* kClickBetweenFrames = "syzzi.click_between_frames";

// What the game and Click Between Frames are set to now. The settings are read
// by the keys Click Between Frames 1.5.2 gives them in its mod.json, and it
// applies a change to any of them at once.
GameSetup readSetup(PlayLayer* layer) {
    GameSetup setup;
    setup.ignoreDamage = layer->m_ignoreDamage;
    setup.clickBetweenSteps = layer->m_clickBetweenSteps;
    if (Mod* cbf = Loader::get()->getLoadedMod(kClickBetweenFrames)) {
        setup.cbfLoaded = true;
        setup.cbfDisabled = cbf->getSettingValue<bool>("soft-toggle");
        setup.cbfClickOnSteps = cbf->getSettingValue<bool>("click-on-steps");
        setup.cbfPhysicsBypass = cbf->getSettingValue<bool>("physics-bypass");
    }
    setup.stepHooks = stepHooksOn();
    return setup;
}

// Compares the patterns of the board's analysis with these cue tags. The
// comparison is the core's, and nothing of it may throw into the game.
void compareBoard(PatternBoard& board, const std::vector<CueTag>& tags) {
    board.comparisons.clear();
    board.message.clear();
    try {
        board.comparisons = compareAll(board.analysis, board.timings, tags, readWeights());
    } catch (const std::exception& error) {
        log::error("The pattern comparison failed: {}", error.what());
        board.comparisons.clear();
        board.message = "The click patterns could not be compared.";
        return;
    }
    if (board.comparisons.empty()) {
        board.message = board.ofCase
            ? "No section has two click patterns on this case yet. Use the case, pass a section in more than one "
              "way, and the lab compares them."
            : "No section has two click patterns yet. Pass a section in another way, and the lab compares the two.";
    }
}

} // namespace

Lab* Lab::of(GJBaseGameLayer* layer) {
    return s_active && static_cast<GJBaseGameLayer*>(s_active->m_layer) == layer ? s_active : nullptr;
}

Lab* Lab::active() {
    return s_active;
}

Lab::Lab(PlayLayer* layer) : m_layer(layer) {
    s_active = this;
}

Lab::~Lab() {
    if (m_indicator) m_indicator->removeFromParent();
    if (s_active == this) s_active = nullptr;
}

bool Lab::inPractice() const {
    return m_layer->m_isPracticeMode;
}

bool Lab::available() const {
    return this->inPractice() && m_layer->m_level && !m_layer->m_level->isPlatformer();
}

Frame Lab::frame() const {
    Frame frame;
    if (auto* player = m_layer->m_player1) {
        frame.x1 = player->getPositionX();
        frame.y1 = player->getPositionY();
    }
    if (m_layer->m_gameState.m_isDualMode) {
        if (auto* player = m_layer->m_player2) {
            frame.x2 = player->getPositionX();
            frame.y2 = player->getPositionY();
        }
    }
    return frame;
}

bool Lab::dead() const {
    if (m_layer->m_player1 && m_layer->m_player1->m_isDead) return true;
    return m_layer->m_gameState.m_isDualMode && m_layer->m_player2 && m_layer->m_player2->m_isDead;
}

void Lab::inject(const ClickKind& kind) {
    // Playback exists in practice mode only. This is where it acts, so this
    // is where the mode is checked, whatever the caller checked before.
    if (!m_layer->m_isPracticeMode) return;
    m_injecting = true;
    // Through the layer's own function, so that every hook on it runs and
    // Engram logs the input like any other.
    static_cast<GJBaseGameLayer*>(m_layer)->handleButton(kind.push, kind.button, kind.player == 1);
    m_injecting = false;
}

void Lab::apply(std::span<const Planned> inputs) {
    for (const Planned& input : inputs) this->inject(input.kind);
}

void Lab::letGo() {
    const Releases releases = m_session.takeReleases();
    for (std::size_t i = 0; i < releases.count; ++i) this->inject(releases.kinds[i]);
}

std::string Lab::toggle() {
    // The key is answered in practice mode only.
    if (!this->inPractice()) return "";
    if (m_session.armed()) {
        this->disarm();
        return "";
    }
    if (!this->available()) return "";
    const auto version = engram::api::version();
    if (version.isErr() || version.unwrap() != engram::api::kVersion) {
        // A notification is one line that does not wrap or shrink.
        Notification::create("Engram and Engram Lab are from different releases", NotificationIcon::Error)->show();
        return kVersionsDiffer;
    }
    // A run made with a setting the lab cannot repeat is not worth
    // recording: the player hears of the setting before playing it.
    Timing timing = Timing::OnSteps;
    if (const Refusal refusal = timingOf(readSetup(m_layer), timing); refusal != Refusal::None) {
        Notification::create(std::string(settingText(refusal)), NotificationIcon::Error)->show();
        return std::string(refusalText(refusal));
    }
    // Room for the inputs of one step, so that the hook that splits a step
    // allocates nothing.
    m_stepInputs.reserve(kMaxInputs);
    m_session.arm();
    this->refresh();
    return "";
}

void Lab::disarm() {
    m_session.disarm();
    this->letGo();
    this->refresh();
}

void Lab::stopPlayback() {
    m_session.stop(Notice::None);
    this->letGo();
    this->refresh();
}

std::string Lab::start(Scope scope) {
    if (!this->inPractice() || !m_session.armed()) return std::string(refusalText(Refusal::NotRecording));
    const auto version = engram::api::version();
    if (version.isErr() || version.unwrap() != engram::api::kVersion) return kVersionsDiffer;
    if (this->dead()) return std::string(refusalText(Refusal::NotRecording));

    auto track = engram::api::attemptClicks();
    if (track.isErr()) {
        log::warn("Engram gave no click track: {}", track.unwrapErr());
        return std::string(refusalText(Refusal::TrackMismatch));
    }
    // What the run started from, which every replay starts from again.
    const auto spawned = engram::api::attemptSeed();
    const auto ran = engram::api::attemptCase();
    if (spawned.isErr() || ran.isErr()) {
        log::warn("Engram gave no seed: {}", spawned.isErr() ? spawned.unwrapErr() : ran.unwrapErr());
        return std::string(refusalText(Refusal::TrackMismatch));
    }
    const RunSeed seed = m_session.runSeed(ran.unwrap(), spawned.unwrap());

    ClickAnalysis analysis;
    // A run on a fixed seed is practice of one case, whose attempts are in
    // that case's statistics and in no others.
    auto clicks = seed.fixed ? engram::api::caseClickAnalysis(seed.key) : engram::api::clickAnalysis();
    if (clicks.isOk()) {
        analysis = std::move(clicks).unwrap();
    } else {
        log::warn("Engram gave no click statistics: {}", clicks.unwrapErr());
        if (scope == Scope::Flagged) return std::string(refusalText(Refusal::NothingFlagged));
    }

    // How inputs reach the game is read when the replays begin: a setting can
    // have changed since the lab was armed.
    Timing timing = Timing::OnSteps;
    if (const Refusal refusal = timingOf(readSetup(m_layer), timing); refusal != Refusal::None) {
        return std::string(refusalText(refusal));
    }

    const Refusal refusal = m_session.start(std::move(track).unwrap(), analysis, scope, readLimits(), timing, seed);
    if (refusal == Refusal::None) {
        // Before the restart that begins the first replay. The seed goes
        // ahead of the player's own seed option in Engram for as long as the
        // lab holds it.
        const auto held = engram::api::holdSeed(seed.key.seed);
        if (held.isErr()) {
            log::error("Engram did not hold the run's seed: {}", held.unwrapErr());
            m_session.stop(Notice::None);
            this->refresh();
            return std::string(noticeText(Notice::SeedLost, timing));
        }
        m_seedHeld = true;
    }
    this->refresh();
    return std::string(refusalText(refusal));
}

PatternBoard Lab::comparePatterns(const std::string& caseName) const {
    PatternBoard board;
    if (!this->inPractice()) return board;
    const auto version = engram::api::version();
    if (version.isErr() || version.unwrap() != engram::api::kVersion) {
        board.message = kVersionsDiffer;
        return board;
    }
    auto cases = engram::api::savedCases();
    auto inUse = engram::api::caseInUse();
    if (cases.isOk()) board.cases = std::move(cases).unwrap();
    if (inUse.isOk() && inUse.unwrap()) board.caseInUse = inUse.unwrap()->name;
    for (const SavedCase& saved : board.cases) {
        if (saved.name == caseName) board.ofCase = saved;
    }
    auto clicks = board.ofCase ? engram::api::caseClickAnalysis(board.ofCase->key()) : engram::api::clickAnalysis();
    auto timings = engram::api::labTimings();
    auto tags = engram::api::cueTags();
    if (clicks.isErr() || timings.isErr() || tags.isErr()) {
        board.message = "Engram has no click statistics for this level. Check that the level is tracked in Engram.";
        return board;
    }
    board.analysis = std::move(clicks).unwrap();
    board.timings = std::move(timings).unwrap();
    // The search is the core's, and nothing of it may throw into the game.
    try {
        board.beat = findBeat(pressTimes(board.analysis));
    } catch (const std::exception& error) {
        log::error("The search for a beat failed: {}", error.what());
    }
    compareBoard(board, std::move(tags).unwrap());
    return board;
}

std::string Lab::useCase(const SavedCase& chosen) const {
    if (!this->inPractice()) return "The lab works in practice mode.";
    if (const auto used = engram::api::useCase(chosen.name); used.isErr()) {
        log::error("Engram did not put the case in use: {}", used.unwrapErr());
        return "Engram could not save the choice of the case.";
    }
    return caseInUseText(chosen);
}

std::string Lab::tagCue(
    PatternBoard& board, double anchorPct, std::vector<ClickStat> clicks, int click, CueSense sense
) const {
    if (!this->inPractice()) return "The lab works in practice mode.";
    const auto version = engram::api::version();
    if (version.isErr() || version.unwrap() != engram::api::kVersion) return kVersionsDiffer;
    if (const auto kept = engram::api::tagCue(anchorPct, std::move(clicks), click, sense); kept.isErr()) {
        log::error("Engram did not keep the cue tag: {}", kept.unwrapErr());
        return "Engram could not save the cue tag.";
    }
    // The tag changes the estimate. Nothing else of the board has changed
    // while the game is paused under the panel.
    auto tags = engram::api::cueTags();
    if (tags.isErr()) return "Engram could not read the cue tags back.";
    compareBoard(board, std::move(tags).unwrap());
    return "";
}

void Lab::acted(std::uint64_t what) {
    if (this->watching()) m_session.acted(what);
}

void Lab::picked(int trigger, std::uint64_t state) {
    if (this->watching()) m_session.picked(trigger, state);
}

void Lab::releaseSeed() {
    if (!m_seedHeld || m_session.playing()) return;
    m_seedHeld = false;
    if (const auto released = engram::api::releaseSeed(); released.isErr()) {
        log::error("Engram did not release the seed: {}", released.unwrapErr());
    }
}

void Lab::beforeReset() {
    // A mod that respawns from inside the death never lets the death be
    // seen after it.
    if (m_destroying > 0) this->noteDeath();
    // An attempt that is not a replay is the player's own seed option's.
    this->releaseSeed();
    m_resetting = true;
    // A replay starts from the respawn alone, whatever the attempt before
    // it ended in.
    m_split.active = false;
    m_split.first = false;
    m_split.second = false;
}

void Lab::spawned() {
    m_resetting = false;
    m_deathSeen = false;
    ++m_spawns;
    if (!m_session.armed()) return;
    if (!this->inPractice()) {
        this->disarm();
        return;
    }
    m_session.spawned(this->frame());
    this->handOver();
    this->refresh();
}

void Lab::handOver() {
    const auto now = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();
    m_session.handOver(now, [](std::vector<LabTiming> timings) {
        const auto sent = engram::api::submitTimings(std::move(timings));
        if (sent.isOk()) return true;
        log::error("Engram did not keep the lab's timings: {}", sent.unwrapErr());
        Notification::create("Engram could not save the lab's timings", NotificationIcon::Error)->show();
        return false;
    });
}

void Lab::betweenFrames() {
    if (!m_session.armed()) return;
    if (!this->inPractice()) {
        this->disarm();
        return;
    }
    if (this->dead()) this->noteDeath();
    // It can be turned on at any pause.
    if (m_layer->m_ignoreDamage) this->noteNoclip();
    // At the level's end the game shows its own screen: there is nothing to
    // restart into, and the next replay would never begin.
    if (m_session.playing() && (m_layer->m_levelEndAnimationStarted || m_layer->m_hasCompletedLevel)) {
        m_session.stop(Notice::LevelEnded);
        this->letGo();
    }
    if (m_session.takeReset()) m_layer->resetLevel();
    if (m_session.takePause()) m_layer->pauseGame(false);
    this->refresh();
}

void Lab::beforeStep() {
    if (!m_session.armed()) return;
    // Checked on every step: Practice Checkpoint Permanence can switch a
    // session to normal mode in the middle of a level.
    if (!this->inPractice()) {
        this->disarm();
        return;
    }
    // Engram opens the attempt in its own hook on resetLevel, which may run
    // after the lab's, so the attempt is marked here, before its first step.
    if (!this->mark()) return;
    // A replay is judged at the start of the step after its last: a death
    // the game has not reported by now is still that replay's.
    if (this->dead()) this->noteDeath();
    this->apply(m_session.beforeStep());
    this->settle();
}

bool Lab::mark() {
    if (!m_session.takeMark()) return true;
    const auto marked = engram::api::markPlayback();
    if (marked.isOk()) {
        const auto spawned = engram::api::attemptSeed();
        m_session.seeded(spawned.isOk() ? spawned.unwrap().state : std::nullopt);
        // The game queues its own first input of an attempt in the reset, and
        // would apply it inside the step, after the replay's first inputs: a
        // press of theirs would be let go of again. It goes first, as it did
        // in the recorded run.
        if (m_session.replaying()) m_layer->processQueuedButtons(0.f, true);
        if (m_session.replaying()) return true;
        this->letGo();
        return false;
    }
    // An attempt that Engram would count must not be played in.
    log::error("Engram did not mark the playback attempt: {}", marked.unwrapErr());
    m_session.stop(Notice::NotFlagged);
    this->letGo();
    return false;
}

int Lab::playerOf(const PlayerObject* player) const {
    if (player == m_layer->m_player1) return 1;
    if (player == m_layer->m_player2) return 2;
    return 0;
}

void Lab::updateBegan(float dt) {
    // Whatever the lab kept of the last step it split ends here, armed or
    // not, as it does for Click Between Frames.
    m_split.active = false;
    m_split.first = false;
    m_split.second = false;
    if (m_session.armed()) m_session.updateBegan(dt);
}

void Lab::updateEnded() {
    if (m_session.armed()) m_session.updateEnded();
}

std::span<const Planned> Lab::updating(int player, float dt) {
    if (!m_session.armed()) return {};
    if (m_session.replaying()) {
        // An input may be applied inside this update, so the mode is checked
        // here as it is on every step.
        if (!this->inPractice()) {
            this->disarm();
            return {};
        }
        // Where the game updates the players before a step's commands, the
        // attempt's first update comes before the step that marks it. The
        // attempt is marked before the session counts an input as applied.
        if (!this->mark()) return {};
    }
    const std::span<const Planned> inputs = m_session.updating(player, dt);
    if (inputs.empty()) return {};
    m_stepInputs.assign(inputs.begin(), inputs.end());
    m_stepSpawn = m_spawns;
    return m_stepInputs;
}

void Lab::splitting(bool first, bool second) {
    const bool twoPlayerDual = m_layer->m_gameState.m_isDualMode && m_layer->m_levelSettings
        && m_layer->m_levelSettings->m_twoPlayerMode;
    m_session.splitting(first, second, twoPlayerDual);
}

void Lab::applyInStep(const Planned& input) {
    // A respawn from inside the update begins another replay, which what is
    // left of this update's inputs does not belong to.
    if (m_stepSpawn == m_spawns && m_session.applyInStep(input)) this->inject(input.kind);
}

void Lab::afterStep() {
    if (!m_session.armed()) return;
    if (!this->inPractice()) {
        this->disarm();
        return;
    }
    this->apply(m_session.afterStep(this->frame()));
    this->settle();
    if (this->dead()) this->noteDeath();
}

void Lab::settle() {
    if (m_session.wantsTrack()) {
        auto track = engram::api::attemptClicks();
        if (track.isOk()) {
            const ClickTrack clicks = std::move(track).unwrap();
            m_session.runTrack(&clicks);
        } else {
            m_session.runTrack(nullptr);
        }
    }
    this->letGo();
}

void Lab::input(bool down, int button, bool isPlayer1) {
    if (m_injecting || m_resetting || !m_session.armed()) return;
    m_session.ownInput({down, button, isPlayer1 ? 1 : 2});
    // What playback held is let go before the player's input reaches the
    // game.
    this->letGo();
}

unsigned Lab::enterDestroy() {
    ++m_destroying;
    return m_spawns;
}

void Lab::leaveDestroy(const GameObject* object, unsigned spawn) {
    --m_destroying;
    if (this->dead()) {
        this->noteDeath();
        return;
    }
    // A respawn inside the call has ended the attempt that was hit.
    if (m_resetting || spawn != m_spawns) return;
    // No hits of the level's: the game's own, with its anti-cheat spike at
    // the start of an attempt, and any during the end animation. Engram
    // forgives an attempt its first object, whatever it is. Here a replay
    // that hits one spike and lives would make a timing that kills.
    if (object != m_layer->m_anticheatSpike && !m_layer->m_levelEndAnimationStarted) this->noteNoclip();
}

void Lab::noteNoclip() {
    if (!m_session.armed()) return;
    m_session.noclip();
    this->letGo();
}

void Lab::noteDeath() {
    if (m_deathSeen || !m_session.armed()) return;
    m_deathSeen = true;
    m_session.died();
    this->letGo();
}

void Lab::refresh() {
    this->releaseSeed();
    const Progress progress = m_session.progress();
    if (progress == m_shown) return;
    m_shown = progress;

    if (progress.state == State::Disarmed) {
        if (m_indicator) m_indicator->removeFromParent();
        m_indicator = nullptr;
        return;
    }
    const std::string text = indicatorText(progress);
    if (!m_indicator) {
        auto* label = CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
        label->setID("armed-indicator"_spr);
        label->setAlignment(kCCTextAlignmentCenter);
        label->setAnchorPoint({0.5f, 1.f});
        label->setScale(0.4f);
        const auto size = CCDirector::get()->getWinSize();
        label->setPosition({size.width / 2.f, size.height - 28.f});
        CCNode* parent = m_layer->m_uiLayer ? static_cast<CCNode*>(m_layer->m_uiLayer) : static_cast<CCNode*>(m_layer);
        parent->addChild(label, 100);
        m_indicator = label;
    } else {
        m_indicator->setString(text.c_str());
    }
    // Red while the level plays itself, orange while the lab only watches.
    const bool playing = progress.state == State::Verifying || progress.state == State::Sweeping;
    m_indicator->setColor(playing ? ccColor3B{255, 80, 80} : ccColor3B{255, 170, 60});
}

} // namespace engram::lab::gd
