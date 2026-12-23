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

    CHECK_FALSE(store.add(broken));
    CHECK_FALSE(store.add(inverted));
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
