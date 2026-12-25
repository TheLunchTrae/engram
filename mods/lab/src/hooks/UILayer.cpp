#include "../lab.hpp"

#include <Geode/Geode.hpp>
#include <Geode/Enums.hpp>
#include <Geode/modify/UILayer.hpp>

using namespace geode::prelude;
using engram::lab::gd::Lab;

class $modify(LabUILayer, UILayer) {
    bool handleAction(int action, bool down, double timestamp) {
        // The game's own key for practice mode, which works during play.
        // Before the original, as in the hook on PauseLayer::onNormalMode
        // and for the same reason: the game may have
        // PlayLayer::togglePracticeMode inline here.
        if (down && action == static_cast<int>(GJActionID::TogglePracticeMode)) {
            if (Lab* lab = Lab::active(); lab && lab->inPractice()) lab->disarm();
        }
        return UILayer::handleAction(action, down, timestamp);
    }
};
