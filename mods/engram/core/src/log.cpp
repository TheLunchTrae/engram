#include "engram/log.hpp"

#include "engram/file.hpp"

#include "records.hpp"

#include <cmath>
#include <cstdint>
#include <fstream>
#include <system_error>
#include <unordered_map>
#include <vector>

namespace engram {

namespace {

double rounded(double value, double scale) {
    return std::round(value * scale) / scale;
}

double pct(double value) { return rounded(value, 1e4); }
double pos(double value) { return rounded(value, 1e2); }

// Later than any real attempt, and small enough that arithmetic on times and
// calendar days cannot overflow.
constexpr std::int64_t kMaxTimeMs = 32'503'680'000'000;     // the year 3000
constexpr std::int64_t kMaxTzOffsetMin = 24 * 60;
constexpr double kMaxPosition = 1e12;

// Reads the fields of one record. A field that is absent keeps its default; a
// field of the wrong type or outside its range spoils the record, and so does
// a required field that is absent.
class Record {
public:
    explicit Record(const Json& json) : m_json(json) {}
    bool ok() const { return m_ok; }

    template <class Int>
    void integer(const char* key, Int& out, std::int64_t low, std::int64_t high, bool required = false) {
        const Json* value = find(key, required);
        if (!value) return;
        // Unsigned values past the signed range would wrap.
        if (!value->is_number_integer()
            || (value->is_number_unsigned() && value->get<std::uint64_t>() > static_cast<std::uint64_t>(high))) {
            m_ok = false;
            return;
        }
        const auto number = value->get<std::int64_t>();
        if (number < low || number > high) {
            m_ok = false;
            return;
        }
        out = static_cast<Int>(number);
    }

    void integer(const char* key, std::optional<int>& out, std::int64_t low, std::int64_t high) {
        int value = 0;
        if (!find(key, false)) return;
        integer(key, value, low, high);
        if (m_ok) out = value;
    }

    void number(const char* key, double& out, double low, double high, bool required = false) {
        const Json* value = find(key, required);
        if (!value) return;
        if (!value->is_number()) {
            m_ok = false;
            return;
        }
        const double number = value->get<double>();
        // Written this way around so that NaN fails too.
        if (!(number >= low && number <= high)) {
            m_ok = false;
            return;
        }
        out = number;
    }

    void number(const char* key, std::optional<double>& out, double low, double high) {
        if (!find(key, false)) return;
        double value = 0;
        const bool wasOk = m_ok;
        number(key, value, low, high);
        if (wasOk && m_ok) out = value;
    }

    void flag(const char* key, bool& out) {
        const Json* value = find(key, false);
        if (!value) return;
        if (!value->is_boolean()) {
            m_ok = false;
            return;
        }
        out = value->get<bool>();
    }

    void text(const char* key, std::string& out, bool required = false) {
        const Json* value = find(key, required);
        if (!value) return;
        if (!value->is_string()) {
            m_ok = false;
            return;
        }
        out = value->get<std::string>();
    }

    // A seed is held as a string of digits.
    void seed(const char* key, std::optional<std::uint64_t>& out) {
        std::string digits;
        if (!find(key, false)) return;
        text(key, digits);
        if (!m_ok) return;
        if (const auto parsed = seedFromText(digits)) out = *parsed;
        else m_ok = false;
    }

    template <class Enum>
    void named(const char* key, Enum& out, std::optional<Enum> (*parse)(std::string_view), bool required = false) {
        std::string name;
        if (!find(key, required)) return;
        text(key, name);
        if (!m_ok) return;
        if (const auto parsed = parse(name)) out = *parsed;
        else m_ok = false;
    }

private:
    const Json* find(const char* key, bool required) {
        const auto it = m_json.find(key);
        if (it == m_json.end() || it->is_null()) {
            if (required) m_ok = false;
            return nullptr;
        }
        return &*it;
    }

