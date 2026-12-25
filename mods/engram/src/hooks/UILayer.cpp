#include "PlayLayer.hpp"

#include <Geode/Geode.hpp>
#include <Geode/Enums.hpp>
#include <Geode/modify/UILayer.hpp>

using namespace geode::prelude;
using namespace engram::gd;

class $modify(EngramUILayer, UILayer) {
    // The game's own key for practice mode, which works during play. Hooked
    // for the same reason as the pause menu's button: a build of the game
    // can have PlayLayer::togglePracticeMode inlined here. endSeedWork does
    // nothing when the key is turning practice mode on.
    bool handleAction(int action, bool down, double timestamp) {
        if (down && action == static_cast<int>(GJActionID::TogglePracticeMode)) endSeedWork();
        return UILayer::handleAction(action, down, timestamp);
    }
};
