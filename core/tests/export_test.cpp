#include "engram/export.hpp"

#include "support.hpp"

#include <doctest/doctest.h>
#include <nlohmann/json.hpp>

using namespace engram;
using test::LogBuilder;
using Json = nlohmann::json;

namespace {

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

    const Json json = Json::parse(exportLevel(builder.log, {}, info()));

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

    const Json json = Json::parse(exportSession(builder.log, {}, info(), "s2"));

    CHECK(json["kind"] == "session");
    CHECK(json["session"] == "s2");
    CHECK(json["anchors"].size() == 2);
    CHECK(json["attempts"].size() == 2);
    CHECK(json["sections"][1]["all"]["total"] == 2);
    CHECK(json["sections"][0]["imported"]["total"] == 0);
    CHECK_FALSE(json.contains("aggregates"));
    CHECK_FALSE(json.contains("recommendation"));
}

TEST_CASE("a level name that is not UTF-8 does not stop an export") {
    const LogBuilder builder = sampleLog();
    ExportInfo named = info();
    named.levelName = "caf\xe9";

    const Json root = Json::parse(exportLevel(builder.log, {}, named));

    CHECK(root["level"]["key"] == "4284013");
}

TEST_CASE("a session export is named after its session only when the ID is plain") {
    CHECK(sessionExportName("1766473200123-a3f9", "stamp") == "session-1766473200123-a3f9.json");
    CHECK(sessionExportName("imported", "stamp") == "session-imported.json");
    // An ID from an edited log must not walk out of the export folder.
    CHECK(sessionExportName("x/../../../y", "stamp") == "session-stamp.json");
    CHECK(sessionExportName("a\\b", "stamp") == "session-stamp.json");
    CHECK(sessionExportName("", "stamp") == "session-stamp.json");
}
