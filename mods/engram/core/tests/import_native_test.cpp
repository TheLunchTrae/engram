#include "engram/import.hpp"

#include <doctest/doctest.h>

using namespace engram;

namespace {

int count(const ImportResult& result, int start, int end) {
    for (const auto& aggregate : result.aggregates) {
        if (aggregate.startPct == start && aggregate.endPct == end) return aggregate.count;
    }
    return 0;
}

} // namespace

TEST_CASE("the all-time totals become floored count-only runs") {
    NativeData data;
    data.deathsPerPercent = "12,3,57,1";
    data.startPosDeathCounts = "50,63,4,50,100,2";

    const ImportResult result = importNative(data, 9);

    REQUIRE(result.ok());
    CHECK(result.attempts.empty());
    REQUIRE(result.aggregates.size() == 4);
    CHECK(count(result, 0, 12) == 3);
    CHECK(count(result, 0, 57) == 1);
    CHECK(count(result, 50, 63) == 4);
    CHECK(count(result, 50, 100) == 2);
    for (const auto& aggregate : result.aggregates) {
        CHECK(aggregate.levelId == 9);
        CHECK(aggregate.source == Source::GdNative);
        CHECK(aggregate.pctResolution == 1);
        CHECK(aggregate.mode == (aggregate.startPct == 0 ? Mode::Normal : Mode::StartPos));
        CHECK(aggregate.outcome == (aggregate.endPct == 100 ? Outcome::Completed : Outcome::Died));
    }
}

TEST_CASE("session history and totals describe the same deaths: the larger count wins") {
    NativeData data;
    data.deathsPerPercent = "12,3,57,5";
    data.startPosDeathCounts = "50,63,1";
    // Two logged sessions and the open one: 12% dies 2+1+1 = 4 times, 57% twice,
    // 30% once, and the 50-63 run happens 2+1 = 3 times.
    data.sessionLog = "1766400000:12x2,57:50,63,50,63:600:57|1766300000:12,30:50,63:300:30";
    data.currentSessionAttempts = "12,57";
    data.startPosAttemptHistory = "50,70";

    const ImportResult result = importNative(data, 9);

    CHECK(count(result, 0, 12) == 4);      // sessions say more than the total
    CHECK(count(result, 0, 57) == 5);      // the total says more than the sessions
    CHECK(count(result, 0, 30) == 1);      // only in a session
    CHECK(count(result, 50, 63) == 3);
    CHECK(count(result, 50, 70) == 1);
    CHECK(result.skippedInvalid == 0);
}

TEST_CASE("completions are counted once, from whichever record is larger") {
    NativeData withBucket;
    withBucket.deathsPerPercent = "100,2";
    withBucket.completions = 5;
    CHECK(count(importNative(withBucket, 9), 0, 100) == 5);

    NativeData bucketOnly;
    bucketOnly.deathsPerPercent = "100,7";
    bucketOnly.completions = 5;
    CHECK(count(importNative(bucketOnly, 9), 0, 100) == 7);

    NativeData none;
    CHECK(importNative(none, 9).empty());
}

TEST_CASE("broken tokens are skipped without losing the rest") {
    NativeData data;
    data.deathsPerPercent = "12,3,abc,4,57,1,9";     // a bad pair and a dangling value
    data.startPosDeathCounts = "80,63,4,50,63,2";    // a run that ends before it starts
    data.sessionLog = "garbage|1766400000:12x,30:50:1:1";

    const ImportResult result = importNative(data, 9);

    CHECK(count(result, 0, 12) == 3);
    CHECK(count(result, 0, 57) == 1);
    CHECK(count(result, 50, 63) == 2);
    CHECK(count(result, 0, 30) == 1);
    CHECK(result.aggregates.size() == 4);
    CHECK(result.skippedInvalid == 6);
}

TEST_CASE("percents outside the level are skipped") {
    NativeData data;
    data.deathsPerPercent = "101,3,57,1";
    data.startPosDeathCounts = "-5,63,4,50,120,2,100,100,1,50,63,2";

    const ImportResult result = importNative(data, 9);

    CHECK(result.aggregates.size() == 2);
    CHECK(count(result, 0, 57) == 1);
    CHECK(count(result, 50, 63) == 2);
    CHECK(result.skippedInvalid == 4);
}

TEST_CASE("the open session's start position runs are in the totals already") {
    NativeData data;
    data.startPosDeathCounts = "50,70,3";
    data.startPosAttemptHistory = "50,70,50,70";

    CHECK(count(importNative(data, 9), 50, 70) == 3);
}

TEST_CASE("a count of nothing is no run") {
    NativeData data;
    data.deathsPerPercent = "12,0,57,-3";

    CHECK(importNative(data, 9).empty());
    CHECK(importNative(data, 9).skippedInvalid == 2);
}

TEST_CASE("a count too large for the log is capped at what the log holds") {
    NativeData data;
    data.deathsPerPercent = "12,2000000000,12,2000000000";      // more than an int holds together
    data.completions = 2'000'000'000;

    const ImportResult result = importNative(data, 1);

    CHECK(count(result, 0, 12) == kMaxAggregateCount);
    CHECK(count(result, 0, 100) == kMaxAggregateCount);
}
