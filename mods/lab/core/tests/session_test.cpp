#include "lab/session.hpp"

#include "support.hpp"

#include <doctest/doctest.h>

#include <cstddef>
#include <functional>
#include <utility>
#include <vector>

using namespace engram;
using namespace engram::lab;
using namespace engram::lab::test;

namespace {

// A press at step 10 that is never let go, in a level whose gate at x 30
// wants the press between steps `earliest` and `latest`.
Bench holdLevel(int earliest = 6, int latest = 14) {
    Bench bench;
    bench.gates.push_back({30, 30.0 - latest, 30.0 - earliest});
    return bench;
}

const std::vector<Input> kHold = {{press(), 10}};
constexpr int kLength = 40;

// Four inputs, so that there are inputs left to play when playback ends.
const std::vector<Input> kTaps = {{press(), 10}, {release(), 20}, {press(), 25}, {release(), 30}};

// A level without gates in the first replay of `script`, with `steps` steps of
// it complete.
Bench replaying(const std::vector<Input>& script, int steps) {
    Bench bench;
    bench.session.arm();
    bench.play(script, kLength);
    REQUIRE(bench.start() == Refusal::None);
    REQUIRE(bench.session.takeReset());
    bench.respawn();
    for (int i = 0; i < steps; ++i) bench.step();
    return bench;
}

// Arms the lab, plays the hold through the gate and starts the sweep of
// every click.
Refusal recordAndStart(Bench& bench, Scope scope = Scope::Every, const ClickAnalysis& analysis = {}) {
    bench.session.arm();
    bench.play(kHold, kLength);
    return bench.start(scope, {}, analysis);
}

// Plays on to the last step of the first replay that moves a click.
void playSweepsFirstReplay(Bench& bench) {
    while (bench.session.progress().state != State::Sweeping || bench.steps != kLength) bench.tick();
}

// The hold's press swept one step early and one step late, with `spoil`
// called in both replays once `count` steps are complete. Returns how many of
// the two were not trusted.
int untrustedOf(bool late, int count, const std::function<void(Bench&)>& spoil) {
    Bench bench = holdLevel();
    bench.lateInputs = late;
    bench.duringReplay = [&](Bench& game, int step) {
        if (game.session.progress().state == State::Sweeping && step == count) spoil(game);
    };
    bench.session.arm();
    bench.play(kHold, kLength);
    Limits limits;
    limits.radius = 1;
    REQUIRE(bench.session.start(bench.track, {}, Scope::Every, limits, bench.timing, bench.seed) == Refusal::None);
    bench.replay();
    REQUIRE(bench.session.findings().size() == 1);
    return bench.session.findings()[0].result.untrustedRuns;
}

} // namespace

TEST_CASE("the lab replays a run twice, sweeps its click and goes back to watching") {
    Bench bench = holdLevel(6, 12);
    REQUIRE(recordAndStart(bench) == Refusal::None);
    CHECK(bench.session.progress().state == State::Verifying);
    bench.replay();

    CHECK(bench.session.progress().state == State::Armed);
    CHECK(bench.session.progress().notice == Notice::Done);
    CHECK(bench.paused);
    // The run after the last replay is the player's own again.
    CHECK(bench.session.progress().recording);

    REQUIRE(bench.session.findings().size() == 1);
    const SweepResult& result = bench.session.findings()[0].result;
    REQUIRE(result.clicks.size() == 1);
    CHECK(result.clicks[0].low == -4);
    CHECK(result.clicks[0].high == 2);
    CHECK(result.clicks[0].best == -1);
    CHECK(result.trusted());
    // Two unchanged replays, the six other shifts that pass and the two
    // beyond them.
    CHECK(bench.playbackAttempts == 10);

    const auto timings = handOver(bench.session, 77);
    REQUIRE(timings.size() == 1);
    CHECK(timings[0].kind == press());
    CHECK(timings[0].baselineX == 10);
    CHECK(timings[0].x == 9);
    CHECK(timings[0].lowX == 6);
    CHECK(timings[0].highX == 12);
    CHECK(timings[0].timeMs == 77);
    // Timings are handed over once.
    CHECK(handOver(bench.session, 78).empty());
    // Nothing the lab applied went into an attempt Engram had not marked.
    CHECK(bench.unmarkedInputs == 0);
}

TEST_CASE("an unchanged replay applies each input where the player made it") {
    Bench bench = holdLevel();
    REQUIRE(recordAndStart(bench) == Refusal::None);
    REQUIRE(bench.session.takeReset());
    bench.respawn();
    // The recording's steps, and the start of the one after them.
    for (int i = 0; i <= kLength; ++i) bench.step();

    REQUIRE(bench.tracks.size() == 1);
    REQUIRE(bench.tracks[0].clicks.size() == 1);
    REQUIRE(bench.track.clicks.size() >= 1);
    CHECK(bench.track.clicks[0].kind == press());
    CHECK(bench.track.clicks[0].x == bench.tracks[0].clicks[0].x);
    // Playback lets go of the button it still held at the recording's end.
    REQUIRE(bench.track.clicks.size() == 2);
    CHECK(bench.track.clicks[1].kind == release());
    CHECK_FALSE(bench.first.down);
}

TEST_CASE("verification finds where in a step the game applies inputs") {
    Bench before = holdLevel();
    REQUIRE(recordAndStart(before) == Refusal::None);
    before.replay();
    CHECK(before.session.progress().notice == Notice::Done);

    // The same level with inputs applied after the step's hook: the first
    // replay does not repeat the run, the other way of applying them does,
    // and the sweep finds the same window.
    Bench after = holdLevel();
    after.lateInputs = true;
    REQUIRE(recordAndStart(after) == Refusal::None);
    after.replay();
    CHECK(after.session.progress().notice == Notice::Done);
    CHECK(after.playbackAttempts == before.playbackAttempts + 1);
    CHECK(after.unmarkedInputs == 0);
    CHECK(after.session.findings().at(0).result.clicks[0].low == -4);
    CHECK(after.session.findings().at(0).result.clicks[0].high == 4);
    CHECK(after.session.findings().at(0).result.clicks[0].lowX == 6);
}

