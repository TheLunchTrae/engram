#include "engram/analysis.hpp"

#include "support.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>

using namespace engram;
using test::kDay;
using test::LogBuilder;

namespace {

// Anchors at 0, 40 and 70: sections 0-40, 40-70 and 70-100.
const std::vector<Anchor> kAnchors = {{0, 0.0, 9, true}, {40, {}, 9, false}, {70, {}, 9, false}};
constexpr double kTolerance = 0.3;

Traversal traverse(double start, double end, Outcome outcome, double resolution = 0) {
    return classify(start, end, resolution, outcome, kAnchors, kTolerance);
}

// Gives the log anchors at 40 and 70 without touching any section's results:
// attempts aborted where they spawned support an anchor and judge nothing.
void seedAnchors(LogBuilder& builder) {
    builder.aborted(40, 40, 3).aborted(70, 70, 3);
}

} // namespace

TEST_CASE("a death inside the section an attempt started on fails that section only") {
    const Traversal t = traverse(40, 55, Outcome::Died);
    CHECK(t.firstSection == 1);
    CHECK(t.firstKind == EntryKind::Started);
    CHECK(t.lastPassed == 0);
    CHECK(t.failed == 1);
}

TEST_CASE("crossing the next anchor passes the section and enters the next one running") {
    const Traversal t = traverse(40, 75, Outcome::Died);
    CHECK(t.firstSection == 1);
    CHECK(t.lastPassed == 1);
    CHECK(t.failed == 2);
}

TEST_CASE("a death exactly on an anchor passes the section before it") {
    const Traversal onAnchor = traverse(0, 40, Outcome::Died);
    CHECK(onAnchor.lastPassed == 0);
    CHECK(onAnchor.failed == 1);

    const Traversal justShort = traverse(0, 39.9, Outcome::Died);
    CHECK(justShort.lastPassed == -1);
    CHECK(justShort.failed == 0);
}

TEST_CASE("only a completion passes the last section") {
    const Traversal died = traverse(70, 99.9, Outcome::Died);
    CHECK(died.lastPassed == 1);
    CHECK(died.failed == 2);

    const Traversal completed = traverse(0, 100, Outcome::Completed);
    CHECK(completed.firstSection == 0);
    CHECK(completed.lastPassed == 2);
    CHECK(completed.failed == -1);
}

TEST_CASE("an abort keeps the sections already passed and judges nothing else") {
    const Traversal t = traverse(0, 55, Outcome::Aborted);
    CHECK(t.firstSection == 0);
    CHECK(t.lastPassed == 0);
    CHECK(t.failed == -1);
}

TEST_CASE("a start between anchors leaves its own section unjudged") {
    const Traversal ranOn = traverse(20, 75, Outcome::Died);
    CHECK(ranOn.firstSection == 1);
    CHECK(ranOn.firstKind == EntryKind::RanIn);
    CHECK(ranOn.lastPassed == 1);
    CHECK(ranOn.failed == 2);

    const Traversal diedEarly = traverse(20, 35, Outcome::Died);
    CHECK_FALSE(diedEarly.entered());
}

TEST_CASE("a start within the tolerance of an anchor counts as starting on it") {
    const Traversal before = traverse(39.8, 39.9, Outcome::Died);
    CHECK(before.firstSection == 1);
    CHECK(before.firstKind == EntryKind::Started);
    CHECK(before.failed == 1);

    const Traversal after = traverse(40.2, 80, Outcome::Died);
    CHECK(after.firstSection == 1);
    CHECK(after.lastPassed == 1);
}

TEST_CASE("a floored end percent is judged at the middle of its bucket") {
    const std::vector<Anchor> early = {{0, 0.0, 9, true}, {43.4, {}, 9, false}};
    const std::vector<Anchor> late = {{0, 0.0, 9, true}, {43.8, {}, 9, false}};

    CHECK(classify(0, 43, 1, Outcome::Died, early, kTolerance).failed == 1);
    CHECK(classify(0, 43, 1, Outcome::Died, late, kTolerance).failed == 0);
}

