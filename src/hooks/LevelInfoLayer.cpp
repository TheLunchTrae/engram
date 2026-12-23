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
        // The page swaps its level object when the level is updated, so the
        // button asks for it each time rather than keeping this one. The
        // panel can keep the button alive, so the page is held weakly.
        auto* button = EngramButton::create([page = WeakRef<LevelInfoLayer>(this)]() -> GJGameLevel* {
            const auto alive = page.lock();
            return alive ? alive->m_level : nullptr;
        });
        if (!button) return true;
        menu->addChild(button);
        menu->updateLayout();
        return true;
    }
};
