#include "PlayLayer.hpp"

#include "../cues.hpp"
#include "../level.hpp"
#include "../settings.hpp"
#include "../tracker.hpp"

#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include <engram/seeds.hpp>
#include <engram/speed.hpp>
#include <engram/text.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <memory>
#include <optional>

using namespace geode::prelude;
using namespace engram;
using namespace engram::gd;

// Each hook in this file calls the original with the arguments it was given
// and returns what the original returned: input, physics, speed and hitboxes
// are never changed. They only read the game, with one exception: writeSeed
// sets the game's random state, in practice mode on a tracked level.
class $modify(EngramPlayLayer, PlayLayer) {
    struct Fields {
        std::unique_ptr<Tracker> tracker;
        Ref<CCLabelBMFont> label;

        // Click logging: how fast x advances, for the clicks' own record of
        // it, and the input clock at the spawn, which input timestamps are
        // counted from.
        TravelSpeed travel;
        std::optional<std::chrono::steady_clock::time_point> travelFrame;
        double spawnClock = 0;

        // The cue helper. It makes its nodes the first time a cue shows,
        // which only ever happens in practice mode.
        CueHelper cues;

        // Speedhack watch, restarted at every spawn.
        SpeedMonitor speed;
        std::optional<std::chrono::steady_clock::time_point> lastFrame;
        double expectedWarp = 1.0;
        float spawnX = 0.f;
        double spawnPct = 0;
        bool speedArmed = false;
        bool timingDetection = true;

        // Whether the last seed Engram gave the game was a fixed one.
        bool fixedSeedWritten = false;

        // Noclip watch. The object is compared by address only.
        GameObject* firstHit = nullptr;
        bool sawHit = false;

        // Counts spawns, so that code on either side of an original call can
        // tell whether the attempt it was watching is still the open one.
        unsigned spawns = 0;
    };

    static void onModify(auto& self) {
        // Outermost on destroyPlayer: by the time the original returns here,
        // every other mod has had its say on whether the player died.
        if (!self.setHookPriorityPre("PlayLayer::destroyPlayer", Priority::First)) {
            log::warn("Could not set the hook priority of PlayLayer::destroyPlayer");
        }
    }

    Position where() {
        Position at;
        if (!m_player1) return at;
        at.x = m_player1->getPositionX();
        const float percent = this->getCurrentPercent();
        at.pct = std::isfinite(percent) ? std::clamp(static_cast<double>(percent), 0.0, 100.0) : 0.0;
        return at;
    }

    Mode mode() {
        if (m_isPracticeMode) return Mode::Practice;
        if (m_isTestMode) return Mode::StartPos;
        return Mode::Normal;
    }

    // The one place where a mod of this repository writes the game's random
    // state, which the level's random triggers draw from. Its two callers
    // run in practice mode on a tracked level. `fixed` says that the seed is
    // one that Engram repeats from attempt to attempt.
    void writeSeed(std::uint64_t seed, bool fixed) {
        GameToolbox::fast_srand(seed);
        m_fields->fixedSeedWritten = fixed;
    }

    // Gives the attempt that has just spawned the seed that the player's
    // seed option or the lab's replay asks for, and says what the attempt
    // starts from. It runs after the game's own reset has returned, so that
    // nothing the reset does to the state comes after it. Outside practice
    // mode the state is not even read.
    AttemptSeed seedAttempt(Tracker& tracker, Mode mode, double startPct) {
        AttemptSeed seed;
        const SeedPlan plan = tracker.planSeed(mode, startPct, m_levelLength);
        if (mode != Mode::Practice) return seed;
        seed.source = plan.source;
        seed.caseName = plan.caseName;
        if (plan.seed) this->writeSeed(*plan.seed, seed.fixed());
        seed.state = GameToolbox::getfast_srand();
        return seed;
    }

    // For the moment practice mode or the level is left, while the game is
    // still in practice mode. A fixed seed is for practice attempts alone:
    // whether the game seeds an attempt outside practice mode itself is not
    // known, so a state that a fixed seed decided is not left behind for
    // one. The game gets a new random seed instead.
    void leaveNoFixedSeed() {
        if (!m_fields->fixedSeedWritten || !m_isPracticeMode) return;
        this->writeSeed(freshSeed(), false);
        log::info("Practice mode ends after a fixed seed: the game has a new random seed");
    }

    bool init(GJGameLevel* level, bool dontCreateObjects) {
        // The level can spawn the player for the first time inside the
        // original call, so the tracker has to exist before it.
        if (isSupported(level)) {
            m_fields->tracker = std::make_unique<Tracker>(describeLevel(level));
        }
        return PlayLayer::init(level, dontCreateObjects);
    }

    bool labelWanted() {
        auto* tracker = m_fields->tracker.get();
        return tracker && tracker->tracking() && m_isPracticeMode && showPracticeLabel();
    }