TEST_CASE("a run that does not repeat twice is refused and nothing is swept") {
    Bench bench = holdLevel();
    // The second unchanged replay takes another course.
    bench.duringReplay = [](Bench& game, int step) {
        if (game.playbackAttempts == 2 && step == 3) game.first.y += 1;
    };
    REQUIRE(recordAndStart(bench) == Refusal::None);
    bench.replay();

    CHECK(bench.session.progress().state == State::Armed);
    CHECK(bench.session.progress().notice == Notice::NotReproduced);
    CHECK(bench.paused);
    CHECK(bench.playbackAttempts == 2);
    CHECK(bench.session.findings().empty());
    CHECK(handOver(bench.session).empty());
}

TEST_CASE("a replay that dies where the run lived is not a repeat") {
    Bench bench = holdLevel();
    bench.duringReplay = [](Bench& game, int step) {
        if (step == 20) game.first.y = 0;
    };
    REQUIRE(recordAndStart(bench) == Refusal::None);
    bench.replay();
    CHECK(bench.session.progress().notice == Notice::NotReproduced);
    CHECK(bench.session.findings().empty());
}

TEST_CASE("a replay that respawns somewhere else stops the lab") {
    Bench bench = holdLevel();
    bench.onSpawn = [](Bench& game, int attempt) {
        if (attempt > 1) game.x = 1;
    };
    REQUIRE(recordAndStart(bench) == Refusal::None);
    bench.replay();

    CHECK(bench.session.progress().state == State::Armed);
    CHECK(bench.session.progress().notice == Notice::WrongStart);
    CHECK(bench.paused);
    CHECK(bench.playbackAttempts == 0);
}

TEST_CASE("a replay that leaves the run's course before the moved click is not trusted") {
    Bench clean = holdLevel();
    REQUIRE(recordAndStart(clean) == Refusal::None);
    clean.replay();
    REQUIRE(clean.session.findings().size() == 1);
    CHECK(clean.session.findings()[0].result.trusted());
    CHECK(handOver(clean.session).size() == 1);

    // The same, with the first replay of the sweep knocked off course at a
    // step no moved click can have reached.
    Bench shaken = holdLevel();
    shaken.duringReplay = [](Bench& game, int step) {
        if (game.playbackAttempts == 3 && step == 2) game.first.y += 1;
    };
    REQUIRE(recordAndStart(shaken) == Refusal::None);
    shaken.replay();
    REQUIRE(shaken.session.findings().size() == 1);
    CHECK_FALSE(shaken.session.findings()[0].result.trusted());
    CHECK(shaken.session.findings()[0].result.untrustedRuns == 1);
    CHECK(handOver(shaken.session).empty());
}

TEST_CASE("a replay whose click track is not the inputs the lab applied is not trusted") {
    const auto trusted = [](Bench bench) {
        REQUIRE(recordAndStart(bench) == Refusal::None);
        bench.replay();
        REQUIRE(bench.session.findings().size() == 1);
        const bool sent = !handOver(bench.session).empty();
        CHECK(sent == bench.session.findings()[0].result.trusted());
        return sent;
    };

    CHECK(trusted(holdLevel()));

    Bench lost = holdLevel();
    lost.loseTracks = true;
    CHECK_FALSE(trusted(lost));

    Bench cut = holdLevel();
    cut.spoilTrack = [](ClickTrack& track) { track.truncated = true; };
    CHECK_FALSE(trusted(cut));

    Bench other = holdLevel();
    other.spoilTrack = [](ClickTrack& track) { track.clicks.at(0).kind = release(); };
    CHECK_FALSE(trusted(other));

    Bench shorter = holdLevel();
    shorter.spoilTrack = [](ClickTrack& track) { track.clicks.clear(); };
    CHECK_FALSE(trusted(shorter));
}

TEST_CASE("an input of the player's own ends playback, which lets go of its buttons first") {
    Bench bench = replaying(kTaps, 15);
    REQUIRE(bench.first.down);
    REQUIRE(bench.track.clicks.size() == 1);

    // The player presses the button playback is holding.
    bench.step({{press(), 0}});
    CHECK(bench.session.progress().state == State::Armed);
    CHECK(bench.session.progress().notice == Notice::Interrupted);
    CHECK_FALSE(bench.session.takeReset());
    CHECK_FALSE(bench.session.takePause());
    // The game saw playback's release and then the player's press, so the
    // press is a press and the button is down because the player holds it.
    REQUIRE(bench.track.clicks.size() == 3);
    CHECK(bench.track.clicks[1].kind == release());
    CHECK(bench.track.clicks[2].kind == press());
    CHECK(bench.first.down);

    // No input follows: playback is over.
    for (int i = 0; i < 30; ++i) bench.step();
    CHECK(bench.track.clicks.size() == 3);
}

TEST_CASE("an input of the player's own goes in place of one of the replay's that is due at the same step") {
    // Ten steps are complete, and the press of step 10 is due before the
    // next.
    Bench bench = replaying(kTaps, 10);
    REQUIRE(bench.track.clicks.empty());
    bench.step({{release(2), 0}});
    CHECK(bench.session.progress().notice == Notice::Interrupted);
    for (int i = 0; i < kLength; ++i) bench.step();
    REQUIRE(bench.track.clicks.size() == 1);
    CHECK(bench.track.clicks[0].kind == release(2));
}

TEST_CASE("the release that the game begins an attempt with is no input of the run or of the player") {
    Bench bench = replaying(kTaps, 1);
    CHECK(bench.session.recording().inputs == kTaps);
    CHECK_FALSE(bench.session.recording().heldAtStart);
    CHECK(bench.session.replaying());

    // So is one that follows from a key that was down since before a restart,
    // until the replay's first input. From there it is the player's.
    bench.step({{release(), 0}});
    CHECK(bench.session.replaying());
    while (bench.steps <= 10) bench.step();
    REQUIRE(bench.first.down);
    bench.step({{release(), 0}});
    CHECK(bench.session.progress().notice == Notice::Interrupted);
}

TEST_CASE("a press in a run's first step stays down in its replays") {
    // The player dies at the gate unless the button is down from the start.
    Bench bench;
    bench.gates.push_back({30, 30, 30});
    bench.session.arm();
    bench.play({{press(), 0}}, kLength);
    REQUIRE_FALSE(bench.dead);
    REQUIRE(bench.start() == Refusal::None);
    bench.replay();
    CHECK(bench.session.progress().notice == Notice::Done);
    REQUIRE(bench.session.findings().size() == 1);
    CHECK(bench.session.findings()[0].result.clicks[0].high == 0);
}

