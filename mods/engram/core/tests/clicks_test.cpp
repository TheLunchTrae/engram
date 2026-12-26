#include "engram/clicks.hpp"

#include "support.hpp"

#include <doctest/doctest.h>

#include <cmath>
#include <filesystem>
#include <limits>
#include <string>

using namespace engram;

namespace {

std::filesystem::path scratchFile(const char* name) {
    const auto dir = test::scratchDirectory() / "clicks";
    std::filesystem::remove_all(dir / name);
    return dir / name / "clicks.jsonl";
}

Click sampleClick() {
    Click click;
    click.kind = {false, 3, 2};
    click.step = 4812;
    click.timeMs = 20050.125;
    click.x = 12045.5;
    click.y = 315.25;
    click.pct = 43.3712;
    click.songMs = 20413.4;
    click.speed = 311.58;
    return click;
}

std::string lineWith(const std::string& row) {
    return R"({"type":"clicks","v":1,"attempt":"s1-1","clicks":[)" + row + "]}";
}

// The line as a program other than Engram could have written it: the reader
// has a quicker way for Engram's own spelling.
std::string respelled(const std::string& line) {
    return "{ " + line.substr(1);
}

} // namespace

TEST_CASE("a click track survives a round trip through the click log") {
    ClickTrack track;
    track.attempt = "1766473200000-1a2b-7";
    track.truncated = true;
    track.clicks.push_back(sampleClick());
    Click untimed = sampleClick();
    untimed.kind = {true, 1, 1};
    untimed.timeMs.reset();
    track.clicks.push_back(untimed);

    const ClickLog log = readClickLog(encodeLine(track) + "\n");

    REQUIRE(log.tracks.size() == 1);
    CHECK(log.malformedLines == 0);
    const ClickTrack& read = log.tracks[0];
    CHECK(read.attempt == track.attempt);
    CHECK(read.truncated);
    REQUIRE(read.clicks.size() == 2);
    CHECK(read.clicks[0].kind == ClickKind{false, 3, 2});
    CHECK(read.clicks[0].step == 4812);
    CHECK(read.clicks[0].timeMs.value() == doctest::Approx(20050.125));
    CHECK(read.clicks[0].x == doctest::Approx(12045.5));
    CHECK(read.clicks[0].y == doctest::Approx(315.25));
    CHECK(read.clicks[0].pct == doctest::Approx(43.3712));
    CHECK(read.clicks[0].songMs == doctest::Approx(20413.4));
    CHECK(read.clicks[0].speed == doctest::Approx(311.58));
    CHECK(read.clicks[1].kind == ClickKind{true, 1, 1});
    CHECK_FALSE(read.clicks[1].timeMs);
}

TEST_CASE("a track that begins with the game's own release is read without it") {
    ClickTrack track;
    track.attempt = "s1-1";
    const ClickKind press{true, 1, 1};
    for (const ClickKind& kind : {kRespawnRelease, kRespawnRelease, press, kRespawnRelease}) {
        track.clicks.push_back({.kind = kind});
    }
    const std::string line = encodeLine(track);

    // The space sends the line through the JSON parser.
    const ClickLog log = readClickLog(line + "\n " + line);
    REQUIRE(log.tracks.size() == 2);
    for (const ClickTrack& read : log.tracks) {
        REQUIRE(read.clicks.size() == 2);
        CHECK(read.clicks[0].kind == press);
    }
}

TEST_CASE("an attempt without inputs still has a track") {
    ClickTrack track;
    track.attempt = "s1-1";

    const ClickLog log = readClickLog(encodeLine(track));

    REQUIRE(log.tracks.size() == 1);
    CHECK(log.tracks[0].clicks.empty());
    CHECK_FALSE(log.tracks[0].truncated);
}

