#include "lab/session.hpp"

#include "support.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <functional>

using namespace engram;
using namespace engram::lab;
using namespace engram::lab::test;

// Runs made with Click Between Frames in its normal mode: the player's
// inputs land inside a step's update of the players, which is split around
// them.

namespace {

constexpr int kLength = 40;

// A level for a press that is held from halfway through the update at count
// 10. Its gate wants the press between 0.8 of a step earlier and 0.3 later.
Bench splitLevel(bool updateFirst = false) {
    Bench bench;
    bench.timing = Timing::InSteps;
    bench.updateFirst = updateFirst;
    // The update at a count is the step before it where the update follows
    // the step's hook.
    const double pressed = (updateFirst ? 10 : 9) + 0.5;
    bench.gates.push_back({30, 30 - pressed - 0.3, 30 - pressed + 0.8});
    return bench;
}

const std::vector<Input> kHold = {inside(press(), 10, 0.5, 0.5)};

Refusal recordAndStart(Bench& bench, const std::vector<Input>& script = kHold, const Limits& limits = {}) {
    bench.session.arm();
    bench.play(script, kLength);
    return bench.start(Scope::Every, limits);
}

// Whether `parts` begins with all of `recorded`, bit for bit.
bool repeats(const std::vector<float>& parts, const std::vector<float>& recorded) {
    return parts.size() >= recorded.size() && std::equal(recorded.begin(), recorded.end(), parts.begin());
}

// The hold's press swept a step early and a step late, with `spoil` called
// in both replays once `count` steps are complete. Returns how many of the
// two were not trusted.
int untrustedOf(bool updateFirst, int count, const std::function<void(Bench&)>& spoil) {
    Bench bench;
    bench.timing = Timing::InSteps;
    bench.updateFirst = updateFirst;
    bench.duringReplay = [&](Bench& game, int step) {
        if (game.session.progress().state == State::Sweeping && step == count) spoil(game);
    };
    Limits limits;
    limits.radius = 1;
    limits.maxRuns = 2;
    REQUIRE(recordAndStart(bench, kHold, limits) == Refusal::None);
    bench.replay();
    REQUIRE(bench.session.findings().size() == 1);
    return bench.session.findings()[0].result.untrustedRuns;
}

} // namespace

TEST_CASE("the lab records where inside a step an input landed") {
    for (const bool updateFirst : {false, true}) {
        CAPTURE(updateFirst);
        Bench bench;
        bench.timing = Timing::InSteps;
        bench.updateFirst = updateFirst;
        const std::vector<Input> script = {
            {press(2), 3},
            inside(press(), 10, 0.3, 0),
            inside(release(), 10, 0.45, 0.25),
            inside(press(), 12, 0.5, 0.5),
        };
        REQUIRE(recordAndStart(bench, script) == Refusal::None);

        const Recording& recording = bench.session.recording();
        CHECK(recording.timing == Timing::InSteps);
        // The players are first updated before the first step, or after it.
        CHECK(recording.firstUpdate == (updateFirst ? 0 : 1));
        REQUIRE(recording.inputs.size() == 4);
        CHECK(recording.inputs[0] == Input{press(2), 3});
        for (std::size_t i = 1; i < 4; ++i) {
            CAPTURE(i);
            const Input& input = recording.inputs[i];
            CHECK(input.step == script[i].step);
            CHECK(input.place == Place::InStep);
            CHECK(input.split);
            // The share gives back the part the player was moved by.
            CHECK(partOf(kWholeUpdate, input.before) == partOf(kWholeUpdate, script[i].before));
            CHECK(partOf(kWholeUpdate, input.after) == partOf(kWholeUpdate, script[i].after));
        }
        // Engram logged each where the player was by then.
        CHECK(recording.clicks[2].x - recording.clicks[1].x == doctest::Approx(0.45));
    }
}

