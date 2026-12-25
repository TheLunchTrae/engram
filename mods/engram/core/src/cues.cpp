#include "engram/cues.hpp"

#include "engram/file.hpp"

#include "records.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace engram {

namespace {

constexpr int kLabNotesVersion = 1;

// More clicks than any sweep moves together.
constexpr int kMaxTimingClicks = 1000;

// More clicks than a section's pattern has.
constexpr int kMaxPlace = 100'000;

bool usable(const ClickKind& kind) {
    return kind.button >= 1 && kind.button <= 3 && kind.player >= 1 && kind.player <= 2;
}

bool usable(const ClickPlace& place) {
    return place.anchorPct >= 0 && place.anchorPct <= 100 && place.place >= 0 && place.place <= kMaxPlace
        && std::isfinite(place.firstX);
}

bool usable(const LabTiming& timing) {
    return std::isfinite(timing.baselineX) && std::isfinite(timing.x) && std::isfinite(timing.lowX)
        && std::isfinite(timing.highX) && timing.lowX <= timing.highX && timing.grain > 0
        && timing.grain <= 1 && timing.clicks >= 1 && timing.clicks <= kMaxTimingClicks
        && usable(timing.kind) && (!timing.place || usable(*timing.place))
        && (!timing.ofCase || (timing.ofCase->startPct >= 0 && timing.ofCase->startPct <= 100));
}

bool usable(const CueTag& tag) {
    return std::isfinite(tag.lowX) && std::isfinite(tag.highX) && tag.lowX <= tag.highX
        && std::isfinite(tag.firstLowX) && std::isfinite(tag.firstHighX) && tag.firstLowX <= tag.firstHighX
        && tag.anchorPct >= 0 && tag.anchorPct <= 100 && usable(tag.kind);
}

// Whether a section whose anchor was at `keptPct` is the one that starts at
// `anchorPct`.
bool sameStart(double keptPct, double anchorPct, double tolerancePct) {
    return std::abs(keptPct - anchorPct) <= tolerancePct;
}

bool withinReach(double x, const ClickStat& click) {
    return x >= click.lowX - kClickReach && x <= click.highX + kClickReach;
}

// Whether the timing, as its section reads it, is for click number `click`
// of a pattern's `clicks`.
bool isTimingOf(const LabTiming& timing, std::span<const ClickStat> clicks, std::size_t click) {
    const ClickStat& due = clicks[click];
    if (timing.kind != due.kind || !withinReach(timing.baselineX, due)) return false;
    if (timing.place) {
        const ClickOrder order = orderOf(clicks, click);
        return timing.place->place == order.place && withinReach(timing.place->firstX, clicks[order.first]);
    }
    // Every x of the window passes. One unit covers rounding.
    if (timing.lowX > due.highX + 1 || timing.highX < due.lowX - 1) return false;
    const double distance = std::abs(timing.baselineX - due.centerX);
    return std::none_of(clicks.begin(), clicks.end(), [&](const ClickStat& other) {
        return other.kind == timing.kind && std::abs(timing.baselineX - other.centerX) < distance;
    });
}

// Whether two timings are for the same click of the same section.
bool sameClick(const LabTiming& a, const LabTiming& b, double tolerancePct) {
    if (a.kind != b.kind || a.ofCase != b.ofCase || std::abs(a.baselineX - b.baselineX) > kClickReach) return false;
    if (!a.place || !b.place) return !a.place && !b.place;
    return a.place->place == b.place->place && std::abs(a.place->firstX - b.place->firstX) <= kClickReach
        && sameStart(a.place->anchorPct, b.place->anchorPct, tolerancePct);
}

// Whether the tag, one of its section's, is for click number `click` of a
// pattern's `clicks`: at the tag's place, of its kind, with a surviving
// range that meets the tag's, in a pattern where the player's first click is
// where it was in the tag's. Those are the terms on which two patterns have a
// click in common.
bool isTagOf(const CueTag& tag, std::span<const ClickStat> clicks, std::size_t click) {
    const ClickStat& tagged = clicks[click];
    const ClickOrder order = orderOf(clicks, click);
    const ClickStat& first = clicks[order.first];
    return tag.place == order.place && tag.kind == tagged.kind && tag.lowX <= tagged.highX
        && tag.highX >= tagged.lowX && tag.firstLowX <= first.highX && tag.firstHighX >= first.lowX;
}

// The input a JSON object names with `push`, `button` and `player`.
bool readKind(const Json& json, ClickKind& out) {
    const auto push = json.find("push");
    const auto button = json.find("button");
    const auto player = json.find("player");
    if (push == json.end() || !push->is_boolean() || button == json.end() || !button->is_number_integer()
        || player == json.end() || !player->is_number_integer()) {
        return false;
    }
    // Compared as JSON numbers, so that a value no int holds is refused
    // instead of narrowed.
    if (*button < 1 || *button > 3 || *player < 1 || *player > 2) return false;
    out = {push->get<bool>(), button->get<int>(), player->get<int>()};
    return true;
}

bool readTiming(const Json& json, LabTiming& out) {
    if (!json.is_object()) return false;
    const auto number = [&](const char* key, double& value) {
        const auto it = json.find(key);
        if (it == json.end() || !it->is_number()) return false;
        value = it->get<double>();
        return true;
    };
    const auto integer = [&](const char* key, std::int64_t& value) {
        const auto it = json.find(key);
        if (it == json.end() || !it->is_number_integer()) return false;
        // An unsigned value past the signed range would wrap around.
        if (it->is_number_unsigned() && it->get<std::uint64_t>() > static_cast<std::uint64_t>(INT64_MAX)) return false;
        value = it->get<std::int64_t>();
        return true;
    };

    const auto boolean = [&](const char* key, bool& value) {
        const auto it = json.find(key);
        if (it == json.end() || !it->is_boolean()) return false;
        value = it->get<bool>();
        return true;
    };

    std::int64_t clicks = 0;
    if (!readKind(json, out.kind) || !integer("clicks", clicks) || !integer("time_ms", out.timeMs)
        || !number("baseline_x", out.baselineX) || !number("x", out.x) || !number("low_x", out.lowX)
        || !number("high_x", out.highX) || !number("grain", out.grain) || !boolean("low_open", out.lowOpen)
        || !boolean("high_open", out.highOpen)) {
        return false;
    }
    // Written only when the place is known, and then whole.
    if (json.contains("place") || json.contains("anchor_pct") || json.contains("first_x")) {
        std::int64_t place = 0;
        ClickPlace known;
        if (!integer("place", place) || !number("anchor_pct", known.anchorPct) || !number("first_x", known.firstX)) {
            return false;
        }
        if (place < 0 || place > kMaxPlace) return false;
        known.place = static_cast<int>(place);
        out.place = known;
    }
    // In range before it is narrowed; `usable` holds the rules.
    if (clicks < 1 || clicks > kMaxTimingClicks) return false;
    out.clicks = static_cast<int>(clicks);
    return usable(out);
}

bool readCaseTiming(const Json& json, LabTiming& out) {
    if (!json.is_object()) return false;
    const auto start = json.find("case_start_pct");
    const auto seed = json.find("case_seed");
    if (start == json.end() || !start->is_number() || seed == json.end() || !seed->is_string()) return false;
    const auto state = seedFromText(seed->get_ref<const std::string&>());
    if (!state) return false;
    out.ofCase = CaseKey{start->get<double>(), *state};
    return readTiming(json, out);
}

bool readCueTag(const Json& json, CueTag& out) {
    if (!json.is_object() || !readKind(json, out.kind)) return false;
    const auto place = json.find("place");
    const auto cue = json.find("cue");
    const auto number = [&](const char* key, double& value) {
        const auto found = json.find(key);
        if (found == json.end() || !found->is_number()) return false;
        value = found->get<double>();
        return true;
    };
    if (place == json.end() || !place->is_number_integer() || cue == json.end() || !cue->is_string()
        || !number("anchor_pct", out.anchorPct) || !number("low_x", out.lowX) || !number("high_x", out.highX)
        || !number("first_low_x", out.firstLowX) || !number("first_high_x", out.firstHighX)) {
        return false;
    }
    // Compared as a JSON number, so that a value no int holds is refused
    // rather than narrowed.
    if (*place < 0 || *place > kMaxPlace) return false;
    out.place = place->get<int>();
    const auto sense = cueSenseFromString(cue->get_ref<const std::string&>());
    // An unset tag is never written: it is the absence of one.
    if (!sense || *sense == CueSense::Unset) return false;
    out.sense = *sense;
    return usable(out);
}

Json kindJson(const ClickKind& kind) {
    Json json;
    json["push"] = kind.push;
    json["button"] = kind.button;
    json["player"] = kind.player;
    return json;
}

} // namespace

