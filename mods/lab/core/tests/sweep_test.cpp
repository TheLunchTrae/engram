#include "lab/sweep.hpp"

#include "support.hpp"

#include <doctest/doctest.h>

#include <cstdlib>
#include <optional>

using namespace engram;
using namespace engram::lab;
using namespace engram::lab::test;

TEST_CASE("a sweep of one click finds its window and recommends the middle") {
    const Recording recording = recordingOf({{press(), 20}}, 60);
    Sweep sweep(recording, {{0}}, 12, 300);
    runSweep(sweep, recording, [](const Shifts& shifts) { return shifts[0] >= -2 && shifts[0] <= 6; });

    const SweepResult result = sweep.result();
    REQUIRE(result.clicks.size() == 1);
    const ClickWindow& window = result.clicks[0];
    CHECK(window.low == -2);
    CHECK(window.high == 6);
    CHECK(window.best == 2);
    CHECK_FALSE(window.lowOpen);
    CHECK_FALSE(window.highOpen);
    CHECK(window.lowX == 18);
    CHECK(window.x == 22);
    CHECK(window.highX == 26);
    CHECK(result.margin == 4);
    CHECK(result.complete);
    CHECK(result.trusted());
    // Every shift that passes, and the one beyond it on each side.
    CHECK(sweep.runs() == 10);
}

TEST_CASE("of two middles a sweep recommends the one nearer the recording") {
    const Recording recording = recordingOf({{press(), 20}}, 60);

    Sweep late(recording, {{0}}, 12, 300);
    runSweep(late, recording, [](const Shifts& shifts) { return shifts[0] >= 0 && shifts[0] <= 3; });
    CHECK(late.result().clicks[0].best == 1);

    Sweep early(recording, {{0}}, 12, 300);
    runSweep(early, recording, [](const Shifts& shifts) { return shifts[0] >= -3 && shifts[0] <= 0; });
    CHECK(early.result().clicks[0].best == -1);
}

TEST_CASE("a window that reaches the sweep's edge is open there") {
    const Recording recording = recordingOf({{press(), 20}}, 60);
    Sweep sweep(recording, {{0}}, 4, 300);
    runSweep(sweep, recording, [](const Shifts& shifts) { return shifts[0] >= -1; });

    const ClickWindow window = sweep.result().clicks[0];
    CHECK(window.low == -1);
    CHECK_FALSE(window.lowOpen);
    CHECK(window.high == 4);
    CHECK(window.highOpen);
    // What lies past the edge is not known to pass, so the room is counted
    // up to the edge: the middle of what was seen, not its far end.
    CHECK(window.best == 1);
}

TEST_CASE("a click that is best left where it was keeps its recorded position") {
    const Recording recording = recordingOf({{press(), 20}}, 60);
    Sweep sweep(recording, {{0}}, 12, 300);
    runSweep(sweep, recording, [](const Shifts& shifts) { return std::abs(shifts[0]) <= 2; });

    const ClickWindow window = sweep.result().clicks[0];
    CHECK(window.best == 0);
    CHECK(window.x == 20);
}

TEST_CASE("of shift sets with the same room and the same movement the earliest first click wins") {
    const Recording recording = recordingOf({{press(), 20}, {release(), 40}}, 80);
    // Two blocks of passing shifts, one around (2, -2) and one around
    // (-2, 2), that meet at the recording.
    const auto near = [](const Shifts& shifts, int first, int second) {
        return std::abs(shifts[0] - first) <= 1 && std::abs(shifts[1] - second) <= 1;
    };
    const auto passes = [&](const Shifts& shifts) {
        return (shifts[0] == 0 && shifts[1] == 0) || near(shifts, 2, -2) || near(shifts, -2, 2);
    };
    Sweep sweep(recording, {{0, 1}}, 6, 300);
    runSweep(sweep, recording, passes);

    const SweepResult result = sweep.result();
    CHECK(result.margin == 1);
    CHECK(result.clicks[0].best == -2);
    CHECK(result.clicks[1].best == 2);
}

