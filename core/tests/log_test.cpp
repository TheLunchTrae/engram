#include "engram/log.hpp"

#include "support.hpp"

#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <sstream>

#if defined(__linux__)
#include <csignal>
#include <sys/resource.h>
#include <unistd.h>
#endif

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
        "{\"type\":\"attempt\",\"v\":99,\"t\":5,\"start_pct\":0,\"end_pct\":1,\"outcome\":\"died\"}\n"
        "{\"type\":\"attempt\",\"v\":1,\"t\":5,\"start_pct\":0,\"end_pct\":1,\"outcome\":\"exploded\"}\n"
        "{\"type\":\"mystery\",\"v\":1}\n"
        + good + "\n"
    );

    const LevelLog log = readLog(in);

    CHECK(log.attempts.size() == 2);
    CHECK(log.malformedLines == 4);
}

TEST_CASE("a value of the wrong type or out of range spoils its line") {
    const auto reads = [](const char* fields) {
        LevelLog log;
        decodeLine(std::string("{\"type\":\"attempt\",\"v\":1,") + fields + "}", log);
        return log.attempts.size() == 1 && log.malformedLines == 0;
    };

    CHECK(reads("\"t\":5,\"start_pct\":0,\"end_pct\":1,\"outcome\":\"died\""));
    // A flag read as unset would count a flagged attempt as clean.
    CHECK_FALSE(reads("\"t\":5,\"start_pct\":0,\"end_pct\":1,\"outcome\":\"died\",\"noclip\":\"true\""));
    CHECK_FALSE(reads("\"t\":\"yesterday\",\"start_pct\":0,\"end_pct\":1,\"outcome\":\"died\""));
    CHECK_FALSE(reads("\"start_pct\":0,\"end_pct\":1,\"outcome\":\"died\""));               // no time
    CHECK_FALSE(reads("\"t\":5,\"start_pct\":-40,\"end_pct\":1,\"outcome\":\"died\""));
    CHECK_FALSE(reads("\"t\":5,\"start_pct\":0,\"end_pct\":100.5,\"outcome\":\"died\""));
    CHECK_FALSE(reads("\"t\":9223372036854775807,\"start_pct\":0,\"end_pct\":1,\"outcome\":\"died\""));

    LevelLog log;
    decodeLine("{\"type\":\"attempt\",\"v\":1.9,\"t\":5,\"start_pct\":0,\"end_pct\":1,\"outcome\":\"died\"}", log);
    decodeLine("{\"type\":\"aggregate\",\"v\":1,\"start_pct\":0,\"end_pct\":1,\"outcome\":\"died\",\"count\":0}", log);
    CHECK(log.attempts.empty());
    CHECK(log.aggregates.empty());
    CHECK(log.malformedLines == 2);
}

TEST_CASE("text that is not UTF-8 does not stop a record from being written") {
    Attempt attempt = test::run(0, 12, Outcome::Died, 5);
    attempt.session = "caf\xe9";

    LevelLog log;
    decodeLine(encodeLine(attempt), log);

    CHECK(log.attempts.size() == 1);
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

    const LevelLog log = readLogFile(path).value();
    REQUIRE(log.attempts.size() == 2);
    CHECK(log.attempts[1].endPct == doctest::Approx(20));
    CHECK(log.malformedLines == 1);
}

TEST_CASE("a missing log reads as empty") {
    const auto log = readLogFile(scratchFile("absent"));
    REQUIRE(log.has_value());
    CHECK(log->attempts.empty());
    CHECK(log->malformedLines == 0);
}

