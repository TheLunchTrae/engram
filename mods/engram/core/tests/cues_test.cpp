#include "engram/cues.hpp"
#include "engram/file.hpp"

#include "engram/analysis.hpp"
#include "engram/patterns.hpp"
#include "engram/speed.hpp"

#include "support.hpp"

#include <doctest/doctest.h>

#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <utility>
#include <vector>

using namespace engram;

namespace {

std::filesystem::path scratchFile(const char* name) {
    const auto dir = test::scratchDirectory() / "cues" / name;
    std::filesystem::remove_all(dir);
    return dir / "lab.json";
}

ClickStat stat(bool push, double low, double high, bool killer) {
    ClickStat click;
    click.kind = {push, 1, 1};
    click.lowX = low;
    click.highX = high;
    click.centerX = (low + high) / 2;
    click.killer = killer;
    return click;
}

// One ready section whose most used pattern has a killer press from 100 to
// 108 and a release that kills nobody.
ClickAnalysis oneKiller() {
    ClickPattern pattern;
    pattern.clicks = {stat(true, 100, 108, true), stat(false, 130, 138, false)};
    SectionClicks section;
    section.section = 2;
    section.state = ClickState::Ready;
    section.patterns = {pattern};
    ClickAnalysis analysis;
    analysis.sections = {section};
    return analysis;
}

// A click from `low` to `high` that the player tags.
ClickStat tagged(ClickKind kind, double low, double high) {
    ClickStat click;
    click.kind = kind;
    click.lowX = low;
    click.highX = high;
    click.centerX = (low + high) / 2;
    return click;
}

// How far a start can be from its anchor, and where the section starts in
// every test that is about one section.
constexpr double kTolerance = 0.3;
constexpr double kStart = 40;

bool tag(LabNotes& store, std::span<const ClickStat> clicks, std::size_t click, CueSense sense) {
    return store.tag(kStart, kTolerance, clicks, click, sense);
}

// Tags a click, and reads its tag, as the only click of its pattern.
bool tagAlone(LabNotes& store, const ClickStat& click, CueSense sense) {
    return tag(store, std::span(&click, 1), 0, sense);
}

CueSense senseAlone(const ClickStat& click, const LabNotes& store) {
    return cueSenseOf(std::span(&click, 1), 0, store.cueTags());
}

// The tag a click shows in the section that starts at `anchorPct`.
CueSense senseIn(double anchorPct, std::span<const ClickStat> clicks, std::size_t click, const LabNotes& store) {
    const std::vector<CueTag> own = sectionTags(store.cueTags(), anchorPct, kTolerance);
    return cueSenseOf(clicks, click, own);
}

LabTiming timing(bool push, double baselineX, double x, std::int64_t timeMs) {
    LabTiming result;
    result.kind = {push, 1, 1};
    result.baselineX = baselineX;
    result.x = x;
    result.lowX = x - 2;
    result.highX = x + 2;
    result.timeMs = timeMs;
    return result;
}

} // namespace

TEST_CASE("without lab timings a cue stands at the center of the player's own surviving timings") {
    const std::vector<Cue> cues = planCues(oneKiller(), {});

    // The release kills nobody and gets no cue.
    REQUIRE(cues.size() == 1);
    CHECK(cues[0].section == 2);
    CHECK(cues[0].kind == ClickKind{true, 1, 1});
    CHECK(cues[0].x == 104);
    CHECK_FALSE(cues[0].fromLab);
}

TEST_CASE("a cue moves to the newest lab timing for its click") {
    const std::vector<LabTiming> timings = {
        timing(true, 105, 101.5, 20),
        timing(true, 103, 99, 10),      // older
        timing(false, 105, 90, 30),     // a release
        timing(true, 300, 80, 40),      // another press of the level
    };

    const std::vector<Cue> cues = planCues(oneKiller(), timings);

    REQUIRE(cues.size() == 1);
    CHECK(cues[0].x == 101.5);
    CHECK(cues[0].fromLab);
}

TEST_CASE("a cue names its click's place in the pattern") {
    ClickAnalysis analysis = oneKiller();
    analysis.sections[0].patterns[0].clicks[0].killer = false;
    analysis.sections[0].patterns[0].clicks[1].killer = true;

    const std::vector<Cue> cues = planCues(analysis, {});

    REQUIRE(cues.size() == 1);
    CHECK(cues[0].click == 1);
    CHECK_FALSE(cues[0].kind.push);
}

TEST_CASE("cues are for ready sections and their most used pattern only") {
    ClickAnalysis analysis = oneKiller();
    ClickPattern rare;
    rare.clicks = {stat(true, 400, 408, true)};
    analysis.sections[0].patterns.push_back(rare);
    SectionClicks waiting;
    waiting.section = 3;
    waiting.state = ClickState::TooFewPasses;
    analysis.sections.push_back(waiting);

    CHECK(planCues(analysis, {}).size() == 1);
}

// Of 100 attempts in a row, the ones on which a section with this recent
// record shows its cue.
std::vector<int> attemptsWithCue(int passes, int total, const Config& config) {
    Analysis analysis;
    analysis.sections.resize(1);
    analysis.sections[0].rolling = {passes, total};
    const std::vector<Cue> cues = {{0, 0, {true, 1, 1}, 100, false}};
    std::vector<int> shown;
    for (int attempt = 0; attempt < 100; ++attempt) {
        if (!cuesForAttempt(cues, analysis, config, attempt).empty()) shown.push_back(attempt);
    }
    return shown;
}

TEST_CASE("cues fade as the section's pass rate rises") {
    Config config;
    config.cueFadeFrom = 0.3;
    config.cueFadeTo = 0.8;

    CHECK(attemptsWithCue(0, 20, config).size() == 100);
    CHECK(attemptsWithCue(6, 20, config).size() == 100);
    CHECK(attemptsWithCue(11, 20, config).size() == 50);
    CHECK(attemptsWithCue(16, 20, config).empty());
    CHECK(attemptsWithCue(20, 20, config).empty());

    // Thresholds the wrong way around still give a share between 0 and 1.
    config.cueFadeTo = 0.2;
    CHECK(attemptsWithCue(5, 20, config).size() == 100);
    CHECK(attemptsWithCue(10, 20, config).empty());
}

TEST_CASE("a share of the attempts shows cues, spread evenly") {
    Config config;
    config.cueFadeFrom = 0.3;
    config.cueFadeTo = 0.8;

    // A pass rate of 0.675 leaves a quarter of the attempts with cues.
    const std::vector<int> shown = attemptsWithCue(27, 40, config);
    REQUIRE(shown.size() == 25);
    for (std::size_t i = 1; i < shown.size(); ++i) CHECK(shown[i] - shown[i - 1] == 4);
}

