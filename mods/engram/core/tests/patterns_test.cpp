#include "engram/patterns.hpp"

#include "support.hpp"

#include <doctest/doctest.h>

#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

using namespace engram;
using test::ClickScene;
using test::press;
using test::release;

namespace {

// Small thresholds, so that a handful of runs is a ready section.
Config smallConfig() {
    Config config;
    config.clickMinPasses = 4;
    config.clickPatternMinPasses = 3;
    return config;
}

ClickAnalysis analyzeScene(const ClickScene& scene, const Config& config = smallConfig()) {
    return analyzeClicks(scene.log, scene.clicks, analyze(scene.log, config), config);
}

// A pattern's outcomes as a word: P for a pass, D for a death that is the
// pattern's alone, and s for a death that does not tell it from pattern
// `other` of the section.
std::string outcomesOf(const ClickPattern& pattern, int other) {
    std::string word;
    for (const PatternOutcome& outcome : pattern.outcomes) {
        word += outcome.passed ? 'P' : (outcome.tellsFrom(other) ? 'D' : 's');
    }
    return word;
}

Click pressOf(int button, int player, double x) {
    Click click = press(x);
    click.kind = {true, button, player};
    return click;
}

// One press that survived from x 100 to 108.
ClickScene onePress() {
    ClickScene scene;
    for (const double x : {100.0, 102.0, 104.0, 106.0, 108.0}) scene.pass({press(x)});
    return scene;
}

// A tap, then a second tap, then a third press: every click in a range 8 wide.
std::vector<Click> taps(double shift) {
    return {press(100 + shift), release(130 + shift), press(200 + shift), release(230 + shift), press(300 + shift)};
}

ClickScene threeTaps() {
    ClickScene scene;
    for (const double shift : {0.0, 2.0, 4.0, 6.0, 8.0}) scene.pass(taps(shift));
    return scene;
}

} // namespace

TEST_CASE("a section shows no click statistics until enough of its passes have a click track") {
    ClickScene scene;
    scene.pass({press(100)}, 19);
    scene.death(150, {press(140)}, 5);

    const ClickAnalysis before = analyzeScene(scene, Config{});
    REQUIRE(before.sections.size() == 1);
    CHECK(before.sections[0].state == ClickState::TooFewPasses);
    CHECK(before.sections[0].passes == 19);
    CHECK(before.sections[0].patterns.empty());
    CHECK(before.ranked.empty());

    scene.pass({press(100)});

    const ClickAnalysis after = analyzeScene(scene, Config{});
    CHECK(after.sections[0].state == ClickState::Ready);
    CHECK(after.sections[0].patterns.size() == 1);
    CHECK(after.ranked.size() == 1);
}

TEST_CASE("passes are one pattern when they have the same inputs in the same order") {
    ClickScene scene;
    scene.pass({press(100), release(130), press(200), release(230)}, 3);
    scene.pass({press(100), release(130)}, 5);
    scene.pass({press(100)});

    const SectionClicks section = analyzeScene(scene).sections[0];

    CHECK(section.passes == 9);
    REQUIRE(section.patterns.size() == 2);
    // Most used first.
    CHECK(section.patterns[0].passes == 5);
    CHECK(section.patterns[0].clicks.size() == 2);
    CHECK(section.patterns[1].passes == 3);
    CHECK(section.patterns[1].clicks.size() == 4);
    // One pass on its own is no reference.
    CHECK(section.otherPasses == 1);
}

TEST_CASE("the same clicks in another order are another pattern") {
    ClickScene scene;
    scene.pass({pressOf(1, 1, 100), pressOf(1, 2, 120)}, 3);
    scene.pass({pressOf(1, 2, 100), pressOf(1, 1, 120)}, 3);

    const SectionClicks section = analyzeScene(scene).sections[0];

    REQUIRE(section.patterns.size() == 2);
    CHECK(section.patterns[0].clicks[0].kind == ClickKind{true, 1, 1});
    CHECK(section.patterns[1].clicks[0].kind == ClickKind{true, 1, 2});
}

TEST_CASE("enough passes that share no inputs are no pattern") {
    ClickScene scene;
    scene.pass({press(100)}, 2);
    scene.pass({press(100), release(130)}, 2);

    const SectionClicks section = analyzeScene(scene).sections[0];

    CHECK(section.state == ClickState::NoPattern);
    CHECK(section.patterns.empty());
    CHECK(section.otherPasses == 4);
}

TEST_CASE("a click's range and center come from passes, its typical timing from every run") {
    ClickScene scene = onePress();
    // Four deaths with the press before any that survived.
    scene.death(150, {press(96)}, 4);

    const ClickStat click = analyzeScene(scene).sections[0].patterns[0].clicks[0];

    CHECK(click.lowX == 100);
    CHECK(click.highX == 108);
    CHECK(click.centerX == 104);
    CHECK(click.pct == doctest::Approx(10.4));
    CHECK(click.songMs == doctest::Approx(416));
    CHECK(click.speed == 300);
    // 96 four times and the five passes: the middle one is 100.
    CHECK(click.samples == 9);
    CHECK(click.typicalX == 100);
    CHECK(click.biasX() == -4);
    CHECK(toMs(click.biasX(), click.speed).value() == doctest::Approx(-13.333).epsilon(0.001));
    // The median distance from 100 is 4.
    CHECK(click.spreadX == doctest::Approx(1.4826 * 4));
}