TEST_CASE("a run that begins with the button held is replayed with the hold and swept from the next click on") {
    // The player passes the gates only when the hold ends at step 10 or one
    // step earlier.
    Bench bench;
    bench.gates.push_back({10, 8, 10});
    bench.gates.push_back({15, 3, 6});
    bench.holding = true;
    bench.session.arm();
    bench.play({{release(), 10}, {press(), 20}}, kLength);
    REQUIRE_FALSE(bench.dead);
    REQUIRE(bench.start() == Refusal::None);
    REQUIRE(bench.session.recording().heldAtStart);

    bench.holding = false;
    bench.replay();
    CHECK(bench.session.progress().notice == Notice::Done);
    REQUIRE(bench.session.findings().size() == 2);
    const SweepResult& held = bench.session.findings()[0].result;
    CHECK(held.trusted());
    REQUIRE(held.clicks.size() == 1);
    CHECK(held.clicks[0].input == 1);
    CHECK(held.clicks[0].low == -1);
    CHECK(held.clicks[0].high == 0);
    CHECK(bench.session.findings()[1].result.clicks[0].input == 2);
}

TEST_CASE("only the press that the game begins a run with is a hold from before it") {
    const auto heldAtStart = [](Bench& bench, const std::vector<Input>& script) {
        bench.play(script, kLength);
        Bench copy = bench;
        REQUIRE(copy.start() == Refusal::None);
        return copy.session.recording().heldAtStart;
    };
    Bench bench;
    bench.session.arm();
    bench.holding = true;
    CHECK(heldAtStart(bench, kHold));
    bench.holding = false;
    CHECK_FALSE(heldAtStart(bench, kHold));
    CHECK_FALSE(heldAtStart(bench, {{press(), 0}}));

    // Where the game sent no input of its own, the first press is a click.
    bench.respawn();
    bench.queued.reset();
    for (int i = 0; i < 5; ++i) bench.step();
    bench.step({{press(), 5}});
    REQUIRE(bench.start() == Refusal::None);
    CHECK_FALSE(bench.session.recording().heldAtStart);
}

TEST_CASE("a run of nothing but a hold from before it has no input to sweep") {
    Bench bench;
    bench.holding = true;
    bench.session.arm();
    bench.play({}, kLength);
    CHECK(bench.start() == Refusal::NoInputs);
}

TEST_CASE("a button that the player holds at a replay's respawn takes the level over") {
    Bench bench;
    bench.session.arm();
    bench.play(kTaps, kLength);
    REQUIRE(bench.start() == Refusal::None);
    bench.holding = true;
    bench.tick();
    CHECK(bench.session.progress().notice == Notice::Interrupted);
    CHECK(bench.first.down);
    for (int i = 0; i < kLength; ++i) bench.step();
    CHECK(bench.track.clicks.size() == 1);
}

TEST_CASE("playback lets go of the second player's button too") {
    Bench bench = replaying({{press(2), 10}}, 15);
    bench.step({{press(), 0}});
    REQUIRE(bench.track.clicks.size() == 3);
    CHECK(bench.track.clicks[1].kind == release(2));
    CHECK(bench.track.clicks[2].kind == press());
}

TEST_CASE("a restart in the middle of a replay stops the lab") {
    Bench bench = holdLevel();
    REQUIRE(recordAndStart(bench) == Refusal::None);
    REQUIRE(bench.session.takeReset());
    bench.respawn();
    for (int i = 0; i < 15; ++i) bench.step();

    REQUIRE(bench.first.down);
    bench.respawn();
    CHECK(bench.session.progress().state == State::Armed);
    CHECK(bench.session.progress().notice == Notice::Restarted);
    CHECK(bench.session.progress().recording);
    CHECK_FALSE(bench.session.takePause());
    // The restart let go of the button itself. A release from the lab now
    // would land in the player's own attempt.
    CHECK(bench.session.takeReleases().count == 0);
}

TEST_CASE("a death after a replay's end waits for the game's own respawn") {
    // Right after the recording's end the level kills, and the game runs
    // several steps before the session's requests are looked at. The game's
    // respawn then arrives on its own time; a restart by the lab on top of
    // it would cut a replay short.
    Bench bench = holdLevel();
    bench.gates.push_back({42, 0, 0});
    bench.stepsPerFrame = 4;
    REQUIRE(recordAndStart(bench) == Refusal::None);
    bench.replay();

    CHECK(bench.session.progress().notice == Notice::Done);
    REQUIRE(bench.session.findings().size() == 1);
    CHECK(bench.session.findings()[0].result.clicks[0].low == -4);
    CHECK(bench.session.findings()[0].result.clicks[0].high == 4);
}

TEST_CASE("the lab starts only from a run recorded since its respawn") {
    // Armed in the middle of an attempt: its start was not seen.
    Bench mid = holdLevel();
    mid.play(kHold, 20);
    mid.session.arm();
    for (int i = 0; i < 20; ++i) mid.step();
    CHECK(mid.session.start(mid.track, {}, Scope::Every, {}, mid.timing, mid.seed) == Refusal::NotRecording);
    CHECK(mid.session.progress().state == State::Armed);

    // A run that died is not one to repeat.
    Bench died = holdLevel(20, 25);
    died.session.arm();
    died.play(kHold, kLength);
    REQUIRE(died.dead);
    CHECK(died.session.start(died.track, {}, Scope::Every, {}, died.timing, died.seed) == Refusal::NotRecording);

    Bench whole = holdLevel();
    CHECK(recordAndStart(whole) == Refusal::None);
}

TEST_CASE("a run longer than a recording holds is not recorded") {
    Bench fits;
    fits.session.arm();
    fits.play(kHold, kMaxSteps);
    CHECK(fits.session.start(fits.track, {}, Scope::Every, {}, fits.timing, fits.seed) == Refusal::None);

    Bench longer;
    longer.session.arm();
    longer.play(kHold, kMaxSteps + 1);
    CHECK(longer.session.start(longer.track, {}, Scope::Every, {}, longer.timing, longer.seed) == Refusal::NotRecording);
}