TEST_CASE("a replay moves the players by the recording's parts and applies each input between the same two") {
    for (const bool updateFirst : {false, true}) {
        CAPTURE(updateFirst);
        Bench bench;
        bench.timing = Timing::InSteps;
        bench.updateFirst = updateFirst;
        // Shares that no eighth of a step works out to.
        const std::vector<Input> script = {
            inside(press(), 5, 0.123456789, 0),
            inside(release(), 5, 0.3141592653, 0.5623839457),
            inside(press(), 9, 1.0 / 3.0, 2.0 / 3.0),
            inside(release(), 21, 0.999, 0.001),
        };
        REQUIRE(recordAndStart(bench, script) == Refusal::None);
        const std::vector<float> recorded = bench.first.parts;
        const ClickTrack made = bench.track;

        // The first replay, to the start of the step after the recording.
        REQUIRE(bench.session.takeReset());
        bench.respawn();
        for (int i = 0; i <= kLength; ++i) bench.step();

        CHECK(repeats(bench.first.parts, recorded));
        REQUIRE(bench.track.clicks.size() >= made.clicks.size());
        for (std::size_t i = 0; i < made.clicks.size(); ++i) {
            CHECK(bench.track.clicks[i].kind == made.clicks[i].kind);
            CHECK(bench.track.clicks[i].x == made.clicks[i].x);
        }
        CHECK(bench.unmarkedInputs == 0);

        bench.replay();
        CHECK(bench.session.progress().notice == Notice::Done);
    }
}

TEST_CASE("the lab sweeps a click inside a step to an eighth of a step") {
    for (const bool updateFirst : {false, true}) {
        CAPTURE(updateFirst);
        Bench bench = splitLevel(updateFirst);
        REQUIRE(recordAndStart(bench) == Refusal::None);
        bench.replay();

        REQUIRE(bench.session.progress().notice == Notice::Done);
        REQUIRE(bench.session.findings().size() == 1);
        const SweepResult& result = bench.session.findings()[0].result;
        CHECK(result.unitsInStep == 8);
        CHECK(result.trusted());
        CHECK(result.complete);
        REQUIRE(result.clicks.size() == 1);
        const ClickWindow& window = result.clicks[0];
        // A whole step either way dies, so in whole steps the window is the
        // recording alone. In eighths it is 0.75 of a step early to 0.25
        // late, and the middle of that is recommended.
        CHECK(window.fine);
        CHECK(window.low == -6);
        CHECK(window.high == 2);
        CHECK(window.best == -2);
        CHECK_FALSE(window.lowOpen);
        CHECK_FALSE(window.highOpen);
        const double pressed = (updateFirst ? 10 : 9) + 0.5;
        CHECK(window.lowX == pressed - 0.75);
        CHECK(window.highX == pressed + 0.25);
        CHECK(window.x == pressed - 0.25);
        // Two unchanged replays, a step either way, three more to find each
        // end, and the middle.
        CHECK(bench.playbackAttempts == 11);
        CHECK(bench.unmarkedInputs == 0);

        const auto timings = handOver(bench.session, 5);
        REQUIRE(timings.size() == 1);
        CHECK(timings[0].baselineX == pressed);
        CHECK(timings[0].lowX == pressed - 0.75);
        CHECK(timings[0].highX == pressed + 0.25);
        CHECK(timings[0].grain == 0.125);
    }
}

