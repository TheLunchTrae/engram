#include "engram/anchors.hpp"

#include "support.hpp"

#include <doctest/doctest.h>

#include <algorithm>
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

// A few runs from the level start on each of `days` later days: play that
// uses none of the anchors under test.
void playOn(LogBuilder& builder, int firstDay, int days) {
    for (int day = firstDay; day < firstDay + days; ++day) builder.at(day * kDay).died(0, 10, 4);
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

TEST_CASE("imported runs from one place are an anchor once there are enough of them") {
    const auto anchorsFor = [](int count) {
        Aggregate imported;
        imported.startPct = 43;
        imported.endPct = 50;
        imported.pctResolution = 1;
        imported.count = count;
        LogBuilder builder;
        builder.log.aggregates.push_back(imported);
        return discoverAnchors(builder.log, config()).size();
    };

    CHECK(anchorsFor(2) == 1);
    CHECK(anchorsFor(3) == 2);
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

TEST_CASE("a visit that runs past midnight is one day of play") {
    // A checkpoint used in one visit, then visits elsewhere in the level that
    // each begin at 23:00 and go on past midnight or, in the other case, past
    // 05:00, where the next practice day starts.
    const auto anchorsAfterThreeVisits = [](int laterHour) {
        constexpr std::int64_t hour = 60 * test::kMinute;
        LogBuilder builder(20 * hour);
        builder.died(40, 45, 5);
        for (int night = 1; night <= 5; night += 2) {
            builder.at(night * kDay + 23 * hour).died(0, 10, 2);
            builder.at((night + 1) * kDay + laterHour * hour).died(0, 10, 2);
        }
        return discoverAnchors(builder.log, config()).size();
    };

    CHECK(anchorsAfterThreeVisits(1) == 2);
    CHECK(anchorsAfterThreeVisits(6) == 1);
}

TEST_CASE("the days of play that expire an anchor follow its last start, not its first") {
    LogBuilder builder;
    builder.died(40, 45, 3);
    playOn(builder, 1, 4);
    REQUIRE(discoverAnchors(builder.log, config()).size() == 1);

    builder.at(4 * kDay + kDay / 2).died(40, 45, 1);

    CHECK(discoverAnchors(builder.log, config()).size() == 2);
}

TEST_CASE("an anchor carries the x its attempts started at") {
    LogBuilder builder;
    builder.died(40, 45, 3);
    for (auto& attempt : builder.log.attempts) attempt.startX = 1234;

    const auto anchors = discoverAnchors(builder.log, config());

    REQUIRE(anchors.size() == 2);
    CHECK(anchors[1].x == 1234);
}

TEST_CASE("an anchor sits on the start the player returns to, however much a start beside it was used") {
    // A start at 47% and one visit of many more runs from a checkpoint placed
    // by hand at 47.2%. The cases differ only in whether the start at 47% was
    // used in enough visits to last.
    const auto anchorPct = [](bool returnedTo) {
        LogBuilder builder;
        for (const char* visit : {"s1", "s2", "s3"}) {
            builder.session(returnedTo ? visit : "s1").died(47, 60, 2);
        }
        builder.session("s4").died(47.2, 60, 20);
        const auto anchors = discoverAnchors(builder.log, config());
        REQUIRE(anchors.size() == 2);
        return anchors[1].pct;
    };

    CHECK(anchorPct(true) == doctest::Approx(47));
    CHECK(anchorPct(false) == doctest::Approx(47.2));
}

TEST_CASE("a start used in enough sessions stays an anchor, whatever the date") {
    // A session that runs past midnight is still one visit: a practice
    // checkpoint placed by hand cannot outlive it. The cases differ only in
    // whether the last start belongs to a session of its own.
    for (const bool ownSession : {false, true}) {
        CAPTURE(ownSession);
        LogBuilder builder(kDay - 10 * test::kMinute);
        builder.died(40, 45, 1).session("s2").died(40, 45, 1);
        if (ownSession) builder.session("s3");
        builder.at(kDay + 5 * test::kMinute).died(40, 45, 1);
        playOn(builder, 30, 4);

        const auto anchors = discoverAnchors(builder.log, config());

        CHECK(anchors.size() == (ownSession ? 2u : 1u));
    }
}

TEST_CASE("the number of sessions that keep an anchor is a setting") {
    LogBuilder builder;
    builder.died(40, 45, 2).session("s2").died(40, 45, 1);
    playOn(builder, 30, 4);
    Config two = config();
    two.anchorMinSessions = 2;

    CHECK(discoverAnchors(builder.log, config()).size() == 1);
    CHECK(discoverAnchors(builder.log, two).size() == 2);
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
    // The same exact start on two earlier practice days and once more: on
    // the second of those days, on a third, and on the second again where
    // the day has started only an hour further east.
    const std::int64_t dayStart = 2 * kDay + 5 * 60 * test::kMinute;
    const std::int64_t beforeDayStart = dayStart - 30 * test::kMinute;
    const std::int64_t afterDayStart = dayStart + 30 * test::kMinute;
    const auto anchorsFor = [&](std::int64_t last, int tzOffsetMin) {
        LogBuilder builder;
        builder.log.attempts.push_back(imported(40, beforeDayStart - kDay, tzOffsetMin));
        builder.log.attempts.push_back(imported(40, beforeDayStart, tzOffsetMin));
        builder.log.attempts.push_back(imported(40, last, tzOffsetMin));
        playOn(builder, 30, 4);
        return discoverAnchors(builder.log, config()).size();
    };

    CHECK(anchorsFor(beforeDayStart + test::kMinute, 0) == 1);
    CHECK(anchorsFor(afterDayStart, 0) == 2);
    CHECK(anchorsFor(afterDayStart, -60) == 1);
}

TEST_CASE("an imported day and a session are not added up") {
    // History imported on the day tracking began: the imported runs and the
    // live session can be one and the same visit.
    LogBuilder builder;
    builder.log.attempts.push_back(imported(40, 0));
    builder.log.attempts.push_back(imported(40, kDay));
    builder.at(2 * kDay).died(40, 45, 1);
    CHECK(discoverAnchors(builder.log, config()).size() == 2);

    playOn(builder, 30, 4);
    CHECK(discoverAnchors(builder.log, config()).size() == 1);
}

TEST_CASE("an imported count keeps a place only where no start is returned to") {
    // Imported runs from somewhere in percent 43, a practice checkpoint at
    // 43.2 from one visit, and four later days of play. The cases differ in
    // whether a start position at 43.8 shows where those runs began.
    Aggregate counted;
    counted.startPct = 43;
    counted.endPct = 50;
    counted.pctResolution = 1;
    counted.count = 10;
    for (const bool startPosition : {false, true}) {
        CAPTURE(startPosition);
        LogBuilder builder;
        builder.log.aggregates.push_back(counted);
        builder.died(43.2, 50, 5);
        if (startPosition) {
            for (const char* visit : {"a", "b", "c"}) builder.session(visit).died(43.8, 50, 1);
        }
        playOn(builder, 30, 4);

        const auto anchors = discoverAnchors(builder.log, config());

        REQUIRE(anchors.size() == 2);
        CHECK(anchors[1].pct == doctest::Approx(startPosition ? 43.8 : 43.2));
    }

    // A start position elsewhere in the level says nothing about them.
    LogBuilder farAway;
    farAway.log.aggregates.push_back(counted);
    for (const char* visit : {"a", "b", "c"}) farAway.session(visit).died(70, 75, 1);
    playOn(farAway, 30, 4);

    const auto anchors = discoverAnchors(farAway.log, config());

    REQUIRE(anchors.size() == 3);
    CHECK(anchors[1].pct == doctest::Approx(43.5));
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
    builder.died(40.0, 45, 3).session("s2").died(40.0, 45, 1).session("s3").died(40.0, 45, 1).session("s1");
    builder.died(40.5, 45, 3);
    for (int day = 1; day <= 4; ++day) builder.at(day * kDay).died(40.28, 45, 1);

    const auto anchors = discoverAnchors(builder.log, config());

    REQUIRE(anchors.size() == 3);
    CHECK(anchors[2].pct == doctest::Approx(40.5));
    CHECK(anchors[2].support == 7);
}

TEST_CASE("practice checkpoints scattered over many days do not pile up as anchors") {
    // Two months of practice on a one-minute level: every day a visit with a
    // dozen checkpoints in new places, four deaths from each, and a few runs
    // from one start position. The checkpoints sit on a grid, as they would
    // if a checkpoint can only be taken where a physics step left the player,
    // 240 times a second: two visits then land on the same spot now and then.
    constexpr int kSteps = 60 * 240;
    LogBuilder builder;
    std::uint32_t state = 12345;
    const auto scattered = [&state] {
        state = state * 1664525u + 1013904223u;
        const int step = 1 + static_cast<int>((state >> 8) % (kSteps * 97 / 100));
        return 100.0 * step / kSteps;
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

    // What is left is the start position and, at most, the odd spot that
    // three visits happened to share.
    playOn(builder, 70, 4);
    const auto after = discoverAnchors(builder.log, config());
    CHECK(after.size() <= 4);
    CHECK(std::any_of(after.begin(), after.end(), [](const Anchor& anchor) {
        return anchor.pct == doctest::Approx(50);
    }));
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
