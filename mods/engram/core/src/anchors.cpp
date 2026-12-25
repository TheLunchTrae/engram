#include "engram/anchors.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <string_view>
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
    std::int64_t undated = 0;                   // of the weight, imported counts with no date
    std::optional<double> x;
    // Separate occasions the start was used on, as many as the rule needs: a
    // session for a live attempt, a practice day for an imported one, since
    // imported attempts carry no session of their own. The two are not added
    // up: an imported day and a session can be one and the same visit.
    std::vector<std::string_view> sessions;
    std::vector<std::int64_t> importedDays;
    std::optional<std::int64_t> lastDay;        // practice day of the newest dated start

    // A start position or a saved checkpoint outlives a visit; a practice
    // checkpoint placed by hand does not.
    bool returnedTo(std::size_t occasionsNeeded) const {
        return sessions.size() >= occasionsNeeded || importedDays.size() >= occasionsNeeded;
    }
};

struct Cluster {
    double center = 0;
    std::int64_t weight = 0;
    std::optional<double> x;
    bool levelStart = false;
};

// What speaks for keeping a candidate, from the starts that snap to it.
struct Evidence {
    bool returnedTo = false;                    // one exact start, on enough occasions
    bool imported = false;                      // enough imported counts at one start
    std::optional<std::int64_t> lastDay;
};

