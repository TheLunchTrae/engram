#include "engram/log.hpp"

#include "records.hpp"

#include <cmath>
#include <fstream>
#include <istream>

namespace engram {

namespace {

double rounded(double value, double scale) {
    return std::round(value * scale) / scale;
}

double pct(double value) { return rounded(value, 1e4); }
double pos(double value) { return rounded(value, 1e2); }

template <class T>
bool read(const Json& json, const char* key, T& out) {
    const auto it = json.find(key);
    if (it == json.end() || it->is_null()) return false;
    try {
        out = it->get<T>();
        return true;
    } catch (const Json::exception&) {
        return false;
    }
}

bool readOptional(const Json& json, const char* key, std::optional<double>& out) {
    double value = 0;
    if (!read(json, key, value)) return false;
    out = value;
    return true;
}

bool decodeAttempt(const Json& json, Attempt& out) {
    std::string mode, outcome, source;
    if (!read(json, "start_pct", out.startPct) || !read(json, "end_pct", out.endPct)) return false;
    if (!read(json, "outcome", outcome)) return false;
    const auto parsedOutcome = outcomeFromString(outcome);
    if (!parsedOutcome) return false;
    out.outcome = *parsedOutcome;

    if (read(json, "mode", mode)) {
        const auto parsed = modeFromString(mode);
        if (!parsed) return false;
        out.mode = *parsed;
    }
    if (read(json, "source", source)) {
        const auto parsed = sourceFromString(source);
        if (!parsed) return false;
        out.source = *parsed;
    }
    read(json, "level_id", out.levelId);
    read(json, "session", out.session);
    read(json, "t", out.timeMs);
    read(json, "tz", out.tzOffsetMin);
    read(json, "dur_ms", out.durationMs);
    readOptional(json, "start_x", out.startX);
    readOptional(json, "end_x", out.endX);
    readOptional(json, "level_len", out.levelLength);
    read(json, "pct_res", out.pctResolution);
    read(json, "speedhack", out.speedhack);
    read(json, "noclip", out.noclip);
    return true;
}

bool decodeAggregate(const Json& json, Aggregate& out) {
    std::string mode, outcome, source;
    if (!read(json, "start_pct", out.startPct) || !read(json, "end_pct", out.endPct)) return false;
    if (!read(json, "count", out.count) || out.count <= 0) return false;
    if (!read(json, "outcome", outcome)) return false;
    const auto parsedOutcome = outcomeFromString(outcome);
    if (!parsedOutcome) return false;
    out.outcome = *parsedOutcome;
    if (read(json, "mode", mode)) {
        const auto parsed = modeFromString(mode);
        if (!parsed) return false;
        out.mode = *parsed;
    }
    if (read(json, "source", source)) {
        const auto parsed = sourceFromString(source);
        if (!parsed) return false;
        out.source = *parsed;
    }
    read(json, "level_id", out.levelId);
    read(json, "pct_res", out.pctResolution);
    return true;
}

bool decodeImport(const Json& json, ImportMarker& out) {
    std::string source;
    if (!read(json, "source", source)) return false;
    const auto parsed = sourceFromString(source);
    if (!parsed) return false;
    out.source = *parsed;
    read(json, "t", out.timeMs);
    read(json, "attempts", out.attempts);
    read(json, "aggregates", out.aggregates);
    read(json, "aggregate_runs", out.aggregateRuns);
    read(json, "skipped_cheated", out.skippedCheated);
    read(json, "skipped_overlap", out.skippedOverlap);
    read(json, "note", out.note);
    return true;
}

} // namespace

Json toJson(const Attempt& attempt) {
    Json json;
    json["type"] = "attempt";
    json["v"] = kLogVersion;
    json["level_id"] = attempt.levelId;
    json["session"] = attempt.session;
    json["t"] = attempt.timeMs;
    json["tz"] = attempt.tzOffsetMin;
    json["dur_ms"] = attempt.durationMs;
    json["mode"] = nameOf(attempt.mode);
    json["start_x"] = attempt.startX ? Json(pos(*attempt.startX)) : Json(nullptr);
    json["start_pct"] = pct(attempt.startPct);
    json["end_x"] = attempt.endX ? Json(pos(*attempt.endX)) : Json(nullptr);
    json["end_pct"] = pct(attempt.endPct);
    json["outcome"] = nameOf(attempt.outcome);
    json["speedhack"] = attempt.speedhack;
    json["noclip"] = attempt.noclip;
    json["source"] = nameOf(attempt.source);
    json["imported"] = attempt.imported();
    json["pct_res"] = attempt.pctResolution;
    if (attempt.levelLength) json["level_len"] = pos(*attempt.levelLength);
    return json;
}

Json toJson(const Aggregate& aggregate) {
    Json json;
    json["type"] = "aggregate";
    json["v"] = kLogVersion;
    json["level_id"] = aggregate.levelId;
    json["mode"] = nameOf(aggregate.mode);
    json["start_pct"] = pct(aggregate.startPct);
    json["end_pct"] = pct(aggregate.endPct);
    json["outcome"] = nameOf(aggregate.outcome);
    json["count"] = aggregate.count;
    json["source"] = nameOf(aggregate.source);
    json["imported"] = true;
    json["pct_res"] = aggregate.pctResolution;
    return json;
}

Json toJson(const ImportMarker& marker) {
    Json json;
    json["type"] = "import";
    json["v"] = kLogVersion;
    json["source"] = nameOf(marker.source);
    json["t"] = marker.timeMs;
    json["attempts"] = marker.attempts;
    json["aggregates"] = marker.aggregates;
    json["aggregate_runs"] = marker.aggregateRuns;
    json["skipped_cheated"] = marker.skippedCheated;
    json["skipped_overlap"] = marker.skippedOverlap;
    json["note"] = marker.note;
    return json;
}

namespace {

// One line, with bytes that are not UTF-8 replaced instead of throwing.
std::string line(const Json& json) {
    return json.dump(-1, ' ', false, Json::error_handler_t::replace);
}

} // namespace

std::string encodeLine(const Attempt& attempt) { return line(toJson(attempt)); }
std::string encodeLine(const Aggregate& aggregate) { return line(toJson(aggregate)); }
std::string encodeLine(const ImportMarker& marker) { return line(toJson(marker)); }

void decodeLine(std::string_view line, LevelLog& log) {
    if (line.find_first_not_of(" \t\r\n") == std::string_view::npos) return;

    const Json json = Json::parse(line, nullptr, false);
    std::string type;
    int version = 0;
    if (!json.is_object() || !read(json, "type", type) || !read(json, "v", version)
        || version != kLogVersion) {
        ++log.malformedLines;
        return;
    }

    bool ok = false;
    if (type == "attempt") {
        Attempt attempt;
        ok = decodeAttempt(json, attempt);
        if (ok) log.attempts.push_back(std::move(attempt));
    } else if (type == "aggregate") {
        Aggregate aggregate;
        ok = decodeAggregate(json, aggregate);
        if (ok) log.aggregates.push_back(aggregate);
    } else if (type == "import") {
        ImportMarker marker;
        ok = decodeImport(json, marker);
        if (ok) log.imports.push_back(std::move(marker));
    }
    if (!ok) ++log.malformedLines;
}

LevelLog readLog(std::istream& in) {
    LevelLog log;
    std::string line;
    while (std::getline(in, line)) decodeLine(line, log);
    return log;
}

LevelLog readLogFile(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return {};
    return readLog(in);
}

bool LogWriter::open(const std::filesystem::path& path) {
    close();

    std::error_code ec;
    if (path.has_parent_path()) std::filesystem::create_directories(path.parent_path(), ec);

    bool tornLine = false;
    {
        std::ifstream in(path, std::ios::binary | std::ios::ate);
        if (in && in.tellg() > 0) {
            in.seekg(-1, std::ios::end);
            char last = '\n';
            in.get(last);
            tornLine = last != '\n';
        }
    }

    m_out.open(path, std::ios::binary | std::ios::app);
    if (!m_out) return false;
    if (tornLine) m_out << '\n';
    return m_out.good();
}

bool LogWriter::append(std::string_view line) {
    if (!m_out.is_open()) return false;
    m_out << line << '\n';
    m_out.flush();
    return m_out.good();
}

void LogWriter::close() {
    if (m_out.is_open()) m_out.close();
    m_out.clear();
}

bool appendLines(const std::filesystem::path& path, const std::vector<std::string>& lines) {
    if (lines.empty()) return true;
    LogWriter writer;
    if (!writer.open(path)) return false;
    bool ok = true;
    for (const auto& line : lines) ok = writer.append(line) && ok;
    return ok;
}

} // namespace engram
