#include "engram/export.hpp"

#include "engram/analysis.hpp"
#include "engram/patterns.hpp"
#include "records.hpp"

#include <algorithm>
#include <optional>
#include <string_view>
#include <unordered_set>

namespace engram {

namespace {

Json tally(const Tally& value) {
    return Json{{"passes", value.passes}, {"total", value.total}};
}

Json span(const SpanStats& stats) {
    Json json;
    json["first_section"] = stats.first;
    json["last_section"] = stats.last;
    json["from_pct"] = stats.fromPct;
    json["to_pct"] = stats.toPct;
    json["mastery"] = nameOf(stats.mastery);
    json["all"] = tally(stats.all);
    json["started"] = tally(stats.started);
    json["ran_in"] = tally(stats.ranIn);
    json["rolling"] = tally(stats.rolling);
    json["cold"] = tally(stats.cold);
    json["recent_cold"] = tally(stats.recentCold);
    json["recent_cold_days"] = tally(stats.recentColdDays);
    json["cold_days_met"] = stats.coldDaysMet;
    json["days_practiced"] = stats.daysPracticed;
    json["attempts_to_criterion"] =
        stats.attemptsToCriterion ? Json(*stats.attemptsToCriterion) : Json(nullptr);
    json["last_practiced_ms"] = stats.lastPracticedMs ? Json(*stats.lastPracticedMs) : Json(nullptr);
    json["imported"] = tally(stats.imported);
    return json;
}

Json thresholds(const Config& config) {
    return Json{
        {"anchor_tolerance_pct", config.anchorTolerancePct},
        {"anchor_min_attempts", config.anchorMinAttempts},
        {"anchor_min_sessions", config.anchorMinSessions},
        {"anchor_fresh_days", config.anchorFreshDays},
        {"count_flagged", config.countFlagged},
        {"acquire_passes", config.acquirePasses},
        {"acquire_window", config.acquireWindow},
        {"cold_attempts_per_day", config.coldAttemptsPerDay},
        {"cold_passes_per_day", config.coldPassesPerDay},
        {"cold_days", config.coldDays},
        {"warm_passes", config.warmPasses},
        {"warm_window", config.warmWindow},
        {"stable_passes", config.stablePasses},
        {"stable_window", config.stableWindow},
        {"window_passes", config.windowPasses},
        {"weight_cold", config.weightCold},
        {"weight_recency", config.weightRecency},
        {"weight_end", config.weightEnd},
        {"recency_half_life_days", config.recencyHalfLifeDays},
        {"interleave_run", config.interleaveRun},
        {"click_min_passes", config.clickMinPasses},
        {"click_pattern_min_passes", config.clickPatternMinPasses},
        {"killer_share", config.killerShare},
        {"killer_min_deaths", config.killerMinDeaths},
        {"killer_window", config.killerWindow},
        {"chain_min_deaths", config.chainMinDeaths},
        {"cue_fade_from", config.cueFadeFrom},
        {"cue_fade_to", config.cueFadeTo},
    };
}

Json kindFields(const ClickKind& kind) {
    return Json{{"push", kind.push}, {"button", kind.button}, {"player", kind.player}};
}

Json orNull(const std::optional<double>& value) {
    return value ? Json(*value) : Json(nullptr);
}

Json deathTally(const DeathTally& deaths) {
    return Json{
        {"total", deaths.total()},
        {"early", deaths.early},
        {"late", deaths.late},
        {"missing", deaths.missing},
        {"extra", deaths.extra},
        {"in_range", deaths.inRange},
    };
}

Json clickStat(const ClickStat& stat, std::size_t index) {
    Json json = kindFields(stat.kind);
    json["index"] = index;
    json["pct"] = stat.pct;
    json["song_ms"] = stat.songMs;
    json["speed"] = stat.speed;
    json["low_x"] = stat.lowX;
    json["high_x"] = stat.highX;
    json["centre_x"] = stat.centerX;
    json["typical_x"] = stat.typicalX;
    json["spread_x"] = stat.spreadX;
    json["bias_x"] = stat.biasX();
    // The same distances as times, where the x speed at the click is known.
    json["window_ms"] = orNull(toMs(stat.highX - stat.lowX, stat.speed));
    json["spread_ms"] = orNull(toMs(stat.spreadX, stat.speed));
    json["bias_ms"] = orNull(toMs(stat.biasX(), stat.speed));
    json["samples"] = stat.samples;
    json["deaths"] = deathTally(stat.deaths);
    json["latest_deaths"] = deathTally(stat.latestDeaths);
    json["death_share"] = stat.deathShare;
    json["killer"] = stat.killer;
    return json;
}

Json clickPattern(const ClickPattern& pattern) {
    Json json;
    json["passes"] = pattern.passes;
    json["deaths"] = pattern.deaths;
    json["shared_deaths"] = pattern.sharedDeaths;

    Json clicks = Json::array();
    for (std::size_t i = 0; i < pattern.clicks.size(); ++i) clicks.push_back(clickStat(pattern.clicks[i], i));
    json["clicks"] = std::move(clicks);

    Json links = Json::array();
    for (std::size_t i = 0; i < pattern.links.size(); ++i) {
        const ClickLink& link = pattern.links[i];
        links.push_back(Json{
            {"first", i},
            {"second", i + 1},
            {"low_gap", link.lowGap},
            {"high_gap", link.highGap},
            {"correlation", link.correlation},
            {"spread_gap", link.spreadGap},
            {"gap_samples", link.gapSamples},
            {"in_range_deaths", link.inRangeDeaths},
            {"off_gap_deaths", link.offGapDeaths},
            {"dependent", link.dependent},
        });
    }
    json["links"] = std::move(links);

    Json chains = Json::array();
    for (const ClickChain& chain : pattern.chains) chains.push_back(Json{{"first", chain.first}, {"last", chain.last}});
    json["chains"] = std::move(chains);
    return json;
}

Json clickSection(const SectionClicks& section) {
    Json json;
    json["section"] = section.section;
    json["from_pct"] = section.fromPct;
    json["to_pct"] = section.toPct;
    json["state"] = nameOf(section.state);
    json["passes"] = section.passes;
    json["deaths"] = section.deaths;
    json["unattributed_deaths"] = section.unattributed;
    json["other_passes"] = section.otherPasses;
    Json patterns = Json::array();
    for (const ClickPattern& pattern : section.patterns) patterns.push_back(clickPattern(pattern));
    json["patterns"] = std::move(patterns);
    return json;
}

Json clickTrack(const ClickTrack& track) {
    Json clicks = Json::array();
    for (const Click& click : track.clicks) {
        Json json = kindFields(click.kind);
        json["step"] = click.step;
        json["time_ms"] = orNull(click.timeMs);
        json["x"] = click.x;
        json["y"] = click.y;
        json["pct"] = click.pct;
        json["song_ms"] = click.songMs;
        json["speed"] = click.speed;
        clicks.push_back(std::move(json));
    }
    return Json{{"attempt", track.attempt}, {"truncated", track.truncated}, {"clicks", std::move(clicks)}};
}

// Level names come from the game: bytes that are not UTF-8 are replaced
// instead of throwing.
std::string dumped(const Json& json, int indent) {
    return json.dump(indent, ' ', false, Json::error_handler_t::replace);
}

std::string build(
    const LevelRecords& records, const Config& config, const ExportInfo& info, const std::string_view* session
) {
    const LevelLog& log = records.log;
    const Analysis analysis = session ? analyzeSession(log, config, *session) : analyze(log, config);

    Json root;
    root["schema"] = "engram.export";
    root["schema_version"] = kExportSchemaVersion;
    root["kind"] = session ? "session" : "level";
    root["generated_at_ms"] = info.generatedAtMs;
    root["mod_version"] = info.modVersion;
    root["level"] = Json{{"id", info.levelId}, {"key", info.levelKey}, {"name", info.levelName}};
    if (session) root["session"] = *session;
    root["config"] = thresholds(config);

    Json anchors = Json::array();
    for (std::size_t i = 0; i < analysis.anchors.size(); ++i) {
        const Anchor& anchor = analysis.anchors[i];
        anchors.push_back(Json{
            {"index", i},
            {"pct", anchor.pct},
            {"x", anchor.x ? Json(*anchor.x) : Json(nullptr)},
            {"support", anchor.support},
            {"level_start", anchor.levelStart},
        });
    }
    root["anchors"] = std::move(anchors);

    Json sections = Json::array();
    for (const auto& section : analysis.sections) sections.push_back(span(section));
    root["sections"] = std::move(sections);

    // Every stretch of two or more sections that an attempt has a result for.
    Json ranges = Json::array();
    const int count = analysis.sectionCount();
    for (int first = 0; first < count; ++first) {
        for (int last = first + 1; last < count; ++last) {
            const SpanStats stats = rangeStats(analysis, first, last, config);
            if (stats.all.total == 0 && stats.imported.total == 0) continue;
            ranges.push_back(span(stats));
        }
    }
    root["ranges"] = std::move(ranges);

    if (!session) {
        const Recommendation next = recommend(analysis, info.schedulerMode, config, info.generatedAtMs);
        root["recommendation"] = Json{
            {"mode", nameOf(next.mode)},
            {"start_anchor", next.startAnchor},
            {"end_boundary", next.endBoundary},
            {"start_pct", next.startPct},
            {"end_pct", next.endPct},
            {"complete", next.complete},
            {"reason", next.reason},
        };
    }

    if (!session) {
        const ClickAnalysis clicks = analyzeClicks(log, records.clicks, analysis, config);
        Json clickSections = Json::array();
        for (const SectionClicks& section : clicks.sections) clickSections.push_back(clickSection(section));
        root["click_sections"] = std::move(clickSections);

        Json ranked = Json::array();
        for (const ClickRef& ref : clicks.ranked) {
            ranked.push_back(Json{
                {"section", ref.section},
                {"pattern", ref.pattern},
                {"click", ref.click},
                {"deaths", clicks.at(ref).latestDeaths.total()},
                {"killer", clicks.at(ref).killer},
            });
        }
        root["ranked_clicks"] = std::move(ranked);

        Json cues = Json::array();
        for (const Cue& cue : planCues(clicks, records.labTimings)) {
            Json json = kindFields(cue.kind);
            json["section"] = cue.section;
            json["x"] = cue.x;
            json["from_lab"] = cue.fromLab;
            cues.push_back(std::move(json));
        }
        root["cues"] = std::move(cues);

        Json timings = Json::array();
        for (const LabTiming& timing : records.labTimings) timings.push_back(toJson(timing));
        root["lab_timings"] = std::move(timings);

        Json tags = Json::array();
        for (const CueTag& tag : records.cueTags) tags.push_back(toJson(tag));
        root["cue_tags"] = std::move(tags);

        Json cases = Json::array();
        for (const SavedCase& saved : records.savedCases) cases.push_back(toJson(saved));
        root["saved_cases"] = std::move(cases);
    }

    Json attempts = Json::array();
    std::unordered_set<std::string_view> exported;
    for (const auto& attempt : log.attempts) {
        if (session && attempt.session != *session) continue;
        attempts.push_back(toJson(attempt));
        if (!attempt.id.empty()) exported.insert(attempt.id);
    }
    root["attempts"] = std::move(attempts);

    if (!session) {
        Json aggregates = Json::array();
        for (const auto& aggregate : log.aggregates) aggregates.push_back(toJson(aggregate));
        root["aggregates"] = std::move(aggregates);

        Json imports = Json::array();
        for (const auto& marker : log.imports) imports.push_back(toJson(marker));
        root["imports"] = std::move(imports);
    }
    std::string text = dumped(root, 2);

    // The click tracks are nearly all of a long export. They go in as the
    // last member, each on a line of its own, one document at a time: with
    // the rest they would take several times the space, in the file and in
    // memory.
    text.erase(text.rfind("\n}"));
    text += ",\n  \"click_tracks\": [";
    const char* separator = "\n    ";
    for (const ClickTrack& track : records.clicks.tracks) {
        if (!exported.contains(track.attempt)) continue;
        text += separator;
        text += dumped(clickTrack(track), -1);
        separator = ",\n    ";
    }
    text += "\n  ]\n}";
    return text;
}

} // namespace

std::string exportLevel(const LevelRecords& records, const Config& config, const ExportInfo& info) {
    return build(records, config, info, nullptr);
}

std::string exportSession(
    const LevelRecords& records, const Config& config, const ExportInfo& info, std::string_view session
) {
    return build(records, config, info, &session);
}

std::string sessionExportName(std::string_view session, std::string_view fallback) {
    const auto plain = [](char c) {
        return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '-';
    };
    const bool safe = !session.empty() && session.size() <= 64
        && std::all_of(session.begin(), session.end(), plain);
    return "session-" + std::string(safe ? session : fallback) + ".json";
}

} // namespace engram
