#include "engram/import.hpp"

#include <doctest/doctest.h>

#include <string>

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

Attempt liveAttempt(std::int64_t startSeconds, std::int64_t seconds) {
    Attempt attempt;
    attempt.timeMs = startSeconds * 1000;
    attempt.durationMs = seconds * 1000;
    return attempt;
}

} // namespace

TEST_CASE("runs with a start timestamp are replayed as attempts") {
    const ImportResult result = importDeathTracker(kCurrent, 77, {});

    REQUIRE(result.ok());
    REQUIRE(result.attempts.size() == 2);

    const Attempt& died = result.attempts[0];
    CHECK(died.levelId == 77);
    CHECK(died.timeMs == 1766400100000);
    CHECK(died.durationMs == 12000);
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
    const ImportResult result = importDeathTracker(kCurrent, 77, {});
    CHECK(result.skippedCheated == 1);
}

TEST_CASE("counts without a start timestamp stay aggregates") {
    const ImportResult result = importDeathTracker(kCurrent, 77, {});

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
        R"({"deaths": {"12": 3, "57": 2, "x": 4}, "runs": {"50-63": 4, "50.9-100": 1, "70": 2}})", 5, {}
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
        ]}})", 5, {}
    );

    CHECK(result.skippedInvalid == 4);
    REQUIRE(result.aggregates.size() == 1);
    CHECK(result.aggregates[0].startPct == doctest::Approx(20));
}

TEST_CASE("a file that is not JSON is an error, an empty one is just empty") {
    CHECK_FALSE(importDeathTracker("PK\x03\x04 zip bytes", 5, {}).ok());

    const ImportResult empty = importDeathTracker("{}", 5, {});
    CHECK(empty.ok());
    CHECK(empty.empty());
}

TEST_CASE("runs from when the mod was recording are skipped, and runs from before and after it are kept") {
    // Visits a month apart. Between them Death Tracker kept recording on its
    // own: one timed run, and a death from 0% that only has its save time.
    constexpr std::int64_t kFirstVisit = 1766400000;
    constexpr std::int64_t kBetween = kFirstVisit + 15 * 86'400;
    constexpr std::int64_t kSecondVisit = kFirstVisit + 30 * 86'400;
    LevelLog log;
    log.attempts = {liveAttempt(kFirstVisit, 10), liveAttempt(kFirstVisit + 12, 40), liveAttempt(kSecondVisit, 30)};
    const auto run = [](std::int64_t start) {
        return R"({"runStartTimestamp": )" + std::to_string(start) + R"(, "cheated": false})";
    };
    const auto death = [](std::int64_t saved) {
        return R"({"runEndTimestamp": )" + std::to_string(saved) + R"(, "cheated": false})";
    };
    const std::string file = R"({"runs": {"entries": [{"endUnits": 63000000, "deaths": 4, "startUnits": 50000000,
        "occurrences": [)" + run(kFirstVisit - 1) + "," + run(kFirstVisit + 12) + "," + run(kBetween) + ","
        + run(kSecondVisit) + R"(]}]}, "deaths": {"entries": [{"endUnits": 57250000, "deaths": 3,
        "occurrences": [)" + death(kFirstVisit + 52) + "," + death(kBetween) + "," + death(kSecondVisit + 30) + "]}]}}";

    const ImportResult result = importDeathTracker(file, 77, log);

    REQUIRE(result.attempts.size() == 2);
    CHECK(result.attempts[0].timeMs == (kFirstVisit - 1) * 1000);
    CHECK(result.attempts[1].timeMs == kBetween * 1000);
    REQUIRE(find(result, 0, 57.25));
    CHECK(find(result, 0, 57.25)->count == 1);
    CHECK(result.skippedOverlap == 4);
}

TEST_CASE("a death from 0% that was saved a run after the mod's last attempt is the mod's") {
    // Tracking was turned off in a pause two minutes into the next run, and
    // the pause is when Death Tracker saved the death before it.
    LevelLog log;
    log.attempts = {liveAttempt(1766400000, 60)};
    const auto savedAt = [&](std::int64_t seconds) {
        return importDeathTracker(
            R"({"deaths": {"entries": [{"endUnits": 57250000, "deaths": 1, "occurrences": [{"runEndTimestamp": )"
                + std::to_string(seconds) + "}]}]}}", 77, log
        );
    };

    CHECK(savedAt(1766400060 + 120).skippedOverlap == 1);
    CHECK(savedAt(1766400060 + 3600).skippedOverlap == 0);
}

