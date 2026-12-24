#include "engram/cues.hpp"

#include "support.hpp"

#include <doctest/doctest.h>

#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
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

// A click from `low` to `high` that the player tags.
ClickStat tagged(ClickKind kind, double low, double high) {
    ClickStat click;
    click.kind = kind;
    click.lowX = low;
    click.highX = high;
    click.centreX = (low + high) / 2;
    return click;
}

// Tags a click, and reads its tag, as the only click of its pattern.
bool tagAlone(LabNotes& store, const ClickStat& click, CueSense sense) {
    return store.tag(std::span(&click, 1), 0, sense);
}

CueSense senseAlone(const ClickStat& click, const LabNotes& store) {
    return cueSenseOf(std::span(&click, 1), 0, store.cueTags());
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

    // Thresholds the wrong way round still give a share between 0 and 1.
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
    // 300 units a second: 60 units is 0.2 s away, 15 units 0.05 s.
    CHECK_FALSE(tickDelay(60, 300, 0).has_value());
    CHECK(tickDelay(15, 300, 0).value() == doctest::Approx(0.05));
    CHECK(tickDelay(0, 300, 0).value() == doctest::Approx(0));

    // Behind the player, or at a speed that is not known, there is no tick.
    CHECK_FALSE(tickDelay(-1, 300, 0).has_value());
    CHECK_FALSE(tickDelay(0, 0, 0).has_value());
    CHECK_FALSE(tickDelay(15, -300, 0).has_value());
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
        LabNotes store = LabNotes::load(path);
        CHECK(store.timings().empty());
        LabTiming found = timing(false, 105, 101.5, 1766473200123);
        found.kind = {false, 2, 2};
        found.grain = 0.125;
        found.clicks = 3;
        REQUIRE(store.add(found));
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
    CHECK(read.timeMs == 1766473200123);
}

TEST_CASE("a new lab timing takes the place of the old one for the same click only") {
    LabNotes store = LabNotes::load(scratchFile("replace"));
    REQUIRE(store.add(timing(true, 105, 101, 1)));
    REQUIRE(store.add(timing(false, 105, 90, 2)));      // a release at the same place
    REQUIRE(store.add(timing(true, 300, 280, 3)));      // a press far away

    REQUIRE(store.add(timing(true, 108, 102, 4)));

    REQUIRE(store.timings().size() == 3);
    CHECK(store.timings()[0].timeMs == 2);
    CHECK(store.timings()[1].timeMs == 3);
    CHECK(store.timings()[2].timeMs == 4);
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

    CHECK_FALSE(store.add(broken));
    CHECK_FALSE(store.add(inverted));
    // What a reload would drop is not saved either.
    CHECK_FALSE(store.add(crowded));
    CHECK_FALSE(store.add(exact));
    CHECK_FALSE(store.add(coarse));
    CHECK(store.timings().empty());
}

TEST_CASE("a lab timings file that is not understood is an empty store that the next save replaces") {
    const auto path = scratchFile("broken");
    std::filesystem::create_directories(path.parent_path());
    std::ofstream(path) << R"({"v":1,"timings":[{"push":true,"button":9}, 5]} trailing)";

    LabNotes store = LabNotes::load(path);
    CHECK(store.timings().empty());
    REQUIRE(store.add(timing(true, 105, 101, 1)));
    REQUIRE(store.save());

    CHECK(LabNotes::load(path).timings().size() == 1);
}

TEST_CASE("a lab timings file keeps the entries it understands") {
    const auto path = scratchFile("partial");
    std::filesystem::create_directories(path.parent_path());
    std::ofstream(path) << R"({"v":1,"timings":[{"push":true,"button":9},)"
        R"({"push":true,"button":1,"player":1,"baseline_x":105,"x":101,"low_x":99,"high_x":103,"grain":1,)"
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
                            << fields << R"(,"time_ms":7}]})";
        return LabNotes::load(path).timings().size();
    };

    CHECK(kept("most-clicks", R"("low_x":99,"high_x":103,"grain":1,"clicks":1000)") == 1);
    CHECK(kept("too-many-clicks", R"("low_x":99,"high_x":103,"grain":1,"clicks":1001)") == 0);
    // A window the wrong way round.
    CHECK(kept("inverted", R"("low_x":103,"high_x":99,"grain":1,"clicks":1)") == 0);
    CHECK(kept("eighth-of-a-step", R"("low_x":99,"high_x":103,"grain":0.125,"clicks":1)") == 1);
    CHECK(kept("no-grain", R"("low_x":99,"high_x":103,"clicks":1)") == 0);
    CHECK(kept("more-than-a-step", R"("low_x":99,"high_x":103,"grain":2,"clicks":1)") == 0);
}

