#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>

#include <cstddef>
#include <vector>

namespace installer::gd {

// The other versions of one mod that can be installed, newest first, each
// with the button that installs it. Opened from the installer's list. It
// closes when a set starts, so that the list shows the downloads.
class VersionsPopup : public geode::Popup {
public:
    static VersionsPopup* create(std::size_t mod);

private:
    bool setUp(std::size_t mod);
    void rebuild();
    // Builds the page again when the installer's state or the page has
    // changed. A button never rebuilds it itself: it must not delete itself
    // while its own callback is running.
    void onTick(float);

    void place(cocos2d::CCNode* node, cocos2d::CCPoint at);
    void placeItem(cocos2d::CCNode* item, cocos2d::CCPoint at);

    std::size_t m_mod = 0;
    std::size_t m_page = 0;
    std::size_t m_shownPage = 0;
    unsigned m_shownRevision = 0;
    std::vector<geode::Ref<cocos2d::CCNode>> m_built;
};

} // namespace installer::gd
