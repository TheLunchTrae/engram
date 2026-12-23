#include "../level.hpp"
#include "../ui/EngramButton.hpp"

#include <Geode/Geode.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>

using namespace geode::prelude;
using namespace engram::gd;

class $modify(EngramLevelInfoLayer, LevelInfoLayer) {
    bool init(GJGameLevel* level, bool challenge) {
        if (!LevelInfoLayer::init(level, challenge)) return false;
        if (!isSupported(level)) return true;

        auto* menu = this->getChildByIDRecursive("left-side-menu");
        if (!menu) {
            log::warn("LevelInfoLayer: 'left-side-menu' was not found");
            return true;
        }
        auto* button = EngramButton::create();
        if (!button) return true;
        menu->addChild(button);
        button->refresh();
        menu->updateLayout();
        return true;
    }
};