TEST_CASE("a distance in x is a time only where the x speed is known") {
    CHECK(toMs(3, 300).value() == doctest::Approx(10));
    CHECK_FALSE(toMs(3, 0));
}

TEST_CASE("a death is put down to the first click outside the range seen in passes") {
    ClickScene scene = threeTaps();
    scene.death(150, {press(99)});                                          // first press early
    scene.death(260, {press(104), release(134), press(209.5)}, 2);         // second press late
    // The first click out of range answers, whatever came after it.
    scene.death(400, {press(104), release(139), press(250), release(260), press(304)});

    const ClickPattern pattern = analyzeScene(scene).sections[0].patterns[0];

    CHECK(pattern.deaths == 4);
    CHECK(pattern.clicks[0].deaths.early == 1);
    CHECK(pattern.clicks[0].deaths.total() == 1);
    CHECK(pattern.clicks[2].deaths.late == 2);
    CHECK(pattern.clicks[1].deaths.late == 1);
    CHECK(pattern.clicks[2].deaths.total() == 2);
    CHECK(pattern.clicks[1].deathShare == doctest::Approx(0.25));
}

TEST_CASE("a death with every input in range is put down to the last input before it") {
    ClickScene scene = threeTaps();
    scene.death(180, {press(104), release(134)}, 2);
    // No input at all, and no click was due yet: no click answers for it.
    scene.death(50, {});

    const SectionClicks section = analyzeScene(scene).sections[0];

    CHECK(section.deaths == 3);
    CHECK(section.patterns[0].clicks[1].deaths.inRange == 2);
    CHECK(section.patterns[0].clicks[1].deaths.total() == 2);
    CHECK(section.unattributed == 1);
}

TEST_CASE("a death past where a click ever survived, without the click, counts it as missing") {
    // Two deaths after the release that differ only in where they ended: at
    // 205 the second press could still have come, at 215 it could not.
    ClickScene inTime = threeTaps();
    inTime.death(205, {press(104), release(134)});
    ClickScene tooLate = threeTaps();
    tooLate.death(215, {press(104), release(134)});

    const ClickPattern waiting = analyzeScene(inTime).sections[0].patterns[0];
    const ClickPattern missed = analyzeScene(tooLate).sections[0].patterns[0];

    CHECK(waiting.clicks[2].deaths.total() == 0);
    CHECK(waiting.clicks[1].deaths.inRange == 1);
    CHECK(missed.clicks[2].deaths.missing == 1);
    CHECK(missed.clicks[1].deaths.total() == 0);
}

TEST_CASE("an early input is an extra one only when the click is then made inside its range") {
    // The third click, a press, survived from 200 to 208. Every death taps
    // at 140, a whole tap early.
    const auto third = [](std::vector<Click> rest) {
        ClickScene scene = threeTaps();
        std::vector<Click> inputs = {press(104), release(134), press(140), release(150)};
        inputs.insert(inputs.end(), rest.begin(), rest.end());
        scene.death(400, inputs);
        return analyzeScene(scene).sections[0].patterns[0].clicks[2];
    };

    // The tap and nothing more: the click itself, early.
    const ClickStat once = third({});
    CHECK(once.deaths.early == 1);
    CHECK(once.deaths.extra == 0);
    CHECK(once.samples == 6);

    // The press made in its range after all: the tap was one too many, and
    // is no sample of where the player makes the click.
    const ClickStat again = third({press(204)});
    CHECK(again.deaths.extra == 1);
    CHECK(again.deaths.early == 0);
    CHECK(again.samples == 5);

    // A second press outside the range, as after a jump that went wrong,
    // and a release inside it, show no such thing.
    CHECK(third({press(215)}).deaths.early == 1);
    CHECK(third({press(170), release(204)}).deaths.early == 1);
}

TEST_CASE("a late input nearer the next click of its kind means the click between was left out") {
    ClickScene nearOwn = threeTaps();
    nearOwn.death(350, {press(104), release(134), press(215)});
    ClickScene nearNext = threeTaps();
    nearNext.death(350, {press(104), release(134), press(298)});

    const ClickStat late = analyzeScene(nearOwn).sections[0].patterns[0].clicks[2];
    const ClickStat missing = analyzeScene(nearNext).sections[0].patterns[0].clicks[2];

    CHECK(late.deaths.late == 1);
    CHECK(late.deaths.missing == 0);
    CHECK(missing.deaths.missing == 1);
    CHECK(missing.deaths.late == 0);
}

