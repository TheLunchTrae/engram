#pragma once

#include <lab/sweep.hpp>

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>

#include <string>
#include <vector>

namespace engram::lab::gd {

// The lab's panel, opened from the pause menu in practice mode: what the lab
// is doing, its buttons, and what the sweeps found.
class LabPopup : public geode::Popup {
public:
    static LabPopup* create();

private:
    bool setUp();
    // Throws away everything below the title and builds it again from the
    // lab's current state.
    void rebuild();
    // The same, on the next frame: a button must not delete itself while its
    // own callback is still running.
    void rebuildLater();
    void onStart(Scope scope);
    // Closes the panel and the pause menu, so that the game runs on.
    void resumeLater();

    void place(cocos2d::CCNode* node, cocos2d::CCPoint at);
    void placeItem(cocos2d::CCMenuItem* item, cocos2d::CCPoint at);

    // Why the lab did not start, until the next press of a button.
    std::string m_message;
    std::vector<geode::Ref<cocos2d::CCNode>> m_built;
};

} // namespace engram::lab::gd
