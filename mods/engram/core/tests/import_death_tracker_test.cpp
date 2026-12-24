#include "engram/import.hpp"

#include <doctest/doctest.h>

using namespace engram;

namespace {

// The current format: fixed-point percents (units of a millionth of a
// percent), a total count per run, and timestamps for some of that count.
constexpr const char* kCurrent = R"({
  "deaths": {"entries": [
    {"endUnits": 12000000, "deaths": 3, "occurrences": []},
    {"endUnits": 57250000, "deaths": 5, "occurrences": [
      {"runEndTimestamp": 1766400000, "cheated": false},
      {"runEndTimestamp": 1766400000, "cheated": false}]},
    {"endUnits": 100000000, "deaths": 1, "occurrences": [
      {"runEndTimestamp": 1766403600, "cheated": false}]}
  ]},
  "runs": {"entries": [
    {"endUnits": 63000000, "deaths": 4, "occurrences": [], "startUnits": 50000000},
    {"endUnits": 71408325, "deaths": 3, "occurrences": [
      {"runStartTimestamp": 1766400115, "runEndTimestamp": 1766400121, "cheated": true},
      {"runStartTimestamp": 1766400100, "runEndTimestamp": 1766400112, "cheated": false}],
     "startUnits": 50012207},
    {"endUnits": 100000000, "deaths": 1, "occurrences": [
      {"runStartTimestamp": 1766400200, "runEndTimestamp": 1766400230, "cheated": false}],
     "startUnits": 50012207}
  ]},
  "newBests": [12.0, 57.25, 100.0]
})";

const Aggregate* find(const ImportResult& result, double start, double end) {
    for (const auto& aggregate : result.aggregates) {
        if (aggregate.startPct == doctest::Approx(start) && aggregate.endPct == doctest::Approx(end)) {
            return &aggregate;
        }
    }
    return nullptr;
}

} // namespace

TEST_CASE("runs with a start timestamp are replayed as attempts") {
    const ImportResult result = importDeathTracker(kCurrent, 77, -300);

    REQUIRE(result.ok());
    REQUIRE(result.attempts.size() == 2);

    const Attempt& died = result.attempts[0];
    CHECK(died.levelId == 77);
    CHECK(died.timeMs == 1766400100000);
    CHECK(died.durationMs == 12000);
    CHECK(died.tzOffsetMin == -300);
    CHECK(died.startPct == doctest::Approx(50.012207));
    CHECK(died.endPct == doctest::Approx(71.408325));
    CHECK(died.outcome == Outcome::Died);
    CHECK(died.mode == Mode::Unknown);
    CHECK(died.source == Source::DeathTracker);
    CHECK(died.pctResolution == 0);
    CHECK(died.session == kImportedSession);

    CHECK(result.attempts[1].outcome == Outcome::Completed);
    CHECK(result.attempts[1].timeMs == 1766400200000);
}

TEST_CASE("cheated runs are skipped and counted") {
    const ImportResult result = importDeathTracker(kCurrent, 77, 0);
    CHECK(result.skippedCheated == 1);
}

TEST_CASE("counts without a start timestamp stay aggregates") {
    const ImportResult result = importDeathTracker(kCurrent, 77, 0);

    // A whole-percent count with no timestamps is a floored bucket.
    const Aggregate* legacyDeaths = find(result, 0, 12);
    REQUIRE(legacyDeaths);
    CHECK(legacyDeaths->count == 3);
    CHECK(legacyDeaths->pctResolution == 1);
    CHECK(legacyDeaths->mode == Mode::Normal);
    CHECK(legacyDeaths->outcome == Outcome::Died);

    // Deaths from 0% carry only the time they were saved, so all five stay
    // counts: three with no timestamp and two stamped in a batch.
    const Aggregate* batched = find(result, 0, 57.25);
    REQUIRE(batched);
    CHECK(batched->count == 5);
    CHECK(batched->pctResolution == 0);

    const Aggregate* completions = find(result, 0, 100);
    REQUIRE(completions);
    CHECK(completions->count == 1);
    CHECK(completions->outcome == Outcome::Completed);

    const Aggregate* runs = find(result, 50, 63);
    REQUIRE(runs);
    CHECK(runs->count == 4);
    CHECK(runs->mode == Mode::Unknown);

    // Of three runs to 71.4%, one is replayed and one was cheated: one is left.
    const Aggregate* remainder = find(result, 50.012207, 71.408325);
    REQUIRE(remainder);
    CHECK(remainder->count == 1);

    CHECK(result.aggregates.size() == 5);
    CHECK(result.aggregateRuns() == 14);
}

TEST_CASE("the older percent-keyed maps are read as floored counts") {
    const ImportResult result = importDeathTracker(
        R"({"deaths": {"12": 3, "57": 2, "x": 4}, "runs": {"50-63": 4, "50.9-100": 1, "70": 2}})", 5, 0
    );

    REQUIRE(result.ok());
    CHECK(result.attempts.empty());
    REQUIRE(find(result, 0, 12));
    CHECK(find(result, 0, 12)->count == 3);
    CHECK(find(result, 0, 57)->count == 2);
    CHECK(find(result, 50, 63)->count == 4);
    CHECK(find(result, 50, 63)->pctResolution == 1);
    REQUIRE(find(result, 50, 100));
    CHECK(find(result, 50, 100)->outcome == Outcome::Completed);
    CHECK(result.skippedInvalid == 2);
}

