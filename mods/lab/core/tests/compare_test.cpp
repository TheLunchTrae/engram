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
// from every other. A click is sampled once a run at most, so a pattern
// with runs has clicks of no more samples than that. Without runs, the
// clicks stand alone: what is rated is the estimate.
ClickPattern patternOf(std::vector<ClickStat> clicks, std::string_view runs = "") {
    ClickPattern pattern;
    pattern.links.resize(clicks.empty() ? 0 : clicks.size() - 1);
    pattern.clicks = std::move(clicks);
    for (const char run : runs) {
        pattern.outcomes.push_back({run == 'P', 0});
        ++(run == 'P' ? pattern.passes : pattern.deaths);
    }
    if (!runs.empty()) {
        for (ClickStat& click : pattern.clicks) click.samples = std::min(click.samples, static_cast<int>(runs.size()));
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
// of them have the same inputs in the same order.
SectionClicks sectionOf(std::vector<ClickPattern> patterns, std::vector<ClickPattern> others = {}) {
    SectionClicks section;
    section.state = ClickState::Ready;
    section.patterns = std::move(patterns);
    section.otherPatterns = std::move(others);
    // Engram has the most used pattern first.
    for (std::size_t i = 1; i < section.patterns.size(); ++i) {
        REQUIRE(section.patterns[i - 1].passes >= section.patterns[i].passes);
    }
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
    // Six clicks more are too little to lean on by themselves.
    CHECK(duel.confidence == Confidence::TooEarly);

    // Sixty more are enough.
    const Duel far = compared(sectionOf({patternOf(after(taps(2000, 31))), few})).duels[0];
    CHECK(far.leader.which == Which{true, 1});
    CHECK(far.confidence == Confidence::Leaning);
    CHECK(far.basis == Basis::Estimate);
    CHECK(far.reason == Reason::Clicks);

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
    CHECK(duel.confidence == Confidence::Leaning);
    CHECK(duel.reason == Reason::Strain);
    CHECK(duel.concession == Concession::LessRoom);

    // With the strain penalty off, the room decides, and for the fast one.
    Weights noStrain;
    noStrain.strainScale = 0;
    const Duel roomOnly = compared(section, {}, noStrain).duels[0];
    CHECK(roomOnly.leader.which == Which{true, 0});
    CHECK(roomOnly.leader.strain == 1);

    // A player comfortable at that rate is not penalized for it either.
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
        patternOf(roomy, times("PPPPPPPPPD", 5)),
        patternOf(narrow, times("PD", 25)),
    }));

    const Duel& duel = comparison.duels[0];
    CHECK(comparison.leading == Which{true, 0});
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
    CHECK(compared(sectionOf({patternOf(roomy), patternOf(narrow)})).leading == Which{true, 1});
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

    // Over fifteen attempts each they show, and are not yet settled.
    const Comparison some = compared(sectionOf({
        patternOf(one, times("PPPPP", 3)),
        patternOf(other, times("PDPDP", 3)),
    }));
    CHECK(some.leading == Which{true, 0});
    CHECK(some.confidence == Confidence::Leaning);
    CHECK(some.duels[0].basis == Basis::Results);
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

    // The same pass rates over twenty attempts each can still part.
    const Comparison sooner = compared(sectionOf({
        patternOf(after(hold(200)), times("PPPPPPPDDD", 2)),
        patternOf(after(tap(300)), times("PPPPPPPDDD", 2)),
    }));
    CHECK(sooner.confidence == Confidence::TooEarly);
}