TEST_CASE("sections follow the anchors and each attempt lands in the right tally") {
    LogBuilder builder;
    seedAnchors(builder);
    builder.died(40, 55).died(40, 75).completed(40).died(0, 50);

    const Analysis analysis = analyze(builder.log, {});

    REQUIRE(analysis.sectionCount() == 3);
    CHECK(analysis.sections[1].fromPct == doctest::Approx(40));
    CHECK(analysis.sections[1].toPct == doctest::Approx(70));

    const SpanStats& first = analysis.sections[0];
    CHECK(first.all.passes == 1);
    CHECK(first.all.total == 1);

    const SpanStats& middle = analysis.sections[1];
    CHECK(middle.all.total == 4);
    CHECK(middle.all.passes == 2);
    CHECK(middle.started.total == 3);
    CHECK(middle.ranIn.total == 1);
    CHECK(middle.ranIn.passes == 0);

    const SpanStats& last = analysis.sections[2];
    CHECK(last.all.total == 2);
    CHECK(last.all.passes == 1);
    CHECK(last.ranIn.total == 2);
}

TEST_CASE("the rolling rate covers only the most recent window") {
    LogBuilder builder;
    builder.died(0, 10, 12).completed(0, 3);

    Config config;
    config.warmWindow = 5;
    const SpanStats section = analyze(builder.log, config).sections[0];

    CHECK(section.all.total == 15);
    CHECK(section.rolling.total == 5);
    CHECK(section.rolling.passes == 3);
}

TEST_CASE("attempts to criterion is the entry that first met the acquisition window") {
    LogBuilder builder;
    builder.died(0, 10, 3).completed(0, 5);
    const SpanStats acquired = analyze(builder.log, {}).sections[0];
    CHECK(acquired.attemptsToCriterion == 8);
    CHECK(acquired.mastery == Mastery::Review);

    LogBuilder notYet;
    notYet.died(0, 10, 3).completed(0, 4);
    const SpanStats acquiring = analyze(notYet.log, {}).sections[0];
    CHECK_FALSE(acquiring.attemptsToCriterion.has_value());
    CHECK(acquiring.mastery == Mastery::Acquiring);
}

TEST_CASE("the acquisition window holds ten attempts in a row and no more") {
    LogBuilder tenApart;
    tenApart.completed(0, 1).died(0, 10, 5).completed(0, 4);
    CHECK(analyze(tenApart.log, {}).sections[0].attemptsToCriterion == 10);

    LogBuilder elevenApart;
    elevenApart.completed(0, 1).died(0, 10, 6).completed(0, 4);
    CHECK_FALSE(analyze(elevenApart.log, {}).sections[0].acquired());
}

TEST_CASE("a section stays acquired when later attempts fail") {
    LogBuilder builder;
    builder.completed(0, 5).died(0, 10, 20);

    const SpanStats section = analyze(builder.log, {}).sections[0];

    CHECK(section.attemptsToCriterion == 5);
    CHECK(section.rolling.passes == 0);
    CHECK(section.mastery == Mastery::Review);
}

TEST_CASE("a section with no attempts is new") {
    LogBuilder builder;
    seedAnchors(builder);
    CHECK(analyze(builder.log, {}).sections[2].mastery == Mastery::New);
}

TEST_CASE("cold attempts are the first entries of each practice day") {
    LogBuilder builder;
    builder.died(0, 10, 2).completed(0, 4);       // day 0: cold = fail, fail, pass
    builder.nextDay().completed(0, 1).died(0, 10, 5);   // day 1: cold = pass, fail, fail

    const SpanStats section = analyze(builder.log, {}).sections[0];

    CHECK(section.cold.total == 6);
    CHECK(section.cold.passes == 2);
    CHECK(section.daysPracticed == 2);
    CHECK(section.coldDaysMet == 0);
}

