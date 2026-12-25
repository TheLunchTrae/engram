#pragma once

#include "../lab.hpp"

#include <lab/sweep.hpp>

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace engram::lab::gd {

// The lab's panel, opened from the pause menu in practice mode: what the lab
// is doing, its buttons, what the sweeps found, and the comparison of each
// section's click patterns.
class LabPopup : public geode::Popup {
public:
    static LabPopup* create();

private:
    enum class View {
        Sweeps,     // the lab's state, its buttons and its findings
        Patterns,   // one section's patterns, compared
        Clicks,     // the clicks of those patterns, and their cue tags
    };

    // One row of the list: two lines, and a note below them that makes the
    // row as much taller as it needs.
    struct Row {
        std::string title;
        std::string detail;
        std::string note;
        bool selected = false;
    };

    // A click of the comparison on show, as the click list has it.
    struct ShownClick {
        const ClickPattern* pattern = nullptr;
        Which which;
        ClickRating rating;
    };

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

    void buildSweeps(Lab& lab);
    void buildPatterns();
    void buildClicks();
    // The panel's top: a line in gold and a sentence or two below it.
    void head(const std::string& line, const std::string& note);
    // The list, or `empty` in its place when there are no rows. A selected
    // row is scrolled into view.
    void list(const std::vector<Row>& rows, const std::string& empty);
    void button(const char* caption, const char* id, float x, std::function<void()> action);
    void arrow(bool forward, const char* id, float x, std::function<void()> action);

    // The comparison on show and its section, or null when there is none.
    const Comparison* shown() const;
    const SectionClicks* shownSection() const;
    std::vector<ShownClick> shownClicks() const;
    // Reads the patterns from Engram and compares them, for the Patterns
    // view as it opens.
    void refreshBoard();
    // Shows the patterns of the next saved case, and after the last one
    // those of the level as the game deals it.
    void nextCase();
    // Gives the selected click the next cue tag: visual, audio, none, and
    // back to not set.
    void cycleCue();

    void place(cocos2d::CCNode* node, cocos2d::CCPoint at);
    void placeItem(cocos2d::CCMenuItem* item, cocos2d::CCPoint at);

    View m_view = View::Sweeps;
    PatternBoard m_board;
    // The saved case whose patterns are on show, by name. Empty for the
    // level as the game deals it.
    std::string m_caseName;
    std::size_t m_comparison = 0;
    std::size_t m_click = 0;
    // Why the lab did not start or a tag was not kept, until the next press
    // of a button.
    std::string m_message;
    std::vector<geode::Ref<cocos2d::CCNode>> m_built;
};

} // namespace engram::lab::gd
