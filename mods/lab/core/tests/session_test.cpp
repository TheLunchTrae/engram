#include "lab/session.hpp"

#include "support.hpp"

#include <doctest/doctest.h>

using namespace engram;
using namespace engram::lab;
using namespace engram::lab::test;

namespace {

// A press at step 10 that is never let go, in a level whose gate at x 30
// wants the press between steps `earliest` and `latest`.
Bench holdLevel(int earliest = 6, int latest = 14) {
    Bench bench;
    bench.gates.push_back({30, 30 - latest, 30 - earliest});
    return bench;
}

const std::vector<Input> kHold = {{press(), 10}};
constexpr int kLength = 40;

// Arms the lab, plays the hold through the gate and starts the sweep of
// every click.
Refusal recordAndStart(Bench& bench, Scope scope = Scope::Every, const ClickAnalysis& analysis = {}) {
    bench.session.arm();
    bench.play(kHold, kLength);
    return bench.session.start(bench.track, analysis, scope, {});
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
    CHECK_FALSE(bench.down);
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
        if (game.playbackAttempts == 2 && step == 3) game.y += 1;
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
        if (step == 20) game.y = 0;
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
        if (game.playbackAttempts == 3 && step == 2) game.y += 1;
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
}

TEST_CASE("an input of the player's own ends playback, which lets go of its buttons first") {
    Bench bench = holdLevel();
    REQUIRE(recordAndStart(bench) == Refusal::None);
    REQUIRE(bench.session.takeReset());
    bench.respawn();
    for (int i = 0; i < 15; ++i) bench.step();
    REQUIRE(bench.down);
    REQUIRE(bench.track.clicks.size() == 1);

    // The player presses the button playback is holding.
    bench.step({press()});
    CHECK(bench.session.progress().state == State::Armed);
    CHECK(bench.session.progress().notice == Notice::Interrupted);
    CHECK_FALSE(bench.session.takeReset());
    CHECK_FALSE(bench.session.takePause());
    // The game saw playback's release and then the player's press, so the
    // press is a press and the button is down because the player holds it.
    REQUIRE(bench.track.clicks.size() == 3);
    CHECK(bench.track.clicks[1].kind == release());
    CHECK(bench.track.clicks[2].kind == press());
    CHECK(bench.down);

    // No input follows: playback is over.
    for (int i = 0; i < 30; ++i) bench.step();
    CHECK(bench.track.clicks.size() == 3);
}

TEST_CASE("a restart in the middle of a replay stops the lab") {
    Bench bench = holdLevel();
    REQUIRE(recordAndStart(bench) == Refusal::None);
    REQUIRE(bench.session.takeReset());
    bench.respawn();
    for (int i = 0; i < 15; ++i) bench.step();

    REQUIRE(bench.down);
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
    CHECK(mid.session.start(mid.track, {}, Scope::Every, {}) == Refusal::NotRecording);
    CHECK(mid.session.progress().state == State::Armed);

    // A run that died is not one to repeat.
    Bench died = holdLevel(20, 25);
    died.session.arm();
    died.play(kHold, kLength);
    REQUIRE(died.dead);
    CHECK(died.session.start(died.track, {}, Scope::Every, {}) == Refusal::NotRecording);

    Bench whole = holdLevel();
    CHECK(recordAndStart(whole) == Refusal::None);
}

TEST_CASE("a run longer than a recording holds is not recorded") {
    Bench fits;
    fits.session.arm();
    fits.play(kHold, kMaxSteps);
    CHECK(fits.session.start(fits.track, {}, Scope::Every, {}) == Refusal::None);

    Bench longer;
    longer.session.arm();
    longer.play(kHold, kMaxSteps + 1);
    CHECK(longer.session.start(longer.track, {}, Scope::Every, {}) == Refusal::NotRecording);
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
    REQUIRE(bench.session.start(bench.track, analysis, Scope::Flagged, {}) == Refusal::None);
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

TEST_CASE("disarming in the middle of a replay lets go of what playback holds") {
    Bench bench = holdLevel();
    REQUIRE(recordAndStart(bench) == Refusal::None);
    REQUIRE(bench.session.takeReset());
    bench.respawn();
    for (int i = 0; i < 15; ++i) bench.step();
    REQUIRE(bench.down);

    bench.session.disarm();
    const Releases releases = bench.session.takeReleases();
    REQUIRE(releases.count == 1);
    CHECK(releases.kinds[0] == release());
    CHECK(bench.session.progress().state == State::Disarmed);
    CHECK(bench.session.beforeStep().empty());
    CHECK_FALSE(bench.session.takeReset());
}

TEST_CASE("the progress names the sweep and the replay in hand") {
    Bench bench = holdLevel();
    bench.session.arm();
    CHECK(bench.session.progress() == Progress{State::Armed, Notice::None, false, 0, 0, 0});
    bench.play(kHold, kLength);
    CHECK(bench.session.progress().recording);

    REQUIRE(bench.session.start(bench.track, {}, Scope::Every, {}) == Refusal::None);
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

TEST_CASE("a replay that dies before the moved click can act is not trusted") {
    for (const bool late : {false, true}) {
        CAPTURE(late);
        Bench bench = holdLevel();
        bench.lateInputs = late;
        // The first replay of the sweep dies at a step the recorded run
        // lived through, long before the press.
        bool killed = false;
        bench.duringReplay = [&killed](Bench& game, int step) {
            if (killed || game.session.progress().state != State::Sweeping || step != 5) return;
            killed = true;
            game.dead = true;
            game.respawnIn = 3;
            game.session.died();
            game.letGo();
        };
        REQUIRE(recordAndStart(bench) == Refusal::None);
        bench.replay();

        REQUIRE(killed);
        REQUIRE(bench.session.findings().size() == 1);
        CHECK(bench.session.findings()[0].result.untrustedRuns == 1);
    }
}

TEST_CASE("a replay must be on the recording's course up to the step of the moved click and no further") {
    // Every replay of the sweep is knocked off course after step `at`. With
    // the press a step late, the replay must match up to step 10, where the
    // press was recorded: a change that shows in step 10 spoils it, and one
    // that shows in step 11 is taken for the click's own doing.
    const auto untrusted = [](int at) {
        Bench bench = holdLevel();
        bench.duringReplay = [at](Bench& game, int step) {
            if (game.session.progress().state == State::Sweeping && step == at) game.y += 1;
        };
        REQUIRE(recordAndStart(bench) == Refusal::None);
        bench.replay();
        REQUIRE(bench.session.findings().size() == 1);
        return bench.session.findings()[0].result.untrustedRuns;
    };

    CHECK(untrusted(9) == 1);
    CHECK(untrusted(10) == 0);
}

TEST_CASE("a replay that dies in the recording's last step did not pass") {
    // The gate is reached in the last step, and only the recorded press
    // clears it.
    Bench bench;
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

TEST_CASE("an input made after the recording's last step is replayed after it") {
    Bench bench;
    bench.session.arm();
    bench.play({{press(), 10}, {release(), 20}}, kLength);
    // Pressed between the last step and the pause.
    bench.own(press());
    REQUIRE(bench.session.start(bench.track, {}, Scope::Every, {}) == Refusal::None);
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
    REQUIRE(bench.session.start(bench.track, {}, Scope::Every, {}) == Refusal::None);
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
    REQUIRE(single.session.start(single.track, {}, Scope::Every, limits) == Refusal::None);
    single.replay();
    REQUIRE(single.session.findings().size() == 2);
    CHECK(single.session.findings()[0].result.clicks[0].high == 3);
    CHECK(single.session.findings()[0].result.clicks[0].highOpen);

    Bench chain;
    chain.session.arm();
    chain.play(tap, kLength);
    const ClickAnalysis analysis = analysisOf({stat(press(), 8, 12), stat(release(), 18, 22)}, {{0, 1}});
    REQUIRE(chain.session.start(chain.track, analysis, Scope::Flagged, limits) == Refusal::None);
    chain.replay();
    REQUIRE(chain.session.findings().size() == 1);
    CHECK(chain.session.findings()[0].result.clicks[0].high == 1);
    CHECK(chain.session.findings()[0].result.clicks[0].highOpen);
}

TEST_CASE("a run with more inputs than a recording holds is not recorded") {
    const auto tapped = [](int inputs) {
        Bench bench;
        bench.session.arm();
        bench.respawn();
        for (int i = 0; i < inputs; ++i) bench.own(i % 2 == 0 ? press() : release());
        for (int i = 0; i < 10; ++i) bench.step();
        return bench.session.start(bench.track, {}, Scope::Every, {});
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