TEST_CASE("practice days are the player's own, not UTC's") {
    // 03:00 and 04:30 UTC, before the day starts at 05:00. An hour east of
    // UTC, the second is already on the next practice day.
    const auto daysPracticed = [](int tzOffsetMin) {
        LogBuilder builder;
        builder.at(3 * 60 * test::kMinute).died(0, 10);
        builder.at(4 * 60 * test::kMinute + 30 * test::kMinute).died(0, 10);
        for (auto& attempt : builder.log.attempts) attempt.tzOffsetMin = tzOffsetMin;
        return analyze(builder.log, {}).sections[0].daysPracticed;
    };

    CHECK(daysPracticed(0) == 1);
    CHECK(daysPracticed(60) == 2);
}

TEST_CASE("a day's cold attempts stay together when the time zone changes mid-session") {
    // Six attempts a minute apart around 04:00 UTC. The offset flips between
    // two hours east, where the next practice day has begun, and UTC.
    LogBuilder builder(4 * 60 * test::kMinute);
    builder.died(0, 10, 6);
    for (std::size_t i = 0; i < builder.log.attempts.size(); ++i) {
        builder.log.attempts[i].tzOffsetMin = i % 2 == 0 ? 120 : 0;
    }

    const SpanStats section = analyze(builder.log, {}).sections[0];

    CHECK(section.daysPracticed == 2);
    CHECK(section.cold.total == 6);
}

TEST_CASE("a visit that runs past midnight does not use up the next day's cold attempts") {
    // A visit from 23:00 that is still going at `laterHour` the next day, and
    // the first attempts of the evening after. The cases differ only in
    // whether the visit ran past 05:00, where the next practice day starts.
    const auto coldOfTheEveningAfter = [](int laterHour) {
        constexpr std::int64_t hour = 60 * test::kMinute;
        LogBuilder builder(23 * hour);
        builder.completed(0, 5);
        builder.at(kDay + laterHour * hour).completed(0, 5);
        const Tally before = analyze(builder.log, {}).sections[0].cold;
        builder.at(kDay + 19 * hour).died(0, 10, 3);
        const Tally after = analyze(builder.log, {}).sections[0].cold;
        return after.total - before.total;
    };

    CHECK(coldOfTheEveningAfter(1) == 3);
    CHECK(coldOfTheEveningAfter(6) == 0);
}

TEST_CASE("a new day that began with one failure is still undecided") {
    LogBuilder builder;
    builder.completed(0, 10).nextDay().completed(0, 10).nextDay().died(0, 10, 1);

    const SpanStats section = analyze(builder.log, {}).sections[0];

    CHECK(section.coldDaysMet == 2);
    CHECK(section.mastery == Mastery::Maintenance);
}

TEST_CASE("maintenance needs the cold bar on the two most recent days and a warm rate") {
    const auto build = [](bool secondDayCold) {
        LogBuilder builder;
        builder.completed(0, 10);                                   // day 0 cold: 3 of 3
        builder.nextDay();
        if (secondDayCold) builder.completed(0, 1).died(0, 10, 1).completed(0, 8);   // cold: 2 of 3
        else builder.died(0, 10, 2).completed(0, 8);                                 // cold: 1 of 3
        return analyze(builder.log, {}).sections[0];
    };

    const SpanStats kept = build(true);
    CHECK(kept.coldDaysMet == 2);
    CHECK(kept.rolling.passes >= 8);
    CHECK(kept.mastery == Mastery::Maintenance);

    const SpanStats lapsed = build(false);
    CHECK(lapsed.coldDaysMet == 0);
    CHECK(lapsed.rolling.passes == 8);
    CHECK(lapsed.mastery == Mastery::Review);
}

TEST_CASE("maintenance is entered with exactly the warm passes of the setting") {
    // Day 0 never reaches the warm bar. On day 1 the last ten attempts hold
    // eight passes, or seven.
    const auto build = [](int lateFails) {
        LogBuilder builder;
        builder.completed(0, 3).died(0, 10, 3).completed(0, 2);
        builder.nextDay().completed(0, 2).died(0, 10, lateFails).completed(0, 6);
        return analyze(builder.log, {}).sections[0];
    };

    const SpanStats atTheBar = build(2);
    REQUIRE(atTheBar.coldDaysMet == 2);
    REQUIRE(atTheBar.rolling.passes == 8);
    CHECK(atTheBar.mastery == Mastery::Maintenance);

    const SpanStats under = build(3);
    REQUIRE(under.coldDaysMet == 2);
    REQUIRE(under.rolling.passes == 7);
    CHECK(under.mastery == Mastery::Review);
}

