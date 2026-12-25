#include "engram/export.hpp"

#include "support.hpp"

#include <doctest/doctest.h>
#include <nlohmann/json.hpp>

using namespace engram;
using test::ClickScene;
using test::LogBuilder;
using test::press;
using test::release;
using Json = nlohmann::json;

namespace {

const ClickLog kNoClicks;
const std::vector<LabTiming> kNoTimings;
const std::vector<CueTag> kNoTags;

LevelRecords records(const LevelLog& log) {
    return {log, kNoClicks, kNoTimings, kNoTags};
}

LogBuilder sampleLog() {
    LogBuilder builder;
    builder.died(40, 55, 3).completed(40, 2).died(0, 50, 2);
    builder.log.attempts[0].session = "s2";
    builder.log.attempts[1].session = "s2";
    Aggregate history;
    history.startPct = 0;
    history.endPct = 20;
    history.count = 6;
    builder.log.aggregates.push_back(history);
    ImportMarker marker;
    marker.aggregates = 1;
    builder.log.imports.push_back(marker);
    return builder;
}

ExportInfo info() {
    ExportInfo result;
    result.levelKey = "4284013";
    result.levelName = "Example";
    result.levelId = 4284013;
    result.generatedAtMs = 99;
    result.modVersion = "v0.1.0";
    result.schedulerMode = SchedulerMode::BackwardChain;
    return result;
}

} // namespace

TEST_CASE("a level export carries the schema, the analysis and every record") {
    const LogBuilder builder = sampleLog();

    const Json json = Json::parse(exportLevel(records(builder.log), {}, info()));

    CHECK(json["schema"] == "engram.export");
    CHECK(json["schema_version"] == kExportSchemaVersion);
    CHECK(json["kind"] == "level");
    CHECK(json["level"]["id"] == 4284013);
    CHECK(json["level"]["key"] == "4284013");
    CHECK(json["config"]["acquire_passes"] == 5);

    REQUIRE(json["anchors"].size() == 2);
    CHECK(json["anchors"][0]["level_start"] == true);
    CHECK(json["anchors"][1]["pct"] == 40);

    REQUIRE(json["sections"].size() == 2);
    CHECK(json["sections"][1]["all"]["total"] == 7);
    CHECK(json["sections"][1]["all"]["passes"] == 2);
    CHECK(json["sections"][1]["mastery"] == "acquiring");
    CHECK(json["sections"][1]["recent_cold"]["total"] == 3);
    CHECK(json["sections"][1]["recent_cold_days"]["total"] == 1);
    CHECK(json["sections"][0]["imported"]["total"] == 6);
    CHECK(json["sections"][0]["attempts_to_criterion"].is_null());

    // The one stretch of two sections: only the runs from 0% entered it.
    REQUIRE(json["ranges"].size() == 1);
    CHECK(json["ranges"][0]["first_section"] == 0);
    CHECK(json["ranges"][0]["last_section"] == 1);
    CHECK(json["ranges"][0]["all"]["total"] == 2);
    CHECK(json["ranges"][0]["imported"]["total"] == 6);

    CHECK(json["recommendation"]["mode"] == "backward-chain");
    CHECK(json["recommendation"]["start_anchor"] == 1);
    CHECK(json["attempts"].size() == 7);
    CHECK(json["aggregates"].size() == 1);
    CHECK(json["imports"].size() == 1);
}

TEST_CASE("a session export holds only that session's attempts") {
    const LogBuilder builder = sampleLog();

    const Json json = Json::parse(exportSession(records(builder.log), {}, info(), "s2"));

    CHECK(json["kind"] == "session");
    CHECK(json["session"] == "s2");
    CHECK(json["anchors"].size() == 2);
    CHECK(json["attempts"].size() == 2);
    CHECK(json["sections"][1]["all"]["total"] == 2);
    CHECK(json["sections"][0]["imported"]["total"] == 0);
    CHECK_FALSE(json.contains("aggregates"));
    CHECK_FALSE(json.contains("recommendation"));
}

