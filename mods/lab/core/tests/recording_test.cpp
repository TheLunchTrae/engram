#include "lab/recording.hpp"

#include "support.hpp"

#include <doctest/doctest.h>

#include <cstdint>
#include <cstring>
#include <utility>
#include <vector>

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

Refusal record(const std::vector<Input>& inputs, const ClickTrack& track, Recording& out) {
    return makeRecording(Timing::OnSteps, inputs, kFrames, 0, track, out);
}

// Which of the recording's inputs each planned input is, and its step.
std::vector<std::pair<int, int>> placesOf(const std::vector<Planned>& inputs) {
    std::vector<std::pair<int, int>> places;
    for (const Planned& input : inputs) places.emplace_back(input.source, input.step);
    return places;
}

using Places = std::vector<std::pair<int, int>>;

// A recording with its inputs inside steps, whose first update of the
// players follows the first step.
Recording insideSteps(std::vector<Input> inputs, int steps) {
    Recording recording = recordingOf(std::move(inputs), steps);
    recording.timing = Timing::InSteps;
    recording.firstUpdate = 1;
    return recording;
}

Move moved(const Recording& recording, int click, int shift, Schedule& out) {
    const std::vector<int> clicks = {click};
    const std::vector<int> shifts = {shift};
    return plan(recording, clicks, shifts, out);
}

bool planned(const Recording& recording, int click, int shift, Schedule& out) {
    return moved(recording, click, shift, out) == Move::Possible;
}

} // namespace

TEST_CASE("a run becomes a recording with Engram's clicks beside its inputs") {
    const std::vector<Input> inputs = {{press(), 2}, {release(), 5}};
    ClickTrack track = trackOf(inputs);
    track.clicks[1].x = 42;

    Recording recording;
    REQUIRE(record(inputs, track, recording) == Refusal::None);
    CHECK(recording.steps() == 10);
    CHECK(recording.inputs == inputs);
    CHECK(recording.clicks[1].x == 42);
    CHECK(recording.unitsInStep() == 1);
}

TEST_CASE("a run that began with a button down is not a recording") {
    Recording recording;
    const std::vector<Input> held = {{release(), 2}, {press(), 5}};
    CHECK(record(held, trackOf(held), recording) == Refusal::HeldAtStart);

    // The second player's first input is judged on its own button.
    const std::vector<Input> two = {{press(1), 2}, {release(2), 3}};
    CHECK(record(two, trackOf(two), recording) == Refusal::HeldAtStart);
    const std::vector<Input> both = {{press(1), 2}, {press(2), 3}};
    CHECK(record(both, trackOf(both), recording) == Refusal::None);
}

TEST_CASE("a click track that is not the run's inputs gives no recording") {
    const std::vector<Input> inputs = {{press(), 2}, {release(), 5}};
    Recording recording;

    ClickTrack shorter = trackOf(inputs);
    shorter.clicks.pop_back();
    CHECK(record(inputs, shorter, recording) == Refusal::TrackMismatch);

    ClickTrack longer = trackOf(inputs);
    longer.clicks.push_back(longer.clicks[0]);
    CHECK(record(inputs, longer, recording) == Refusal::TrackMismatch);

    ClickTrack other = trackOf(inputs);
    other.clicks[1].kind = press();
    CHECK(record(inputs, other, recording) == Refusal::TrackMismatch);

    ClickTrack truncated = trackOf(inputs);
    truncated.truncated = true;
    CHECK(record(inputs, truncated, recording) == Refusal::TrackMismatch);
}

TEST_CASE("a run without steps or without inputs gives no recording") {
    Recording recording;
    const std::vector<Input> inputs = {{press(), 0}};
    CHECK(makeRecording(Timing::OnSteps, inputs, {Frame{}}, 0, trackOf(inputs), recording) == Refusal::NotRecording);
    CHECK(record({}, {}, recording) == Refusal::NoInputs);
}

