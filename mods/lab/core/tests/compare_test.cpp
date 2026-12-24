#include "lab/compare.hpp"

#include "support.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace engram;
using namespace engram::lab;
using namespace engram::lab::test;

namespace {

// At this speed one unit of x is one step, a little over four milliseconds.
constexpr double kSpeed = 240;

// A click whose passes had it within `width` units around `x`, with no
// death at either end of that range.
ClickStat made(const ClickKind& kind, double x, double width, double spreadX, int samples) {
    ClickStat click = stat(kind, x - width / 2, x + width / 2);
    click.speed = kSpeed;
    click.typicalX = x;
    click.spreadX = spreadX;
    click.samples = samples;
    return click;
}

// The same click with deaths at both ends of its range.
ClickStat marked(ClickStat click) {
    click.deaths.early = 1;
    click.deaths.late = 1;
    return click;
}

// A click that asks nothing of the player's timing: wide, and well sampled.
ClickStat easy(const ClickKind& kind, double x) {
    return made(kind, x, 20, 1, 400);
}

std::string times(std::string_view word, int count) {
    std::string result;
    for (int i = 0; i < count; ++i) result += word;
    return result;
}

// A pattern of these clicks. `runs` are its runs in the order they were
// played, P for a pass and D for a death, each of which tells the pattern
// from every other.
ClickPattern patternOf(std::vector<ClickStat> clicks, std::string_view runs = "") {
    ClickPattern pattern;
    pattern.links.resize(clicks.empty() ? 0 : clicks.size() - 1);
    pattern.clicks = std::move(clicks);
    for (const char run : runs) {
        pattern.outcomes.push_back({run == 'P', 0});
        ++(run == 'P' ? pattern.passes : pattern.deaths);
    }
    return pattern;
}

bool sameInputs(const ClickPattern& a, const ClickPattern& b) {
    return a.clicks.size() == b.clicks.size()
        && std::equal(a.clicks.begin(), a.clicks.end(), b.clicks.begin(), [](const ClickStat& x, const ClickStat& y) {
               return x.kind == y.kind;
           });
}

// Engram tells the patterns of a section apart by their inputs, so no two
// of them have the same inputs in the same order: with one button, no two
// have as many clicks.
SectionClicks sectionOf(std::vector<ClickPattern> patterns, std::vector<ClickPattern> others = {}) {
    SectionClicks section;
    section.state = ClickState::Ready;
    section.patterns = std::move(patterns);
    section.otherPatterns = std::move(others);
    std::vector<const ClickPattern*> all;
    for (const ClickPattern& pattern : section.patterns) all.push_back(&pattern);
    for (const ClickPattern& pattern : section.otherPatterns) all.push_back(&pattern);
    for (std::size_t a = 0; a < all.size(); ++a) {
        for (std::size_t b = a + 1; b < all.size(); ++b) REQUIRE_FALSE(sameInputs(*all[a], *all[b]));
    }
    return section;
}

// Every pattern here begins with the same press and release, so that what
// is compared is what comes after.
std::vector<ClickStat> after(std::vector<ClickStat> own) {
    std::vector<ClickStat> clicks = {easy(press(), 100), easy(release(), 130)};
    clicks.insert(clicks.end(), own.begin(), own.end());
    return clicks;
}

// Three easy ways to go on, each a click longer than the one before.
std::vector<ClickStat> hold(double x) {
    return {easy(press(), x)};
}

std::vector<ClickStat> tap(double x) {
    return {easy(press(), x), easy(release(), x + 30)};
}

std::vector<ClickStat> tapThenHold(double x) {
    return {easy(press(), x), easy(release(), x + 30), easy(press(), x + 60)};
}

Comparison compared(const SectionClicks& section, const Evidence& evidence = {}, const Weights& weights = {}) {
    const auto comparison = compare(section, evidence, weights);
    REQUIRE(comparison.has_value());
    return *comparison;
}

// A narrow click that the player places within a few milliseconds.
ClickStat narrowAndTight(double x) {
    return marked(made(press(), x, 5, 0.7, 40));
}

// A click with twice the room, which the player scatters over all of it.
ClickStat roomyAndLoose(double x) {
    return marked(made(press(), x, 11, 5, 40));
}

} // namespace

