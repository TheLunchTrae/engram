#include "engram/scheduler.hpp"

#include "support.hpp"

#include <doctest/doctest.h>

using namespace engram;
using test::kDay;
using test::LogBuilder;

namespace {

// Anchors at 0, 40 and 70 with no results recorded for any section. Each was
// started from in three sessions, so it stays whatever the test adds later.
LogBuilder threeSections() {
    LogBuilder builder;
    for (const char* visit : {"s3", "s2", "s1"}) builder.session(visit).aborted(40, 40, 1).aborted(70, 70, 1);
    return builder;
}

Recommendation next(const LogBuilder& builder, SchedulerMode mode, const Config& config = {},
                    std::int64_t nowMs = 30 * kDay) {
    return recommend(analyze(builder.log, config), mode, config, nowMs);
}

} // namespace

TEST_CASE("scheduler mode names round-trip") {
    for (const auto mode : {SchedulerMode::Blocked, SchedulerMode::Interleaved,
                            SchedulerMode::BackwardChain, SchedulerMode::GrowingWindows}) {
        CHECK(schedulerModeFromString(nameOf(mode)) == mode);
    }
    CHECK_FALSE(schedulerModeFromString("random").has_value());
}

TEST_CASE("blocked practice stays on the first section that is not acquired") {
    LogBuilder builder = threeSections();
    const Recommendation fresh = next(builder, SchedulerMode::Blocked);
    CHECK(fresh.startAnchor == 0);
    CHECK(fresh.endBoundary == 1);
    CHECK(fresh.endPct == doctest::Approx(40));

    builder.died(0, 45, 4);                  // four passes of section 1: not acquired yet
    CHECK(next(builder, SchedulerMode::Blocked).startAnchor == 0);

    builder.died(0, 45, 1);                  // the fifth acquires it
    const Recommendation moved = next(builder, SchedulerMode::Blocked);
    CHECK(moved.startAnchor == 1);
    CHECK(moved.endBoundary == 2);
    CHECK_FALSE(moved.complete);
}

TEST_CASE("blocked practice comes back to an acquired section that stopped passing") {
    // Section 1 was acquired with five passes. It keeps Blocked while fewer
    // than five of its last ten attempts pass.
    LogBuilder builder = threeSections();
    builder.died(0, 45, 5).died(0, 10, 5);
    CHECK(next(builder, SchedulerMode::Blocked).startAnchor == 1);

    builder.died(0, 10, 1);
    const Recommendation back = next(builder, SchedulerMode::Blocked);
    CHECK(back.startAnchor == 0);
    CHECK(back.reason == "Section 1 is acquired, but only 4 of its last 10 attempts passed: it needs 5.");
}

TEST_CASE("blocked practice returns to an acquired section that is not in maintenance") {
    // Section 1 is acquired on one day only; section 2 reaches maintenance.
    LogBuilder builder;
    builder.aborted(50, 50, 3);
    builder.completed(50, 10).died(0, 55, 5);
    builder.nextDay().completed(50, 10);

    const Recommendation next = ::next(builder, SchedulerMode::Blocked);

    CHECK(next.startAnchor == 0);
    CHECK(next.endBoundary == 1);
    CHECK_FALSE(next.complete);
}

TEST_CASE("blocked practice turns to full runs once every section is in maintenance") {
    LogBuilder builder;
    builder.completed(0, 10).nextDay().completed(0, 10);

    const Recommendation done = next(builder, SchedulerMode::Blocked);

    CHECK(done.complete);
    CHECK(done.startAnchor == 0);
    CHECK(done.endPct == doctest::Approx(100));
}

TEST_CASE("full runs go from the level start to its end on a level with anchors") {
    LogBuilder builder = threeSections();
    builder.completed(0);

    const Recommendation done = next(builder, SchedulerMode::GrowingWindows);

    REQUIRE(done.complete);
    CHECK(done.startAnchor == 0);
    CHECK(done.endBoundary == 3);
    CHECK(done.endPct == doctest::Approx(100));
}