TEST_CASE("an attempt has the cues of the sections whose share it falls in, in level order") {
    // Section 0 is failed every time and section 1 passed every time.
    Analysis analysis;
    analysis.sections.resize(2);
    analysis.sections[0].rolling = {0, 10};
    analysis.sections[1].rolling = {10, 10};
    Config config;
    const std::vector<Cue> cues = {
        {0, 1, {false, 1, 1}, 140, false},
        {1, 0, {true, 1, 1}, 300, false},
        {0, 0, {true, 1, 1}, 100, false},
        // A cue of a section the analysis does not have is left out.
        {5, 0, {true, 1, 1}, 900, false},
    };

    const std::vector<Cue> shown = cuesForAttempt(cues, analysis, config, 0);

    REQUIRE(shown.size() == 2);
    CHECK(shown[0].x == 100);
    CHECK(shown[1].x == 140);

    // With the passed section failing as well, its cue shows too.
    analysis.sections[1].rolling = {0, 10};
    CHECK(cuesForAttempt(cues, analysis, config, 0).size() == 3);
}

TEST_CASE("a tick is handed over once the player is the horizon away") {
    // 300 units a second: 15 units is 0.05 s away, 9 units 0.03 s.
    CHECK_FALSE(tickDelay(15, 300, 0).has_value());
    CHECK(tickDelay(9, 300, 0).value() == doctest::Approx(0.03));
    CHECK(tickDelay(0, 300, 0).value() == doctest::Approx(0));

    // Behind the player, or at a speed that is not known, there is no tick.
    CHECK_FALSE(tickDelay(-1, 300, 0).has_value());
    CHECK_FALSE(tickDelay(0, 0, 0).has_value());
    CHECK_FALSE(tickDelay(9, -300, 0).has_value());
}

TEST_CASE("a tick offset moves the tick without losing it") {
    // Later: handed over at the same moment, with the offset added. An
    // offset longer than the horizon still plays.
    CHECK(tickDelay(9, 300, 0.2).value() == doctest::Approx(0.23));
    CHECK_FALSE(tickDelay(15, 300, 0.2).has_value());

    // Earlier: handed over that much sooner, and never with a delay below 0.
    CHECK(tickDelay(54, 300, -0.15).value() == doctest::Approx(0.03));
    CHECK_FALSE(tickDelay(60, 300, -0.15).has_value());
    CHECK(tickDelay(15, 300, -0.15).value() == doctest::Approx(0));
}

TEST_CASE("a tick is on time at any frame rate, and near a speed portal nearly so") {
    // A run frame by frame, over a portal at x 1000 and to a cue `past` units
    // behind it: how many milliseconds after the player the tick comes.
    const auto lateness = [](double before, double after, double fps, double past) {
        constexpr double kStart = 700;
        constexpr double kPortal = 1000;
        const double atPortal = (kPortal - kStart) / before;
        const double atCue = atPortal + past / after;
        TravelSpeed travel;
        for (int frame = 0;; ++frame) {
            const double now = frame / fps;
            const double x = now < atPortal ? kStart + before * now : kPortal + after * (now - atPortal);
            travel.sample(1 / fps, x);
            const auto delay = tickDelay(kPortal + past - x, travel.unitsPerSecond(), 0);
            if (delay) return (now + *delay - atCue) * 1000;
            REQUIRE(now < atCue);
        }
    };

    // The x speeds of the game's portals.
    const std::vector<double> speeds = {251.16, 311.58, 387.42, 468, 576};
    for (const double fps : {60.0, 144.0, 240.0, 360.0}) {
        CAPTURE(fps);
        for (std::size_t i = 0; i < speeds.size(); ++i) {
            CHECK(std::abs(lateness(speeds[i], speeds[i], fps, 30)) < 0.01);
            if (i == 0) continue;
            // At most a fourth of the 40 ms that a tick is handed over ahead:
            // two speeds in a row differ by no more.
            for (double past = 1; past < 100; ++past) {
                CHECK(std::abs(lateness(speeds[i - 1], speeds[i], fps, past)) < 10.5);
                CHECK(std::abs(lateness(speeds[i], speeds[i - 1], fps, past)) < 10.5);
            }
            CHECK(std::abs(lateness(speeds[i - 1], speeds[i], fps, 60)) < 0.01);
            CHECK(std::abs(lateness(speeds[i], speeds[i - 1], fps, 60)) < 0.01);
        }
    }
}

TEST_CASE("lab timings survive a save and a reload") {
    const auto path = scratchFile("round-trip");
    {
        LabNotes store = LabNotes::load(path);
        CHECK(store.timings().empty());
        LabTiming found = timing(false, 105, 101.5, 1766473200123);
        found.kind = {false, 2, 2};
        found.grain = 0.125;
        found.clicks = 3;
        found.highOpen = true;
        found.place = ClickPlace{40, 5, 12.5};
        REQUIRE(store.add(found, kTolerance));
        REQUIRE(store.save());
    }

    const LabNotes store = LabNotes::load(path);
    REQUIRE(store.timings().size() == 1);
    const LabTiming& read = store.timings()[0];
    CHECK(read.kind == ClickKind{false, 2, 2});
    CHECK(read.baselineX == 105);
    CHECK(read.x == 101.5);
    CHECK(read.lowX == 99.5);
    CHECK(read.highX == 103.5);
    CHECK(read.grain == 0.125);
    CHECK(read.clicks == 3);
    CHECK_FALSE(read.lowOpen);
    CHECK(read.highOpen);
    CHECK(read.place == ClickPlace{40, 5, 12.5});
    CHECK(read.timeMs == 1766473200123);
}

TEST_CASE("a new lab timing takes the place of the old one for the same click only") {
    LabNotes store = LabNotes::load(scratchFile("replace"));
    REQUIRE(store.add(timing(true, 105, 101, 1), kTolerance));
    REQUIRE(store.add(timing(false, 105, 90, 2), kTolerance));      // a release at the same place
    REQUIRE(store.add(timing(true, 300, 280, 3), kTolerance));      // a press far away

    REQUIRE(store.add(timing(true, 108, 102, 4), kTolerance));

    REQUIRE(store.timings().size() == 3);
    CHECK(store.timings()[0].timeMs == 2);
    CHECK(store.timings()[1].timeMs == 3);
    CHECK(store.timings()[2].timeMs == 4);

    // Two presses this near, at different places of a section or in
    // different sections, are not one click.
    LabTiming placed = timing(true, 108, 102, 5);
    placed.place = ClickPlace{kStart, 2, 60};
    LabTiming next = placed;
    next.place->place = 4;
    LabTiming elsewhere = placed;
    elsewhere.place->anchorPct = kStart + 5;
    LabTiming laterStart = placed;
    laterStart.place->firstX = 90;
    for (const LabTiming& other : {placed, next, elsewhere, laterStart}) REQUIRE(store.add(other, kTolerance));
    CHECK(store.timings().size() == 7);

    // The same place, with the anchor moved among its starts.
    LabTiming again = placed;
    again.timeMs = 6;
    again.place->anchorPct = kStart + 0.2;
    REQUIRE(store.add(again, kTolerance));
    CHECK(store.timings().size() == 7);
    CHECK(store.timings().back().timeMs == 6);
}