std::string_view nameOf(CueSense sense) {
    switch (sense) {
        case CueSense::Unset: return "unset";
        case CueSense::Visual: return "visual";
        case CueSense::Audio: return "audio";
        case CueSense::None: return "none";
    }
    return "unset";
}

std::optional<CueSense> cueSenseFromString(std::string_view text) {
    for (const CueSense sense : {CueSense::Unset, CueSense::Visual, CueSense::Audio, CueSense::None}) {
        if (text == nameOf(sense)) return sense;
    }
    return std::nullopt;
}

Json toJson(const LabTiming& timing) {
    Json json = kindJson(timing.kind);
    if (timing.place) {
        json["anchor_pct"] = timing.place->anchorPct;
        json["place"] = timing.place->place;
        json["first_x"] = timing.place->firstX;
    }
    json["baseline_x"] = timing.baselineX;
    json["x"] = timing.x;
    json["low_x"] = timing.lowX;
    json["high_x"] = timing.highX;
    json["low_open"] = timing.lowOpen;
    json["high_open"] = timing.highOpen;
    json["grain"] = timing.grain;
    json["clicks"] = timing.clicks;
    json["time_ms"] = timing.timeMs;
    if (timing.ofCase) {
        json["case_start_pct"] = timing.ofCase->startPct;
        json["case_seed"] = seedText(timing.ofCase->seed);
    }
    return json;
}

