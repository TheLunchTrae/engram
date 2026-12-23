#include "engram/speed.hpp"

#include <doctest/doctest.h>

#include <cmath>
#include <initializer_list>

using namespace engram;

namespace {

constexpr double kFrame = 1.0 / 60.0;

bool detectedAfter(int frames, double gameSpeed, double expectedWarp) {
    SpeedMonitor monitor;
    for (int i = 0; i < frames; ++i) monitor.sample(kFrame, kFrame * gameSpeed, expectedWarp);
    return monitor.detected();
}

} // namespace

TEST_CASE("game time that keeps pace with real time is not a speedhack") {
    CHECK_FALSE(detectedAfter(600, 1.0, 1.0));
}

TEST_CASE("game time running faster or slower than real time is detected") {
    CHECK(detectedAfter(60, 2.0, 1.0));
    CHECK(detectedAfter(60, 0.5, 1.0));
}

TEST_CASE("the level's own time warp is not a speedhack") {
    CHECK_FALSE(detectedAfter(600, 0.5, 0.5));
    CHECK(detectedAfter(60, 1.0, 0.5));
}

TEST_CASE("a few slow frames are not enough to decide") {
    CHECK_FALSE(detectedAfter(8, 2.0, 1.0));
}

TEST_CASE("a stall discards the samples before it") {
    SpeedMonitor monitor;
    for (int i = 0; i < 11; ++i) monitor.sample(kFrame, kFrame * 2, 1.0);
    monitor.sample(0.5, 0.5, 1.0);
    for (int i = 0; i < 11; ++i) monitor.sample(kFrame, kFrame * 2, 1.0);

    CHECK_FALSE(monitor.detected());
}

TEST_CASE("a detection lasts until the next attempt") {
    SpeedMonitor monitor;
    for (int i = 0; i < 60; ++i) monitor.sample(kFrame, kFrame * 2, 1.0);
    REQUIRE(monitor.detected());

    monitor.clearSamples();
    CHECK(monitor.detected());
    monitor.reset();
    CHECK_FALSE(monitor.detected());
}

TEST_CASE("only the last frames are compared, so a speedhack turned on mid-attempt shows") {
    SpeedMonitor monitor;
    for (int i = 0; i < 600; ++i) monitor.sample(kFrame, kFrame, 1.0);
    for (int i = 0; i < 120; ++i) monitor.sample(kFrame, kFrame * 1.1, 1.0);

    CHECK(monitor.detected());
}

TEST_CASE("a small steady difference is detected, a smaller one is tolerated") {
    CHECK(detectedAfter(120, 1.1, 1.0));
    CHECK_FALSE(detectedAfter(600, 1.04, 1.0));
}

TEST_CASE("a frame in step clears the count of frames out of step") {
    // Game time keeps pace throughout; the expected warp is what moves, so
    // each frame can be put out of step or back in step at will.
    const auto run = [](std::initializer_list<double> expectedWarps) {
        SpeedMonitor monitor;
        for (int i = 0; i < 12; ++i) monitor.sample(kFrame, kFrame, 1.0);
        for (const double warp : expectedWarps) monitor.sample(kFrame, kFrame, warp);
        return monitor.detected();
    };

    CHECK(run({1.1, 1.1, 1.1, 1.1}));
    CHECK_FALSE(run({1.1, 1.1, 1.1, 1.0, 1.1, 1.1, 1.1}));
}

TEST_CASE("a frame with no usable time does not blind the monitor") {
    SpeedMonitor monitor;
    monitor.sample(kFrame, std::nan(""), 1.0);
    monitor.sample(std::nan(""), kFrame, 1.0);
    for (int i = 0; i < 60; ++i) monitor.sample(kFrame, kFrame * 2, 1.0);

    CHECK(monitor.detected());
}

TEST_CASE("frames that took no real time decide nothing") {
    // A clock that does not advance between two frames says nothing about
    // speed; counted, each such frame would look infinitely fast.
    SpeedMonitor monitor;
    for (int i = 0; i < 120; ++i) monitor.sample(0.0, kFrame, 1.0);
    for (int i = 0; i < 120; ++i) monitor.sample(-kFrame, kFrame, 1.0);
    for (int i = 0; i < 120; ++i) monitor.sample(kFrame, kFrame, 1.0);

    CHECK_FALSE(monitor.detected());
}

TEST_CASE("the x speed is the distance over the time of the frames held") {
    TravelSpeed travel;
    CHECK(travel.unitsPerSecond() == 0);
    // 300 units a second at 240 frames a second.
    for (int frame = 0; frame < 5; ++frame) travel.sample(1.0 / 240, 1000 + frame * 1.25);
    CHECK(travel.unitsPerSecond() == 0);      // 17 ms: too short to measure
    for (int frame = 5; frame < 9; ++frame) travel.sample(1.0 / 240, 1000 + frame * 1.25);

    CHECK(travel.unitsPerSecond() == doctest::Approx(300));
}

TEST_CASE("the x speed follows a change of speed once the old frames have left") {
    TravelSpeed travel;
    double x = 0;
    for (int frame = 0; frame < 30; ++frame) travel.sample(kFrame, x += 300 * kFrame);
    for (int frame = 0; frame < 30; ++frame) travel.sample(kFrame, x += 400 * kFrame);

    CHECK(travel.unitsPerSecond() == doctest::Approx(400));
}

TEST_CASE("a stall or a new attempt starts the x speed over") {
    TravelSpeed travel;
    for (int frame = 0; frame < 30; ++frame) travel.sample(kFrame, frame * 5.0);
    REQUIRE(travel.unitsPerSecond() > 0);

    travel.sample(3.0, 5000);       // paused for three seconds
    CHECK(travel.unitsPerSecond() == 0);

    for (int frame = 0; frame < 30; ++frame) travel.sample(kFrame, frame * 5.0);
    travel.reset();
    CHECK(travel.unitsPerSecond() == 0);
}

TEST_CASE("x that falls is no speed") {
    TravelSpeed travel;
    for (int frame = 0; frame < 30; ++frame) travel.sample(kFrame, 1000 - frame * 5.0);

    CHECK(travel.unitsPerSecond() == 0);
}
