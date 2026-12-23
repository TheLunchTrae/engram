#include "engram/text.hpp"

#include "support.hpp"

#include <doctest/doctest.h>

using namespace engram;

namespace {

// Anchors at 0, 40 and 70 percent.
Analysis threeAnchors(const Config& config) {
    test::LogBuilder builder;
    builder.died(0, 10, 3).died(40, 50, 3).died(70.25, 80, 3);
    return analyze(builder.log, config);
}

} // namespace

TEST_CASE("percents drop a zero decimal") {
    CHECK(formatPct(0) == "0%");
    CHECK(formatPct(62.44) == "62.4%");
    CHECK(formatPct(62.96) == "63%");
    CHECK(formatPct(100) == "100%");
    CHECK(formatPct(-0.04) == "0%");
}

TEST_CASE("the headline names the anchor to start from and where to play to") {
    const Config config;
    const Analysis analysis = threeAnchors(config);
    REQUIRE(analysis.anchors.size() == 3);

    Recommendation recommendation;
    recommendation.startAnchor = 2;
    recommendation.startPct = analysis.anchors[2].pct;
    recommendation.endPct = 100;

    CHECK(headline(analysis, recommendation) == "Start at 70.3% (anchor 3 of 3) and play to 100%.");
}

TEST_CASE("the practice label says to move, or to stay when already there") {
    const Config config;
    const Analysis analysis = threeAnchors(config);

    Recommendation recommendation;
    recommendation.startAnchor = 1;
    recommendation.startPct = analysis.anchors[1].pct;

    CHECK(practiceLabel(analysis, recommendation, 70.25, config) == "Engram: go to 40% (anchor 2 of 3)");
    CHECK(practiceLabel(analysis, recommendation, 40.1, config) == "Engram: stay at 40% (anchor 2 of 3)");
    // A spawn that is no anchor yet is not the target either.
    CHECK(practiceLabel(analysis, recommendation, 55, config) == "Engram: go to 40% (anchor 2 of 3)");
}
