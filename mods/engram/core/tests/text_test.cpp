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

TEST_CASE("an input is named by what it does, and by button and player when they are not the first") {
    CHECK(clickName({true, 1, 1}) == "Press");
    CHECK(clickName({false, 1, 1}) == "Release");
    CHECK(clickName({true, 2, 1}) == "Press left");
    CHECK(clickName({false, 3, 1}) == "Release right");
    CHECK(clickName({true, 1, 2}) == "P2 press");
    CHECK(clickName({false, 3, 2}) == "P2 release right");
}

TEST_CASE("an offset reads as a time early or late where the x speed is known") {
    // 300 units a second: 3 units are 10 ms.
    CHECK(formatOffset(3, 300) == "10 ms late");
    CHECK(formatOffset(-1.8, 300) == "6 ms early");
    CHECK(formatOffset(0.1, 300) == "On time");
    CHECK(formatOffset(-1.52, 0) == "1.5 units early");
    CHECK(formatOffset(0.01, 0) == "On time");
    CHECK(formatSpan(7.2, 300) == "24 ms");
    CHECK(formatSpan(7.5, 0) == "7.5 units");
}

TEST_CASE("the totals count the player's own attempts and name the others apart") {
    const Config config;
    test::LogBuilder builder;
    builder.died(0, 10, 3).died(40, 50, 3);
    const Analysis analysis = analyze(builder.log, config);
    REQUIRE(analysis.anchors.size() == 2);

    LevelLog log = builder.log;
    CHECK(totalsLine(analysis, log, config, 0) == "2 anchors    6 attempts");

    // Two of the six were the lab's, one of them flagged, which the lab's
    // are not named for. One of the rest was flagged, and one was imported,
    // as were the four runs of an aggregate.
    log.attempts[0].playback = true;
    log.attempts[0].speedhack = true;
    log.attempts[1].playback = true;
    log.attempts[2].noclip = true;
    log.attempts[3].source = Source::GdNative;
    Aggregate aggregate;
    aggregate.count = 4;
    log.aggregates.push_back(aggregate);

    CHECK(totalsLine(analysis, log, config, 0)
          == "2 anchors    3 attempts    1 flagged (not counted)    5 imported runs    2 lab replays");

    Config counting;
    counting.countFlagged = true;
    log.attempts[1].playback = false;
    CHECK(totalsLine(analysis, log, counting, 2)
          == "2 anchors    4 attempts    1 flagged    5 imported runs    1 lab replay    2 not saved");
}

TEST_CASE("a death breakdown names only what happened") {
    DeathTally deaths;
    deaths.late = 9;
    deaths.early = 2;
    deaths.inRange = 1;

    CHECK(deathBreakdown(deaths) == "9 late, 2 early, 1 in range");
    CHECK(deathBreakdown({}).empty());
}