TEST_CASE("blocked practice says what kept a section out of maintenance") {
    // Ten days that hold cold, then a day that begins with two fails: the
    // tally over all days and the warm rate both look fine, and the day that
    // was judged is what the reason has to show.
    LogBuilder builder;
    for (int day = 0; day < 10; ++day) builder.completed(0, 3).nextDay();
    builder.died(0, 10, 2).completed(0, 12);

    const Recommendation asked = next(builder, SchedulerMode::Blocked);

    CHECK(asked.reason == "Section 1 is acquired but not in maintenance: cold held on 1 of the last 2 judged days"
                          " (2 needed), warm 10 of 10 (8 needed).");
}

TEST_CASE("the reasons count sections, passes and attempts the way the panel does") {
    LogBuilder builder = threeSections();
    CHECK(next(builder, SchedulerMode::Blocked).reason == "Section 1 is new.");

    builder.died(70, 80, 2).completed(70, 1);
    CHECK(next(builder, SchedulerMode::BackwardChain).reason
          == "Runs from 70.0% to the end are not stable yet: 1 of the last 3, 6 needed.");
    CHECK(next(builder, SchedulerMode::GrowingWindows).reason
          == "Stage 1 of 3: a window of 1 section, passed 0 of 1 times.");

    builder.died(0, 10, 1);
    CHECK(next(builder, SchedulerMode::Blocked).reason
          == "Section 1 is not acquired yet: it needs 5 passes in 10 attempts.");
}

TEST_CASE("interleaved review says how long ago a section was practiced, in days or in attempts") {
    LogBuilder builder;
    builder.died(0, 10, 2).completed(0, 1);
    CHECK(next(builder, SchedulerMode::Interleaved, {}, kDay).reason
          == "Section 1: cold 1 of 3 on recent days, last practiced 1.0 days ago.");

    // Section 2 was started from twelve attempts ago, a few minutes back.
    LogBuilder visit;
    visit.aborted(50, 50, 3);
    visit.died(50, 60, 3).died(0, 10, 12);
    Config config;
    config.interleaveRun = 0;
    CHECK(next(visit, SchedulerMode::Interleaved, config, 20 * test::kMinute).reason
          == "Section 2: cold 0 of 3 on recent days, last practiced 12 attempts ago.");
}

TEST_CASE("interleaved review prefers the section with the lower cold rate") {
    Config config;
    config.interleaveRun = 0;
    const auto build = [](bool middleStrong) {
        LogBuilder builder = threeSections();
        // The same number of attempts at the same times on sections 2 and 3;
        // only which of them passes differs.
        for (int i = 0; i < 3; ++i) {
            if (middleStrong) builder.died(40, 75).died(70, 80);
            else builder.died(40, 50).completed(70);
        }
        builder.completed(0, 3);
        return builder;
    };

    // With section 2 strong, section 3 is the weak one, and the other way around.
    CHECK(next(build(true), SchedulerMode::Interleaved, config, kDay).startAnchor == 2);
    CHECK(next(build(false), SchedulerMode::Interleaved, config, kDay).startAnchor == 1);
}

TEST_CASE("interleaved review reads the cold rate of recent days, not of all time") {
    // Section 2 failed cold for ten days and has passed cold for two;
    // section 3 the other way around. In the other case both keep doing what
    // they did, so all time and the recent days agree.
    const auto pick = [](bool turnedAround) {
        Config config;
        config.interleaveRun = 0;
        config.weightRecency = 0;
        config.weightEnd = 0;
        LogBuilder builder = threeSections();
        for (int day = 0; day < 12; ++day) {
            const bool section2Passes = turnedAround && day >= 10;
            for (int i = 0; i < 3; ++i) {
                if (section2Passes) builder.aborted(40, 71).died(70, 80);
                else builder.died(40, 50).completed(70);
            }
            builder.nextDay();
        }
        return next(builder, SchedulerMode::Interleaved, config, 12 * kDay).startAnchor;
    };

    CHECK(pick(false) == 1);
    CHECK(pick(true) == 2);
}

