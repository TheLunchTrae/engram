#include "engram/anchors.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <utility>

namespace engram {

namespace {

// Distance from a point to the bucket [low, low + width].
double distanceToBucket(double point, double low, double width) {
    if (point < low) return low - point;
    if (point > low + width) return point - (low + width);
    return 0;
}

// Every attempt that started at one exact position.
struct StartGroup {
    double pct = 0;
    double resolution = 0;
    std::int64_t weight = 0;
    std::int64_t undated = 0;           // of the weight, imported counts with no date
    std::optional<double> x;
    std::vector<std::int64_t> days;     // separate local days, as many as the rule needs
    std::optional<std::int64_t> lastMs; // newest dated start
};

struct Cluster {
    double center = 0;
    std::int64_t weight = 0;
    std::optional<double> x;
    bool levelStart = false;
    bool lasting = false;               // one exact start in it came back on enough days
    std::optional<std::int64_t> lastMs;
};

constexpr double kDayMs = 86'400'000.0;

} // namespace

std::optional<int> snapToAnchor(
    const std::vector<Anchor>& anchors, double startPct, double resolution, double tolerancePct
) {
    std::optional<int> best;
    double bestDistance = 0;
    for (std::size_t i = 0; i < anchors.size(); ++i) {
        const double distance = distanceToBucket(anchors[i].pct, startPct, resolution);
        if (distance > tolerancePct) continue;
        if (!best || distance < bestDistance) {
            best = static_cast<int>(i);
            bestDistance = distance;
        }
    }
    return best;
}

std::vector<Anchor> discoverAnchors(const LevelLog& log, const Config& config) {
    const auto daysNeeded = static_cast<std::size_t>(std::max(1, config.anchorMinDays));

    // Spawns from one start position or saved checkpoint repeat exactly, so
    // equal starts are grouped first. That exactness is also what tells a
    // place the player returns to from practice checkpoints that only happen
    // to land near each other on different days.
    std::map<std::pair<double, double>, StartGroup> groups;
    const auto groupFor = [&](double startPct, double resolution) -> StartGroup& {
        const double key = resolution > 0 ? startPct : std::round(startPct * 1e4) / 1e4;
        auto& group = groups[{resolution, key}];
        group.pct = key;
        group.resolution = resolution;
        return group;
    };
    std::optional<std::int64_t> newestMs;
    for (const auto& attempt : log.attempts) {
        if (!newestMs || attempt.timeMs > *newestMs) newestMs = attempt.timeMs;
        if (attempt.flagged() && !config.countFlagged) continue;
        auto& group = groupFor(attempt.startPct, attempt.pctResolution);
        group.weight += 1;
        if (!group.x) group.x = attempt.startX;
        if (!group.lastMs || attempt.timeMs > *group.lastMs) group.lastMs = attempt.timeMs;
        const std::int64_t day = localDay(attempt.timeMs, attempt.tzOffsetMin);
        if (group.days.size() < daysNeeded
            && std::find(group.days.begin(), group.days.end(), day) == group.days.end()) {
            group.days.push_back(day);
        }
    }
    for (const auto& aggregate : log.aggregates) {
        auto& group = groupFor(aggregate.startPct, aggregate.pctResolution);
        group.weight += aggregate.count;
        group.undated += aggregate.count;
    }

    // The most used start becomes a centre and claims every start within the
    // tolerance; then the next most used unclaimed start, and so on. A centre
    // sits on a real spawn point and a cluster can never be wider than twice
    // the tolerance, so a trail of one-off practice checkpoints cannot chain
    // distinct anchors together. Exact starts go before bucketed imports so
    // that an imported "43" joins a live anchor at 43.4 instead of standing
    // beside it.
    std::vector<const StartGroup*> ordered;
    ordered.reserve(groups.size());
    for (const auto& [key, group] : groups) ordered.push_back(&group);
    std::stable_sort(ordered.begin(), ordered.end(), [](const StartGroup* a, const StartGroup* b) {
        if (a->resolution != b->resolution) return a->resolution < b->resolution;
        if (a->weight != b->weight) return a->weight > b->weight;
        return a->pct < b->pct;
    });

    std::vector<Cluster> clusters;
    clusters.push_back({0.0, 0, 0.0, true, true, std::nullopt});
    for (const StartGroup* group : ordered) {
        Cluster* nearest = nullptr;
        double nearestDistance = 0;
        for (auto& cluster : clusters) {
            const double distance = distanceToBucket(cluster.center, group->pct, group->resolution);
            if (distance > config.anchorTolerancePct) continue;
            if (!nearest || distance < nearestDistance) {
                nearest = &cluster;
                nearestDistance = distance;
            }
        }
        if (!nearest) {
            clusters.push_back({group->pct + group->resolution / 2, 0, std::nullopt, false, false, std::nullopt});
            nearest = &clusters.back();
        }
        nearest->weight += group->weight;
        if (!nearest->x) nearest->x = group->x;
        if (group->lastMs && (!nearest->lastMs || *group->lastMs > *nearest->lastMs)) {
            nearest->lastMs = group->lastMs;
        }
        // Imported counts carry no dates. They come from start positions the
        // player kept returning to, so enough of them stand for the days.
        if (group->days.size() >= daysNeeded || group->undated >= config.anchorMinAttempts) {
            nearest->lasting = true;
        }
    }

    std::vector<Anchor> anchors;
    for (const auto& cluster : clusters) {
        const bool supported = cluster.weight >= config.anchorMinAttempts;
        const bool insideLevel = cluster.center < 100.0 - config.anchorTolerancePct;
        const bool fresh = cluster.lastMs && newestMs
            && static_cast<double>(*newestMs - *cluster.lastMs) <= config.anchorFreshDays * kDayMs;
        if (cluster.levelStart || (supported && insideLevel && (cluster.lasting || fresh))) {
            anchors.push_back({cluster.center, cluster.x, 0, cluster.levelStart});
        }
    }
    std::sort(anchors.begin(), anchors.end(), [](const Anchor& a, const Anchor& b) {
        return a.pct < b.pct;
    });

    // Support is counted the way attempts are classified, so the two agree
    // where a start lies within the tolerance of two anchors.
    for (const auto& [key, group] : groups) {
        if (const auto index = snapToAnchor(anchors, group.pct, group.resolution, config.anchorTolerancePct)) {
            anchors[static_cast<std::size_t>(*index)].support += group.weight;
        }
    }
    return anchors;
}

} // namespace engram