TEST_CASE("a narrow click with a tight spread beats a roomier one with a wide spread") {
    // The narrow click is a tap's press, the roomy one a press that is held.
    const ClickPattern narrow = patternOf(after({narrowAndTight(200), easy(release(), 230)}));
    const ClickPattern roomy = patternOf(after({roomyAndLoose(300)}));

    const Comparison comparison = compared(sectionOf({roomy, narrow}));

    REQUIRE(comparison.duels.size() == 1);
    const Duel& duel = comparison.duels[0];
    CHECK(comparison.leading == Which{true, 1});
    CHECK(duel.leader.clicks[0].roomX < duel.other.clicks[0].roomX);
    CHECK(duel.leader.estimate > duel.other.estimate);
    CHECK(duel.confidence == Confidence::Leaning);
    CHECK(duel.basis == Basis::Estimate);
    CHECK(duel.reason == Reason::Timing);
    CHECK(duel.concession == Concession::LessRoom);

    // The same two clicks, and the roomier one now placed as tightly: there
    // is nothing left to choose the narrow one for.
    ClickStat tight = roomyAndLoose(300);
    tight.spreadX = 0.7;
    const Comparison even = compared(sectionOf({patternOf(after({tight})), narrow}));
    CHECK(even.duels[0].leader.estimate == doctest::Approx(even.duels[0].other.estimate).epsilon(0.01));
    CHECK_FALSE(even.recommends());
}

TEST_CASE("fewer clicks beat more clicks that are each as easy") {
    const auto taps = [](double from, int count) {
        std::vector<ClickStat> clicks;
        for (int i = 0; i < count; ++i) {
            clicks.push_back(easy(press(), from + 100 * i));
            clicks.push_back(easy(release(), from + 100 * i + 30));
        }
        return clicks;
    };
    const ClickPattern few = patternOf(after(taps(1000, 1)));
    const ClickPattern many = patternOf(after(taps(2000, 4)));

    const Duel duel = compared(sectionOf({many, few})).duels[0];

    CHECK(duel.leader.which == Which{true, 1});
    CHECK(duel.leader.timing == doctest::Approx(duel.other.timing).epsilon(0.01));
    CHECK(duel.leader.slips > duel.other.slips);
    CHECK(duel.leader.estimate > duel.other.estimate);
    CHECK(duel.reason == Reason::Clicks);

    // Were no click ever to slip, the number of clicks would not matter.
    Weights noSlips;
    noSlips.slip = 0;
    const Duel level = compared(sectionOf({many, few}), {}, noSlips).duels[0];
    CHECK(level.leader.slips == level.other.slips);
    CHECK(level.leader.estimate == doctest::Approx(level.other.estimate).epsilon(0.01));
}

TEST_CASE("a fast pattern with more room loses to a slower one on strain") {
    // Three presses a quarter of a second apart, one of them narrow.
    const ClickPattern slow = patternOf(after({
        marked(made(press(), 1000, 5, 1.5, 40)),
        easy(release(), 1030),
        easy(press(), 1060),
        easy(release(), 1090),
        easy(press(), 1120),
    }));
    // Nine presses a twelfth of a second apart, each with a tenth of a
    // second of room.
    std::vector<ClickStat> spam;
    for (int i = 0; i < 9; ++i) {
        spam.push_back(marked(made(press(), 2000 + 20 * i, 23, 1.5, 40)));
        spam.push_back(marked(made(release(), 2010 + 20 * i, 23, 1.5, 40)));
    }
    const ClickPattern fast = patternOf(after(spam));
    const SectionClicks section = sectionOf({fast, slow});

    const Duel duel = compared(section).duels[0];

    CHECK(duel.leader.which == Which{true, 1});
    CHECK(duel.other.sustainedCps == 9);
    CHECK(duel.other.peakCps == doctest::Approx(12));
    CHECK(duel.leader.sustainedCps == 3);
    CHECK(duel.other.timing > duel.leader.timing);
    CHECK(duel.other.strain < duel.leader.strain);
    CHECK(duel.reason == Reason::Strain);
    CHECK(duel.concession == Concession::LessRoom);

    // With the strain penalty off, the room decides, and for the fast one.
    Weights noStrain;
    noStrain.strainScale = 0;
    const Duel roomOnly = compared(section, {}, noStrain).duels[0];
    CHECK(roomOnly.leader.which == Which{true, 0});
    CHECK(roomOnly.leader.strain == 1);

    // A player comfortable at that rate is not penalised for it either.
    Weights quickHands;
    quickHands.comfortCps = 12;
    CHECK(compared(section, {}, quickHands).duels[0].leader.which == Which{true, 0});
}

