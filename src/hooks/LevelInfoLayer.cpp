#include "../level.hpp"
#include "../ui/EngramPopup.hpp"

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
        menu->addChild(createEngramButton(level));
        menu->updateLayout();
        return true;
    }
};