TEST_CASE("interleaved review weighs a section's position by where it ends") {
    // Section 1 ends at 90% and passes 2 of 3 cold; section 2 ends at 100%
    // and passes 3 of 3. By their starts, 0% and 90%, section 2 would win.
    LogBuilder builder;
    builder.aborted(90, 90, 3);
    builder.died(0, 10, 1).aborted(0, 95, 2).completed(90, 3);
    Config config;
    config.interleaveRun = 0;
    config.weightRecency = 0;

    CHECK(next(builder, SchedulerMode::Interleaved, config).startAnchor == 0);
}

TEST_CASE("interleaved review prefers the section left longest") {
    Config config;
    config.interleaveRun = 0;
    config.weightEnd = 0;
    LogBuilder builder;
    builder.aborted(50, 50, 3);
    builder.completed(0, 3);                       // both sections pass cold on day 0
    builder.at(20 * kDay).died(50, 100, 0);
    for (int i = 0; i < 3; ++i) builder.log.attempts.push_back(test::run(50, 100, Outcome::Completed, 20 * kDay + i));

    // Section 1 was last practiced on day 0, section 2 on day 20.
    CHECK(next(builder, SchedulerMode::Interleaved, config, 21 * kDay).startAnchor == 0);
}

TEST_CASE("interleaved review treats a section never practiced as overdue and unproven") {
    // Section 2 was practiced a moment ago and passes cold; section 1 has no
    // results. Ties go to the later section, so each weight on its own has to
    // be what picks section 1.
    LogBuilder builder;
    builder.completed(50, 3);
    const auto pick = [&](double weightCold, double weightRecency) {
        Config config;
        config.interleaveRun = 0;
        config.weightEnd = 0;
        config.weightCold = weightCold;
        config.weightRecency = weightRecency;
        return ::next(builder, SchedulerMode::Interleaved, config, 10 * test::kMinute).startAnchor;
    };

    CHECK(pick(1, 0) == 0);
    CHECK(pick(0, 1) == 0);
}

TEST_CASE("a negative weight counts as none") {
    // Without results every section weighs the same and the last one wins.
    // A weight below zero must not turn "near the end" into "near the start".
    Config config;
    config.interleaveRun = 0;
    config.weightCold = 0;
    config.weightRecency = 0;
    config.weightEnd = -5;

    CHECK(next(threeSections(), SchedulerMode::Interleaved, config).startAnchor == 2);
}

TEST_CASE("interleaved review breaks ties toward the end of the level") {
    Config config;
    config.interleaveRun = 0;
    const LogBuilder builder = threeSections();

    CHECK(next(builder, SchedulerMode::Interleaved, config).startAnchor == 2);
}

TEST_CASE("interleaved review moves on after a run of attempts on one section") {
    Config config;
    config.interleaveRun = 3;
    LogBuilder builder = threeSections();
    builder.died(40, 50).died(70, 80, 2);
    const int beforeRun = next(builder, SchedulerMode::Interleaved, config).startAnchor;
    builder.died(70, 80, 1);
    const int afterRun = next(builder, SchedulerMode::Interleaved, config).startAnchor;

    CHECK(beforeRun == 2);
    CHECK(afterRun != 2);
}

