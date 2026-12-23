#pragma once

#include <Geode/Geode.hpp>

namespace engram::gd {

// The round button that opens the panel: green on a tracked level, grey
// otherwise. It keeps no level and no page. On the level page it stands for
// the level of the page above it, which can swap its level object while the
// button is on it; anywhere else, for the level being played.
class EngramButton : public CCMenuItemSpriteExtra {
public:
    static EngramButton* create();

    // Matches the button's colour to the level's tracking choice. For when
    // the button has been added to its menu, and when the choice changes
    // while it is on screen.
    void refresh();

    // The choice may have changed while the button was off screen.
    void onEnter() override;

private:
    bool setUp();
    void onOpen(cocos2d::CCObject* sender);
    GJGameLevel* level();

    bool m_tracked = false;
};

} // namespace engram::gd
