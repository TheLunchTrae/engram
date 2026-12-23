#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>

#include <vector>

namespace installer::gd {

// The list of the mods the installer looks after: what is installed, what is
// available, and the button that installs it. Opened from the main menu.
class InstallerPopup : public geode::Popup {
public:
    static InstallerPopup* create();

private:
    bool setUp();
    // Throws away everything below the title and builds it again from the
    // installer's current state.
    void rebuild();
    // Builds the list again when the installer's state or the download's
    // progress has changed. A button never rebuilds the list itself: it
    // must not delete itself while its own callback is running.
    void onTick(float);

    void place(cocos2d::CCNode* node, cocos2d::CCPoint at);
    void placeItem(cocos2d::CCNode* item, cocos2d::CCPoint at);

    std::vector<geode::Ref<cocos2d::CCNode>> m_built;
    unsigned m_shownRevision = 0;
    int m_shownPercent = 0;
};

} // namespace installer::gd