TEST_CASE("a lab timing is for the click at its place, also outside the click's surviving range") {
    // Presses whose ranges have come to overlap, as in a ship part.
    const std::vector<ClickStat> clicks = {
        stat(true, 100, 130, false), stat(false, 112, 142, false), stat(true, 120, 150, false),
    };
    LabTiming first = timing(true, 126, 124, 1);
    first.place = ClickPlace{kStart, 0, 126};
    LabTiming third = timing(true, 128, 131, 2);
    third.place = ClickPlace{kStart, 2, 104};
    const std::vector<LabTiming> both = {first, third};

    CHECK(timingFor(clicks, 0, both)->timeMs == 1);
    CHECK(timingFor(clicks, 1, both) == nullptr);
    CHECK(timingFor(clicks, 2, both)->timeMs == 2);

    // A run that is not among the passes can have the click up to
    // `kClickReach` outside the range that the passes have.
    const auto found = [&](double baselineX, double firstX) {
        LabTiming at = third;
        at.baselineX = baselineX;
        at.place->firstX = firstX;
        return timingFor(clicks, 2, std::span(&at, 1)) != nullptr;
    };
    CHECK(found(160, 104));
    CHECK_FALSE(found(161, 104));
    // The places of a run that began with another click are other clicks.
    CHECK(found(128, 140));
    CHECK_FALSE(found(128, 141));
}

TEST_CASE("a lab timing's place counts its own player's clicks") {
    // Both players tap together. The lab replayed a run in which the second
    // player came first, and the pattern has the first player first.
    std::vector<ClickStat> clicks = {
        stat(true, 100, 108, false), stat(true, 100, 108, false), stat(false, 130, 138, false),
    };
    clicks[1].kind.player = 2;
    LabTiming second = timing(true, 104, 105, 1);
    second.kind.player = 2;
    second.place = ClickPlace{kStart, 0, 104};
    LabTiming letGo = timing(false, 134, 135, 2);
    letGo.place = ClickPlace{kStart, 1, 104};

    CHECK(timingFor(clicks, 1, std::span(&second, 1)) != nullptr);
    CHECK(timingFor(clicks, 0, std::span(&second, 1)) == nullptr);
    CHECK(timingFor(clicks, 2, std::span(&letGo, 1)) != nullptr);
}

TEST_CASE("a lab timing without a place is for the click nearest to it that its window meets") {
    const std::vector<ClickStat> clicks = {
        stat(true, 100, 130, false), stat(false, 112, 142, false), stat(true, 120, 150, false),
    };
    const auto placeOf = [&](double baselineX, double x) {
        const LabTiming at = timing(true, baselineX, x, 1);
        std::string places;
        for (std::size_t i = 0; i < clicks.size(); ++i) {
            if (timingFor(clicks, i, std::span(&at, 1))) places += std::to_string(i);
        }
        return places;
    };

    CHECK(placeOf(122, 122) == "0");
    CHECK(placeOf(128, 128) == "2");
    // Outside every range, with a window that reaches into one, or not.
    CHECK(placeOf(155, 152) == "2");
    CHECK(placeOf(155, 155) == "");
}

TEST_CASE("a lab timing's place counts in the section it was found in") {
    // Two presses near each other. The timing was found at the second place
    // of the section that starts at 40%.
    const std::vector<ClickStat> clicks = {stat(true, 100, 108, false), stat(true, 114, 118, false)};
    LabTiming found = timing(true, 112, 112, 1);
    found.place = ClickPlace{kStart, 0, 104};
    const auto placeIn = [&](double anchorPct) {
        const std::vector<LabTiming> own = sectionTimings(std::span(&found, 1), anchorPct, kTolerance);
        return timingFor(clicks, 0, own) ? 0 : (timingFor(clicks, 1, own) ? 1 : -1);
    };

    CHECK(placeIn(kStart + 0.2) == 0);
    // Elsewhere it goes by where the click was.
    CHECK(placeIn(kStart + 5) == 1);
}

