#include "engram/import.hpp"

#include "support.hpp"

#include <doctest/doctest.h>

#include <string>

using namespace engram;

namespace {

// What Death Tracker writes when a level is entered and nothing was played.
constexpr const char* kUntouched = R"({"deaths": {"entries": []}, "runs": {"entries": []}, "newBests": []})";

constexpr std::int64_t kPlayed = 1766400100;

// A file with one run from 50% that began at kPlayed.
constexpr const char* kOneRun = R"({"deaths": {"entries": []}, "runs": {"entries": [
    {"endUnits": 63000000, "deaths": 1, "startUnits": 50000000, "occurrences": [
      {"runStartTimestamp": 1766400100, "runEndTimestamp": 1766400112, "cheated": false}]}]}})";

constexpr const char* kUnknownLayout = R"({"version": 9, "history": []})";

NativeData gameCounts() {
    NativeData data;
    data.deathsPerPercent = "12,250,57,2";
    return data;
}

LevelLog begunFrom(Source source) {
    LevelLog log;
    Aggregate count;
    count.count = 3;
    count.source = source;
    log.aggregates.push_back(count);
    return log;
}

LevelLog recordedAt(std::int64_t unixSeconds) {
    LevelLog log;
    log.attempts.push_back(test::run(50, 63, Outcome::Died, unixSeconds * 1000));
    return log;
}

} // namespace

TEST_CASE("Death Tracker's history wins over the game's counts") {
    const History history = readHistory({kOneRun}, gameCounts(), 77, {});

    CHECK(history.source == Source::DeathTracker);
    CHECK(history.result.attempts.size() == 1);
    CHECK(history.result.aggregates.empty());
    CHECK(nothingToImport(history, {}).empty());
}

TEST_CASE("the game's counts are read when Death Tracker has nothing to import") {
    SUBCASE("no file") {
        CHECK(readHistory({}, gameCounts(), 77, {}).result.aggregateRuns() == 252);
    }
    SUBCASE("a file it made when the level was entered") {
        const History history = readHistory({kUntouched}, gameCounts(), 77, {});
        CHECK(history.source == Source::GdNative);
        CHECK(history.result.aggregateRuns() == 252);
    }
    SUBCASE("only runs that the mod logged too") {
        const History history = readHistory({kOneRun}, gameCounts(), 77, recordedAt(kPlayed));
        CHECK(history.source == Source::GdNative);
        CHECK(history.result.aggregateRuns() == 252);
    }
}

TEST_CASE("a Death Tracker file that cannot be read is not passed over for the game's counts") {
    // The import is done once: taking the counts would lock the file out.
    for (const char* file : {"PK not json", kUnknownLayout}) {
        const History history = readHistory({file}, gameCounts(), 77, {});
        CHECK(history.source == Source::DeathTracker);
        CHECK(history.result.empty());
        CHECK_FALSE(nothingToImport(history, {}).empty());
    }
    // Nor is the rest of the history imported without it.
    CHECK_FALSE(readHistory({kOneRun, "PK not json"}, gameCounts(), 77, {}).result.ok());
}

TEST_CASE("an unfinished import is finished from the source it began with") {
    const History tracked = readHistory({}, gameCounts(), 77, begunFrom(Source::DeathTracker));
    CHECK(tracked.source == Source::DeathTracker);
    CHECK(tracked.result.empty());
    CHECK(
        nothingToImport(tracked, begunFrom(Source::DeathTracker))
        == "An earlier import from Death Tracker did not finish, and Death Tracker's file for this level "
           "is missing or empty. Put the file back to finish the import."
    );

    // An import of the game's counts leaves counts and no attempt behind.
    const History counts = readHistory({kOneRun}, gameCounts(), 77, begunFrom(Source::GdNative));
    CHECK(counts.source == Source::GdNative);
    CHECK(counts.result.aggregateRuns() == 252);
}

TEST_CASE("every Death Tracker file of a level is read, and the attempts are in order") {
    const char* earlier = R"({"runs": {"entries": [
        {"endUnits": 71000000, "deaths": 4, "startUnits": 50000000, "occurrences": [
          {"runStartTimestamp": 1766400000, "runEndTimestamp": 1766400012, "cheated": false},
          {"runStartTimestamp": 1766400050, "runEndTimestamp": 1766400062, "cheated": true}]}]}})";

    const ImportResult result = readHistory({kOneRun, earlier}, {}, 77, {}).result;

    REQUIRE(result.attempts.size() == 2);
    CHECK(result.attempts[0].endPct == 71);
    CHECK(result.attempts[1].endPct == 63);
    CHECK(result.aggregateRuns() == 2);
    CHECK(result.skippedCheated == 1);
}

TEST_CASE("Death Tracker keeps an online level's daily and gauntlet pages apart from its own") {
    CHECK(deathTrackerKeys(128, false) == std::vector<std::string>{"128", "128-daily", "128-gauntlet"});
    CHECK(deathTrackerKeys(14, true) == std::vector<std::string>{"14-local"});
    CHECK(deathTrackerKeys(0, false).empty());
}

TEST_CASE("an import with nothing to bring in says what was left out") {
    CHECK(
        nothingToImport(readHistory({kUntouched}, {}, 77, {}), {})
        == "There is no earlier history to import for this level."
    );
    CHECK(
        nothingToImport(readHistory({kOneRun}, {}, 77, recordedAt(kPlayed)), recordedAt(kPlayed))
        == "There is nothing to import from Death Tracker. Skipped 1 run from when Engram was recording."
    );
    CHECK(
        nothingToImport(readHistory({kUnknownLayout}, {}, 77, {}), {})
        == "There is nothing to import from Death Tracker. Skipped 1 entry that could not be read."
    );
    NativeData broken;
    broken.deathsPerPercent = "a,b,c,d";
    CHECK(
        nothingToImport(readHistory({}, broken, 77, {}), {})
        == "There is nothing to import from Geometry Dash. Skipped 2 entries that could not be read."
    );
}

TEST_CASE("the summary and the marker of an import say what came in and what was skipped") {
    const char* file = R"({"deaths": {"entries": [{"endUnits": 57250000, "deaths": 5, "occurrences": []}, "broken"]},
        "runs": {"entries": [{"endUnits": 71408325, "deaths": 3, "startUnits": 50012207, "occurrences": [
          {"runStartTimestamp": 1766400100, "runEndTimestamp": 1766400112, "cheated": false},
          {"runStartTimestamp": 1766400115, "runEndTimestamp": 1766400121, "cheated": true},
          {"runStartTimestamp": 1766400121, "runEndTimestamp": 1766400125, "cheated": true}]}]}})";
    const History history = readHistory({file}, {}, 77, {});

    CHECK(
        importSummary(history)
        == "Imported 1 attempt and 5 counted runs from Death Tracker. Skipped 2 cheated runs. "
           "Skipped 1 entry that could not be read."
    );

    const ImportMarker marker = makeImportMarker(history.result, history.source, 123);
    CHECK(marker.source == Source::DeathTracker);
    CHECK(marker.timeMs == 123);
    CHECK(marker.attempts == 1);
    CHECK(marker.aggregates == 1);
    CHECK(marker.aggregateRuns == 5);
    CHECK(marker.skippedCheated == 2);
    CHECK(marker.skippedOverlap == 0);
    CHECK(marker.skippedInvalid == 1);
}