TEST_CASE("a buffered input is replayed before one whole update") {
    Bench bench;
    bench.timing = Timing::InSteps;
    bench.first.buffering = true;
    // The gate wants the press in the update at count 10.
    bench.gates.push_back({30, 21, 21});
    REQUIRE(recordAndStart(bench) == Refusal::None);
    REQUIRE(bench.session.recording().inputs.size() == 1);
    CHECK(bench.session.recording().inputs[0].place == Place::InStep);
    CHECK_FALSE(bench.session.recording().inputs[0].split);
    const std::vector<float> recorded = bench.first.parts;
    bench.replay();

    CHECK(bench.session.progress().notice == Notice::Done);
    CHECK(repeats(bench.allParts.at(1), recorded));
    // Where inside its step the press landed is not known, so it moves by
    // whole steps only, and its window is known to a step: two replays to
    // verify and one for each neighboring step.
    const SweepResult& result = bench.session.findings().at(0).result;
    CHECK_FALSE(result.clicks[0].fine);
    CHECK(result.clicks[0].low == 0);
    CHECK(result.clicks[0].high == 0);
    CHECK(bench.playbackAttempts == 4);
    CHECK(toTimings(bench.session.recording(), result, 0).at(0).grain == 1.0);
}

TEST_CASE("a click that passes up to the end of a step the player buffers in has a window in whole steps") {
    // The press is half a step into the update that starts at x 9, and the
    // gate lets it be half a step earlier and up to the end of the next
    // step.
    const auto sweepWith = [](bool buffersNext) {
        Bench bench;
        bench.timing = Timing::InSteps;
        bench.gates.push_back({30, 19.05, 21.05});
        if (buffersNext) bench.first.bufferingFrom = 10;
        REQUIRE(recordAndStart(bench) == Refusal::None);
        bench.replay();
        REQUIRE(bench.session.progress().notice == Notice::Done);
        const SweepResult result = bench.session.findings().at(0).result;
        return std::pair{result, toTimings(bench.session.recording(), result, 0).at(0)};
    };

    const auto [placed, placedTiming] = sweepWith(false);
    CHECK(placed.clicks[0].fine);
    CHECK(placed.clicks[0].low == -4);
    CHECK(placed.clicks[0].high == 11);
    CHECK(placedTiming.grain == 0.125);

    // Every press in the next step lands where that step began, so the last
    // x that passes says no more than the step.
    const auto [buffered, bufferedTiming] = sweepWith(true);
    CHECK(buffered.trusted());
    CHECK_FALSE(buffered.clicks[0].fine);
    CHECK(buffered.clicks[0].low == 0);
    CHECK(buffered.clicks[0].high == 8);
    CHECK(bufferedTiming.highX == 10.0);
    CHECK(bufferedTiming.grain == 1.0);
}

TEST_CASE("the second player's parts place an input when only the second is moved in parts") {
    Bench bench;
    bench.timing = Timing::InSteps;
    bench.dual = true;
    bench.first.buffering = true;
    const std::vector<Input> script = {inside(press(), 10, 0.30000001192092896, 0.7)};
    REQUIRE(recordAndStart(bench, script) == Refusal::None);
    const Input& input = bench.session.recording().inputs.at(0);
    CHECK(input.split);
    CHECK(partOf(kWholeUpdate, input.before) == partOf(kWholeUpdate, script[0].before));
    CHECK(partOf(kWholeUpdate, input.after) == partOf(kWholeUpdate, script[0].after));

    // The frames hold both players, so the run repeats only when the second
    // is moved by the same parts.
    bench.replay();
    CHECK(bench.session.progress().notice == Notice::Done);
}

TEST_CASE("a click of the second player's key is placed by the player it is logged at") {
    // Whether the press's window is known inside a step. The second
    // player's key moves the second player in a two-player level's dual
    // mode only, and the first player everywhere else.
    const auto fineWith = [](bool secondInParts, bool twoPlayerDual) {
        Bench bench = splitLevel();
        bench.dual = true;
        bench.twoPlayer = twoPlayerDual;
        bench.gates[0].player = twoPlayerDual ? 2 : 1;
        bench.key = 2;
        (secondInParts ? bench.first : bench.second).buffering = true;
        REQUIRE(recordAndStart(bench, {inside(press(2), 10, 0.5, 0.5)}) == Refusal::None);
        bench.replay();
        REQUIRE(bench.session.progress().notice == Notice::Done);
        return bench.session.findings().at(0).result.clicks.at(0).fine;
    };

    // The first player is moved in parts and the second buffers.
    CHECK(fineWith(false, false));
    CHECK_FALSE(fineWith(false, true));
    // The first player buffers and the second is moved in parts.
    CHECK_FALSE(fineWith(true, false));
    CHECK(fineWith(true, true));
}