TEST_CASE("without a flagged click in the run the lab does not start") {
    Bench none = holdLevel();
    CHECK(recordAndStart(none, Scope::Flagged) == Refusal::NothingFlagged);
    CHECK(none.session.progress().state == State::Armed);
    CHECK_FALSE(none.session.takeReset());

    Bench flagged = holdLevel();
    CHECK(recordAndStart(flagged, Scope::Flagged, analysisOf({stat(press(), 6, 14, true)})) == Refusal::None);
}

TEST_CASE("a flagged chain is swept jointly and gives a timing for each of its clicks") {
    // A press at step 10 and a release at step 20. The first gate depends on
    // the press alone, the second on both.
    Bench bench;
    bench.gates.push_back({15, 3, 7});
    bench.gates.push_back({24, 4, 8});
    bench.session.arm();
    bench.play({{press(), 10}, {release(), 20}}, kLength);
    const ClickAnalysis analysis = analysisOf({stat(press(), 8, 12), stat(release(), 18, 22)}, {{0, 1}});
    REQUIRE(bench.session.start(bench.track, analysis, Scope::Flagged, {}, bench.timing, bench.seed) == Refusal::None);
    bench.replay();

    REQUIRE(bench.session.progress().notice == Notice::Done);
    REQUIRE(bench.session.findings().size() == 1);
    const SweepResult& result = bench.session.findings()[0].result;
    REQUIRE(result.clicks.size() == 2);
    CHECK(result.clicks[0].low == -2);
    CHECK(result.clicks[0].high == 2);
    CHECK(result.clicks[1].low == -1);
    CHECK(result.clicks[1].high == 1);

    const auto timings = handOver(bench.session);
    REQUIRE(timings.size() == 2);
    CHECK(timings[0].clicks == 2);
    CHECK(timings[0].lowX == 8);
    CHECK(timings[0].highX == 12);
    CHECK(timings[1].kind == release());
    CHECK(timings[1].lowX == 19);
    CHECK(timings[1].highX == 21);
}

TEST_CASE("disarming in the middle of a replay ends it and lets go of what playback holds") {
    Bench bench = replaying(kTaps, 15);
    REQUIRE(bench.first.down);

    bench.session.disarm();
    bench.letGo();
    CHECK(bench.session.progress().state == State::Disarmed);
    CHECK_FALSE(bench.session.replaying());
    REQUIRE(bench.track.clicks.size() == 2);
    CHECK(bench.track.clicks[1].kind == release());
    for (int i = 0; i < kLength; ++i) bench.step();
    CHECK(bench.track.clicks.size() == 2);
}

TEST_CASE("disarming forgets what was asked of the game") {
    Bench asked;
    REQUIRE(recordAndStart(asked) == Refusal::None);
    asked.session.disarm();
    asked.session.arm();
    CHECK_FALSE(asked.session.takeReset());

    Bench stopped = replaying(kTaps, 5);
    stopped.session.stop(Notice::NotFlagged);
    stopped.session.disarm();
    stopped.session.arm();
    CHECK_FALSE(stopped.session.takePause());

    Bench passed = replaying(kTaps, 0);
    playSweepsFirstReplay(passed);
    CHECK(passed.session.beforeStep().empty());
    REQUIRE(passed.session.wantsTrack());
    passed.session.disarm();
    CHECK_FALSE(passed.session.wantsTrack());
}

TEST_CASE("arming, stopping and disarming change nothing out of turn") {
    Session disarmed;
    disarmed.stop(Notice::None);
    CHECK(disarmed.progress().state == State::Disarmed);

    Bench recording;
    recording.session.arm();
    recording.play(kTaps, kLength);
    recording.session.stop(Notice::None);
    CHECK(recording.session.progress().recording);

    Bench playing = replaying(kTaps, 5);
    playing.session.arm();
    CHECK(playing.session.progress().state == State::Verifying);
}

TEST_CASE("what is left of an attempt after its replay stopped is not recorded") {
    Bench bench = replaying(kTaps, 5);
    bench.session.stop(Notice::None);
    CHECK_FALSE(bench.session.progress().recording);
    for (int i = 0; i < 10; ++i) bench.step();
    CHECK(bench.start() == Refusal::NotRecording);
}

TEST_CASE("a replay of a sweep lets go of its button when it ends") {
    Bench bench = replaying(kHold, 0);
    playSweepsFirstReplay(bench);
    REQUIRE(bench.first.down);
    bench.step();
    CHECK_FALSE(bench.session.replaying());
    CHECK_FALSE(bench.first.down);
}

TEST_CASE("a second player that leaves the course alone is noticed") {
    const auto noticeWith = [](float by) {
        Bench bench = holdLevel();
        bench.dual = true;
        bench.duringReplay = [by](Bench& game, int step) {
            if (step == 20) game.second.y += by;
        };
        REQUIRE(recordAndStart(bench) == Refusal::None);
        bench.replay();
        return bench.session.progress().notice;
    };
    CHECK(noticeWith(0) == Notice::Done);
    CHECK(noticeWith(1) == Notice::NotReproduced);
}

TEST_CASE("a run in which the player was hit and lived is not measured") {
    // The gate wants the press later than it was made.
    Bench bench = holdLevel(12, 14);
    bench.noclip = true;
    CHECK(recordAndStart(bench) == Refusal::Noclip);
    CHECK(bench.session.progress().state == State::Armed);

    // The next run is recorded afresh.
    bench.noclip = false;
    bench.gates.clear();
    bench.play(kHold, kLength);
    CHECK(bench.start() == Refusal::None);
}

TEST_CASE("a replay in which the player was hit and lived stops the lab and leaves no window") {
    // The recorded press passes the gate, and one step later does not.
    Bench bench = holdLevel(6, 10);
    bench.noclip = true;
    REQUIRE(recordAndStart(bench) == Refusal::None);
    bench.replay();
    CHECK(bench.session.progress().state == State::Armed);
    CHECK(bench.session.progress().notice == Notice::Noclip);
    CHECK(bench.paused);
    CHECK_FALSE(bench.first.down);
    CHECK(bench.session.findings().empty());
    CHECK(handOver(bench.session).empty());
}

