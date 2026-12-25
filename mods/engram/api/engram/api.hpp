#pragma once

// Engram's interface for other mods, used by Engram Lab. The functions are
// Geode event exports: a mod that calls them needs no import library, and a
// call returns an error when Engram is not loaded.
//
// The types are Engram's core types, passed by value between the two mods,
// so both sides must be built from the same sources. `version()` is how a
// caller finds out that they were not.

#include <engram/clicks.hpp>
#include <engram/cues.hpp>
#include <engram/patterns.hpp>

#include <Geode/Result.hpp>
#include <Geode/loader/EventExport.hpp>

#include <vector>

#ifndef MY_MOD_ID
#define MY_MOD_ID "thelunchtrae.engram"
#endif

namespace engram::api {

// Changes whenever a function below changes meaning or a type it passes
// changes layout.
inline constexpr int kVersion = 4;

// kVersion as the loaded Engram was built with.
GEODE_EVENT_EXPORT(geode::Result<int>, version, (), ());

// Every function below works on the level being played, and fails unless
// that level is tracked.

// The level's sections with their click patterns, killer clicks and chains,
// analyzed afresh.
GEODE_EVENT_EXPORT(geode::Result<engram::ClickAnalysis>, clickAnalysis, (), ());

// The inputs of the attempt in progress so far, or of the attempt that ended
// last when none is. Fails when that attempt logs no clicks.
GEODE_EVENT_EXPORT(geode::Result<engram::ClickTrack>, attemptClicks, (), ());

// Marks the attempt in progress as one in which inputs were played back, so
// that it counts toward no anchor and no statistic.
GEODE_EVENT_EXPORT(geode::Result<>, markPlayback, (), ());

// Timings found by replaying the level. Engram keeps them with the level and
// places its cues at them.
GEODE_EVENT_EXPORT(geode::Result<>, submitTimings, (std::vector<engram::LabTiming> timings), (timings));

// The timings Engram keeps for the level.
GEODE_EVENT_EXPORT(geode::Result<std::vector<engram::LabTiming>>, labTimings, (), ());

// The cue tags the player has given the level's clicks, of every section.
// `sectionTags` takes a section's own from them.
GEODE_EVENT_EXPORT(geode::Result<std::vector<engram::CueTag>>, cueTags, (), ());

// Tags click number `click` of the `clicks` of a pattern of the level's
// click statistics, in place of every tag it has. `anchorPct` is where the
// pattern's section starts: its `fromPct`. Unset takes the click's tag away.
GEODE_EVENT_EXPORT(
    geode::Result<>,
    tagCue,
    (double anchorPct, std::vector<engram::ClickStat> clicks, int click, engram::CueSense sense),
    (anchorPct, clicks, click, sense)
);

} // namespace engram::api