TEST_CASE("maintenance is kept one warm pass under the bar and lost two under it") {
    LogBuilder builder;
    builder.completed(0, 10).nextDay().completed(0, 10);
    REQUIRE(analyze(builder.log, {}).sections[0].mastery == Mastery::Maintenance);

    builder.died(0, 10, 3);
    const SpanStats kept = analyze(builder.log, {}).sections[0];
    CHECK(kept.rolling.passes == 7);
    CHECK(kept.mastery == Mastery::Maintenance);

    builder.died(0, 10, 1);
    const SpanStats lost = analyze(builder.log, {}).sections[0];
    CHECK(lost.rolling.passes == 6);
    CHECK(lost.mastery == Mastery::Review);

    // Back to seven of ten is not back in maintenance: the bar to enter is eight.
    builder.completed(0, 7);
    const SpanStats notYet = analyze(builder.log, {}).sections[0];
    CHECK(notYet.rolling.passes == 7);
    CHECK(notYet.mastery == Mastery::Review);
}

TEST_CASE("maintenance and stable runs do not outlast the last pass, however low their bar") {
    Config config;
    config.warmPasses = 1;
    config.stablePasses = 1;
    LogBuilder builder;
    builder.completed(0, 10).nextDay().completed(0, 10);
    REQUIRE(analyze(builder.log, config).sections[0].mastery == Mastery::Maintenance);

    builder.died(0, 10, 10);
    const Analysis analysis = analyze(builder.log, config);
    CHECK(analysis.sections[0].rolling.passes == 0);
    CHECK(analysis.sections[0].mastery == Mastery::Review);
    CHECK_FALSE(runStability(analysis, 0, 0, config).stable);
}

TEST_CASE("a missed cold day ends maintenance whatever the warm rate") {
    LogBuilder builder;
    builder.completed(0, 10).nextDay().completed(0, 10);
    builder.nextDay().died(0, 10, 2).completed(0, 10);

    const SpanStats section = analyze(builder.log, {}).sections[0];

    CHECK(section.rolling.passes == 10);
    CHECK(section.mastery == Mastery::Review);
}

TEST_CASE("the mastery state follows from the log alone, in whatever order it holds the attempts") {
    LogBuilder builder;
    builder.completed(0, 10).nextDay().completed(0, 10).died(0, 10, 3);
    LevelLog reversed = builder.log;
    std::reverse(reversed.attempts.begin(), reversed.attempts.end());

    CHECK(analyze(builder.log, {}).sections[0].mastery == Mastery::Maintenance);
    CHECK(analyze(reversed, {}).sections[0].mastery == Mastery::Maintenance);
}

TEST_CASE("the cold attempts of recent days are those of the latest days that can be judged") {
    LogBuilder builder;
    builder.died(0, 10, 3);                              // missed
    builder.nextDay().completed(0, 1).died(0, 10, 2);    // missed
    builder.nextDay().completed(0, 3);                   // met
    builder.nextDay().completed(0, 1);                   // undecided: skipped

    const SpanStats section = analyze(builder.log, {}).sections[0];

    CHECK(section.cold.total == 10);
    CHECK(section.recentCold.passes == 4);
    CHECK(section.recentCold.total == 6);
    CHECK(section.recentColdDays.passes == 1);
    CHECK(section.recentColdDays.total == 2);
}

