#include "engram/text.hpp"

#include "support.hpp"

#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <string>

using namespace engram;

namespace {

// Anchors at 0, 40 and 70 percent.
Analysis threeAnchors(const Config& config) {
    test::LogBuilder builder;
    builder.died(0, 10, 3).died(40, 50, 3).died(70.25, 80, 3);
    return analyze(builder.log, config);
}

} // namespace

TEST_CASE("percents drop a zero decimal") {
    CHECK(formatPct(0) == "0%");
    CHECK(formatPct(62.44) == "62.4%");
    CHECK(formatPct(62.96) == "63%");
    CHECK(formatPct(100) == "100%");
    CHECK(formatPct(-0.04) == "0%");
}

TEST_CASE("the headline names the anchor to start from and where to play to") {
    const Config config;
    const Analysis analysis = threeAnchors(config);
    REQUIRE(analysis.anchors.size() == 3);

    Recommendation recommendation;
    recommendation.startAnchor = 2;
    recommendation.startPct = analysis.anchors[2].pct;
    recommendation.endPct = 100;

    CHECK(headline(analysis, recommendation) == "Start at 70.3% (anchor 3 of 3) and play to 100%.");
}

TEST_CASE("the practice label says to move, or to stay when already there") {
    const Config config;
    const Analysis analysis = threeAnchors(config);

    Recommendation recommendation;
    recommendation.startAnchor = 1;
    recommendation.startPct = analysis.anchors[1].pct;

    CHECK(practiceLabel(analysis, recommendation, 70.25, config, {}) == "Engram: go to 40% (anchor 2 of 3)");
    CHECK(practiceLabel(analysis, recommendation, 40.1, config, {}) == "Engram: stay at 40% (anchor 2 of 3)");
    // A spawn that is no anchor yet is not the target either.
    CHECK(practiceLabel(analysis, recommendation, 55, config, {}) == "Engram: go to 40% (anchor 2 of 3)");
}

TEST_CASE("an input is named by what it does, and by button and player when they are not the first") {
    CHECK(clickName({true, 1, 1}) == "Press");
    CHECK(clickName({false, 1, 1}) == "Release");
    CHECK(clickName({true, 2, 1}) == "Press left");
    CHECK(clickName({false, 3, 1}) == "Release right");
    CHECK(clickName({true, 1, 2}) == "P2 press");
    CHECK(clickName({false, 3, 2}) == "P2 release right");
}

TEST_CASE("an offset reads as a time early or late where the x speed is known") {
    // 300 units a second: 3 units are 10 ms.
    CHECK(formatOffset(3, 300) == "10 ms late");
    CHECK(formatOffset(-1.8, 300) == "6 ms early");
    CHECK(formatOffset(0.1, 300) == "On time");
    CHECK(formatOffset(-1.52, 0) == "1.5 units early");
    CHECK(formatOffset(0.01, 0) == "On time");
    CHECK(formatSpan(7.2, 300) == "24 ms");
    CHECK(formatSpan(7.5, 0) == "7.5 units");
}

TEST_CASE("the totals count the player's own attempts and name the others apart") {
    const Config config;
    test::LogBuilder builder;
    builder.died(0, 10, 3).died(40, 50, 3);
    const Analysis analysis = analyze(builder.log, config);
    REQUIRE(analysis.anchors.size() == 2);

    LevelLog log = builder.log;
    CHECK(totalsLine(analysis, log, config, 0, 0) == "2 anchors    6 attempts");

    // Two of the six were the lab's, one of them flagged, which the lab's
    // are not named for. One of the rest was flagged, and one was imported,
    // as were the four runs of an aggregate.
    log.attempts[0].playback = true;
    log.attempts[0].speedhack = true;
    log.attempts[1].playback = true;
    log.attempts[2].noclip = true;
    log.attempts[3].source = Source::GdNative;
    Aggregate aggregate;
    aggregate.count = 4;
    log.aggregates.push_back(aggregate);

    CHECK(totalsLine(analysis, log, config, 0, 0)
          == "2 anchors    3 attempts    1 flagged (not counted)    5 imported runs    2 lab replays");

    Config counting;
    counting.countFlagged = true;
    log.attempts[1].playback = false;
    CHECK(totalsLine(analysis, log, counting, 0, 2)
          == "2 anchors    4 attempts    1 flagged    5 imported runs    1 lab replay    2 not saved");
}

TEST_CASE("the totals name the attempts on a fixed seed") {
    test::LogBuilder builder;
    builder.completed(0, 4);
    const Analysis analysis = analyze(builder.log, {});
    LevelLog log = builder.log;
    log.attempts[0].seed.source = SeedSource::Kept;
    log.attempts[1].seed.source = SeedSource::Case;
    // A new seed at every attempt is the level as the game deals it.
    log.attempts[2].seed.source = SeedSource::Fresh;

    CHECK(totalsLine(analysis, log, {}, 0, 0) == "1 anchor    4 attempts    2 on a fixed seed");
}

TEST_CASE("the totals name the attempts recorded on another version of the level") {
    test::LogBuilder builder;
    builder.completed(0, 5);
    const Analysis analysis = analyze(builder.log, {});
    LevelLog log = builder.log;
    log.attempts[0].levelVersion = 1;
    log.attempts[1].levelVersion = 1;
    log.attempts[2].levelVersion = 2;
    // The lab's own, and one whose version was not recorded.
    log.attempts[3].levelVersion = 1;
    log.attempts[3].playback = true;

    CHECK(totalsLine(analysis, log, {}, 2, 0) == "1 anchor    4 attempts    2 on another version    1 lab replay");
    // A level without a version cannot be compared.
    CHECK(totalsLine(analysis, log, {}, 0, 0) == "1 anchor    4 attempts    1 lab replay");
}

