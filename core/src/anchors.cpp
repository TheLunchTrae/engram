#include "engram/anchors.hpp"

#include <algorithm>
#include <cmath>
#include <map>

namespace engram {

namespace {

// Distance from a point to the bucket [low, low + width].
double distanceToBucket(double point, double low, double width) {
    if (point < low) return low - point;
    if (point > low + width) return point - (low + width);
    return 0;
}

struct StartGroup {
    double pct = 0;
    double resolution = 0;
    int weight = 0;
    std::optional<double> x;
};

struct Cluster {
    double center = 0;
    int weight = 0;
    std::optional<double> x;
    bool levelStart = false;
};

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
    // Spawns from one start position or checkpoint repeat exactly, so equal
    // starts are grouped first and each group carries its attempt count.
    std::map<std::pair<double, double>, StartGroup> groups;
    const auto add = [&](double startPct, double resolution, int weight, std::optional<double> x) {
        const double key = resolution > 0 ? startPct : std::round(startPct * 1e4) / 1e4;
        auto& group = groups[{resolution, key}];
        group.pct = key;
        group.resolution = resolution;
        group.weight += weight;
        if (!group.x) group.x = x;
    };
    for (const auto& attempt : log.attempts) {
        if (attempt.flagged() && !config.countFlagged) continue;
        add(attempt.startPct, attempt.pctResolution, 1, attempt.startX);
    }
    for (const auto& aggregate : log.aggregates) {
        add(aggregate.startPct, aggregate.pctResolution, aggregate.count, std::nullopt);
    }

    // The most used start becomes a centre and claims every start within the
    // tolerance; then the next most used unclaimed start, and so on. Centres
    // sit on real spawn points and a cluster can never be wider than twice the
    // tolerance, so a trail of one-off practice checkpoints cannot chain
    // distinct anchors together. Exact starts go before bucketed imports so
    // that an imported "43" joins a live anchor at 43.4 instead of standing
    // beside it.
    std::vector<StartGroup> ordered;
    ordered.reserve(groups.size());
    for (const auto& [key, group] : groups) ordered.push_back(group);
    std::stable_sort(ordered.begin(), ordered.end(), [](const StartGroup& a, const StartGroup& b) {
        if (a.resolution != b.resolution) return a.resolution < b.resolution;
        if (a.weight != b.weight) return a.weight > b.weight;
        return a.pct < b.pct;
    });

    std::vector<Cluster> clusters;
    clusters.push_back({0.0, 0, 0.0, true});
    for (const auto& group : ordered) {
        Cluster* nearest = nullptr;
        double nearestDistance = 0;
        for (auto& cluster : clusters) {
            const double distance = distanceToBucket(cluster.center, group.pct, group.resolution);
            if (distance > config.anchorTolerancePct) continue;
            if (!nearest || distance < nearestDistance) {
                nearest = &cluster;
                nearestDistance = distance;
            }
        }
        if (nearest) {
            nearest->weight += group.weight;
            if (!nearest->x) nearest->x = group.x;
        } else {
            clusters.push_back({group.pct + group.resolution / 2, group.weight, group.x, false});
        }
    }

    std::vector<Anchor> anchors;
    for (const auto& cluster : clusters) {
        const bool supported = cluster.weight >= config.anchorMinAttempts;
        const bool insideLevel = cluster.center < 100.0 - config.anchorTolerancePct;
        if (cluster.levelStart || (supported && insideLevel)) {
            anchors.push_back({cluster.center, cluster.x, cluster.weight, cluster.levelStart});
        }
    }
    std::sort(anchors.begin(), anchors.end(), [](const Anchor& a, const Anchor& b) {
        return a.pct < b.pct;
    });
    return anchors;
}

} // namespace engram