TEST_CASE("a run with an input inside a step is a recording only where inputs are applied inside steps") {
    const std::vector<Input> inputs = {{press(), 2}, inside(release(), 5, 0.25, 0.75)};
    Recording recording;

    CHECK(makeRecording(Timing::OnSteps, inputs, kFrames, 1, trackOf(inputs), recording) == Refusal::TimingChanged);
    REQUIRE(makeRecording(Timing::InSteps, inputs, kFrames, 1, trackOf(inputs), recording) == Refusal::None);
    CHECK(recording.unitsInStep() == kUnitsInStep);
    CHECK(recording.firstUpdate == 1);
    // An input between steps moves by whole steps wherever it is recorded.
    CHECK_FALSE(recording.fine(0));
    CHECK(recording.fine(1));
}

TEST_CASE("how the player's inputs reach the game decides how the lab replays them") {
    Timing timing = Timing::InSteps;
    GameSetup setup;
    CHECK(timingOf(setup, timing) == Refusal::None);
    CHECK(timing == Timing::OnSteps);

    // Click Between Frames in its normal mode applies inputs inside steps,
    // which takes the lab's hooks.
    setup.cbfLoaded = true;
    CHECK(timingOf(setup, timing) == Refusal::NoStepHooks);
    setup.stepHooks = true;
    CHECK(timingOf(setup, timing) == Refusal::None);
    CHECK(timing == Timing::InSteps);

    // Either of its two settings that put inputs back on steps.
    GameSetup onSteps = setup;
    onSteps.cbfClickOnSteps = true;
    CHECK(timingOf(onSteps, timing) == Refusal::None);
    CHECK(timing == Timing::OnSteps);
    GameSetup disabled = setup;
    disabled.cbfDisabled = true;
    CHECK(timingOf(disabled, timing) == Refusal::None);
    CHECK(timing == Timing::OnSteps);

    // Its physics bypass works while the rest of it is disabled.
    disabled.cbfPhysicsBypass = true;
    CHECK(timingOf(disabled, timing) == Refusal::PhysicsBypass);
    GameSetup unloaded = disabled;
    unloaded.cbfLoaded = false;
    CHECK(timingOf(unloaded, timing) == Refusal::None);

    // Nothing kills the player, so no timing fails.
    GameSetup undying;
    undying.ignoreDamage = true;
    CHECK(timingOf(undying, timing) == Refusal::IgnoreDamage);

    GameSetup betweenSteps;
    betweenSteps.clickBetweenSteps = true;
    CHECK(timingOf(betweenSteps, timing) == Refusal::ClickBetweenSteps);
}

TEST_CASE("a part of an update comes back from its share to the last bit") {
    // What Click Between Frames gives a part is the update times a factor
    // that is not kept. The share is.
    std::uint32_t state = 12345;
    const auto next = [&] {
        state = state * 1664525u + 1013904223u;
        return state;
    };
    const float wholes[] = {0.25f, 1.0f / 240.0f, 0.2083333f, 0.31f, 3.7e-3f};
    int differing = 0;
    for (int i = 0; i < 200'000; ++i) {
        const float whole = wholes[i % 5];
        const double factor = (next() >> 8) / 16777216.0;
        const float part = static_cast<float>(whole * factor);
        const float back = partOf(whole, shareOf(part, whole));
        if (std::memcmp(&part, &back, sizeof part) != 0) ++differing;
    }
    CHECK(differing == 0);

    // The smallest part there is.
    const float least = partOf(0.25f, kLeastShare);
    CHECK(least > 0);
    CHECK(partOf(0.25f, shareOf(least, 0.25f)) == least);
    CHECK(partOf(0.25f, shareOf(0.25f, 0.25f)) == 0.25f);
}

TEST_CASE("a plan moves the chosen inputs and leaves the others where they were") {
    const Recording recording = recordingOf({{press(), 2}, {release(), 5}, {press(), 8}}, 10);
    Schedule schedule;

    REQUIRE(planned(recording, 1, 2, schedule));
    CHECK(placesOf(schedule.onStep) == Places{{0, 2}, {1, 7}, {2, 8}});
    CHECK(schedule.onStep[1].kind == release());
    CHECK(schedule.inStep.empty());
}

TEST_CASE("a plan orders inputs by step and says which input each one is") {
    // The two players' buttons are separate, so one may move past the other.
    const Recording recording = recordingOf({{press(1), 2}, {press(2), 4}}, 10);
    Schedule schedule;

    REQUIRE(planned(recording, 0, 5, schedule));
    CHECK(placesOf(schedule.onStep) == Places{{1, 4}, {0, 7}});

    // Landing on the same step, they keep the order they were recorded in.
    REQUIRE(planned(recording, 0, 2, schedule));
    CHECK(placesOf(schedule.onStep) == Places{{0, 4}, {1, 4}});
}