TEST_CASE("the progress names the sweep and the replay in hand") {
    Bench bench = holdLevel();
    bench.session.arm();
    CHECK(bench.session.progress() == Progress{State::Armed, Notice::None, false, 0, 0, 0});
    bench.play(kHold, kLength);
    CHECK(bench.session.progress().recording);

    REQUIRE(bench.session.start(bench.track, {}, Scope::Every, {}, bench.timing, bench.seed) == Refusal::None);
    CHECK(bench.session.progress().state == State::Verifying);
    // Two unchanged replays, then one replay of the sweep.
    for (int run = 0; run < 3; ++run) {
        REQUIRE(bench.session.takeReset());
        bench.respawn();
        for (int i = 0; i <= kLength; ++i) bench.step();
    }
    CHECK(bench.session.progress() == Progress{State::Sweeping, Notice::None, false, 1, 1, 1});
}

TEST_CASE("a death in the step of a moved click is the click's, wherever the game applies inputs") {
    for (const bool late : {false, true}) {
        CAPTURE(late);
        // The gate right behind the press needs it made by its recorded
        // step: one step later dies at once.
        Bench bench;
        bench.lateInputs = late;
        bench.gates.push_back({11, 1, 100});
        REQUIRE(recordAndStart(bench) == Refusal::None);
        bench.replay();

        REQUIRE(bench.session.findings().size() == 1);
        const SweepResult& result = bench.session.findings()[0].result;
        CHECK(result.trusted());
        CHECK(result.clicks[0].high == 0);
        CHECK_FALSE(result.clicks[0].highOpen);
    }
}

TEST_CASE("a death counts against a moved click from the step the click can act in") {
    // Moved a step early, the press acts in the game's work that follows 9
    // complete steps, and moved a step late, in the work that follows 10,
    // wherever in a step the game applies inputs. A death with fewer steps
    // complete is not the press's doing.
    const auto kill = [](Bench& game) { game.die(); };
    for (const bool late : {false, true}) {
        CAPTURE(late);
        CHECK(untrustedOf(late, 9, kill) == 2);
        CHECK(untrustedOf(late, 10, kill) == 1);
        CHECK(untrustedOf(late, 11, kill) == 0);
    }
}

TEST_CASE("a replay must be on the recording's course up to the step of the moved click and no further") {
    // A change made with N steps complete shows in the frame after step
    // N + 1. A replay must match the recording up to the step of its moved
    // click: 9 and 10 where inputs go in before a step, and one more where
    // they go in after it, because the press is then counted a step later.
    const auto shake = [](Bench& game) { game.first.y += 1; };
    CHECK(untrustedOf(false, 8, shake) == 2);
    CHECK(untrustedOf(false, 9, shake) == 1);
    CHECK(untrustedOf(false, 10, shake) == 0);

    CHECK(untrustedOf(true, 9, shake) == 2);
    CHECK(untrustedOf(true, 10, shake) == 1);
    CHECK(untrustedOf(true, 11, shake) == 0);
}

TEST_CASE("a replay that dies in the recording's last step did not pass") {
    for (const bool late : {false, true}) {
        CAPTURE(late);
        // The gate is reached in the last step, and only the recorded press
        // clears it.
        Bench bench;
        bench.lateInputs = late;
        bench.gates.push_back({kLength, 30, 30});
        REQUIRE(recordAndStart(bench) == Refusal::None);
        bench.replay();

        REQUIRE(bench.session.progress().notice == Notice::Done);
        REQUIRE(bench.session.findings().size() == 1);
        const ClickWindow& window = bench.session.findings()[0].result.clicks[0];
        CHECK(window.low == 0);
        CHECK(window.high == 0);
        CHECK_FALSE(window.lowOpen);
        CHECK_FALSE(window.highOpen);
    }
}

TEST_CASE("a run that dies in its last step when replayed does not repeat") {
    const auto notice = [](bool dies) {
        Bench bench = holdLevel();
        bench.duringReplay = [dies](Bench& game, int step) {
            if (dies && game.session.progress().state == State::Verifying && step == kLength) game.die();
        };
        REQUIRE(recordAndStart(bench) == Refusal::None);
        bench.replay();
        return bench.session.progress().notice;
    };

    CHECK(notice(false) == Notice::Done);
    CHECK(notice(true) == Notice::NotReproduced);
}

TEST_CASE("a step the session is not told the start of is not counted past the recording's end") {
    Bench bench = holdLevel();
    REQUIRE(recordAndStart(bench) == Refusal::None);
    REQUIRE(bench.session.takeReset());
    bench.respawn();
    for (int i = 0; i < kLength; ++i) bench.step();

    // The recording has no frame for a step after its last.
    CHECK(bench.session.afterStep(bench.frame()).empty());
    CHECK_FALSE(bench.session.takeReset());
    bench.step();
    CHECK(bench.session.takeReset());
}

TEST_CASE("stopping between a replay's pass and its click track asks for nothing more") {
    Bench bench = holdLevel();
    REQUIRE(recordAndStart(bench) == Refusal::None);
    // Up to the last step of the sweep's first replay, which passes.
    while (!(bench.session.progress().state == State::Sweeping && bench.steps == kLength)) bench.tick();
    CHECK(bench.session.beforeStep().empty());
    REQUIRE(bench.session.wantsTrack());

    bench.session.stop(Notice::None);
    CHECK_FALSE(bench.session.wantsTrack());
    bench.session.runTrack(&bench.track);
    CHECK_FALSE(bench.session.takeReset());
    // The button the replay held to its end is still let go.
    CHECK(bench.session.takeReleases().count == 1);
}

TEST_CASE("a respawn before a pass's click track is read leaves the pass unconfirmed") {
    Bench bench = holdLevel();
    REQUIRE(recordAndStart(bench) == Refusal::None);
    while (!(bench.session.progress().state == State::Sweeping && bench.steps == kLength)) bench.tick();
    CHECK(bench.session.beforeStep().empty());
    REQUIRE(bench.session.wantsTrack());

    // The next attempt's track is not the replay's.
    bench.respawn();
    CHECK_FALSE(bench.session.wantsTrack());
    bench.replay();

    REQUIRE(bench.session.findings().size() == 1);
    CHECK(bench.session.findings()[0].result.untrustedRuns == 1);
}

TEST_CASE("an input between two replays leaves the sweep running") {
    Bench bench = holdLevel();
    REQUIRE(recordAndStart(bench) == Refusal::None);
    REQUIRE(bench.session.takeReset());
    bench.respawn();
    for (int i = 0; i <= kLength; ++i) bench.step();

    // The replay is over and the next has not respawned yet.
    bench.own(press());
    CHECK(bench.session.progress().state == State::Verifying);
    CHECK(bench.session.progress().notice == Notice::None);
    CHECK(bench.session.takeReset());
}