TEST_CASE("real pass rates override the estimate once both patterns have enough attempts") {
    const std::vector<ClickStat> narrow = after({narrowAndTight(200), easy(release(), 230)});
    const std::vector<ClickStat> roomy = after({roomyAndLoose(300)});

    // The estimate is for the narrow click. The player passes the roomy one
    // nine times in ten and the narrow one every other time.
    const Comparison comparison = compared(sectionOf({
        patternOf(narrow, times("PD", 25)),
        patternOf(roomy, times("PPPPPPPPPD", 5)),
    }));

    const Duel& duel = comparison.duels[0];
    CHECK(comparison.leading == Which{true, 1});
    CHECK(duel.leader.estimate < duel.other.estimate);
    CHECK(duel.leader.attempts == 50);
    CHECK(duel.leader.passed == 45);
    CHECK(duel.other.passed == 25);
    CHECK(duel.confidence == Confidence::Confident);
    CHECK(duel.basis == Basis::Results);
    CHECK(duel.reason == Reason::PassRate);
    CHECK(duel.concession == Concession::Timing);
    CHECK(comparison.recommends());

    // Without the attempts, the estimate is all there is.
    CHECK(compared(sectionOf({patternOf(narrow), patternOf(roomy)})).leading == Which{true, 0});
}

TEST_CASE("too few attempts give no winner, and the same pass rates over enough attempts do") {
    const std::vector<ClickStat> one = after(hold(200));
    const std::vector<ClickStat> other = after(tap(300));

    const Comparison thin = compared(sectionOf({patternOf(one, "PPPPP"), patternOf(other, "PDPDP")}));

    CHECK(thin.confidence == Confidence::TooEarly);
    CHECK_FALSE(thin.recommends());
    // What would settle it: more attempts on both.
    CHECK(thin.duels[0].leaderAttempts > 0);
    CHECK(thin.duels[0].otherAttempts > 0);

    const Comparison enough = compared(sectionOf({
        patternOf(one, times("PPPPP", 10)),
        patternOf(other, times("PDPDP", 10)),
    }));
    CHECK(enough.confidence == Confidence::Confident);
    CHECK(enough.leading == Which{true, 0});
    CHECK(enough.duels[0].leaderAttempts == 0);
}

TEST_CASE("pass rates that stay close over enough attempts are a close call") {
    const Comparison comparison = compared(sectionOf({
        patternOf(after(hold(200)), times("PPPPPPPDDD", 5)),
        patternOf(after(tap(300)), times("PPPPPPPDDD", 4) + "PPPPPPDDDD"),
    }));

    // One pass in fifty apart.
    CHECK(comparison.confidence == Confidence::CloseCall);
    CHECK_FALSE(comparison.recommends());
    CHECK(comparison.duels[0].basis == Basis::Results);
}

TEST_CASE("a pattern ahead only for having had more practice is not recommended") {
    const std::vector<ClickStat> old = after(hold(200));
    const std::vector<ClickStat> fresh = after(tap(300));
    // The new pattern passes six times in ten over its fifty attempts.
    const ClickPattern newer = patternOf(fresh, times("PPPDD", 10));
    // The old one passes nine times in ten by now. The cases differ in its
    // first fifty attempts: three passes in ten, six as the new one has
    // now, or nine.
    const std::string lately = times("PPPPPPPPPD", 15);
    const ClickPattern learned = patternOf(old, times("PDDPDDPDDD", 5) + lately);
    const ClickPattern level = patternOf(old, times("PPPDD", 10) + lately);
    const ClickPattern always = patternOf(old, times("PPPPPPPPPD", 5) + lately);

    const Comparison unfair = compared(sectionOf({learned, newer}));
    const Duel& duel = unfair.duels[0];
    CHECK(duel.leader.which == Which{true, 0});
    CHECK(duel.leader.practice == 200);
    CHECK(duel.other.practice == 50);
    CHECK(duel.split);
    CHECK(duel.confidence == Confidence::TooEarly);
    CHECK_FALSE(unfair.recommends());
    // The new pattern needs the practice, and the old one needs none.
    CHECK(duel.otherAttempts == 50);
    CHECK(duel.leaderAttempts == 0);

    // No better than the new one after as little practice: what it leads by
    // now may be the practice all the same.
    const Comparison even = compared(sectionOf({level, newer}));
    CHECK(even.duels[0].split);
    CHECK(even.confidence == Confidence::TooEarly);

    const Comparison fair = compared(sectionOf({always, newer}));
    CHECK_FALSE(fair.duels[0].split);
    CHECK(fair.confidence == Confidence::Confident);
    CHECK(fair.leading == Which{true, 0});
}

TEST_CASE("a less practised pattern that already passes more often is recommended") {
    const ClickPattern fresh = patternOf(after(tap(300)), times("PPPPPPPPPD", 5));
    // The old pattern passes six times in ten by now. The two cases differ
    // in its first fifty attempts: three passes in ten, or nearly all.
    const auto old = [](const std::string& first) {
        return patternOf(after(hold(200)), first + times("PPPDD", 30));
    };

    const Comparison comparison = compared(sectionOf({old(times("PDDPDDPDDD", 5)), fresh}));
    CHECK(comparison.leading == Which{true, 1});
    CHECK(comparison.confidence == Confidence::Confident);
    CHECK(comparison.duels[0].concession == Concession::LessPractice);

    // How well the old pattern once did takes nothing from the new one,
    // which is ahead of it now with less practice.
    const Comparison declined = compared(sectionOf({old(times("P", 50)), fresh}));
    CHECK(declined.leading == Which{true, 1});
    CHECK(declined.confidence == Confidence::Confident);
    CHECK_FALSE(declined.duels[0].split);
}