TEST_CASE("an input of another kind than the click that was due is extra, or shows that click as missing") {
    const auto passes = [] {
        ClickScene scene;
        for (const double shift : {0.0, 2.0, 4.0, 6.0}) {
            scene.pass({pressOf(1, 1, 100 + shift), pressOf(2, 1, 150 + shift), release(200 + shift)});
        }
        return scene;
    };
    ClickScene stray = passes();
    stray.death(140, {pressOf(1, 1, 103), pressOf(3, 1, 120)});
    ClickScene skipped = passes();
    skipped.death(230, {pressOf(1, 1, 103), release(203)});

    const ClickStat extra = analyzeScene(stray).sections[0].patterns[0].clicks[1];
    const ClickStat missing = analyzeScene(skipped).sections[0].patterns[0].clicks[1];

    CHECK(extra.deaths.extra == 1);
    CHECK(missing.deaths.missing == 1);
}

TEST_CASE("an input after the pattern's last click is extra on that click") {
    ClickScene scene = onePress();
    scene.death(300, {press(104), release(200)});

    const ClickStat click = analyzeScene(scene).sections[0].patterns[0].clicks[0];

    CHECK(click.deaths.extra == 1);
}

TEST_CASE("a death is read against the pattern it followed the longest") {
    ClickScene scene;
    for (const double shift : {0.0, 2.0, 4.0, 6.0, 8.0}) scene.pass({press(100 + shift), release(130 + shift)});
    for (const double shift : {0.0, 4.0, 8.0}) {
        scene.pass({press(100 + shift), release(130 + shift), press(200 + shift), release(230 + shift)});
    }
    // Two clicks fit both patterns; the third fits only the longer one.
    scene.death(280, {press(104), release(134), press(204), release(250)});

    const SectionClicks section = analyzeScene(scene).sections[0];

    REQUIRE(section.patterns.size() == 2);
    CHECK(section.patterns[0].deaths == 0);
    CHECK(section.patterns[1].deaths == 1);
    CHECK(section.patterns[1].clicks[3].deaths.late == 1);
}

TEST_CASE("a killer click took enough of the section's deaths, by share and by count") {
    ClickScene scene = threeTaps();
    scene.death(150, {press(99)}, 2);
    scene.death(260, {press(104), release(134), press(215)}, 8);

    Config config = smallConfig();
    const ClickAnalysis analysis = analyzeScene(scene, config);
    const ClickPattern& pattern = analysis.sections[0].patterns[0];

    // A fifth of the deaths, and only two of them.
    CHECK(pattern.clicks[0].deathShare == doctest::Approx(0.2));
    CHECK_FALSE(pattern.clicks[0].killer);
    CHECK(pattern.clicks[2].killer);
    // The list ranks every click a death was put down to, most deaths first.
    REQUIRE(analysis.ranked.size() == 2);
    CHECK(analysis.ranked[0].click == 2);
    CHECK(analysis.ranked[1].click == 0);
    CHECK(analysis.at(analysis.ranked[0]).deaths.total() == 8);

    config.killerMinDeaths = 2;
    CHECK(analyzeScene(scene, config).sections[0].patterns[0].clicks[0].killer);
    config.killerShare = 0.9;
    CHECK_FALSE(analyzeScene(scene, config).sections[0].patterns[0].clicks[2].killer);
}

TEST_CASE("two clicks are a chain when deaths keep both in range with a gap no pass has") {
    // In both scenes each click survived anywhere in a range 10 wide. In the
    // first the release always follows the press by 30; in the second the
    // two move freely.
    ClickScene locked;
    for (const double x : {100.0, 102.0, 104.0, 106.0, 108.0, 110.0}) locked.pass({press(x), release(x + 30)});
    ClickScene loose;
    loose.pass({press(100), release(140)});
    loose.pass({press(110), release(130)});
    for (const double x : {102.0, 104.0, 106.0, 108.0}) loose.pass({press(x), release(x + 30)});
    for (ClickScene* scene : {&locked, &loose}) scene->death(160, {press(108), release(132)}, 3);

    const ClickPattern dependent = analyzeScene(locked).sections[0].patterns[0];
    const ClickPattern independent = analyzeScene(loose).sections[0].patterns[0];

    REQUIRE(dependent.links.size() == 1);
    CHECK(dependent.links[0].lowGap == 30);
    CHECK(dependent.links[0].highGap == 30);
    CHECK(dependent.links[0].correlation == doctest::Approx(1));
    CHECK(dependent.links[0].inRangeDeaths == 3);
    CHECK(dependent.links[0].offGapDeaths == 3);
    CHECK(dependent.links[0].dependent);
    REQUIRE(dependent.chains.size() == 1);
    CHECK(dependent.chains[0].first == 0);
    CHECK(dependent.chains[0].last == 1);

    CHECK(independent.links[0].inRangeDeaths == 3);
    CHECK(independent.links[0].offGapDeaths == 0);
    CHECK_FALSE(independent.links[0].dependent);
    CHECK(independent.chains.empty());
}

