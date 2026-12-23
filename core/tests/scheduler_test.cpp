#include "engram/scheduler.hpp"

#include "support.hpp"

#include <doctest/doctest.h>

using namespace engram;
using test::kDay;
using test::LogBuilder;

namespace {

// Anchors at 0, 40 and 70 with no results recorded for any section. Each was
// started from in two sessions, so it stays whatever the test adds later.
LogBuilder threeSections() {
    LogBuilder builder;
    builder.aborted(40, 40, 2).aborted(70, 70, 2);
    builder.session("s2").aborted(40, 40, 1).aborted(70, 70, 1).session("s1");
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

    // With section 2 strong, section 3 is the weak one, and the other way round.
    CHECK(next(build(true), SchedulerMode::Interleaved, config, kDay).startAnchor == 2);
    CHECK(next(build(false), SchedulerMode::Interleaved, config, kDay).startAnchor == 1);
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

    // Section 1 was last practised on day 0, section 2 on day 20.
    CHECK(next(builder, SchedulerMode::Interleaved, config, 21 * kDay).startAnchor == 0);
}

TEST_CASE("interleaved review treats a section never practised as overdue and unproven") {
    // Section 2 was practised a moment ago and passes cold; section 1 has no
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

TEST_CASE("the backward chain starts at the last anchor and moves back when stable") {
    LogBuilder builder = threeSections();
    const Recommendation first = next(builder, SchedulerMode::BackwardChain);
    CHECK(first.startAnchor == 2);
    CHECK(first.endBoundary == 3);
    CHECK(first.endPct == doctest::Approx(100));

    builder.completed(70, 2);
    CHECK(next(builder, SchedulerMode::BackwardChain).startAnchor == 2);

    builder.completed(70, 1);
    const Recommendation second = next(builder, SchedulerMode::BackwardChain);
    CHECK(second.startAnchor == 1);
    CHECK(second.endBoundary == 3);

    builder.completed(40, 3);
    CHECK(next(builder, SchedulerMode::BackwardChain).startAnchor == 0);

    builder.completed(0, 3);
    CHECK(next(builder, SchedulerMode::BackwardChain).complete);
}

TEST_CASE("the backward chain steps forward again when the run stops being stable") {
    LogBuilder builder = threeSections();
    builder.completed(70, 3);
    REQUIRE(next(builder, SchedulerMode::BackwardChain).startAnchor == 1);

    builder.died(70, 80, 3);     // three of the last five runs from 70% now fail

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