TEST_CASE("the panel says when the file of tracked levels was not taken in") {
    const auto directory = test::scratchDirectory() / "text-prefs";
    CHECK(trackingOffNote(PrefsStore::load(directory / "missing.json"))
          == "Tracking is off for this level.\nEngram logs nothing and shows nothing while you play it.");

    std::filesystem::create_directories(directory / "unreadable.json");
    CHECK(trackingOffNote(PrefsStore::load(directory / "unreadable.json")).starts_with("Engram could not read"));

    std::ofstream(directory / "damaged.json") << "x";
    const PrefsStore damaged = PrefsStore::load(directory / "damaged.json");
    CHECK(trackingOffNote(damaged).starts_with("Engram could not understand"));
}

TEST_CASE("the practice label names a seed the player fixed") {
    test::LogBuilder builder;
    builder.completed(0, 4);
    const Config config;
    const Analysis analysis = analyze(builder.log, config);
    const Recommendation recommendation = recommend(analysis, SchedulerMode::Blocked, config, 0);
    const std::string plain = practiceLabel(analysis, recommendation, 0, config, {});

    CHECK(practiceLabel(analysis, recommendation, 0, config, {SeedSource::Kept, 7, {}}) == plain + " - kept seed");
    CHECK(practiceLabel(analysis, recommendation, 0, config, {SeedSource::Case, 7, "Left path"})
          == plain + " - case Left path");
    for (const SeedSource source : {SeedSource::Game, SeedSource::Fresh, SeedSource::Lab}) {
        CHECK(practiceLabel(analysis, recommendation, 0, config, {source, 7, {}}) == plain);
    }
}

TEST_CASE("the panel says what the seed option does") {
    SeedBook book;
    CHECK(seedOptionSummary(book) == "Engram leaves the seed to the game.");
    book.useFresh();
    CHECK(seedOptionSummary(book) == "Every attempt in practice mode starts from a new random seed.");
    book.keep(1'234);
    CHECK(seedOptionSummary(book) == "Every attempt in practice mode starts from seed 1234.");
    REQUIRE(book.addCase("Left path", 12.34, 5) == CaseError::None);
    REQUIRE(book.useCase("Left path"));
    CHECK(seedOptionSummary(book)
          == "Attempts in practice mode that start at 12.3% start from the seed of \"Left path\".");
}

TEST_CASE("the panel says what is known of the attempt's seed") {
    SeedBook book;
    const AttemptSeed dealt{SeedSource::Game, 42, {}};
    const AttemptSeed unread;

    CHECK(attemptSeedSummary(book, nullptr, 0, false, 0.3)
          == "Start an attempt in practice mode to keep its seed or save it as a case.");
    CHECK(attemptSeedSummary(book, &unread, 0, false, 0.3)
          == "This attempt started outside practice mode, so Engram did not read its seed.");
    CHECK(attemptSeedSummary(book, &dealt, 12.34, false, 0.3)
          == "This attempt started at 12.3% from seed 42, the game's own.");
    CHECK(attemptSeedSummary(book, &dealt, 12.34, true, 0.3)
          == "The lab sets the seed for its replays until it is done.");

    // A selected case that the attempt did not start at is named: the two
    // differ only in where the attempt started.
    REQUIRE(book.addCase("Left path", 40, 5) == CaseError::None);
    REQUIRE(book.useCase("Left path"));
    const AttemptSeed onCase{SeedSource::Case, 5, "Left path"};
    CHECK(attemptSeedSummary(book, &onCase, 40.1, false, 0.3)
          == "This attempt started at 40.1% from seed 5, of \"Left path\".");
    CHECK(attemptSeedSummary(book, &dealt, 12, false, 0.3)
          == "This attempt started at 12% from seed 42, the game's own. The case is for starts at 40%.");
}

TEST_CASE("the seeds page says first that a level's seeds file was not taken in") {
    // A book that was never loaded saves nowhere, as one whose file could
    // not be read does.
    SeedBook unsaved;
    CHECK(seedNote(unsaved).find("could not read") != std::string::npos);

    const auto dir = test::scratchDirectory() / "text-seeds";
    std::filesystem::remove_all(dir);
    SeedBook book = SeedBook::load(dir / "seeds.json");
    const std::string plain = seedNote(book);
    CHECK(plain.find("could not") == std::string::npos);
    // A seed in use is told what it cannot promise and what its attempts
    // are left out of.
    book.keep(7);
    CHECK(seedNote(book) != plain);
    CHECK(seedNote(book).find("count toward no section or click statistic") != std::string::npos);

    std::filesystem::create_directories(dir);
    std::ofstream(dir / "seeds.json", std::ios::binary) << "not a seeds file";
    CHECK(seedNote(SeedBook::load(dir / "seeds.json")).find("seeds.json.corrupt") != std::string::npos);
}

TEST_CASE("a death breakdown names only what happened") {
    DeathTally deaths;
    deaths.late = 9;
    deaths.early = 2;
    deaths.inRange = 1;

    CHECK(deathBreakdown(deaths) == "9 late, 2 early, 1 in range");
    // A run that was dead before a late press looks like one without it.
    deaths.missing = 3;
    CHECK(deathBreakdown(deaths) == "9 late, 2 early, 3 missing or too late, 1 in range");
    CHECK(deathBreakdown({}).empty());
}
