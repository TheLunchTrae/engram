#include "engram/recorder.hpp"

#include <doctest/doctest.h>

#include <cmath>

using namespace engram;

namespace {

AttemptRecorder::Start startAt(double x, double pct, std::int64_t timeMs, Mode mode = Mode::Normal) {
    AttemptRecorder::Start start;
    start.mode = mode;
    start.at = {x, pct};
    start.timeMs = timeMs;
    start.tzOffsetMin = 120;
    start.levelLength = 30000;
    start.levelVersion = 3;
    return start;
}

} // namespace

TEST_CASE("a death closes the open attempt with everything the spawn recorded") {
    AttemptRecorder recorder(42, "s1");
    recorder.begin(startAt(3000, 10, 1000, Mode::Practice));
    const auto attempt = recorder.die({9000, 30}, 4500);

    REQUIRE(attempt);
    CHECK(attempt->levelId == 42);
    CHECK(attempt->session == "s1");
    CHECK(attempt->mode == Mode::Practice);
    CHECK(attempt->outcome == Outcome::Died);
    CHECK(attempt->startPct == 10);
    CHECK(attempt->endPct == 30);
    CHECK(attempt->startX == 3000);
    CHECK(attempt->endX == 9000);
    CHECK(attempt->levelLength == 30000);
    CHECK(attempt->levelVersion == 3);
    CHECK(attempt->timeMs == 1000);
    CHECK(attempt->durationMs == 3500);
    CHECK(attempt->tzOffsetMin == 120);
    CHECK(attempt->source == Source::Live);
    CHECK_FALSE(recorder.isOpen());
}

TEST_CASE("events with no attempt open produce nothing") {
    AttemptRecorder recorder(1, "s1");
    CHECK_FALSE(recorder.die({10, 1}, 5));
    CHECK_FALSE(recorder.complete({10, 1}, 5));
    CHECK_FALSE(recorder.abort({10, 1}, 5));

    recorder.begin(startAt(0, 0, 0));
    REQUIRE(recorder.die({600, 2}, 2000));
    // The second player's death, or a death during the end animation.
    CHECK_FALSE(recorder.die({600, 2}, 2001));
    CHECK_FALSE(recorder.complete({600, 2}, 2002));
}

TEST_CASE("a completion always ends at 100 percent") {
    AttemptRecorder recorder(1, "s1");
    recorder.begin(startAt(15000, 50, 0, Mode::StartPos));
    const auto attempt = recorder.complete({29990, 99.97}, 60000);

    REQUIRE(attempt);
    CHECK(attempt->outcome == Outcome::Completed);
    CHECK(attempt->endPct == 100);
    CHECK(attempt->endX == 29990);
}

TEST_CASE("a restart after moving is an aborted attempt") {
    AttemptRecorder recorder(1, "s1");
    recorder.begin(startAt(3000, 10, 0));
    const auto attempt = recorder.abort({4500, 15}, 5000);

    REQUIRE(attempt);
    CHECK(attempt->outcome == Outcome::Aborted);
    CHECK(attempt->endPct == 15);
    CHECK_FALSE(recorder.isOpen());
}

TEST_CASE("respawns without a run in between leave no record") {
    AttemptRecorder recorder(1, "s1");
    // Three checkpoint switches in a row, as from a paused menu: each one
    // respawns the player, who never moves.
    for (const double x : {3000.0, 6000.0, 9000.0}) {
        recorder.begin(startAt(x, x / 300, 0));
        CHECK_FALSE(recorder.abort({x, x / 300}, 9000));
        CHECK_FALSE(recorder.isOpen());
    }
    recorder.begin(startAt(3000, 10, 0));
    CHECK_FALSE(recorder.abort({3000 + AttemptRecorder::kMinAbortTravel / 2, 10}, 100));
}

TEST_CASE("a run that travelled backward is an attempt") {
    AttemptRecorder recorder(1, "s1");
    recorder.begin(startAt(3000, 10, 0));

    CHECK(recorder.abort({2000, 7}, 1000));
}