TEST_CASE("a cue tag moves the spread assumed for a click, and hardly one that is measured") {
    const auto hitOf = [](int samples, CueSense sense) {
        const ClickPattern pattern = patternOf({marked(made(press(), 100, 5, 4.8, samples))});
        const std::vector<CueTag> tags = {{press(), 99, 101, sense}};
        Evidence evidence;
        if (sense != CueSense::Unset) evidence.tags = tags;
        return rate(pattern, 0, evidence, {}).clicks[0].hit;
    };

    // Nothing measured: the tag is all the lab has to go by.
    CHECK(hitOf(0, CueSense::Audio) > hitOf(0, CueSense::Visual));
    CHECK(hitOf(0, CueSense::Visual) > hitOf(0, CueSense::Unset));
    CHECK(hitOf(0, CueSense::Unset) > hitOf(0, CueSense::None));

    // Forty samples: the measured spread is what counts.
    const double unmeasured = hitOf(0, CueSense::Audio) - hitOf(0, CueSense::Unset);
    const double measured = hitOf(40, CueSense::Audio) - hitOf(40, CueSense::Unset);
    CHECK(measured > 0);
    CHECK(measured < unmeasured / 4);
}

TEST_CASE("a click is rated by its room only where a death marks an end of it") {
    const ClickStat click = made(press(), 100, 1, 3, 40);
    const auto hitOf = [](const ClickStat& rated) { return rate(patternOf({rated}), 0, {}, {}).clicks[0]; };

    ClickStat early = click;
    early.deaths.early = 2;
    const ClickRating unmarked = hitOf(click);
    const ClickRating oneEnd = hitOf(early);
    const ClickRating bothEnds = hitOf(marked(click));

    // No death ever came of clicking outside the range: it shows where the
    // player clicks, and not where the room ends.
    CHECK(unmarked.room == Room::Unmarked);
    CHECK(unmarked.hit > 0.99);
    CHECK(oneEnd.room == Room::Deaths);
    CHECK(bothEnds.room == Room::Deaths);
    // Two units of room, counting the step the range ends in.
    CHECK(bothEnds.roomX == doctest::Approx(2));
    CHECK(1 - bothEnds.hit == doctest::Approx(2 * (1 - oneEnd.hit)));
    CHECK(bothEnds.hit < 0.5);
}

TEST_CASE("a range of no width at a speed that is not known is no room to rate") {
    // At a known speed the range holds the step it lies in. Without one
    // there is no step to add.
    const ClickStat known = marked(made(press(), 100, 0, 0, 40));
    ClickStat unknown = known;
    unknown.speed = 0;
    const auto rated = [](const ClickStat& click) { return rate(patternOf({click}), 0, {}, {}).clicks[0]; };

    CHECK(rated(known).room == Room::Deaths);
    CHECK(rated(known).roomX == doctest::Approx(1));
    CHECK(rated(unknown).room == Room::Unmarked);
    CHECK(rated(unknown).hit < 1);
}

TEST_CASE("a click the player has few samples of is not taken for an easy one") {
    const auto hitOf = [](int samples) {
        return rate(patternOf({made(press(), 100, 1, 0, samples)}), 0, {}, {}).clicks[0].hit;
    };

    CHECK(hitOf(1) < hitOf(10));
    CHECK(hitOf(10) < hitOf(400));
    CHECK(hitOf(1) < 0.98);
}

TEST_CASE("a click that always lands in the same step is not taken for a certain one") {
    // Positions are known to a step, and the room is one step wide.
    const ClickRating rating = rate(patternOf({marked(made(press(), 100, 0, 0, 400))}), 0, {}, {}).clicks[0];

    CHECK(rating.roomX == doctest::Approx(1));
    CHECK(rating.spreadX > 0.25);
    CHECK(rating.hit < 0.95);
}

TEST_CASE("deaths after a click in its range count against it, whatever marks its room") {
    // Fifty runs made the click where it survives. The two cases differ in
    // how many of them died before the next click: none, or forty.
    const ClickStat clean = made(press(), 100, 20, 1, 50);
    ClickStat deadly = clean;
    deadly.deaths.inRange = 40;
    const auto hitOf = [](const ClickStat& click) { return rate(patternOf({click}), 0, {}, {}).clicks[0].hit; };

    CHECK(hitOf(clean) > 0.99);
    CHECK(hitOf(deadly) < 0.3);
    // A death at an end of the range explains none of the forty.
    CHECK(hitOf(marked(clean)) > 0.99);
    CHECK(hitOf(marked(deadly)) < 0.3);
}