TEST_CASE("a window that reaches the recording's start or end is open there") {
    // The press is two steps after the respawn and the release three before
    // the pause, and a click seven steps away on the same button.
    const Recording recording = recordingOf({{press(), 2}, {release(), 9}, {press(), 57}}, 60);
    const auto windowOf = [&](int click, int from, int to) {
        Sweep sweep(recording, {{click}}, 12, 300);
        runSweep(sweep, recording, [=](const Shifts& shifts) { return shifts[0] >= from && shifts[0] <= to; });
        return sweep.result().clicks[0];
    };

    const ClickWindow start = windowOf(0, -100, 100);
    CHECK(start.low == -2);
    CHECK(start.lowOpen);
    // A press cannot pass its release: that is an end.
    CHECK(start.high == 7);
    CHECK_FALSE(start.highOpen);

    const ClickWindow end = windowOf(2, -5, 100);
    CHECK(end.low == -5);
    CHECK_FALSE(end.lowOpen);
    CHECK(end.high == 3);
    CHECK(end.highOpen);
}

TEST_CASE("a click that nothing stops is recommended as it was recorded") {
    // The press can be moved three steps earlier, to where the recording
    // begins, and passes everywhere. A death later than that says nothing
    // for a move toward it, and one two steps later is a reason to press
    // earlier.
    const Recording recording = recordingOf({{press(), 3}}, 60);
    const auto bestWith = [&](int latest) {
        Sweep sweep(recording, {{0}}, 12, 300);
        runSweep(sweep, recording, [=](const Shifts& shifts) { return shifts[0] <= latest; });
        CHECK(sweep.result().clicks[0].lowOpen);
        return sweep.result().clicks[0].best;
    };
    CHECK(bestWith(100) == 0);
    CHECK(bestWith(9) == 0);
    CHECK(bestWith(1) == -1);
}

TEST_CASE("a click of the same button bounds a window without a replay") {
    // The release follows the press three steps later, so the press can be
    // moved three steps later and no further.
    const Recording recording = recordingOf({{press(), 20}, {release(), 23}}, 60);
    Sweep sweep(recording, {{0}}, 12, 300);
    runSweep(sweep, recording, [](const Shifts& shifts) { return shifts[0] >= -1; });

    const SweepResult result = sweep.result();
    CHECK(result.clicks[0].low == -1);
    CHECK(result.clicks[0].high == 3);
    CHECK_FALSE(result.clicks[0].highOpen);
    // Shifts 1 to 3 and -1 pass and -2 dies: five replays, none for shift 4.
    CHECK(sweep.runs() == 5);
}

TEST_CASE("a sweep stops at its replay limit and says so") {
    const Recording recording = recordingOf({{press(), 20}}, 60);
    const auto always = [](const Shifts&) { return true; };

    Sweep limited(recording, {{0}}, 12, 6);
    runSweep(limited, recording, always);
    CHECK(limited.runs() == 6);
    CHECK_FALSE(limited.result().complete);
    CHECK(limited.result().clicks[0].highOpen);

    Sweep whole(recording, {{0}}, 12, 300);
    runSweep(whole, recording, always);
    CHECK(whole.runs() == 24);
    CHECK(whole.result().complete);
}

TEST_CASE("a replay that was not trusted marks the result and ends the window") {
    const Recording recording = recordingOf({{press(), 20}}, 60);
    Sweep sweep(recording, {{0}}, 12, 300);
    while (const auto shifts = sweep.next(recording)) {
        const std::vector<Landing> landings = {{20.0 + (*shifts)[0]}};
        if ((*shifts)[0] == 2) {
            sweep.report(RunOutcome::Untrusted, {});
        } else {
            sweep.report(std::abs((*shifts)[0]) <= 3 ? RunOutcome::Passed : RunOutcome::Died, landings);
        }
    }

    const SweepResult result = sweep.result();
    CHECK_FALSE(result.trusted());
    CHECK(result.untrustedRuns == 1);
    CHECK(result.clicks[0].low == -3);
    CHECK(result.clicks[0].high == 1);
    CHECK(result.clicks[0].highOpen);
}

TEST_CASE("the same sweep is handed out until it is reported") {
    const Recording recording = recordingOf({{press(), 20}}, 60);
    Sweep sweep(recording, {{0}}, 12, 300);
    const auto first = sweep.next(recording);
    REQUIRE(first);
    CHECK(sweep.next(recording) == first);
    sweep.report(RunOutcome::Died, {});
    CHECK(sweep.next(recording) != first);
}