    const Json& m_json;
    bool m_ok = true;
};

bool decodeAttempt(const Json& json, Attempt& out) {
    Record record(json);
    record.number("start_pct", out.startPct, 0, 100, true);
    record.number("end_pct", out.endPct, 0, 100, true);
    record.named("outcome", out.outcome, outcomeFromString, true);
    record.integer("t", out.timeMs, 0, kMaxTimeMs, true);
    record.named("mode", out.mode, modeFromString);
    record.named("source", out.source, sourceFromString);
    record.integer("level_id", out.levelId, INT64_MIN, INT64_MAX);
    record.text("id", out.id);
    record.text("session", out.session);
    record.integer("tz", out.tzOffsetMin, -kMaxTzOffsetMin, kMaxTzOffsetMin);
    record.integer("dur_ms", out.durationMs, 0, kMaxTimeMs);
    record.number("start_x", out.startX, -kMaxPosition, kMaxPosition);
    record.number("end_x", out.endX, -kMaxPosition, kMaxPosition);
    record.number("level_len", out.levelLength, 0, kMaxPosition);
    record.integer("level_version", out.levelVersion, 1, INT32_MAX);
    record.number("pct_res", out.pctResolution, 0, 100);
    record.flag("speedhack", out.speedhack);
    record.flag("noclip", out.noclip);
    record.flag("playback", out.playback);
    record.seed("seed", out.seed.state);
    record.named("seed_from", out.seed.source, seedSourceFromString);
    record.text("case", out.seed.caseName);
    return record.ok();
}

bool decodeAggregate(const Json& json, Aggregate& out) {
    Record record(json);
    record.number("start_pct", out.startPct, 0, 100, true);
    record.number("end_pct", out.endPct, 0, 100, true);
    record.integer("count", out.count, 1, kMaxAggregateCount, true);
    record.named("outcome", out.outcome, outcomeFromString, true);
    record.named("mode", out.mode, modeFromString);
    record.named("source", out.source, sourceFromString);
    record.integer("level_id", out.levelId, INT64_MIN, INT64_MAX);
    record.number("pct_res", out.pctResolution, 0, 100);
    return record.ok();
}

bool decodeImport(const Json& json, ImportMarker& out) {
    Record record(json);
    record.named("source", out.source, sourceFromString, true);
    record.integer("t", out.timeMs, 0, kMaxTimeMs);
    record.integer("attempts", out.attempts, 0, INT32_MAX);
    record.integer("aggregates", out.aggregates, 0, INT32_MAX);
    record.integer("aggregate_runs", out.aggregateRuns, 0, INT32_MAX);
    record.integer("skipped_cheated", out.skippedCheated, 0, INT32_MAX);
    record.integer("skipped_overlap", out.skippedOverlap, 0, INT32_MAX);
    record.integer("skipped_invalid", out.skippedInvalid, 0, INT32_MAX);
    record.text("note", out.note);
    return record.ok();
}

} // namespace

Json toJson(const Attempt& attempt) {
    Json json;
    json["type"] = "attempt";
    json["v"] = kLogVersion;
    json["level_id"] = attempt.levelId;
    if (!attempt.id.empty()) json["id"] = attempt.id;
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
    if (attempt.playback) json["playback"] = true;
    json["source"] = nameOf(attempt.source);
    json["imported"] = attempt.imported();
    json["pct_res"] = attempt.pctResolution;
    if (attempt.levelLength) json["level_len"] = pos(*attempt.levelLength);
    if (attempt.levelVersion) json["level_version"] = *attempt.levelVersion;
    if (attempt.seed.state) json["seed"] = seedText(*attempt.seed.state);
    if (attempt.seed.source != SeedSource::Game) json["seed_from"] = nameOf(attempt.seed.source);
    if (attempt.seed.source == SeedSource::Case) json["case"] = attempt.seed.caseName;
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
    json["skipped_invalid"] = marker.skippedInvalid;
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
    if (json.is_object()) {
        Record header(json);
        header.text("type", type, true);
        header.integer("v", version, kLogVersion, kLogVersion, true);
        if (!header.ok()) type.clear();
    }
    if (type.empty()) {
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

LevelLog readLog(std::string_view text) {
    LevelLog log;
    while (!text.empty()) {
        const auto end = text.find('\n');
        decodeLine(text.substr(0, end), log);
        if (end == std::string_view::npos) break;
        text.remove_prefix(end + 1);
    }
    return log;
}

std::optional<LevelLog> readLogFile(const std::filesystem::path& path) {
    std::error_code error;
    const auto status = std::filesystem::status(path, error);
    if (status.type() == std::filesystem::file_type::not_found) return LevelLog{};

    const auto text = readFile(path);
    if (!text) return std::nullopt;
    return readLog(*text);
}

bool LogWriter::open(const std::filesystem::path& path) {
    close();

    std::error_code ec;
    if (path.has_parent_path()) std::filesystem::create_directories(path.parent_path(), ec);

    bool torn = false;
    {
        std::ifstream in(path, std::ios::binary | std::ios::ate);
        if (in && in.tellg() > 0) {
            in.seekg(-1, std::ios::end);
            char last = '\n';
            in.get(last);
            torn = last != '\n';
        }
    }

    // Unbuffered: a failed write then leaves nothing in the stream that a
    // later flush could write behind the fragment. Standard libraries differ
    // on when they accept the request, before the file is open or after, and
    // ignore it at the other time, so it is made at both.
    m_out.rdbuf()->pubsetbuf(nullptr, 0);
    m_out.open(path, std::ios::binary | std::ios::app);
    if (!m_out) {
        m_out.clear();
        return false;
    }
    m_out.rdbuf()->pubsetbuf(nullptr, 0);
    m_torn = torn;
    return true;
}

bool LogWriter::append(std::string_view text) {
    if (!m_out.is_open()) return false;

    m_pending.clear();
    if (m_torn) m_pending += '\n';
    m_pending += text;
    m_pending += '\n';

    m_out.clear();
    m_out.write(m_pending.data(), static_cast<std::streamsize>(m_pending.size()));
    m_out.flush();
    m_torn = !m_out.good();
    return !m_torn;
}

void LogWriter::close() {
    if (m_out.is_open()) m_out.close();
    m_out.clear();
    m_torn = false;
}

bool LogFile::open(const std::filesystem::path& path) {
    close();
    auto log = readLogFile(path);
    if (!log || !m_writer.open(path)) return false;
    m_log = std::move(*log);
    m_path = path;
    return true;
}

void LogFile::close() {
    m_writer.close();
    m_log = {};
    m_path.clear();
    m_lost = 0;
}

bool LogFile::append(const Attempt& attempt) {
    if (!isOpen()) return false;

    // Memory takes the record as the reader sees the line, and a line the
    // reader would refuse is not written: the two hold the same records.
    const std::string line = encodeLine(attempt);
    LevelLog decoded;
    decodeLine(line, decoded);
    if (decoded.attempts.size() != 1 || !m_writer.append(line)) {
        ++m_lost;
        return false;
    }
    m_log.attempts.push_back(std::move(decoded.attempts.front()));
    return true;
}

namespace {

// What makes an imported record the same record on a second try of an
// import. The local offset is worked out again at every try and a count can
// have grown in between, so neither takes part.
std::string importKey(Attempt attempt) {
    attempt.tzOffsetMin = 0;
    return encodeLine(attempt);
}

std::string importKey(Aggregate aggregate) {
    aggregate.count = 1;
    return encodeLine(aggregate);
}

} // namespace

bool LogFile::appendImport(const ImportResult& result, const ImportMarker& marker) {
    if (!isOpen()) return false;
    // An interrupted import is finished from the source it began with.
    if (const auto begun = m_log.importedSource(); begun && *begun != marker.source) return false;

    // Counted, not just noted: two runs in one second with the same percents
    // are two records.
    std::unordered_map<std::string, int> present;
    for (const auto& attempt : m_log.attempts) {
        if (attempt.imported()) ++present[importKey(attempt)];
    }
    for (const auto& aggregate : m_log.aggregates) ++present[importKey(aggregate)];

    LevelLog added;
    std::string block;
    const auto add = [&](const std::string& key, const std::string& line) {
        if (const auto held = present.find(key); held != present.end() && held->second > 0) {
            --held->second;
            return;
        }
        const int refused = added.malformedLines;
        decodeLine(line, added);
        if (added.malformedLines != refused) return;
        block += line;
        block += '\n';
    };
    for (const auto& attempt : result.attempts) add(importKey(attempt), encodeLine(attempt));
    for (const auto& aggregate : result.aggregates) add(importKey(aggregate), encodeLine(aggregate));
    const std::string last = encodeLine(marker);
    decodeLine(last, added);
    // A marker the reader would refuse would never close the import.
    if (added.imports.empty()) return false;
    block += last;

    if (!m_writer.append(block)) {
        // Part of the block may have reached the file, and even all of it but
        // the final newline. Memory takes what the file holds, which is also
        // what a second try must leave out. If the file cannot be read back,
        // memory can no longer be trusted to match it, and the log closes.
        auto onDisk = readLogFile(m_path);
        if (!onDisk) {
            close();
            return false;
        }
        m_log = std::move(*onDisk);
        return m_log.hasImport();
    }
    m_log.attempts.insert(m_log.attempts.end(), added.attempts.begin(), added.attempts.end());
    m_log.aggregates.insert(m_log.aggregates.end(), added.aggregates.begin(), added.aggregates.end());
    m_log.imports.insert(m_log.imports.end(), added.imports.begin(), added.imports.end());
    return true;
}

} // namespace engram