TEST_CASE("a chain needs enough deaths, and most in-range deaths at its second click") {
    ClickScene scene;
    for (const double x : {100.0, 102.0, 104.0, 106.0, 108.0, 110.0}) scene.pass({press(x), release(x + 30)});
    scene.death(160, {press(108), release(132)}, 2);

    Config config = smallConfig();
    CHECK_FALSE(analyzeScene(scene, config).sections[0].patterns[0].links[0].dependent);
    config.chainMinDeaths = 2;
    CHECK(analyzeScene(scene, config).sections[0].patterns[0].links[0].dependent);

    // Deaths after the release with a gap passes have too: once they
    // outnumber the others two to one, the gap is not what kills.
    scene.death(160, {press(104), release(134)}, 5);
    CHECK_FALSE(analyzeScene(scene, config).sections[0].patterns[0].links[0].dependent);
}

TEST_CASE("dependent links that share a click are one chain") {
    ClickScene scene;
    for (const double x : {100.0, 102.0, 104.0, 106.0, 108.0, 110.0}) {
        scene.pass({press(x), release(x + 30), press(x + 60), release(x + 200)});
    }
    scene.death(150, {press(108), release(132)}, 3);
    scene.death(190, {press(104), release(134), press(170)}, 3);

    const ClickPattern pattern = analyzeScene(scene).sections[0].patterns[0];

    CHECK(pattern.links[0].dependent);
    CHECK(pattern.links[1].dependent);
    CHECK_FALSE(pattern.links[2].dependent);
    REQUIRE(pattern.chains.size() == 1);
    CHECK(pattern.chains[0].first == 0);
    CHECK(pattern.chains[0].last == 2);
}

TEST_CASE("a click belongs to the section its percent lies in") {
    ClickScene scene;
    // Runs from the start through both sections.
    scene.pass({press(100), press(600)}, 3);
    // Runs from the anchor at 50%.
    for (int i = 0; i < 3; ++i) scene.add(50, 100, Outcome::Completed, {press(600)});
    // A run from between the anchors enters the second section running: what
    // it did before the anchor is not that section's.
    scene.add(30, 100, Outcome::Completed, {press(400), press(600)});

    Config config = smallConfig();
    config.clickMinPasses = 3;
    const ClickAnalysis analysis = analyzeScene(scene, config);

    REQUIRE(analysis.sections.size() == 2);
    CHECK(analysis.sections[0].toPct == 50);
    CHECK(analysis.sections[0].passes == 3);
    REQUIRE(analysis.sections[0].patterns.size() == 1);
    CHECK(analysis.sections[0].patterns[0].clicks.size() == 1);
    CHECK(analysis.sections[0].patterns[0].clicks[0].centerX == 100);

    CHECK(analysis.sections[1].passes == 7);
    REQUIRE(analysis.sections[1].patterns.size() == 1);
    CHECK(analysis.sections[1].patterns[0].passes == 7);
    CHECK(analysis.sections[1].patterns[0].clicks[0].centerX == 600);
}

TEST_CASE("an attempt that started on an anchor keeps the inputs it made just before the anchor's percent") {
    ClickScene scene;
    for (int i = 0; i < 3; ++i) scene.add(50, 100, Outcome::Completed, {press(600)});
    // Within the anchor's tolerance, and a press before 50%.
    for (int i = 0; i < 3; ++i) scene.add(49.9, 100, Outcome::Completed, {press(499.5), press(600)});

    Config config = smallConfig();
    config.clickMinPasses = 3;
    const SectionClicks section = analyzeScene(scene, config).sections[1];

    CHECK(section.passes == 6);
    REQUIRE(section.patterns.size() == 2);
    CHECK(section.patterns[1].clicks.size() == 2);
}

TEST_CASE("only the player's own counted runs with a whole click track make click statistics") {
    ClickScene scene = onePress();
    const int counted = analyzeScene(scene).sections[0].passes;

    scene.pass({press(104)});
    scene.log.attempts.back().playback = true;
    scene.pass({press(104)});
    scene.log.attempts.back().noclip = true;
    scene.pass({press(104)});
    scene.clicks.tracks.back().truncated = true;
    scene.pass({press(104)});
    scene.clicks.tracks.pop_back();
    scene.pass({press(104)});
    scene.log.attempts.back().id.clear();

    CHECK(analyzeScene(scene).sections[0].passes == counted);

    Config counting = smallConfig();
    counting.countFlagged = true;
    CHECK(analyzeScene(scene, counting).sections[0].passes == counted + 1);
}

