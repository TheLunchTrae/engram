#include "engram/speed.hpp"

#include <doctest/doctest.h>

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