TEST_CASE("a level export carries click statistics, cues, lab timings, cue tags and every click with its song time") {
    ClickScene scene;
    for (const double x : {100.0, 102.0, 104.0, 106.0, 108.0}) scene.pass({press(x)});
    scene.death(150, {press(96)}, 4);
    LabTiming timing;
    timing.kind = {true, 1, 1};
    timing.baselineX = 104;
    timing.x = 105.5;
    timing.lowX = 103;
    timing.highX = 108;
    timing.grain = 0.125;
    timing.highOpen = true;
    timing.place = ClickPlace{0, 0, 104};
    const std::vector<LabTiming> timings = {timing};
    const std::vector<CueTag> tags = {{{true, 1, 1}, 12.5, 3, 100, 108, 40, 48, CueSense::Audio}};
    Config config;
    config.clickMinPasses = 5;

    const Json json = Json::parse(exportLevel({scene.log, scene.clicks, timings, tags}, config, info()));

    CHECK(json["config"]["click_min_passes"] == 5);
    REQUIRE(json["click_sections"].size() == 1);
    const Json& section = json["click_sections"][0];
    CHECK(section["state"] == "ready");
    CHECK(section["passes"] == 5);
    CHECK(section["deaths"] == 4);
    REQUIRE(section["patterns"].size() == 1);
    const Json& click = section["patterns"][0]["clicks"][0];
    CHECK(click["push"] == true);
    CHECK(click["centre_x"] == 104);
    CHECK(click["song_ms"] == 416);
    CHECK(click["bias_x"] == -4);
    CHECK(click["bias_ms"].get<double>() == doctest::Approx(-13.333).epsilon(0.001));
    CHECK(click["deaths"]["early"] == 4);
    CHECK(click["latest_deaths"]["early"] == 4);
    CHECK(click["death_share"] == 1);
    CHECK(click["killer"] == true);

    REQUIRE(json["ranked_clicks"].size() == 1);
    CHECK(json["ranked_clicks"][0]["deaths"] == 4);
    REQUIRE(json["cues"].size() == 1);
    CHECK(json["cues"][0]["x"] == 105.5);
    CHECK(json["cues"][0]["from_lab"] == true);
    REQUIRE(json["lab_timings"].size() == 1);
    CHECK(json["lab_timings"][0]["baseline_x"] == 104);
    CHECK(json["lab_timings"][0]["grain"] == 0.125);
    CHECK(json["lab_timings"][0]["low_open"] == false);
    CHECK(json["lab_timings"][0]["high_open"] == true);
    CHECK(json["lab_timings"][0]["place"] == 0);
    REQUIRE(json["cue_tags"].size() == 1);
    CHECK(json["cue_tags"][0]["anchor_pct"] == 12.5);
    CHECK(json["cue_tags"][0]["place"] == 3);
    CHECK(json["cue_tags"][0]["first_low_x"] == 40);
    CHECK(json["cue_tags"][0]["low_x"] == 100);
    CHECK(json["cue_tags"][0]["high_x"] == 108);
    CHECK(json["cue_tags"][0]["cue"] == "audio");

    REQUIRE(json["click_tracks"].size() == 9);
    CHECK(json["click_tracks"][0]["attempt"] == "a1");
    CHECK(json["attempts"][0]["id"] == "a1");
    CHECK(json["click_tracks"][0]["clicks"][0]["song_ms"] == 400);
    CHECK(json["click_tracks"][0]["clicks"][0]["time_ms"].is_null());
}

TEST_CASE("an exported click has its measured range, spread and the gap to the next one") {
    ClickScene scene;
    // The two clicks move independently of each other.
    for (const double x : {100.0, 109.0}) {
        for (const double y : {140.0, 150.0}) scene.pass({press(x), release(y)});
    }
    scene.death(160, {press(100), release(140)}, 2);
    Config config;
    config.clickMinPasses = 4;

    const Json json = Json::parse(exportLevel({scene.log, scene.clicks, kNoTimings, kNoTags}, config, info()));

    const Json& pattern = json["click_sections"][0]["patterns"][0];
    const Json& click = pattern["clicks"][0];
    CHECK(click["index"] == 0);
    CHECK(click["low_x"] == 100);
    CHECK(click["high_x"] == 109);
    CHECK(click["speed"] == 300);
    CHECK(click["window_ms"].get<double>() == doctest::Approx(30));
    CHECK(click["centre_x"] == 104.5);
    // Four of the six runs that made it were at 100.
    CHECK(click["typical_x"] == 100);
    CHECK(click["spread_ms"].get<double>() == doctest::Approx(click["spread_x"].get<double>() / 0.3));
    CHECK(click["samples"] == 6);

    REQUIRE(pattern["links"].size() == 1);
    const Json& link = pattern["links"][0];
    CHECK(link["first"] == 0);
    CHECK(link["second"] == 1);
    CHECK(link["low_gap"] == 31);
    CHECK(link["high_gap"] == 50);
    CHECK(link["correlation"].get<double>() == doctest::Approx(0));
    CHECK(pattern["chains"].empty());
}