TEST_CASE("click statistics leave out attempts on a fixed seed, and a case's statistics hold that case alone") {
    // The level as the game deals it: one press near x 104.
    ClickScene scene = onePress();
    const int dealt = analyzeScene(scene).sections[0].passes;

    // Case 77 from the level start has its press near x 504, and case 78
    // near x 704. Both were practiced on a kept seed.
    const auto practice = [&](std::uint64_t seed, double x, SeedSource source) {
        for (const double shift : {0.0, 2.0, 4.0, 6.0, 8.0}) {
            scene.pass({press(x + shift)});
            scene.log.attempts.back().seed = {source, seed, {}};
        }
    };
    practice(77, 500, SeedSource::Kept);
    practice(78, 700, SeedSource::Kept);
    // The game dealt case 77 once by itself, which counts both ways.
    scene.pass({press(503)});
    scene.log.attempts.back().seed = {SeedSource::Game, 77, {}};
    // The lab's replay of the case is not the player's run.
    scene.pass({press(504)});
    scene.log.attempts.back().seed = {SeedSource::Lab, 77, {}};
    scene.log.attempts.back().playback = true;

    const Config config = smallConfig();
    const Analysis analysis = analyze(scene.log, config);

    const ClickAnalysis all = analyzeClicks(scene.log, scene.clicks, analysis, config);
    CHECK(all.sections[0].passes == dealt + 1);

    const CaseKey first{0, 77};
    const ClickAnalysis one = analyzeClicks(scene.log, scene.clicks, analysis, config, &first);
    CHECK(one.sections[0].passes == 6);
    REQUIRE(one.sections[0].patterns.size() == 1);
    REQUIRE(one.sections[0].patterns[0].clicks.size() == 1);
    CHECK(one.sections[0].patterns[0].clicks[0].lowX == doctest::Approx(500));
    CHECK(one.sections[0].patterns[0].clicks[0].highX == doctest::Approx(508));

    const CaseKey second{0, 78};
    const ClickAnalysis other = analyzeClicks(scene.log, scene.clicks, analysis, config, &second);
    CHECK(other.sections[0].passes == 5);
    CHECK(other.sections[0].patterns[0].clicks[0].lowX == doctest::Approx(700));
}

TEST_CASE("an attempt is on a case only from the case's starting point and from its seed") {
    Attempt attempt;
    attempt.startPct = 40;
    attempt.seed.state = 7;

    CHECK(attempt.onCase({40.2, 7}, 0.3));
    // The same seed from another starting point is another case.
    CHECK_FALSE(attempt.onCase({41, 7}, 0.3));
    CHECK_FALSE(attempt.onCase({40.2, 8}, 0.3));
    // An attempt whose seed was never read is on no case, not on case 0.
    attempt.seed.state.reset();
    CHECK_FALSE(attempt.onCase({40, 0}, 0.3));
}

TEST_CASE("a section where x runs backward in half of its passes or more has no click statistics") {
    ClickScene half;
    half.pass({press(100), release(200)}, 4);
    half.pass({press(300), release(200)}, 4);
    ClickScene fewer = half;
    fewer.pass({press(100), release(200)});

    const SectionClicks backward = analyzeScene(half).sections[0];

    CHECK(backward.state == ClickState::Backward);
    CHECK(backward.patterns.empty());
    CHECK(analyzeScene(fewer).sections[0].state == ClickState::Ready);
}

TEST_CASE("a death that follows two patterns equally far goes to the one it does not leave, then to the most used") {
    // The most used pattern has a third click that survived up to 308. The
    // other one ends after its release.
    ClickScene scene;
    scene.pass({press(100), release(130), press(300)}, 3);
    scene.pass({press(104), release(134), press(308)}, 2);
    scene.pass({press(102), release(132)}, 3);
    // Past 308 without the third click: the longer pattern is left, the
    // shorter one is not.
    ClickScene past = scene;
    past.death(350, {press(102), release(132)});
    // Before the third click is overdue, neither pattern is left.
    ClickScene before = scene;
    before.death(200, {press(102), release(132)});

    const SectionClicks left = analyzeScene(past).sections[0];
    const SectionClicks kept = analyzeScene(before).sections[0];

    REQUIRE(left.patterns.size() == 2);
    REQUIRE(left.patterns[0].clicks.size() == 3);
    CHECK(left.patterns[0].deaths == 0);
    CHECK(left.patterns[1].deaths == 1);
    CHECK(kept.patterns[0].deaths == 1);
    CHECK(kept.patterns[1].deaths == 0);
}

TEST_CASE("a death that two patterns explain equally well tells neither from the other") {
    // Both patterns begin with the same press and release. The first goes on
    // with one press, the second with a tap further on.
    const auto scene = [] {
        ClickScene result;
        for (const double shift : {0.0, 2.0, 4.0, 6.0}) {
            result.pass({press(100 + shift), release(130 + shift), press(200 + shift)});
        }
        for (const double shift : {0.0, 2.0, 4.0}) {
            result.pass({press(100 + shift), release(130 + shift), press(300 + shift), release(330 + shift)});
        }
        return result;
    };
    // The two deaths differ only in how far the run got: before the patterns
    // part, or into the tap that only the second pattern has.
    ClickScene before = scene();
    before.death(150, {press(102), release(132)});
    ClickScene after = scene();
    after.death(380, {press(102), release(132), press(302), release(350)});

    const SectionClicks shared = analyzeScene(before).sections[0];
    const SectionClicks own = analyzeScene(after).sections[0];

    REQUIRE(shared.patterns.size() == 2);
    REQUIRE(own.patterns.size() == 2);
    // The most used pattern takes the death it cannot be told from.
    CHECK(shared.patterns[0].deaths == 1);
    CHECK(shared.patterns[0].sharedDeaths == 1);
    CHECK(outcomesOf(shared.patterns[0], 1) == "PPPPs");
    CHECK(outcomesOf(shared.patterns[1], 0) == "PPP");

    CHECK(own.patterns[1].deaths == 1);
    CHECK(own.patterns[1].sharedDeaths == 0);
    CHECK(outcomesOf(own.patterns[1], 0) == "PPPD");
    CHECK(outcomesOf(own.patterns[0], 1) == "PPPP");
}