TEST_CASE("a joint sweep recommends the shifts with the most room on every click at once") {
    const Recording recording = recordingOf({{press(), 20}, {release(), 40}}, 80);
    // The first click passes from 0 to 4 steps late, and the second has to
    // follow it: twice its shift may differ from the first's by one.
    const auto passes = [](const Shifts& shifts) {
        return shifts[0] >= 0 && shifts[0] <= 4 && std::abs(2 * shifts[1] - shifts[0]) <= 1;
    };
    Sweep sweep(recording, {{0, 1}}, 4, 300);
    runSweep(sweep, recording, passes);

    const SweepResult result = sweep.result();
    REQUIRE(result.clicks.size() == 2);
    // No shifts leave room for a step on both clicks at once, so the sweep
    // stays with the least movement: the recording itself.
    CHECK(result.margin == 0);
    CHECK(result.clicks[0].best == 0);
    CHECK(result.clicks[1].best == 0);
    // Each window is the click's own room with the other click where it is.
    CHECK(result.clicks[0].low == 0);
    CHECK(result.clicks[0].high == 1);
    CHECK(result.clicks[1].low == 0);
    CHECK(result.clicks[1].high == 0);
}

TEST_CASE("a joint sweep moves off the recording when that gives every click more room") {
    const Recording recording = recordingOf({{press(), 20}, {release(), 40}}, 80);
    const auto passes = [](const Shifts& shifts) {
        return shifts[0] >= 0 && shifts[0] <= 4 && shifts[1] >= -3 && shifts[1] <= 1;
    };
    Sweep sweep(recording, {{0, 1}}, 6, 300);
    runSweep(sweep, recording, passes);

    const SweepResult result = sweep.result();
    CHECK(result.margin == 2);
    CHECK(result.clicks[0].best == 2);
    CHECK(result.clicks[1].best == -1);
    CHECK(result.clicks[0].x == 22);
    CHECK(result.clicks[1].x == 39);
    CHECK(result.clicks[1].lowX == 37);
    CHECK(result.clicks[1].highX == 41);
    // The 25 sets of shifts that pass and the 24 around them.
    CHECK(sweep.runs() == 48);
}

TEST_CASE("a sweep's result becomes one timing for each click") {
    const Recording recording = recordingOf({{press(), 20}, {release(), 40}}, 80);
    Sweep sweep(recording, {{0, 1}}, 6, 300);
    runSweep(sweep, recording, [](const Shifts& shifts) {
        return shifts[0] >= 0 && shifts[0] <= 4 && shifts[1] >= -3 && shifts[1] <= 1;
    });

    const auto timings = toTimings(recording, sweep.result(), 1234);
    REQUIRE(timings.size() == 2);
    CHECK(timings[0].kind == press());
    CHECK(timings[0].baselineX == 20);
    CHECK(timings[0].x == 22);
    CHECK(timings[0].lowX == 20);
    CHECK(timings[0].highX == 24);
    CHECK(timings[0].clicks == 2);
    CHECK(timings[0].timeMs == 1234);
    CHECK(timings[1].kind == release());
    CHECK(timings[1].baselineX == 40);
    // Where the click was in its section is not known of this recording.
    CHECK_FALSE(timings[0].place.has_value());
}

TEST_CASE("a timing says which ends of its window the sweep did not find") {
    // The press passes from two steps early to as late as the sweep looks.
    Recording recording = recordingOf({{press(), 20}}, 60);
    recording.places = {ClickPlace{12.5, 3, 7}};
    Sweep sweep(recording, {{0}}, 4, 300);
    runSweep(sweep, recording, [](const Shifts& shifts) { return shifts[0] >= -2; });

    const LabTiming timing = toTimings(recording, sweep.result(), 0).at(0);
    CHECK_FALSE(timing.lowOpen);
    CHECK(timing.highOpen);
    CHECK(timing.place == ClickPlace{12.5, 3, 7});
}

TEST_CASE("a timing's window is ordered where x runs backward") {
    Recording recording = recordingOf({{press(), 20}}, 60);
    SweepResult result;
    ClickWindow window;
    window.lowX = 30;
    window.highX = 10;
    window.x = 20;
    window.lowOpen = true;
    result.clicks.push_back(window);

    const auto timings = toTimings(recording, result, 0);
    REQUIRE(timings.size() == 1);
    CHECK(timings[0].lowX == 10);
    CHECK(timings[0].highX == 30);
    CHECK_FALSE(timings[0].lowOpen);
    CHECK(timings[0].highOpen);
}

