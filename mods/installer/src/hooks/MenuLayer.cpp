#include "../Installer.hpp"
#include "../ui/InstallerPopup.hpp"

#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/ui/BasedButtonSprite.hpp>

using namespace geode::prelude;
using namespace installer::gd;

class $modify(InstallerMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;

        if (auto* menu = this->getChildByID("bottom-menu")) {
            auto* sprite = CircleButtonSprite::create(
                CCLabelBMFont::create("E", "bigFont.fnt"), CircleBaseColor::Green, CircleBaseSize::MediumAlt
            );
            auto* button = CCMenuItemSpriteExtra::create(sprite, this, menu_selector(InstallerMenuLayer::onInstaller));
            button->setID("installer-button"_spr);
            menu->addChild(button);
            menu->updateLayout();
        } else {
            log::warn("MenuLayer: 'bottom-menu' was not found");
        }

        Installer::get().checkAtStartup();
        if (Installer::get().startupOffer() != Installer::StartupOffer::None) {
            this->schedule(schedule_selector(InstallerMenuLayer::onOfferTick), 0.25f);
        }
        return true;
    }

    // Brings the startup offers up once the check has an answer. It runs only
    // while the main menu is on screen, so nothing appears anywhere else.
    void onOfferTick(float) {
        auto& installer = Installer::get();
        const auto offer = installer.startupOffer();
        if (offer == Installer::StartupOffer::Waiting) return;
        // While the menu is still sliding in, the scene on screen is the
        // transition, and a popup shown now would go with it.
        if (offer == Installer::StartupOffer::Due && CCDirector::sharedDirector()->getRunningScene() != this->getParent()) {
            return;
        }
        this->unschedule(schedule_selector(InstallerMenuLayer::onOfferTick));
        if (offer == Installer::StartupOffer::Due) installer.showStartupOffer();
    }

    void onInstaller(CCObject*) {
        if (auto* popup = InstallerPopup::create()) popup->show();
    }
};