TEST_CASE("a pattern whose links are missing is rated click by click") {
    ClickPattern pattern = patternOf({easy(press(), 100), easy(release(), 130)});
    pattern.links.clear();

    const Side side = rate(pattern, 0, {}, {});

    REQUIRE(side.clicks.size() == 2);
    CHECK_FALSE(side.clicks[1].chained);
}

TEST_CASE("a lab sweep's window is a click's room") {
    const ClickPattern pattern = patternOf({marked(made(press(), 100, 1, 2, 40))});
    // The sweep found the run passing with the click anywhere over nine
    // steps, where the player's own passes cover two.
    const std::vector<LabTiming> timings = {{press(), 100, 102, 98, 106, 1, 0}};
    Evidence evidence;
    evidence.timings = timings;

    const Side swept = rate(pattern, 0, evidence, {});
    const Side unswept = rate(pattern, 0, {}, {});

    CHECK(swept.clicks[0].room == Room::Sweep);
    CHECK(swept.clicks[0].roomX == doctest::Approx(9));
    CHECK_FALSE(swept.clicks[0].awaitsSweep);
    CHECK(unswept.clicks[0].roomX == doctest::Approx(2));
    CHECK(unswept.clicks[0].awaitsSweep);
    CHECK(swept.estimate > unswept.estimate);
}

TEST_CASE("a chained click is rated by its distance from the click before it") {
    const auto pattern = [](bool dependent, int offGapDeaths = 6) {
        // Each click alone has room to spare. The release has to come 29 to
        // 31 units after the press, and the player keeps that distance more
        // steadily than either click's place.
        ClickPattern result = patternOf({
            marked(made(press(), 100, 11, 1.5, 40)),
            marked(made(release(), 130, 11, 1.5, 40)),
        });
        result.links[0].lowGap = 29;
        result.links[0].highGap = 31;
        result.links[0].spreadGap = 0.5;
        result.links[0].gapSamples = 30;
        // Six deaths with both clicks in range.
        result.clicks[1].deaths.inRange = 6;
        result.links[0].inRangeDeaths = 6;
        result.links[0].offGapDeaths = offGapDeaths;
        result.links[0].dependent = dependent;
        return result;
    };

    const Side chained = rate(pattern(true), 0, {}, {});
    const Side apart = rate(pattern(false), 0, {}, {});

    CHECK(chained.clicks[1].chained);
    CHECK(chained.clicks[1].roomX == doctest::Approx(3));
    CHECK(chained.clicks[1].samples == 30);
    CHECK(apart.clicks[1].roomX == doctest::Approx(12));
    CHECK(chained.clicks[0].hit == doctest::Approx(apart.clicks[0].hit));
    // The chained release is as hard as a click that has three units of
    // room of its own, marked at both ends, and that spread over them.
    const ClickStat alone = marked(made(release(), 130, 2, 0.5, 30));
    CHECK(chained.clicks[1].hit == doctest::Approx(rate(patternOf({alone}), 0, {}, {}).clicks[0].hit));
    // A distance no pass has explains the deaths. Where the distance was
    // one that passes have, nothing does, and they count besides.
    CHECK(rate(pattern(true, 0), 0, {}, {}).clicks[1].hit < chained.clicks[1].hit);
    // A sweep can measure the chained click's room, and not the room of the
    // click that leads the chain.
    CHECK(chained.clicks[1].awaitsSweep);
    CHECK_FALSE(chained.clicks[0].awaitsSweep);
    CHECK(apart.clicks[0].awaitsSweep);

    // A sweep moves one click with the other standing still: for the click
    // that leads the chain that is the same distance again, and for the
    // chained one it is the distance's room.
    const std::vector<LabTiming> timings = {{press(), 100, 100, 99, 100, 2, 0}, {release(), 130, 130, 128, 133, 2, 0}};
    Evidence evidence;
    evidence.timings = timings;
    const Side swept = rate(pattern(true), 0, evidence, {});
    CHECK(swept.clicks[0].room == Room::Deaths);
    CHECK(swept.clicks[0].roomX == doctest::Approx(chained.clicks[0].roomX));
    CHECK(swept.clicks[1].room == Room::Sweep);
    CHECK(swept.clicks[1].roomX == doctest::Approx(6));
    CHECK_FALSE(swept.clicks[1].awaitsSweep);
    CHECK(rate(pattern(false), 0, evidence, {}).clicks[0].room == Room::Sweep);
}