TEST_CASE("a log file holds in memory what a reload reads back") {
    const auto path = scratchFile("mirror");
    Attempt attempt = test::run(43.37121234, 57.123456, Outcome::Died, 1766473200123);
    attempt.startX = 12045.123456;

    LogFile file;
    REQUIRE(file.open(path));               // creates the file and its directories
    REQUIRE(file.append(attempt));
    REQUIRE(file.append(test::run(0, 30, Outcome::Died, 1766473260000)));

    // As written, not as measured.
    REQUIRE(file.log().attempts.size() == 2);
    CHECK(file.log().attempts[0].startPct == 43.3712);
    CHECK(file.log().attempts[0].startX.value() == 12045.12);

    const LevelLog reloaded = readLogFile(path).value();
    REQUIRE(reloaded.attempts.size() == 2);
    CHECK(reloaded.attempts[0].startPct == file.log().attempts[0].startPct);
    CHECK(reloaded.attempts[0].endPct == file.log().attempts[0].endPct);
    CHECK(reloaded.malformedLines == 0);
}

TEST_CASE("opening a log file reads what is already there") {
    const auto path = scratchFile("reopen");
    {
        LogFile first;
        REQUIRE(first.open(path));
        REQUIRE(first.append(test::run(0, 10, Outcome::Died, 1)));
    }

    LogFile second;
    REQUIRE(second.open(path));
    REQUIRE(second.append(test::run(0, 30, Outcome::Died, 2)));

    CHECK(second.log().attempts.size() == 2);
    CHECK(readLogFile(path).value().attempts.size() == 2);
}

namespace {

ImportResult smallImport() {
    ImportResult result;
    for (const std::int64_t time : {1000, 2000, 3000}) {
        Attempt attempt = test::run(50, 63.123456, Outcome::Died, time);
        attempt.session = std::string(kImportedSession);
        attempt.source = Source::DeathTracker;
        attempt.mode = Mode::Unknown;
        result.attempts.push_back(attempt);
    }
    Aggregate aggregate;
    aggregate.startPct = 0;
    aggregate.endPct = 57;
    aggregate.count = 212;
    aggregate.source = Source::DeathTracker;
    result.aggregates.push_back(aggregate);
    return result;
}

} // namespace

TEST_CASE("an import is written with its marker and reads back whole") {
    const auto path = scratchFile("import");
    const ImportResult result = smallImport();

    LogFile file;
    REQUIRE(file.open(path));
    REQUIRE(file.appendImport(result, makeImportMarker(result, Source::DeathTracker, 5000)));

    CHECK(file.log().hasImport());
    const LevelLog reloaded = readLogFile(path).value();
    CHECK(reloaded.attempts.size() == 3);
    CHECK(reloaded.aggregates.size() == 1);
    REQUIRE(reloaded.imports.size() == 1);
    CHECK(reloaded.imports[0].attempts == 3);
    CHECK(reloaded.malformedLines == 0);
}

TEST_CASE("what the importers produce is what the log reads back") {
    const char* deathTracker = R"({
      "deaths": {"entries": [{"endUnits": 57250000, "deaths": 5, "occurrences": []}]},
      "runs": {"entries": [{"endUnits": 71408325, "deaths": 3, "startUnits": 50012207, "occurrences": [
        {"runStartTimestamp": 1766400100, "runEndTimestamp": 1766400112, "cheated": false}]}]}})";
    NativeData native;
    native.deathsPerPercent = "12,3,57,1";
    native.startPosDeathCounts = "50,63,4";
    native.completions = 2;

    for (const ImportResult& result : {importDeathTracker(deathTracker, 77, -300), importNative(native, 77)}) {
        const auto path = scratchFile("importers");
        LogFile file;
        REQUIRE(file.open(path));
        REQUIRE(file.appendImport(result, makeImportMarker(result, Source::GdNative, 5000)));

        // Nothing an importer writes is refused by the reader, and nothing
        // changes on the way through the file.
        const LevelLog reloaded = readLogFile(path).value();
        CHECK(reloaded.malformedLines == 0);
        REQUIRE(reloaded.attempts.size() == result.attempts.size());
        REQUIRE(reloaded.aggregates.size() == result.aggregates.size());
        for (std::size_t i = 0; i < result.attempts.size(); ++i) {
            CHECK(encodeLine(reloaded.attempts[i]) == encodeLine(result.attempts[i]));
        }
        for (std::size_t i = 0; i < result.aggregates.size(); ++i) {
            CHECK(encodeLine(reloaded.aggregates[i]) == encodeLine(result.aggregates[i]));
        }
    }
}

