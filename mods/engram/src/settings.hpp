#pragma once

#include <engram/config.hpp>
#include <engram/scheduler.hpp>

#include <optional>
#include <string>

namespace engram::gd {

// World units in one block of the editor grid.
inline constexpr double kBlock = 30.0;

// The core's thresholds as the player set them. The anchor merge distance is
// set in blocks and the core works in percent, so it is converted with the
// level's length; without a length the core's default tolerance stands.
Config readConfig(std::optional<double> levelLength);
// The anchor merge distance alone, in percent of a level of that length: how
// far from a place a start still is one from it.
double anchorTolerancePct(std::optional<double> levelLength);

// The schedule a level uses until the player picks one for it.
SchedulerMode defaultSchedulerMode();
bool showPracticeLabel();
bool detectSpeedhackByTiming();
// Whether normal-mode attempts log their clicks. Practice and start-position
// attempts on a tracked level always do.
bool logNormalClicks();

// What the cue helper shows and plays.
struct CueSettings {
    bool marker = true;
    bool tick = true;
    double tickOffsetSeconds = 0;   // negative plays the tick earlier
    float tickVolume = 0.6f;        // 0 to 1

    bool any() const { return marker || tick; }
};
CueSettings readCueSettings();

// Names for the panel, in the same words as the settings page.
std::string schedulerLabel(SchedulerMode mode);

} // namespace engram::gd
