#include "PlayLayer.hpp"

#include "../level.hpp"
#include "../settings.hpp"
#include "../tracker.hpp"

#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include <engram/speed.hpp>
#include <engram/text.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <memory>
#include <optional>

using namespace geode::prelude;
using namespace engram;
using namespace engram::gd;

// Every hook here only reads the game. Each one calls the original with the
// arguments it was given and returns what the original returned: input,
// physics, speed and hitboxes are never changed.
class $modify(EngramPlayLayer, PlayLayer) {
    struct Fields {
        std::unique_ptr<Tracker> tracker;
        Ref<CCLabelBMFont> label;

        // Speedhack watch, restarted at every spawn.
        SpeedMonitor speed;
        std::optional<std::chrono::steady_clock::time_point> lastFrame;
        double expectedWarp = 1.0;
        float spawnX = 0.f;
        double spawnPct = 0;
        bool speedArmed = false;
        bool timingDetection = true;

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
    // label's guidance up to date, however long the log.
    void refreshGuidanceWhileIdle(Tracker& tracker) {
        if (this->labelWanted()) tracker.refreshWhileIdle();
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
                tracker->spawn(this->mode(), at, m_levelLength);

                fields.spawns += 1;
                fields.speed.reset();
                fields.lastFrame.reset();
                fields.speedArmed = false;
                fields.spawnX = static_cast<float>(at.x);
                fields.timingDetection = detectSpeedhackByTiming();
                fields.firstHit = nullptr;
                fields.sawHit = false;
            }
        }
        this->refreshLabel();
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
            // Closed already when a mod left the level inside the original:
            // the death is recorded and no label is left to analyse for.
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
        PlayLayer::onQuit();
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
        if (!tracker || !tracker->attemptOpen()) return;

        // Kept for the ways out of a level that end the layer without a call
        // this file hooks.
        tracker->seen(this->where());
        if (m_ignoreDamage) tracker->flagNoclip();
        if (!tracker->speedhackFlagged()) this->watchSpeed(fields, *tracker, dt);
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
        const auto text = practiceLabel(
            guidance.analysis, guidance.recommendation, fields.spawnPct, guidance.config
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

void engram::gd::refreshPracticeLabel() {
    if (auto* layer = PlayLayer::get()) static_cast<EngramPlayLayer*>(layer)->refreshLabel();
}