TEST_CASE("from enough attempts on both patterns, the estimate has no say") {
    // The estimate is clearly for the pattern that is held. The player
    // passes each four times in five. The two cases differ in how many
    // attempts that is of: ten, or thirty.
    const std::vector<ClickStat> held = after(hold(200));
    const std::vector<ClickStat> tapped = after({marked(made(press(), 300, 2, 4, 40)), easy(release(), 330)});
    const auto section = [&](int rounds) {
        return sectionOf({patternOf(held, times("PPPPD", rounds)), patternOf(tapped, times("PPPPD", rounds))});
    };

    const Duel sooner = compared(section(2)).duels[0];
    const Duel settled = compared(section(6)).duels[0];

    CHECK(sooner.leader.which == Which{true, 0});
    CHECK(sooner.chance > settled.chance);
    CHECK(settled.confidence == Confidence::CloseCall);
    CHECK(settled.leader.expected == doctest::Approx(settled.other.expected));
}

TEST_CASE("an estimate that has all but lost its say carries no lean") {
    // The estimate is clearly for the pattern that is held, which also
    // passes a little more often: six times in ten against five. The two
    // cases differ in how many attempts that is of: twenty, or twenty-six.
    const std::vector<ClickStat> held = after(hold(200));
    const std::vector<ClickStat> tapped = after({marked(made(press(), 300, 2, 4, 40)), easy(release(), 330)});

    const Duel sooner =
        compared(sectionOf({patternOf(held, times("PPPDD", 4)), patternOf(tapped, times("PD", 10))})).duels[0];
    CHECK(sooner.confidence == Confidence::Leaning);
    CHECK(sooner.basis == Basis::Estimate);
    CHECK(sooner.reason == Reason::Timing);

    // The pass rates do not lean by themselves, and what is left of the
    // estimates does not either, though the two together would.
    const Duel later =
        compared(sectionOf({patternOf(held, times("PPPDD", 5) + "P"), patternOf(tapped, times("PD", 13))})).duels[0];
    CHECK(later.leader.which == Which{true, 0});
    CHECK(later.chance >= Weights{}.leaning);
    CHECK(later.confidence == Confidence::TooEarly);
}

TEST_CASE("a lead that neither the pass rates nor the estimates carry by themselves is no lean") {
    // One pattern passes every other time over fifty attempts, the other
    // six times in its ten. An estimate moves the pattern with ten attempts
    // further than the one with fifty. The two cases differ in the first
    // pattern's own click: as easy as the other's, or hard.
    const auto section = [&](const ClickStat& own) {
        return sectionOf({patternOf(after({own}), times("PD", 25)), patternOf(after(tap(300)), "PPDPPDPDPD")});
    };

    // Both estimates say that nearly every attempt passes.
    const Duel alike = compared(section(easy(press(), 200))).duels[0];
    CHECK(alike.leader.which == Which{true, 1});
    CHECK(alike.chance >= Weights{}.leaning);
    CHECK(alike.confidence == Confidence::TooEarly);
    CHECK(alike.split == Split::None);

    // With the estimate against the first pattern, the estimates lean by
    // themselves.
    const Duel apart = compared(section(marked(made(press(), 200, 2, 4, 40)))).duels[0];
    CHECK(apart.leader.which == Which{true, 1});
    CHECK(apart.confidence == Confidence::Leaning);
    CHECK(apart.basis == Basis::Estimate);
}

