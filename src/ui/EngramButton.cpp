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

EngramButton* EngramButton::create(std::function<GJGameLevel*()> level) {
    auto* button = new EngramButton();
    if (button->init(std::move(level))) {
        button->autorelease();
        return button;
    }
    delete button;
    return nullptr;
}

bool EngramButton::init(std::function<GJGameLevel*()> level) {
    m_level = std::move(level);
    m_tracked = isTracked(describeLevel(m_level()));
    if (!CCMenuItemSpriteExtra::init(
            buttonSprite(m_tracked), nullptr, this, menu_selector(EngramButton::onOpen)
        )) {
        return false;
    }
    this->setID("engram-button"_spr);
    return true;
}

void EngramButton::refresh() {
    const bool tracked = isTracked(describeLevel(m_level()));
    if (tracked == m_tracked) return;
    m_tracked = tracked;
    this->setSprite(buttonSprite(tracked));
}

void EngramButton::onEnter() {
    CCMenuItemSpriteExtra::onEnter();
    this->refresh();
}

void EngramButton::onOpen(CCObject*) {
    auto* level = m_level();
    if (!isSupported(level)) return;
    auto* popup = EngramPopup::create(level, [self = Ref(this)] { self->refresh(); });
    if (popup) popup->show();
}

} // namespace engram::gd