TEST_CASE("inputs between steps and inside steps are replayed together") {
    for (const bool late : {false, true}) {
        CAPTURE(late);
        Bench bench;
        bench.timing = Timing::InSteps;
        bench.lateInputs = late;
        bench.gates.push_back({30, 0, 100});
        const std::vector<Input> script = {{press(), 3}, {release(), 6}, inside(press(), 10, 0.5, 0.5)};
        REQUIRE(recordAndStart(bench, script) == Refusal::None);
        const ClickTrack made = bench.track;
        bench.replay();

        CHECK(bench.session.progress().notice == Notice::Done);
        // Where in a step the game applies the inputs between steps is found
        // by trying, as it is without inputs inside steps.
        const ClickTrack& replayed = bench.tracks.at(late ? 2 : 1);
        REQUIRE(replayed.clicks.size() >= made.clicks.size());
        for (std::size_t i = 0; i < made.clicks.size(); ++i) {
            CHECK(replayed.clicks[i].kind == made.clicks[i].kind);
            CHECK(replayed.clicks[i].x == made.clicks[i].x);
        }
        REQUIRE(bench.session.findings().size() == 3);
        // The inputs between steps were moved by whole steps.
        CHECK_FALSE(bench.session.findings()[0].result.clicks[0].fine);
        CHECK(bench.session.findings()[0].result.clicks[0].low % 8 == 0);
        CHECK(bench.session.findings()[0].result.trusted());
    }
}

TEST_CASE("a run with every input inside a step is tried one way only") {
    const auto attempts = [](const std::vector<Input>& script) {
        Bench bench;
        bench.timing = Timing::InSteps;
        bench.duringReplay = [](Bench& game, int step) {
            if (step == 20) game.first.y += 1;
        };
        REQUIRE(recordAndStart(bench, script) == Refusal::None);
        bench.replay();
        CHECK(bench.session.progress().notice == Notice::NotReproduced);
        CHECK(bench.session.progress().timing == Timing::InSteps);
        return bench.playbackAttempts;
    };

    // Applying inputs after a step instead of before it changes nothing for
    // an input inside one.
    CHECK(attempts(kHold) == 1);
    CHECK(attempts({{press(2), 3}, inside(press(), 10, 0.5, 0.5)}) == 2);
}

TEST_CASE("a replay whose input inside a step was not applied did not pass") {
    // The press is inside the recording's last update, which no frame
    // follows.
    const std::vector<Input> script = {inside(press(), kLength, 0.5, 0.5)};
    Bench repeating;
    repeating.timing = Timing::InSteps;
    REQUIRE(recordAndStart(repeating, script) == Refusal::None);
    repeating.replay();
    CHECK(repeating.session.progress().notice == Notice::Done);

    // The game leaves that update out of the replays.
    Bench stalled;
    stalled.timing = Timing::InSteps;
    stalled.stallAt = kLength - 1;
    REQUIRE(recordAndStart(stalled, script) == Refusal::None);
    stalled.replay();
    CHECK(stalled.session.progress().notice == Notice::NotReproduced);
    CHECK(stalled.session.findings().empty());
}

TEST_CASE("a death before the update of a moved click is not the click's doing") {
    const auto kill = [](Bench& game) { game.die(); };
    // The press moves to the update at count 9 in one replay and to the one
    // at count 11 in the other, where it is missing from the update at 10.
    // Where the update follows the step's hook, the update at a count is
    // over when the count is complete.
    CHECK(untrustedOf(false, 8, kill) == 2);
    CHECK(untrustedOf(false, 9, kill) == 1);
    CHECK(untrustedOf(false, 10, kill) == 0);
    // Where it comes before the hook, it has not begun yet.
    CHECK(untrustedOf(true, 9, kill) == 2);
    CHECK(untrustedOf(true, 10, kill) == 1);
    CHECK(untrustedOf(true, 11, kill) == 0);
}