TEST_CASE("an estimate does not lead against pass rates that say otherwise") {
    // The estimate is for the pattern that is held, which passes three
    // times in five. The other is tried nine times. The cases differ in how
    // those went: nine passes or eight, or four.
    const std::vector<ClickStat> held = after(hold(200));
    const std::vector<ClickStat> tapped = after({marked(made(press(), 300, 2, 4, 40)), easy(release(), 330)});
    const ClickPattern known = patternOf(held, times("PPPDD", 10));

    for (const char* runs : {"PPPPPPPPP", "PPPPPPPPD"}) {
        const Duel refuted = compared(sectionOf({known, patternOf(tapped, runs)})).duels[0];
        CHECK(refuted.leader.which == Which{true, 1});
        CHECK(refuted.confidence == Confidence::TooEarly);
    }

    const Duel borne = compared(sectionOf({known, patternOf(tapped, "PDPDPDPDD")})).duels[0];
    CHECK(borne.leader.which == Which{true, 0});
    CHECK(borne.confidence == Confidence::Leaning);
    CHECK(borne.basis == Basis::Estimate);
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
    CHECK(duel.split == Split::AheadByPractice);
    CHECK(duel.confidence == Confidence::TooEarly);
    CHECK_FALSE(unfair.recommends());
    // The new pattern needs the practice, and the old one needs none.
    CHECK(duel.otherAttempts == 50);
    CHECK(duel.leaderAttempts == 0);

    // No better than the new one after as little practice: what it leads by
    // now may be the practice all the same.
    const Comparison even = compared(sectionOf({level, newer}));
    CHECK(even.duels[0].split == Split::AheadByPractice);
    CHECK(even.confidence == Confidence::TooEarly);

    const Comparison fair = compared(sectionOf({always, newer}));
    CHECK(fair.duels[0].split == Split::None);
    CHECK(fair.confidence == Confidence::Confident);
    CHECK(fair.leading == Which{true, 0});
}

TEST_CASE("a newer pattern that is even already, with far less practice, is not a close call") {
    // The old pattern passed three times in ten at first and passes seven
    // in ten by now. The newer one has fifty attempts. The cases differ in
    // which of the two passes one time more of its last fifty.
    const std::vector<ClickStat> old = after(hold(200));
    const std::vector<ClickStat> fresh = after(tap(300));
    const ClickPattern learned = patternOf(old, times("PDDPDDPDDD", 15) + times("PPPPPPPDDD", 5));
    const std::string seven = times("PPPPPPPDDD", 5);

    for (const std::string& runs : {seven, "D" + seven.substr(1), "PPPPPPPP" + seven.substr(8)}) {
        const Duel duel = compared(sectionOf({learned, patternOf(fresh, runs)})).duels[0];

        CHECK(duel.split == Split::CatchingUp);
        CHECK(duel.confidence == Confidence::TooEarly);
        // The newer pattern needs the attempts, whichever leads by a hair.
        const bool newerLeads = duel.leader.which == Which{true, 1};
        CHECK((newerLeads ? duel.leaderAttempts : duel.otherAttempts) > 0);
        CHECK((newerLeads ? duel.otherAttempts : duel.leaderAttempts) == 0);
    }

    // Against an old pattern that passed as often at first, the same pass
    // rates are a close call.
    const ClickPattern steady = patternOf(old, times("PPPPPPPDDD", 20));
    const Duel close = compared(sectionOf({steady, patternOf(fresh, seven)})).duels[0];
    CHECK(close.split == Split::None);
    CHECK(close.confidence == Confidence::CloseCall);
}

TEST_CASE("practice explains nothing of a pattern with too few attempts to say anything") {
    // The old pattern passed three times in its first ten attempts and
    // passes four times in five by now. The newer one passes three times in
    // four. The two cases differ in its attempts: nine, or ten.
    const ClickPattern learned = patternOf(after(hold(200)), "DDPDDDPDDP" + times("PPPPD", 30));
    const auto duel = [&](std::string_view runs) {
        return compared(sectionOf({learned, patternOf(after(tap(300)), runs)})).duels[0];
    };

    const Duel thin = duel("PPPDPPPDP");
    CHECK(thin.leader.which == Which{true, 0});
    CHECK(thin.split == Split::None);
    CHECK(thin.confidence == Confidence::TooEarly);
    CHECK(duel("PPPDPPPDPP").split == Split::CatchingUp);

    // The same where the newer pattern leads by a hair: eight passes in
    // nine attempts, or nine in ten.
    const Duel ahead = duel("PPPPPPPPD");
    CHECK(ahead.leader.which == Which{true, 1});
    CHECK(ahead.split == Split::None);
    CHECK(duel("PPPPPPPPDP").split == Split::CatchingUp);
}

