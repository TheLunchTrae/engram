#include "engram/text.hpp"

#include <cmath>
#include <cstdio>
#include <string>
#include <utility>

namespace engram {

namespace {

std::string anchorName(const Analysis& analysis, const Recommendation& recommendation) {
    char buffer[64];
    std::snprintf(
        buffer, sizeof(buffer), "anchor %d of %d", recommendation.startAnchor + 1,
        static_cast<int>(analysis.anchors.size())
    );
    return buffer;
}

} // namespace

std::string formatPct(double pct) {
    double rounded = std::round(pct * 10.0) / 10.0;
    if (rounded == 0) rounded = 0;      // no "-0%" for a small negative value
    char buffer[32];
    if (rounded == std::floor(rounded)) {
        std::snprintf(buffer, sizeof(buffer), "%.0f%%", rounded);
    } else {
        std::snprintf(buffer, sizeof(buffer), "%.1f%%", rounded);
    }
    return buffer;
}

std::string_view masteryLabel(Mastery mastery) {
    switch (mastery) {
        case Mastery::New: return "New";
        case Mastery::Acquiring: return "Acquiring";
        case Mastery::Review: return "Review";
        case Mastery::Maintenance: return "Maintenance";
    }
    return "New";
}

std::string headline(const Analysis& analysis, const Recommendation& recommendation) {
    return "Start at " + formatPct(recommendation.startPct) + " (" + anchorName(analysis, recommendation)
        + ") and play to " + formatPct(recommendation.endPct) + ".";
}

std::string practiceLabel(
    const Analysis& analysis, const Recommendation& recommendation, double spawnPct, const Config& config
) {
    const auto here = snapToAnchor(analysis.anchors, spawnPct, 0, config.anchorTolerancePct);
    const bool onTarget = here && *here == recommendation.startAnchor;
    return std::string(onTarget ? "Engram: stay at " : "Engram: go to ") + formatPct(recommendation.startPct)
        + " (" + anchorName(analysis, recommendation) + ")";
}

std::string clickName(const ClickKind& kind) {
    std::string name = kind.push ? "press" : "release";
    if (kind.button == 2) name += " left";
    if (kind.button == 3) name += " right";
    if (kind.player == 2) return "P2 " + name;
    name[0] = kind.push ? 'P' : 'R';
    return name;
}

std::string formatSpan(double distance, double speed) {
    char buffer[48];
    if (const auto ms = toMs(std::abs(distance), speed)) {
        std::snprintf(buffer, sizeof(buffer), "%.0f ms", *ms);
    } else {
        std::snprintf(buffer, sizeof(buffer), "%.1f units", std::abs(distance));
    }
    return buffer;
}

std::string formatOffset(double distance, double speed) {
    // Half a millisecond where the speed is known, a twentieth of a unit
    // where it is not: what the text would round to nothing.
    const auto ms = toMs(distance, speed);
    if (ms ? std::abs(*ms) < 0.5 : std::abs(distance) < 0.05) return "On time";
    return formatSpan(distance, speed) + (distance < 0 ? " early" : " late");
}

std::string deathBreakdown(const DeathTally& deaths) {
    const std::pair<int, const char*> parts[] = {
        {deaths.late, "late"},
        {deaths.early, "early"},
        {deaths.missing, "missing"},
        {deaths.extra, "extra"},
        {deaths.inRange, "in range"},
    };
    std::string text;
    for (const auto& [count, name] : parts) {
        if (count <= 0) continue;
        if (!text.empty()) text += ", ";
        text += std::to_string(count) + " " + name;
    }
    return text;
}

std::string totalsLine(const Analysis& analysis, const LevelLog& log, const Config& config, int lost) {
    int live = 0;
    int flagged = 0;
    int replays = 0;
    std::int64_t imported = 0;
    for (const Attempt& attempt : log.attempts) {
        if (attempt.imported()) {
            ++imported;
        } else if (attempt.playback) {
            ++replays;
        } else {
            ++live;
            if (attempt.flagged()) ++flagged;
        }
    }
    for (const Aggregate& aggregate : log.aggregates) imported += aggregate.count;

    const auto counted = [](std::int64_t count, const char* one, const char* many) {
        return std::to_string(count) + " " + (count == 1 ? one : many);
    };
    const std::string gap = "    ";
    std::string text = counted(static_cast<std::int64_t>(analysis.anchors.size()), "anchor", "anchors") + gap
        + counted(live, "attempt", "attempts");
    if (flagged > 0) text += gap + std::to_string(flagged) + " flagged" + (config.countFlagged ? "" : " (not counted)");
    if (imported > 0) text += gap + counted(imported, "imported run", "imported runs");
    if (replays > 0) text += gap + counted(replays, "lab replay", "lab replays");
    if (lost > 0) text += gap + std::to_string(lost) + " not saved";
    return text;
}

} // namespace engram
