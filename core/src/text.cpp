#include "engram/text.hpp"

#include <cmath>
#include <cstdio>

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

} // namespace engram