TEST_CASE("a killer click is swept at the input that is at its place in the section") {
    // Two presses within reach of the click's range, the first nearer its
    // center. The two cases differ in which of them has the click's place.
    const ClickAnalysis analysis = analysisOf({stat(press(), 20, 28, true)});
    const auto swept = [&](std::optional<int> first, std::optional<int> second, double anchorPct = 0) {
        Recording recording = recordingOf({{press(), 25}, {release(), 28}, {press(), 31}}, 60);
        const auto placed = [&](std::optional<int> place) {
            return place ? std::optional(ClickPlace{anchorPct, *place, 25}) : std::nullopt;
        };
        recording.places = {placed(first), std::nullopt, placed(second)};
        const std::vector<Target> targets = planTargets(recording, analysis, Scope::Flagged);
        REQUIRE(targets.size() == 1);
        return targets[0].clicks[0];
    };

    CHECK(swept(0, 2) == 0);
    CHECK(swept(2, 0) == 2);
    // Without a place to go by, or with one in another section, the nearest.
    CHECK(swept(std::nullopt, std::nullopt) == 0);
    CHECK(swept(2, 0, 40) == 0);

    // A place counts the player's own clicks: the first of the second
    // player's is the pattern's second click.
    const ClickKind other{true, 1, 2};
    const ClickAnalysis together = analysisOf({stat(press(), 20, 28), stat(other, 20, 28, true)});
    Recording recording = recordingOf({{press(), 24}, {other, 24}, {release(), 28}, {other, 31}}, 60);
    recording.places = {ClickPlace{0, 0, 24}, ClickPlace{0, 1, 24}, ClickPlace{0, 1, 24}, ClickPlace{0, 0, 24}};
    CHECK(planTargets(recording, together, Scope::Flagged) == std::vector<Target>{{{3}}});
}

TEST_CASE("the chains Engram flags are swept first, then its killer clicks") {
    const Recording recording = recordingOf({{press(), 10}, {release(), 20}, {press(), 30}, {release(), 40}}, 60);
    const ClickAnalysis analysis = analysisOf(
        {stat(press(), 8, 12, true), stat(release(), 18, 22), stat(press(), 28, 32), stat(release(), 38, 42)},
        {{2, 3}}
    );

    const auto targets = planTargets(recording, analysis, Scope::Flagged);
    REQUIRE(targets.size() == 2);
    CHECK(targets[0] == Target{{2, 3}});
    CHECK(targets[1] == Target{{0}});
}

TEST_CASE("a click is swept in one chain only") {
    const Recording recording = recordingOf({{press(), 10}, {release(), 20}, {press(), 30}}, 60);
    const ClickAnalysis analysis = analysisOf(
        {stat(press(), 8, 12), stat(release(), 18, 22), stat(press(), 28, 32)}, {{0, 1}, {1, 2}}
    );

    CHECK(planTargets(recording, analysis, Scope::Flagged) == std::vector<Target>{{{0, 1}}});
}

TEST_CASE("the press that a run held from its start begins with is no target") {
    Recording recording = recordingOf({{press(), 0}, {release(), 10}, {press(), 20}}, 60);
    recording.heldAtStart = true;
    CHECK(planTargets(recording, {}, Scope::Every) == std::vector<Target>{{{1}}, {{2}}});

    // Neither when Engram flags it, alone or in a chain. The next press is
    // not taken in its place.
    const ClickAnalysis killer = analysisOf({stat(press(), 0, 15, true), stat(release(), 8, 12, true)});
    CHECK(planTargets(recording, killer, Scope::Flagged) == std::vector<Target>{{{1}}});
    const ClickAnalysis chain = analysisOf({stat(press(), 0, 15), stat(release(), 8, 12)}, {{0, 1}});
    CHECK(planTargets(recording, chain, Scope::Flagged).empty());
}

TEST_CASE("a chain is swept whole or not at all, with its clicks in the run's order") {
    const ClickAnalysis analysis = analysisOf({stat(press(), 8, 12), stat(release(), 18, 22)}, {{0, 1}});

    // The run has the chain's press and no release for it.
    const Recording half = recordingOf({{press(), 10}}, 60);
    CHECK(planTargets(half, analysis, Scope::Flagged).empty());

    // A release before the press is nearer the chain's release than the one
    // after it, and is still not the chain's.
    const Recording ordered = recordingOf({{press(), 0}, {release(), 9}, {press(), 10}, {release(), 32}}, 60);
    CHECK(planTargets(ordered, analysis, Scope::Flagged) == std::vector<Target>{{{2, 3}}});
}

