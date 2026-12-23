#pragma once

#include <Geode/Geode.hpp>

#include <functional>

namespace engram::gd {

// The round button that opens the panel: green on a tracked level, grey
// otherwise.
class EngramButton : public CCMenuItemSpriteExtra {
public:
    // `level` names the level the button stands for. It is asked again at
    // every use, because a page can swap its level object while the button
    // is on it. It may return null.
    static EngramButton* create(std::function<GJGameLevel*()> level);

    // Matches the button's colour to the level's tracking choice.
    void refresh();

    // The choice may have changed while the button was off screen.
    void onEnter() override;

private:
    bool init(std::function<GJGameLevel*()> level);
    void onOpen(cocos2d::CCObject* sender);

    std::function<GJGameLevel*()> m_level;
    bool m_tracked = false;
};

} // namespace engram::gd