TEST_CASE("a mistimed click past the shared part is a death of the pattern whose click it was nearer") {
    // The less used pattern presses at 200, the more used one at 300.
    ClickScene scene;
    for (const double shift : {0.0, 2.0, 4.0, 6.0}) {
        scene.pass({press(100 + shift), release(130 + shift), press(300 + shift), release(330 + shift)});
    }
    for (const double shift : {0.0, 2.0, 4.0}) {
        scene.pass({press(100 + shift), release(130 + shift), press(200 + shift)});
    }
    // A press at 197 is early for both, and three units from the first.
    scene.death(220, {press(102), release(132), press(197)});

    const SectionClicks section = analyzeScene(scene).sections[0];

    REQUIRE(section.patterns.size() == 2);
    CHECK(section.patterns[0].deaths == 0);
    CHECK(section.patterns[1].deaths == 1);
    CHECK(section.patterns[1].clicks[2].deaths.early == 1);
    CHECK(outcomesOf(section.patterns[1], 0) == "PPPD");
}

TEST_CASE("a death among the clicks two patterns share is shared, and one past them is not") {
    // Both patterns press, then release, and part at a second press.
    const auto scene = [] {
        ClickScene result;
        for (const double shift : {0.0, 2.0, 4.0, 6.0}) {
            result.pass({press(100 + shift), release(130 + shift), press(200)});
        }
        for (const double shift : {0.0, 2.0, 4.0}) {
            result.pass({press(100 + shift), release(130 + shift), press(300), release(330)});
        }
        return result;
    };
    // The two deaths differ only in where the release came: late for both
    // patterns, or in range with the run then going past the first
    // pattern's second press without one.
    ClickScene among = scene();
    among.death(250, {press(102), release(140)});
    ClickScene past = scene();
    past.death(250, {press(102), release(132)});

    const SectionClicks shared = analyzeScene(among).sections[0];
    const SectionClicks own = analyzeScene(past).sections[0];

    REQUIRE(shared.patterns.size() == 2);
    CHECK(sharedClicks(shared.patterns[0], shared.patterns[1]) == 2);
    CHECK(shared.patterns[0].sharedDeaths == 1);
    CHECK(outcomesOf(shared.patterns[0], 1) == "PPPPs");

    // The first pattern's press never came, so the run was on the second.
    REQUIRE(own.patterns.size() == 2);
    CHECK(own.patterns[1].sharedDeaths == 0);
    CHECK(outcomesOf(own.patterns[1], 0) == "PPPD");
}

TEST_CASE("a click mistimed among the shared clicks is the most used pattern's, however near the other's range") {
    // Both patterns press and release, and the less used one goes on. Its
    // release survived from 126 to 132, the more used one's from 130 to 136.
    ClickScene scene;
    for (const double shift : {0.0, 2.0, 4.0, 6.0}) scene.pass({press(100 + shift), release(130 + shift)});
    for (const double shift : {-4.0, 0.0, 2.0}) {
        scene.pass({press(100 + shift), release(130 + shift), press(300), release(330)});
    }
    // A release at 125 is one unit early for the less used pattern and five
    // for the other. Past the shared clicks the nearer would take it.
    scene.death(150, {press(102), release(125)});

    const SectionClicks section = analyzeScene(scene).sections[0];

    REQUIRE(section.patterns.size() == 2);
    REQUIRE(sharedClicks(section.patterns[0], section.patterns[1]) == 2);
    CHECK(section.patterns[0].deaths == 1);
    CHECK(section.patterns[1].deaths == 0);
    CHECK(outcomesOf(section.patterns[0], 1) == "PPPPs");
}

TEST_CASE("a death among the shared clicks is shared even where only one of the two ranges holds its click") {
    // The more used pattern's press survived from 100 to 106, the other's
    // from 96 to 102.
    ClickScene scene;
    for (const double shift : {0.0, 2.0, 4.0, 6.0}) scene.pass({press(100 + shift), release(130 + shift)});
    for (const double shift : {-4.0, 0.0, 2.0}) {
        scene.pass({press(100 + shift), release(130 + shift), press(300), release(330)});
    }
    // A press at 104 is in the first range only, so the death follows the
    // more used pattern further. It ends before the release that both have.
    scene.death(115, {press(104)});

    const SectionClicks section = analyzeScene(scene).sections[0];

    REQUIRE(section.patterns.size() == 2);
    CHECK(section.patterns[0].deaths == 1);
    CHECK(outcomesOf(section.patterns[0], 1) == "PPPPs");
}