TEST_CASE("a chain of both players' clicks is swept whichever of them came first in the run") {
    const ClickKind other{true, 1, 2};
    const ClickAnalysis analysis = analysisOf({stat(press(), 20, 28), stat(other, 20, 28)}, {{0, 1}});

    for (const Recording& recording : {
             recordingOf({{press(), 23}, {other, 24}}, 60), recordingOf({{other, 23}, {press(), 24}}, 60),
         }) {
        CHECK(planTargets(recording, analysis, Scope::Flagged) == std::vector<Target>{{{0, 1}}});
    }
}

TEST_CASE("a killer click inside a flagged chain is swept with the chain only") {
    const Recording recording = recordingOf({{press(), 10}, {release(), 20}}, 60);
    const ClickAnalysis chained = analysisOf({stat(press(), 8, 12, true), stat(release(), 18, 22)}, {{0, 1}});
    CHECK(planTargets(recording, chained, Scope::Flagged) == std::vector<Target>{{{0, 1}}});

    const ClickAnalysis alone = analysisOf({stat(press(), 8, 12, true), stat(release(), 18, 22)});
    CHECK(planTargets(recording, alone, Scope::Flagged) == std::vector<Target>{{{0}}});
}

TEST_CASE("a flagged click is the recording's input of its kind near its surviving range") {
    const ClickAnalysis analysis = analysisOf({stat(press(), 28, 32, true)});

    // Of two presses the nearer one is the click.
    const Recording two = recordingOf({{press(), 24}, {release(), 26}, {press(), 31}}, 60);
    CHECK(planTargets(two, analysis, Scope::Flagged) == std::vector<Target>{{{2}}});

    // A press a little outside the range is still the click.
    const Recording near = recordingOf({{press(), 35}}, 60);
    CHECK(planTargets(near, analysis, Scope::Flagged) == std::vector<Target>{{{0}}});

    // A press far from the range is another click, and so is a release in it.
    const Recording far = recordingOf({{press(), 10}, {release(), 30}}, 60);
    CHECK(planTargets(far, analysis, Scope::Flagged).empty());
}

TEST_CASE("a chain of more than three clicks is swept as its three with the most deaths") {
    const Recording recording = recordingOf(
        {{press(), 10}, {release(), 20}, {press(), 30}, {release(), 40}}, 60
    );
    const ClickAnalysis analysis = analysisOf(
        {
            stat(press(), 8, 12, false, 1),
            stat(release(), 18, 22, false, 2),
            stat(press(), 28, 32, false, 2),
            stat(release(), 38, 42, false, 5),
        },
        {{0, 3}}
    );
    CHECK(planTargets(recording, analysis, Scope::Flagged) == std::vector<Target>{{{1, 2, 3}}});
}

TEST_CASE("sections without click statistics flag nothing") {
    const Recording recording = recordingOf({{press(), 10}, {release(), 20}}, 60);
    ClickAnalysis killer = analysisOf({stat(press(), 8, 12, true)});
    ClickAnalysis chain = analysisOf({stat(press(), 8, 12), stat(release(), 18, 22)}, {{0, 1}});
    for (ClickAnalysis* analysis : {&killer, &chain}) {
        REQUIRE(planTargets(recording, *analysis, Scope::Flagged).size() == 1);
        analysis->sections[0].state = ClickState::TooFewPasses;
        CHECK(planTargets(recording, *analysis, Scope::Flagged).empty());
    }
}

TEST_CASE("sweeping every click takes each input on its own, in order") {
    const Recording recording = recordingOf({{press(), 10}, {release(), 20}}, 60);
    CHECK(planTargets(recording, {}, Scope::Every) == std::vector<Target>{{{0}}, {{1}}});
}

namespace {

// A recording with one press inside the update at count 20, a quarter of the
// way through it, and its first update after the first step.
Recording pressInsideStep(int steps = 60) {
    Recording recording = recordingOf({inside(press(), 20, 0.25, 0.75)}, steps);
    recording.firstUpdate = 1;
    return recording;
}

} // namespace

