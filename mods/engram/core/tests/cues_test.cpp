#include "engram/cues.hpp"

#include "support.hpp"

#include <doctest/doctest.h>

#include <cmath>
#include <filesystem>
#include <fstream>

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
    click.centreX = (low + high) / 2;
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

TEST_CASE("without lab timings a cue stands at the centre of the player's own surviving timings") {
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

TEST_CASE("cues fade as the section's pass rate rises") {
    Config config;
    config.cueFadeFrom = 0.3;
    config.cueFadeTo = 0.8;

    CHECK(cueShare(0, config) == 1);
    CHECK(cueShare(0.3, config) == 1);
    CHECK(cueShare(0.55, config) == doctest::Approx(0.5));
    CHECK(cueShare(0.8, config) == 0);
    CHECK(cueShare(1, config) == 0);

    // Thresholds the wrong way round still give a share between 0 and 1.
    config.cueFadeTo = 0.2;
    CHECK(cueShare(0.25, config) == 1);
    CHECK(cueShare(0.5, config) == 0);
}

TEST_CASE("a share of the attempts shows cues, spread evenly") {
    int shown = 0;
    bool previous = false;
    for (int attempt = 0; attempt < 100; ++attempt) {
        const bool now = cueShown(attempt, 0.25);
        CHECK_FALSE((now && previous));
        shown += now ? 1 : 0;
        previous = now;
    }
    CHECK(shown == 25);

    for (int attempt = 0; attempt < 10; ++attempt) {
        CHECK(cueShown(attempt, 1));
        CHECK_FALSE(cueShown(attempt, 0));
    }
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
    // 300 units a second: 60 units is 0.2 s away, 15 units 0.05 s.
    CHECK_FALSE(tickDelay(60, 300, 0).has_value());
    CHECK(tickDelay(15, 300, 0).value() == doctest::Approx(0.05));
    CHECK(tickDelay(0, 300, 0).value() == doctest::Approx(0));

    // Behind the player, or at a speed that is not known, there is no tick.
    CHECK_FALSE(tickDelay(-1, 300, 0).has_value());
    CHECK_FALSE(tickDelay(15, 0, 0).has_value());
}

TEST_CASE("a tick offset moves the tick without losing it") {
    // Later: handed over at the same moment, with the offset added. An
    // offset longer than the horizon still plays.
    CHECK(tickDelay(15, 300, 0.2).value() == doctest::Approx(0.25));
    CHECK_FALSE(tickDelay(60, 300, 0.2).has_value());

    // Earlier: handed over that much sooner, and never with a delay below 0.
    CHECK(tickDelay(60, 300, -0.15).value() == doctest::Approx(0.05));
    CHECK_FALSE(tickDelay(90, 300, -0.15).has_value());
    CHECK(tickDelay(15, 300, -0.15).value() == doctest::Approx(0));
}

TEST_CASE("lab timings survive a save and a reload") {
    const auto path = scratchFile("round-trip");
    {
        LabTimings store = LabTimings::load(path);
        CHECK(store.all().empty());
        LabTiming found = timing(false, 105, 101.5, 1766473200123);
        found.kind = {false, 2, 2};
        found.clicks = 3;
        REQUIRE(store.add(found));
        REQUIRE(store.save());
    }

    const LabTimings store = LabTimings::load(path);
    REQUIRE(store.all().size() == 1);
    const LabTiming& read = store.all()[0];
    CHECK(read.kind == ClickKind{false, 2, 2});
    CHECK(read.baselineX == 105);
    CHECK(read.x == 101.5);
    CHECK(read.lowX == 99.5);
    CHECK(read.highX == 103.5);
    CHECK(read.clicks == 3);
    CHECK(read.timeMs == 1766473200123);
}

TEST_CASE("a new lab timing takes the place of the old one for the same click only") {
    LabTimings store = LabTimings::load(scratchFile("replace"));
    REQUIRE(store.add(timing(true, 105, 101, 1)));
    REQUIRE(store.add(timing(false, 105, 90, 2)));      // a release at the same place
    REQUIRE(store.add(timing(true, 300, 280, 3)));      // a press far away

    REQUIRE(store.add(timing(true, 108, 102, 4)));

    REQUIRE(store.all().size() == 3);
    CHECK(store.all()[0].timeMs == 2);
    CHECK(store.all()[1].timeMs == 3);
    CHECK(store.all()[2].timeMs == 4);
}

TEST_CASE("a lab timing that is not a usable window is not kept") {
    LabTimings store = LabTimings::load(scratchFile("unusable"));
    LabTiming broken = timing(true, 105, 101, 1);
    broken.x = std::nan("");
    LabTiming inverted = timing(true, 105, 101, 1);
    inverted.lowX = 110;

    LabTiming crowded = timing(true, 105, 101, 1);
    crowded.clicks = 1001;

    CHECK_FALSE(store.add(broken));
    CHECK_FALSE(store.add(inverted));
    // What a reload would drop is not saved either.
    CHECK_FALSE(store.add(crowded));
    CHECK(store.all().empty());
}

TEST_CASE("a lab timings file that is not understood is an empty store that the next save replaces") {
    const auto path = scratchFile("broken");
    std::filesystem::create_directories(path.parent_path());
    std::ofstream(path) << R"({"v":1,"timings":[{"push":true,"button":9}, 5]} trailing)";

    LabTimings store = LabTimings::load(path);
    CHECK(store.all().empty());
    REQUIRE(store.add(timing(true, 105, 101, 1)));
    REQUIRE(store.save());

    CHECK(LabTimings::load(path).all().size() == 1);
}

TEST_CASE("a lab timings file keeps the entries it understands") {
    const auto path = scratchFile("partial");
    std::filesystem::create_directories(path.parent_path());
    std::ofstream(path) << R"({"v":1,"timings":[{"push":true,"button":9},)"
        R"({"push":true,"button":1,"player":1,"baseline_x":105,"x":101,"low_x":99,"high_x":103,"clicks":1,"time_ms":7}]})";

    const LabTimings store = LabTimings::load(path);

    REQUIRE(store.all().size() == 1);
    CHECK(store.all()[0].timeMs == 7);
}