TEST_CASE("past the shared clicks a death is the pattern's whose own click the stray input was") {
    // The two patterns part at the third click: the less used one presses
    // there, the more used one has the second player press.
    ClickScene scene;
    scene.pass({press(100), release(130), pressOf(1, 2, 200)}, 4);
    scene.pass({press(100), release(130), press(200)}, 3);
    // A press 15 late: the less used pattern's own click at another time,
    // and an input the more used one does not have.
    scene.death(250, {press(100), release(130), press(215)});

    const SectionClicks section = analyzeScene(scene).sections[0];

    REQUIRE(section.patterns.size() == 2);
    CHECK(section.patterns[0].deaths == 0);
    CHECK(section.patterns[1].deaths == 1);
    CHECK(section.patterns[1].clicks[2].deaths.late == 1);
}

TEST_CASE("which pattern a death goes to does not depend on which pattern is the most used") {
    // Three ways to start: a press from 100 to 110, one from 105 to 120,
    // and one from 131 to 140. The first two share that press, and the
    // third shares it with neither.
    const auto scene = [](int first, int second) {
        ClickScene result;
        result.pass({press(100)}, first - 1);
        result.pass({press(110)});
        result.pass({press(105), release(150)}, second - 1);
        result.pass({press(120), release(150)});
        result.pass({press(131), release(150), press(200)}, 2);
        result.pass({press(140), release(150), press(200)});
        // A press at 125 is five late for the second and six early for the
        // third, which is nearer than the first.
        result.death(128, {press(125)});
        return result;
    };

    for (const auto& [first, second] : {std::pair{5, 4}, std::pair{4, 5}}) {
        const SectionClicks section = analyzeScene(scene(first, second)).sections[0];

        REQUIRE(section.patterns.size() == 3);
        // The pattern with the release only, wherever it stands.
        const std::size_t nearest = section.patterns[0].clicks.size() == 2 ? 0 : 1;
        CHECK(section.patterns[nearest].deaths == 1);
        CHECK(section.patterns[2].deaths == 0);
        // The death says that the run was not on the third pattern, and
        // not which of the first two it was on.
        CHECK(section.patterns[nearest].outcomes.back().tellsFrom(2));
        CHECK_FALSE(section.patterns[nearest].outcomes.back().tellsFrom(nearest == 0 ? 1 : 0));
    }
}

TEST_CASE("a death tells a pattern from the patterns it had left, and not from one it was still on") {
    // Three patterns begin with the same press. The second and the third
    // also have the same release, and part after it.
    ClickScene scene;
    scene.pass({press(100), press(200)}, 5);
    scene.pass({press(100), release(130), press(300)}, 4);
    scene.pass({press(100), release(130), release(300), press(330)}, 3);
    // The release came, and the run ended before the two patterns part.
    scene.death(250, {press(100), release(130)});

    const SectionClicks section = analyzeScene(scene).sections[0];

    REQUIRE(section.patterns.size() == 3);
    const ClickPattern& second = section.patterns[1];
    CHECK(second.deaths == 1);
    CHECK(second.sharedDeaths == 1);
    CHECK(outcomesOf(second, 0) == "PPPPD");
    CHECK(outcomesOf(second, 2) == "PPPPs");
}

TEST_CASE("a pattern's outcomes are its passes and deaths in the order they were played") {
    ClickScene scene;
    scene.pass({press(100)}, 2);
    scene.death(150, {press(140)});
    scene.pass({press(104)}, 2);
    scene.death(150, {press(60)}, 2);
    scene.pass({press(108)});

    const ClickPattern pattern = analyzeScene(scene).sections[0].patterns[0];

    CHECK(pattern.passes == 5);
    CHECK(pattern.deaths == 3);
    CHECK(outcomesOf(pattern, 1) == "PPDPPDDP");
}

TEST_CASE("the spread of a gap is measured over passes and deaths that made both clicks") {
    ClickScene scene;
    // The release follows the press by 30 in every pass, wherever the press is.
    for (const double x : {100.0, 102.0, 104.0, 106.0, 108.0}) scene.pass({press(x), release(x + 30)});

    const ClickLink steady = analyzeScene(scene).sections[0].patterns[0].links[0];
    CHECK(steady.gapSamples == 5);
    CHECK(steady.spreadGap == 0);

    // Four deaths with both clicks in range and a gap of 26, and one that
    // died before the release.
    scene.death(160, {press(108), release(134)}, 4);
    scene.death(120, {press(104)});

    const ClickLink varied = analyzeScene(scene).sections[0].patterns[0].links[0];
    CHECK(varied.gapSamples == 9);
    // Five gaps of 30 and four of 26: the middle one is 30, and the median
    // distance from it is 0.
    CHECK(varied.spreadGap == 0);

    // Two more of 26 and seven of 22.
    scene.death(160, {press(108), release(134)}, 2);
    scene.death(160, {press(108), release(130)}, 7);
    const ClickLink wide = analyzeScene(scene).sections[0].patterns[0].links[0];
    CHECK(wide.gapSamples == 18);
    // Seven of 22, six of 26, five of 30: the middle is 26 and the median
    // distance from it is 4.
    CHECK(wide.spreadGap == doctest::Approx(1.4826 * 4));
}