    // For right after a death or a completion is recorded. The player cannot
    // act until the next spawn, which makes this the time to bring the
    // guidance of the label and the cue helper up to date, however long the
    // log.
    void refreshGuidanceWhileIdle(Tracker& tracker) {
        const bool cuesWanted = tracker.tracking() && m_isPracticeMode && readCueSettings().any();
        if (this->labelWanted() || cuesWanted) tracker.refreshWhileIdle();
    }

    // Ends the attempt in progress where the player is: a restart, a
    // checkpoint switch or leaving the level. Returns whether it ended in a
    // death: a dead player here means the death has not been recorded, as
    // when a mod reset or left the level from inside destroyPlayer, before
    // the hook below got to look at the result.
    bool endOpenAttempt(Tracker& tracker) {
        if (!tracker.attemptOpen()) return false;
        const bool dead = (m_player1 && m_player1->m_isDead)
            || (m_gameState.m_isDualMode && m_player2 && m_player2->m_isDead);
        if (dead) {
            tracker.died(this->where());
        } else {
            tracker.aborted(this->where());
        }
        return dead;
    }

    void resetLevel() {
        auto& fields = *m_fields.self();
        auto* tracker = fields.tracker.get();
        // The attempt the pending ticks were for is over. A mod that
        // respawns from inside a death gets here before the hook on
        // destroyPlayer has taken them back.
        fields.cues.silence();
        // A mod that respawns at once leaves no idle moment after the death:
        // this is the nearest thing to one.
        if (tracker && this->endOpenAttempt(*tracker)) this->refreshGuidanceWhileIdle(*tracker);

        PlayLayer::resetLevel();

        // The spawn position is final once the original has returned,
        // whether it came from the level start, a start position or a
        // checkpoint. The mode is read here too, at every spawn: checkpoint
        // mods switch between normal and practice mode between attempts.
        if (tracker && m_player1) {
            const Position at = this->where();
            // Kept for the label also while tracking is off, so that the
            // label is right if tracking is turned on before the next spawn.
            fields.spawnPct = at.pct;
            if (tracker->tracking()) {
                const Mode mode = this->mode();
                tracker->spawn(mode, at, m_levelLength, this->seedAttempt(*tracker, mode, at.pct));

                fields.spawns += 1;
                fields.speed.reset();
                fields.lastFrame.reset();
                fields.speedArmed = false;
                fields.spawnX = static_cast<float>(at.x);
                fields.timingDetection = detectSpeedhackByTiming();
                fields.firstHit = nullptr;
                fields.sawHit = false;
                fields.travel.reset();
                fields.travelFrame.reset();
                fields.spawnClock = geode::utils::getInputTimestamp();
            }
        }
        this->refreshLabel();
        this->startCues();
    }

    // Picks the cues of the attempt that just spawned. Each section's cues
    // show on a share of the attempts that falls as its pass rate rises.
    void startCues() {
        auto& fields = *m_fields.self();
        auto* tracker = fields.tracker.get();
        const CueSettings settings = readCueSettings();
        if (!m_isPracticeMode || !tracker || !tracker->tracking() || !settings.any()) {
            fields.cues.clear();
            return;
        }

        const Guidance& guidance = tracker->guidanceForLabel();
        fields.cues.begin(
            this, cuesForAttempt(guidance.cues, guidance.analysis, guidance.config, static_cast<int>(fields.spawns)),
            settings
        );
    }