TEST_CASE("cue tags survive a save and a reload beside the timings") {
    const auto path = scratchFile("tags");
    {
        LabNotes store = LabNotes::load(path);
        REQUIRE(store.add(timing(true, 105, 101, 1)));
        const std::vector<ClickStat> clicks = {tagged({true, 1, 1}, 100, 110), tagged({false, 2, 2}, 295, 305)};
        REQUIRE(store.tag(clicks, 0, CueSense::Visual));
        REQUIRE(store.tag(clicks, 1, CueSense::None));
        REQUIRE(store.save());
    }

    const LabNotes store = LabNotes::load(path);

    CHECK(store.timings().size() == 1);
    REQUIRE(store.cueTags().size() == 2);
    CHECK(store.cueTags()[0].kind == ClickKind{true, 1, 1});
    CHECK(store.cueTags()[0].place == 0);
    CHECK(store.cueTags()[0].lowX == 100);
    CHECK(store.cueTags()[0].highX == 110);
    CHECK(store.cueTags()[0].sense == CueSense::Visual);
    CHECK(store.cueTags()[1].kind == ClickKind{false, 2, 2});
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
    for (std::size_t click = 0; click < clicks.size(); ++click) REQUIRE(store.tag(clicks, click, CueSense::Visual));

    REQUIRE(store.tag(clicks, 0, CueSense::Audio));

    CHECK(store.cueTags().size() == 3);
    CHECK(sense(0) == CueSense::Audio);
    CHECK(sense(1) == CueSense::Visual);
    CHECK(sense(2) == CueSense::Visual);

    REQUIRE(store.tag(clicks, 0, CueSense::Unset));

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

    REQUIRE(store.tag(clicks, 0, CueSense::Visual));
    CHECK(sense(0) == CueSense::Visual);
    CHECK(sense(2) == CueSense::Unset);

    REQUIRE(store.tag(clicks, 2, CueSense::Audio));
    CHECK(sense(0) == CueSense::Visual);
    CHECK(sense(2) == CueSense::Audio);

    REQUIRE(store.tag(clicks, 2, CueSense::Unset));
    CHECK(sense(0) == CueSense::Visual);
    CHECK(sense(2) == CueSense::Unset);
}

TEST_CASE("a click keeps its cue tag when more passes make its range overlap its neighbour's") {
    LabNotes store = LabNotes::load(scratchFile("overlap-later"));
    // After three passes the two presses are apart, and the second is
    // tagged.
    const std::vector<ClickStat> first = {
        tagged({true, 1, 1}, 110, 125),
        tagged({false, 1, 1}, 118, 135),
        tagged({true, 1, 1}, 130, 150),
    };
    REQUIRE(store.tag(first, 2, CueSense::Audio));

    // More passes widen every range. The first press now reaches all of
    // the range the tag was set with.
    const std::vector<ClickStat> later = {
        tagged({true, 1, 1}, 95, 150),
        tagged({false, 1, 1}, 105, 170),
        tagged({true, 1, 1}, 120, 185),
    };
    CHECK(cueSenseOf(later, 0, store.cueTags()) == CueSense::Unset);
    CHECK(cueSenseOf(later, 2, store.cueTags()) == CueSense::Audio);

    REQUIRE(store.tag(later, 2, CueSense::Unset));
    CHECK(store.cueTags().empty());
}

