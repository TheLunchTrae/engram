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
// from every other. The latest run of each pattern was played at the same
// time, and the ones before them in turns, unless the runs of this one ended
// `ago` runs earlier. A click is sampled once a run at most, so a pattern
// with runs has clicks of no more samples than that. Without runs the
// clicks are to be rated by themselves, and no section takes them.
ClickPattern patternOf(std::vector<ClickStat> clicks, std::string_view runs = "", int ago = 0) {
    constexpr int kNow = 1000;
    ClickPattern pattern;
    pattern.links.resize(clicks.empty() ? 0 : clicks.size() - 1);
    pattern.clicks = std::move(clicks);
    int entry = kNow - ago - static_cast<int>(runs.size());
    for (const char run : runs) {
        pattern.outcomes.push_back({run == 'P', entry++, 0});
        ++(run == 'P' ? pattern.passes : pattern.deaths);
    }
    if (!runs.empty()) {
        for (ClickStat& click : pattern.clicks) click.samples = std::min(click.samples, static_cast<int>(runs.size()));
    }
    return pattern;
}

// A click has no more samples than its pattern has runs, or passes where no
// death is read against it: a click log holds nothing else.
bool sampledByRuns(const ClickPattern& pattern, int runs) {
    return std::all_of(pattern.clicks.begin(), pattern.clicks.end(), [&](const ClickStat& click) {
        return click.samples <= runs;
    });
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
    for (const ClickPattern& pattern : section.patterns) {
        REQUIRE(sampledByRuns(pattern, static_cast<int>(pattern.outcomes.size())));
    }
    for (const ClickPattern& pattern : section.otherPatterns) REQUIRE(sampledByRuns(pattern, pattern.passes));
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

// Fifty runs, four in five of them passes: the same for two patterns is a
// close call.
std::string evenly() {
    return times("PPPPD", 10);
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

TEST_CASE("a narrow click with a tight spread breaks a close call against a roomier one with a wide spread") {
    // The narrow click is a tap's press, the roomy one a press that is held.
    const ClickPattern narrow = patternOf(after({narrowAndTight(200), easy(release(), 230)}), evenly());
    const ClickPattern roomy = patternOf(after({roomyAndLoose(300)}), evenly());

    const Comparison comparison = compared(sectionOf({roomy, narrow}));

    REQUIRE(comparison.duels.size() == 1);
    const Duel& duel = comparison.duels[0];
    CHECK(comparison.leading == Which{true, 1});
    CHECK(comparison.confidence == Confidence::CloseCall);
    CHECK(comparison.broken);
    // A close call is no recommendation, whatever breaks it.
    CHECK_FALSE(comparison.recommends());
    CHECK(duel.favorite == Favorite{{true, 1}, Part::Timing});
    CHECK(duel.leader.leastRoomMs < duel.other.leastRoomMs);

    // The same two clicks, and the roomier one now placed as tightly: there
    // is nothing left to choose the narrow one for.
    ClickStat tight = roomyAndLoose(300);
    tight.spreadX = 0.7;
    const Comparison even = compared(sectionOf({patternOf(after({tight}), evenly()), narrow}));
    CHECK(even.confidence == Confidence::CloseCall);
    CHECK_FALSE(even.duels[0].favorite.has_value());
    CHECK_FALSE(even.broken);
}

TEST_CASE("an estimate against the pass rates does not break a close call") {
    // The estimate is for the narrow click. The two cases differ in which
    // of the two patterns passed one time more of its fifty.
    const std::vector<ClickStat> narrow = after({narrowAndTight(200), easy(release(), 230)});
    const std::vector<ClickStat> roomy = after({roomyAndLoose(300)});
    const std::string more = "PPPPP" + times("PPPPD", 9);

    const Comparison against = compared(sectionOf({patternOf(roomy, more), patternOf(narrow, evenly())}));
    CHECK(against.confidence == Confidence::CloseCall);
    CHECK(against.duels[0].favorite == Favorite{{true, 1}, Part::Timing});
    CHECK(against.duels[0].leader.which == Which{true, 0});
    CHECK_FALSE(against.broken);

    const Comparison with = compared(sectionOf({patternOf(narrow, more), patternOf(roomy, evenly())}));
    CHECK(with.confidence == Confidence::CloseCall);
    CHECK(with.leading == Which{true, 0});
    CHECK(with.broken);
}

TEST_CASE("fewer clicks break a close call against more clicks that are each as easy") {
    const auto taps = [](double from, int count) {
        std::vector<ClickStat> clicks;
        for (int i = 0; i < count; ++i) {
            clicks.push_back(easy(press(), from + 100 * i));
            clicks.push_back(easy(release(), from + 100 * i + 30));
        }
        return clicks;
    };
    const auto against = [&](int count, const Weights& weights = {}) {
        return compared(
            sectionOf({patternOf(after(taps(2000, count)), evenly()), patternOf(after(taps(1000, 1)), evenly())}), {},
            weights
        );
    };

    const Comparison few = against(3);
    CHECK(few.confidence == Confidence::CloseCall);
    CHECK(few.broken);
    CHECK(few.duels[0].favorite == Favorite{{true, 1}, Part::Clicks});
    CHECK(few.duels[0].leader.slips > few.duels[0].other.slips);

    // Were no click ever to slip, the number of clicks would not matter.
    Weights noSlips;
    noSlips.slip = 0;
    CHECK_FALSE(against(3, noSlips).duels[0].favorite.has_value());
}

TEST_CASE("a slower pattern breaks a close call against a fast one with more room") {
    // Three presses a quarter of a second apart, one of them narrow.
    const ClickPattern slow = patternOf(
        after({
            marked(made(press(), 1000, 5, 2.5, 50)),
            easy(release(), 1030),
            easy(press(), 1060),
            easy(release(), 1090),
            easy(press(), 1120),
        }),
        evenly()
    );
    // Nine presses a twelfth of a second apart.
    std::vector<ClickStat> spam;
    for (int i = 0; i < 9; ++i) {
        spam.push_back(easy(press(), 2000 + 20 * i));
        spam.push_back(easy(release(), 2010 + 20 * i));
    }
    const SectionClicks section = sectionOf({patternOf(after(spam), evenly()), slow});

    const Comparison comparison = compared(section);

    const Duel& duel = comparison.duels[0];
    CHECK(comparison.broken);
    CHECK(duel.favorite == Favorite{{true, 1}, Part::Strain});
    CHECK(duel.leader.which == Which{true, 1});
    CHECK(duel.other.sustainedCps == 9);
    CHECK(duel.other.peakCps == doctest::Approx(12));
    CHECK(duel.leader.sustainedCps == 3);
    CHECK(duel.other.timing > duel.leader.timing);
    // No click of the fast one has an end that a death marks.
    CHECK(duel.leader.leastRoomMs.has_value());
    CHECK_FALSE(duel.other.leastRoomMs.has_value());

    // With the strain penalty off, the room decides, and for the fast one.
    Weights noStrain;
    noStrain.strainScale = 0;
    CHECK(compared(section, {}, noStrain).duels[0].favorite == Favorite{{true, 0}, Part::Timing});

    // A player comfortable at that rate is not penalized for it either.
    Weights quickHands;
    quickHands.comfortCps = 12;
    CHECK(compared(section, {}, quickHands).duels[0].favorite == Favorite{{true, 0}, Part::Timing});
}

TEST_CASE("pass rates alone decide, however far apart the two estimates are") {
    // The first pattern's own click is easy, or one the estimate gives up
    // on. The second pattern's is as good as certain.
    const ClickStat hard = marked(made(press(), 200, 2, 4, 50));
    const auto fought = [&](bool isHard, const std::string& first, const std::string& second) {
        const ClickStat own = isHard ? hard : easy(press(), 200);
        return compared(sectionOf({patternOf(after({own}), first), patternOf(after(tap(300)), second)}));
    };
    struct Case {
        std::string first;
        std::string second;
        Confidence confidence;
    };
    const std::vector<Case> cases = {
        {"PPPPP", "PD", Confidence::TooEarly},
        {times("PPPDD", 4), times("PD", 10), Confidence::TooEarly},
        {times("PPPPD", 3), times("PDDPD", 3), Confidence::Leaning},
        {times("PPPPD", 6), times("PPPPD", 6), Confidence::CloseCall},
        {times("PPPPPPPPPD", 5), times("PD", 25), Confidence::Confident},
    };
    for (const Case& played : cases) {
        const Comparison easier = fought(false, played.first, played.second);
        const Comparison harder = fought(true, played.first, played.second);
        CHECK(easier.confidence == played.confidence);
        CHECK(harder.confidence == played.confidence);
        CHECK(easier.duels[0].chance == doctest::Approx(harder.duels[0].chance));
    }

    // The estimate stands beside the verdict that goes against it.
    const Comparison comparison = fought(true, times("PPPPPPPPPD", 5), times("PD", 25));
    CHECK(comparison.leading == Which{true, 0});
    CHECK(comparison.recommends());
    CHECK(comparison.duels[0].leader.attempts == 50);
    CHECK(comparison.duels[0].leader.passed == 45);
    CHECK(comparison.duels[0].other.passed == 25);
    CHECK(comparison.duels[0].favorite == Favorite{{true, 1}, Part::Timing});
}

TEST_CASE("too few attempts give no winner, and the same pass rates over enough attempts do") {
    const std::vector<ClickStat> one = after(hold(200));
    const std::vector<ClickStat> other = after(tap(300));

    const Comparison thin = compared(sectionOf({patternOf(one, "PPPPP"), patternOf(other, "PDPDP")}));

    CHECK(thin.confidence == Confidence::TooEarly);
    CHECK_FALSE(thin.recommends());
    // What would settle it: more attempts on both.
    CHECK(thin.duels[0].leaderAttempts == Weights{}.settledAttempts - 5);
    CHECK(thin.duels[0].otherAttempts == Weights{}.settledAttempts - 5);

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
}

TEST_CASE("pass rates that stay close over enough attempts are a close call") {
    const Comparison comparison = compared(sectionOf({
        patternOf(after(hold(200)), times("PPPPPPPDDD", 5)),
        patternOf(after(tap(300)), times("PPPPPPPDDD", 4) + "PPPPPPDDDD"),
    }));

    // One pass in fifty apart.
    CHECK(comparison.confidence == Confidence::CloseCall);
    CHECK_FALSE(comparison.recommends());

    // The same pass rates over twenty attempts each can still part.
    const Comparison sooner = compared(sectionOf({
        patternOf(after(hold(200)), times("PPPPPPPDDD", 2)),
        patternOf(after(tap(300)), times("PPPPPPPDDD", 2)),
    }));
    CHECK(sooner.confidence == Confidence::TooEarly);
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
    // The old pattern passes 32 of its last 50 attempts. The newer one
    // passes 14 of its 26. The two cases differ in the old pattern's first
    // 26 attempts: 17 passes, or 20.
    const std::vector<ClickStat> held = after(hold(200));
    const ClickPattern newer = patternOf(after(tap(300)), times("PD", 12) + "PP");
    const std::string since = times("PPD", 20) + "DD";
    const auto duel = [&](const std::string& atFirst) {
        return compared(sectionOf({patternOf(held, atFirst + since), newer})).duels[0];
    };

    const Duel only = duel(times("PPD", 8) + "PD");
    CHECK(only.leader.which == Which{true, 0});
    CHECK(only.confidence == Confidence::TooEarly);
    CHECK(only.split == Split::AheadByPractice);

    const Duel both = duel(times("PPPD", 6) + "PP");
    CHECK(both.confidence == Confidence::Leaning);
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

// A pattern played in stretches: when each began, and its runs.
ClickPattern playedIn(std::vector<ClickStat> clicks, const std::vector<std::pair<int, std::string>>& stretches) {
    std::string runs;
    for (const auto& stretch : stretches) runs += stretch.second;
    ClickPattern pattern = patternOf(std::move(clicks), runs);
    auto outcome = pattern.outcomes.begin();
    for (const auto& [from, played] : stretches) {
        for (int i = 0; i < static_cast<int>(played.size()); ++i) (outcome++)->entry = from + i;
    }
    return pattern;
}

TEST_CASE("a lead is confident only where the other pattern was played beside it") {
    // The older pattern passes every other time, the newer one nine times in
    // ten. The older one was played first, then the newer one for forty
    // attempts, then the older one again.
    const std::string half = times("PD", 20);
    const std::string most = times("PPPPPPPPPD", 4);
    const auto played = [&](const std::string& again) {
        return compared(sectionOf({
            playedIn(after(tap(300)), {{100, most}}), playedIn(after(hold(200)), {{0, half}, {200, again}}),
        }));
    };

    const Duel none = played("").duels[0];
    CHECK(none.leader.which == Which{true, 0});
    CHECK(none.confidence == Confidence::Leaning);
    CHECK(none.apart);
    CHECK(none.leaderAttempts == 0);
    CHECK(none.otherAttempts == 10);

    const Duel few = played(times("PD", 4) + "D").duels[0];
    CHECK(few.confidence == Confidence::Leaning);
    CHECK(few.apart);
    CHECK(few.otherAttempts == 1);

    // The attempts it asks for are enough, where they show the lead too.
    const Duel enough = played(times("PDD", 3) + "D").duels[0];
    CHECK(enough.confidence == Confidence::Confident);
    CHECK_FALSE(enough.apart);
    // The older one passes as often by now: the lead was getting better.
    const Duel level = played(times("P", 10)).duels[0];
    CHECK(level.leader.which == Which{true, 0});
    CHECK(level.confidence == Confidence::Leaning);
    CHECK_FALSE(level.apart);
    CHECK(level.otherAttempts == 0);
}

TEST_CASE("a few early tries of a pattern do not put it beside the other") {
    const std::string half = times("PD", 20);
    const std::string most = times("PPPPPPPPPD", 4);
    const auto tried = [&](const std::string& first) {
        return compared(sectionOf({
            playedIn(after(tap(300)), {{0, first}, {200, most}}), playedIn(after(hold(200)), {{100, half}}),
        })).duels[0];
    };

    for (const char* first : {"P", "PPPPPPPPP"}) {
        CAPTURE(first);
        CHECK(tried(first).confidence == Confidence::Leaning);
        CHECK(tried(first).otherAttempts == 10);
    }
    CHECK(tried("PPPPPPPPPP").confidence == Confidence::Confident);
}

TEST_CASE("patterns played in turns from the start are beside each other") {
    // A dozen attempts on each, one and then the other.
    const auto inTurns = [](std::vector<ClickStat> clicks, std::string_view runs, int turn) {
        ClickPattern pattern = patternOf(std::move(clicks), runs);
        for (std::size_t i = 0; i < runs.size(); ++i) pattern.outcomes[i].entry = 2 * static_cast<int>(i) + turn;
        return pattern;
    };
    const Duel duel = compared(sectionOf({
        inTurns(after(tap(300)), "PPPPPPPPPPPD", 1), inTurns(after(hold(200)), "PDPDPDPDPDPD", 0),
    })).duels[0];

    CHECK(duel.leader.which == Which{true, 0});
    CHECK(duel.confidence == Confidence::Leaning);
    CHECK_FALSE(duel.apart);
    CHECK(duel.leaderAttempts == 18);
    CHECK(duel.otherAttempts == 18);
}

TEST_CASE("a pattern that leads although the other was played last is not held back for it") {
    // Getting better at the section speaks for the pattern played last.
    const Comparison comparison = compared(sectionOf({
        patternOf(after(hold(200)), times("PPPPPPPPPD", 5), 40),
        patternOf(after(tap(300)), times("PD", 20)),
    }));

    CHECK(comparison.leading == Which{true, 0});
    CHECK(comparison.confidence == Confidence::Confident);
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
    SectionClicks section = sectionOf({patternOf(after(tap(200)), evenly()), patternOf(after(hold(260)), evenly())});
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

TEST_CASE("a comparison counts a timing's place in the section it was found in") {
    // The timing is for the first press of a run in the section that starts at
    // 40%. The two cases differ in where the compared section starts.
    const auto sweptIn = [](double fromPct) {
        SectionClicks section = sectionOf({patternOf(after(tap(200)), evenly()), patternOf(after(hold(260)), evenly())});
        section.fromPct = fromPct;
        std::vector<LabTiming> timings = {windowOf(press(), 200, 200, 195, 205)};
        timings[0].place = ClickPlace{40, 0, 200};
        Evidence evidence;
        evidence.timings = timings;
        evidence.tolerancePct = 0.3;
        return compared(section, evidence).duels[0].of({true, 0}).clicks[0].room == Room::Sweep;
    };

    // The press is the third click here. In another section the place says
    // nothing, and the press is where the timing's was.
    CHECK_FALSE(sweptIn(40));
    CHECK(sweptIn(60));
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

TEST_CASE("a part's least room is that of its narrowest click, which need not be the hardest") {
    // The first click has the least room and the player hits it every time.
    const Side side = rate(patternOf({narrowAndTight(100), roomyAndLoose(200)}), 0, {}, {});

    CHECK(side.hardest == 1);
    // Six units of room, a step each.
    CHECK(*side.leastRoomMs == doctest::Approx(25));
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
    const std::vector<LabTiming> timings = {windowOf(press(), 100, 102, 98, 106)};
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
    std::vector<LabTiming> fine = {windowOf(press(), 100, 102, 98, 106)};
    fine[0].grain = 0.125;
    evidence.timings = fine;
    CHECK(rate(pattern, 0, evidence, {}).clicks[0].roomX == doctest::Approx(8.125));
    CHECK(swept.estimate > unswept.estimate);
}

TEST_CASE("only an end that a sweep found marks a click's room") {
    // The same window, nine steps wide, around a click that the player
    // scatters over it.
    const ClickPattern pattern = patternOf({marked(made(press(), 100, 1, 4, 40))});
    const auto rated = [&](bool lowOpen, bool highOpen) {
        LabTiming timing = windowOf(press(), 100, 102, 98, 106);
        timing.lowOpen = lowOpen;
        timing.highOpen = highOpen;
        Evidence evidence;
        evidence.timings = std::span(&timing, 1);
        return rate(pattern, 0, evidence, {});
    };

    const Side closed = rated(false, false);
    const Side half = rated(false, true);
    const Side open = rated(true, true);
    CHECK_FALSE(closed.clicks[0].open);
    CHECK(half.clicks[0].open);
    CHECK(half.clicks[0].hit > closed.clicks[0].hit);
    CHECK(open.clicks[0].hit > half.clicks[0].hit);
    // How little room there is, is not known either.
    CHECK(closed.leastRoomMs.has_value());
    CHECK_FALSE(half.leastRoomMs.has_value());
    // The sweep measured what it could.
    CHECK_FALSE(open.clicks[0].awaitsSweep);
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
        windowOf(press(), 100, 100, 99, 100),
        windowOf(release(), 130, 130, 128, 133),
    };
    Evidence evidence;
    evidence.timings = timings;
    const Side swept = rate(pattern(6), 0, evidence, {});
    CHECK(swept.clicks[0].room == Room::Deaths);
    CHECK(swept.clicks[0].roomX == doctest::Approx(chained.clicks[0].roomX));
    CHECK(swept.clicks[1].room == Room::Sweep);
    CHECK(swept.clicks[1].roomX == doctest::Approx(6));
    CHECK_FALSE(swept.clicks[1].awaitsSweep);
    // With neither end found, the distance goes wrong as often as the
    // player has died at one that no pass has.
    std::vector<LabTiming> open = timings;
    open[1].lowOpen = true;
    open[1].highOpen = true;
    evidence.timings = open;
    const Side past = rate(pattern(6), 0, evidence, {});
    CHECK(past.clicks[1].hit < swept.clicks[1].hit);
    CHECK(past.clicks[1].hit == doctest::Approx(0.8).epsilon(0.05));
    evidence.timings = timings;
    CHECK(rate(pattern(0), 0, evidence, {}).clicks[0].room == Room::Sweep);
}

TEST_CASE("the clicks two patterns have in common do not enter their comparison") {
    const auto section = [](const ClickStat& common) {
        return sectionOf({
            patternOf({common, easy(release(), 130), narrowAndTight(200), easy(release(), 230)}, evenly()),
            patternOf({common, easy(release(), 130), roomyAndLoose(300)}, evenly()),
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
    level.sections.push_back(sectionOf({patternOf(clicks, evenly())}));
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
    // No fast click to go by, and four slow ones: the player's own spread on
    // those is nearer than the assumption.
    CHECK(spreadOf(24, std::span(habits).first(4)) == doctest::Approx(6));
}

TEST_CASE("a click the game times, or with few samples, is no habit of the player's") {
    const auto habitsWith = [](double spreadX, int samples) {
        ClickAnalysis level;
        level.sections.push_back(sectionOf({patternOf({made(press(), 100, 20, spreadX, samples)}, times("P", 20))}));
        return habitsOf(level, {}).size();
    };

    CHECK(habitsWith(3, 20) == 1);
    CHECK(habitsWith(3, 19) == 0);
    // A unit is a step here, and less than half of one is buffered.
    CHECK(habitsWith(0.6, 20) == 1);
    CHECK(habitsWith(0.4, 20) == 0);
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
    // measurement, so the estimate has a favorite. It decides nothing.
    const std::vector<LabTiming> timings = {
        windowOf(press(), 300, 300, 288, 311),
        windowOf(release(), 330, 330, 318, 341),
    };
    Evidence evidence;
    evidence.timings = timings;
    const Comparison swept = compared(sectionOf({known}, {tried}), evidence);
    CHECK(swept.duels[0].favorite == Favorite{{false, 0}, Part::Timing});
    CHECK(swept.confidence == Confidence::TooEarly);

    // With one of the two clicks swept, the other is still a guess.
    evidence.timings = std::span(timings).first(1);
    CHECK_FALSE(compared(sectionOf({known}, {tried}), evidence).duels[0].favorite.has_value());
}

TEST_CASE("the estimate has no favorite against a pattern that nothing is measured of") {
    // A pattern the player passes nine times in ten, with every click
    // measured, against one passed twice: the same start without the tap,
    // or with a click that has two samples.
    const ClickPattern known = patternOf(after(tap(200)), times("PPPPPPPPPD", 5));
    const ClickPattern shorter = patternOf(after({}), "PP");
    const ClickPattern unknown = patternOf(after({made(press(), 300, 0, 0, 2)}), "PP");

    for (const ClickPattern& tried : {shorter, unknown}) {
        const Comparison comparison = compared(sectionOf({known}, {tried}));

        CHECK(comparison.confidence == Confidence::TooEarly);
        CHECK_FALSE(comparison.duels[0].favorite.has_value());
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
    CHECK_FALSE(enough.duels[0].favorite.has_value());
}

TEST_CASE("a death counts against a pattern in the comparisons it tells the pattern apart in") {
    const auto section = [](std::uint32_t sharedWith) {
        ClickPattern main = patternOf(after(hold(200)), times("P", 40));
        for (int i = 0; i < 10; ++i) main.outcomes.push_back({false, 1000 + i, sharedWith});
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

TEST_CASE("of two patterns that lose to none, the one that beats another leads") {
    // The first pattern, the most used, passes 28 of its last 50, the second
    // 31 and the third 25. Only the second is clearly ahead of the third.
    const Comparison comparison = compared(sectionOf({
        patternOf(after(hold(200)), times(times("P", 14) + times("D", 11), 4)),
        patternOf(after(tap(300)), times("PPPDD", 9) + "PPPPD"),
        patternOf(after(tapThenHold(400)), times("PD", 25)),
    }));

    CHECK(comparison.leading == Which{true, 1});
}

TEST_CASE("of patterns that are all level, the one the close calls are broken for leads") {
    const auto ways = [](const ClickStat& last) {
        return sectionOf({
            patternOf(after({roomyAndLoose(200)}), evenly()),
            patternOf(after({roomyAndLoose(300), easy(release(), 330)}), evenly()),
            patternOf(after({last, easy(release(), 430), easy(press(), 460)}), evenly()),
        });
    };

    const Comparison one = compared(ways(narrowAndTight(400)));
    CHECK(one.leading == Which{true, 2});
    CHECK(one.confidence == Confidence::CloseCall);
    CHECK(one.broken);

    // With every pattern as hard to time, nothing breaks them.
    const Comparison none = compared(ways(roomyAndLoose(400)));
    CHECK(none.confidence == Confidence::CloseCall);
    CHECK_FALSE(none.broken);
}

TEST_CASE("of two duels that are as sure, the one by the smaller chance decides") {
    const Comparison comparison = compared(sectionOf({
        patternOf(after(hold(200)), times("PPPPPPPPPD", 5)),
        patternOf(after(tap(300)), times("PD", 25)),
        patternOf(after(tapThenHold(400)), times("PDDDD", 10)),
    }));

    REQUIRE(comparison.leading == Which{true, 0});
    REQUIRE(comparison.duels.size() == 2);
    CHECK(comparison.duels[0].confidence == Confidence::Confident);
    CHECK(comparison.duels[1].confidence == Confidence::Confident);
    CHECK(comparison.duels[0].other.which == Which{true, 1});
}

TEST_CASE("of more patterns than are compared, the ones passed most are") {
    std::vector<ClickPattern> others;
    std::vector<ClickStat> own;
    for (int i = 0; i < 6; ++i) {
        own.push_back(made(i % 2 == 0 ? press() : release(), 300 + 30 * i, 0, 0, 1));
        others.push_back(patternOf(after(own), i == 0 ? "P" : "PP"));
    }
    const Comparison comparison = compared(sectionOf({patternOf(after({}), evenly())}, others));

    CHECK(comparison.duels.size() == kMaxCompared - 1);
    for (const Duel& duel : comparison.duels) CHECK_FALSE(duel.against({true, 0}).which == Which{false, 0});
}

TEST_CASE("patterns that each lose to another leave nothing to recommend") {
    // Three patterns, and deaths that do not tell every pair apart: the
    // first passes more often than the second, the second than the third,
    // and the third than the first.
    const auto sharing = [](ClickPattern pattern, int firstDeaths, std::uint32_t with) {
        for (PatternOutcome& outcome : pattern.outcomes) {
            if (!outcome.passed && firstDeaths-- > 0) outcome.sharedWith = with;
        }
        return pattern;
    };
    // Forty deaths that the second pattern explains as well, then nine
    // passes in ten.
    const ClickPattern first =
        sharing(patternOf(after(hold(200)), times("D", 40) + times("PPPPPPPPPD", 5)), 40, 0b010);
    // Thirty passes, and twenty deaths that the third explains as well.
    const ClickPattern second = sharing(patternOf(after(tap(300)), times("P", 30) + times("D", 20)), 20, 0b100);
    // Twenty passes, and thirty deaths that the first explains as well.
    const ClickPattern third =
        sharing(patternOf(after(tapThenHold(400)), times("P", 20) + times("D", 30)), 30, 0b001);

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

TEST_CASE("the estimate names the burst where the burst is what its favorite saves") {
    // Both patterns keep up fewer presses a second than is comfortable.
    // The second has two presses a twentieth of a second apart.
    const std::vector<ClickStat> burst = {
        easy(press(), 2000), easy(release(), 2006), easy(press(), 2012), easy(release(), 2018),
    };
    const SectionClicks section = sectionOf({patternOf(after(tap(1000)), evenly()), patternOf(after(burst), evenly())});

    const Duel duel = compared(section).duels[0];

    CHECK(duel.leader.which == Which{true, 0});
    CHECK(duel.other.sustainedCps <= Weights{}.comfortCps);
    CHECK(duel.other.peakCps == doctest::Approx(20));
    CHECK(duel.broken());
    CHECK(duel.favorite == Favorite{{true, 0}, Part::Burst});
}

TEST_CASE("a section with one pattern, or without click statistics, has nothing to compare") {
    const ClickPattern pattern = patternOf(after(hold(200)), times("P", 20));
    CHECK_FALSE(compare(sectionOf({pattern}), {}, {}).has_value());

    SectionClicks unready = sectionOf({pattern, patternOf(after(tap(300)), times("P", 20))});
    CHECK(compare(unready, {}, {}).has_value());
    unready.state = ClickState::NoPattern;
    CHECK_FALSE(compare(unready, {}, {}).has_value());
}

TEST_CASE("a level's comparisons read the timings of their own case alone") {
    // Two patterns, of which the first one's click has a lab window.
    SectionClicks section;
    section.state = ClickState::Ready;
    section.patterns.push_back(patternOf({marked(made(press(), 100, 6, 1, 30))}));
    section.patterns.push_back(patternOf({marked(made(press(), 160, 6, 1, 30))}));
    ClickAnalysis analysis;
    analysis.tolerancePct = 0.3;
    analysis.sections.push_back(section);

    LabTiming timing;
    timing.kind = press();
    timing.baselineX = timing.x = 100;
    timing.lowX = 99;
    timing.highX = 101;
    const auto labRooms = [&](std::optional<CaseKey> statistics, std::optional<CaseKey> found) {
        analysis.ofCase = statistics;
        timing.ofCase = found;
        const auto comparisons = compareAll(analysis, std::span(&timing, 1), {}, {});
        REQUIRE(comparisons.size() == 1);
        int rooms = 0;
        for (const Duel& duel : comparisons[0].duels) {
            for (const Side* side : {&duel.leader, &duel.other}) {
                for (const ClickRating& click : side->clicks) rooms += click.room == Room::Sweep;
            }
        }
        return rooms > 0;
    };
    const CaseKey left{40, 5};
    CHECK(labRooms(std::nullopt, std::nullopt));
    CHECK(labRooms(left, left));
    CHECK(labRooms(left, CaseKey{40.2, 5}));
    CHECK_FALSE(labRooms(std::nullopt, left));
    CHECK_FALSE(labRooms(left, std::nullopt));
    CHECK_FALSE(labRooms(left, CaseKey{40, 6}));
    CHECK_FALSE(labRooms(left, CaseKey{60, 5}));
}
