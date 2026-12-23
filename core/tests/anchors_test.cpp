#include "engram/anchors.hpp"

#include "support.hpp"

#include <doctest/doctest.h>

using namespace engram;
using test::LogBuilder;

namespace {

Config config(double tolerance = 0.3, int minAttempts = 3) {
    Config result;
    result.anchorTolerancePct = tolerance;
    result.anchorMinAttempts = minAttempts;
    return result;
}

} // namespace

TEST_CASE("the level start is an anchor even with an empty log") {
    const auto anchors = discoverAnchors({}, config());
    REQUIRE(anchors.size() == 1);
    CHECK(anchors[0].levelStart);
    CHECK(anchors[0].pct == 0);
}

TEST_CASE("a start becomes an anchor once enough attempts begin there") {
    LogBuilder twice;
    twice.died(40, 45, 2);
    CHECK(discoverAnchors(twice.log, config()).size() == 1);

    LogBuilder thrice;
    thrice.died(40, 45, 3);
    const auto anchors = discoverAnchors(thrice.log, config());
    REQUIRE(anchors.size() == 2);
    CHECK(anchors[1].pct == doctest::Approx(40));
    CHECK(anchors[1].support == 3);
    CHECK_FALSE(anchors[1].levelStart);
}

TEST_CASE("nearby starts join the most used one, which stays the anchor") {
    LogBuilder builder;
    builder.died(40.0, 45, 10).died(40.2, 45, 2).died(39.9, 45, 1);

    const auto anchors = discoverAnchors(builder.log, config());

    REQUIRE(anchors.size() == 2);
    CHECK(anchors[1].pct == doctest::Approx(40.0));
    CHECK(anchors[1].support == 13);
}

TEST_CASE("starts further apart than the tolerance are separate anchors") {
    LogBuilder builder;
    builder.died(40.0, 45, 5).died(40.5, 45, 5);

    const auto apart = discoverAnchors(builder.log, config(0.3));
    const auto together = discoverAnchors(builder.log, config(0.6));

    CHECK(apart.size() == 3);
    CHECK(together.size() == 2);
}

TEST_CASE("a trail of one-off starts does not chain two anchors into one") {
    LogBuilder builder;
    builder.died(40, 45, 6).died(43, 48, 6);
    for (double start = 40.2; start < 43; start += 0.2) builder.died(start, start + 1);

    const auto anchors = discoverAnchors(builder.log, config(0.3));

    REQUIRE(anchors.size() == 3);
    CHECK(anchors[1].pct == doctest::Approx(40));
    CHECK(anchors[2].pct == doctest::Approx(43));
}

TEST_CASE("a start next to 0% belongs to the level start") {
    LogBuilder builder;
    builder.died(0.1, 5, 4);

    const auto anchors = discoverAnchors(builder.log, config());

    REQUIRE(anchors.size() == 1);
    CHECK(anchors[0].support == 4);
}

TEST_CASE("flagged attempts do not create anchors unless they are counted") {
    LogBuilder builder;
    builder.died(40, 45, 3);
    for (auto& attempt : builder.log.attempts) attempt.noclip = true;

    Config counting = config();
    counting.countFlagged = true;

    CHECK(discoverAnchors(builder.log, config()).size() == 1);
    CHECK(discoverAnchors(builder.log, counting).size() == 2);
}

TEST_CASE("an imported whole-percent start joins a live anchor inside its bucket") {
    Aggregate imported;
    imported.startPct = 43;
    imported.endPct = 50;
    imported.pctResolution = 1;
    imported.count = 10;

    LogBuilder alone;
    alone.log.aggregates.push_back(imported);
    const auto fromImport = discoverAnchors(alone.log, config());
    REQUIRE(fromImport.size() == 2);
    CHECK(fromImport[1].pct == doctest::Approx(43.5));
    CHECK(fromImport[1].support == 10);

    LogBuilder withLive;
    withLive.died(43.4, 50, 3);
    withLive.log.aggregates.push_back(imported);
    const auto merged = discoverAnchors(withLive.log, config());
    REQUIRE(merged.size() == 2);
    CHECK(merged[1].pct == doctest::Approx(43.4));
    CHECK(merged[1].support == 13);
}

TEST_CASE("snapping picks the nearest anchor within the tolerance") {
    const std::vector<Anchor> anchors = {{0, 0.0, 0, true}, {40, {}, 5, false}, {40.5, {}, 5, false}};

    CHECK(snapToAnchor(anchors, 40.2, 0, 0.3) == 1);
    CHECK(snapToAnchor(anchors, 40.3, 0, 0.3) == 2);
    CHECK_FALSE(snapToAnchor(anchors, 41.0, 0, 0.3).has_value());
    CHECK(snapToAnchor(anchors, 40, 1, 0.3) == 1);
}
