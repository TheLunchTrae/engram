#include "lab/text.hpp"

#include "support.hpp"

#include <doctest/doctest.h>

using namespace engram;
using namespace engram::lab;
using namespace engram::lab::test;

TEST_CASE("the indicator says what the lab is doing") {
    CHECK(indicatorText({State::Disarmed, Notice::None, false, 0, 0, 0}).empty());
    CHECK(indicatorText({State::Armed, Notice::None, false, 0, 0, 0})
        == "Lab armed\nRecording starts at the next respawn");
    CHECK(indicatorText({State::Armed, Notice::None, true, 0, 0, 0}) == "Lab armed\nRecording this run");
    CHECK(indicatorText({State::Armed, Notice::Interrupted, true, 0, 0, 0}) == "Lab armed\nStopped: you took over");
    CHECK(indicatorText({State::Verifying, Notice::None, false, 0, 0, 0})
        == "Lab playing back\nChecking that the run repeats");
    // The replay in hand is the one after those already made.
    CHECK(indicatorText({State::Sweeping, Notice::None, false, 2, 5, 13}) == "Lab playing back\nSweep 2 of 5, replay 14");
}

TEST_CASE("the panel's first line says what the lab is doing") {
    CHECK(stateText({State::Disarmed, Notice::None, false, 0, 0, 0}) == "The lab is disarmed.");
    CHECK(stateText({State::Armed, Notice::None, false, 0, 0, 0})
        == "The lab is armed. Recording starts at the next respawn.");
    CHECK(stateText({State::Armed, Notice::Done, true, 0, 0, 0}) == "The lab is armed. This run is being recorded.");
    CHECK(stateText({State::Verifying, Notice::None, false, 0, 0, 0}) == "The lab is checking that your run repeats.");
    CHECK(stateText({State::Sweeping, Notice::None, false, 2, 5, 13}) == "The lab is on sweep 2 of 5.");
}

TEST_CASE("every notice and refusal has a sentence") {
    for (const Notice notice : {Notice::Done, Notice::NotReproduced, Notice::WrongStart, Notice::Interrupted,
                                Notice::Restarted, Notice::NotFlagged}) {
        CHECK_FALSE(noticeText(notice).empty());
    }
    CHECK(noticeText(Notice::None).empty());
    for (const Refusal refusal : {Refusal::NotRecording, Refusal::NoInputs, Refusal::HeldAtStart,
                                  Refusal::TrackMismatch, Refusal::NothingFlagged}) {
        CHECK_FALSE(refusalText(refusal).empty());
    }
}

TEST_CASE("a shift reads as steps early or late") {
    CHECK(shiftText(0) == "as recorded");
    CHECK(shiftText(-3) == "3 steps early");
    CHECK(shiftText(1) == "1 step late");
}

TEST_CASE("a finding reads as a window in steps and in time") {
    // The recording's clicks are logged at 240 units a second, so one unit
    // of x is a little over four milliseconds.
    const Recording recording = recordingOf({{press(), 20}, {release(), 40}}, 80);
    Finding finding;
    finding.target = {{0}};
    ClickWindow window;
    window.input = 0;
    window.low = -2;
    window.high = 4;
    window.best = 1;
    window.lowX = 18;
    window.highX = 24;
    finding.result.clicks.push_back(window);
    finding.taken = true;

    auto lines = describe(recording, finding);
    REQUIRE(lines.size() == 1);
    CHECK(lines[0].title == "Press at 20%: 2 steps early to 4 steps late, best 1 step late");
    CHECK(lines[0].detail == "Window 25 ms. Sent to Engram.");

    // An end no death marks, and a result that is not trusted.
    finding.result.clicks[0].highOpen = true;
    finding.result.untrustedRuns = 2;
    lines = describe(recording, finding);
    CHECK(lines[0].title == "Press at 20%: 2 steps early to 4 steps late or more, best 1 step late");
    CHECK(lines[0].detail == "Window 25 ms. Not trusted: 2 replays left the run's course before the moved click.");
}

TEST_CASE("a finding for a chain names the clicks moved together and their room") {
    const Recording recording = recordingOf({{press(), 20}, {release(), 40}}, 80);
    Finding finding;
    finding.target = {{0, 1}};
    ClickWindow first;
    first.input = 0;
    ClickWindow second;
    second.input = 1;
    second.low = -1;
    second.high = 1;
    second.lowX = 39;
    second.highX = 41;
    finding.result.clicks = {first, second};
    finding.result.margin = 1;
    finding.result.complete = false;

    const auto lines = describe(recording, finding);
    REQUIRE(lines.size() == 2);
    CHECK(lines[0].title == "Press at 20%: only as recorded");
    CHECK(lines[1].title == "Release at 40%: 1 step early to 1 step late, best as recorded");
    CHECK(lines[1].detail
        == "Window 8 ms. Moved with 1 other click, all good within 1 step. The sweep stopped at its replay limit.");
}
