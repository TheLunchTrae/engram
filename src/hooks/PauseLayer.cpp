#include "../level.hpp"
#include "../ui/EngramButton.hpp"

#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>

using namespace geode::prelude;
using namespace engram::gd;

class $modify(EngramPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        auto* playLayer = PlayLayer::get();
        auto* level = playLayer ? playLayer->m_level : nullptr;
        if (!isSupported(level)) return;

        auto* button = EngramButton::create([]() -> GJGameLevel* {
            auto* layer = PlayLayer::get();
            return layer ? layer->m_level : nullptr;
        });
        if (!button) return;
        // Since 2.2091 the pause menu's nodes sit inside "main-layer", so the
        // side menu is looked up at any depth.
        if (auto* menu = this->getChildByIDRecursive("left-button-menu")) {
            menu->addChild(button);
            menu->updateLayout();
            return;
        }

        // Node IDs did not name the menu: give the button a menu of its own
        // at the left edge.
        log::warn("PauseLayer: 'left-button-menu' was not found");
        const auto size = CCDirector::get()->getWinSize();
        auto* menu = CCMenu::create();
        menu->setID("engram-menu"_spr);
        menu->setPosition({36.f, size.height / 2.f});
        menu->addChild(button);
        this->addChild(menu, 10);
    }
};
