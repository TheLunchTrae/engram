#pragma once

#include "lab/session.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace engram::lab {

// The short pieces of English the lab shows, kept here so they are tested.

// The two lines of the in-level indicator: "Lab armed" or "Lab playing back",
// and what the lab is doing.
std::string indicatorText(const Progress& progress);

// The panel's first line: "The lab is armed. This run is being recorded."
std::string stateText(const Progress& progress);

// Why the lab stopped, as a sentence for the panel. Empty for no notice.
std::string_view noticeText(Notice notice);

// Why the lab did not start, as a sentence for the panel.
std::string_view refusalText(Refusal refusal);

// A shift in steps: "3 steps early", "1 step late", "as recorded".
std::string shiftText(int steps);

// One click of a finished sweep.
struct FindingText {
    // "Press at 43.2%: 2 steps early to 4 steps late, best 1 step late"
    std::string title;
    // "Window 25 ms. Sent to Engram."
    std::string detail;
};

std::vector<FindingText> describe(const Recording& recording, const Finding& finding);

} // namespace engram::lab
