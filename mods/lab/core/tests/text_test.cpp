#include "lab/text.hpp"

#include "support.hpp"

#include <doctest/doctest.h>

#include <optional>
#include <string>
#include <utility>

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

TEST_CASE("a finding reads as a window in steps and in time") {
    // The recording's clicks are logged at 240 units a second, so one unit
    // of x is a little over four milliseconds.
    Recording recording = recordingOf({{press(), 20}, {release(), 40}}, 80);
    Finding finding;
    ClickWindow window;
    window.input = 0;
    window.low = -2;
    window.high = 4;
    window.best = 1;
    window.lowX = 18;
    window.highX = 24;
    finding.result.clicks.push_back(window);
    finding.handover = Handover::Sent;

    auto lines = describe(recording, finding);
    REQUIRE(lines.size() == 1);
    CHECK(lines[0].title == "Press at 20%: 2 steps early to 4 steps late, best 1 step late");
    CHECK(lines[0].detail == "Window 25 ms. Sent to Engram.");
    recording.seed.fixed = true;
    CHECK(describe(recording, finding)[0].detail == "Window 25 ms. Sent to Engram for this case only.");
    recording.seed.fixed = false;

    finding.handover = Handover::Refused;
    CHECK(describe(recording, finding)[0].detail == "Window 25 ms. Engram did not save it.");
    finding.handover = Handover::Waiting;
    CHECK(describe(recording, finding)[0].detail == "Window 25 ms.");

    // An end no death marks, and a result that is not trusted.
    finding.result.clicks[0].highOpen = true;
    finding.result.untrustedRuns = 2;
    lines = describe(recording, finding);
    CHECK(lines[0].title == "Press at 20%: 2 steps early to 4 steps late or more, best 1 step late");
    CHECK(
        lines[0].detail
        == "Window 25 ms. Not trusted: 2 replays left the run's course before the moved click or met another layout."
    );
}

TEST_CASE("a finding for a click inside a step reads in time to a tenth of a millisecond") {
    const Recording recording = recordingOf({inside(press(), 20, 0.5, 0.5)}, 80);
    Finding finding;
    finding.result.unitsInStep = 8;
    ClickWindow window;
    window.input = 0;
    window.low = -6;
    window.high = 2;
    window.best = -2;
    window.fine = true;
    window.x = 20.25;
    window.lowX = 19.75;
    window.highX = 20.75;
    finding.result.clicks.push_back(window);

    auto lines = describe(recording, finding);
    REQUIRE(lines.size() == 1);
    CHECK(lines[0].title == "Press at 20%: 3.1 ms early to 1.0 ms late, best 1.0 ms early");
    CHECK(lines[0].detail == "Window 4.2 ms.");

    // Ends known to a whole step are not worth the tenth.
    finding.result.clicks[0].fine = false;
    finding.result.clicks[0].low = -8;
    finding.result.clicks[0].lowX = 19.5;
    lines = describe(recording, finding);
    CHECK(lines[0].title == "Press at 20%: 4.2 ms early to 1.0 ms late, best 1.0 ms early");
    CHECK(lines[0].detail == "Window 5 ms.");
}

TEST_CASE("the two sides of a finding add up to its window where the game's time is sped up") {
    // Three eighths of a step either way. With twice the speed for the same
    // x a step, a step takes half as long.
    const auto linesAt = [](double speed) {
        Recording recording = recordingOf({inside(press(), 20, 0.5, 0.5)}, 80);
        recording.clicks[0].speed = speed;
        Finding finding;
        finding.result.unitsInStep = 8;
        ClickWindow window;
        window.low = -3;
        window.high = 3;
        window.fine = true;
        window.x = 20.5;
        window.lowX = 20.125;
        window.highX = 20.875;
        finding.result.clicks.push_back(window);
        return describe(recording, finding).at(0);
    };

    CHECK(linesAt(240).title == "Press at 20%: 1.6 ms early to 1.6 ms late, best as recorded");
    CHECK(linesAt(240).detail == "Window 3.1 ms.");
    CHECK(linesAt(480).title == "Press at 20%: 0.8 ms early to 0.8 ms late, best as recorded");
    CHECK(linesAt(480).detail == "Window 1.6 ms.");
    // Without a speed there is no time to tell.
    CHECK(linesAt(0).title == "Press at 20%: 0.4 units early to 0.4 units late, best as recorded");
    CHECK(linesAt(0).detail == "Window 0.8 units.");
}

