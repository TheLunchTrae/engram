#include "engram/cues.hpp"

#include "engram/file.hpp"

#include "records.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace engram {

namespace {

constexpr int kLabNotesVersion = 1;

// Two presses of one button are further apart than this at every speed the
// game has, so two timings of one kind this close are for the same click.
constexpr double kSameClickDistance = 10.0;

// A lab timing's baseline is a click of a run that passed, which puts it in
// the click's surviving range once that run is counted. The slack covers
// rounding.
constexpr double kBaselineSlack = 1.0;

// More clicks than any sweep moves together.
constexpr int kMaxTimingClicks = 1000;

bool usable(const ClickKind& kind) {
    return kind.button >= 1 && kind.button <= 3 && kind.player >= 1 && kind.player <= 2;
}

bool usable(const LabTiming& timing) {
    return std::isfinite(timing.baselineX) && std::isfinite(timing.x) && std::isfinite(timing.lowX)
        && std::isfinite(timing.highX) && timing.lowX <= timing.highX && timing.grain > 0
        && timing.grain <= 1 && timing.clicks >= 1 && timing.clicks <= kMaxTimingClicks
        && usable(timing.kind);
}

// More clicks than a section's pattern has.
constexpr int kMaxPlace = 100'000;

bool usable(const CueTag& tag) {
    return std::isfinite(tag.lowX) && std::isfinite(tag.highX) && tag.lowX <= tag.highX
        && std::isfinite(tag.firstLowX) && std::isfinite(tag.firstHighX) && tag.firstLowX <= tag.firstHighX
        && tag.anchorPct >= 0 && tag.anchorPct <= 100 && usable(tag.kind);
}

// Whether the tag belongs to the section that starts at `anchorPct`.
bool startsAt(const CueTag& tag, double anchorPct, double tolerancePct) {
    return std::abs(tag.anchorPct - anchorPct) <= tolerancePct;
}

// Whether the tag, one of its section's, is for click number `click` of a
// pattern's `clicks`: at the tag's place, of its kind, with a surviving
// range that meets the tag's, in a pattern whose first click is where the
// tag's pattern began. Those are the terms on which two patterns have a
// click in common.
bool isTagOf(const CueTag& tag, std::span<const ClickStat> clicks, std::size_t click) {
    const ClickStat& tagged = clicks[click];
    const ClickStat& first = clicks.front();
    return static_cast<std::size_t>(tag.place) == click && tag.kind == tagged.kind && tag.lowX <= tagged.highX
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

    std::int64_t clicks = 0;
    if (!readKind(json, out.kind) || !integer("clicks", clicks) || !integer("time_ms", out.timeMs)
        || !number("baseline_x", out.baselineX) || !number("x", out.x) || !number("low_x", out.lowX)
        || !number("high_x", out.highX) || !number("grain", out.grain)) {
        return false;
    }
    // In range before it is narrowed; `usable` holds the rules.
    if (clicks < 1 || clicks > kMaxTimingClicks) return false;
    out.clicks = static_cast<int>(clicks);
    return usable(out);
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
    json["baseline_x"] = timing.baselineX;
    json["x"] = timing.x;
    json["low_x"] = timing.lowX;
    json["high_x"] = timing.highX;
    json["grain"] = timing.grain;
    json["clicks"] = timing.clicks;
    json["time_ms"] = timing.timeMs;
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

LabNotes LabNotes::load(const std::filesystem::path& path) {
    LabNotes store;
    store.m_path = path;

    const auto content = readFile(path);
    if (!content) return store;
    const Json root = Json::parse(*content, nullptr, false);
    if (!root.is_object()) return store;
    const auto version = root.find("v");
    const auto timings = root.find("timings");
    if (version == root.end() || !version->is_number_integer() || version->get<std::int64_t>() != kLabNotesVersion
        || timings == root.end() || !timings->is_array()) {
        return store;
    }
    for (const Json& entry : *timings) {
        LabTiming timing;
        if (readTiming(entry, timing)) store.m_timings.push_back(timing);
    }
    // Written only when the player has tagged a click.
    const auto tags = root.find("cue_tags");
    if (tags != root.end() && tags->is_array()) {
        for (const Json& entry : *tags) {
            CueTag tag;
            if (readCueTag(entry, tag)) store.m_cueTags.push_back(tag);
        }
    }
    return store;
}

bool LabNotes::add(const LabTiming& timing) {
    if (!usable(timing)) return false;
    std::erase_if(m_timings, [&](const LabTiming& old) {
        return old.kind == timing.kind && std::abs(old.baselineX - timing.baselineX) <= kSameClickDistance;
    });
    m_timings.push_back(timing);
    return true;
}

bool LabNotes::tag(
    double anchorPct, double tolerancePct, std::span<const ClickStat> clicks, std::size_t click, CueSense sense
) {
    if (click >= clicks.size() || click > static_cast<std::size_t>(kMaxPlace)) return false;
    if (!std::isfinite(tolerancePct) || tolerancePct < 0) return false;
    const ClickStat& tagged = clicks[click];
    const ClickStat& first = clicks.front();
    const CueTag tag{
        tagged.kind, anchorPct, static_cast<int>(click), tagged.lowX, tagged.highX, first.lowX, first.highX, sense,
    };
    const bool known = sense == CueSense::Unset || cueSenseFromString(nameOf(sense)) == sense;
    if (!usable(tag) || !known) return false;
    std::erase_if(m_cueTags, [&](const CueTag& old) {
        return startsAt(old, anchorPct, tolerancePct) && isTagOf(old, clicks, click);
    });
    if (sense != CueSense::Unset) m_cueTags.push_back(tag);
    return true;
}

bool LabNotes::save() const {
    if (m_path.empty()) return false;
    Json timings = Json::array();
    for (const LabTiming& timing : m_timings) timings.push_back(toJson(timing));
    Json root = Json::object();
    root["v"] = kLabNotesVersion;
    root["timings"] = std::move(timings);
    if (!m_cueTags.empty()) {
        Json tags = Json::array();
        for (const CueTag& tag : m_cueTags) tags.push_back(toJson(tag));
        root["cue_tags"] = std::move(tags);
    }
    return replaceFile(m_path, root.dump(2) + '\n');
}

const LabTiming* timingFor(const ClickStat& click, std::span<const LabTiming> timings) {
    const LabTiming* newest = nullptr;
    for (const LabTiming& timing : timings) {
        if (timing.kind != click.kind || timing.baselineX < click.lowX - kBaselineSlack
            || timing.baselineX > click.highX + kBaselineSlack) {
            continue;
        }
        if (!newest || timing.timeMs >= newest->timeMs) newest = &timing;
    }
    return newest;
}

std::vector<CueTag> sectionTags(std::span<const CueTag> tags, double anchorPct, double tolerancePct) {
    std::vector<CueTag> own;
    for (const CueTag& tag : tags) {
        if (startsAt(tag, anchorPct, tolerancePct)) own.push_back(tag);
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
    for (const SectionClicks& section : clicks.sections) {
        if (section.state != ClickState::Ready) continue;
        const std::vector<ClickStat>& pattern = section.patterns.front().clicks;
        for (std::size_t i = 0; i < pattern.size(); ++i) {
            const ClickStat& click = pattern[i];
            if (!click.killer) continue;

            Cue cue{section.section, static_cast<int>(i), click.kind, click.centerX, false};
            if (const LabTiming* timing = timingFor(click, timings)) {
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
// frame at any frame rate worth playing at, and short enough that the speed
// measured now still holds.
constexpr double kTickHorizon = 0.1;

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
