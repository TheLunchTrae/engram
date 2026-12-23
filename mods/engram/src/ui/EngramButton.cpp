#include "EngramButton.hpp"

#include "../level.hpp"
#include "../store.hpp"
#include "EngramPopup.hpp"

#include <Geode/ui/BasedButtonSprite.hpp>

using namespace geode::prelude;

namespace engram::gd {

namespace {

CCSprite* buttonSprite(bool tracked) {
    auto* sprite = CircleButtonSprite::create(
        CCLabelBMFont::create("E", "bigFont.fnt"),
        tracked ? CircleBaseColor::Green : CircleBaseColor::Gray, CircleBaseSize::Medium
    );
    sprite->setScale(0.8f);
    return sprite;
}

} // namespace

EngramButton* EngramButton::create() {
    auto* button = new EngramButton();
    if (button->setUp()) {
        button->autorelease();
        return button;
    }
    delete button;
    return nullptr;
}

bool EngramButton::setUp() {
    // Grey until refresh(): where the button stands is not known before it
    // is in a menu.
    if (!CCMenuItemSpriteExtra::init(
            buttonSprite(false), nullptr, this, menu_selector(EngramButton::onOpen)
        )) {
        return false;
    }
    this->setID("engram-button"_spr);
    return true;
}

GJGameLevel* EngramButton::level() {
    // Looked up through the parents each time and never kept: a pointer or a
    // reference of the button's own would either dangle or keep the page
    // alive. Every caller has the button in a menu whose parents are alive:
    // just added while its layer is being set up, or running.
    for (auto* node = this->getParent(); node; node = node->getParent()) {
        if (auto* page = typeinfo_cast<LevelInfoLayer*>(node)) return page->m_level;
    }
    auto* layer = PlayLayer::get();
    return layer ? layer->m_level : nullptr;
}

void EngramButton::refresh() {
    const bool tracked = isTracked(describeLevel(this->level()));
    if (tracked == m_tracked) return;
    m_tracked = tracked;
    this->setSprite(buttonSprite(tracked));
}

void EngramButton::onEnter() {
    CCMenuItemSpriteExtra::onEnter();
    this->refresh();
}

void EngramButton::onOpen(CCObject*) {
    auto* level = this->level();
    if (!isSupported(level)) return;
    // The panel can outlive the page. A button that has left the screen is
    // left alone; it matches its colour again when it comes back.
    auto* popup = EngramPopup::create(level, [self = Ref(this)] {
        if (self->isRunning()) self->refresh();
    });
    if (popup) popup->show();
}

} // namespace engram::gd