TEST_CASE("the clicks two patterns have in common do not enter their comparison") {
    const auto section = [](const ClickStat& common) {
        return sectionOf({
            patternOf({common, easy(release(), 130), narrowAndTight(200), easy(release(), 230)}),
            patternOf({common, easy(release(), 130), roomyAndLoose(300)}),
        });
    };

    const Duel easyStart = compared(section(easy(press(), 100))).duels[0];
    const Duel hardStart = compared(section(marked(made(press(), 100, 1, 4, 40)))).duels[0];

    REQUIRE(easyStart.other.clicks.size() == 1);
    CHECK(easyStart.other.clicks[0].click == 2);
    CHECK(easyStart.other.totalClicks == 3);
    CHECK(hardStart.leader.estimate == doctest::Approx(easyStart.leader.estimate));
    CHECK(hardStart.other.estimate == doctest::Approx(easyStart.other.estimate));
}

TEST_CASE("the player's own spread at a similar tempo stands in for the assumed one") {
    // A level whose slow clicks the player spreads over six units and whose
    // fast ones over two.
    std::vector<ClickStat> clicks;
    for (int i = 0; i < 4; ++i) clicks.push_back(made(press(), 1000 + 480.0 * i, 20, 6, 40));
    for (int i = 1; i <= 4; ++i) clicks.push_back(made(press(), 2440 + 24.0 * i, 20, 2, 40));
    ClickAnalysis level;
    level.sections.push_back(sectionOf({patternOf(clicks)}));
    const std::vector<Habit> habits = habitsOf(level, {});
    REQUIRE(habits.size() == 8);

    // A new click, a tenth of a second or two seconds after the one before.
    const auto spreadOf = [&](double gap, std::span<const Habit> known) {
        Evidence evidence;
        evidence.habits = known;
        const ClickPattern pattern = patternOf({easy(press(), 100), marked(made(release(), 100 + gap, 5, 0, 0))});
        return rate(pattern, 1, evidence, {}).clicks[0].spreadX;
    };

    CHECK(spreadOf(24, habits) == doctest::Approx(2));
    CHECK(spreadOf(480, habits) == doctest::Approx(6));
    // Two clicks are too few to speak for the player: 20 ms is assumed.
    CHECK(spreadOf(24, std::span(habits).first(2)) == doctest::Approx(4.8));
}

TEST_CASE("a pattern's passes say nothing of its pass rate while no death is read against it") {
    const ClickPattern known = patternOf(after({marked(made(press(), 200, 3, 3, 40))}), times("PD", 25));
    // Passed with twice. Engram reads every death against the known pattern.
    ClickPattern tried = patternOf(after({made(press(), 300, 0, 0, 2), made(release(), 330, 0, 0, 2)}), "PP");

    const Comparison comparison = compared(sectionOf({known}, {tried}));

    REQUIRE(comparison.duels.size() == 1);
    const Duel& duel = comparison.duels[0];
    const Side& fresh = duel.of({false, 0});
    CHECK(fresh.passes == 2);
    CHECK(fresh.attempts == 0);
    CHECK(comparison.confidence == Confidence::TooEarly);
    // What would settle it: playing it, or sweeping its click.
    const bool freshLeads = &fresh == &duel.leader;
    CHECK((freshLeads ? duel.leaderAttempts : duel.otherAttempts) > 0);
    CHECK((freshLeads ? duel.sweepLeader : duel.sweepOther));

    // A sweep that finds each of its clicks a tenth of a second of room is
    // measurement, and enough to lean on. It is never more than that.
    const std::vector<LabTiming> timings = {
        {press(), 300, 300, 288, 311, 1, 0},
        {release(), 330, 330, 318, 341, 1, 0},
    };
    Evidence evidence;
    evidence.timings = timings;
    const Comparison swept = compared(sectionOf({known}, {tried}), evidence);
    CHECK(swept.leading == Which{false, 0});
    CHECK(swept.confidence == Confidence::Leaning);
    CHECK(swept.duels[0].basis == Basis::Estimate);
    CHECK(swept.duels[0].reason == Reason::Timing);

    // With one of the two clicks swept, the other is still a guess.
    evidence.timings = std::span(timings).first(1);
    CHECK(compared(sectionOf({known}, {tried}), evidence).confidence == Confidence::TooEarly);
}

TEST_CASE("a measured estimate does not lead a pattern that nothing is measured of") {
    // A pattern the player passes nine times in ten, with every click
    // measured, against one passed twice: the same start without the tap,
    // or with a click that has two samples.
    const ClickPattern known = patternOf(after(tap(200)), times("PPPPPPPPPD", 5));
    const ClickPattern shorter = patternOf(after({}), "PP");
    const ClickPattern unknown = patternOf(after({made(press(), 300, 0, 0, 2)}), "PP");

    for (const ClickPattern& tried : {shorter, unknown}) {
        const Comparison comparison = compared(sectionOf({known}, {tried}));

        CHECK(comparison.confidence == Confidence::TooEarly);
        CHECK_FALSE(comparison.recommends());
    }
}

