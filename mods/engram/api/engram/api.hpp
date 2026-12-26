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
#include <engram/seeds.hpp>
#include <engram/types.hpp>

#include <Geode/Result.hpp>
#include <Geode/loader/EventExport.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#ifndef MY_MOD_ID
#define MY_MOD_ID "thelunchtrae.engram"
#endif

namespace engram::api {

// Changes whenever a function below changes meaning or a type it passes
// changes layout.
inline constexpr int kVersion = 8;

// kVersion as the loaded Engram was built with.
GEODE_EVENT_EXPORT(geode::Result<int>, version, (), ());

// Every function below works on the level being played, and fails unless
// that level is tracked. releaseSeed alone has nothing to fail at.

// The level's sections with their click patterns, killer clicks and chains,
// analyzed afresh, for the level as the game deals it: from every counted
// attempt that is not on a fixed seed.
GEODE_EVENT_EXPORT(geode::Result<engram::ClickAnalysis>, clickAnalysis, (), ());

// The same for one case alone: from the counted attempts that started at the
// case's starting point from its seed, whatever set it. The sections are the
// level's own. Its `ofCase` says which case it is of, so that statistics of
// two cases, or of a case and of the level as dealt, are not read as one.
GEODE_EVENT_EXPORT(geode::Result<engram::ClickAnalysis>, caseClickAnalysis, (engram::CaseKey key), (key));

// The inputs of the attempt in progress so far, or of the attempt that ended
// last when none is, without the release that the game begins an attempt with.
// Fails when that attempt logs no clicks.
GEODE_EVENT_EXPORT(geode::Result<engram::ClickTrack>, attemptClicks, (), ());

// Marks the attempt in progress as one in which inputs were played back, so
// that it counts toward no anchor and no statistic.
GEODE_EVENT_EXPORT(geode::Result<>, markPlayback, (), ());

// Timings found by replaying the level. Engram keeps them with the level and
// places its cues at them.
GEODE_EVENT_EXPORT(geode::Result<>, submitTimings, (std::vector<engram::LabTiming> timings), (timings));

// The timings Engram keeps for the level, of every case and of none.
// `timingsOf` takes the ones that go with some click statistics from them.
GEODE_EVENT_EXPORT(geode::Result<std::vector<engram::LabTiming>>, labTimings, (), ());

// The cue tags the player has given the level's clicks, of every section.
// `sectionTags` takes a section's own from them.
GEODE_EVENT_EXPORT(geode::Result<std::vector<engram::CueTag>>, cueTags, (), ());

// The seed of the attempt in progress, or of the attempt that started last
// when none is: the game's random state at the spawn, and what set it. The
// state is empty for an attempt that started outside practice mode, where
// Engram does not read it. Two attempts that started at the same place from
// the same state are on the same case, as far as a seed decides one. Engram
// takes the seed in its hook on PlayLayer::resetLevel, which may run after
// the caller's hook on it: ask from the attempt's first step on. Fails
// before the level's first tracked spawn.
GEODE_EVENT_EXPORT(geode::Result<engram::AttemptSeed>, attemptSeed, (), ());

// The case that attempt is on: where it started, and the seed it started
// from. This is what holdSeed takes to replay the attempt's randomness, and
// what caseClickAnalysis takes for the statistics of the same case. Fails
// for an attempt that started outside practice mode.
GEODE_EVENT_EXPORT(geode::Result<engram::CaseKey>, attemptCase, (), ());

// Starts every coming attempt of the level from `seed`, whatever the
// player's seed option says, until releaseSeed. The hold also ends when the
// level or practice mode is left, at the latest on the first frame outside
// practice mode, and when tracking is turned off. Fails outside practice
// mode. No mod but Engram writes the game's random state, and Engram writes
// it as an attempt starts: ask before the level restarts. An attempt under
// the hold is on a fixed seed and counts toward no statistic, and toward
// nothing once it is marked as a playback attempt.
GEODE_EVENT_EXPORT(geode::Result<>, holdSeed, (std::uint64_t seed), (seed));

// Ends holdSeed: from the next attempt on, the player's option decides
// again. Succeeds when nothing was held.
GEODE_EVENT_EXPORT(geode::Result<>, releaseSeed, (), ());

// The cases the player saved for the level: each has a name, the place an
// attempt on it starts from, and its seed.
GEODE_EVENT_EXPORT(geode::Result<std::vector<engram::SavedCase>>, savedCases, (), ());

// Puts the saved case of that name in use, as the player does on Engram's
// seeds page: from the next attempt on, one that starts at the case's
// starting point starts from its seed. For a press of a button by the
// player. Fails when the level has no such case or the choice could not be
// saved, and is then in effect until the level is left.
GEODE_EVENT_EXPORT(geode::Result<>, useCase, (std::string name), (name));

// The saved case in use, or nothing when the player's seed option is another.
GEODE_EVENT_EXPORT(geode::Result<std::optional<engram::SavedCase>>, caseInUse, (), ());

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
