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

Result<engram::ClickAnalysis> engram::api::caseClickAnalysis(engram::CaseKey key) {
    GEODE_UNWRAP_INTO(Tracker* tracker, trackedLevel());
    return Ok(tracker->caseClicks(key));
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

Result<engram::AttemptSeed> engram::api::attemptSeed() {
    GEODE_UNWRAP_INTO(Tracker* tracker, trackedLevel());
    const auto* spawned = tracker->spawned();
    if (!spawned) return Err("No attempt has started");
    return Ok(spawned->seed);
}

Result<engram::CaseKey> engram::api::attemptCase() {
    GEODE_UNWRAP_INTO(Tracker* tracker, trackedLevel());
    const auto ran = tracker->attemptCase();
    if (!ran) return Err("No attempt has started in practice mode");
    return Ok(*ran);
}

Result<> engram::api::holdSeed(std::uint64_t seed) {
    GEODE_UNWRAP_INTO(Tracker* tracker, trackedLevel());
    // The seed is set in practice mode only, so a hold asked for anywhere
    // else would wait for a practice mode nobody is in.
    auto* layer = PlayLayer::get();
    if (!layer || !layer->m_isPracticeMode) return Err("The level is not in practice mode");
    tracker->holdSeed(seed);
    return Ok();
}

Result<> engram::api::releaseSeed() {
    // Leaving the level or turning tracking off has ended the hold already.
    if (auto* tracker = Tracker::active()) tracker->releaseSeed();
    return Ok();
}

Result<std::vector<engram::SavedCase>> engram::api::savedCases() {
    GEODE_UNWRAP_INTO(Tracker* tracker, trackedLevel());
    return Ok(tracker->seeds().cases());
}

Result<> engram::api::useCase(std::string name) {
    GEODE_UNWRAP_INTO(Tracker* tracker, trackedLevel());
    if (!tracker->seeds().useCase(name)) return Err("The level has no saved case of that name");
    if (!tracker->seeds().save()) return Err("The seed choice could not be saved");
    return Ok();
}

Result<std::optional<engram::SavedCase>> engram::api::caseInUse() {
    GEODE_UNWRAP_INTO(Tracker* tracker, trackedLevel());
    const SavedCase* selected = tracker->seeds().selectedCase();
    return Ok(selected ? std::optional(*selected) : std::nullopt);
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