TEST_CASE("a click that passes only as recorded says which side was not found") {
    const Recording recording = recordingOf({{press(), 20}}, 80);
    const auto titleOf = [&](bool lowOpen, bool highOpen) {
        Finding finding;
        ClickWindow window;
        window.lowOpen = lowOpen;
        window.highOpen = highOpen;
        finding.result.clicks.push_back(window);
        return describe(recording, finding).at(0).title;
    };
    CHECK(titleOf(false, false) == "Press at 20%: only as recorded");
    CHECK(titleOf(true, false) == "Press at 20%: as recorded, earlier not known");
    CHECK(titleOf(false, true) == "Press at 20%: as recorded, later not known");
    CHECK(titleOf(true, true) == "Press at 20%: as recorded, earlier and later not known");
}

TEST_CASE("a run that did not repeat reads by how its inputs reached the game") {
    const std::string onSteps(noticeText(Notice::NotReproduced, Timing::OnSteps));
    const std::string inSteps(noticeText(Notice::NotReproduced, Timing::InSteps));
    CHECK(onSteps.find("Click Between Frames") == std::string::npos);
    // The way back to whole steps is a setting of Click Between Frames.
    CHECK(inSteps.find("turn on Click on Steps in Click Between Frames' settings") != std::string::npos);
    CHECK(noticeText(Notice::Done, Timing::InSteps) == noticeText(Notice::Done, Timing::OnSteps));
}

TEST_CASE("a refusal over a setting names the setting to change") {
    CHECK(std::string(refusalText(Refusal::PhysicsBypass)).find("Turn off Enable Physics Bypass") != std::string::npos);
    CHECK(std::string(refusalText(Refusal::ClickBetweenSteps)).find("game's Click Between Steps") != std::string::npos);
    CHECK(std::string(refusalText(Refusal::NoStepHooks)).find("Click on Steps") != std::string::npos);
    CHECK_FALSE(refusalText(Refusal::TimingChanged).empty());

    // The notification says it in a line.
    CHECK(settingText(Refusal::PhysicsBypass) == "Turn off Enable Physics Bypass in Click Between Frames");
    CHECK(settingText(Refusal::ClickBetweenSteps) == "Turn off Click Between Steps in the game's options");
    CHECK(settingText(Refusal::NoStepHooks) == "Turn on Click on Steps in Click Between Frames");
    CHECK(settingText(Refusal::IgnoreDamage) == "Turn off Ignore Damage in the game's options");
    CHECK(settingText(Refusal::NotRecording).empty());
}