TEST_CASE("a sweep of a click inside a step finds each end of its window to an eighth of a step") {
    const Recording recording = pressInsideStep();
    Sweep sweep(recording, {{0}}, 12, 300);
    // Shifts are in eighths: a step and five eighths early to two steps and
    // five eighths late.
    runSweep(sweep, recording, [](const Shifts& shifts) { return shifts[0] >= -13 && shifts[0] <= 21; });

    const SweepResult result = sweep.result();
    CHECK(result.unitsInStep == 8);
    const ClickWindow& window = result.clicks[0];
    CHECK(window.fine);
    CHECK(window.low == -13);
    CHECK(window.high == 21);
    CHECK_FALSE(window.lowOpen);
    CHECK_FALSE(window.highOpen);
    CHECK(window.lowX == 20.25 - 13.0 / 8);
    CHECK(window.highX == 20.25 + 21.0 / 8);
    // The middle of the window in eighths, which no whole step is.
    CHECK(window.best == 4);
    CHECK(window.x == 20.75);
    // In whole steps the window is a step early to two late.
    CHECK(result.margin == 1);
    CHECK(result.complete);
    // Five whole steps, three replays to find each end, and the middle.
    CHECK(sweep.runs() == 12);
}

TEST_CASE("a click right after the respawn is not moved away from it, inside steps or in a chain") {
    Recording recording = recordingOf({inside(press(), 2, 0.25, 0.75)}, 60);
    recording.firstUpdate = 1;
    Sweep fine(recording, {{0}}, 12, 300);
    // Nine steps later it dies.
    runSweep(fine, recording, [](const Shifts& shifts) { return shifts[0] < 72; });
    REQUIRE(fine.result().clicks[0].lowOpen);
    REQUIRE_FALSE(fine.result().clicks[0].highOpen);
    CHECK(fine.result().clicks[0].best == 0);

    // A press on the first step and a release that has to come soon after.
    const Recording held = recordingOf({{press(), 0}, {release(), 8}}, 60);
    Sweep joint(held, {{0, 1}}, 4, 300);
    runSweep(joint, held, [](const Shifts& shifts) { return shifts[1] - shifts[0] <= 1; });
    CHECK(joint.result().clicks[0].best == 0);
}

TEST_CASE("a window's middle on a whole step takes no further replay") {
    const Recording recording = pressInsideStep();
    Sweep sweep(recording, {{0}}, 12, 300);
    runSweep(sweep, recording, [](const Shifts& shifts) { return shifts[0] >= -11 && shifts[0] <= 11; });

    const ClickWindow window = sweep.result().clicks[0];
    CHECK(window.low == -11);
    CHECK(window.high == 11);
    CHECK(window.best == 0);
    CHECK(window.x == 20.25);
    // Four whole steps and three replays for each end.
    CHECK(sweep.runs() == 10);
}

TEST_CASE("an end at the sweep's edge stays on its whole step") {
    const Recording recording = pressInsideStep();
    Sweep sweep(recording, {{0}}, 2, 300);
    runSweep(sweep, recording, [](const Shifts& shifts) { return shifts[0] >= -5; });

    const ClickWindow window = sweep.result().clicks[0];
    // The end that a death marks is found to an eighth.
    CHECK(window.fine);
    CHECK(window.low == -5);
    CHECK_FALSE(window.lowOpen);
    CHECK(window.high == 16);
    CHECK(window.highOpen);
}

TEST_CASE("a window with no end that a death marks is known to whole steps") {
    const Recording recording = pressInsideStep();
    Sweep sweep(recording, {{0}}, 2, 300);
    runSweep(sweep, recording, [](const Shifts&) { return true; });

    const SweepResult result = sweep.result();
    CHECK_FALSE(result.clicks[0].fine);
    CHECK(result.clicks[0].low == -16);
    CHECK(result.clicks[0].high == 16);
    CHECK(sweep.runs() == 4);
    CHECK(toTimings(recording, result, 0).at(0).grain == 1);
}

TEST_CASE("a click of the same button bounds a window inside a step without a replay") {
    // The release is half a step after the press.
    Recording recording = recordingOf({inside(press(), 20, 0.25, 0), inside(release(), 20, 0.5, 0.25)}, 60);
    recording.firstUpdate = 1;
    Sweep sweep(recording, {{0}}, 12, 300);
    runSweep(sweep, recording, [](const Shifts& shifts) { return shifts[0] >= 0; });

    const ClickWindow window = sweep.result().clicks[0];
    CHECK(window.fine);
    CHECK(window.low == 0);
    CHECK(window.high == 4);
    CHECK_FALSE(window.highOpen);
    // A step early and three replays below the recording. A step late is no
    // run, and neither are six and five eighths: only four eighths is tried.
    CHECK(sweep.runs() == 6);
}