TEST_CASE("a cue tag from a section that starts elsewhere by now is for no click") {
    LabNotes store = LabNotes::load(scratchFile("recut"));
    // A jump, then three presses of a ship part whose ranges overlap.
    const std::vector<ClickStat> ship = {
        tagged({true, 1, 1}, 110, 150),
        tagged({false, 1, 1}, 120, 165),
        tagged({true, 1, 1}, 130, 185),
        tagged({false, 1, 1}, 140, 200),
        tagged({true, 1, 1}, 150, 220),
    };
    std::vector<ClickStat> whole = {tagged({true, 1, 1}, 50, 50), tagged({false, 1, 1}, 60, 60)};
    whole.insert(whole.end(), ship.begin(), ship.end());
    REQUIRE(store.tag(whole, 2, CueSense::Visual));
    REQUIRE(store.tag(whole, 4, CueSense::Audio));

    // An anchor between the jump and the ship part: the section starts with
    // the first press of the ship part, and every place is two less.
    for (std::size_t click = 0; click < ship.size(); ++click) {
        CHECK(cueSenseOf(ship, click, store.cueTags()) == CueSense::Unset);
    }
    // The section as it was has its tags.
    CHECK(cueSenseOf(whole, 2, store.cueTags()) == CueSense::Visual);
    CHECK(cueSenseOf(whole, 4, store.cueTags()) == CueSense::Audio);

    // A click of the shorter section is tagged by itself: the click at its
    // place of the whole section, and the click it is there, keep theirs.
    REQUIRE(store.tag(ship, 2, CueSense::None));
    CHECK(cueSenseOf(ship, 2, store.cueTags()) == CueSense::None);
    CHECK(cueSenseOf(whole, 2, store.cueTags()) == CueSense::Visual);
    CHECK(cueSenseOf(whole, 4, store.cueTags()) == CueSense::Audio);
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
    // the other's centre.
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
    LabNotes store = LabNotes::load(scratchFile("neighbours"));
    REQUIRE(tagAlone(store, tagged({true, 1, 1}, 110, 114), CueSense::Audio));

    // The press before it, four units away.
    const ClickStat before = tagged({true, 1, 1}, 100, 106);
    CHECK(senseAlone(before, store) == CueSense::Unset);

    // Tagging that press leaves the neighbour's tag alone.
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
    REQUIRE(store.tag(soon, 1, CueSense::Visual));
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
    CHECK_FALSE(store.tag(std::span(&only, 1), 1, CueSense::Visual));
    // A first click that a reload would not keep the range of.
    const std::vector<ClickStat> badStart = {tagged({true, 1, 1}, 60, 50), only};
    CHECK_FALSE(store.tag(badStart, 1, CueSense::Visual));
    // The last place a reload keeps, and the one after it.
    const std::vector<ClickStat> endless(100'002, only);
    CHECK_FALSE(store.tag(endless, 100'001, CueSense::Visual));
    CHECK(store.cueTags().empty());
    CHECK(store.tag(endless, 100'000, CueSense::Visual));

    const auto path = scratchFile("read-tags");
    std::filesystem::create_directories(path.parent_path());
    const std::string first = R"("first_low_x":40,"first_high_x":50)";
    std::ofstream(path) << std::string(R"({"v":1,"timings":[],"cue_tags":[)") +
        R"({"push":true,"button":1,"player":1,"place":4,"low_x":100,"high_x":110,)" + first + R"(,"cue":"audio"},)"
        R"({"push":true,"button":1,"player":1,"place":4,"low_x":200,"high_x":210,)" + first + R"(,"cue":"smell"},)"
        R"({"push":true,"button":1,"player":3,"place":4,"low_x":300,"high_x":310,)" + first + R"(,"cue":"audio"},)"
        R"({"push":true,"button":1,"player":1,"place":4,"low_x":400,"high_x":410,)" + first + R"(,"cue":"unset"},)"
        R"({"push":true,"button":1,"player":1,"place":4,"low_x":510,"high_x":500,)" + first + R"(,"cue":"audio"},)"
        R"({"push":true,"button":1,"player":1,"place":4,"low_x":600,)" + first + R"(,"cue":"audio"},)"
        R"({"push":true,"button":1,"player":1,"low_x":700,"high_x":710,)" + first + R"(,"cue":"audio"},)"
        R"({"push":true,"button":1,"player":1,"place":-1,"low_x":800,"high_x":810,)" + first + R"(,"cue":"audio"},)"
        R"({"push":true,"button":1,"player":1,"place":1.5,"low_x":900,"high_x":910,)" + first + R"(,"cue":"audio"},)"
        R"({"push":true,"button":1,"player":1,"place":4294967296,"low_x":950,"high_x":960,)" + first
        + R"(,"cue":"audio"},)"
        R"({"push":true,"button":1,"player":1,"place":4,"low_x":970,"high_x":980,"first_high_x":50,"cue":"audio"},)"
        R"({"push":true,"button":1,"player":1,"place":100001,"low_x":982,"high_x":984,)" + first
        + R"(,"cue":"audio"},)"
        R"({"push":true,"button":1,"player":1,"place":4,"low_x":986,"high_x":988,)" + first + R"(,"cue":7},)"
        R"({"push":true,"button":1,"player":1,"place":4,"low_x":990,"high_x":995,"first_low_x":50,)"
        R"("first_high_x":40,"cue":"audio"}, 7]})";

    const LabNotes read = LabNotes::load(path);

    REQUIRE(read.cueTags().size() == 1);
    CHECK(read.cueTags()[0].place == 4);
    CHECK(read.cueTags()[0].firstHighX == 50);
    CHECK(read.cueTags()[0].lowX == 100);
    CHECK(read.cueTags()[0].sense == CueSense::Audio);
}
