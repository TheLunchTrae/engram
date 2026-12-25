#include "engram/log.hpp"

#include "support.hpp"

#include <doctest/doctest.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>

#if defined(__linux__)
#include <csignal>
#include <sys/resource.h>
#include <unistd.h>
#endif

using namespace engram;

namespace {

std::filesystem::path scratchFile(const char* name) {
    const auto dir = test::scratchDirectory() / "log";
    std::filesystem::remove_all(dir / name);
    return dir / name / "nested" / "attempts.jsonl";
}

std::string lastLine(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::string line;
    std::string last;
    while (std::getline(in, line)) {
        if (!line.empty()) last = line;
    }
    return last;
}

} // namespace

TEST_CASE("an attempt survives a round trip through the log") {
    Attempt attempt;
    attempt.levelId = 4284013;
    attempt.id = "1766473200000-1a2b-12";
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
    attempt.levelVersion = 4;
    attempt.speedhack = true;
    attempt.playback = true;

    LevelLog log;
    decodeLine(encodeLine(attempt), log);

    REQUIRE(log.attempts.size() == 1);
    const Attempt& read = log.attempts[0];
    CHECK(read.levelId == attempt.levelId);
    CHECK(read.id == attempt.id);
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
    CHECK(read.levelVersion == 4);
    CHECK(read.speedhack);
    CHECK_FALSE(read.noclip);
    CHECK(read.playback);
    CHECK(read.source == Source::Live);
}

TEST_CASE("an attempt record without an ID or a playback mark is the player's own run without a name") {
    LevelLog log;
    decodeLine(R"({"type":"attempt","v":1,"t":1000,"outcome":"died","start_pct":0,"end_pct":10})", log);

    REQUIRE(log.attempts.size() == 1);
    CHECK(log.attempts[0].id.empty());
    CHECK_FALSE(log.attempts[0].playback);
    CHECK(log.attempts[0].counted(false));
}

TEST_CASE("an attempt's ID and playback mark are written only when it has them") {
    Attempt plain;
    plain.outcome = Outcome::Died;
    Attempt marked = plain;
    marked.id = "1766473200000-7";
    marked.playback = true;

    const std::string without = encodeLine(plain);
    const std::string with = encodeLine(marked);

    CHECK(without.find("\"id\"") == std::string::npos);
    CHECK(without.find("\"playback\"") == std::string::npos);
    CHECK(with.find("\"id\":\"1766473200000-7\"") != std::string::npos);
    CHECK(with.find("\"playback\":true") != std::string::npos);
}

TEST_CASE("an attempt's seed survives the log with every digit, and what set it") {
    Attempt attempt = test::run(40, 55, Outcome::Died, 1000);
    // Past 2^53, where a number held as a double is rounded.
    attempt.seed = {SeedSource::Case, 18'446'744'073'709'551'615ull, "Left path"};

    const std::string line = encodeLine(attempt);
    CHECK(line.find(R"("seed":"18446744073709551615")") != std::string::npos);

    LevelLog log;
    decodeLine(line, log);
    REQUIRE(log.attempts.size() == 1);
    CHECK(log.attempts[0].seed.source == SeedSource::Case);
    CHECK(log.attempts[0].seed.state == 18'446'744'073'709'551'615ull);
    CHECK(log.attempts[0].seed.caseName == "Left path");
    CHECK(log.attempts[0].seed.fixed());
}

TEST_CASE("a line from before seeds were logged is an attempt on the game's own seed") {
    LevelLog log;
    decodeLine(R"({"type":"attempt","v":1,"t":1000,"outcome":"died","start_pct":0,"end_pct":10})", log);

    REQUIRE(log.attempts.size() == 1);
    CHECK(log.attempts[0].seed.source == SeedSource::Game);
    CHECK_FALSE(log.attempts[0].seed.state);
    CHECK(log.attempts[0].countedInStatistics(false));
}

TEST_CASE("an attempt's seed fields are written only when there is something to say") {
    Attempt plain = test::run(0, 10, Outcome::Died, 1000);
    Attempt read = plain;
    read.seed.state = 7;
    Attempt kept = read;
    kept.seed.source = SeedSource::Kept;

    const std::string none = encodeLine(plain);
    CHECK(none.find("\"seed") == std::string::npos);
    CHECK(none.find("\"case\"") == std::string::npos);
    // A seed that Engram only read is the game's own, which is not spelled out.
    CHECK(encodeLine(read).find(R"("seed":"7")") != std::string::npos);
    CHECK(encodeLine(read).find("\"seed_from\"") == std::string::npos);
    CHECK(encodeLine(kept).find(R"("seed_from":"kept")") != std::string::npos);
    CHECK(encodeLine(kept).find("\"case\"") == std::string::npos);
}

