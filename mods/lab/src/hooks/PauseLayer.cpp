#include "../lab.hpp"
#include "../ui/LabPopup.hpp"

#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/ui/BasedButtonSprite.hpp>

using namespace geode::prelude;
using namespace engram::lab::gd;

class $modify(LabPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        // The lab's button is part of practice mode. Outside it the pause
        // menu has nothing of the lab.
        Lab* lab = Lab::active();
        if (!lab || !lab->available()) return;

        auto* sprite = CircleButtonSprite::create(
            CCLabelBMFont::create("L", "bigFont.fnt"), CircleBaseColor::Pink, CircleBaseSize::Medium
        );
        sprite->setScale(0.8f);
        auto* button = CCMenuItemExt::createSpriteExtra(sprite, [](CCMenuItemSpriteExtra*) {
            if (auto* popup = LabPopup::create()) popup->show();
        });
        button->setID("lab-button"_spr);

        // Since 2.2091 the pause menu's nodes sit inside "main-layer", so the
        // side menu is looked up at any depth.
        if (auto* menu = this->getChildByIDRecursive("left-button-menu")) {
            menu->addChild(button);
            menu->updateLayout();
            return;
        }

        // Node IDs did not name the menu: give the button a menu of its own
        // at the left edge, below where Engram puts its own in the same case.
        log::warn("PauseLayer: 'left-button-menu' was not found");
        const auto size = CCDirector::get()->getWinSize();
        auto* menu = CCMenu::create();
        menu->setID("lab-menu"_spr);
        menu->setPosition({36.f, size.height / 2.f - 40.f});
        menu->addChild(button);
        this->addChild(menu, 10);
    }

    void onNormalMode(CCObject* sender) {
        // The pause menu's way out of practice mode. Before the original,
        // while the level is still in practice mode: playback ends here and
        // lets go of its buttons. The hook on PlayLayer::togglePracticeMode
        // does the same for a call of that function, and a build of the game
        // that has the function inline in this one never makes that call.
        if (Lab* lab = Lab::active()) lab->disarm();
        PauseLayer::onNormalMode(sender);
    }
};
