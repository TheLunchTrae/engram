#include "engram/cues.hpp"

#include "engram/file.hpp"

#include "records.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace engram {

namespace {

constexpr int kLabTimingsVersion = 1;

// Two presses of one button are further apart than this at every speed the
// game has, so two timings of one kind this close are for the same click.
constexpr double kSameClickDistance = 10.0;

// A lab timing's baseline is a click of a run that passed, which puts it in
// the click's surviving range once that run is counted. The slack covers
// rounding.
constexpr double kBaselineSlack = 1.0;

bool usable(const LabTiming& timing) {
    return std::isfinite(timing.baselineX) && std::isfinite(timing.x) && std::isfinite(timing.lowX)
        && std::isfinite(timing.highX) && timing.lowX <= timing.highX && timing.clicks >= 1
        && timing.kind.button >= 1 && timing.kind.button <= 3 && timing.kind.player >= 1 && timing.kind.player <= 2;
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

    const auto push = json.find("push");
    std::int64_t button = 0;
    std::int64_t player = 0;
    std::int64_t clicks = 0;
    if (push == json.end() || !push->is_boolean() || !integer("button", button) || !integer("player", player)
        || !integer("clicks", clicks) || !integer("time_ms", out.timeMs) || !number("baseline_x", out.baselineX)
        || !number("x", out.x) || !number("low_x", out.lowX) || !number("high_x", out.highX)) {
        return false;
    }
    if (button < 1 || button > 3 || player < 1 || player > 2 || clicks < 1 || clicks > 1000) return false;
    out.kind = {push->get<bool>(), static_cast<int>(button), static_cast<int>(player)};
    out.clicks = static_cast<int>(clicks);
    return usable(out);
}

} // namespace

Json toJson(const LabTiming& timing) {
    Json json;
    json["push"] = timing.kind.push;
    json["button"] = timing.kind.button;
    json["player"] = timing.kind.player;
    json["baseline_x"] = timing.baselineX;
    json["x"] = timing.x;
    json["low_x"] = timing.lowX;
    json["high_x"] = timing.highX;
    json["clicks"] = timing.clicks;
    json["time_ms"] = timing.timeMs;
    return json;
}

LabTimings LabTimings::load(const std::filesystem::path& path) {
    LabTimings store;
    store.m_path = path;

    const auto content = readFile(path);
    if (!content) return store;
    const Json root = Json::parse(*content, nullptr, false);
    if (!root.is_object()) return store;
    const auto version = root.find("v");
    const auto timings = root.find("timings");
    if (version == root.end() || !version->is_number_integer() || version->get<std::int64_t>() != kLabTimingsVersion
        || timings == root.end() || !timings->is_array()) {
        return store;
    }
    for (const Json& entry : *timings) {
        LabTiming timing;
        if (readTiming(entry, timing)) store.m_timings.push_back(timing);
    }
    return store;
}

bool LabTimings::add(const LabTiming& timing) {
    if (!usable(timing)) return false;
    std::erase_if(m_timings, [&](const LabTiming& old) {
        return old.kind == timing.kind && std::abs(old.baselineX - timing.baselineX) <= kSameClickDistance;
    });
    m_timings.push_back(timing);
    return true;
}

bool LabTimings::save() const {
    if (m_path.empty()) return false;
    Json timings = Json::array();
    for (const LabTiming& timing : m_timings) timings.push_back(toJson(timing));
    Json root = Json::object();
    root["v"] = kLabTimingsVersion;
    root["timings"] = std::move(timings);
    return replaceFile(m_path, root.dump(2) + '\n');
}

std::vector<Cue> planCues(const ClickAnalysis& clicks, const std::vector<LabTiming>& timings) {
    std::vector<Cue> cues;
    for (const SectionClicks& section : clicks.sections) {
        if (section.state != ClickState::Ready) continue;
        for (const ClickStat& click : section.patterns.front().clicks) {
            if (!click.killer) continue;

            Cue cue{section.section, click.kind, click.centreX, false};
            const LabTiming* newest = nullptr;
            for (const LabTiming& timing : timings) {
                if (timing.kind != click.kind || timing.baselineX < click.lowX - kBaselineSlack
                    || timing.baselineX > click.highX + kBaselineSlack) {
                    continue;
                }
                if (!newest || timing.timeMs >= newest->timeMs) newest = &timing;
            }
            if (newest) {
                cue.x = newest->x;
                cue.fromLab = true;
            }
            cues.push_back(cue);
        }
    }
    return cues;
}

double cueShare(double passRate, const Config& config) {
    if (!(passRate > config.cueFadeFrom)) return 1;
    if (passRate >= config.cueFadeTo) return 0;
    return (config.cueFadeTo - passRate) / (config.cueFadeTo - config.cueFadeFrom);
}

bool cueShown(int attempt, double share) {
    if (attempt < 0 || !(share > 0)) return false;
    share = std::min(share, 1.0);
    return std::floor((attempt + 1) * share) > std::floor(attempt * share);
}

} // namespace engram
