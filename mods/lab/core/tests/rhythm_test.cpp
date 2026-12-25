#include "lab/rhythm.hpp"

#include "support.hpp"

#include <doctest/doctest.h>

#include <cmath>
#include <vector>

using namespace engram;
using namespace engram::lab;
using namespace engram::lab::test;

namespace {

// Presses on a beat every `periodMs` from 1 000 ms on, each off it by a few
// milliseconds as a player's are. `everyNth` keeps only some of the beats.
std::vector<double> pressesOn(double periodMs, int count, int everyNth = 1) {
    std::vector<double> times;
    const double off[] = {0, 3, -4, 2, -1, 5, -3, 1};
    for (int i = 0; i < count; ++i) times.push_back(1000 + periodMs * i * everyNth + off[i % 8]);
    return times;
}

// Presses that keep no beat: the gaps between them never repeat.
std::vector<double> scattered(int count) {
    std::vector<double> times;
    double at = 1000;
    for (int i = 0; i < count; ++i) {
        at += 230 + 197.0 * std::fmod(i * 0.618034, 1.0);
        times.push_back(at);
    }
    return times;
}

} // namespace

TEST_CASE("presses that keep a beat give that beat, and a click is on it or off it") {
    const auto beat = findBeat(pressesOn(400, 24));

    REQUIRE(beat.has_value());
    CHECK(beat->periodMs == doctest::Approx(400).epsilon(0.001));
    CHECK(onBeat(*beat, 1000 + 400 * 30));
    CHECK(onBeat(*beat, 1000 + 400 * 30 + 15));
    CHECK_FALSE(onBeat(*beat, 1000 + 400 * 30 + 200));
    CHECK_FALSE(onBeat(*beat, 1000 + 400 * 30 - 60));
}

TEST_CASE("the beat is the slowest one the presses keep") {
    // Presses half a second apart are on a beat every quarter of a second
    // too, and on every other beat of one a second apart.
    const auto beat = findBeat(pressesOn(500, 30));

    REQUIRE(beat.has_value());
    CHECK(beat->periodMs == doctest::Approx(500).epsilon(0.001));
}

TEST_CASE("the beat is read from the first four minutes of presses") {
    // A minute on a beat, then presses that keep none. The two cases differ
    // in when those come: five minutes in, or straight after.
    const auto presses = [](double from) {
        std::vector<double> times = pressesOn(400, 150);
        for (const double time : scattered(150)) times.push_back(from + time);
        return times;
    };

    const auto beat = findBeat(presses(300'000));
    REQUIRE(beat.has_value());
    CHECK(beat->periodMs == doctest::Approx(400).epsilon(0.001));
    CHECK_FALSE(findBeat(presses(60'000)).has_value());
}

TEST_CASE("more presses than the search reads keep the beat they are on") {
    // Reading every other press of these would give a beat half as fast.
    const auto beat = findBeat(pressesOn(400, 600));

    REQUIRE(beat.has_value());
    CHECK(beat->periodMs == doctest::Approx(400).epsilon(0.001));
}

TEST_CASE("the presses that the search reads are the first ones, in whatever order they come") {
    // Presses that keep no beat, from two minutes on, listed before 400
    // presses on a beat that come before them.
    std::vector<double> times;
    for (const double time : scattered(150)) times.push_back(120'000 + time);
    for (const double time : pressesOn(250, 400)) times.push_back(time);

    const auto beat = findBeat(times);

    REQUIRE(beat.has_value());
    CHECK(beat->periodMs == doctest::Approx(250).epsilon(0.001));
}

TEST_CASE("presses that keep no beat, or too few of them, give none") {
    CHECK_FALSE(findBeat(scattered(40)).has_value());
    // Eight presses on a beat would be a beat, were there more of them.
    CHECK_FALSE(findBeat(pressesOn(400, 8)).has_value());
    CHECK(findBeat(pressesOn(400, 16)).has_value());
    CHECK_FALSE(findBeat({}).has_value());
}

TEST_CASE("a slower beat is taken where nearly every press keeps it") {
    // Presses on every other beat of 400 ms, and some on the beats between.
    // The two cases differ in how many of forty have one: one, or eight.
    const auto periodWith = [](int between) {
        std::vector<double> times;
        for (int i = 0; i < 40; ++i) times.push_back(1000 + 800.0 * i + (i < between ? 400 : 0));
        const auto beat = findBeat(times);
        REQUIRE(beat.has_value());
        return beat->periodMs;
    };

    CHECK(periodWith(1) == doctest::Approx(800).epsilon(0.01));
    CHECK(periodWith(8) == doctest::Approx(400).epsilon(0.01));
}

TEST_CASE("a click more than 25 ms off a slow beat is off it") {
    const Beat beat{800, 0};
    CHECK(onBeat(beat, 8024));
    CHECK_FALSE(onBeat(beat, 8026));
}

TEST_CASE("the beat is sought in the presses of each section's most used pattern") {
    // The first section has no pattern.
    ClickAnalysis analysis;
    analysis.sections.resize(1);
    ClickStat down = stat(press(), 100, 100);
    down.songMs = 1000;
    ClickStat up = stat(release(), 130, 130);
    up.songMs = 1200;
    analysis.sections.push_back(analysisOf({down, up}).sections[0]);
    ClickPattern lessUsed;
    lessUsed.clicks = {down, up, down};
    analysis.sections.back().patterns.push_back(lessUsed);

    CHECK(pressTimes(analysis) == std::vector<double>{1000});
}