TEST_CASE("an input made after the recording's last step is replayed after it") {
    Bench bench;
    bench.session.arm();
    bench.play({{press(), 10}, {release(), 20}}, kLength);
    // Pressed between the last step and the pause.
    bench.own(press());
    REQUIRE(bench.session.start(bench.track, {}, Scope::Every, {}, bench.timing, bench.seed) == Refusal::None);
    REQUIRE(bench.session.takeReset());
    bench.respawn();
    for (int i = 0; i <= kLength; ++i) bench.step();

    // The run's three inputs, and the release that ends playback.
    REQUIRE(bench.tracks.size() == 1);
    REQUIRE(bench.track.clicks.size() == 4);
    CHECK(bench.track.clicks[2].kind == press());
    CHECK(bench.track.clicks[2].x == bench.tracks[0].clicks[2].x);
    CHECK(bench.track.clicks[3].kind == release());
}

TEST_CASE("a moved click's position is read where the replay made it, also when it passed another input") {
    // The second player's press at step 12 does nothing in this level. From
    // three steps late on, the first player's press comes after it.
    Bench bench = holdLevel();
    bench.session.arm();
    bench.play({{press(), 10}, {press(2), 12}}, kLength);
    REQUIRE(bench.session.start(bench.track, {}, Scope::Every, {}, bench.timing, bench.seed) == Refusal::None);
    bench.replay();

    REQUIRE(bench.session.findings().size() == 2);
    const ClickWindow& window = bench.session.findings()[0].result.clicks[0];
    CHECK(window.high == 4);
    CHECK(window.highX == 14);
    CHECK(window.lowX == 6);
    CHECK(bench.session.findings()[0].result.trusted());
}

TEST_CASE("a replay's attempt is marked before its first step, unless the player took it over first") {
    Bench bench = holdLevel();
    REQUIRE(recordAndStart(bench) == Refusal::None);
    REQUIRE(bench.session.takeReset());
    bench.respawn();
    CHECK(bench.session.takeMark());
    // Once for each attempt.
    CHECK_FALSE(bench.session.takeMark());

    Bench taken = holdLevel();
    REQUIRE(recordAndStart(taken) == Refusal::None);
    REQUIRE(taken.session.takeReset());
    taken.respawn();
    taken.own(press());
    CHECK(taken.session.progress().notice == Notice::Interrupted);
    CHECK_FALSE(taken.session.takeMark());
    for (int i = 0; i < kLength; ++i) taken.step();
    CHECK(taken.unmarkedInputs == 0);
    CHECK_FALSE(taken.marked);
}

TEST_CASE("starting again verifies again and forgets the earlier sweeps") {
    // Inputs go in after the step here, which the first start has to find
    // out, and so has the second.
    Bench bench = holdLevel();
    bench.lateInputs = true;
    REQUIRE(recordAndStart(bench) == Refusal::None);
    bench.replay();
    REQUIRE(bench.session.progress().notice == Notice::Done);
    const int first = bench.playbackAttempts;

    bench.paused = false;
    REQUIRE(recordAndStart(bench) == Refusal::None);
    bench.replay();

    CHECK(bench.session.progress().notice == Notice::Done);
    CHECK(bench.playbackAttempts == 2 * first);
    CHECK(bench.session.findings().size() == 1);
}

TEST_CASE("stopping the lab calls off the restart it had asked for") {
    Bench going = holdLevel();
    REQUIRE(recordAndStart(going) == Refusal::None);
    CHECK(going.session.takeReset());

    Bench stopped = holdLevel();
    REQUIRE(recordAndStart(stopped) == Refusal::None);
    stopped.session.stop(Notice::None);
    CHECK_FALSE(stopped.session.takeReset());
    CHECK(stopped.session.progress().state == State::Armed);
}

TEST_CASE("the lab pauses the game when it stops for a reason the player cannot see") {
    const auto pauses = [](Notice why) {
        Bench bench = holdLevel();
        REQUIRE(recordAndStart(bench) == Refusal::None);
        bench.session.stop(why);
        CHECK(bench.session.progress().notice == why);
        return bench.session.takePause();
    };

    CHECK(pauses(Notice::NotFlagged));
    CHECK(pauses(Notice::NotReproduced));
    // The game shows its own screen at the level's end, and a player who
    // took over or restarted is playing.
    CHECK_FALSE(pauses(Notice::LevelEnded));
    CHECK_FALSE(pauses(Notice::Interrupted));
    CHECK_FALSE(pauses(Notice::Restarted));
}

TEST_CASE("a click on its own is moved as far as the single limit, and a chain as far as the joint one") {
    Limits limits;
    limits.radius = 3;
    limits.jointRadius = 1;
    const std::vector<Input> tap = {{press(), 10}, {release(), 20}};

    // No gate: every replay passes, and each window ends at its limit.
    Bench single;
    single.session.arm();
    single.play(tap, kLength);
    REQUIRE(single.session.start(single.track, {}, Scope::Every, limits, single.timing, single.seed) == Refusal::None);
    single.replay();
    REQUIRE(single.session.findings().size() == 2);
    CHECK(single.session.findings()[0].result.clicks[0].high == 3);
    CHECK(single.session.findings()[0].result.clicks[0].highOpen);

    Bench chain;
    chain.session.arm();
    chain.play(tap, kLength);
    const ClickAnalysis analysis = analysisOf({stat(press(), 8, 12), stat(release(), 18, 22)}, {{0, 1}});
    REQUIRE(chain.session.start(chain.track, analysis, Scope::Flagged, limits, chain.timing, chain.seed) == Refusal::None);
    chain.replay();
    REQUIRE(chain.session.findings().size() == 1);
    CHECK(chain.session.findings()[0].result.clicks[0].high == 1);
    CHECK(chain.session.findings()[0].result.clicks[0].highOpen);

    // Every sweep goes by its own target, not by the first one's.
    Bench mixed;
    mixed.session.arm();
    mixed.play({{press(), 5}, {release(), 12}, {press(), 19}, {release(), 26}, {press(), 33}}, kLength);
    const ClickAnalysis flagged = analysisOf(
        {stat(press(), 4, 6), stat(release(), 11, 13), stat(press(), 18, 20), stat(release(), 25, 27),
         stat(press(), 32, 34, true)},
        {{0, 1}, {2, 3}}
    );
    REQUIRE(mixed.start(Scope::Flagged, limits, flagged) == Refusal::None);
    mixed.replay();
    REQUIRE(mixed.session.findings().size() == 3);
    CHECK(mixed.session.findings()[1].result.clicks[0].high == 1);
    CHECK(mixed.session.findings()[2].result.clicks[0].high == 3);
}