TEST_CASE("a pattern with no click of its own is judged by its pass rate") {
    // The second pattern is the first without its last tap, which is hard
    // to time. Nothing rates what leaving the tap out asks for.
    const std::vector<ClickStat> longer = after({marked(made(press(), 200, 3, 3, 40)), easy(release(), 230)});
    const std::vector<ClickStat> shorter = after({});

    const Comparison thin = compared(sectionOf({patternOf(longer, "PPDPP"), patternOf(shorter, "PPPPP")}));
    CHECK(thin.confidence == Confidence::TooEarly);

    const Comparison enough = compared(sectionOf({
        patternOf(longer, times("PD", 25)),
        patternOf(shorter, times("PPPPPPPPPD", 5)),
    }));
    CHECK(enough.leading == Which{true, 1});
    CHECK(enough.confidence == Confidence::Confident);
    CHECK(enough.duels[0].basis == Basis::Results);
    CHECK(enough.duels[0].reason == Reason::PassRate);
}

TEST_CASE("a death counts against a pattern in the comparisons it tells the pattern apart in") {
    const auto section = [](std::uint32_t sharedWith) {
        ClickPattern main = patternOf(after(hold(200)), times("P", 40));
        for (int i = 0; i < 10; ++i) main.outcomes.push_back({false, sharedWith});
        main.deaths = 10;
        return sectionOf(
            {main, patternOf(after(tapThenHold(300)), times("PPPDD", 10)), patternOf(after(tap(200)), "PPP")},
            // A pattern with too few passes has its place after the three.
            {patternOf(after({}), "PP")}
        );
    };
    // The main pattern's side of its comparison with another pattern.
    const auto against = [](const Comparison& comparison, const Which& other) {
        REQUIRE(comparison.leading == Which{true, 0});
        for (const Duel& duel : comparison.duels) {
            if (duel.against(comparison.leading).which == other) return duel.of(comparison.leading);
        }
        FAIL("the pattern is not compared");
        return Side{};
    };

    // Ten deaths among the clicks the main pattern has in common with the
    // third one. They are the main pattern's against the others.
    const Comparison third = compared(section(0b0100));
    CHECK(against(third, {true, 1}).attempts == 50);
    CHECK(against(third, {true, 1}).passed == 40);
    CHECK(against(third, {true, 2}).attempts == 40);
    CHECK(against(third, {false, 0}).attempts == 50);

    // The same deaths among the clicks it has in common with the second.
    const Comparison second = compared(section(0b0010));
    CHECK(against(second, {true, 1}).attempts == 40);
    CHECK(against(second, {true, 2}).attempts == 50);

    // And among those it has in common with the pattern passed twice.
    const Comparison fourth = compared(section(0b1000));
    CHECK(against(fourth, {true, 1}).attempts == 50);
    CHECK(against(fourth, {false, 0}).attempts == 40);
}

TEST_CASE("the leading pattern is judged against the patterns there is enough to judge") {
    const SectionClicks section = sectionOf({
        patternOf(after(hold(200)), times("PPPPPPPPPD", 5)),
        patternOf(after(tap(300)), "PPPPP"),
        patternOf(after(tapThenHold(400)), times("PPPDD", 10)),
    });

    const Comparison comparison = compared(section);

    CHECK(comparison.leading == Which{true, 0});
    REQUIRE(comparison.duels.size() == 2);
    // The pattern with fifty attempts decides. Five attempts are too few to
    // judge, and do not take the recommendation away.
    CHECK(comparison.duels[0].against(comparison.leading).which == Which{true, 2});
    CHECK(comparison.duels[0].confidence == Confidence::Confident);
    CHECK(comparison.duels[1].against(comparison.leading).which == Which{true, 1});
    CHECK(comparison.duels[1].confidence == Confidence::TooEarly);
    CHECK(comparison.confidence == Confidence::Confident);
}