template <typename T>
void noteOccasion(std::vector<T>& seen, const T& occasion, std::size_t needed) {
    if (seen.size() < needed && std::find(seen.begin(), seen.end(), occasion) == seen.end()) {
        seen.push_back(occasion);
    }
}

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
    const auto occasionsNeeded = static_cast<std::size_t>(std::max(1, config.anchorMinSessions));

    // Spawns from one start position or saved checkpoint repeat exactly, so
    // equal starts are grouped first. That exactness is also what tells a
    // place the player returns to from practice checkpoints that only happen
    // to land near each other.
    std::map<std::pair<double, double>, StartGroup> groups;
    const auto groupFor = [&](double startPct, double resolution) -> StartGroup& {
        const double key = resolution > 0 ? startPct : std::round(startPct * 1e4) / 1e4;
        auto& group = groups[{resolution, key}];
        group.pct = key;
        group.resolution = resolution;
        return group;
    };
    // The practice days that have counted attempts, each once, in order.
    std::vector<std::int64_t> playDays;
    for (const auto& attempt : log.attempts) {
        if (!attempt.counted(config.countFlagged)) continue;
        const std::int64_t day = practiceDay(attempt.timeMs, attempt.tzOffsetMin);
        playDays.push_back(day);

        auto& group = groupFor(attempt.startPct, attempt.pctResolution);
        group.weight += 1;
        if (!group.x) group.x = attempt.startX;
        if (!group.lastDay || day > *group.lastDay) group.lastDay = day;
        if (attempt.imported()) {
            noteOccasion(group.importedDays, day, occasionsNeeded);
        } else {
            noteOccasion(group.sessions, std::string_view(attempt.session), occasionsNeeded);
        }
    }
    std::sort(playDays.begin(), playDays.end());
    playDays.erase(std::unique(playDays.begin(), playDays.end()), playDays.end());
    for (const auto& aggregate : log.aggregates) {
        auto& group = groupFor(aggregate.startPct, aggregate.pctResolution);
        group.weight += aggregate.count;
        group.undated += aggregate.count;
    }

    // The most used start becomes a center and claims every start within the
    // tolerance; then the next most used unclaimed start, and so on. A center
    // sits on a real spawn point and a cluster can never be wider than twice
    // the tolerance, so a trail of one-off practice checkpoints cannot chain
    // distinct anchors together. Exact starts go before bucketed imports so
    // that an imported "43" joins a live anchor at 43.4 instead of standing
    // beside it. Starts the player returned to go before the others, however
    // much those were used: an anchor that stays because of a start position
    // must not sit on the spot of a hand-placed checkpoint that has expired.
    std::vector<const StartGroup*> ordered;
    ordered.reserve(groups.size());
    for (const auto& [key, group] : groups) ordered.push_back(&group);
    std::stable_sort(ordered.begin(), ordered.end(), [&](const StartGroup* a, const StartGroup* b) {
        if (a->resolution != b->resolution) return a->resolution < b->resolution;
        const bool aReturnedTo = a->returnedTo(occasionsNeeded);
        if (aReturnedTo != b->returnedTo(occasionsNeeded)) return aReturnedTo;
        if (a->weight != b->weight) return a->weight > b->weight;
        return a->pct < b->pct;
    });

    std::vector<Cluster> clusters;
    clusters.push_back({0.0, 0, 0.0, true});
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
            clusters.push_back({group->pct + group->resolution / 2, 0, std::nullopt, false});
            nearest = &clusters.back();
        }
        nearest->weight += group->weight;
        if (!nearest->x) nearest->x = group->x;
    }

    // A cluster with enough starts, away from the level end, is a candidate.
    std::vector<Anchor> candidates;
    for (const auto& cluster : clusters) {
        const bool supported = cluster.weight >= config.anchorMinAttempts;
        const bool insideLevel = cluster.center < 100.0 - config.anchorTolerancePct;
        if (cluster.levelStart || (supported && insideLevel)) {
            candidates.push_back({cluster.center, cluster.x, 0, cluster.levelStart});
        }
    }
    std::sort(candidates.begin(), candidates.end(), [](const Anchor& a, const Anchor& b) {
        return a.pct < b.pct;
    });

    // A candidate is judged by the starts that snap to it, which is how
    // attempts are classified: a start keeps alive the anchor it counts for.
    std::vector<Evidence> evidence(candidates.size());
    const auto snapped = [&](const StartGroup& group) -> Evidence* {
        const auto index = snapToAnchor(candidates, group.pct, group.resolution, config.anchorTolerancePct);
        return index ? &evidence[static_cast<std::size_t>(*index)] : nullptr;
    };
    for (const auto& [key, group] : groups) {
        Evidence* found = snapped(group);
        if (!found) continue;
        if (group.returnedTo(occasionsNeeded)) found->returnedTo = true;
        if (group.lastDay && (!found->lastDay || *group.lastDay > *found->lastDay)) found->lastDay = group.lastDay;
    }
    // Imported counts carry no dates at all, so enough of them at one start
    // stand in. A whole-percent count cannot say which place inside its
    // percent it began at: when a candidate within its reach is returned to,
    // that is the place, and the count keeps no other candidate.
    for (const auto& [key, group] : groups) {
        if (group.undated < config.anchorMinAttempts) continue;
        bool explained = false;
        for (std::size_t i = 0; i < candidates.size(); ++i) {
            const double distance = distanceToBucket(candidates[i].pct, group.pct, group.resolution);
            if (distance <= config.anchorTolerancePct && evidence[i].returnedTo) explained = true;
        }
        if (Evidence* found = snapped(group); found && !explained) found->imported = true;
    }

    std::vector<Anchor> anchors;
    for (std::size_t i = 0; i < candidates.size(); ++i) {
        // Fresh: few days of play have followed the last start from here.
        // Days without play do not count, so a break expires nothing.
        const auto& lastDay = evidence[i].lastDay;
        const bool fresh = lastDay
            && playDays.end() - std::upper_bound(playDays.begin(), playDays.end(), *lastDay)
                <= config.anchorFreshDays;
        const bool lasting = evidence[i].returnedTo || evidence[i].imported;
        if (candidates[i].levelStart || lasting || fresh) anchors.push_back(candidates[i]);
    }

    // Counted last: a start whose candidate was dropped may snap to a
    // neighbor that stayed.
    for (const auto& [key, group] : groups) {
        if (const auto index = snapToAnchor(anchors, group.pct, group.resolution, config.anchorTolerancePct)) {
            anchors[static_cast<std::size_t>(*index)].support += group.weight;
        }
    }
    return anchors;
}

} // namespace engram