TEST_CASE("a replay must be on the recording's course up to the update of its moved click") {
    // A change made with N steps complete shows in the frame after step
    // N + 1.
    const auto shake = [](Bench& game) { game.first.y += 1; };
    CHECK(untrustedOf(false, 7, shake) == 2);
    CHECK(untrustedOf(false, 8, shake) == 2);
    CHECK(untrustedOf(false, 9, shake) == 1);
    CHECK(untrustedOf(false, 10, shake) == 0);
}

TEST_CASE("an input of the player's inside a step ends the replay") {
    Bench bench = splitLevel();
    REQUIRE(recordAndStart(bench) == Refusal::None);
    REQUIRE(bench.session.takeReset());
    bench.respawn();
    for (int i = 0; i < 15; ++i) bench.step();
    REQUIRE(bench.first.down);

    bench.step({inside(release(), 0, 0.25, 0.75)});
    CHECK(bench.session.progress().state == State::Armed);
    CHECK(bench.session.progress().notice == Notice::Interrupted);
    CHECK_FALSE(bench.first.down);
}

TEST_CASE("an input of the player's own goes in place of one of the replay's that is due inside the next update") {
    Bench bench;
    bench.timing = Timing::InSteps;
    REQUIRE(recordAndStart(bench, {inside(press(), 10, 0.5, 0.5), inside(release(), 20, 0.5, 0.5)}) == Refusal::None);
    REQUIRE(bench.session.takeReset());
    bench.respawn();
    for (int i = 0; i < 9; ++i) bench.step();
    REQUIRE(bench.track.clicks.empty());

    // Between the step that completes the count and the update that has the
    // press inside it.
    bench.lateInputs = true;
    bench.step({{release(2), 0}});
    CHECK(bench.session.progress().notice == Notice::Interrupted);
    for (int i = 0; i < kLength; ++i) bench.step();
    REQUIRE(bench.track.clicks.size() == 1);
    CHECK(bench.track.clicks[0].kind == release(2));
    // Every update since the respawn was whole.
    CHECK(bench.first.parts == std::vector<float>(static_cast<std::size_t>(bench.steps), kWholeUpdate));
}

TEST_CASE("a hit before an input inside the same step ends the replay without that input") {
    // The release is half a step after x 19, and a gate just before it wants
    // the press no more than half a step later.
    const std::vector<Input> script = {inside(press(), 10, 0.5, 0.5), inside(release(), 20, 0.5, 0.5)};
    const auto levelWith = [](bool noclip) {
        Bench bench;
        bench.timing = Timing::InSteps;
        bench.gates.push_back({19.25, 9.5, 100});
        bench.noclip = noclip;
        return bench;
    };

    Bench dying = levelWith(false);
    REQUIRE(recordAndStart(dying, script) == Refusal::None);
    dying.replay();
    REQUIRE(dying.session.progress().notice == Notice::Done);
    const SweepResult& pressed = dying.session.findings().at(0).result;
    CHECK(pressed.trusted());
    CHECK(pressed.clicks[0].high == 4);
    CHECK_FALSE(pressed.clicks[0].highOpen);

    // The player lives on with playback's button, which it lets go of
    // although the release was due in this very step.
    Bench living = levelWith(true);
    REQUIRE(recordAndStart(living, script) == Refusal::None);
    living.replay();
    CHECK(living.session.progress().notice == Notice::Noclip);
    CHECK_FALSE(living.first.down);
    REQUIRE(living.track.clicks.size() == 2);
    CHECK(living.track.clicks[1].kind == release());
}