TEST_CASE("the same click timed on two cases and on the level as dealt is three timings") {
    const auto path = scratchFile("cases");
    LabTiming whole = timing(true, 105, 101, 1);
    LabTiming left = timing(true, 105, 102, 2);
    // Above 2^53: the seed is kept to the last digit.
    left.ofCase = CaseKey{40.25, 9'007'199'254'740'993};
    LabTiming right = left;
    right.ofCase->seed = 9'007'199'254'740'992;
    {
        LabNotes store = LabNotes::load(path);
        REQUIRE(store.add(whole, kTolerance));
        REQUIRE(store.add(left, kTolerance));
        REQUIRE(store.add(right, kTolerance));
        // A newer one replaces its own case's alone.
        left.timeMs = 9;
        REQUIRE(store.add(left, kTolerance));
        LabTiming outside = left;
        outside.ofCase->startPct = 101;
        CHECK_FALSE(store.add(outside, kTolerance));
        REQUIRE(store.save());
    }

    const std::vector<LabTiming> timings = LabNotes::load(path).timings();
    REQUIRE(timings.size() == 3);
    const auto only = [&](std::optional<CaseKey> ofCase) {
        const std::vector<LabTiming> own = timingsOf(timings, ofCase, 0.3);
        REQUIRE(own.size() == 1);
        return own[0].timeMs;
    };
    CHECK(only(std::nullopt) == 1);
    CHECK(only(left.ofCase) == 9);
    CHECK(only(right.ofCase) == 2);
    CHECK(timingsOf(timings, CaseKey{60, right.ofCase->seed}, 0.3).empty());

    // The cue is at the timing of the statistics' own case.
    ClickAnalysis analysis = oneKiller();
    analysis.tolerancePct = 0.3;
    REQUIRE(planCues(analysis, timings).size() == 1);
    CHECK(planCues(analysis, timings)[0].x == 101);
    analysis.ofCase = left.ofCase;
    CHECK(planCues(analysis, timings)[0].x == 102);
}

TEST_CASE("a case timing without a case that can be read is left out") {
    const auto kept = [](const char* name, const std::string& fields) {
        const auto path = scratchFile(name);
        std::filesystem::create_directories(path.parent_path());
        std::ofstream(path) << R"({"v":1,"timings":[],"case_timings":[{"push":true,"button":1,"player":1,)"
                            << R"("baseline_x":105,"x":101,"low_x":99,"high_x":103,"low_open":false,"high_open":false,"grain":1,"clicks":1,"time_ms":7)"
                            << fields << "}]}";
        return LabNotes::load(path).timings().size();
    };
    CHECK(kept("case", R"(,"case_start_pct":40,"case_seed":"5")") == 1);
    CHECK(kept("case-no-seed", R"(,"case_start_pct":40)") == 0);
    CHECK(kept("case-no-start", R"(,"case_seed":"5")") == 0);
    CHECK(kept("case-bad-seed", R"(,"case_start_pct":40,"case_seed":"five")") == 0);
}

TEST_CASE("a lab timing that is not a usable window is not kept") {
    LabNotes store = LabNotes::load(scratchFile("unusable"));
    LabTiming broken = timing(true, 105, 101, 1);
    broken.x = std::nan("");
    LabTiming inverted = timing(true, 105, 101, 1);
    inverted.lowX = 110;

    LabTiming crowded = timing(true, 105, 101, 1);
    crowded.clicks = 1001;
    // A window is known to a step or finer, never to nothing.
    LabTiming exact = timing(true, 105, 101, 1);
    exact.grain = 0;
    LabTiming coarse = timing(true, 105, 101, 1);
    coarse.grain = 1.5;

    CHECK_FALSE(store.add(broken, kTolerance));
    CHECK_FALSE(store.add(inverted, kTolerance));
    // What a reload would drop is not saved either.
    CHECK_FALSE(store.add(crowded, kTolerance));
    CHECK_FALSE(store.add(exact, kTolerance));
    CHECK_FALSE(store.add(coarse, kTolerance));
    CHECK(store.timings().empty());
}

TEST_CASE("a lab file of another form is kept aside, and the next save starts a new one") {
    const std::string files[] = {
        R"({"v":1,"timings":[{"push":true,"button":9}, 5]} trailing)",
        R"({"v":2,"timings":[],"cue_tags":[{"cue":"audio"}]})",                  // a later version's
        R"({"v":1,"cue_tags":[]})",
        R"({"v":1,"timings":[],"cue_tags":{}})",
        R"({"v":1,"timings":[],"case_timings":{}})",
    };
    for (const std::string& content : files) {
        CAPTURE(content);
        const auto path = scratchFile("foreign");
        std::filesystem::create_directories(path.parent_path());
        std::ofstream(path) << content;

        LabNotes store = LabNotes::load(path);
        CHECK(store.movedAside());
        CHECK(store.timings().empty());
        REQUIRE(store.add(timing(true, 105, 101, 1), kTolerance));
        REQUIRE(store.save());

        CHECK(LabNotes::load(path).timings().size() == 1);
        CHECK(readFile(path.string() + ".corrupt") == content);
    }
}

TEST_CASE("a lab file that cannot be read is never saved over") {
    // A directory, which is no file to read, that is out of the way by the
    // time of the save, as another program's lock on the file would be.
    const auto path = scratchFile("unreadable");
    std::filesystem::create_directories(path);

    LabNotes store = LabNotes::load(path);
    std::filesystem::remove(path);
    std::ofstream(path) << "the player's tags";
    CHECK_FALSE(store.savable());
    CHECK_FALSE(store.movedAside());
    // What is added holds until the level is left.
    CHECK(store.add(timing(true, 105, 101, 1), kTolerance));
    CHECK(store.timings().size() == 1);
    CHECK_FALSE(store.save());

    CHECK(readFile(path) == "the player's tags");
}

TEST_CASE("a lab timings file keeps the entries it understands") {
    const auto path = scratchFile("partial");
    std::filesystem::create_directories(path.parent_path());
    std::ofstream(path) << R"({"v":1,"timings":[{"push":true,"button":9},)"
        R"({"push":true,"button":1,"player":1,"baseline_x":105,"x":101,"low_x":99,"high_x":103,"low_open":false,"high_open":false,"grain":1,)"
        R"("clicks":1,"time_ms":7}]})";

    const LabNotes store = LabNotes::load(path);

    REQUIRE(store.timings().size() == 1);
    CHECK(store.timings()[0].timeMs == 7);
}

TEST_CASE("a reload keeps a lab timing only when it is one that could have been added") {
    const auto kept = [](const char* name, const std::string& fields) {
        const auto path = scratchFile(name);
        std::filesystem::create_directories(path.parent_path());
        std::ofstream(path) << R"({"v":1,"timings":[{"push":true,"button":1,"player":1,"baseline_x":105,"x":101,)"
                            << fields << R"(,"low_open":false,"high_open":false,"time_ms":7}]})";
        return LabNotes::load(path).timings().size();
    };

    CHECK(kept("most-clicks", R"("low_x":99,"high_x":103,"grain":1,"clicks":1000)") == 1);
    CHECK(kept("too-many-clicks", R"("low_x":99,"high_x":103,"grain":1,"clicks":1001)") == 0);
    // 2^32 + 1: narrowed to an int first, it would be 1.
    CHECK(kept("more-than-an-int", R"("low_x":99,"high_x":103,"grain":1,"clicks":4294967297)") == 0);
    // A window the wrong way around.
    CHECK(kept("inverted", R"("low_x":103,"high_x":99,"grain":1,"clicks":1)") == 0);
    CHECK(kept("eighth-of-a-step", R"("low_x":99,"high_x":103,"grain":0.125,"clicks":1)") == 1);
    CHECK(kept("no-grain", R"("low_x":99,"high_x":103,"clicks":1)") == 0);
    // A place is whole or absent.
    const std::string window = R"("low_x":99,"high_x":103,"grain":1,"clicks":1)";
    CHECK(kept("placed", window + R"(,"anchor_pct":40,"place":2,"first_x":60)") == 1);
    CHECK(kept("half-placed", window + R"(,"anchor_pct":40,"place":2)") == 0);
    CHECK(kept("negative-place", window + R"(,"anchor_pct":40,"place":-1,"first_x":60)") == 0);
    CHECK(kept("off-the-level", window + R"(,"anchor_pct":101,"place":2,"first_x":60)") == 0);
    CHECK(kept("more-than-a-step", R"("low_x":99,"high_x":103,"grain":2,"clicks":1)") == 0);
}

TEST_CASE("cue tags survive a save and a reload beside the timings") {
    const auto path = scratchFile("tags");
    {
        LabNotes store = LabNotes::load(path);
        REQUIRE(store.add(timing(true, 105, 101, 1), kTolerance));
        const std::vector<ClickStat> clicks = {tagged({true, 1, 1}, 100, 110), tagged({false, 2, 1}, 295, 305)};
        REQUIRE(store.tag(0, kTolerance, clicks, 0, CueSense::Visual));
        REQUIRE(store.tag(62.5, kTolerance, clicks, 1, CueSense::None));
        REQUIRE(store.save());
    }

    const LabNotes store = LabNotes::load(path);

    CHECK(store.timings().size() == 1);
    REQUIRE(store.cueTags().size() == 2);
    CHECK(store.cueTags()[0].kind == ClickKind{true, 1, 1});
    CHECK(store.cueTags()[0].anchorPct == 0);
    CHECK(store.cueTags()[0].place == 0);
    CHECK(store.cueTags()[0].lowX == 100);
    CHECK(store.cueTags()[0].highX == 110);
    CHECK(store.cueTags()[0].sense == CueSense::Visual);
    CHECK(store.cueTags()[1].kind == ClickKind{false, 2, 1});
    CHECK(store.cueTags()[1].anchorPct == 62.5);
    CHECK(store.cueTags()[1].place == 1);
    CHECK(store.cueTags()[1].firstLowX == 100);
    CHECK(store.cueTags()[1].firstHighX == 110);
    CHECK(store.cueTags()[1].sense == CueSense::None);
}

TEST_CASE("a new cue tag takes the place of the old one for the same click, and an unset one removes it") {
    LabNotes store = LabNotes::load(scratchFile("retag"));
    // A press, a release at the same place, and a press far away.
    const std::vector<ClickStat> clicks = {
        tagged({true, 1, 1}, 100, 110),
        tagged({false, 1, 1}, 100, 110),
        tagged({true, 1, 1}, 295, 305),
    };
    const auto sense = [&](std::size_t click) { return cueSenseOf(clicks, click, store.cueTags()); };
    for (std::size_t click = 0; click < clicks.size(); ++click) REQUIRE(tag(store, clicks, click, CueSense::Visual));

    REQUIRE(tag(store, clicks, 0, CueSense::Audio));

    CHECK(store.cueTags().size() == 3);
    CHECK(sense(0) == CueSense::Audio);
    CHECK(sense(1) == CueSense::Visual);
    CHECK(sense(2) == CueSense::Visual);

    REQUIRE(tag(store, clicks, 0, CueSense::Unset));

    CHECK(store.cueTags().size() == 2);
    CHECK(sense(0) == CueSense::Unset);
    CHECK(sense(1) == CueSense::Visual);
    CHECK(sense(2) == CueSense::Visual);
}

TEST_CASE("two clicks of a pattern whose surviving ranges overlap have a cue tag each") {
    LabNotes store = LabNotes::load(scratchFile("overlap"));
    // Two presses that the player makes anywhere over a stretch, as in a
    // ship part: the second has come before where the first once did.
    const std::vector<ClickStat> clicks = {
        tagged({true, 1, 1}, 100, 130),
        tagged({false, 1, 1}, 112, 145),
        tagged({true, 1, 1}, 125, 160),
    };
    const auto sense = [&](std::size_t click) { return cueSenseOf(clicks, click, store.cueTags()); };

    REQUIRE(tag(store, clicks, 0, CueSense::Visual));
    CHECK(sense(0) == CueSense::Visual);
    CHECK(sense(2) == CueSense::Unset);

    REQUIRE(tag(store, clicks, 2, CueSense::Audio));
    CHECK(sense(0) == CueSense::Visual);
    CHECK(sense(2) == CueSense::Audio);

    REQUIRE(tag(store, clicks, 2, CueSense::Unset));
    CHECK(sense(0) == CueSense::Visual);
    CHECK(sense(2) == CueSense::Unset);
}

TEST_CASE("a click keeps its cue tag when more passes make its range overlap its neighbor's") {
    LabNotes store = LabNotes::load(scratchFile("overlap-later"));
    // After three passes the two presses are apart, and the second is
    // tagged.
    const std::vector<ClickStat> first = {
        tagged({true, 1, 1}, 110, 125),
        tagged({false, 1, 1}, 118, 135),
        tagged({true, 1, 1}, 130, 150),
    };
    REQUIRE(tag(store, first, 2, CueSense::Audio));

    // More passes widen every range. The first press now reaches all of
    // the range the tag was set with.
    const std::vector<ClickStat> later = {
        tagged({true, 1, 1}, 95, 150),
        tagged({false, 1, 1}, 105, 170),
        tagged({true, 1, 1}, 120, 185),
    };
    CHECK(cueSenseOf(later, 0, store.cueTags()) == CueSense::Unset);
    CHECK(cueSenseOf(later, 2, store.cueTags()) == CueSense::Audio);

    REQUIRE(tag(store, later, 2, CueSense::Unset));
    CHECK(store.cueTags().empty());
}

TEST_CASE("a cue tag is for the clicks of the section that starts at its anchor, and of no other") {
    LabNotes store = LabNotes::load(scratchFile("anchors"));
    // Three presses of a ship part whose ranges overlap, in a section that
    // starts at 40%. The section that starts one press on, at 41%, begins
    // with the second press: the click at a place of it is the neighbor of
    // the click at that place here.
    const std::vector<ClickStat> ship = {
        tagged({true, 1, 1}, 110, 150),
        tagged({false, 1, 1}, 120, 165),
        tagged({true, 1, 1}, 130, 185),
        tagged({false, 1, 1}, 140, 200),
        tagged({true, 1, 1}, 150, 220),
    };
    const std::span<const ClickStat> onePressOn = std::span(ship).subspan(2);
    REQUIRE(store.tag(40, kTolerance, ship, 0, CueSense::None));
    REQUIRE(store.tag(40, kTolerance, ship, 2, CueSense::Audio));

    // The third press is at the second one's place there, and its range
    // meets the tag's. Only the anchor tells the two sections apart.
    for (std::size_t click = 0; click < onePressOn.size(); ++click) {
        CHECK(senseIn(41, onePressOn, click, store) == CueSense::Unset);
    }
    CHECK(senseIn(40, onePressOn, 2, store) == CueSense::Audio);
    // What is left of the first section ends before that anchor, and its
    // click is where it was.
    CHECK(senseIn(40, std::span(ship).first(2), 0, store) == CueSense::None);

    // A click of that section is tagged by itself, and untagged.
    REQUIRE(store.tag(41, kTolerance, onePressOn, 2, CueSense::Visual));
    CHECK(senseIn(41, onePressOn, 2, store) == CueSense::Visual);
    CHECK(senseIn(40, ship, 2, store) == CueSense::Audio);
    REQUIRE(store.tag(41, kTolerance, onePressOn, 2, CueSense::Unset));
    CHECK(senseIn(41, onePressOn, 2, store) == CueSense::Unset);

    // With the section starting at its own anchor again, the tag is its
    // click's as it was.
    CHECK(store.cueTags().size() == 2);
    CHECK(senseIn(40, ship, 2, store) == CueSense::Audio);
    CHECK(senseIn(40, ship, 4, store) == CueSense::Unset);
}

TEST_CASE("a cue tag stays with its section while the anchor moves within the tolerance") {
    LabNotes store = LabNotes::load(scratchFile("moved-anchor"));
    const std::vector<ClickStat> clicks = {tagged({true, 1, 1}, 100, 110), tagged({false, 1, 1}, 130, 140)};
    REQUIRE(store.tag(40, kTolerance, clicks, 1, CueSense::Visual));

    // The anchor is the most used start of its cluster, which can come to be
    // another one within the tolerance.
    CHECK(senseIn(40.25, clicks, 1, store) == CueSense::Visual);
    CHECK(senseIn(39.75, clicks, 1, store) == CueSense::Visual);
    // Further than that is another anchor.
    CHECK(senseIn(40.35, clicks, 1, store) == CueSense::Unset);
    CHECK(senseIn(39.65, clicks, 1, store) == CueSense::Unset);

    // A tag set from where the anchor is by then takes the place of the one
    // set from where it was.
    REQUIRE(store.tag(40.25, kTolerance, clicks, 1, CueSense::Audio));
    REQUIRE(store.cueTags().size() == 1);
    CHECK(store.cueTags()[0].anchorPct == 40.25);
    CHECK(senseIn(40.25, clicks, 1, store) == CueSense::Audio);

    // With a merge distance of nothing, an anchor is one exact start.
    CHECK(cueSenseOf(clicks, 1, sectionTags(store.cueTags(), 40.25, 0)) == CueSense::Audio);
    CHECK(cueSenseOf(clicks, 1, sectionTags(store.cueTags(), 40.26, 0)) == CueSense::Unset);
}

namespace {

// A level 30,000 units long, 96 seconds at normal speed: 1% is 300 units, so
// the default anchor merge distance of 3 blocks, 90 units, is the default
// tolerance of 0.3%.
constexpr double kLevelLength = 30'000;

// Taps of a ship part on that level, `spacing` units apart, with a release
// two fifths of the way to the next press. The first press is `firstShift`
// later than it comes at the earliest, and every later one `laterShift`.
std::vector<Click> shipTaps(double firstX, int taps, double spacing, double firstShift, double laterShift) {
    std::vector<Click> inputs;
    for (int tap = 0; tap < taps; ++tap) {
        const double x = firstX + spacing * tap + (tap == 0 ? firstShift : laterShift);
        inputs.push_back(test::press(x));
        inputs.push_back(test::release(x + spacing * 0.4));
    }
    for (Click& input : inputs) input.pct = input.x / kLevelLength * 100;
    return inputs;
}

// A run of that level from a checkpoint at `startX` to the end.
Attempt& shipRun(test::ClickScene& scene, double startX, std::vector<Click> inputs) {
    Attempt& attempt = scene.add(startX / kLevelLength * 100, 100, Outcome::Completed, std::move(inputs));
    attempt.startX = startX;
    attempt.endX = kLevelLength;
    return attempt;
}

// Click statistics once four passes make a section ready, with the default
// merge distance.
ClickAnalysis shipClicks(const test::ClickScene& scene) {
    Config config;
    config.clickMinPasses = 4;
    REQUIRE(config.anchorTolerancePct * kLevelLength / 100 == doctest::Approx(90));
    return analyzeClicks(scene.log, scene.clicks, analyze(scene.log, config), config);
}

} // namespace

TEST_CASE("in a ship part, a cue tag is not shown on a neighbor when a checkpoint one press on is an anchor") {
    const auto own = [](const ClickAnalysis& clicks, std::size_t section, const LabNotes& store) {
        return sectionTags(store.cueTags(), clicks.sections[section].fromPct, clicks.tolerancePct);
    };
    // Three presses a second at normal speed are 104 units apart: one press
    // on is 3.5 blocks on, which is further than the merge distance.
    constexpr double kSpacing = 104;

    // Four taps from a checkpoint at x 12000, which is 40%. Every press
    // comes anywhere over 120 units and reaches into the range of the next.
    test::ClickScene scene;
    for (const double shift : {0.0, 30.0, 60.0, 90.0, 120.0}) {
        shipRun(scene, 12000, shipTaps(12070, 4, kSpacing, shift, shift));
    }
    const ClickAnalysis whole = shipClicks(scene);
    REQUIRE(whole.sections.size() == 2);
    REQUIRE(whole.sections[1].state == ClickState::Ready);
    const std::vector<ClickStat>& fromFirst = whole.sections[1].patterns[0].clicks;
    REQUIRE(fromFirst.size() == 8);

    // The player tags the second press.
    LabNotes store = LabNotes::load(scratchFile("ship"));
    REQUIRE(store.tag(whole.sections[1].fromPct, whole.tolerancePct, fromFirst, 2, CueSense::Audio));
    CHECK(cueSenseOf(fromFirst, 2, own(whole, 1, store)) == CueSense::Audio);

    // A checkpoint after the first tap, 4 blocks on, and four runs from it.
    // They begin with the second tap.
    for (const double shift : {0.0, 30.0, 60.0, 90.0}) {
        shipRun(scene, 12120, shipTaps(12070 + kSpacing, 3, kSpacing, shift, shift));
    }
    const ClickAnalysis split = shipClicks(scene);
    REQUIRE(split.sections.size() == 3);
    REQUIRE(split.sections[2].fromPct == doctest::Approx(40.4));
    REQUIRE(split.sections[2].state == ClickState::Ready);
    const std::vector<ClickStat>& fromSecond = split.sections[2].patterns[0].clicks;
    REQUIRE(fromSecond.size() == 6);
    // The third press is at the tag's place of that pattern. Its range meets
    // the range the tag was set with, and the press that begins the pattern
    // meets the range of the press that began the tag's pattern: only the
    // anchor tells the two sections apart.
    REQUIRE(fromSecond[2].kind == store.cueTags()[0].kind);
    REQUIRE(fromSecond[2].lowX <= store.cueTags()[0].highX);
    REQUIRE(fromSecond[0].lowX <= store.cueTags()[0].firstHighX);

    for (const auto* patterns : {&split.sections[2].patterns, &split.sections[2].otherPatterns}) {
        for (const ClickPattern& pattern : *patterns) {
            for (std::size_t click = 0; click < pattern.clicks.size(); ++click) {
                CHECK(cueSenseOf(pattern.clicks, click, own(split, 2, store)) == CueSense::Unset);
            }
        }
    }

    // Tagging the third press there, and taking that tag away, leaves the
    // second press's tag.
    REQUIRE(store.tag(split.sections[2].fromPct, split.tolerancePct, fromSecond, 2, CueSense::Visual));
    CHECK(cueSenseOf(fromSecond, 2, own(split, 2, store)) == CueSense::Visual);
    REQUIRE(store.tag(split.sections[2].fromPct, split.tolerancePct, fromSecond, 2, CueSense::Unset));
    REQUIRE(store.cueTags().size() == 1);

    // Four more days of play from the first checkpoint, placed again 2
    // blocks later. The second checkpoint is no anchor by then, and the
    // first one's anchor has moved to the start that is used most.
    for (int day = 1; day <= 4; ++day) {
        for (const double shift : {15.0, 75.0}) {
            shipRun(scene, 12060, shipTaps(12070, 4, kSpacing, shift, shift)).timeMs = day * test::kDay;
        }
    }
    const ClickAnalysis healed = shipClicks(scene);
    REQUIRE(healed.sections.size() == 2);
    REQUIRE(healed.sections[1].fromPct == doctest::Approx(40.2));
    const std::vector<ClickStat>& again = healed.sections[1].patterns[0].clicks;
    REQUIRE(again.size() == 8);
    CHECK(cueSenseOf(again, 2, own(healed, 1, store)) == CueSense::Audio);
    CHECK(cueSenseOf(again, 4, own(healed, 1, store)) == CueSense::Unset);
}

TEST_CASE("inside the merge distance, a cue tag shows on a neighbor only where the first presses' ranges meet") {
    // Five presses a second at normal speed are 62 units apart: one press on
    // is 2 blocks on, which is inside the merge distance.
    constexpr double kSpacing = 62;

    // What the third press shows, in the runs from the later checkpoint,
    // after the second press is tagged in the runs from the first. The first
    // press after the first checkpoint comes anywhere over `firstSpread`
    // units, and every later press over 80.
    const auto onTheNeighbor = [&](double firstSpread) {
        // Five taps from a checkpoint at x 12000.
        test::ClickScene scene;
        for (int run = 0; run < 6; ++run) {
            shipRun(scene, 12000, shipTaps(12040, 5, kSpacing, firstSpread * run / 5, 80.0 * run / 5));
        }
        const ClickAnalysis whole = shipClicks(scene);
        REQUIRE(whole.sections.size() == 2);
        const std::vector<ClickStat> fromFirst = whole.sections[1].patterns.at(0).clicks;
        REQUIRE(fromFirst.size() == 10);
        LabNotes store = LabNotes::load(scratchFile("near-checkpoint"));
        REQUIRE(store.tag(whole.sections[1].fromPct, whole.tolerancePct, fromFirst, 2, CueSense::Audio));

        // The checkpoint placed again 75 units on, after the first tap: 2.5
        // blocks, so its starts are the same anchor's. The runs from it begin
        // with the second tap, and are a second pattern of the one section.
        for (int run = 0; run < 8; ++run) {
            shipRun(scene, 12075, shipTaps(12040 + kSpacing, 4, kSpacing, 80.0 * run / 7, 80.0 * run / 7));
        }
        const ClickAnalysis both = shipClicks(scene);
        REQUIRE(both.sections.size() == 2);
        const SectionClicks& section = both.sections[1];
        REQUIRE(section.fromPct == doctest::Approx(40.25));
        REQUIRE(section.patterns.size() == 2);
        const std::vector<ClickStat>& fromSecond = section.patterns[0].clicks;
        REQUIRE(fromSecond.size() == 8);
        REQUIRE(section.patterns[1].clicks.size() == 10);
        const std::vector<CueTag> own = sectionTags(store.cueTags(), section.fromPct, both.tolerancePct);
        // The tag is still the second press's in the runs it was set in.
        REQUIRE(cueSenseOf(section.patterns[1].clicks, 2, own) == CueSense::Audio);
        // The third press is at the tag's place of the other pattern, and
        // its range meets the range the tag was set with.
        REQUIRE(fromSecond[2].lowX <= store.cueTags()[0].highX);
        return cueSenseOf(fromSecond, 2, own);
    };

    // The first press comes within 20 units, as a press timed off the
    // respawn does. The later checkpoint is past all of its range, so the
    // runs from there begin with a click that is apart from it.
    CHECK(onTheNeighbor(20) == CueSense::Unset);
    // The first press comes anywhere over 80 units, and its range reaches
    // the range of the press that begins the later runs. Nothing a tag holds
    // tells the two patterns apart then: the third press shows the tag of
    // the second.
    CHECK(onTheNeighbor(80) == CueSense::Audio);
}

TEST_CASE("a click keeps its cue tag as its surviving range widens, and loses every tag when it is untagged") {
    LabNotes store = LabNotes::load(scratchFile("widened"));
    REQUIRE(tagAlone(store, tagged({true, 1, 1}, 98, 102), CueSense::Visual));

    // More passes: the range reaches 30 units further.
    const ClickStat widened = tagged({true, 1, 1}, 98, 132);
    CHECK(senseAlone(widened, store) == CueSense::Visual);

    REQUIRE(tagAlone(store, widened, CueSense::Audio));
    CHECK(store.cueTags().size() == 1);
    CHECK(senseAlone(widened, store) == CueSense::Audio);

    REQUIRE(tagAlone(store, widened, CueSense::Unset));
    CHECK(store.cueTags().empty());
}

TEST_CASE("patterns that have a click in common have its cue tag in common") {
    LabNotes store = LabNotes::load(scratchFile("common"));
    // The same press in two patterns: their ranges meet, and neither holds
    // the other's center.
    const ClickStat one = tagged({true, 1, 1}, 90, 104);
    const ClickStat other = tagged({true, 1, 1}, 101, 115);
    REQUIRE(tagAlone(store, other, CueSense::Audio));
    CHECK(senseAlone(one, store) == CueSense::Audio);

    REQUIRE(tagAlone(store, one, CueSense::Visual));

    CHECK(store.cueTags().size() == 1);
    CHECK(senseAlone(one, store) == CueSense::Visual);
    CHECK(senseAlone(other, store) == CueSense::Visual);

    // A press over the same range that is a pattern's second click is not
    // the click that begins the two, and neither is a release that begins a
    // pattern there.
    const std::vector<ClickStat> entered = {tagged({false, 1, 1}, 60, 70), other};
    CHECK(cueSenseOf(entered, 1, store.cueTags()) == CueSense::Unset);
    CHECK(senseAlone(tagged({false, 1, 1}, 101, 115), store) == CueSense::Unset);
    // It is tagged by itself.
    REQUIRE(tag(store, entered, 1, CueSense::Audio));
    CHECK(cueSenseOf(entered, 1, store.cueTags()) == CueSense::Audio);
    CHECK(senseAlone(other, store) == CueSense::Visual);

    // A click at the same place of two patterns, with ranges that meet, is
    // one click where the patterns begin with the same click, and not where
    // they begin in different places.
    const ClickStat second = tagged({true, 2, 1}, 302, 310);
    const std::vector<ClickStat> begun = {tagged({true, 1, 1}, 20, 24), tagged({true, 2, 1}, 300, 306)};
    const std::vector<ClickStat> alike = {tagged({true, 1, 1}, 23, 30), second};
    const std::vector<ClickStat> elsewhere = {tagged({true, 1, 1}, 50, 54), second};
    REQUIRE(tag(store, begun, 1, CueSense::None));
    CHECK(cueSenseOf(alike, 1, store.cueTags()) == CueSense::None);
    CHECK(cueSenseOf(elsewhere, 1, store.cueTags()) == CueSense::Unset);
    // The click of the pattern that begins elsewhere is tagged by itself,
    // and untagged.
    REQUIRE(tag(store, elsewhere, 1, CueSense::Visual));
    CHECK(cueSenseOf(begun, 1, store.cueTags()) == CueSense::None);
    REQUIRE(tag(store, elsewhere, 1, CueSense::Unset));
    CHECK(cueSenseOf(begun, 1, store.cueTags()) == CueSense::None);
}

TEST_CASE("a cue tag is for a player's click whichever player came first in the pattern") {
    LabNotes store = LabNotes::load(scratchFile("players"));
    const ClickStat one = tagged({true, 1, 1}, 100, 104);
    const ClickStat other = tagged({true, 1, 2}, 101, 105);
    REQUIRE(tag(store, std::vector{one, other}, 0, CueSense::Audio));

    CHECK(cueSenseOf(std::vector{other, one}, 1, store.cueTags()) == CueSense::Audio);
    CHECK(cueSenseOf(std::vector{other, one}, 0, store.cueTags()) == CueSense::Unset);
}

TEST_CASE("of two cue tags that are for a click, the one set last is its tag") {
    LabNotes store = LabNotes::load(scratchFile("last"));
    const ClickStat early = tagged({true, 1, 1}, 90, 96);
    const ClickStat late = tagged({true, 1, 1}, 120, 126);
    // A third pattern's click reaches both.
    const ClickStat wide = tagged({true, 1, 1}, 94, 122);
    REQUIRE(tagAlone(store, early, CueSense::Visual));
    REQUIRE(tagAlone(store, late, CueSense::Audio));
    CHECK(senseAlone(wide, store) == CueSense::Audio);

    REQUIRE(tagAlone(store, early, CueSense::None));
    CHECK(store.cueTags().size() == 2);
    CHECK(senseAlone(wide, store) == CueSense::None);

    // Untagging the click takes both away.
    REQUIRE(tagAlone(store, wide, CueSense::Unset));
    CHECK(store.cueTags().empty());
}

TEST_CASE("a cue tag whose range a click's surviving range does not meet is not the click's") {
    LabNotes store = LabNotes::load(scratchFile("neighbors"));
    REQUIRE(tagAlone(store, tagged({true, 1, 1}, 110, 114), CueSense::Audio));

    // The press before it, four units away.
    const ClickStat before = tagged({true, 1, 1}, 100, 106);
    CHECK(senseAlone(before, store) == CueSense::Unset);

    // Tagging that press leaves the neighbor's tag alone.
    REQUIRE(tagAlone(store, before, CueSense::None));
    CHECK(senseAlone(tagged({true, 1, 1}, 110, 114), store) == CueSense::Audio);

    // A click that has passed once survives at one x, which is a range.
    const ClickStat once = tagged({true, 1, 1}, 200, 200);
    REQUIRE(tagAlone(store, once, CueSense::Visual));
    CHECK(senseAlone(once, store) == CueSense::Visual);

    // Three patterns that begin with the same press and go on with a
    // release in different places.
    const ClickStat begun = tagged({true, 1, 1}, 300, 306);
    const std::vector<ClickStat> sooner = {begun, tagged({false, 1, 1}, 308, 314)};
    const std::vector<ClickStat> soon = {begun, tagged({false, 1, 1}, 320, 326)};
    const std::vector<ClickStat> late = {begun, tagged({false, 1, 1}, 360, 366)};
    REQUIRE(tag(store, soon, 1, CueSense::Visual));
    CHECK(cueSenseOf(sooner, 1, store.cueTags()) == CueSense::Unset);
    CHECK(cueSenseOf(soon, 1, store.cueTags()) == CueSense::Visual);
    CHECK(cueSenseOf(late, 1, store.cueTags()) == CueSense::Unset);

    // A pattern that ends before the tagged click has no such click.
    CHECK(cueSenseOf(std::span(soon).first(1), 1, store.cueTags()) == CueSense::Unset);
}

TEST_CASE("a cue tag is kept only when a reload would keep it") {
    LabNotes store = LabNotes::load(scratchFile("bad-tags"));
    CHECK_FALSE(tagAlone(store, tagged({true, 4, 1}, 100, 110), CueSense::Visual));
    CHECK_FALSE(tagAlone(store, tagged({true, 1, 1}, std::nan(""), 110), CueSense::Visual));
    CHECK_FALSE(tagAlone(store, tagged({true, 1, 1}, 110, 100), CueSense::Visual));
    CHECK_FALSE(tagAlone(store, tagged({true, 1, 1}, 100, 110), static_cast<CueSense>(9)));
    // No click number 1 in a pattern of one.
    const ClickStat only = tagged({true, 1, 1}, 100, 110);
    CHECK_FALSE(tag(store, std::span(&only, 1), 1, CueSense::Visual));
    // A first click that a reload would not keep the range of.
    const std::vector<ClickStat> badStart = {tagged({true, 1, 1}, 60, 50), only};
    CHECK_FALSE(tag(store, badStart, 1, CueSense::Visual));
    // A section that starts outside the level, or nowhere.
    for (const double anchorPct : {-0.5, 100.5, std::nan("")}) {
        CHECK_FALSE(store.tag(anchorPct, kTolerance, std::span(&only, 1), 0, CueSense::Visual));
    }
    // A tolerance that is no distance says nothing about which tags the
    // click has.
    for (const double tolerance : {-0.1, std::nan(""), HUGE_VAL}) {
        CHECK_FALSE(store.tag(kStart, tolerance, std::span(&only, 1), 0, CueSense::Visual));
    }
    // The last place a reload keeps, and the one after it.
    const std::vector<ClickStat> endless(100'002, only);
    CHECK_FALSE(tag(store, endless, 100'001, CueSense::Visual));
    CHECK(store.cueTags().empty());
    CHECK(tag(store, endless, 100'000, CueSense::Visual));
}

TEST_CASE("a lab file with a cue tag that cannot be read is kept aside, not read in part") {
    const std::string input = R"({"push":true,"button":1,"player":1,)";
    const std::string first = R"("first_low_x":40,"first_high_x":50,)";
    const std::string whole = input + R"("anchor_pct":40,"place":4,"low_x":100,"high_x":110,)" + first + R"("cue":"audio"})";
    const auto load = [&](const std::string& tags) {
        const auto path = scratchFile("read-tags");
        std::filesystem::create_directories(path.parent_path());
        std::ofstream(path) << R"({"v":1,"timings":[],"cue_tags":[)" + tags + "]}";
        return LabNotes::load(path);
    };

    const LabNotes read = load(whole);
    CHECK_FALSE(read.movedAside());
    REQUIRE(read.cueTags().size() == 1);
    CHECK(read.cueTags()[0].anchorPct == 40);
    CHECK(read.cueTags()[0].place == 4);
    CHECK(read.cueTags()[0].firstHighX == 50);
    CHECK(read.cueTags()[0].lowX == 100);
    CHECK(read.cueTags()[0].sense == CueSense::Audio);

    const std::string bad[] = {
        input + R"("anchor_pct":40,"place":4,"low_x":200,"high_x":210,)" + first + R"("cue":"smell"})",
        R"({"push":true,"button":1,"player":3,"anchor_pct":40,"place":4,"low_x":300,"high_x":310,)" + first
            + R"("cue":"audio"})",
        input + R"("anchor_pct":40,"place":4,"low_x":400,"high_x":410,)" + first + R"("cue":"unset"})",
        input + R"("anchor_pct":40,"place":4,"low_x":510,"high_x":500,)" + first + R"("cue":"audio"})",
        // A tag without an end of its range. The end that is there is one
        // that a reader would keep beside a missing end read as 0, here and
        // for the first click's range below.
        input + R"("anchor_pct":40,"place":4,"low_x":0,)" + first + R"("cue":"audio"})",
        input + R"("anchor_pct":40,"place":4,"high_x":610,)" + first + R"("cue":"audio"})",
        input + R"("anchor_pct":40,"low_x":700,"high_x":710,)" + first + R"("cue":"audio"})",
        input + R"("anchor_pct":40,"place":-1,"low_x":800,"high_x":810,)" + first + R"("cue":"audio"})",
        input + R"("anchor_pct":40,"place":1.5,"low_x":900,"high_x":910,)" + first + R"("cue":"audio"})",
        input + R"("anchor_pct":40,"place":4294967296,"low_x":950,"high_x":960,)" + first + R"("cue":"audio"})",
        input + R"("anchor_pct":40,"place":100001,"low_x":982,"high_x":984,)" + first + R"("cue":"audio"})",
        input + R"("anchor_pct":40,"place":4,"low_x":986,"high_x":988,)" + first + R"("cue":7})",
        // A tag that names no anchor, or one outside the level.
        input + R"("place":4,"low_x":970,"high_x":980,)" + first + R"("cue":"audio"})",
        input + R"("anchor_pct":"40","place":4,"low_x":990,"high_x":992,)" + first + R"("cue":"audio"})",
        input + R"("anchor_pct":-1,"place":4,"low_x":994,"high_x":996,)" + first + R"("cue":"audio"})",
        input + R"("anchor_pct":100.5,"place":4,"low_x":997,"high_x":999,)" + first + R"("cue":"audio"})",
        // A tag without the whole range of its pattern's first click, or with
        // one the wrong way around.
        input + R"("anchor_pct":40,"place":4,"low_x":1000,"high_x":1010,"first_high_x":50,"cue":"audio"})",
        input + R"("anchor_pct":40,"place":4,"low_x":1020,"high_x":1030,"first_low_x":0,"cue":"audio"})",
        input + R"("anchor_pct":40,"place":4,"low_x":1040,"high_x":1050,"first_low_x":50,"first_high_x":40,)"
            + R"("cue":"audio"})",
        "7",
    };
    for (const std::string& tag : bad) {
        CAPTURE(tag);
        const LabNotes damaged = load(whole + "," + tag);
        CHECK(damaged.movedAside());
        CHECK(damaged.cueTags().empty());
        CHECK(damaged.savable());
    }
}
