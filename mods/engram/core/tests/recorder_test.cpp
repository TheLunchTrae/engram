#include "engram/recorder.hpp"

#include <doctest/doctest.h>

using namespace engram;

namespace {

AttemptRecorder::Start startAt(double x, double pct, std::int64_t timeMs, Mode mode = Mode::Normal) {
    AttemptRecorder::Start start;
    start.mode = mode;
    start.at = {x, pct};
    start.timeMs = timeMs;
    start.tzOffsetMin = 120;
    start.levelLength = 30000;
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

TEST_CASE("a clock that steps backwards cannot produce a negative duration") {
    AttemptRecorder recorder(1, "s1");
    recorder.begin(startAt(0, 0, 5000));
    const auto attempt = recorder.die({600, 2}, 4000);

    REQUIRE(attempt);
    CHECK(attempt->durationMs == 0);
}