TEST_CASE("imported attempts are no cold attempts and no step toward acquiring") {
    // The same runs on two days, the player's own or imported with their
    // times. A source that times only some of a day's runs cannot say which
    // came first or what lay between two of them.
    const auto build = [](Source source) {
        LogBuilder builder;
        builder.completed(0, 6).nextDay().completed(0, 6);
        for (auto& attempt : builder.log.attempts) attempt.source = source;
        return builder;
    };

    const SpanStats own = analyze(build(Source::Live).log, {}).sections[0];
    CHECK(own.cold.total == 6);
    CHECK(own.coldDaysMet == 2);
    CHECK(own.attemptsToCriterion == 5);

    LogBuilder imported = build(Source::DeathTracker);
    const SpanStats history = analyze(imported.log, {}).sections[0];
    CHECK(history.all.passes == 12);
    CHECK(history.rolling.passes == 10);
    CHECK(history.daysPracticed == 2);
    CHECK(history.cold.total == 0);
    CHECK(history.coldDaysMet == 0);
    CHECK_FALSE(history.acquired());
    CHECK(history.mastery == Mastery::Acquiring);

    // The player's own attempts are judged as if the imported ones were not
    // there: the day's first three are cold, and the fifth pass acquires.
    imported.at(kDay + 60 * test::kMinute).completed(0, 5);
    const SpanStats both = analyze(imported.log, {}).sections[0];
    CHECK(both.cold.total == 3);
    CHECK(both.attemptsToCriterion == 5);
}

TEST_CASE("a day with too few cold attempts to decide is skipped, not counted against") {
    LogBuilder builder;
    builder.completed(0, 10);                 // met
    builder.nextDay().completed(0, 1);        // one pass: could still go either way
    builder.nextDay().completed(0, 10);       // met

    const SpanStats section = analyze(builder.log, {}).sections[0];

    CHECK(section.daysPracticed == 3);
    CHECK(section.coldDaysMet == 2);
}

TEST_CASE("flagged attempts are left out of every tally unless counted") {
    LogBuilder builder;
    builder.completed(0, 4);
    builder.completed(0);
    builder.last().speedhack = true;

    Config counting;
    counting.countFlagged = true;

    CHECK(analyze(builder.log, {}).sections[0].all.total == 4);
    CHECK(analyze(builder.log, counting).sections[0].all.total == 5);
}

TEST_CASE("an attempt the lab played inputs in counts toward nothing, whatever the setting") {
    LogBuilder builder;
    builder.completed(0, 4);
    builder.completed(0);
    builder.last().playback = true;
    // A start that only playback attempts use is no anchor either.
    builder.died(60, 70, 5);
    for (std::size_t i = 5; i < builder.log.attempts.size(); ++i) builder.log.attempts[i].playback = true;

    Config counting;
    counting.countFlagged = true;

    for (const Config& config : {Config{}, counting}) {
        const Analysis analysis = analyze(builder.log, config);
        CHECK(analysis.sectionCount() == 1);
        CHECK(analysis.sections[0].all.total == 4);
    }
}

TEST_CASE("an attempt on a fixed seed counts toward its anchor and toward no section statistic") {
    // Five passes from 60% make it an anchor, and the runs from the level
    // start end before it. The logs differ only in what set the seed of
    // those five.
    const auto logWith = [](SeedSource source) {
        LogBuilder builder;
        builder.died(0, 30, 4);
        builder.completed(60, 5);
        for (std::size_t i = 4; i < builder.log.attempts.size(); ++i) {
            builder.log.attempts[i].seed = {source, 77, source == SeedSource::Case ? "Left path" : ""};
        }
        return builder.log;
    };

    for (const SeedSource source : {SeedSource::Game, SeedSource::Fresh}) {
        const Analysis analysis = analyze(logWith(source), {});
        REQUIRE(analysis.sectionCount() == 2);
        CHECK(analysis.sections[1].all.total == 5);
    }
    for (const SeedSource source : {SeedSource::Kept, SeedSource::Case, SeedSource::Lab}) {
        const Analysis analysis = analyze(logWith(source), {});
        REQUIRE(analysis.sectionCount() == 2);
        CHECK(analysis.anchors[1].pct == doctest::Approx(60));
        CHECK(analysis.anchors[1].support == 5);
        CHECK(analysis.sections[1].all.total == 0);
        CHECK(analysis.sections[1].mastery == Mastery::New);
        // The runs from the level start are not on a fixed seed.
        CHECK(analysis.sections[0].all.total == 4);
    }
}