TEST_CASE("a click between steps is swept by whole steps beside clicks inside steps") {
    Recording recording = recordingOf({{press(), 20}, inside(release(), 40, 0.5, 0.5)}, 60);
    recording.firstUpdate = 1;
    Sweep sweep(recording, {{0}}, 12, 300);
    runSweep(sweep, recording, [](const Shifts& shifts) { return shifts[0] >= -16 && shifts[0] <= 16; });

    const SweepResult result = sweep.result();
    CHECK(result.unitsInStep == 8);
    CHECK_FALSE(result.clicks[0].fine);
    CHECK(result.clicks[0].low == -16);
    CHECK(result.clicks[0].high == 16);
    CHECK(result.clicks[0].best == 0);
    CHECK(sweep.runs() == 6);
    CHECK(toTimings(recording, result, 0).at(0).grain == 1);
}

TEST_CASE("a sweep that stops at its replay limit among the eighths keeps whole steps") {
    const Recording recording = pressInsideStep();
    // Five whole steps take five replays and each end three: two of the three
    // for the first end, and for the last.
    for (const int limit : {7, 10}) {
        CAPTURE(limit);
        Sweep sweep(recording, {{0}}, 12, limit);
        runSweep(sweep, recording, [](const Shifts& shifts) { return shifts[0] >= -13 && shifts[0] <= 21; });

        const SweepResult result = sweep.result();
        CHECK_FALSE(result.complete);
        CHECK(sweep.runs() == limit);
        CHECK_FALSE(result.clicks[0].fine);
        CHECK(result.clicks[0].low == -8);
        CHECK(result.clicks[0].high == 16);
        CHECK(result.clicks[0].best == 0);
    }
}

TEST_CASE("the replay limit holds for the middle of the window too") {
    const Recording recording = pressInsideStep();
    const auto passes = [](const Shifts& shifts) { return shifts[0] >= -13 && shifts[0] <= 21; };

    // The whole steps and both ends take eleven replays, and the middle is
    // the twelfth.
    Sweep limited(recording, {{0}}, 12, 11);
    runSweep(limited, recording, passes);
    CHECK(limited.runs() == 11);
    CHECK_FALSE(limited.result().complete);
    CHECK(limited.result().clicks[0].best == 0);

    Sweep whole(recording, {{0}}, 12, 12);
    runSweep(whole, recording, passes);
    CHECK(whole.runs() == 12);
    CHECK(whole.result().complete);
    CHECK(whole.result().clicks[0].best == 4);
}

TEST_CASE("a window that ends where the click was buffered stays in whole steps") {
    const Recording recording = pressInsideStep();
    // The click passes up to the end of the step after its own. `buffered`
    // says whether the player buffers clicks in that step: every click in
    // it then lands where the step began.
    const auto windowWith = [&](bool buffered) {
        Sweep sweep(recording, {{0}}, 12, 300);
        while (const auto shifts = sweep.next(recording)) {
            const int shift = (*shifts)[0];
            const double at = 20.25 + shift / 8.0;
            const bool inLast = at >= 21 && at < 22;
            const std::vector<Landing> landings = {{buffered && inLast ? 21.0 : at, buffered && inLast}};
            sweep.report(shift >= -13 && at < 22 ? RunOutcome::Passed : RunOutcome::Died, landings);
        }
        return sweep.result();
    };

    const SweepResult placed = windowWith(false);
    CHECK(placed.clicks[0].fine);
    CHECK(placed.clicks[0].low == -13);
    CHECK(placed.clicks[0].high == 13);
    CHECK(toTimings(recording, placed, 0).at(0).grain == 0.125);

    // The last x the click passed at is the step's start, and the room goes
    // on to the step's end: a whole step, as for a click between steps.
    const SweepResult buffered = windowWith(true);
    CHECK_FALSE(buffered.clicks[0].fine);
    CHECK(buffered.clicks[0].low == -8);
    CHECK(buffered.clicks[0].high == 8);
    CHECK(buffered.clicks[0].highX == 21.0);
    CHECK(toTimings(recording, buffered, 0).at(0).grain == 1.0);
}

