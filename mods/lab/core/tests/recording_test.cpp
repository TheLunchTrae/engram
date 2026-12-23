#include "lab/recording.hpp"

#include "support.hpp"

#include <doctest/doctest.h>

using namespace engram;
using namespace engram::lab;
using namespace engram::lab::test;

namespace {

ClickTrack trackOf(const std::vector<Input>& inputs) {
    ClickTrack track;
    for (const Input& input : inputs) {
        Click click;
        click.kind = input.kind;
        track.clicks.push_back(click);
    }
    return track;
}

const std::vector<Frame> kFrames(11);

} // namespace

TEST_CASE("a run becomes a recording with Engram's clicks beside its inputs") {
    const std::vector<Input> inputs = {{press(), 2}, {release(), 5}};
    ClickTrack track = trackOf(inputs);
    track.clicks[1].x = 42;

    Recording recording;
    REQUIRE(makeRecording(inputs, kFrames, track, recording) == Refusal::None);
    CHECK(recording.steps() == 10);
    CHECK(recording.inputs == inputs);
    CHECK(recording.clicks[1].x == 42);
}

TEST_CASE("a run that began with a button down is not a recording") {
    Recording recording;
    const std::vector<Input> held = {{release(), 2}, {press(), 5}};
    CHECK(makeRecording(held, kFrames, trackOf(held), recording) == Refusal::HeldAtStart);

    // The second player's first input is judged on its own button.
    const std::vector<Input> two = {{press(1), 2}, {release(2), 3}};
    CHECK(makeRecording(two, kFrames, trackOf(two), recording) == Refusal::HeldAtStart);
    const std::vector<Input> both = {{press(1), 2}, {press(2), 3}};
    CHECK(makeRecording(both, kFrames, trackOf(both), recording) == Refusal::None);
}

TEST_CASE("a click track that is not the run's inputs gives no recording") {
    const std::vector<Input> inputs = {{press(), 2}, {release(), 5}};
    Recording recording;

    ClickTrack shorter = trackOf(inputs);
    shorter.clicks.pop_back();
    CHECK(makeRecording(inputs, kFrames, shorter, recording) == Refusal::TrackMismatch);

    ClickTrack other = trackOf(inputs);
    other.clicks[1].kind = press();
    CHECK(makeRecording(inputs, kFrames, other, recording) == Refusal::TrackMismatch);

    ClickTrack truncated = trackOf(inputs);
    truncated.truncated = true;
    CHECK(makeRecording(inputs, kFrames, truncated, recording) == Refusal::TrackMismatch);
}

TEST_CASE("a run without steps or without inputs gives no recording") {
    Recording recording;
    const std::vector<Input> inputs = {{press(), 0}};
    CHECK(makeRecording(inputs, {Frame{}}, trackOf(inputs), recording) == Refusal::NotRecording);
    CHECK(makeRecording({}, kFrames, {}, recording) == Refusal::NoInputs);
}

TEST_CASE("a plan moves the chosen inputs and leaves the others where they were") {
    const Recording recording = recordingOf({{press(), 2}, {release(), 5}, {press(), 8}}, 10);
    Schedule schedule;

    const std::vector<int> clicks = {1};
    const std::vector<int> shifts = {2};
    REQUIRE(plan(recording, clicks, shifts, schedule));
    CHECK(schedule.inputs == std::vector<Input>{{press(), 2}, {release(), 7}, {press(), 8}});
    CHECK(schedule.position == std::vector<int>{0, 1, 2});
}

TEST_CASE("a plan orders inputs by step and says where each one went") {
    // The two players' buttons are separate, so one may move past the other.
    const Recording recording = recordingOf({{press(1), 2}, {press(2), 4}}, 10);
    Schedule schedule;

    const std::vector<int> clicks = {0};
    const std::vector<int> later = {5};
    REQUIRE(plan(recording, clicks, later, schedule));
    CHECK(schedule.inputs == std::vector<Input>{{press(2), 4}, {press(1), 7}});
    CHECK(schedule.position == std::vector<int>{1, 0});

    // Landing on the same step, they keep the order they were recorded in.
    const std::vector<int> same = {2};
    REQUIRE(plan(recording, clicks, same, schedule));
    CHECK(schedule.inputs == std::vector<Input>{{press(1), 4}, {press(2), 4}});
}

TEST_CASE("a plan refuses a move that swaps a press with its release") {
    const Recording recording = recordingOf({{press(), 2}, {release(), 5}}, 10);
    Schedule schedule;
    const std::vector<int> clicks = {0};

    const std::vector<int> onto = {3};
    CHECK(plan(recording, clicks, onto, schedule));
    const std::vector<int> past = {4};
    CHECK_FALSE(plan(recording, clicks, past, schedule));
}

TEST_CASE("a plan refuses a move out of the recording") {
    const Recording recording = recordingOf({{press(), 2}, {release(), 8}}, 10);
    Schedule schedule;

    const std::vector<int> first = {0};
    const std::vector<int> toStart = {-2};
    CHECK(plan(recording, first, toStart, schedule));
    const std::vector<int> beforeStart = {-3};
    CHECK_FALSE(plan(recording, first, beforeStart, schedule));

    const std::vector<int> last = {1};
    const std::vector<int> toEnd = {2};
    CHECK(plan(recording, last, toEnd, schedule));
    const std::vector<int> pastEnd = {3};
    CHECK_FALSE(plan(recording, last, pastEnd, schedule));
}