TEST_CASE("a death without movement is still a death") {
    AttemptRecorder recorder(1, "s1");
    recorder.begin(startAt(3000, 10, 0));
    const auto attempt = recorder.die({3000, 10}, 16);

    REQUIRE(attempt);
    CHECK(attempt->outcome == Outcome::Died);
}

TEST_CASE("flags last for one attempt") {
    AttemptRecorder recorder(1, "s1");
    recorder.flagNoclip(); // nothing open: ignored
    recorder.begin(startAt(0, 0, 0));
    recorder.flagSpeedhack();
    recorder.flagNoclip();
    const auto flagged = recorder.die({600, 2}, 2000);
    REQUIRE(flagged);
    CHECK(flagged->speedhack);
    CHECK(flagged->noclip);

    recorder.begin(startAt(0, 0, 3000));
    const auto clean = recorder.die({600, 2}, 5000);
    REQUIRE(clean);
    CHECK_FALSE(clean->speedhack);
    CHECK_FALSE(clean->noclip);
}

TEST_CASE("a new spawn replaces an attempt that was never closed") {
    AttemptRecorder recorder(1, "s1");
    recorder.begin(startAt(0, 0, 0));
    recorder.flagNoclip();
    recorder.begin(startAt(3000, 10, 1000, Mode::Practice));
    const auto attempt = recorder.die({6000, 20}, 4000);

    REQUIRE(attempt);
    CHECK(attempt->startPct == 10);
    CHECK(attempt->mode == Mode::Practice);
    CHECK_FALSE(attempt->noclip);
}

TEST_CASE("a discarded attempt leaves no record") {
    AttemptRecorder recorder(1, "s1");
    recorder.begin(startAt(0, 0, 0));
    recorder.discard();
    CHECK_FALSE(recorder.isOpen());
    CHECK_FALSE(recorder.die({600, 2}, 2000));
}

TEST_CASE("a clock that steps backward cannot produce a negative duration") {
    AttemptRecorder recorder(1, "s1");
    recorder.begin(startAt(0, 0, 5000));
    const auto attempt = recorder.die({600, 2}, 4000);

    REQUIRE(attempt);
    CHECK(attempt->durationMs == 0);
}

TEST_CASE("every spawn of a session has an ID of its own") {
    AttemptRecorder recorder(1, "s1");
    recorder.begin(startAt(0, 0, 0));
    const auto first = recorder.die({600, 2}, 2000);
    // A respawn that leaves no record still uses up its number.
    recorder.begin(startAt(0, 0, 3000));
    CHECK_FALSE(recorder.abort({0, 0}, 3001));
    recorder.begin(startAt(0, 0, 4000));
    const auto third = recorder.die({600, 2}, 6000);

    REQUIRE(first);
    REQUIRE(third);
    CHECK(first->id == "s1-1");
    CHECK(third->id == "s1-3");
}

TEST_CASE("an attempt that logs clicks keeps its inputs under its own ID") {
    AttemptRecorder recorder(1, "s1");
    AttemptRecorder::Start start = startAt(0, 0, 0, Mode::Practice);
    start.logClicks = true;
    recorder.begin(start);
    Click press;
    press.x = 120;
    Click release = press;
    release.kind.push = false;
    release.x = 150;
    recorder.click(press);
    recorder.click(release);

    // The track can be read while the attempt is still open.
    REQUIRE(recorder.track());
    CHECK(recorder.track()->clicks.size() == 2);

    const auto attempt = recorder.die({600, 2}, 2000);
    REQUIRE(attempt);
    REQUIRE(recorder.track());
    CHECK(recorder.track()->attempt == attempt->id);
    REQUIRE(recorder.track()->clicks.size() == 2);
    CHECK(recorder.track()->clicks[1].kind.push == false);
    CHECK(recorder.track()->clicks[1].x == 150);

    // Inputs after the attempt closed belong to nothing.
    recorder.click(press);
    CHECK(recorder.track()->clicks.size() == 2);

    recorder.begin(start);
    CHECK(recorder.track()->clicks.empty());
    CHECK(recorder.track()->attempt == "s1-2");
}