TEST_CASE("pass rates that lead only by now carry no lean for the more practiced pattern") {
    // The estimate is for the old pattern, which passes 32 of its last 50
    // attempts. The newer one passes 14 of its 26. The two cases differ in
    // the old pattern's first 26 attempts: 17 passes, or 20.
    const std::vector<ClickStat> held = after(hold(200));
    const std::vector<ClickStat> tapped = after({marked(made(press(), 300, 2, 4, 40)), easy(release(), 330)});
    const ClickPattern newer = patternOf(tapped, times("PD", 12) + "PP");
    const std::string since = times("PPD", 20) + "DD";
    const auto duel = [&](const std::string& atFirst) {
        return compared(sectionOf({patternOf(held, atFirst + since), newer})).duels[0];
    };

    // With the estimate, the old pattern is ahead at matched practice too.
    // The pass rates alone are not, and the estimates alone do not lean.
    const Duel only = duel(times("PPD", 8) + "PD");
    CHECK(only.leader.which == Which{true, 0});
    CHECK(only.chance >= Weights{}.leaning);
    CHECK(only.confidence == Confidence::TooEarly);
    CHECK(only.split == Split::AheadByPractice);

    const Duel both = duel(times("PPPD", 6) + "PP");
    CHECK(both.confidence == Confidence::Leaning);
    CHECK(both.basis == Basis::Results);
}

TEST_CASE("a comparison that practice leaves open needs attempts on a more practiced pattern that is not settled") {
    // The newer pattern is even already with the older one. The two cases
    // differ in the older one's attempts: fifteen, or fifty.
    const ClickPattern fresh = patternOf(after(tap(300)), "PDPDPDPDPD");
    const auto duel = [&](std::string_view olderRuns) {
        return compared(sectionOf({patternOf(after(hold(200)), olderRuns), fresh})).duels[0];
    };
    const auto olderAttempts = [](const Duel& duel) {
        return duel.leader.which == Which{true, 0} ? duel.leaderAttempts : duel.otherAttempts;
    };

    const Duel unsettled = duel("DDDDDDDDDDPPPPP");
    CHECK(unsettled.split == Split::CatchingUp);
    CHECK(olderAttempts(unsettled) > 0);

    const Duel settled = duel("DDDDDDDDDD" + times("PD", 20));
    CHECK(settled.split == Split::CatchingUp);
    CHECK(olderAttempts(settled) == 0);
}

TEST_CASE("practice explains nothing where the pass rates are clear at both readings") {
    // Twelve attempts on the newer pattern and a hundred on the old one,
    // with an estimate that holds the verdict back: it is for the pattern
    // that passes less often.
    const auto own = [](bool hard, double x) { return hard ? marked(made(press(), x, 0, 8, 40)) : easy(press(), x); };
    const auto section = [&](bool oldIsHard, std::string_view oldAtFirst, std::string_view oldNow,
                             std::string_view fresh) {
        std::vector<ClickStat> old = after({own(oldIsHard, 200)});
        std::vector<ClickStat> tapped = after({own(!oldIsHard, 300), easy(release(), 330)});
        const std::string runs = std::string(oldAtFirst) + times("PD", 19) + times(oldNow, 5);
        return sectionOf({patternOf(old, runs), patternOf(tapped, fresh)});
    };

    // The old pattern passes more often now, and did in its first twelve.
    const Duel older = compared(section(true, "PPPPPPPPPDDD", "PPPPPPPDDD", "PDPDPDPDDPDD")).duels[0];
    CHECK(older.leader.which == Which{true, 0});
    CHECK(older.confidence == Confidence::TooEarly);
    CHECK(older.split == Split::None);

    // The newer pattern passes more often than the old one does now, and
    // than it did in its first twelve.
    const Duel newer = compared(section(false, "PDDDPDDDPDDD", "PPDDD", "PPDPPDPPDPPD")).duels[0];
    CHECK(newer.leader.which == Which{true, 1});
    CHECK(newer.confidence == Confidence::TooEarly);
    CHECK(newer.split == Split::None);
}

