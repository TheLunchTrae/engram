#include "engram/anchors.hpp"

#include "support.hpp"

#include <doctest/doctest.h>

#include <cstdint>
#include <string>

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

// One run from the level start on each of `days` later days: play that uses
// none of the anchors under test.
void playOn(LogBuilder& builder, int firstDay, int days) {
    for (int day = firstDay; day < firstDay + days; ++day) builder.at(day * kDay).died(0, 10);
}

Attempt imported(double start, std::int64_t timeMs, int tzOffsetMin = 0) {
    Attempt attempt = test::run(start, start + 5, Outcome::Died, timeMs);
    attempt.session = "imported";
    attempt.source = Source::DeathTracker;
    attempt.tzOffsetMin = tzOffsetMin;
    return attempt;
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

TEST_CASE("a start used in one session is an anchor until enough days of play have followed") {
    LogBuilder builder;
    builder.died(40, 45, 5);
    CHECK(discoverAnchors(builder.log, config()).size() == 2);

    // A week away changes nothing; three days of play elsewhere do not either.
    playOn(builder, 7, 3);
    CHECK(discoverAnchors(builder.log, config()).size() == 2);

    playOn(builder, 10, 1);                     // the fourth: the player moved on
    CHECK(discoverAnchors(builder.log, config()).size() == 1);
}

TEST_CASE("a start used in two sessions stays an anchor, whatever the date") {
    // A session that runs past midnight is still one visit: a practice
    // checkpoint placed by hand cannot outlive it. The cases differ only in
    // whether the last start belongs to a second session.
    for (const bool secondSession : {false, true}) {
        CAPTURE(secondSession);
        LogBuilder builder(kDay - 10 * test::kMinute);
        builder.died(40, 45, 2);
        if (secondSession) builder.session("s2");
        builder.at(kDay + 5 * test::kMinute).died(40, 45, 1);
        playOn(builder, 30, 4);

        const auto anchors = discoverAnchors(builder.log, config());

        CHECK(anchors.size() == (secondSession ? 2u : 1u));
    }
}

TEST_CASE("starts that only land near each other in different sessions do not last") {
    // Practice checkpoints: within the tolerance of each other, never in the
    // same place twice.
    LogBuilder builder;
    builder.died(40.0, 45, 3);
    builder.session("s2").nextDay().died(40.1, 45, 3);
    builder.session("s3").nextDay().died(40.2, 45, 3);
    CHECK(discoverAnchors(builder.log, config()).size() == 2);

    playOn(builder, 30, 4);
    CHECK(discoverAnchors(builder.log, config()).size() == 1);
}

TEST_CASE("imported attempts have no sessions, so their days stand in") {
    // The same exact start twice: on one local day, on two local days, and on
    // one local day that spans midnight in UTC.
    const std::int64_t beforeMidnight = kDay - 30 * test::kMinute;
    const std::int64_t afterMidnight = kDay + 30 * test::kMinute;
    const auto anchorsFor = [&](std::int64_t second, int tzOffsetMin) {
        LogBuilder builder;
        builder.log.attempts.push_back(imported(40, beforeMidnight - test::kMinute, tzOffsetMin));
        builder.log.attempts.push_back(imported(40, beforeMidnight, tzOffsetMin));
        builder.log.attempts.push_back(imported(40, second, tzOffsetMin));
        playOn(builder, 30, 4);
        return discoverAnchors(builder.log, config()).size();
    };

    CHECK(anchorsFor(beforeMidnight + test::kMinute, 0) == 1);
    CHECK(anchorsFor(afterMidnight, 0) == 2);
    CHECK(anchorsFor(afterMidnight, -60) == 1);
}

TEST_CASE("flagged attempts are not days of play unless they are counted") {
    LogBuilder builder;
    builder.died(40, 45, 5);
    playOn(builder, 1, 4);
    for (auto& attempt : builder.log.attempts) {
        if (attempt.startPct == 0) attempt.noclip = true;
    }
    Config counting = config();
    counting.countFlagged = true;

    CHECK(discoverAnchors(builder.log, config()).size() == 2);
    CHECK(discoverAnchors(builder.log, counting).size() == 1);
}

TEST_CASE("one attempt with a wrong clock does not expire the anchors in use") {
    LogBuilder builder;
    builder.at(400 * kDay).died(0, 10);         // logged with the clock a year ahead
    builder.at(kDay).died(40, 45, 5);

    CHECK(discoverAnchors(builder.log, config()).size() == 2);
}

TEST_CASE("a start keeps the anchor it counts for alive") {
    // 40.28 lies within the tolerance of both anchors and snaps to the one at
    // 40.5, whose own starts are four days of play old by the end.
    LogBuilder builder;
    builder.died(40.0, 45, 3).session("s2").died(40.0, 45, 2).session("s1");
    builder.died(40.5, 45, 3);
    for (int day = 1; day <= 4; ++day) builder.at(day * kDay).died(40.28, 45, 1);

    const auto anchors = discoverAnchors(builder.log, config());

    REQUIRE(anchors.size() == 3);
    CHECK(anchors[2].pct == doctest::Approx(40.5));
    CHECK(anchors[2].support == 7);
}

TEST_CASE("practice checkpoints scattered over many days do not pile up as anchors") {
    // Two months of practice: every day a visit with a dozen checkpoints in
    // new places, four deaths from each, and a few runs from one start
    // position.
    LogBuilder builder;
    std::uint32_t state = 12345;
    const auto scattered = [&state] {
        state = state * 1664525u + 1013904223u;
        return 1.0 + static_cast<double>(state >> 8) / static_cast<double>(1u << 24) * 97.0;
    };
    for (int day = 0; day < 60; ++day) {
        builder.at(day * kDay).session("visit " + std::to_string(day));
        builder.died(50, 55, 3);
        for (int checkpoint = 0; checkpoint < 12; ++checkpoint) {
            const double start = scattered();
            builder.died(start, start + 0.5, 4);
        }
    }

    // Only the checkpoints of the last few days are still anchors.
    const auto during = discoverAnchors(builder.log, config());
    CHECK(during.size() <= 2 + 4 * 12);

    playOn(builder, 70, 4);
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