TEST_CASE("a finding for a chain names the clicks moved together and their room") {
    Recording recording = recordingOf({{press(), 20}, {release(), 40}}, 80);
    Finding finding;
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

namespace {

// A duel with the leader passing 45 of its last 50 and the other 25 of 50.
Duel duelOf(Confidence confidence, std::optional<Favorite> favorite = std::nullopt) {
    Duel duel;
    duel.leader.which = {true, 1};
    duel.leader.attempts = 50;
    duel.leader.passed = 45;
    duel.leader.totalClicks = 4;
    duel.leader.sustainedCps = 3;
    duel.other.which = {true, 0};
    duel.other.attempts = 50;
    duel.other.passed = 25;
    duel.other.totalClicks = 10;
    duel.other.sustainedCps = 9;
    duel.confidence = confidence;
    duel.favorite = favorite;
    return duel;
}

} // namespace

TEST_CASE("a comparison reads as what to play and how sure the lab is") {
    Comparison comparison;
    comparison.leading = {true, 1};
    comparison.confidence = Confidence::Confident;
    CHECK(verdictText(comparison) == "Play pattern 2 (confident)");
    comparison.confidence = Confidence::Leaning;
    CHECK(verdictText(comparison) == "Play pattern 2 (leaning)");
    // Without a winner no pattern is named.
    comparison.confidence = Confidence::CloseCall;
    CHECK(verdictText(comparison) == "Close call");
    comparison.broken = true;
    CHECK(verdictText(comparison) == "Close call, slightly for pattern 2");
    comparison.confidence = Confidence::TooEarly;
    CHECK(verdictText(comparison) == "Too early to tell");

    CHECK(patternName({false, 0}) == "new pattern 1");
}

TEST_CASE("a pattern that is ahead is said to be by its pass rate, with what the estimate has for or against it") {
    // Pattern 2 leads.
    const auto reason = [](std::optional<Favorite> favorite) {
        Duel duel = duelOf(Confidence::Leaning, favorite);
        duel.leader.leastRoomMs = 40;
        duel.other.leastRoomMs = 30;
        return reasonText(duel);
    };
    const std::string rates = "you pass it more often: 45 of the last 50 against 25 of the last 50.";
    const std::string plain = "Y" + rates.substr(1);
    const Which leader{true, 1};
    const Which other{true, 0};

    CHECK(reason(std::nullopt) == plain);
    CHECK(reason(Favorite{leader, Part::Timing}) == plain + " By the estimate, it has clicks that are easier to time.");
    CHECK(reason(Favorite{leader, Part::Clicks})
        == plain + " By the estimate, it has fewer clicks to get right: 4 against 10.");
    CHECK(reason(Favorite{other, Part::Timing}) == "Harder to time by the estimate, but " + rates);
    CHECK(reason(Favorite{other, Part::Clicks}) == "More clicks, but " + rates);
    CHECK(reason(Favorite{other, Part::Strain}) == "Faster, but " + rates);

    Duel narrow = duelOf(Confidence::Leaning, Favorite{other, Part::Timing});
    narrow.leader.leastRoomMs = 20;
    narrow.other.leastRoomMs = 30;
    CHECK(reasonText(narrow) == "Less room, but " + rates);

    Duel fresh = duelOf(Confidence::Leaning);
    fresh.leader.practice = 50;
    fresh.other.practice = 200;
    CHECK(reasonText(fresh)
        == "You pass it more often already, with less practice: 45 of the last 50 against 25 of the last 50.");
    // The row of a pattern that is behind names the one that is ahead.
    CHECK(standingText(duelOf(Confidence::Leaning)) == "Pattern 2 is ahead (leaning). " + plain);
}

TEST_CASE("a close call that the estimate breaks says by what") {
    const auto reason = [](Part part, double leastRoomMs = 40) {
        Duel duel = duelOf(Confidence::CloseCall, Favorite{{true, 1}, part});
        duel.leader.leastRoomMs = leastRoomMs;
        duel.other.leastRoomMs = 30;
        duel.leader.peakCps = 9;
        duel.other.peakCps = 16;
        return reasonText(duel);
    };
    const std::string even = "You pass both about as often, and pattern 2 ";

    CHECK(reason(Part::Timing) == even + "has clicks that are easier to time.");
    CHECK(reason(Part::Timing, 20) == even + "has less room, but you hit it more consistently.");
    CHECK(reason(Part::Clicks) == even + "has fewer clicks to get right: 4 against 10.");
    CHECK(reason(Part::Strain) == even + "is easier on the hand: up to 3 presses a second against 9.");
    CHECK(reason(Part::Burst) == even + "is easier on the hand: bursts of up to 9 presses a second against 16.");
}

TEST_CASE("without a winner the reason says what is known of each pattern") {
    Duel close = duelOf(Confidence::CloseCall);
    CHECK(reasonText(close) == "Pattern 2 passes 45 of the last 50, and pattern 1 25 of the last 50.");
    // Both patterns are named already, so a standing adds nothing.
    CHECK(standingText(close) == reasonText(close));
    // An estimate for the pattern that passes less often breaks nothing.
    close.favorite = Favorite{{true, 0}, Part::Timing};
    CHECK(reasonText(close)
        == "Pattern 2 passes 45 of the last 50, and pattern 1 25 of the last 50. By the estimate, pattern 1 has clicks "
           "that are easier to time.");

    Duel early = duelOf(Confidence::TooEarly);
    early.leader.attempts = 1;
    early.other.which = {false, 0};
    early.other.passes = 2;
    CHECK(reasonText(early)
        == "Pattern 2 has 1 attempt that counts, and new pattern 1 has 2 passes, too few for its deaths to be read.");
    early.favorite = Favorite{{false, 0}, Part::Timing};
    CHECK(reasonText(early).ends_with("to be read. By the estimate, new pattern 1 has clicks that are easier to time."));

    // Pattern 2 leads and has had more practice.
    Duel split = duelOf(Confidence::TooEarly);
    split.leader.practice = 200;
    split.other.practice = 50;
    split.split = Split::AheadByPractice;
    CHECK(reasonText(split)
        == "Pattern 2 is ahead now. After as little practice as pattern 1 has had, it was not clearly ahead of where "
           "pattern 1 is.");
    split.split = Split::CatchingUp;
    CHECK(reasonText(split)
        == "Pattern 1 is well ahead of where pattern 2 was after as little practice, and the two are close now.");
    // The same with the less practiced pattern as the leader by a hair.
    std::swap(split.leader.practice, split.other.practice);
    CHECK(reasonText(split)
        == "Pattern 2 is well ahead of where pattern 1 was after as little practice, and the two are close now.");
}

TEST_CASE("what would settle a comparison is attempts, a sweep, or nothing") {
    Duel duel = duelOf(Confidence::Confident);
    CHECK(settleText(duel).empty());

    duel.confidence = Confidence::TooEarly;
    duel.leaderAttempts = 12;
    duel.otherAttempts = 30;
    CHECK(settleText(duel) == "About 12 more attempts on pattern 2 and 30 on pattern 1 would be enough to judge by.");
    duel.leaderAttempts = 0;
    duel.otherAttempts = 1;
    duel.sweepOther = true;
    CHECK(settleText(duel)
        == "About 1 more attempt on pattern 1 would be enough to judge by. A lab sweep of pattern 1 would measure the "
           "room of its clicks.");
    duel.otherAttempts = 0;
    duel.sweepLeader = true;
    CHECK(settleText(duel)
        == "The latest attempts on each decide: keep playing both. A lab sweep of both patterns would measure the room "
           "of their clicks.");

    Duel apart = duelOf(Confidence::Leaning);
    apart.apart = true;
    apart.otherAttempts = 10;
    CHECK(settleText(apart)
        == "You played pattern 2 later, and may have got better at the section since. About 10 more attempts on "
           "pattern 1, in turns with pattern 2, would tell.");

    CHECK(settleText(duelOf(Confidence::CloseCall)) == "No clear difference shows: play the one you prefer.");
}

TEST_CASE("a pattern's side reads as its pass rate, its estimate and its hardest click") {
    // One unit of x is a little over four milliseconds at this speed.
    ClickPattern pattern;
    pattern.clicks.push_back(stat(press(), 100, 105));
    pattern.clicks.push_back(stat(release(), 130, 140));
    for (ClickStat& click : pattern.clicks) {
        click.speed = 240;
        click.pct = click.centerX / 10;
    }

    Side side;
    side.which = {true, 1};
    side.attempts = 50;
    side.passed = 41;
    side.totalClicks = 2;
    side.sustainedCps = 5;
    side.estimate = 0.872;
    ClickRating rating;
    rating.click = 1;
    rating.room = Room::Sweep;
    rating.roomX = 6;
    rating.spreadX = 2.4;
    rating.cue = CueSense::Visual;
    rating.hit = 0.92;
    side.clicks.push_back(rating);
    side.hardest = 0;

    SideText text = describe(pattern, side);
    CHECK(text.title == "Pattern 2: passes 41 of the last 50, estimate 87%");
    CHECK(text.parts
        == "2 clicks, up to 5 presses a second. Hardest click: release at 13.5%, 25 ms of room, spread 10 ms, cue "
           "visual.");

    // A click that no death marks can be the hardest one all the same.
    side.clicks[0].room = Room::Unmarked;
    CHECK(describe(pattern, side).parts.find("Hardest click: release at 13.5%, no limit found yet, spread 10 ms")
        != std::string::npos);
    side.clicks[0].room = Room::Sweep;

    ClickPattern second = pattern;
    second.clicks[1].kind.player = 2;
    CHECK(describe(second, side).parts.find("Hardest click: P2 release at") != std::string::npos);

    ClickText click = describe(pattern, rating, true);
    CHECK(click.title == "Release at 13.5%: 25 ms of room (lab sweep), spread 10 ms");
    CHECK(click.detail == "Goes right 92% of the time. Cue: visual.");

    ClickRating open = rating;
    open.open = true;
    CHECK(describe(pattern, open, false).title == "Release at 13.5%: 25 ms of room or more (lab sweep), spread 10 ms");
    // No click is certain.
    ClickRating safe = rating;
    safe.hit = 0.996;
    CHECK(describe(pattern, safe, false).detail == "Goes right over 99% of the time. Cue: visual.");

    // An untagged click on the beat gets the hint, and one off it does not.
    rating.cue = CueSense::Unset;
    rating.room = Room::Deaths;
    rating.chained = true;
    CHECK(describe(pattern, rating, true).title
        == "Release at 13.5%: 25 ms of room after the click before it (surviving range), spread 10 ms");
    CHECK(describe(pattern, rating, true).detail
        == "Goes right 92% of the time. On the beat your clicks keep: try an audio cue.");
    CHECK(describe(pattern, rating, false).detail == "Goes right 92% of the time. Cue: not set.");

    // A pattern with too few passes has no pass rate, and a part with no
    // click of its own has no estimate.
    side.which = {false, 0};
    side.passes = 2;
    side.clicks.clear();
    side.hardest = -1;
    text = describe(pattern, side);
    CHECK(text.title == "New pattern 1: passed 2 times");
    CHECK(text.parts == "2 clicks, up to 5 presses a second. No click that the other pattern does not have.");
}