TEST_CASE("a less practiced pattern that already passes more often is recommended") {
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
    CHECK(declined.duels[0].split == Split::None);
}

TEST_CASE("a cue tag moves the spread assumed for a click, and hardly one that is measured") {
    const auto hitOf = [](int samples, CueSense sense) {
        const ClickPattern pattern = patternOf({marked(made(press(), 100, 5, 4.8, samples))});
        const std::vector<CueTag> tags = {{press(), 0, 0, 99, 101, 99, 101, sense}};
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

TEST_CASE("a cue tag is read for its own click of a pattern") {
    // Two presses with a release between them. The tag is for the second
    // press, and the first press is one the patterns share.
    const ClickPattern pattern = patternOf({easy(press(), 100), easy(release(), 130), easy(press(), 160)});
    const std::vector<CueTag> tags = {{press(), 0, 2, 155, 165, 95, 105, CueSense::Audio}};
    Evidence evidence;
    evidence.tags = tags;

    const Side side = rate(pattern, 1, evidence, {});

    REQUIRE(side.clicks.size() == 2);
    CHECK(side.clicks[0].cue == CueSense::Unset);
    CHECK(side.clicks[1].click == 2);
    CHECK(side.clicks[1].cue == CueSense::Audio);
}

TEST_CASE("a comparison reads the cue tags of its own section, and of no other") {
    // Two ways on from the clicks a section's patterns share: a tap, or a
    // later hold. The section starts at 40%.
    SectionClicks section = sectionOf({patternOf(after(tap(200))), patternOf(after(hold(260)))});
    section.fromPct = 40;
    // The cue of the tap's press, with a tag that is for the click at its
    // place, set in a section that starts at `anchorPct`.
    const auto cueOf = [&](double anchorPct) {
        const std::vector<CueTag> tags = {{press(), anchorPct, 2, 195, 205, 95, 105, CueSense::Audio}};
        Evidence evidence;
        evidence.tags = tags;
        evidence.tolerancePct = 0.3;
        const Side tapped = compared(section, evidence).duels[0].of({true, 0});
        REQUIRE(tapped.clicks.size() == 2);
        return tapped.clicks[0].cue;
    };

    CHECK(cueOf(40) == CueSense::Audio);
    // The section's anchor has moved among its starts since.
    CHECK(cueOf(40.2) == CueSense::Audio);
    // The tag of a section that starts at another anchor.
    CHECK(cueOf(41) == CueSense::Unset);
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

    // Runs that mistimed the click were not in its range, and are no part
    // of what the forty are a share of. With one late death or with twenty,
    // fifty runs were in range.
    ClickStat once = deadly;
    once.samples = 51;
    once.deaths.late = 1;
    ClickStat often = deadly;
    often.samples = 70;
    often.deaths.late = 20;
    CHECK(hitOf(often) == doctest::Approx(hitOf(once)));
    // The same of runs that came too early.
    ClickStat early = often;
    early.deaths.late = 0;
    early.deaths.early = 20;
    CHECK(hitOf(early) == doctest::Approx(hitOf(often)));
    // Ten fewer in range, and all that were died.
    ClickStat all = often;
    all.samples = 60;
    CHECK(hitOf(all) < hitOf(often) / 2);
}

TEST_CASE("a run in which the click never came, or another came first, counts against it") {
    // Fifteen runs made the click and lived. The cases differ in the five
    // that did not make it.
    const ClickStat clean = made(press(), 100, 20, 1, 15);
    const auto hitOf = [](const ClickStat& click) { return rate(patternOf({click}), 0, {}, {}).clicks[0].hit; };
    ClickStat missed = clean;
    missed.deaths.missing = 5;
    ClickStat strayed = clean;
    strayed.deaths.extra = 5;

    CHECK(hitOf(clean) > 0.99);
    // Fifteen in twenty, with the five good samples it starts from.
    CHECK(hitOf(missed) == doctest::Approx(0.8).epsilon(0.02));
    CHECK(hitOf(strayed) == doctest::Approx(hitOf(missed)));
}

TEST_CASE("a chained click's deaths at a distance no pass has are no part of what the rest are a share of") {
    // The release has to come 20 to 40 units after the press, which the
    // player keeps to within half a unit. Ten deaths came at a distance
    // that passes have. The two cases differ in the deaths at one that no
    // pass has, and in nothing that was at a distance passes have: 10, or 40.
    const auto pattern = [](int offGapDeaths, int lateDeaths = 1) {
        ClickStat chained = marked(made(release(), 130, 20, 0.5, 40));
        chained.deaths.late = lateDeaths;
        ClickPattern result = patternOf({easy(press(), 100), chained});
        ClickLink& link = result.links[0];
        link.lowGap = 20;
        link.highGap = 40;
        link.spreadGap = 0.5;
        link.gapSamples = 27 + offGapDeaths + lateDeaths;
        link.inRangeDeaths = 10 + offGapDeaths;
        link.offGapDeaths = offGapDeaths;
        link.dependent = true;
        return result;
    };

    const ClickRating few = rate(pattern(10), 0, {}, {}).clicks[1];
    const ClickRating many = rate(pattern(40), 0, {}, {}).clicks[1];

    CHECK(few.chained);
    CHECK(few.hit < 0.8);
    CHECK(many.hit == doctest::Approx(few.hit).epsilon(0.001));
    // Neither are the runs that mistimed the click itself.
    CHECK(rate(pattern(10, 31), 0, {}, {}).clicks[1].hit == doctest::Approx(few.hit).epsilon(0.001));
}

TEST_CASE("a pattern whose links are missing is rated click by click") {
    ClickPattern pattern = patternOf({easy(press(), 100), easy(release(), 130)});
    // No storage at all, so that a read of a link would be one of nothing.
    pattern.links = std::vector<ClickLink>{};

    const Side side = rate(pattern, 0, {}, {});

    REQUIRE(side.clicks.size() == 2);
    CHECK_FALSE(side.clicks[1].chained);
}

TEST_CASE("a lab sweep's window is a click's room") {
    const ClickPattern pattern = patternOf({marked(made(press(), 100, 1, 2, 40))});
    // The sweep found the run passing with the click anywhere over nine
    // steps, where the player's own passes cover two.
    const std::vector<LabTiming> timings = {{press(), 100, 102, 98, 106, 1, 1, 0}};
    Evidence evidence;
    evidence.timings = timings;

    const Side swept = rate(pattern, 0, evidence, {});
    const Side unswept = rate(pattern, 0, {}, {});

    CHECK(swept.clicks[0].room == Room::Sweep);
    CHECK(swept.clicks[0].roomX == doctest::Approx(9));
    CHECK_FALSE(swept.clicks[0].awaitsSweep);
    CHECK(unswept.clicks[0].roomX == doctest::Approx(2));
    CHECK(unswept.clicks[0].awaitsSweep);

    // The same window, found with shifts an eighth of a step apart, holds
    // an eighth of a step more than its width, not a whole one.
    const std::vector<LabTiming> fine = {{press(), 100, 102, 98, 106, 0.125, 1, 0}};
    evidence.timings = fine;
    CHECK(rate(pattern, 0, evidence, {}).clicks[0].roomX == doctest::Approx(8.125));
    CHECK(swept.estimate > unswept.estimate);
}

TEST_CASE("a chained click is rated by its distance from the click before it") {
    // Six deaths with both clicks in range. `offGapDeaths` of them had the
    // clicks at a distance that no pass has, and from three on Engram takes
    // the release to depend on the press.
    const auto pattern = [](int offGapDeaths) {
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
        result.clicks[1].deaths.inRange = 6;
        result.links[0].inRangeDeaths = 6;
        result.links[0].offGapDeaths = offGapDeaths;
        result.links[0].dependent = offGapDeaths >= 3;
        return result;
    };

    const Side chained = rate(pattern(6), 0, {}, {});
    const Side apart = rate(pattern(0), 0, {}, {});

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
    CHECK(rate(pattern(3), 0, {}, {}).clicks[1].hit < chained.clicks[1].hit);
    // A sweep can measure the chained click's room, and not the room of the
    // click that leads the chain.
    CHECK(chained.clicks[1].awaitsSweep);
    CHECK_FALSE(chained.clicks[0].awaitsSweep);
    CHECK(apart.clicks[0].awaitsSweep);

    // A sweep moves one click with the other standing still: for the click
    // that leads the chain that is the same distance again, and for the
    // chained one it is the distance's room.
    const std::vector<LabTiming> timings = {
        {press(), 100, 100, 99, 100, 1, 2, 0},
        {release(), 130, 130, 128, 133, 1, 2, 0},
    };
    Evidence evidence;
    evidence.timings = timings;
    const Side swept = rate(pattern(6), 0, evidence, {});
    CHECK(swept.clicks[0].room == Room::Deaths);
    CHECK(swept.clicks[0].roomX == doctest::Approx(chained.clicks[0].roomX));
    CHECK(swept.clicks[1].room == Room::Sweep);
    CHECK(swept.clicks[1].roomX == doctest::Approx(6));
    CHECK_FALSE(swept.clicks[1].awaitsSweep);
    CHECK(rate(pattern(0), 0, evidence, {}).clicks[0].room == Room::Sweep);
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
        {press(), 300, 300, 288, 311, 1, 1, 0},
        {release(), 330, 330, 318, 341, 1, 1, 0},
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
    // The first pattern is the second without its last tap, which is hard
    // to time. Nothing rates what leaving the tap out asks for.
    const std::vector<ClickStat> longer = after({marked(made(press(), 200, 3, 3, 40)), easy(release(), 230)});
    const std::vector<ClickStat> shorter = after({});

    const Comparison thin = compared(sectionOf({patternOf(shorter, "PPPPP"), patternOf(longer, "PPDPP")}));
    CHECK(thin.confidence == Confidence::TooEarly);

    const Comparison enough = compared(sectionOf({
        patternOf(shorter, times("PPPPPPPPPD", 5)),
        patternOf(longer, times("PD", 25)),
    }));
    CHECK(enough.leading == Which{true, 0});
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
        patternOf(after(tapThenHold(400)), times("PPPDD", 10)),
        patternOf(after(tap(300)), "PPPPP"),
    });

    const Comparison comparison = compared(section);

    CHECK(comparison.leading == Which{true, 0});
    REQUIRE(comparison.duels.size() == 2);
    // The pattern with fifty attempts decides. Five attempts are too few to
    // judge, and do not take the recommendation away.
    CHECK(comparison.duels[0].against(comparison.leading).which == Which{true, 1});
    CHECK(comparison.duels[0].confidence == Confidence::Confident);
    CHECK(comparison.duels[1].against(comparison.leading).which == Which{true, 2});
    CHECK(comparison.duels[1].confidence == Confidence::TooEarly);
    CHECK(comparison.confidence == Confidence::Confident);
}