TEST_CASE("an import that was cut short can be run again without doubling records") {
    const auto path = scratchFile("resume");
    const ImportResult result = smallImport();
    {
        // The first try wrote one attempt and part of the next line.
        LogWriter writer;
        REQUIRE(writer.open(path));
        REQUIRE(writer.append(encodeLine(result.attempts[0])));
    }
    {
        std::ofstream out(path, std::ios::binary | std::ios::app);
        out << encodeLine(result.attempts[1]).substr(0, 30);
    }

    LogFile file;
    REQUIRE(file.open(path));
    REQUIRE_FALSE(file.log().hasImport());
    REQUIRE(file.appendImport(result, makeImportMarker(result, Source::DeathTracker, 5000)));

    const LevelLog reloaded = readLogFile(path).value();
    CHECK(reloaded.attempts.size() == 3);
    CHECK(reloaded.aggregates.size() == 1);
    CHECK(reloaded.imports.size() == 1);
    CHECK(reloaded.malformedLines == 1);            // the fragment
    CHECK(file.log().attempts.size() == 3);
}

#if defined(__linux__)

TEST_CASE("the log keeps recording after a write that failed") {
    const auto path = scratchFile("full-disk");
    LogFile file;
    REQUIRE(file.open(path));
    REQUIRE(file.append(test::run(0, 10, Outcome::Died, 1)));

    // A size limit a few bytes past the end of the file cuts the next write
    // short, the way a full disk does.
    std::signal(SIGXFSZ, SIG_IGN);
    rlimit saved{};
    REQUIRE(getrlimit(RLIMIT_FSIZE, &saved) == 0);
    rlimit tight = saved;
    tight.rlim_cur = std::filesystem::file_size(path) + 20;
    REQUIRE(setrlimit(RLIMIT_FSIZE, &tight) == 0);
    const bool written = file.append(test::run(0, 20, Outcome::Died, 2));
    REQUIRE(setrlimit(RLIMIT_FSIZE, &saved) == 0);

    CHECK_FALSE(written);
    CHECK(file.lostAttempts() == 1);
    CHECK(file.log().attempts.size() == 1);

    REQUIRE(file.append(test::run(0, 30, Outcome::Died, 3)));
    CHECK(file.log().attempts.size() == 2);
    file.close();

    const LevelLog onDisk = readLogFile(path).value();
    REQUIRE(onDisk.attempts.size() == 2);
    CHECK(onDisk.attempts[1].endPct == doctest::Approx(30));
    CHECK(onDisk.malformedLines == 1);              // what the failed write left
}

TEST_CASE("a log that exists and cannot be read is not taken for an empty one") {
    // The administrator reads every file, so there is nothing to test as one.
    if (geteuid() == 0) return;

    const auto path = scratchFile("unreadable");
    {
        LogFile file;
        REQUIRE(file.open(path));
        REQUIRE(file.append(test::run(0, 10, Outcome::Died, 1)));
    }
    std::filesystem::permissions(path, std::filesystem::perms::none);

    CHECK_FALSE(readLogFile(path).has_value());
    LogFile file;
    CHECK_FALSE(file.open(path));
    CHECK_FALSE(file.isOpen());

    std::filesystem::permissions(path, std::filesystem::perms::owner_all);
}

#endif

TEST_CASE("the calendar day follows the attempt's own time zone") {
    const std::int64_t lateEvening = 23 * 3'600'000 + 30 * 60'000;   // 23:30 UTC on day 0
    CHECK(localDay(lateEvening, 0) == 0);
    CHECK(localDay(lateEvening, 60) == 1);
    CHECK(localDay(30 * 60'000, -60) == -1);
}