TEST_CASE("only a run of starts on one section makes interleaved review move on") {
    Config config;
    config.interleaveRun = 3;

    SUBCASE("starts on different sections are no run") {
        LogBuilder builder = threeSections();
        builder.died(70, 80, 1).died(40, 50, 1).died(70, 80, 1);
        CHECK(next(builder, SchedulerMode::Interleaved, config).startAnchor == 2);
    }
    SUBCASE("fewer starts than the setting are no run") {
        // The anchor at 50% comes from imported counts, so that the two
        // deaths are the only starts the log holds.
        LogBuilder builder;
        Aggregate history;
        history.startPct = 50;
        history.endPct = 60;
        history.pctResolution = 0;
        history.count = 5;
        builder.log.aggregates.push_back(history);
        builder.died(50, 60, 2);
        CHECK(next(builder, SchedulerMode::Interleaved, config).startAnchor == 1);
    }
    SUBCASE("an attempt that ran in to a section did not start on it") {
        LogBuilder builder = threeSections();
        builder.died(56, 80).died(60, 80).died(64, 80);
        CHECK(next(builder, SchedulerMode::Interleaved, config).startAnchor == 2);
    }
    SUBCASE("a level of one section has nowhere to move on to") {
        LogBuilder builder;
        builder.died(0, 10, 3);
        CHECK(next(builder, SchedulerMode::Interleaved, config).reason.starts_with("Section 1: "));
    }
}

TEST_CASE("interleaved review comes back to every section within one visit") {
    // Three sections that all fail cold and were all practiced today. The
    // player starts where the recommendation says and dies in that section,
    // one attempt a minute.
    LogBuilder builder = threeSections();
    builder.died(0, 10, 3).died(40, 50, 3).died(70, 80, 3);
    int starts[3] = {0, 0, 0};
    for (int attempt = 0; attempt < 24; ++attempt) {
        const std::int64_t now = builder.log.attempts.back().timeMs + test::kMinute;
        const Recommendation asked = next(builder, SchedulerMode::Interleaved, {}, now);
        ++starts[asked.startAnchor];
        builder.died(asked.startPct, asked.startPct + 5);
    }

    CHECK(starts[0] >= 4);
    CHECK(starts[1] >= 4);
    CHECK(starts[2] >= 4);
}

TEST_CASE("the user guide's example of interleaved review is what the schedule does") {
    // docs/user/engram/schedules.md: sections that end at 22%, 47% and 100%.
    // Section 3 passed 4 of 6 cold and was last practiced four days ago.
    // Sections 1 and 2 passed 5 of 6 and 1 of 6 cold, yesterday and today,
    // section 2 last.
    constexpr std::int64_t evening = 19 * 60 * test::kMinute;
    LogBuilder builder;
    for (const char* visit : {"s1", "s2", "s3"}) builder.session(visit).aborted(22, 22, 1).aborted(47, 47, 1);
    for (int day : {3, 4}) builder.at(day * kDay + evening).completed(47, 2).died(47, 60, 1);
    builder.at(7 * kDay + evening).aborted(0, 25, 3).died(22, 30, 2).aborted(22, 50, 1);
    builder.at(8 * kDay + evening).aborted(0, 25, 2).died(0, 10, 1).died(22, 30, 3);
    const auto ask = [&] {
        const std::int64_t now = builder.log.attempts.back().timeMs + test::kMinute;
        return next(builder, SchedulerMode::Interleaved, {}, now);
    };

    const Recommendation first = ask();
    CHECK(first.startAnchor == 2);
    CHECK(first.reason == "Section 3: cold 4 of 6 on recent days, last practiced 4.0 days ago.");

    // One attempt makes section 3 fresh, whether it passes or fails. Section
    // 2 is asked for three times in a row and then left out once.
    builder.at(builder.log.attempts.back().timeMs + test::kMinute).died(47, 60, 1);
    for (int attempt = 0; attempt < 3; ++attempt) {
        CHECK(ask().startAnchor == 1);
        builder.died(22, 30, 1);
    }
    CHECK(ask().startAnchor != 1);
}