TEST_CASE("a track's truncated mark is a boolean, and may be left out or null") {
    const auto read = [](const std::string& mark) {
        return readClickLog(R"({"type":"clicks","v":1,"attempt":"s1-1","clicks":[],"truncated":)" + mark + "}");
    };

    REQUIRE(read("true").tracks.size() == 1);
    CHECK(read("true").tracks[0].truncated);
    REQUIRE(read("null").tracks.size() == 1);
    CHECK_FALSE(read("null").tracks[0].truncated);
    CHECK(read(R"("yes")").tracks.empty());
    CHECK(read(R"("yes")").malformedLines == 1);
}

TEST_CASE("a click with a value of the wrong type or out of range spoils its track") {
    const char* good = "[10,1,1,1,null,100.5,15,3.2,1200,311.6]";
    const char* bad[] = {
        "[10,1,1,1,null,100.5,15,3.2,1200]",            // a column short
        "[10,1,1,1,null,100.5,15,3.2,1200,311.6,0]",    // a column too many
        "[-1,1,1,1,null,100.5,15,3.2,1200,311.6]",      // step
        "[10.5,1,1,1,null,100.5,15,3.2,1200,311.6]",
        "[10,2,1,1,null,100.5,15,3.2,1200,311.6]",      // push is 0 or 1
        "[10,1,0,1,null,100.5,15,3.2,1200,311.6]",      // button
        "[10,1,4,1,null,100.5,15,3.2,1200,311.6]",
        "[10,1,1,3,null,100.5,15,3.2,1200,311.6]",      // player
        "[10,1,1,1,\"soon\",100.5,15,3.2,1200,311.6]",  // timestamp
        "[10,1,1,1,null,\"x\",15,3.2,1200,311.6]",      // x
        "[10,1,1,1,null,100.5,15,101,1200,311.6]",      // percent
        "[10,1,1,1,null,100.5,15,3.2,1200,-1]",         // speed
        "[4294967296,1,1,1,null,100.5,15,3.2,1200,311.6]",
        "[18446744073709551615,1,1,1,null,100.5,15,3.2,1200,311.6]",
        "[010,1,1,1,null,100.5,15,3.2,1200,311.6]",     // not JSON
        "[10,1,1,1,null,100.,15,3.2,1200,311.6]",
        "[10,1,1,1,null,-,15,3.2,1200,311.6]",
        "[10,1,1,1,null,100.5,15,3.2,1200,311.6],",
        "{\"step\":10}",
    };

    ClickLog log = readClickLog(lineWith(good));
    REQUIRE(log.tracks.size() == 1);
    CHECK(log.malformedLines == 0);

    for (const char* row : bad) {
        CAPTURE(row);
        for (const std::string& line : {lineWith(row), respelled(lineWith(row))}) {
            log = readClickLog(line);
            CHECK(log.tracks.empty());
            CHECK(log.malformedLines == 1);
        }
    }
}

TEST_CASE("a click reads the same however its line is spelled") {
    const char* rows[] = {
        "[4812,1,1,1,20050.125,12045.5,315.25,43.3712,20413.4,311.58]",
        "[4294967295,0,3,2,null,-999999999999.999,-0.001,100,-0.1,0]",
        "[0,1,2,1,-1000,0,-0,0.00001,1200,311]",
        "[7,1,1,1,0.0,1000000000000,0.1,99.99999,83451.9,10000000]",
        "[7,1,1,1,1e2,1.5E3,123456789.12345678901,1e-05,2.5e+1,311.58]",    // numbers Engram does not write
    };
    for (const char* row : rows) {
        CAPTURE(row);
        const ClickLog plain = readClickLog(lineWith(row));
        const ClickLog other = readClickLog(respelled(lineWith(row)));
        REQUIRE(plain.tracks.size() == 1);
        REQUIRE(other.tracks.size() == 1);
        const Click& a = plain.tracks[0].clicks[0];
        const Click& b = other.tracks[0].clicks[0];
        CHECK(a.kind == b.kind);
        CHECK(a.step == b.step);
        CHECK(a.timeMs == b.timeMs);
        CHECK(a.x == b.x);
        CHECK(a.y == b.y);
        CHECK(a.pct == b.pct);
        CHECK(a.songMs == b.songMs);
        CHECK(a.speed == b.speed);
    }

    // The parts of a line in another order, with one of another program's.
    const ClickLog log = readClickLog(
        R"({"clicks":[[10,1,1,1,null,100.5,15,3.2,1200,311.6]],"note":[{}],"attempt":"s1-1","v":1,"type":"clicks"})"
    );
    REQUIRE(log.tracks.size() == 1);
    CHECK(log.tracks[0].attempt == "s1-1");
    CHECK(log.tracks[0].clicks[0].x == 100.5);
}