TEST_CASE("entries that make no sense are skipped without losing the rest") {
    const ImportResult result = importDeathTracker(
        R"({"runs": {"entries": [
            {"endUnits": 40000000, "deaths": 2, "startUnits": 60000000},
            {"endUnits": 140000000, "deaths": 2},
            {"deaths": 2},
            "nonsense",
            {"endUnits": 40000000, "deaths": 2, "startUnits": 20000000}
        ]}})", 5, 0
    );

    CHECK(result.skippedInvalid == 4);
    REQUIRE(result.aggregates.size() == 1);
    CHECK(result.aggregates[0].startPct == doctest::Approx(20));
}

TEST_CASE("a file that is not JSON is an error, an empty one is just empty") {
    CHECK_FALSE(importDeathTracker("PK\x03\x04 zip bytes", 5, 0).ok());

    const ImportResult empty = importDeathTracker("{}", 5, 0);
    CHECK(empty.ok());
    CHECK(empty.empty());
}

TEST_CASE("the import marker summarises what was read") {
    const ImportResult result = importDeathTracker(kCurrent, 77, 0);

    const ImportMarker marker = makeImportMarker(result, Source::DeathTracker, 123);

    CHECK(marker.source == Source::DeathTracker);
    CHECK(marker.timeMs == 123);
    CHECK(marker.attempts == 2);
    CHECK(marker.aggregates == 5);
    CHECK(marker.aggregateRuns == 14);
    CHECK(marker.skippedCheated == 1);
}

TEST_CASE("runs dated after the mod started logging are skipped as already logged") {
    // The cutoff falls between the two replayable runs and before the
    // completion from 0%, whose only stamp is its save time.
    const std::int64_t cutoffMs = 1766400150000;
    const ImportResult result = importDeathTracker(kCurrent, 77, 0, cutoffMs);

    REQUIRE(result.attempts.size() == 1);
    CHECK(result.attempts[0].timeMs == 1766400100000);
    CHECK(result.skippedOverlap == 2);
    CHECK_FALSE(find(result, 0, 100));
    CHECK_FALSE(find(result, 50.012207, 100));

    // Batch-stamped deaths before the cutoff and counts with no date stay.
    const Aggregate* batched = find(result, 0, 57.25);
    REQUIRE(batched);
    CHECK(batched->count == 5);
    CHECK(makeImportMarker(result, Source::DeathTracker, 1).skippedOverlap == 2);
}

TEST_CASE("the run that began in the cutoff's own second is the mod's first attempt") {
    // Death Tracker keeps whole seconds; the mod logged this run at 100.5 s.
    const char* file = R"({"runs": {"entries": [
        {"endUnits": 63000000, "deaths": 2, "startUnits": 50000000, "occurrences": [
          {"runStartTimestamp": 1766400099, "runEndTimestamp": 1766400105, "cheated": false},
          {"runStartTimestamp": 1766400100, "runEndTimestamp": 1766400112, "cheated": false}]}]}})";

    const ImportResult result = importDeathTracker(file, 77, 0, 1766400100500);

    REQUIRE(result.attempts.size() == 1);
    CHECK(result.attempts[0].timeMs == 1766400099000);
    CHECK(result.skippedOverlap == 1);
}

TEST_CASE("occurrences that cannot be dated stay in the count") {
    // Five runs: one replayable, one with a time no file can hold, one that is
    // not an occurrence at all, and two never listed.
    const char* file = R"({"runs": {"entries": [
        {"endUnits": 63000000, "deaths": 5, "startUnits": 50000000, "occurrences": [
          {"runStartTimestamp": 1766400100, "runEndTimestamp": 1766400112, "cheated": false},
          {"runStartTimestamp": 9223372036854775807, "cheated": false},
          "broken"]}]}})";

    const ImportResult result = importDeathTracker(file, 77, 0);

    CHECK(result.attempts.size() == 1);
    const Aggregate* rest = find(result, 50, 63);
    REQUIRE(rest);
    CHECK(rest->count == 4);
}

TEST_CASE("the older maps skip keys and counts that are not real numbers") {
    const char* file = R"({"deaths": {"57": 3, "nan": 2, "inf": 2, "12": 1e300},
                           "runs": {"50-63": 4, "nan-nan": 1}})";

    const ImportResult result = importDeathTracker(file, 77, 0);

    CHECK(result.aggregates.size() == 2);
    CHECK(find(result, 0, 57));
    CHECK(find(result, 50, 63));
    CHECK(result.skippedInvalid == 4);
}

// A key is read the same on every platform: as far as its text is a decimal
// number, and only when that number can be a percent.
TEST_CASE("an older key is read as far as it is a number") {
    const char* file = R"({"deaths": {"5e1": 1, "7e": 2, "1e-400": 4, "1e400": 8, "e1": 16}})";

    const ImportResult result = importDeathTracker(file, 77, 0);

    // An exponent belongs to the number, and an "e" without digits does not.
    REQUIRE(find(result, 0, 50));
    CHECK(find(result, 0, 50)->count == 1);
    REQUIRE(find(result, 0, 7));
    CHECK(find(result, 0, 7)->count == 2);
    // Too small and too large for a double, and no digits at all.
    CHECK(result.aggregates.size() == 2);
    CHECK(result.skippedInvalid == 3);
}

TEST_CASE("the cutoff is the first attempt the mod recorded itself") {
    LevelLog log;
    CHECK_FALSE(log.firstLiveMs());

    Attempt imported;
    imported.timeMs = 100;
    imported.source = Source::DeathTracker;
    Attempt later;
    later.timeMs = 900;
    Attempt earlier;
    earlier.timeMs = 500;
    log.attempts = {imported, later, earlier};

    CHECK(log.firstLiveMs() == 500);
}