    // An input the game is applying. `stamp` is the input's own timestamp
    // on the input clock, in seconds, when it came through the game's queue.
    void recordClick(bool down, int button, bool isPlayer1, std::optional<double> stamp) {
        auto& fields = *m_fields.self();
        auto* tracker = fields.tracker.get();
        if (!tracker || !tracker->loggingClicks()) return;

        Click click;
        click.kind = {down, button, isPlayer1 ? 1 : 2};
        // The layer keeps its second player outside dual mode, out of the
        // level and wherever it last was. An input of the second player's
        // key is logged there only when the game moves that player with it.
        const bool twoPlayerLevel = m_levelSettings && m_levelSettings->m_twoPlayerMode;
        const bool second = m_player2 && playerMoved(click.kind, twoPlayerLevel, m_gameState.m_isDualMode) == 2;
        PlayerObject* player = second ? m_player2 : m_player1;
        if (!player) return;

        click.step = m_gameState.m_currentProgress;
        if (stamp) click.timeMs = sinceSpawnMs(*stamp, fields.spawnClock);
        click.x = player->getPositionX();
        click.y = player->getPositionY();
        click.pct = this->where().pct;
        const double songOffset = m_levelSettings ? static_cast<double>(m_levelSettings->m_songOffset) : 0.0;
        click.songMs = (m_gameState.m_levelTime + songOffset) * 1000.0;
        click.speed = fields.travel.unitsPerSecond();
        tracker->click(click);
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        auto& fields = *m_fields.self();
        auto* tracker = fields.tracker.get();
        const bool watching = tracker && tracker->attemptOpen();
        const Position before = watching ? this->where() : Position{};
        const unsigned spawn = fields.spawns;

        PlayLayer::destroyPlayer(player, object);

        // A respawn inside the call has already ended the attempt that was
        // watched; the one open now has not been hit by anything.
        if (!watching || fields.spawns != spawn) return;
        if (!fields.sawHit) {
            fields.sawHit = true;
            fields.firstHit = object;
        }
        if ((player && player->m_isDead) || (m_player1 && m_player1->m_isDead)) {
            // A tick for a click the player never reached does not sound.
            // Taken back before the log is written and analyzed, which the
            // mixer does not wait for.
            fields.cues.silence();
            // Closed already when a mod left the level inside the original:
            // the death is recorded and no label is left to analyze for.
            if (tracker->attemptOpen()) {
                tracker->died(before);
                this->refreshGuidanceWhileIdle(*tracker);
            }
            return;
        }
        // The player was hit and lived. The game does that to itself once at
        // the start of an attempt, with its anti-cheat spike; a hit by any
        // other object that does not kill is noclip. The first-object rule
        // follows Blitzkrieg (MIT, see THIRD_PARTY_NOTICES.md).
        if (object != fields.firstHit && object != m_anticheatSpike && !m_levelEndAnimationStarted) {
            tracker->flagNoclip();
        }
    }

    void levelComplete() {
        // Recorded before the original: nothing of this layer is touched
        // after the game has started tearing the attempt down.
        if (auto* tracker = m_fields->tracker.get()) {
            tracker->completed(this->where());
            this->refreshGuidanceWhileIdle(*tracker);
        }
        PlayLayer::levelComplete();
    }

    void onQuit() {
        if (auto* tracker = m_fields->tracker.get()) this->endOpenAttempt(*tracker);
        this->leaveNoFixedSeed();
        PlayLayer::onQuit();
    }

    // For a hook that sees practice mode about to be left. Nothing here is
    // needed to keep a seed from being set outside practice mode: every
    // write reads the mode itself. This ends the lab's hold at once, also
    // when no respawn follows before practice mode is entered again, and
    // leaves no fixed seed behind.
    void leavingPracticeMode() {
        if (auto* tracker = m_fields->tracker.get()) tracker->releaseSeed();
        this->leaveNoFixedSeed();
    }

    void togglePracticeMode(bool practiceMode) {
        if (!practiceMode) this->leavingPracticeMode();
        PlayLayer::togglePracticeMode(practiceMode);
    }

    void updateTimeWarp(float timeWarp) {
        PlayLayer::updateTimeWarp(timeWarp);
        auto& fields = *m_fields.self();
        fields.expectedWarp = static_cast<double>(timeWarp);
        fields.speed.clearSamples();
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        auto& fields = *m_fields.self();
        auto* tracker = fields.tracker.get();
        // The label belongs to practice mode on a tracked level. Whatever
        // path leaves that state, it is gone by the next frame.
        if (fields.label && fields.label->isVisible()
            && !(m_isPracticeMode && tracker && tracker->tracking())) {
            fields.label->setVisible(false);
        }
        // The same goes for the cue helper's markers and ticks.
        if (fields.cues.active() && !(m_isPracticeMode && tracker && tracker->tracking())) {
            fields.cues.clear();
        }
        // And for the seed the lab holds for its replays.
        if (!m_isPracticeMode && tracker && tracker->seedHeld()) tracker->releaseSeed();
        if (!tracker || !tracker->attemptOpen()) return;

        // Kept for the ways out of a level that end the layer without a call
        // this file hooks.
        tracker->seen(this->where());
        if (m_ignoreDamage) tracker->flagNoclip();
        if (!tracker->speedhackFlagged()) this->watchSpeed(fields, *tracker, dt);
        if (tracker->loggingClicks() || fields.cues.active()) this->watchTravel(fields);
    }

    // Measures how fast x advances and lets the cue helper tick. A frame
    // after a pause is too long to be a measurement, and the measure starts
    // over on it by itself.
    void watchTravel(Fields& fields) {
        if (!m_player1 || m_player1->m_isDead) {
            fields.travelFrame.reset();
            fields.travel.reset();
            return;
        }
        const auto now = std::chrono::steady_clock::now();
        const double x = static_cast<double>(m_player1->getPositionX());
        if (fields.travelFrame) {
            const std::chrono::duration<double> realDelta = now - *fields.travelFrame;
            fields.travel.sample(realDelta.count(), x);
        }
        fields.travelFrame = now;
        if (fields.cues.active()) fields.cues.update(x, fields.travel.unitsPerSecond());
    }