TEST_CASE("a seed the reader cannot hold spoils its line") {
    const std::string head = R"({"type":"attempt","v":1,"t":1000,"outcome":"died","start_pct":0,"end_pct":10,)";
    const std::string fields[] = {
        R"("seed":7})",                         // a number, which a reader may have rounded
        R"("seed":"18446744073709551616"})",    // one past 64 bits
        R"("seed":"-1"})",
        R"("seed":"0x1f"})",
        R"("seed":""})",
        R"("seed":"7","seed_from":"dice"})",
        R"("seed":"7","seed_from":"case","case":3})",
    };
    for (const std::string& field : fields) {
        CAPTURE(field);
        LevelLog log;
        decodeLine(head + field, log);
        CHECK(log.attempts.empty());
        CHECK(log.malformedLines == 1);
    }

    LevelLog log;
    decodeLine(head + R"("seed":"18446744073709551615","seed_from":"lab"})", log);
    REQUIRE(log.attempts.size() == 1);
    CHECK(log.attempts[0].seed.source == SeedSource::Lab);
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
    const std::string text =
        good + "\n"
        "\n"
        "{\"type\":\"attempt\",\"v\":1,\"start_pct\":0,\n"                       // torn
        "{\"type\":\"attempt\",\"v\":99,\"t\":5,\"start_pct\":0,\"end_pct\":1,\"outcome\":\"died\"}\n"
        "{\"type\":\"attempt\",\"v\":1,\"t\":5,\"start_pct\":0,\"end_pct\":1,\"outcome\":\"exploded\"}\n"
        "{\"type\":\"mystery\",\"v\":1}\n"
        + good;                                 // the last line has no newline yet

    const LevelLog log = readLog(text);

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
    // The start of the year 3000 and the millisecond after it: the bound
    // keeps the arithmetic on days from overflowing.
    CHECK(reads("\"t\":32503680000000,\"start_pct\":0,\"end_pct\":1,\"outcome\":\"died\""));
    CHECK_FALSE(reads("\"t\":32503680000001,\"start_pct\":0,\"end_pct\":1,\"outcome\":\"died\""));

    const std::string valid = "\"t\":5,\"start_pct\":0,\"end_pct\":1,\"outcome\":\"died\",";
    CHECK(reads((valid + "\"tz\":-720,\"dur_ms\":0,\"pct_res\":1,\"level_id\":-3").c_str()));
    CHECK_FALSE(reads((valid + "\"tz\":2000").c_str()));
    CHECK_FALSE(reads((valid + "\"dur_ms\":-1").c_str()));
    CHECK_FALSE(reads((valid + "\"pct_res\":101").c_str()));
    // Too large for a signed number: read as one, it would come out negative.
    CHECK_FALSE(reads((valid + "\"level_id\":18446744073709551615").c_str()));
    // A position is absent for an imported attempt, which is not a wrong type.
    CHECK(reads((valid + "\"start_x\":null").c_str()));
    CHECK(reads((valid + "\"end_x\":1e12,\"level_len\":1e12").c_str()));
    CHECK_FALSE(reads((valid + "\"end_x\":1.1e12").c_str()));
    CHECK_FALSE(reads((valid + "\"level_len\":1.1e12").c_str()));
    CHECK_FALSE(reads((valid + "\"level_len\":-1").c_str()));
    CHECK(reads((valid + "\"level_version\":1").c_str()));
    CHECK_FALSE(reads((valid + "\"level_version\":0").c_str()));
    CHECK_FALSE(reads((valid + "\"level_version\":2147483648").c_str()));

    LevelLog log;
    decodeLine("{\"type\":\"attempt\",\"v\":1.9,\"t\":5,\"start_pct\":0,\"end_pct\":1,\"outcome\":\"died\"}", log);
    decodeLine("{\"type\":\"aggregate\",\"v\":1,\"start_pct\":0,\"end_pct\":1,\"outcome\":\"died\",\"count\":0}", log);
    decodeLine(
        "{\"type\":\"aggregate\",\"v\":1,\"start_pct\":0,\"end_pct\":1,\"outcome\":\"died\",\"count\":1000000001}", log
    );
    CHECK(log.attempts.empty());
    CHECK(log.aggregates.empty());
    CHECK(log.malformedLines == 3);

    decodeLine(
        "{\"type\":\"aggregate\",\"v\":1,\"start_pct\":0,\"end_pct\":1,\"outcome\":\"died\",\"count\":1000000000}", log
    );
    CHECK(log.aggregates.size() == 1);

    // An import line counts things: none of its counts is negative or larger
    // than a count can be.
    for (const char* count : {"attempts", "aggregates", "aggregate_runs", "skipped_cheated", "skipped_overlap",
                              "skipped_invalid"}) {
        CAPTURE(std::string(count));
        const std::string marker = std::string("{\"type\":\"import\",\"v\":1,\"t\":5,\"source\":\"gd-native\",\"") + count;
        LevelLog read;
        decodeLine(marker + "\":-1}", read);
        decodeLine(marker + "\":2147483648}", read);
        CHECK(read.imports.empty());
        decodeLine(marker + "\":2147483647}", read);
        CHECK(read.imports.size() == 1);
    }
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

TEST_CASE("something that is not a file in the log's place is not an empty log") {
    const auto path = scratchFile("directory");
    std::filesystem::create_directories(path);

    CHECK_FALSE(readLogFile(path).has_value());
    LogFile file;
    CHECK_FALSE(file.open(path));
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

TEST_CASE("an import is written with its marker last and reads back whole") {
    const auto path = scratchFile("import");
    ImportResult result = smallImport();
    result.skippedInvalid = 4;

    LogFile file;
    REQUIRE(file.open(path));
    REQUIRE(file.appendImport(result, makeImportMarker(result, Source::DeathTracker, 5000)));

    CHECK(file.log().hasImport());
    const LevelLog reloaded = readLogFile(path).value();
    CHECK(reloaded.attempts.size() == 3);
    CHECK(reloaded.aggregates.size() == 1);
    REQUIRE(reloaded.imports.size() == 1);
    CHECK(reloaded.imports[0].attempts == 3);
    CHECK(reloaded.imports[0].skippedInvalid == 4);
    CHECK(reloaded.malformedLines == 0);
    // The marker says the import is whole, so nothing may follow it.
    CHECK(lastLine(path).find("\"type\":\"import\"") != std::string::npos);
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

    for (const ImportResult& result : {importDeathTracker(deathTracker, 77, {}), importNative(native, 77)}) {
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

TEST_CASE("a second try of an import leaves out what the first one wrote") {
    const auto path = scratchFile("resume");
    ImportResult result = smallImport();
    result.attempts.push_back(result.attempts[0]);      // two runs in one second, same percents
    {
        // The first try wrote one attempt, the aggregate and part of a line.
        LogWriter writer;
        REQUIRE(writer.open(path));
        REQUIRE(writer.append(encodeLine(result.attempts[0])));
        REQUIRE(writer.append(encodeLine(result.aggregates[0])));
    }
    {
        std::ofstream out(path, std::ios::binary | std::ios::app);
        out << encodeLine(result.attempts[1]).substr(0, 30);
    }
    // By the second try the computer's time zone has changed and the source
    // counts three more runs.
    for (auto& attempt : result.attempts) attempt.tzOffsetMin = 120;
    result.aggregates[0].count = 215;

    LogFile file;
    REQUIRE(file.open(path));
    REQUIRE_FALSE(file.log().hasImport());
    REQUIRE(file.appendImport(result, makeImportMarker(result, Source::DeathTracker, 5000)));

    const LevelLog reloaded = readLogFile(path).value();
    CHECK(reloaded.attempts.size() == 4);
    REQUIRE(reloaded.aggregates.size() == 1);
    CHECK(reloaded.aggregates[0].count == 212);
    CHECK(reloaded.imports.size() == 1);
    CHECK(reloaded.malformedLines == 1);            // the fragment
    CHECK(file.log().attempts.size() == 4);
    CHECK(file.log().aggregates.size() == 1);
}

TEST_CASE("an import begun from one source is not finished from another") {
    const auto path = scratchFile("resume-other-source");
    const ImportResult begun = smallImport();
    {
        LogWriter writer;
        REQUIRE(writer.open(path));
        REQUIRE(writer.append(encodeLine(begun.attempts[0])));
    }
    NativeData native;
    native.deathsPerPercent = "12,3";
    const ImportResult other = importNative(native, 1);

    LogFile file;
    REQUIRE(file.open(path));
    CHECK_FALSE(file.appendImport(other, makeImportMarker(other, Source::GdNative, 5000)));
    CHECK(readLogFile(path).value().aggregates.empty());
    CHECK_FALSE(file.log().hasImport());

    CHECK(file.appendImport(begun, makeImportMarker(begun, Source::DeathTracker, 5000)));
    CHECK(readLogFile(path).value().attempts.size() == 3);
}

TEST_CASE("an import whose marker the reader would refuse is not written") {
    // The marker is what closes an import: written unreadable, the records
    // would be in the log and the import would stay open for good.
    const auto path = scratchFile("refused-marker");
    const ImportResult result = smallImport();
    LogFile file;
    REQUIRE(file.open(path));

    CHECK_FALSE(file.appendImport(result, makeImportMarker(result, Source::DeathTracker, -5)));
    CHECK(std::filesystem::file_size(path) == 0);
    CHECK(file.log().attempts.empty());

    CHECK(file.appendImport(result, makeImportMarker(result, Source::DeathTracker, 5)));
}

TEST_CASE("an imported record the reader would refuse is left out and the rest is written") {
    const auto path = scratchFile("refused-import");
    ImportResult result = smallImport();
    result.attempts[0].timeMs = -5;
    LogFile file;
    REQUIRE(file.open(path));

    REQUIRE(file.appendImport(result, makeImportMarker(result, Source::DeathTracker, 5000)));

    const LevelLog reloaded = readLogFile(path).value();
    CHECK(reloaded.malformedLines == 0);
    CHECK(reloaded.attempts.size() == 2);
}

TEST_CASE("a record the reader would refuse is not written") {
    const auto path = scratchFile("refused");
    LogFile file;
    CHECK_FALSE(file.append(test::run(0, 10, Outcome::Died, 1)));       // not open: nothing was lost
    CHECK(file.lostAttempts() == 0);

    REQUIRE(file.open(path));
    Attempt offTheMap = test::run(0, 10, Outcome::Died, 1);
    offTheMap.startX = 5e12;

    CHECK_FALSE(file.append(offTheMap));
    CHECK(file.lostAttempts() == 1);
    CHECK(file.log().attempts.empty());
    CHECK(std::filesystem::file_size(path) == 0);
}

#if defined(__linux__)

namespace {

// While it lives, no file may grow past `bytes`: a write that would is cut
// short there, the way a full disk cuts it.
class FileSizeLimit {
public:
    explicit FileSizeLimit(std::uintmax_t bytes) {
        m_handler = std::signal(SIGXFSZ, SIG_IGN);
        REQUIRE(getrlimit(RLIMIT_FSIZE, &m_saved) == 0);
        rlimit tight = m_saved;
        tight.rlim_cur = bytes;
        REQUIRE(setrlimit(RLIMIT_FSIZE, &tight) == 0);
    }
    ~FileSizeLimit() {
        setrlimit(RLIMIT_FSIZE, &m_saved);
        std::signal(SIGXFSZ, m_handler);
    }
    FileSizeLimit(const FileSizeLimit&) = delete;
    FileSizeLimit& operator=(const FileSizeLimit&) = delete;

private:
    rlimit m_saved{};
    void (*m_handler)(int) = SIG_DFL;
};

} // namespace

TEST_CASE("the log keeps recording after a write that failed") {
    // The failed write gets nothing into the file, or its first 20 bytes.
    for (const std::uintmax_t room : {0u, 20u}) {
        CAPTURE(room);
        const auto path = scratchFile("full-disk");
        LogFile file;
        REQUIRE(file.open(path));
        REQUIRE(file.append(test::run(0, 10, Outcome::Died, 1)));

        bool written = true;
        {
            const FileSizeLimit limit(std::filesystem::file_size(path) + room);
            written = file.append(test::run(0, 20, Outcome::Died, 2));
        }
        CHECK_FALSE(written);
        CHECK(file.lostAttempts() == 1);
        CHECK(file.log().attempts.size() == 1);

        REQUIRE(file.append(test::run(0, 30, Outcome::Died, 3)));
        CHECK(file.log().attempts.size() == 2);
        file.close();

        // The lost attempt is not on disk either: nothing the failed write
        // kept back is written behind it later.
        const LevelLog onDisk = readLogFile(path).value();
        REQUIRE(onDisk.attempts.size() == 2);
        CHECK(onDisk.attempts[1].endPct == doctest::Approx(30));
        CHECK(onDisk.malformedLines == (room > 0 ? 1 : 0));
    }
}

TEST_CASE("an import that fails part way leaves memory equal to the file and can be finished") {
    const auto path = scratchFile("import-full-disk");
    const ImportResult result = smallImport();
    const ImportMarker marker = makeImportMarker(result, Source::DeathTracker, 5000);
    LogFile file;
    REQUIRE(file.open(path));
    REQUIRE(file.append(test::run(0, 10, Outcome::Died, 9000)));

    bool written = true;
    {
        // Room for the first imported attempt and part of the second.
        const FileSizeLimit limit(
            std::filesystem::file_size(path) + encodeLine(result.attempts[0]).size() + 40
        );
        written = file.appendImport(result, marker);
    }
    CHECK_FALSE(written);
    CHECK_FALSE(file.log().hasImport());
    CHECK(file.log().attempts.size() == readLogFile(path).value().attempts.size());
    CHECK(file.log().attempts.size() == 2);

    REQUIRE(file.appendImport(result, marker));
    const LevelLog onDisk = readLogFile(path).value();
    CHECK(onDisk.attempts.size() == 4);
    CHECK(onDisk.aggregates.size() == 1);
    CHECK(onDisk.imports.size() == 1);
    CHECK(file.log().attempts.size() == 4);
    CHECK(file.log().aggregates.size() == 1);
}

TEST_CASE("an import whose last newline did not fit is whole") {
    const auto path = scratchFile("import-one-byte-short");
    const ImportResult result = smallImport();
    const ImportMarker marker = makeImportMarker(result, Source::DeathTracker, 5000);
    std::uintmax_t bytes = encodeLine(marker).size();
    for (const auto& attempt : result.attempts) bytes += encodeLine(attempt).size() + 1;
    for (const auto& aggregate : result.aggregates) bytes += encodeLine(aggregate).size() + 1;

    LogFile file;
    REQUIRE(file.open(path));
    bool written = false;
    {
        const FileSizeLimit limit(bytes);
        written = file.appendImport(result, marker);
    }

    // The marker is in the file, so the import is done and must say so.
    CHECK(written);
    CHECK(file.log().hasImport());
    CHECK(readLogFile(path).value().imports.size() == 1);
}

// The administrator reads every file, so these have nothing to test as one.
TEST_CASE("an import that fails and cannot be read back closes the log" * doctest::skip(geteuid() == 0)) {
    const auto path = scratchFile("import-lost-sight");
    const ImportResult result = smallImport();
    LogFile file;
    REQUIRE(file.open(path));
    REQUIRE(file.append(test::run(0, 10, Outcome::Died, 9000)));
    // The file stays open for writing and can no longer be read.
    std::filesystem::permissions(path, std::filesystem::perms::owner_write);

    bool written = true;
    {
        const FileSizeLimit limit(std::filesystem::file_size(path) + 40);
        written = file.appendImport(result, makeImportMarker(result, Source::DeathTracker, 5000));
    }
    std::filesystem::permissions(path, std::filesystem::perms::owner_all);

    // Part of the import is in the file and memory cannot say which part, so
    // the log does not go on as if it knew.
    CHECK_FALSE(written);
    CHECK_FALSE(file.isOpen());
}

TEST_CASE("a log that exists and cannot be read is not taken for an empty one" * doctest::skip(geteuid() == 0)) {
    const auto path = scratchFile("unreadable");
    {
        LogFile file;
        REQUIRE(file.open(path));
        REQUIRE(file.append(test::run(0, 10, Outcome::Died, 1)));
    }
    // Writable, so that only the reading can be what refuses the file.
    std::filesystem::permissions(path, std::filesystem::perms::owner_write);

    CHECK_FALSE(readLogFile(path).has_value());
    LogFile file;
    CHECK_FALSE(file.open(path));
    CHECK_FALSE(file.isOpen());

    std::filesystem::permissions(path, std::filesystem::perms::owner_all);
}

#endif

TEST_CASE("a practice day starts at five in the morning of the attempt's own time zone") {
    constexpr std::int64_t hour = 3'600'000;
    CHECK(practiceDay(5 * hour - 1, 0) == -1);
    CHECK(practiceDay(5 * hour, 0) == 0);
    CHECK(practiceDay(24 * hour + 5 * hour - 1, 0) == 0);

    const std::int64_t earlyMorning = 4 * hour + 30 * 60'000;        // 04:30 UTC on day 0
    CHECK(practiceDay(earlyMorning, 60) == 0);
    CHECK(practiceDay(earlyMorning, -60) == -1);
}
