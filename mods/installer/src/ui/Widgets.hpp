#pragma once

#include <Geode/Geode.hpp>

#include <string>

// The few nodes the installer's popups share.
namespace installer::gd {

inline constexpr float kStatusScale = 0.6f;
inline constexpr cocos2d::ccColor3B kStatusColor{210, 210, 210};
inline constexpr cocos2d::ccColor3B kFailedColor{255, 150, 130};

// A label that is scaled down to fit `maxWidth`.
inline cocos2d::CCLabelBMFont* label(const std::string& text, const char* font, float scale, float maxWidth) {
    auto* node = cocos2d::CCLabelBMFont::create(text.c_str(), font);
    node->limitLabelWidth(maxWidth, scale, 0.1f);
    return node;
}

// The dark panel behind a row.
inline cocos2d::extension::CCScale9Sprite* darkPanel(cocos2d::CCSize size) {
    // Drawn at double size and scaled down, which keeps the corners small.
    auto* sprite = cocos2d::extension::CCScale9Sprite::create("square02b_001.png");
    sprite->setColor({0, 0, 0});
    sprite->setOpacity(70);
    sprite->setContentSize({size.width * 2.f, size.height * 2.f});
    sprite->setScale(0.5f);
    return sprite;
}

inline ButtonSprite* buttonSprite(const char* caption, const char* texture = "GJ_button_01.png") {
    return ButtonSprite::create(caption, 70, true, "bigFont.fnt", texture, 24.f, 0.4f);
}

} // namespace installer::gd