TEST_CASE("a window in whole steps is recommended at a whole step") {
    const Recording recording = pressInsideStep();
    // The click is buffered in the last step it passes in, two after its
    // own: the window is a step early to two late.
    Sweep sweep(recording, {{0}}, 12, 300);
    while (const auto shifts = sweep.next(recording)) {
        const int shift = (*shifts)[0];
        const double at = 20.25 + shift / 8.0;
        const bool buffered = at >= 22 && at < 23;
        const std::vector<Landing> landings = {{buffered ? 22.0 : at, buffered}};
        sweep.report(shift >= -13 && at < 23 ? RunOutcome::Passed : RunOutcome::Died, landings);
    }
    const ClickWindow window = sweep.result().clicks[0];
    CHECK(window.low == -8);
    CHECK(window.high == 16);
    CHECK(window.best % 8 == 0);
}

TEST_CASE("a replay among the eighths that was not trusted leaves the window in whole steps") {
    const Recording recording = pressInsideStep();
    Sweep sweep(recording, {{0}}, 12, 300);
    while (const auto shifts = sweep.next(recording)) {
        const int shift = (*shifts)[0];
        const std::vector<Landing> landings = {{20.25 + shift / 8.0}};
        if (shift == -12) {
            sweep.report(RunOutcome::Untrusted, {});
        } else {
            sweep.report(shift >= -13 && shift <= 21 ? RunOutcome::Passed : RunOutcome::Died, landings);
        }
    }

    const SweepResult result = sweep.result();
    CHECK_FALSE(result.trusted());
    CHECK_FALSE(result.clicks[0].fine);
    CHECK(result.clicks[0].low == -8);
    CHECK(result.clicks[0].high == 16);
}

TEST_CASE("a joint sweep finds each click's ends to an eighth around its whole-step shifts") {
    Recording recording = recordingOf({inside(press(), 20, 0.25, 0.75), inside(release(), 40, 0.5, 0.5)}, 80);
    recording.firstUpdate = 1;
    Sweep sweep(recording, {{0, 1}}, 4, 300);
    runSweep(sweep, recording, [](const Shifts& shifts) {
        return shifts[0] >= -10 && shifts[0] <= 10 && shifts[1] >= -3 && shifts[1] <= 19;
    });

    const SweepResult result = sweep.result();
    REQUIRE(result.clicks.size() == 2);
    // The recommended shifts are the whole steps with the most room.
    CHECK(result.clicks[0].best == 0);
    CHECK(result.clicks[1].best == 8);
    CHECK(result.margin == 1);
    CHECK(result.clicks[0].fine);
    CHECK(result.clicks[0].low == -10);
    CHECK(result.clicks[0].high == 10);
    CHECK(result.clicks[1].fine);
    CHECK(result.clicks[1].low == -3);
    CHECK(result.clicks[1].high == 19);
    const auto timings = toTimings(recording, result, 0);
    CHECK(timings.at(0).grain == 0.125);
    CHECK(timings.at(1).clicks == 2);
}

TEST_CASE("a window's middle is recommended only when its own replay passes") {
    const Recording recording = pressInsideStep();
    const auto bestWith = [&](RunOutcome middle) {
        Sweep sweep(recording, {{0}}, 12, 300);
        while (const auto shifts = sweep.next(recording)) {
            const int shift = (*shifts)[0];
            const std::vector<Landing> landings = {{20.25 + shift / 8.0}};
            const bool inside = shift >= -13 && shift <= 21;
            sweep.report(shift == 4 ? middle : inside ? RunOutcome::Passed : RunOutcome::Died, landings);
        }
        const ClickWindow window = sweep.result().clicks[0];
        CHECK(window.x == 20.25 + window.best / 8.0);
        return window.best;
    };
    CHECK(bestWith(RunOutcome::Passed) == 4);
    CHECK(bestWith(RunOutcome::Died) == 0);
    CHECK(bestWith(RunOutcome::Untrusted) == 0);
}

TEST_CASE("a chain is recommended at shifts that were replayed together") {
    Recording recording = recordingOf({inside(press(), 20, 0.25, 0.75), inside(release(), 40, 0.5, 0.5)}, 80);
    recording.firstUpdate = 1;
    Sweep sweep(recording, {{0, 1}}, 4, 300);
    runSweep(sweep, recording, [](const Shifts& shifts) {
        return shifts[0] >= -3 && shifts[0] <= 21 && shifts[1] >= -3 && shifts[1] <= 19;
    });

    // The whole steps with the most room, and not the middle of the first
    // click's window, which is at 9.
    const SweepResult result = sweep.result();
    CHECK(result.clicks[0].low == -3);
    CHECK(result.clicks[0].high == 21);
    CHECK(result.clicks[0].best == 8);
    CHECK(result.clicks[1].best == 8);
}