TEST_CASE("the release that the game begins an attempt with is not in the track") {
    AttemptRecorder recorder(1, "s1");
    AttemptRecorder::Start start = startAt(0, 0, 0, Mode::Practice);
    start.logClicks = true;
    const auto kindsOf = [&](const std::vector<ClickKind>& inputs) {
        recorder.begin(start);
        for (const ClickKind& kind : inputs) recorder.click({.kind = kind});
        std::vector<ClickKind> kept;
        for (const Click& click : recorder.track()->clicks) kept.push_back(click.kind);
        return kept;
    };
    const ClickKind press{true, 1, 1};
    const ClickKind release{false, 1, 1};
    using Kinds = std::vector<ClickKind>;

    CHECK(kindsOf({release, press, release}) == Kinds{press, release});
    // With the button held the game begins with a press instead.
    CHECK(kindsOf({press, release}) == Kinds{press, release});
    // A key that was down since before a restart is let go of after it.
    CHECK(kindsOf({release, release, press}) == Kinds{press});
    CHECK(kindsOf({{false, 1, 2}, release}) == Kinds{{false, 1, 2}, release});
}

TEST_CASE("one bad reading does not cost the track") {
    AttemptRecorder recorder(1, "s1");
    AttemptRecorder::Start start = startAt(0, 0, 0);
    start.logClicks = true;
    recorder.begin(start);
    Click wild;
    wild.pct = 100.01;
    wild.x = std::nan("");
    recorder.click(wild);

    CHECK(readClickLog(encodeLine(*recorder.track())).tracks.size() == 1);
}

TEST_CASE("an attempt that does not log clicks has no track, whatever the one before it did") {
    AttemptRecorder recorder(1, "s1");
    AttemptRecorder::Start logged = startAt(0, 0, 0);
    logged.logClicks = true;
    recorder.begin(logged);
    recorder.begin(startAt(0, 0, 0));
    recorder.click(Click{});

    CHECK_FALSE(recorder.track());
    REQUIRE(recorder.die({600, 2}, 2000));
    CHECK_FALSE(recorder.track());
}

TEST_CASE("a track stops at its limit and says so") {
    AttemptRecorder recorder(1, "s1");
    AttemptRecorder::Start start = startAt(0, 0, 0);
    start.logClicks = true;
    recorder.begin(start);
    for (std::size_t i = 0; i < kMaxTrackClicks; ++i) recorder.click(Click{});
    CHECK_FALSE(recorder.track()->truncated);

    recorder.click(Click{});

    CHECK(recorder.track()->truncated);
    CHECK(recorder.track()->clicks.size() == kMaxTrackClicks);
    // The next attempt starts clean.
    recorder.begin(start);
    CHECK_FALSE(recorder.track()->truncated);
}

TEST_CASE("playback marks the open attempt only") {
    AttemptRecorder recorder(1, "s1");
    recorder.flagPlayback();    // nothing open: ignored
    recorder.begin(startAt(0, 0, 0));
    recorder.flagPlayback();
    const auto played = recorder.die({600, 2}, 2000);
    recorder.begin(startAt(0, 0, 3000));
    const auto own = recorder.die({600, 2}, 5000);

    REQUIRE(played);
    REQUIRE(own);
    CHECK(played->playback);
    CHECK_FALSE(own->playback);
}

TEST_CASE("an attempt carries the seed its spawn was given, and the next one its own") {
    AttemptRecorder recorder(42, "s1");
    AttemptRecorder::Start start = startAt(3000, 10, 1000, Mode::Practice);
    start.seed = {SeedSource::Kept, 77, {}};
    recorder.begin(start);
    const auto kept = recorder.die({9000, 30}, 4500);
    recorder.begin(startAt(3000, 10, 5000, Mode::Practice));
    const auto plain = recorder.die({9000, 30}, 6000);

    REQUIRE(kept);
    CHECK(kept->seed.source == SeedSource::Kept);
    CHECK(kept->seed.state == 77);
    REQUIRE(plain);
    CHECK(plain->seed.source == SeedSource::Game);
    CHECK_FALSE(plain->seed.state);
}