    // Compares game time with real time, frame by frame. The scheduler's own
    // time scale is deliberately not read: the level's time warp may move it
    // too, and the comparison below already allows for that warp.
    void watchSpeed(Fields& fields, Tracker& tracker, float gameDelta) {
        if (!fields.timingDetection) return;
        if (!m_player1 || m_player1->m_isDead || m_isPaused) {
            fields.lastFrame.reset();
            return;
        }

        const auto now = std::chrono::steady_clock::now();
        if (!fields.speedArmed) {
            // The first frames after a spawn are not regular; start
            // measuring once the player is clearly moving.
            constexpr float kArmDistance = 5.f;
            if (std::abs(m_player1->getPositionX() - fields.spawnX) >= kArmDistance) {
                fields.speedArmed = true;
                fields.speed.clearSamples();
            }
            fields.lastFrame = now;
            return;
        }
        if (!fields.lastFrame) {
            fields.lastFrame = now;
            return;
        }
        const std::chrono::duration<double> realDelta = now - *fields.lastFrame;
        fields.lastFrame = now;
        fields.speed.sample(realDelta.count(), static_cast<double>(gameDelta), fields.expectedWarp);
        if (fields.speed.detected()) tracker.flagSpeedhack();
    }

    // Shows, hides or rewrites the practice label. Nothing is created until a
    // tracked level is first played in practice mode, so normal mode has no
    // Engram node on screen at all.
    void refreshLabel() {
        auto& fields = *m_fields.self();
        auto* tracker = fields.tracker.get();
        if (!this->labelWanted()) {
            if (fields.label) fields.label->setVisible(false);
            return;
        }

        const Guidance& guidance = tracker->guidanceForLabel();
        if (guidance.analysis.anchors.empty()) {
            if (fields.label) fields.label->setVisible(false);
            return;
        }
        const auto* spawned = tracker->spawned();
        const auto text = practiceLabel(
            guidance.analysis, guidance.recommendation, fields.spawnPct, guidance.config,
            spawned ? spawned->seed : AttemptSeed{}
        );

        if (!fields.label) {
            auto* label = CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
            if (!label) return;
            label->setID("next-anchor-label"_spr);
            label->setAnchorPoint({0.f, 0.f});
            label->setPosition({6.f, 5.f});
            label->setScale(0.3f);
            label->setOpacity(150);
            CCNode* parent = m_uiLayer ? static_cast<CCNode*>(m_uiLayer) : static_cast<CCNode*>(this);
            parent->addChild(label, 100);
            fields.label = label;
        } else {
            fields.label->setString(text.c_str());
        }
        fields.label->setVisible(true);
    }
};

namespace {

// The inputs the game is about to apply, noted on the way into
// processQueuedButtons so that each one can be given its timestamp when the
// game hands it to handleButton.
QueuedStamps s_queued;

} // namespace

// Click logging reads every input where the game applies it. The game queues
// inputs with a timestamp and applies them in processQueuedButtons, which
// calls handleButton for each; other mods deliver inputs through
// handleButton too. Both hooks pass their arguments on unchanged.
class $modify(EngramBaseGameLayer, GJBaseGameLayer) {
    bool isPlayLayer() {
        return static_cast<GJBaseGameLayer*>(PlayLayer::get()) == this;
    }

    void processQueuedButtons(float dt, bool clearInputQueue) {
        auto* tracker = Tracker::active();
        if (tracker && tracker->loggingClicks() && !m_queuedButtons.empty() && this->isPlayLayer()) {
            for (const PlayerButtonCommand& command : m_queuedButtons) {
                s_queued.add(
                    {command.m_isPush, static_cast<int>(command.m_button), command.m_isPlayer2 ? 2 : 1},
                    command.m_timestamp
                );
            }
        }
        GJBaseGameLayer::processQueuedButtons(dt, clearInputQueue);
        s_queued.clear();
    }

    void handleButton(bool down, int button, bool isPlayer1) {
        // Read before the original runs: the click's position is where the
        // player was when the input arrived.
        if (this->isPlayLayer()) {
            static_cast<EngramPlayLayer*>(PlayLayer::get())->recordClick(
                down, button, isPlayer1, s_queued.take({down, button, isPlayer1 ? 1 : 2})
            );
        }
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
    }
};

void engram::gd::refreshPracticeLabel() {
    if (auto* layer = PlayLayer::get()) static_cast<EngramPlayLayer*>(layer)->refreshLabel();
}

void engram::gd::leavingPracticeMode() {
    if (auto* layer = PlayLayer::get()) static_cast<EngramPlayLayer*>(layer)->leavingPracticeMode();
}