TEST_CASE("a track of more clicks than a track holds is refused") {
    ClickTrack track;
    track.attempt = "s1-1";
    track.clicks.assign(kMaxTrackClicks, sampleClick());
    CHECK(readClickLog(encodeLine(track)).tracks.size() == 1);

    track.clicks.push_back(sampleClick());
    CHECK(readClickLog(encodeLine(track)).tracks.empty());
}

TEST_CASE("lines the click log reader does not understand are counted and skipped") {
    ClickTrack track;
    track.attempt = "s1-1";
    const std::string text = "not json\n"
        R"({"type":"attempt","v":1})" "\n"
        R"({"type":"clicks","v":2,"attempt":"s1-1","clicks":[]})" "\n"
        R"({"type":"clicks","v":1,"attempt":"","clicks":[]})" "\n"
        R"({"type":"clicks","v":1,"attempt":"s1-1"})" "\n"
        "\n"
        + encodeLine(track) + "\n";

    const ClickLog log = readClickLog(text);

    CHECK(log.tracks.size() == 1);
    CHECK(log.malformedLines == 5);
}

TEST_CASE("readings from the game that the click log cannot hold are brought into range") {
    Click wild;
    wild.kind = {true, 7, 0};
    wild.step = -5;
    wild.timeMs = std::numeric_limits<double>::infinity();
    wild.x = std::nan("");
    wild.y = -std::numeric_limits<double>::infinity();
    wild.pct = 140;
    wild.songMs = std::nan("");
    wild.speed = -3;

    ClickTrack track;
    track.attempt = "s1-1";
    track.clicks = {storable(wild), storable(sampleClick())};
    const ClickLog log = readClickLog(encodeLine(track));

    // The track is kept, and the click the game read properly is as it was.
    REQUIRE(log.tracks.size() == 1);
    const Click& read = log.tracks[0].clicks[0];
    CHECK(read.kind == ClickKind{true, 3, 1});
    CHECK(read.step == 0);
    CHECK_FALSE(read.timeMs);
    CHECK(read.x == 0);
    CHECK(read.pct == 100);
    CHECK(read.speed == 0);
    CHECK(log.tracks[0].clicks[1].x == doctest::Approx(12045.5));
    CHECK(log.tracks[0].clicks[1].timeMs.value() == doctest::Approx(20050.125));
}

TEST_CASE("a click file holds in memory what a reload reads back") {
    const auto path = scratchFile("reload");
    ClickTrack first;
    first.attempt = "s1-1";
    first.clicks.push_back(sampleClick());
    ClickTrack second;
    second.attempt = "s1-2";

    ClickFile file;
    CHECK_FALSE(file.append(first));        // closed
    REQUIRE(file.open(path));
    CHECK(file.log().tracks.empty());
    REQUIRE(file.append(first));
    REQUIRE(file.append(second));
    REQUIRE(file.log().tracks.size() == 2);
    // Memory holds the rounded values of the file, not the ones passed in.
    const double x = file.log().tracks[0].clicks[0].x;
    file.close();
    CHECK(file.log().tracks.empty());

    ClickFile reopened;
    REQUIRE(reopened.open(path));
    REQUIRE(reopened.log().tracks.size() == 2);
    CHECK(reopened.log().tracks[0].attempt == "s1-1");
    CHECK(reopened.log().tracks[0].clicks[0].x == x);
    CHECK(reopened.log().tracks[1].attempt == "s1-2");
}

