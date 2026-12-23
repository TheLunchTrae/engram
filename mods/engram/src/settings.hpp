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

// The schedule a level uses until the player picks one for it.
SchedulerMode defaultSchedulerMode();
bool showPracticeLabel();
bool detectSpeedhackByTiming();

// Names for the panel, in the same words as the settings page.
std::string schedulerLabel(SchedulerMode mode);

} // namespace engram::gd
