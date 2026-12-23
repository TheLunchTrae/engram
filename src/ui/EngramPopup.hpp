#pragma once

#include "../level.hpp"

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>

#include <vector>

namespace engram::gd {

// The Engram panel, opened from the level page and the pause menu. With
// tracking off it holds the tracking switch and nothing else.
class EngramPopup : public geode::Popup {
public:
    static EngramPopup* create(GJGameLevel* level);

protected:
    bool init(GJGameLevel* level);

private:
    // Throws away everything below the title and builds it again from the
    // level's current state.
    void rebuild();
    // The same, on the next frame: a button must not delete itself while its
    // own callback is still running.
    void rebuildLater();
    void buildOff();
    void buildOn();

    void onToggleTracking(bool on);
    void onCycleSchedule(int step);
    void onImport();
    void onExport(bool sessionOnly);

    void place(cocos2d::CCNode* node, cocos2d::CCPoint at);
    void placeItem(cocos2d::CCNode* item, cocos2d::CCPoint at);

    geode::Ref<GJGameLevel> m_level;
    LevelRef m_ref;
    std::vector<geode::Ref<cocos2d::CCNode>> m_built;
};

// The round button that opens the panel: green on a tracked level, grey
// otherwise.
CCMenuItemSpriteExtra* createEngramButton(GJGameLevel* level);

} // namespace engram::gd