TEST_CASE("a plan refuses a move that swaps a press with its release") {
    const Recording recording = recordingOf({{press(), 2}, {release(), 5}}, 10);
    Schedule schedule;

    CHECK(planned(recording, 0, 3, schedule));
    CHECK_FALSE(planned(recording, 0, 4, schedule));
}

TEST_CASE("a plan refuses a move out of the recording, and says so apart from a click in the way") {
    const Recording recording = recordingOf({{press(), 2}, {release(), 8}, {press(), 9}}, 10);
    Schedule schedule;

    CHECK(moved(recording, 0, -2, schedule) == Move::Possible);
    CHECK(moved(recording, 0, -3, schedule) == Move::OutsideRecording);
    CHECK(moved(recording, 2, 1, schedule) == Move::Possible);
    CHECK(moved(recording, 2, 2, schedule) == Move::OutsideRecording);

    // The release meets the press after it before the recording's end, and
    // further out both are in its way.
    CHECK(moved(recording, 1, 2, schedule) == Move::Blocked);
    CHECK(moved(recording, 1, 3, schedule) == Move::Blocked);
}

TEST_CASE("a plan gives a step that is as it was recorded the recording's own shares") {
    // Shares that no place inside a step works out to: the parts of the
    // recorded update, to the last bit.
    const Recording recording = insideSteps(
        {inside(press(), 3, 0.30000001192092896, 0), inside(release(), 3, 0.2, 0.49999997), inside(press(), 6, 0.5, 0.5)},
        10
    );
    Schedule schedule;

    // The last press moves, and the step the other two share stays.
    REQUIRE(planned(recording, 2, 8, schedule));
    REQUIRE(schedule.inStep.size() == 3);
    CHECK(schedule.onStep.empty());
    CHECK(schedule.inStep[0].before == 0.30000001192092896);
    CHECK(schedule.inStep[1].before == 0.2);
    CHECK(schedule.inStep[1].after == 0.49999997);
    // A whole step later, at the same place inside the step.
    CHECK(schedule.inStep[2].step == 7);
    CHECK(schedule.inStep[2].before == 0.5);
    CHECK(schedule.inStep[2].after == 0.5);

    // The same in a chain with a click of that step that is not moved.
    const std::vector<int> clicks = {1, 2};
    const std::vector<int> shifts = {0, 8};
    REQUIRE(plan(recording, clicks, shifts, schedule) == Move::Possible);
    CHECK(schedule.inStep[1].before == 0.2);
    CHECK(schedule.inStep[1].after == 0.49999997);
}

TEST_CASE("a plan moves an input inside a step by eighths of a step") {
    const Recording recording = insideSteps({inside(press(), 5, 0.5, 0.5)}, 10);
    Schedule schedule;

    REQUIRE(planned(recording, 0, 3, schedule));
    CHECK(schedule.inStep[0].step == 5);
    CHECK(schedule.inStep[0].before == 0.875);
    CHECK(schedule.inStep[0].after == 0.125);

    // Past the end of its step, into the next one.
    REQUIRE(planned(recording, 0, 5, schedule));
    CHECK(schedule.inStep[0].step == 6);
    CHECK(schedule.inStep[0].before == 0.125);
    CHECK(schedule.inStep[0].after == 0.875);

    // Earlier than its step's start, into the one before.
    REQUIRE(planned(recording, 0, -5, schedule));
    CHECK(schedule.inStep[0].step == 4);
    CHECK(schedule.inStep[0].before == 0.875);

    // To the very start of a step, where the first part is the least there
    // is, as it is for Click Between Frames.
    REQUIRE(planned(recording, 0, -4, schedule));
    CHECK(schedule.inStep[0].step == 5);
    CHECK(schedule.inStep[0].before == kLeastShare);
    CHECK(schedule.inStep[0].after == 1.0);
}

