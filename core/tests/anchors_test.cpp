#include "engram/anchors.hpp"

#include "support.hpp"

#include <doctest/doctest.h>

#include <cstdint>

using namespace engram;
using test::kDay;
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

TEST_CASE("too few imported runs from one place are not an anchor") {
    Aggregate imported;
    imported.startPct = 43;
    imported.endPct = 50;
    imported.pctResolution = 1;
    imported.count = 2;
    LogBuilder builder;
    builder.log.aggregates.push_back(imported);

    CHECK(discoverAnchors(builder.log, config()).size() == 1);
}

TEST_CASE("a start used on one day only is an anchor while it is recent") {
    LogBuilder builder;
    builder.died(40, 45, 5);
    CHECK(discoverAnchors(builder.log, config()).size() == 2);

    builder.at(2 * kDay).died(0, 10);            // two days on: still recent
    CHECK(discoverAnchors(builder.log, config()).size() == 2);

    builder.at(5 * kDay).died(0, 10);            // the player moved on
    CHECK(discoverAnchors(builder.log, config()).size() == 1);
}

TEST_CASE("a start the player came back to on another day stays an anchor") {
    LogBuilder builder;
    builder.died(40, 45, 2).nextDay().died(40, 45, 1);
    builder.at(60 * kDay).died(0, 10);

    const auto anchors = discoverAnchors(builder.log, config());

    REQUIRE(anchors.size() == 2);
    CHECK(anchors[1].pct == doctest::Approx(40));
}

TEST_CASE("starts that only land near each other on different days do not last") {
    // Practice checkpoints: within the tolerance of each other, never in the
    // same place twice.
    LogBuilder builder;
    builder.died(40.0, 45, 3).nextDay().died(40.1, 45, 3).nextDay().died(40.2, 45, 3);
    CHECK(discoverAnchors(builder.log, config()).size() == 2);

    builder.at(30 * kDay).died(0, 10);
    CHECK(discoverAnchors(builder.log, config()).size() == 1);
}

TEST_CASE("practice checkpoints scattered over many days do not pile up as anchors") {
    // Two months of practice: every day a dozen checkpoints in new places,
    // four deaths from each, and a few runs from one start position.
    LogBuilder builder;
    std::uint32_t state = 12345;
    const auto scattered = [&state] {
        state = state * 1664525u + 1013904223u;
        return 1.0 + static_cast<double>(state >> 8) / static_cast<double>(1u << 24) * 97.0;
    };
    for (int day = 0; day < 60; ++day) {
        builder.at(day * kDay);
        builder.died(50, 55, 3);
        for (int checkpoint = 0; checkpoint < 12; ++checkpoint) {
            const double start = scattered();
            builder.died(start, start + 0.5, 4);
        }
    }

    // Only the checkpoints of the last few days are still anchors.
    const auto during = discoverAnchors(builder.log, config());
    CHECK(during.size() <= 2 + 4 * 12);

    builder.at(70 * kDay).died(0, 10);
    const auto after = discoverAnchors(builder.log, config());
    REQUIRE(after.size() == 2);
    CHECK(after[1].pct == doctest::Approx(50));
}

TEST_CASE("a start right before the level end is not an anchor") {
    LogBuilder inside;
    inside.died(99.0, 99.5, 5);
    LogBuilder atTheEnd;
    atTheEnd.died(99.8, 99.9, 5);

    CHECK(discoverAnchors(inside.log, config()).size() == 2);
    CHECK(discoverAnchors(atTheEnd.log, config()).size() == 1);
}

TEST_CASE("support counts the starts that are judged as starting on the anchor") {
    // 40.28 is within the tolerance of both anchors and nearer to the second.
    LogBuilder builder;
    builder.died(40.0, 45, 5).died(40.28, 45, 4).died(40.5, 45, 3);

    const auto anchors = discoverAnchors(builder.log, config());

    REQUIRE(anchors.size() == 3);
    CHECK(anchors[1].support == 5);
    CHECK(anchors[2].support == 7);
    CHECK(snapToAnchor(anchors, 40.28, 0, 0.3) == 2);
}

TEST_CASE("snapping picks the nearest anchor within the tolerance") {
    const std::vector<Anchor> anchors = {{0, 0.0, 0, true}, {40, {}, 5, false}, {40.5, {}, 5, false}};

    CHECK(snapToAnchor(anchors, 40.2, 0, 0.3) == 1);
    CHECK(snapToAnchor(anchors, 40.3, 0, 0.3) == 2);
    CHECK_FALSE(snapToAnchor(anchors, 41.0, 0, 0.3).has_value());
    // A floored percent stands for its whole bucket: 39 may be 39.9.
    CHECK(snapToAnchor(anchors, 39, 1, 0.3) == 1);
    CHECK_FALSE(snapToAnchor(anchors, 38, 1, 0.3).has_value());
}