TEST_CASE("a stretch that only imported runs have a result for is an exported range") {
    LogBuilder builder;
    builder.aborted(40, 40, 3);
    Aggregate history;
    history.startPct = 0;
    history.endPct = 60;
    history.count = 4;
    builder.log.aggregates.push_back(history);

    const Json json = Json::parse(exportLevel(records(builder.log), {}, info()));

    REQUIRE(json["ranges"].size() == 1);
    CHECK(json["ranges"][0]["all"]["total"] == 0);
    CHECK(json["ranges"][0]["imported"]["total"] == 4);
}

TEST_CASE("an export has every logged click, and little beyond it") {
    ClickScene scene;
    scene.pass({press(100), release(130)}, 3);
    scene.clicks.tracks.push_back({"of no attempt", {press(5)}, false});
    scene.pass(std::vector<Click>(200, press(200)), 5);

    const std::string text = exportLevel({scene.log, scene.clicks, kNoTimings, kNoTags}, {}, info());

    const Json json = Json::parse(text);
    REQUIRE(json["click_tracks"].size() == 8);
    CHECK(json["click_tracks"][1]["attempt"] == "a2");
    CHECK(json["click_tracks"][1]["clicks"][1]["push"] == false);
    CHECK(json["click_tracks"][7]["clicks"].size() == 200);
    // A click is about 120 bytes. Spread over indented lines it is 290.
    CHECK(text.size() < 1000 * 150 + 20'000);

    // Without a single track the document is whole too.
    CHECK(Json::parse(exportLevel({scene.log, kNoClicks, kNoTimings, kNoTags}, {}, info()))["click_tracks"].empty());
}

TEST_CASE("a level export carries the saved cases and each attempt's seed, as text") {
    LogBuilder builder = sampleLog();
    builder.log.attempts[0].seed = {SeedSource::Case, 9'007'199'254'740'993ull, "Left path"};
    const std::vector<SavedCase> cases = {{"Left path", 40, 9'007'199'254'740'993ull}};

    const Json json = Json::parse(
        exportLevel({builder.log, kNoClicks, kNoTimings, kNoTags, cases}, {}, info())
    );

    REQUIRE(json["saved_cases"].size() == 1);
    CHECK(json["saved_cases"][0]["name"] == "Left path");
    CHECK(json["saved_cases"][0]["start_pct"] == 40);
    CHECK(json["saved_cases"][0]["seed"] == "9007199254740993");
    CHECK(json["attempts"][0]["seed"] == "9007199254740993");
    CHECK(json["attempts"][0]["seed_from"] == "case");
    CHECK(json["attempts"][0]["case"] == "Left path");
    CHECK_FALSE(json["attempts"][1].contains("seed"));
}

TEST_CASE("the export names a section that runs backward as its schema does") {
    ClickScene scene;
    scene.pass({press(100), release(200)}, 4);
    scene.pass({press(300), release(200)}, 4);
    Config config;
    config.clickMinPasses = 5;

    const Json json = Json::parse(exportLevel({scene.log, scene.clicks, kNoTimings, kNoTags}, config, info()));

    REQUIRE(json["click_sections"].size() == 1);
    CHECK(json["click_sections"][0]["state"] == "backwards");
}

TEST_CASE("a session export holds that session's click tracks and no click statistics") {
    ClickScene scene;
    scene.pass({press(100)}, 3);
    scene.log.attempts[1].session = "s2";

    const Json json = Json::parse(exportSession({scene.log, scene.clicks, kNoTimings, kNoTags}, {}, info(), "s2"));

    REQUIRE(json["click_tracks"].size() == 1);
    CHECK(json["click_tracks"][0]["attempt"] == "a2");
    CHECK_FALSE(json.contains("click_sections"));
    CHECK_FALSE(json.contains("lab_timings"));
}

TEST_CASE("a level name that is not UTF-8 does not stop an export") {
    const LogBuilder builder = sampleLog();
    ExportInfo named = info();
    named.levelName = "caf\xe9";

    const Json root = Json::parse(exportLevel(records(builder.log), {}, named));

    CHECK(root["level"]["key"] == "4284013");
}

TEST_CASE("a session export is named after its session only when the ID is plain") {
    CHECK(sessionExportName("1766473200123-a3f9", "stamp") == "session-1766473200123-a3f9.json");
    CHECK(sessionExportName("imported", "stamp") == "session-imported.json");
    // An ID from an edited log must not walk out of the export folder.
    CHECK(sessionExportName("x/../../../y", "stamp") == "session-stamp.json");
    CHECK(sessionExportName("a\\b", "stamp") == "session-stamp.json");
    CHECK(sessionExportName("", "stamp") == "session-stamp.json");
    // Longer than a file name may be.
    CHECK(sessionExportName(std::string(300, 'a'), "stamp") == "session-stamp.json");
}