TEST_CASE("the lab does not split a step that Click Between Frames is splitting") {
    Bench bench = splitLevel();
    REQUIRE(recordAndStart(bench) == Refusal::None);
    REQUIRE(bench.session.takeReset());
    bench.respawn();
    for (int i = 0; i < 9; ++i) bench.step();
    const std::size_t parts = bench.first.parts.size();
    REQUIRE(bench.track.clicks.empty());

    // The replay's press is for inside this update, and the second player
    // presses in it too: Click Between Frames splits the update for that
    // press, so its parts are the only ones and the replay's press stays
    // out.
    bench.step({inside(press(2), 0, 0.25, 0.75)});
    CHECK(bench.session.progress().notice == Notice::Interrupted);
    CHECK(bench.first.parts.size() == parts + 2);
    REQUIRE(bench.track.clicks.size() == 1);
    CHECK(bench.track.clicks[0].kind == press(2));
    CHECK_FALSE(bench.first.down);
}

TEST_CASE("a replay that left out an input inside a step is not trusted, whatever came of it") {
    // The release is what keeps the player under the gate.
    const std::vector<Input> script = {inside(press(), 10, 0.5, 0.5), inside(release(), 20, 0.5, 0.5)};
    const auto untrusted = [&](bool stalls) {
        Bench bench;
        bench.timing = Timing::InSteps;
        bench.gates.push_back({38, 0, 5});
        // The game leaves out the update the release is for, in the replays
        // of the sweep.
        bench.duringReplay = [stalls](Bench& game, int) {
            game.stallAt = stalls && game.session.progress().state == State::Sweeping ? 19 : -1;
        };
        Limits limits;
        limits.radius = 1;
        limits.maxRuns = 2;
        REQUIRE(recordAndStart(bench, script, limits) == Refusal::None);
        bench.replay();
        REQUIRE_FALSE(bench.session.findings().empty());
        return bench.session.findings()[0].result.untrustedRuns;
    };
    CHECK(untrusted(false) == 0);
    // Without the release the player dies at the gate, which says nothing
    // about the moved press.
    CHECK(untrusted(true) == 2);
}

TEST_CASE("a respawn ends the update it comes from inside of") {
    Session session;
    session.arm();
    session.spawned({});
    session.updateBegan(kWholeUpdate);
    // Another mod restarts the level from inside the update. What reaches
    // the lab until that update returns is not inside an update of the new
    // attempt's.
    session.spawned({});
    session.updating(1, kWholeUpdate);
    session.ownInput(kRespawnRelease);
    session.ownInput(press());
    session.updateEnded();
    session.afterStep({1, 0, 0, 0});

    ClickTrack track;
    track.clicks.push_back({press()});
    REQUIRE(session.start(track, {}, Scope::Every, {}, Timing::InSteps, {}) == Refusal::None);
    CHECK(session.recording().inputs.at(0) == Input{press(), 0});
}

TEST_CASE("what is left of an update that a respawn cut short gets no input of the replay that begins") {
    Bench bench;
    bench.timing = Timing::InSteps;
    bench.updateFirst = true;
    REQUIRE(recordAndStart(bench, {inside(press(), 0, 0.5, 0.5), inside(release(), 6, 0.5, 0.5)}) == Refusal::None);
    REQUIRE(bench.session.takeReset());
    bench.session.updateBegan(kWholeUpdate);
    bench.respawn();
    CHECK(bench.session.updating(1, kWholeUpdate).empty());
}

TEST_CASE("an input inside a step cannot be replayed where inputs land on steps") {
    Bench bench = splitLevel();
    bench.session.arm();
    bench.play(kHold, kLength);
    // Click Between Frames was switched to whole steps before the start.
    bench.timing = Timing::OnSteps;
    CHECK(bench.start() == Refusal::TimingChanged);
    CHECK(bench.session.progress().state == State::Armed);
}