TEST_CASE("passes that too few others share are kept as other patterns with no deaths") {
    ClickScene scene;
    scene.pass({press(100), release(130)}, 4);
    scene.pass({press(100)}, 2);
    scene.death(150, {press(100)}, 3);

    const SectionClicks section = analyzeScene(scene).sections[0];

    REQUIRE(section.patterns.size() == 1);
    CHECK(section.otherPasses == 2);
    REQUIRE(section.otherPatterns.size() == 1);
    const ClickPattern& other = section.otherPatterns[0];
    CHECK(other.passes == 2);
    REQUIRE(other.clicks.size() == 1);
    CHECK(other.clicks[0].samples == 2);
    // No death is read against it: the three go to the reference.
    CHECK(other.deaths == 0);
    CHECK(outcomesOf(other, 0) == "PP");
    CHECK(section.patterns[0].deaths == 3);
}

TEST_CASE("a death with no input past the clicks a pattern shares with an other pattern tells the two apart no more") {
    // The other pattern has the reference's press and release, and nothing
    // after them. Its place comes after the section's one pattern.
    const auto scene = [] {
        ClickScene result;
        for (const double shift : {0.0, 2.0, 4.0, 6.0}) {
            result.pass({press(100 + shift), release(130 + shift), press(200 + shift)});
        }
        result.pass({press(102), release(132)});
        return result;
    };
    // The deaths differ only in how far the run got: before the release,
    // to the release and no further, or to a third press that is late.
    ClickScene among = scene();
    among.death(120, {press(102)});
    ClickScene after = scene();
    after.death(250, {press(102), release(132)});
    ClickScene past = scene();
    past.death(250, {press(102), release(132), press(215)});

    const SectionClicks shared = analyzeScene(among).sections[0];
    const SectionClicks either = analyzeScene(after).sections[0];
    const SectionClicks own = analyzeScene(past).sections[0];

    REQUIRE(shared.patterns.size() == 1);
    REQUIRE(shared.otherPatterns.size() == 1);
    CHECK(outcomesOf(shared.patterns[0], 1) == "PPPPs");
    CHECK(shared.patterns[0].sharedDeaths == 1);
    // The run that made the two clicks and nothing more is the other
    // pattern as much as the reference with its last press left out.
    CHECK(outcomesOf(either.patterns[0], 1) == "PPPPs");
    CHECK(outcomesOf(own.patterns[0], 1) == "PPPPD");
    CHECK(own.patterns[0].sharedDeaths == 0);
}

TEST_CASE("an input's place is the one click statistics count it at") {
    // Anchors at the start, 40% and 70%, and a run through all three
    // sections that starts at the first two in turn.
    ClickScene scene;
    const std::vector<Click> inputs = {press(100), release(130), press(450), release(480), press(520), press(800)};
    scene.pass(inputs, 4);
    const std::vector<Click> later = {press(450), release(480), press(520), press(800)};
    for (int i = 0; i < 4; ++i) scene.add(40, 100, Outcome::Completed, later);
    for (int i = 0; i < 4; ++i) scene.add(70, 100, Outcome::Completed, {press(800)});
    const ClickAnalysis analysis = analyzeScene(scene);
    REQUIRE(analysis.sections.size() == 3);

    const auto whole = placesOf(analysis, 0, inputs);
    REQUIRE(whole.size() == 6);
    CHECK(whole[1] == ClickPlace{0, 1, 100});
    CHECK(whole[2] == ClickPlace{40, 0, 450});
    CHECK(whole[4] == ClickPlace{40, 2, 450});
    CHECK(whole[5] == ClickPlace{70, 0, 800});
    // The clicks that statistics have at those places.
    CHECK(analysis.sections[1].patterns[0].clicks[2].centerX == 520);
    CHECK(analysis.sections[2].patterns[0].clicks[0].centerX == 800);

    // A run that began on the second anchor, and one that began inside its
    // section: what it did before the next anchor has no place.
    CHECK(placesOf(analysis, 40, later)[0] == ClickPlace{40, 0, 450});
    const auto inside = placesOf(analysis, 46, std::span(later).subspan(1));
    CHECK_FALSE(inside[0].has_value());
    CHECK_FALSE(inside[1].has_value());
    CHECK(inside[2] == ClickPlace{70, 0, 800});

    CHECK(placesOf(ClickAnalysis{}, 0, inputs) == std::vector<std::optional<ClickPlace>>(6));
}

TEST_CASE("an outcome has its run's place among all of the section's entries") {
    ClickScene scene;
    scene.pass({press(100)}, 3);
    scene.pass({press(100), release(130)}, 3);
    scene.pass({press(100)}, 1);
    const SectionClicks section = analyzeScene(scene).sections[0];

    REQUIRE(section.patterns.size() == 2);
    CHECK(section.patterns[0].outcomes.back().entry == 6);
    CHECK(section.patterns[1].outcomes.front().entry == 3);
}