TEST_CASE("a run that began right after the mod's last attempt is not the mod's") {
    // The attempts overlap and are out of order, as after a change of the
    // system's clock.
    LevelLog log;
    log.attempts = {liveAttempt(1766400100, 10), liveAttempt(1766400000, 200)};
    const auto beganAt = [&](std::int64_t seconds) {
        const std::string began = std::to_string(seconds);
        return importDeathTracker(
            R"({"runs": {"entries": [{"endUnits": 63000000, "deaths": 1, "startUnits": 50000000,
                "occurrences": [{"runStartTimestamp": )" + began + R"(, "runEndTimestamp": )" + began + "}]}]}}", 77, log
        );
    };

    CHECK(beganAt(1766400150).skippedOverlap == 1);
    CHECK(beganAt(1766400201).attempts.size() == 1);
}

TEST_CASE("the run that began in the second of a live attempt's start is that attempt") {
    // Death Tracker keeps whole seconds; the mod logged this run at 100.5 s.
    const char* file = R"({"runs": {"entries": [
        {"endUnits": 63000000, "deaths": 2, "startUnits": 50000000, "occurrences": [
          {"runStartTimestamp": 1766400099, "runEndTimestamp": 1766400105, "cheated": false},
          {"runStartTimestamp": 1766400100, "runEndTimestamp": 1766400112, "cheated": false}]}]}})";
    LevelLog log;
    log.attempts = {liveAttempt(1766400100, 12)};
    log.attempts[0].timeMs += 500;

    const ImportResult result = importDeathTracker(file, 77, log);

    REQUIRE(result.attempts.size() == 1);
    CHECK(result.attempts[0].timeMs == 1766400099000);
    CHECK(result.skippedOverlap == 1);
}

TEST_CASE("what an unfinished import left in the log is not the mod's own recording") {
    LevelLog log;
    log.attempts = {liveAttempt(1766400100, 12)};
    log.attempts[0].source = Source::DeathTracker;

    const ImportResult result = importDeathTracker(kCurrent, 77, log);

    CHECK(result.attempts.size() == 2);
    CHECK(result.skippedOverlap == 0);
}

TEST_CASE("occurrences that cannot be dated stay in the count") {
    // Five runs: one replayable, one with a time no file can hold, one that is
    // not an occurrence at all, and two never listed.
    const char* file = R"({"runs": {"entries": [
        {"endUnits": 63000000, "deaths": 5, "startUnits": 50000000, "occurrences": [
          {"runStartTimestamp": 1766400100, "runEndTimestamp": 1766400112, "cheated": false},
          {"runStartTimestamp": 9223372036854775807, "cheated": false},
          "broken"]}]}})";

    const ImportResult result = importDeathTracker(file, 77, {});

    CHECK(result.attempts.size() == 1);
    const Aggregate* rest = find(result, 50, 63);
    REQUIRE(rest);
    CHECK(rest->count == 4);
}

TEST_CASE("the older maps skip keys and counts that are not real numbers") {
    const char* file = R"({"deaths": {"57": 3, "nan": 2, "inf": 2, "12": 1e300},
                           "runs": {"50-63": 4, "nan-nan": 1}})";

    const ImportResult result = importDeathTracker(file, 77, {});

    CHECK(result.aggregates.size() == 2);
    CHECK(find(result, 0, 57));
    CHECK(find(result, 50, 63));
    CHECK(result.skippedInvalid == 4);
}

// A key is read the same on every platform: as far as its text is a decimal
// number, and only when that number can be a percent.
TEST_CASE("an older key is read as far as it is a number") {
    const char* file = R"({"deaths": {"5e1": 1, "5e": 2, "1e-400": 4, "e1": 8}})";

    const ImportResult result = importDeathTracker(file, 77, {});

    // An exponent belongs to the number, and an "e" without digits does not.
    REQUIRE(find(result, 0, 50));
    CHECK(find(result, 0, 50)->count == 1);
    REQUIRE(find(result, 0, 5));
    CHECK(find(result, 0, 5)->count == 2);
    // Too small for a double, and no digits at all.
    CHECK(result.aggregates.size() == 2);
    CHECK(result.skippedInvalid == 2);
}

TEST_CASE("a practice run from 0% is an attempt that began at 0%") {
    // Death Tracker files it among the runs, with a start of 0.
    const char* file = R"({"runs": {"entries": [{"endUnits": 31500000, "deaths": 1, "startUnits": 0, "occurrences": [
        {"runStartTimestamp": 1766400100, "runEndTimestamp": 1766400112, "cheated": false}]}]}})";

    const ImportResult result = importDeathTracker(file, 77, {});

    CHECK(result.aggregates.empty());
    REQUIRE(result.attempts.size() == 1);
    CHECK(result.attempts[0].startPct == 0);
    CHECK(result.attempts[0].endPct == doctest::Approx(31.5));
    CHECK(result.attempts[0].mode == Mode::Unknown);
}