TEST_CASE("a run with more inputs than a recording holds is not recorded") {
    const auto tapped = [](int inputs) {
        Bench bench;
        bench.session.arm();
        bench.respawn();
        bench.applyQueued();
        for (int i = 0; i < inputs; ++i) bench.own(i % 2 == 0 ? press() : release());
        for (int i = 0; i < 10; ++i) bench.step();
        return bench.session.start(bench.track, {}, Scope::Every, {}, bench.timing, bench.seed);
    };

    CHECK(tapped(static_cast<int>(kMaxInputs)) == Refusal::None);
    CHECK(tapped(static_cast<int>(kMaxInputs) + 1) == Refusal::NotRecording);
}

TEST_CASE("timings Engram did not keep are not offered again, and the finding says so") {
    Bench bench = holdLevel();
    REQUIRE(recordAndStart(bench) == Refusal::None);
    bench.replay();
    REQUIRE(bench.session.findings().size() == 1);
    CHECK(bench.session.findings()[0].handover == Handover::Waiting);

    CHECK(handOver(bench.session, 0, false).size() == 1);
    CHECK(bench.session.findings()[0].handover == Handover::Refused);
    CHECK(handOver(bench.session).empty());

    Bench kept = holdLevel();
    REQUIRE(recordAndStart(kept) == Refusal::None);
    kept.replay();
    CHECK(handOver(kept.session).size() == 1);
    CHECK(kept.session.findings()[0].handover == Handover::Sent);
}

namespace {

// The hold's level with a random trigger that picks before step `at`, and
// everything the lab made of a run on it.
Bench randomLevel(int at) {
    Bench bench = holdLevel();
    bench.level = [at](Bench& game) {
        if (game.steps == at) game.pick(3);
    };
    return bench;
}

// Runs of a level that is a hundred units long, as Engram logs them: its
// attempts, and the clicks of each at `xs`, press and release in turn.
struct Played {
    LevelLog log;
    ClickLog clicks;

    void add(Outcome outcome, double endX, ClickTrack track) {
        Attempt attempt;
        attempt.levelId = 1;
        attempt.session = "s";
        attempt.id = std::to_string(log.attempts.size());
        attempt.endPct = endX;
        attempt.endX = endX;
        attempt.outcome = outcome;
        track.attempt = attempt.id;
        clicks.tracks.push_back(std::move(track));
        log.attempts.push_back(std::move(attempt));
    }

    void pass(const std::vector<double>& xs) {
        ClickTrack track;
        for (std::size_t i = 0; i < xs.size(); ++i) {
            Click click;
            click.kind = i % 2 == 0 ? press() : release();
            click.x = xs[i];
            click.pct = xs[i];
            click.speed = 240;
            track.clicks.push_back(click);
        }
        this->add(Outcome::Completed, 100, std::move(track));
    }

    ClickAnalysis analysis() const {
        Config config;
        config.clickMinPasses = 1;
        return analyzeClicks(log, clicks, analyze(log, config), config);
    }
};

// Records `script`, pauses at `pausedAt`, sweeps every click and gives the
// timings to a store, as the mod layer does.
LabNotes swept(Played& played, Bench& bench, const std::vector<Input>& script, int pausedAt) {
    bench.session.arm();
    bench.play(script, pausedAt);
    Limits limits;
    limits.radius = 4;
    REQUIRE(bench.session.start(bench.track, played.analysis(), Scope::Every, limits, bench.timing, bench.seed) == Refusal::None);
    // The restart for the replays ends the run where it was paused.
    played.add(Outcome::Aborted, pausedAt, bench.track);
    bench.replay();
    LabNotes notes = LabNotes::load({});
    for (const LabTiming& timing : handOver(bench.session)) {
        REQUIRE(notes.add(timing, played.analysis().tolerancePct));
    }
    return notes;
}

} // namespace

TEST_CASE("a random level whose replays pick the same is swept, and what is found is of its case") {
    for (const int at : {5, 20}) {
        Bench bench = randomLevel(at);
        REQUIRE(recordAndStart(bench) == Refusal::None);
        bench.replay();
        CHECK(bench.session.progress().notice == Notice::Done);
        REQUIRE(bench.session.findings().size() == 1);
        CHECK(bench.session.findings()[0].result.trusted());
        const auto timings = handOver(bench.session);
        REQUIRE(timings.size() == 1);
        REQUIRE(timings[0].ofCase);
        CHECK(timings[0].ofCase->seed == 5);
    }
}

TEST_CASE("a finding is of one case when the seed is fixed or the level picked, and otherwise of none") {
    const auto ofCase = [](bool fixed, bool picks) {
        Bench bench = picks ? randomLevel(5) : holdLevel();
        bench.seed.fixed = fixed;
        bench.session.arm();
        bench.play(kHold, kLength);
        REQUIRE(bench.start() == Refusal::None);
        bench.replay();
        const auto timings = handOver(bench.session);
        REQUIRE(timings.size() == 1);
        return timings[0].ofCase.has_value();
    };
    CHECK_FALSE(ofCase(false, false));
    CHECK(ofCase(true, false));
    CHECK(ofCase(false, true));
}

TEST_CASE("a run played on from a sweep is of one case only when the swept run was") {
    for (const bool fixed : {false, true}) {
        Bench bench = holdLevel();
        bench.seed.fixed = fixed;
        REQUIRE(recordAndStart(bench) == Refusal::None);
        bench.replay();
        REQUIRE(bench.session.progress().notice == Notice::Done);
        // The attempt that begins as the sweep ends has the seed still.
        CHECK(bench.session.runSeed(bench.seed.key, {SeedSource::Lab, 5, {}}).fixed == fixed);
        CHECK(bench.session.runSeed(bench.seed.key, {SeedSource::Case, 5, "one"}).fixed);
        CHECK_FALSE(bench.session.runSeed(bench.seed.key, {SeedSource::Game, 5, {}}).fixed);
    }
}