TEST_CASE("count-only history fills the imported tally and nothing else") {
    Aggregate deaths;
    deaths.startPct = 0;
    deaths.endPct = 30;
    deaths.count = 50;
    Aggregate completions = deaths;
    completions.endPct = 100;
    completions.outcome = Outcome::Completed;
    completions.count = 20;

    LevelLog log;
    log.aggregates = {deaths, completions};
    const SpanStats section = analyze(log, {}).sections[0];

    CHECK(section.imported.total == 70);
    CHECK(section.imported.passes == 20);
    CHECK(section.all.total == 0);
    CHECK(section.cold.total == 0);
    CHECK(section.mastery == Mastery::New);
}

TEST_CASE("imported counts too large to add up stop at the largest number") {
    Aggregate completions;
    completions.startPct = 0;
    completions.endPct = 100;
    completions.outcome = Outcome::Completed;
    completions.count = kMaxAggregateCount;

    LevelLog log;
    log.aggregates = {completions, completions, completions};
    const SpanStats section = analyze(log, {}).sections[0];

    CHECK(section.imported.total == INT32_MAX);
    CHECK(section.imported.passes == INT32_MAX);
}

TEST_CASE("attempts are judged in time order, whatever order the log holds them in") {
    // Five passes then five fails acquires at the fifth entry; fails first
    // would only acquire at the tenth.
    LogBuilder builder(10 * test::kMinute);
    builder.died(0, 10, 5);
    builder.at(0).completed(0, 5);

    CHECK(analyze(builder.log, {}).sections[0].attemptsToCriterion == 5);
}

TEST_CASE("a range passes only when every section in it is passed in one run") {
    LogBuilder builder;
    seedAnchors(builder);
    builder.died(40, 55);          // fails inside the range
    builder.died(40, 75);          // passes 40-70, fails 70-100
    builder.completed(40);         // passes both
    builder.aborted(40, 80);       // abort inside the range proves nothing
    builder.completed(0);          // runs into the range and passes it
    builder.died(0, 30);           // never reaches the range

    const Analysis analysis = analyze(builder.log, {});
    const SpanStats range = rangeStats(analysis, 1, 2, {});

    CHECK(range.fromPct == doctest::Approx(40));
    CHECK(range.toPct == doctest::Approx(100));
    CHECK(range.all.total == 4);
    CHECK(range.all.passes == 2);
    CHECK(range.started.total == 3);
    CHECK(range.ranIn.total == 1);
    CHECK(range.ranIn.passes == 1);
}

TEST_CASE("range pass counts agree with range statistics") {
    LogBuilder builder;
    seedAnchors(builder);
    builder.completed(0, 2).completed(40, 3).died(40, 75, 4).died(0, 50, 5).completed(70, 6);

    const Analysis analysis = analyze(builder.log, {});
    const auto passes = rangePassCounts(analysis);

    for (int first = 0; first < 3; ++first) {
        for (int last = first; last < 3; ++last) {
            CAPTURE(first);
            CAPTURE(last);
            CHECK(passes[static_cast<std::size_t>(first)][static_cast<std::size_t>(last)]
                == rangeStats(analysis, first, last, {}).all.passes);
        }
    }
}

TEST_CASE("the recent tally looks at the latest results only") {
    LogBuilder builder;
    builder.died(0, 10, 6).completed(0, 2);

    const Analysis analysis = analyze(builder.log, {});

    const Tally recent = recentTally(analysis, 0, 0, 5);
    CHECK(recent.total == 5);
    CHECK(recent.passes == 2);
}

TEST_CASE("a session analysis keeps the level's anchors and counts only that session") {
    LogBuilder builder;
    builder.died(40, 55, 5);
    builder.died(40, 75, 2);
    builder.log.attempts[5].session = "s2";
    builder.log.attempts[6].session = "s2";
    Aggregate history;
    history.startPct = 40;
    history.endPct = 50;
    history.count = 9;
    builder.log.aggregates.push_back(history);

    const Analysis session = analyzeSession(builder.log, {}, "s2");

    REQUIRE(session.sectionCount() == 2);
    CHECK(session.sections[1].all.total == 2);
    CHECK(session.sections[1].all.passes == 0);
    CHECK(session.sections[1].imported.total == 0);
    CHECK(analyze(builder.log, {}).sections[1].imported.total == 9);
}