TEST_CASE("a part of the file in an unknown shape counts as unreadable") {
    // The deaths and the runs as plain lists, the lists under another name,
    // and both under other names.
    CHECK(importDeathTracker(R"({"deaths": [{"endUnits": 57400000, "deaths": 212}], "runs": []})", 77, {})
              .skippedInvalid == 2);
    CHECK(importDeathTracker(R"({"deaths": {"records": [{"endUnits": 57400000, "deaths": 212}]}})", 77, {})
              .skippedInvalid == 1);
    CHECK(importDeathTracker(R"({"version": 4, "data": {"deaths": {"entries": []}}})", 77, {}).skippedInvalid == 1);

    // What Death Tracker writes for a level nothing was played on.
    const ImportResult untouched =
        importDeathTracker(R"({"deaths": {"entries": []}, "runs": {"entries": []}, "newBests": []})", 77, {});
    CHECK(untouched.empty());
    CHECK(untouched.skippedInvalid == 0);
}

TEST_CASE("a run whose end stamp lies before its start is kept, without a duration") {
    const char* file = R"({"runs": {"entries": [{"endUnits": 63000000, "deaths": 1, "startUnits": 50000000,
        "occurrences": [{"runStartTimestamp": 1766400100, "runEndTimestamp": 1766400000}]}]}})";

    const ImportResult result = importDeathTracker(file, 77, {});

    REQUIRE(result.attempts.size() == 1);
    CHECK(result.attempts[0].durationMs == 0);
}

TEST_CASE("a start stamp of zero is no time") {
    const char* file = R"({"runs": {"entries": [{"endUnits": 63000000, "deaths": 1, "startUnits": 50000000,
        "occurrences": [{"runStartTimestamp": 0, "runEndTimestamp": 1766400000}]}]}})";

    const ImportResult result = importDeathTracker(file, 77, {});

    CHECK(result.attempts.empty());
    CHECK(result.aggregateRuns() == 1);
}

TEST_CASE("an older key outside the level, or one that runs backward, is no run") {
    const ImportResult result = importDeathTracker(R"({"deaths": {"150": 3}, "runs": {"63-50": 2}})", 77, {});

    CHECK(result.aggregates.empty());
    CHECK(result.skippedInvalid == 2);
}

TEST_CASE("a death with a start of its own keeps it") {
    const ImportResult result = importDeathTracker(
        R"({"deaths": {"entries": [{"endUnits": 63000000, "deaths": 1, "startUnits": 50000000, "occurrences": []}]}})",
        77, {}
    );

    REQUIRE(result.aggregates.size() == 1);
    CHECK(result.aggregates[0].startPct == 50);
}

TEST_CASE("imported runs come out in the order they were played") {
    // Of two that began in one second, the shorter one came first.
    const char* file = R"({"runs": {"entries": [
        {"endUnits": 71000000, "deaths": 1, "startUnits": 50000000,
         "occurrences": [{"runStartTimestamp": 1766400200, "runEndTimestamp": 1766400205}]},
        {"endUnits": 63000000, "deaths": 1, "startUnits": 50000000,
         "occurrences": [{"runStartTimestamp": 1766400100, "runEndTimestamp": 1766400109}]},
        {"endUnits": 52000000, "deaths": 1, "startUnits": 50000000,
         "occurrences": [{"runStartTimestamp": 1766400100, "runEndTimestamp": 1766400101}]}]}})";

    const ImportResult result = importDeathTracker(file, 77, {});

    REQUIRE(result.attempts.size() == 3);
    CHECK(result.attempts[0].endPct == 52);
    CHECK(result.attempts[1].endPct == 63);
    CHECK(result.attempts[2].endPct == 71);
}

TEST_CASE("an entry that counts no death gives no run") {
    const char* file = R"({"runs": {"entries": [{"endUnits": 63000000, "deaths": 0, "startUnits": 50000000,
        "occurrences": [{"runStartTimestamp": 1766400100, "runEndTimestamp": 1766400109}]}]}})";

    CHECK(importDeathTracker(file, 77, {}).empty());
}

TEST_CASE("a run count past what the log holds is capped, not lost") {
    const ImportResult result = importDeathTracker(
        R"({"runs": {"entries": [{"endUnits": 63000000, "deaths": 5000000000, "startUnits": 50000000}]}})", 77, {}
    );

    REQUIRE(result.aggregates.size() == 1);
    CHECK(result.aggregates[0].count == kMaxAggregateCount);
}
