#include "../lab.hpp"

#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include <memory>

using namespace geode::prelude;
using engram::lab::gd::Lab;

// Every hook in this file calls the original with the arguments it received
// and returns what the original returned. An input of the player's is never
// held back or changed. While the lab is armed in practice mode, and only
// then, it adds inputs of its own through GJBaseGameLayer::handleButton.
class $modify(LabPlayLayer, PlayLayer) {
    struct Fields {
        std::unique_ptr<Lab> lab;
    };

    bool init(GJGameLevel* level, bool dontCreateObjects) {
        // Before the original: the first respawn can happen inside it.
        m_fields->lab = std::make_unique<Lab>(this);
        return PlayLayer::init(level, dontCreateObjects);
    }

    void resetLevel() {
        Lab* lab = Lab::of(this);
        if (lab) lab->beforeReset();
        PlayLayer::resetLevel();
        if (lab) lab->spawned();
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        Lab* lab = Lab::of(this);
        if (lab) lab->enterDestroy();
        PlayLayer::destroyPlayer(player, object);
        // The level can be left from inside the original, which takes the
        // lab with it.
        if (lab && Lab::of(this) == lab) lab->leaveDestroy();
    }

    void togglePracticeMode(bool practiceMode) {
        // Before the original, while the level is still in practice mode:
        // playback ends here and lets go of its buttons, and nothing of the
        // lab is left when normal mode begins.
        if (!practiceMode) {
            if (Lab* lab = Lab::of(this)) lab->disarm();
        }
        PlayLayer::togglePracticeMode(practiceMode);
    }

    void onQuit() {
        if (Lab* lab = Lab::of(this)) lab->disarm();
        PlayLayer::onQuit();
    }
};

class $modify(LabBaseGameLayer, GJBaseGameLayer) {
    void update(float dt) {
        if (Lab* lab = Lab::of(this)) lab->betweenFrames();
        GJBaseGameLayer::update(dt);
    }

    void processCommands(float dt, bool isHalfTick, bool isLastTick) {
        Lab* lab = Lab::of(this);
        if (lab) lab->beforeStep();
        GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
        if (lab) lab->afterStep();
    }

    void handleButton(bool down, int button, bool isPlayer1) {
        if (Lab* lab = Lab::of(this)) lab->input(down, button, isPlayer1);
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
    }
};