TEST_CASE("patterns that each lose to another leave nothing to recommend") {
    // Three patterns, and deaths that do not tell every pair apart: the
    // first passes more often than the second, the second than the third,
    // and the third than the first.
    const auto runs = [](std::string_view word, std::uint32_t deathsSharedWith) {
        std::vector<PatternOutcome> outcomes;
        for (const char run : word) outcomes.push_back({run == 'P', run == 'P' ? 0 : deathsSharedWith});
        return outcomes;
    };
    const auto joined = [](std::vector<PatternOutcome> first, const std::vector<PatternOutcome>& then) {
        first.insert(first.end(), then.begin(), then.end());
        return first;
    };
    ClickPattern first = patternOf(after(hold(200)));
    // Forty deaths that the second pattern explains as well, then nine
    // passes in ten.
    first.outcomes = joined(runs(times("D", 40), 0b010), runs(times("PPPPPPPPPD", 5), 0));
    ClickPattern second = patternOf(after(tap(300)));
    // Thirty passes, and twenty deaths that the third explains as well.
    second.outcomes = joined(runs(times("P", 30), 0), runs(times("D", 20), 0b100));
    ClickPattern third = patternOf(after(tapThenHold(400)));
    // Twenty passes, and thirty deaths that the first explains as well.
    third.outcomes = joined(runs(times("P", 20), 0), runs(times("D", 30), 0b001));

    const Comparison comparison = compared(sectionOf({first, second, third}));

    REQUIRE(comparison.duels.size() == 2);
    for (const Duel& duel : comparison.duels) CHECK(duel.confidence >= Confidence::Leaning);
    CHECK(comparison.confidence == Confidence::TooEarly);
    CHECK_FALSE(comparison.recommends());
}

TEST_CASE("pass rates have to lead at matched practice too before the lab is confident") {
    // The harder pattern by the estimate has thirty attempts and passes
    // six in ten. The other has two hundred and hardly dies by now. The
    // two cases differ in its first thirty: two passes in three, or all.
    const ClickPattern hard = patternOf(
        after({marked(made(press(), 300, 0, 3, 40)), easy(release(), 330)}), times("PPPDD", 6)
    );
    const auto practised = [](const std::string& first) {
        return patternOf(after(hold(200)), first + times("P", 170));
    };

    const Duel unproven = compared(sectionOf({practised(times("PPD", 10)), hard})).duels[0];
    CHECK(unproven.leader.which == Which{true, 0});
    // The estimate carries it past the pass rates, which is a leaning.
    CHECK(unproven.confidence == Confidence::Leaning);
    CHECK(unproven.basis == Basis::Estimate);

    const Duel proven = compared(sectionOf({practised(times("P", 30)), hard})).duels[0];
    CHECK(proven.confidence == Confidence::Confident);
    CHECK(proven.basis == Basis::Results);
}

TEST_CASE("the strain of a part is that of its own presses, finger by finger") {
    // Presses a twelfth of a second apart for most of a second.
    const auto spam = [](const ClickKind& odd) {
        std::vector<ClickStat> clicks;
        for (int i = 0; i < 10; ++i) clicks.push_back(easy(i % 2 == 1 ? odd : press(), 1000 + 20 * i));
        return clicks;
    };
    const Side oneFinger = rate(patternOf(spam(press())), 0, {}, {});
    CHECK(oneFinger.sustainedCps == 10);
    CHECK(oneFinger.strain < 1);

    // Every other press is the second player's: each finger goes half as
    // fast.
    const Side twoFingers = rate(patternOf(spam({true, 1, 2})), 0, {}, {});
    CHECK(twoFingers.sustainedCps == 5);
    CHECK(twoFingers.peakCps == doctest::Approx(6));
    CHECK(twoFingers.strain == 1);

    // The same presses and one more, five seconds on, which is all of the
    // part that is rated.
    std::vector<ClickStat> clicks = spam(press());
    clicks.push_back(easy(press(), 2400));
    const Side later = rate(patternOf(clicks), 10, {}, {});
    CHECK(later.sustainedCps == 1);
    CHECK(later.strain == 1);
}

TEST_CASE("two presses close together strain as a burst, however few presses the second holds") {
    // Three presses in most of a second. The two cases differ in where the
    // middle one is: half way, or a sixteenth of a second after the first.
    const auto presses = [](double middle) {
        return patternOf({easy(press(), 1000), easy(press(), middle), easy(press(), 1200)});
    };

    const Side even = rate(presses(1100), 0, {}, {});
    const Side burst = rate(presses(1015), 0, {}, {});

    CHECK(even.sustainedCps == burst.sustainedCps);
    CHECK(even.strain == 1);
    CHECK(burst.peakCps == doctest::Approx(16));
    CHECK(burst.strain < 1);
}

TEST_CASE("a section with one pattern, or without click statistics, has nothing to compare") {
    const ClickPattern pattern = patternOf(after(hold(200)), times("P", 20));
    CHECK_FALSE(compare(sectionOf({pattern}), {}, {}).has_value());

    SectionClicks unready = sectionOf({pattern, patternOf(after(tap(300)), times("P", 20))});
    CHECK(compare(unready, {}, {}).has_value());
    unready.state = ClickState::NoPattern;
    CHECK_FALSE(compare(unready, {}, {}).has_value());
}