TEST_CASE("a pattern that beats only the worst of three is not recommended") {
    // The first two pass as often as each other. The two cases differ in
    // the attempts on the second: twenty, or five.
    const auto against = [](std::string_view second) {
        return compared(sectionOf({
            patternOf(after(hold(200)), times("PPPPD", 4)),
            patternOf(after(tapThenHold(400)), second),
            patternOf(after(tap(300)), times("PDDPD", 4)),
        }));
    };

    const Comparison level = against(times("PPPPD", 4));
    CHECK(level.confidence == Confidence::TooEarly);
    CHECK_FALSE(level.recommends());
    // The one that is level is the one to decide it.
    CHECK(level.duels[0].against(level.leading).which == Which{true, 1});

    // Four passes in five attempts are too few to stand in the way. The
    // second pattern comes last then: it has the fewest passes.
    const Comparison thin = compared(sectionOf({
        patternOf(after(hold(200)), times("PPPPD", 4)),
        patternOf(after(tap(300)), times("PDDPD", 4)),
        patternOf(after(tapThenHold(400)), "PPPPD"),
    }));
    CHECK(thin.leading == Which{true, 0});
    CHECK(thin.confidence == Confidence::Leaning);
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

TEST_CASE("the comparison is as sure as the least sure of the leading pattern's duels") {
    // The first pattern clearly passes more often than the third, and leans
    // ahead of the second.
    const SectionClicks section = sectionOf({
        patternOf(after(hold(200)), times("PPPPPPPPPD", 5)),
        patternOf(after(tap(300)), times("PPPPD", 10)),
        patternOf(after(tapThenHold(400)), times("PDDDD", 10)),
    });

    const Comparison comparison = compared(section);

    REQUIRE(comparison.duels.size() == 2);
    CHECK(comparison.leading == Which{true, 0});
    CHECK(comparison.duels[0].other.which == Which{true, 1});
    CHECK(comparison.duels[0].confidence == Confidence::Leaning);
    CHECK(comparison.duels[1].confidence == Confidence::Confident);
    CHECK(comparison.confidence == Confidence::Leaning);
}

TEST_CASE("a sweep is suggested for a pattern with few attempts and a click that awaits one") {
    // Neither pattern's own click has a sweep. The two cases differ in the
    // attempts on the second: five, or thirty.
    const ClickPattern known = patternOf(after(hold(200)), times("PPPDD", 10));
    const auto tried = [](int rounds) { return patternOf(after(tap(300)), times("PPPDD", rounds)); };

    const Duel few = compared(sectionOf({known, tried(1)})).duels[0];
    CHECK(few.of({true, 1}).attempts == 5);
    CHECK((few.leader.which == Which{true, 1} ? few.sweepLeader : few.sweepOther));
    CHECK_FALSE((few.leader.which == Which{true, 0} ? few.sweepLeader : few.sweepOther));

    const Duel many = compared(sectionOf({known, tried(6)})).duels[0];
    CHECK_FALSE(many.sweepLeader);
    CHECK_FALSE(many.sweepOther);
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

TEST_CASE("the strain reason names the burst where the burst is what the leader saves") {
    // Both patterns keep up fewer presses a second than is comfortable.
    // The second has two presses a twentieth of a second apart.
    const std::vector<ClickStat> burst = {
        easy(press(), 2000), easy(release(), 2006), easy(press(), 2012), easy(release(), 2018),
    };
    const SectionClicks section = sectionOf({patternOf(after(tap(1000))), patternOf(after(burst))});

    const Duel duel = compared(section).duels[0];

    CHECK(duel.leader.which == Which{true, 0});
    CHECK(duel.other.sustainedCps <= Weights{}.comfortCps);
    CHECK(duel.other.peakCps == doctest::Approx(20));
    CHECK(duel.confidence == Confidence::Leaning);
    CHECK(duel.reason == Reason::Burst);
}

TEST_CASE("a section with one pattern, or without click statistics, has nothing to compare") {
    const ClickPattern pattern = patternOf(after(hold(200)), times("P", 20));
    CHECK_FALSE(compare(sectionOf({pattern}), {}, {}).has_value());

    SectionClicks unready = sectionOf({pattern, patternOf(after(tap(300)), times("P", 20))});
    CHECK(compare(unready, {}, {}).has_value());
    unready.state = ClickState::NoPattern;
    CHECK_FALSE(compare(unready, {}, {}).has_value());
}