TEST_CASE("the backward chain starts at the last anchor and moves back when stable") {
    LogBuilder builder = threeSections();
    const Recommendation first = next(builder, SchedulerMode::BackwardChain);
    CHECK(first.startAnchor == 2);
    CHECK(first.endBoundary == 3);
    CHECK(first.endPct == doctest::Approx(100));

    builder.completed(70, 5);
    CHECK(next(builder, SchedulerMode::BackwardChain).startAnchor == 2);

    builder.completed(70, 1);
    const Recommendation second = next(builder, SchedulerMode::BackwardChain);
    CHECK(second.startAnchor == 1);
    CHECK(second.endBoundary == 3);

    builder.completed(40, 6);
    CHECK(next(builder, SchedulerMode::BackwardChain).startAnchor == 0);

    builder.completed(0, 6);
    CHECK(next(builder, SchedulerMode::BackwardChain).complete);
}

TEST_CASE("the backward chain judges the run to the end, not the start's own section") {
    LogBuilder builder = threeSections();
    // Six runs from 40% pass 40 to 70 and die after it; then 70% is stable.
    builder.died(40, 75, 6).completed(70, 6);

    CHECK(next(builder, SchedulerMode::BackwardChain).startAnchor == 1);
}

TEST_CASE("a stable run stays stable one pass under the bar and steps forward two under it") {
    LogBuilder builder = threeSections();
    builder.completed(70, 6);
    REQUIRE(next(builder, SchedulerMode::BackwardChain).startAnchor == 1);

    builder.died(70, 80, 5);     // five of the last ten runs from 70% pass
    CHECK(next(builder, SchedulerMode::BackwardChain).startAnchor == 1);

    builder.died(70, 80, 1);     // four of the last ten
    CHECK(next(builder, SchedulerMode::BackwardChain).startAnchor == 2);
}

TEST_CASE("five passes in ten runs do not make a run stable that was not stable before") {
    LogBuilder builder = threeSections();
    builder.died(70, 80, 5).completed(70, 5);

    CHECK(next(builder, SchedulerMode::BackwardChain).startAnchor == 2);
}

TEST_CASE("growing windows work through each stage before widening") {
    LogBuilder builder = threeSections();
    const auto window = [&] {
        const Recommendation r = next(builder, SchedulerMode::GrowingWindows);
        return std::pair{r.startAnchor, r.endBoundary};
    };

    CHECK(window() == std::pair{0, 1});
    builder.died(0, 45);
    CHECK(window() == std::pair{1, 2});
    builder.died(40, 75);
    CHECK(window() == std::pair{2, 3});
    builder.completed(70);
    CHECK(window() == std::pair{0, 2});     // stage 2: two sections at a time
    builder.died(0, 75);
    CHECK(window() == std::pair{1, 3});
    builder.completed(40);
    CHECK(window() == std::pair{0, 3});     // stage 3: the whole level
    builder.completed(0);
    CHECK(next(builder, SchedulerMode::GrowingWindows).complete);
}

TEST_CASE("one long run clears every window it covers") {
    LogBuilder builder = threeSections();
    builder.completed(0);

    CHECK(next(builder, SchedulerMode::GrowingWindows).complete);
}

TEST_CASE("growing windows can ask for more than one pass") {
    Config config;
    config.windowPasses = 2;
    LogBuilder builder = threeSections();
    builder.died(0, 45);

    CHECK(next(builder, SchedulerMode::GrowingWindows, config).startAnchor == 0);
    builder.died(0, 45);
    CHECK(next(builder, SchedulerMode::GrowingWindows, config).startAnchor == 1);
}

TEST_CASE("a level with no anchors is one section in every mode") {
    const LogBuilder builder;
    for (const auto mode : {SchedulerMode::Blocked, SchedulerMode::Interleaved,
                            SchedulerMode::BackwardChain, SchedulerMode::GrowingWindows}) {
        const Recommendation r = next(builder, mode);
        CHECK(r.startAnchor == 0);
        CHECK(r.endBoundary == 1);
        CHECK(r.endPct == doctest::Approx(100));
    }
}