Json toJson(const CueTag& tag) {
    Json json = kindJson(tag.kind);
    json["anchor_pct"] = tag.anchorPct;
    json["place"] = tag.place;
    json["low_x"] = tag.lowX;
    json["high_x"] = tag.highX;
    json["first_low_x"] = tag.firstLowX;
    json["first_high_x"] = tag.firstHighX;
    json["cue"] = nameOf(tag.sense);
    return json;
}

bool LabNotes::read(const std::string& content) {
    const Json root = Json::parse(content, nullptr, false);
    if (!root.is_object()) return false;
    const auto version = root.find("v");
    const auto timings = root.find("timings");
    // Timings of one case have a list of their own, so that an Engram that
    // does not know of cases takes none of them for the whole level's.
    const auto ofCases = root.find("case_timings");
    // Written only when the player has tagged a click.
    const auto tags = root.find("cue_tags");
    const auto isList = [&](Json::const_iterator list) { return list == root.end() || list->is_array(); };
    if (version == root.end() || !version->is_number_integer() || version->get<std::int64_t>() != kLabNotesVersion
        || timings == root.end() || !timings->is_array() || !isList(ofCases) || !isList(tags)) {
        return false;
    }
    for (const Json& entry : *timings) {
        LabTiming timing;
        if (readTiming(entry, timing)) m_timings.push_back(timing);
    }
    if (ofCases != root.end()) {
        for (const Json& entry : *ofCases) {
            LabTiming timing;
            if (readCaseTiming(entry, timing)) m_timings.push_back(timing);
        }
    }
    if (tags != root.end()) {
        for (const Json& entry : *tags) {
            // The lab finds a timing again, and only the player a tag: a tag
            // left out here would be gone from the file at the next save.
            CueTag tag;
            if (!readCueTag(entry, tag)) return false;
            m_cueTags.push_back(tag);
        }
    }
    return true;
}

