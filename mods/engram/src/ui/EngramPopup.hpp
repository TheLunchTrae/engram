#pragma once

#include "../level.hpp"

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>

#include <engram/export.hpp>
#include <engram/types.hpp>

#include <functional>
#include <vector>

namespace engram::gd {

class Tracker;
struct Guidance;

// The Engram panel, opened from the level page and the pause menu. With
// tracking off it holds the tracking switch and nothing else.
class EngramPopup : public geode::Popup {
public:
    // `onTrackingChanged` runs each time the tracking switch is used, so
    // that whatever opened the panel can show the new choice.
    static EngramPopup* create(GJGameLevel* level, std::function<void()> onTrackingChanged);

protected:
    bool init(GJGameLevel* level, std::function<void()> onTrackingChanged);

private:
    // Throws away everything below the title and builds it again from the
    // level's current state.
    void rebuild();
    // The same, on the next frame: a button must not delete itself while its
    // own callback is still running.
    void rebuildLater();
    // One centred message in place of the panel's body.
    void buildNote(const char* text);
    // The body for a tracked level. `tracker` is the level's tracker while
    // the level is being played.
    void buildOn(const LevelRecords& records, Tracker* tracker);
    // The list in the middle of the body: the sections, or the clicks that
    // deaths are put down to.
    void buildSectionList(const Guidance& guidance);
    void buildClickList(const Guidance& guidance);

    void onToggleTracking(bool on);
    void onCycleSchedule(int step);
    void onImport();
    void onExport(bool sessionOnly);

    void place(cocos2d::CCNode* node, cocos2d::CCPoint at);
    void placeItem(cocos2d::CCNode* item, cocos2d::CCPoint at);

    geode::Ref<GJGameLevel> m_level;
    std::function<void()> m_onTrackingChanged;
    LevelRef m_ref;
    bool m_showClicks = false;
    std::vector<geode::Ref<cocos2d::CCNode>> m_built;
};

} // namespace engram::gd
