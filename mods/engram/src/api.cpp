// Engram's side of its interface for other mods.
#define GEODE_DEFINE_EVENT_EXPORTS
#include <engram/api.hpp>

#include "tracker.hpp"

#include <Geode/Geode.hpp>

using namespace geode::prelude;
using engram::gd::Tracker;

namespace {

Result<Tracker*> trackedLevel() {
    auto* tracker = Tracker::active();
    if (!tracker || !tracker->tracking()) return Err("No tracked level is being played");
    return Ok(tracker);
}

} // namespace

Result<int> engram::api::version() {
    return Ok(kVersion);
}

Result<engram::ClickAnalysis> engram::api::clickAnalysis() {
    GEODE_UNWRAP_INTO(Tracker* tracker, trackedLevel());
    return Ok(tracker->guidance().clicks);
}

Result<engram::ClickTrack> engram::api::attemptClicks() {
    GEODE_UNWRAP_INTO(Tracker* tracker, trackedLevel());
    const ClickTrack* track = tracker->attemptClicks();
    if (!track) return Err("The attempt logs no clicks");
    return Ok(*track);
}

Result<> engram::api::markPlayback() {
    GEODE_UNWRAP_INTO(Tracker* tracker, trackedLevel());
    if (!tracker->attemptOpen()) return Err("No attempt is in progress");
    tracker->flagPlayback();
    return Ok();
}

Result<> engram::api::submitTimings(std::vector<engram::LabTiming> timings) {
    GEODE_UNWRAP_INTO(Tracker* tracker, trackedLevel());
    if (!tracker->addLabTimings(timings)) return Err("The timings could not be saved");
    return Ok();
}

Result<std::vector<engram::LabTiming>> engram::api::labTimings() {
    GEODE_UNWRAP_INTO(Tracker* tracker, trackedLevel());
    return Ok(tracker->records().labTimings);
}

Result<std::vector<engram::CueTag>> engram::api::cueTags() {
    GEODE_UNWRAP_INTO(Tracker* tracker, trackedLevel());
    return Ok(tracker->records().cueTags);
}

Result<> engram::api::tagCue(
    double anchorPct, std::vector<engram::ClickStat> clicks, int click, engram::CueSense sense
) {
    GEODE_UNWRAP_INTO(Tracker* tracker, trackedLevel());
    if (click < 0 || !tracker->tagCue(anchorPct, clicks, static_cast<std::size_t>(click), sense)) {
        return Err("The cue tag could not be saved");
    }
    return Ok();
}