TEST_CASE("inputs that come to share a step split it at each of them") {
    const Recording recording = insideSteps({inside(press(1), 4, 0.25, 0.75), inside(press(2), 6, 0.75, 0.25)}, 10);
    Schedule schedule;

    // The first player's press moves two steps and an eighth later.
    REQUIRE(planned(recording, 0, 17, schedule));
    REQUIRE(schedule.inStep.size() == 2);
    CHECK(placesOf(schedule.inStep) == Places{{0, 6}, {1, 6}});
    CHECK(schedule.inStep[0].before == 0.375);
    CHECK(schedule.inStep[0].after == 0);
    CHECK(schedule.inStep[1].before == 0.375);
    CHECK(schedule.inStep[1].after == 0.25);

    // Further, it comes after the second player's press in the step.
    REQUIRE(planned(recording, 0, 21, schedule));
    CHECK(placesOf(schedule.inStep) == Places{{1, 6}, {0, 6}});
    CHECK(schedule.inStep[0].before == 0.75);
    CHECK(schedule.inStep[1].before == 0.125);
    CHECK(schedule.inStep[1].after == 0.125);
}

TEST_CASE("an input inside a step keeps its place in its button's order to the eighth") {
    const Recording recording = insideSteps({inside(press(), 5, 0.25, 0.75), inside(release(), 6, 0.5, 0.5)}, 10);
    Schedule schedule;

    // The release is a step and a quarter after the press.
    CHECK(planned(recording, 0, 10, schedule));
    CHECK_FALSE(planned(recording, 0, 11, schedule));
    CHECK(planned(recording, 1, -10, schedule));
    CHECK_FALSE(planned(recording, 1, -11, schedule));
}

TEST_CASE("an input inside a step stays where the game updates the players") {
    const Recording recording = insideSteps({inside(press(), 2, 0.5, 0.5), inside(release(), 9, 0.5, 0.5)}, 10);
    Schedule schedule;

    // No update comes before the first step, and none after the last one
    // the recording has.
    CHECK(moved(recording, 0, -12, schedule) == Move::Possible);
    CHECK(moved(recording, 0, -13, schedule) == Move::OutsideRecording);
    CHECK(moved(recording, 1, 11, schedule) == Move::Possible);
    CHECK(moved(recording, 1, 12, schedule) == Move::OutsideRecording);
}

TEST_CASE("an input between steps moves by whole steps in a recording with inputs inside steps") {
    const Recording recording = insideSteps({{press(), 3}, inside(release(), 6, 0.5, 0.5)}, 10);
    Schedule schedule;

    REQUIRE(planned(recording, 0, 8, schedule));
    CHECK(placesOf(schedule.onStep) == Places{{0, 4}});
    CHECK_FALSE(planned(recording, 0, 4, schedule));

    // Which of an input between steps and one inside the same step comes
    // first is not the plan's to say, so a moved one stays a step clear.
    CHECK(planned(recording, 0, 16, schedule));
    CHECK_FALSE(planned(recording, 0, 24, schedule));
    CHECK(planned(recording, 1, -20, schedule));
    CHECK_FALSE(planned(recording, 1, -28, schedule));
}

TEST_CASE("a step that an input leaves is split around the inputs that stay") {
    const Recording recording = insideSteps({inside(press(), 4, 0.25, 0), inside(release(), 4, 0.5, 0.25)}, 10);
    Schedule schedule;

    // The release moves a whole step later, and the press has its step to
    // itself: what followed the release there now follows the press.
    REQUIRE(planned(recording, 1, 8, schedule));
    REQUIRE(schedule.inStep.size() == 2);
    CHECK(placesOf(schedule.inStep) == Places{{0, 4}, {1, 5}});
    CHECK(schedule.inStep[0].before == 0.25);
    CHECK(schedule.inStep[0].after == 0.75);
    CHECK(schedule.inStep[1].before == 0.75);
    CHECK(schedule.inStep[1].after == 0.25);
}

TEST_CASE("an input that was buffered counts as at its step's start") {
    // The update was not split around it, so where it landed is not known.
    Input buffered{press(), 5, Place::InStep};
    const Recording recording = insideSteps({buffered}, 10);
    Schedule schedule;

    REQUIRE(planned(recording, 0, 0, schedule));
    CHECK(schedule.inStep[0].before == kLeastShare);
    CHECK(schedule.inStep[0].after == 1.0);
    REQUIRE(planned(recording, 0, 2, schedule));
    CHECK(schedule.inStep[0].step == 5);
    CHECK(schedule.inStep[0].before == 0.25);
}