TEST_CASE("a track the reader would refuse is not written") {
    const auto path = scratchFile("refused");
    ClickFile file;
    REQUIRE(file.open(path));

    ClickTrack nameless;
    CHECK_FALSE(file.append(nameless));
    ClickTrack outOfRange;
    outOfRange.attempt = "s1-1";
    outOfRange.clicks.push_back(sampleClick());
    outOfRange.clicks.back().pct = 250;
    CHECK_FALSE(file.append(outOfRange));

    file.close();
    CHECK(readClickLogFile(path)->tracks.empty());
    CHECK(readClickLogFile(path)->malformedLines == 0);
}

#if defined(__linux__)

TEST_CASE("a click track that could not be written is not in memory either, and the next one is written") {
    const auto path = scratchFile("full-disk");
    ClickFile file;
    REQUIRE(file.open(path));
    ClickTrack track;
    track.attempt = "s1-1";
    bool written = true;
    {
        const test::FileSizeLimit limit(5);
        written = file.append(track);
    }
    CHECK_FALSE(written);
    CHECK(file.log().tracks.empty());

    track.attempt = "s1-2";
    REQUIRE(file.append(track));
    const ClickLog onDisk = readClickLogFile(path).value();
    REQUIRE(onDisk.tracks.size() == 1);
    CHECK(onDisk.tracks[0].attempt == "s1-2");
}

#endif

TEST_CASE("a missing click log reads as empty and a directory in its place does not") {
    const auto path = scratchFile("missing");
    const auto missing = readClickLogFile(path);
    REQUIRE(missing);
    CHECK(missing->tracks.empty());

    std::filesystem::create_directories(path);
    CHECK_FALSE(readClickLogFile(path));
    ClickFile file;
    CHECK_FALSE(file.open(path));
    CHECK_FALSE(file.isOpen());
}

TEST_CASE("queued inputs give their timestamps to the inputs the game applies, in queue order") {
    const ClickKind press{true, 1, 1};
    const ClickKind release{false, 1, 1};
    QueuedStamps stamps;
    stamps.add(press, 10.0);
    stamps.add(release, 10.5);
    stamps.add(press, 11.0);

    CHECK(stamps.take(press).value() == 10.0);
    CHECK(stamps.take(press).value() == 11.0);
    CHECK(stamps.take(release).value() == 10.5);
    // Each timestamp is one input's, and an input that was not queued has none.
    CHECK_FALSE(stamps.take(press).has_value());
    CHECK_FALSE(stamps.take(ClickKind{true, 1, 2}).has_value());

    stamps.add(press, 12.0);
    stamps.clear();
    CHECK_FALSE(stamps.take(press).has_value());

    // The next batch starts afresh in the places the last one used.
    stamps.add(press, 13.0);
    CHECK(stamps.take(press).value() == 13.0);
}

TEST_CASE("more queued inputs than the store holds leave the rest without a timestamp") {
    const ClickKind press{true, 1, 1};
    QueuedStamps stamps;
    for (int i = 0; i < 40; ++i) stamps.add(press, i);

    int taken = 0;
    while (stamps.take(press)) ++taken;

    CHECK(taken == 32);
}

TEST_CASE("an input moves the second player only in a two-player level in dual mode") {
    const ClickKind second{true, 1, 2};

    CHECK(playerMoved(second, true, true) == 2);
    // Outside dual mode the second player is not in the level.
    CHECK(playerMoved(second, true, false) == 1);
    // Without two-player mode both players take every input.
    CHECK(playerMoved(second, false, true) == 1);
    CHECK(playerMoved(ClickKind{true, 1, 1}, true, true) == 1);
}

TEST_CASE("a timestamp counts from the spawn unless it comes from another clock") {
    CHECK(sinceSpawnMs(100.25, 100.0).value() == doctest::Approx(250.0));
    // An input queued just before the respawn is this attempt's.
    CHECK(sinceSpawnMs(99.5, 100.0).value() == doctest::Approx(-500.0));
    CHECK_FALSE(sinceSpawnMs(98.0, 100.0).has_value());
    CHECK(sinceSpawnMs(100.0 + 3600.0, 100.0).has_value());
    CHECK_FALSE(sinceSpawnMs(100.0 + 90'000.0, 100.0).has_value());
}
