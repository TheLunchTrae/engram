#include "engram/log.hpp"

#include "support.hpp"

#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <sstream>

using namespace engram;

namespace {

std::filesystem::path scratchFile(const char* name) {
    const auto dir = std::filesystem::temp_directory_path() / "engram-core-tests";
    std::filesystem::remove_all(dir / name);
    return dir / name / "nested" / "attempts.jsonl";
}

} // namespace

TEST_CASE("an attempt survives a round trip through the log") {
    Attempt attempt;
    attempt.levelId = 4284013;
    attempt.session = "1766473200000-1a2b";
    attempt.timeMs = 1766473200123;
    attempt.tzOffsetMin = -300;
    attempt.durationMs = 8450;
    attempt.mode = Mode::Practice;
    attempt.outcome = Outcome::Aborted;
    attempt.startPct = 43.3712;
    attempt.endPct = 57.25;
    attempt.startX = 12045.5;
    attempt.endX = 15999.25;
    attempt.levelLength = 27800;
    attempt.speedhack = true;

    LevelLog log;
    decodeLine(encodeLine(attempt), log);

    REQUIRE(log.attempts.size() == 1);
    const Attempt& read = log.attempts[0];
    CHECK(read.levelId == attempt.levelId);
    CHECK(read.session == attempt.session);
    CHECK(read.timeMs == attempt.timeMs);
    CHECK(read.tzOffsetMin == -300);
    CHECK(read.durationMs == 8450);
    CHECK(read.mode == Mode::Practice);
    CHECK(read.outcome == Outcome::Aborted);
    CHECK(read.startPct == doctest::Approx(43.3712));
    CHECK(read.endPct == doctest::Approx(57.25));
    CHECK(read.startX.value() == doctest::Approx(12045.5));
    CHECK(read.endX.value() == doctest::Approx(15999.25));
    CHECK(read.levelLength.value() == doctest::Approx(27800));
    CHECK(read.speedhack);
    CHECK_FALSE(read.noclip);
    CHECK(read.source == Source::Live);
}

TEST_CASE("imported records keep their source and have no position") {
    Attempt attempt = test::run(50, 63, Outcome::Died, 1000);
    attempt.source = Source::DeathTracker;
    attempt.mode = Mode::Unknown;
    Aggregate aggregate;
    aggregate.startPct = 50;
    aggregate.endPct = 100;
    aggregate.outcome = Outcome::Completed;
    aggregate.count = 7;
    aggregate.source = Source::GdNative;
    ImportMarker marker;
    marker.source = Source::GdNative;
    marker.aggregates = 1;
    marker.aggregateRuns = 7;

    LevelLog log;
    decodeLine(encodeLine(attempt), log);
    decodeLine(encodeLine(aggregate), log);
    decodeLine(encodeLine(marker), log);

    REQUIRE(log.attempts.size() == 1);
    CHECK(log.attempts[0].imported());
    CHECK(log.attempts[0].mode == Mode::Unknown);
    CHECK_FALSE(log.attempts[0].startX.has_value());
    REQUIRE(log.aggregates.size() == 1);
    CHECK(log.aggregates[0].count == 7);
    CHECK(log.aggregates[0].outcome == Outcome::Completed);
    CHECK(log.aggregates[0].source == Source::GdNative);
    REQUIRE(log.hasImport());
    CHECK(log.imports[0].aggregateRuns == 7);
}

TEST_CASE("lines the reader does not understand are counted and skipped") {
    const std::string good = encodeLine(test::run(0, 12, Outcome::Died, 5));
    std::istringstream in(
        good + "\n"
        "\n"
        "{\"type\":\"attempt\",\"v\":1,\"start_pct\":0,\n"                       // torn
        "{\"type\":\"attempt\",\"v\":99,\"start_pct\":0,\"end_pct\":1,\"outcome\":\"died\"}\n"
        "{\"type\":\"attempt\",\"v\":1,\"start_pct\":0,\"end_pct\":1,\"outcome\":\"exploded\"}\n"
        "{\"type\":\"mystery\",\"v\":1}\n"
        + good + "\n"
    );

    const LevelLog log = readLog(in);

    CHECK(log.attempts.size() == 2);
    CHECK(log.malformedLines == 4);
}

TEST_CASE("the writer closes a torn last line before appending") {
    const auto path = scratchFile("torn");
    std::filesystem::create_directories(path.parent_path());
    {
        std::ofstream out(path, std::ios::binary);
        out << encodeLine(test::run(0, 10, Outcome::Died, 1)) << '\n' << "{\"type\":\"attempt\",\"v\":1,\"sta";
    }

    LogWriter writer;
    REQUIRE(writer.open(path));
    REQUIRE(writer.append(encodeLine(test::run(0, 20, Outcome::Died, 2))));
    writer.close();

    const LevelLog log = readLogFile(path);
    REQUIRE(log.attempts.size() == 2);
    CHECK(log.attempts[1].endPct == doctest::Approx(20));
    CHECK(log.malformedLines == 1);
}

TEST_CASE("appending creates the file and its directories") {
    const auto path = scratchFile("fresh");

    REQUIRE(appendLines(path, {encodeLine(test::run(0, 10, Outcome::Died, 1))}));
    REQUIRE(appendLines(path, {encodeLine(test::run(0, 30, Outcome::Died, 2))}));

    CHECK(readLogFile(path).attempts.size() == 2);
}

TEST_CASE("a missing log reads as empty") {
    const LevelLog log = readLogFile(scratchFile("absent"));
    CHECK(log.attempts.empty());
    CHECK(log.malformedLines == 0);
}

TEST_CASE("the calendar day follows the attempt's own time zone") {
    const std::int64_t lateEvening = 23 * 3'600'000 + 30 * 60'000;   // 23:30 UTC on day 0
    CHECK(localDay(lateEvening, 0) == 0);
    CHECK(localDay(lateEvening, 60) == 1);
    CHECK(localDay(30 * 60'000, -60) == -1);
}
