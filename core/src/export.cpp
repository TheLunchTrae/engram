#include "engram/export.hpp"

#include "engram/analysis.hpp"
#include "records.hpp"

#include <algorithm>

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
    };
}

std::string build(
    const LevelLog& log, const Config& config, const ExportInfo& info, const std::string_view* session
) {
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

    Json attempts = Json::array();
    for (const auto& attempt : log.attempts) {
        if (session && attempt.session != *session) continue;
        attempts.push_back(toJson(attempt));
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
    // Level names come from the game: replace bytes that are not UTF-8
    // instead of throwing.
    return root.dump(2, ' ', false, Json::error_handler_t::replace);
}

} // namespace

std::string exportLevel(const LevelLog& log, const Config& config, const ExportInfo& info) {
    return build(log, config, info, nullptr);
}

std::string exportSession(
    const LevelLog& log, const Config& config, const ExportInfo& info, std::string_view session
) {
    return build(log, config, info, &session);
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