LabNotes LabNotes::load(const std::filesystem::path& path) {
    LabNotes notes;
    const Intake intake = takeIn(path, [&](const std::string& content) { return notes.read(content); });
    if (intake != Intake::Whole) notes = {};
    notes.m_movedAside = intake == Intake::MovedAside;
    if (intake != Intake::LeftInPlace) notes.m_path = path;
    return notes;
}

bool LabNotes::add(const LabTiming& timing, double tolerancePct) {
    if (!usable(timing)) return false;
    std::erase_if(m_timings, [&](const LabTiming& old) { return sameClick(old, timing, tolerancePct); });
    m_timings.push_back(timing);
    return true;
}

bool LabNotes::tag(
    double anchorPct, double tolerancePct, std::span<const ClickStat> clicks, std::size_t click, CueSense sense
) {
    if (click >= clicks.size() || click > static_cast<std::size_t>(kMaxPlace)) return false;
    if (!std::isfinite(tolerancePct) || tolerancePct < 0) return false;
    const ClickStat& tagged = clicks[click];
    const ClickOrder order = orderOf(clicks, click);
    const ClickStat& first = clicks[order.first];
    const CueTag tag{
        tagged.kind, anchorPct, order.place, tagged.lowX, tagged.highX, first.lowX, first.highX, sense,
    };
    const bool known = sense == CueSense::Unset || cueSenseFromString(nameOf(sense)) == sense;
    if (!usable(tag) || !known) return false;
    std::erase_if(m_cueTags, [&](const CueTag& old) {
        return sameStart(old.anchorPct, anchorPct, tolerancePct) && isTagOf(old, clicks, click);
    });
    if (sense != CueSense::Unset) m_cueTags.push_back(tag);
    return true;
}

bool LabNotes::save() const {
    if (m_path.empty()) return false;
    Json timings = Json::array();
    Json ofCases = Json::array();
    for (const LabTiming& timing : m_timings) (timing.ofCase ? ofCases : timings).push_back(toJson(timing));
    Json root = Json::object();
    root["v"] = kLabNotesVersion;
    root["timings"] = std::move(timings);
    if (!ofCases.empty()) root["case_timings"] = std::move(ofCases);
    if (!m_cueTags.empty()) {
        Json tags = Json::array();
        for (const CueTag& tag : m_cueTags) tags.push_back(toJson(tag));
        root["cue_tags"] = std::move(tags);
    }
    return replaceFile(m_path, root.dump(2) + '\n');
}

std::vector<LabTiming> timingsOf(
    std::span<const LabTiming> timings, const std::optional<CaseKey>& ofCase, double tolerancePct
) {
    std::vector<LabTiming> own;
    for (const LabTiming& timing : timings) {
        const bool same = ofCase
            ? timing.ofCase && timing.ofCase->seed == ofCase->seed
                && std::abs(timing.ofCase->startPct - ofCase->startPct) <= tolerancePct
            : !timing.ofCase;
        if (same) own.push_back(timing);
    }
    return own;
}

std::vector<LabTiming> sectionTimings(std::span<const LabTiming> timings, double anchorPct, double tolerancePct) {
    std::vector<LabTiming> own(timings.begin(), timings.end());
    for (LabTiming& timing : own) {
        if (timing.place && !sameStart(timing.place->anchorPct, anchorPct, tolerancePct)) timing.place.reset();
    }
    return own;
}

const LabTiming* timingFor(
    std::span<const ClickStat> clicks, std::size_t click, std::span<const LabTiming> timings
) {
    if (click >= clicks.size()) return nullptr;
    const LabTiming* newest = nullptr;
    for (const LabTiming& timing : timings) {
        if (!isTimingOf(timing, clicks, click)) continue;
        if (!newest || timing.timeMs >= newest->timeMs) newest = &timing;
    }
    return newest;
}