TEST_CASE("a replay that starts from another seed stops the lab") {
    Bench bench = randomLevel(5);
    bench.replaySeed = 6;
    REQUIRE(recordAndStart(bench) == Refusal::None);
    bench.replay();
    CHECK(bench.session.progress().notice == Notice::SeedLost);
    CHECK(bench.paused);
    CHECK(bench.session.findings().empty());
}

TEST_CASE("a level that does something else in an unchanged replay is not swept, though the player's path is the same") {
    // Another mod drew from the generator before the level did.
    Bench drawn = randomLevel(20);
    drawn.duringReplay = [](Bench& game, int step) {
        if (step == 15) game.random += 1;
    };
    REQUIRE(recordAndStart(drawn) == Refusal::None);
    drawn.replay();
    CHECK(drawn.session.progress().notice == Notice::LayoutChanged);
    CHECK(drawn.session.findings().empty());

    // The level toggles another group without a random trigger.
    Bench toggled = holdLevel();
    toggled.level = [](Bench& game) {
        if (game.steps == 20) game.session.acted(game.session.playing() ? 1 : 2);
    };
    REQUIRE(recordAndStart(toggled) == Refusal::None);
    toggled.replay();
    CHECK(toggled.session.progress().notice == Notice::LayoutChanged);
    CHECK(toggled.session.findings().empty());

    // The same two without a difference are swept.
    toggled = holdLevel();
    toggled.level = [](Bench& game) {
        if (game.steps == 20) game.session.acted(2);
    };
    REQUIRE(recordAndStart(toggled) == Refusal::None);
    toggled.replay();
    CHECK(toggled.session.progress().notice == Notice::Done);
}

TEST_CASE("a sweep's replay that picks something else after the moved click is not trusted, passed or died") {
    const auto untrusted = [](bool dies, const std::function<void(Bench&)>& spoil) {
        Bench bench = randomLevel(20);
        return [&, dies] {
            bench.duringReplay = [&](Bench& game, int step) {
                if (game.session.progress().state != State::Sweeping) return;
                if (step == 15) spoil(game);
                if (step == 25 && dies) game.first.y = 100;
            };
            bench.session.arm();
            bench.play(kHold, kLength);
            Limits limits;
            limits.radius = 1;
            REQUIRE(bench.start(Scope::Every, limits) == Refusal::None);
            bench.replay();
            REQUIRE(bench.session.findings().size() == 1);
            return bench.session.findings()[0].result.untrustedRuns;
        }();
    };
    const auto nothing = [](Bench&) {};
    const auto otherState = [](Bench& game) { game.random += 1; };
    const auto extraPick = [](Bench& game) { game.pick(4); };
    for (const bool dies : {false, true}) {
        CHECK(untrusted(dies, nothing) == 0);
        CHECK(untrusted(dies, otherState) == 2);
        CHECK(untrusted(dies, extraPick) == 2);
    }
}

TEST_CASE("a pick that a sweep's replay leaves out makes a pass untrusted") {
    Bench bench = holdLevel();
    bench.level = [](Bench& game) {
        if (game.steps == 20 && game.session.progress().state != State::Sweeping) game.pick(3);
    };
    REQUIRE(recordAndStart(bench) == Refusal::None);
    bench.replay();
    REQUIRE(bench.session.findings().size() == 1);
    CHECK_FALSE(bench.session.findings()[0].result.trusted());
}

TEST_CASE("a moved click may move the moment of a pick and the groups after it") {
    Bench bench = holdLevel();
    // The trigger is where the player's height meets it.
    bool picked = false;
    bench.onSpawn = [&](Bench&, int) { picked = false; };
    bench.level = [&](Bench& game) {
        if (game.first.y < 10 || picked) return;
        picked = true;
        game.pick(3);
    };
    REQUIRE(recordAndStart(bench) == Refusal::None);
    bench.replay();
    CHECK(bench.session.progress().notice == Notice::Done);
    REQUIRE(bench.session.findings().size() == 1);
    CHECK(bench.session.findings()[0].result.trusted());
}

TEST_CASE("the timings of a run paused inside the section are used for its clicks") {
    // Three passes with the clicks in the same places each time, and a run
    // with each click four units later that never reaches the section's end.
    Played played;
    for (int i = 0; i < 3; ++i) played.pass({10, 24});
    Bench bench;
    const LabNotes notes = swept(played, bench, {{press(), 14}, {release(), 28}}, 40);
    REQUIRE(notes.timings().size() == 2);

    const ClickAnalysis analysis = played.analysis();
    const std::vector<ClickStat>& clicks = analysis.sections[0].patterns[0].clicks;
    // The run is no pass, so the ranges are as they were.
    REQUIRE(clicks[0].highX == 10);
    const std::vector<LabTiming> own = sectionTimings(notes.timings(), 0, analysis.tolerancePct);
    REQUIRE(timingFor(clicks, 0, own) != nullptr);
    CHECK(timingFor(clicks, 0, own)->baselineX == 14);
    REQUIRE(timingFor(clicks, 1, own) != nullptr);
    CHECK(timingFor(clicks, 1, own)->baselineX == 28);
}

TEST_CASE("each of several presses with overlapping ranges gets its own timing") {
    // A ship part: the presses come six units apart and drift by as much
    // from run to run, so the range of each reaches the next ones.
    Played played;
    for (const double drift : {0.0, 3.0, 6.0, 9.0}) {
        played.pass({20 + drift, 23 + drift, 26 + drift, 29 + drift, 32 + drift, 35 + drift});
    }
    Bench bench;
    const std::vector<Input> script = {
        {press(), 25}, {release(), 28}, {press(), 31}, {release(), 34}, {press(), 37}, {release(), 40},
    };
    const LabNotes notes = swept(played, bench, script, 60);
    REQUIRE(notes.timings().size() == 6);

    const ClickAnalysis analysis = played.analysis();
    const std::vector<ClickStat>& clicks = analysis.sections[0].patterns[0].clicks;
    REQUIRE(clicks[0].highX > clicks[2].lowX);
    const std::vector<LabTiming> own = sectionTimings(notes.timings(), 0, analysis.tolerancePct);
    for (std::size_t i = 0; i < clicks.size(); ++i) {
        const LabTiming* timing = timingFor(clicks, i, own);
        REQUIRE(timing != nullptr);
        CHECK(timing->baselineX == script[i].step);
    }
}