std::vector<CueTag> sectionTags(std::span<const CueTag> tags, double anchorPct, double tolerancePct) {
    std::vector<CueTag> own;
    for (const CueTag& tag : tags) {
        if (sameStart(tag.anchorPct, anchorPct, tolerancePct)) own.push_back(tag);
    }
    return own;
}

CueSense cueSenseOf(std::span<const ClickStat> clicks, std::size_t click, std::span<const CueTag> tags) {
    if (click >= clicks.size()) return CueSense::Unset;
    // A new tag is added at the end.
    CueSense sense = CueSense::Unset;
    for (const CueTag& tag : tags) {
        if (isTagOf(tag, clicks, click)) sense = tag.sense;
    }
    return sense;
}

std::vector<Cue> planCues(const ClickAnalysis& clicks, const std::vector<LabTiming>& timings) {
    std::vector<Cue> cues;
    const std::vector<LabTiming> ofCase = timingsOf(timings, clicks.ofCase, clicks.tolerancePct);
    for (const SectionClicks& section : clicks.sections) {
        if (section.state != ClickState::Ready) continue;
        const std::vector<ClickStat>& pattern = section.patterns.front().clicks;
        const std::vector<LabTiming> own = sectionTimings(ofCase, section.fromPct, clicks.tolerancePct);
        for (std::size_t i = 0; i < pattern.size(); ++i) {
            const ClickStat& click = pattern[i];
            if (!click.killer) continue;

            Cue cue{section.section, static_cast<int>(i), click.kind, click.centerX, false};
            if (const LabTiming* timing = timingFor(pattern, i, own)) {
                cue.x = timing->x;
                cue.fromLab = true;
            }
            cues.push_back(cue);
        }
    }
    return cues;
}

namespace {

// The share of attempts a section's cues show on, from 0 to 1.
double cueShare(double passRate, const Config& config) {
    if (!(passRate > config.cueFadeFrom)) return 1;
    if (passRate >= config.cueFadeTo) return 0;
    return (config.cueFadeTo - passRate) / (config.cueFadeTo - config.cueFadeFrom);
}

// Whether cues show on attempt number `attempt`, so that the attempts with
// cues are spread evenly and add up to `share` of them.
bool cueShown(int attempt, double share) {
    if (attempt < 0 || !(share > 0)) return false;
    share = std::min(share, 1.0);
    return std::floor((attempt + 1) * share) > std::floor(attempt * share);
}

// How far ahead of its moment a tick is handed to the mixer. Longer than a
// frame at any frame rate worth playing at. A speed portal on the way there
// moves the tick by the part of this time that is left behind it, so it is
// no longer than it has to be.
constexpr double kTickHorizon = 0.04;

} // namespace

std::vector<Cue> cuesForAttempt(
    const std::vector<Cue>& cues, const Analysis& analysis, const Config& config, int attempt
) {
    std::vector<Cue> shown;
    for (const Cue& cue : cues) {
        if (cue.section < 0 || cue.section >= analysis.sectionCount()) continue;
        const Tally& recent = analysis.sections[static_cast<std::size_t>(cue.section)].rolling;
        if (cueShown(attempt, cueShare(recent.rate(), config))) shown.push_back(cue);
    }
    std::sort(shown.begin(), shown.end(), [](const Cue& a, const Cue& b) { return a.x < b.x; });
    return shown;
}

std::optional<double> tickDelay(double distance, double speed, double offsetSeconds) {
    if (!(distance >= 0) || !(speed > 0)) return std::nullopt;
    const double arrival = distance / speed;
    // A tick moved earlier is handed over that much sooner. One moved later
    // still goes once the player is the horizon away, with the rest as delay.
    if (arrival + std::min(0.0, offsetSeconds) > kTickHorizon) return std::nullopt;
    return std::max(0.0, arrival + offsetSeconds);
}

} // namespace engram
