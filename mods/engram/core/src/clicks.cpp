#include "engram/clicks.hpp"

#include "engram/file.hpp"

#include "records.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <system_error>
#include <utility>

namespace engram {

namespace {

constexpr double kMaxPosition = 1e12;
constexpr double kMaxTimeMs = 1e10;         // months: more than any attempt
constexpr double kMaxSpeed = 1e7;
constexpr std::int64_t kMaxStep = 4'294'967'295;    // the game's counter is 32 bits wide

double within(double value, double low, double high) {
    if (!std::isfinite(value)) return 0;
    return std::clamp(value, low, high);
}

double rounded(double value, double scale) {
    return std::round(value * scale) / scale;
}

// The columns of one click, in the order a line holds them.
enum Column { Step, Push, Button, Player, Time, X, Y, Pct, Song, Speed, ColumnCount };

// One value of a click's row, before it is known to be in its range.
struct Cell {
    enum class Type { Null, Integer, Number, Other };
    Type type = Type::Other;
    std::int64_t integer = 0;       // an Integer's value
    double number = 0;              // an Integer's and a Number's
};
using Row = std::array<Cell, ColumnCount>;

bool integerIn(const Cell& cell, std::int64_t low, std::int64_t high, std::int64_t& out) {
    out = cell.integer;
    return cell.type == Cell::Type::Integer && out >= low && out <= high;
}

bool numberIn(const Cell& cell, double low, double high, double& out) {
    out = cell.number;
    // Written this way around so that NaN fails too.
    return (cell.type == Cell::Type::Integer || cell.type == Cell::Type::Number) && out >= low && out <= high;
}

bool decodeClick(const Row& row, Click& out) {
    std::int64_t push = 0;
    std::int64_t button = 0;
    std::int64_t player = 0;
    if (!integerIn(row[Step], 0, kMaxStep, out.step) || !integerIn(row[Push], 0, 1, push)
        || !integerIn(row[Button], 1, 3, button) || !integerIn(row[Player], 1, 2, player)
        || !numberIn(row[X], -kMaxPosition, kMaxPosition, out.x)
        || !numberIn(row[Y], -kMaxPosition, kMaxPosition, out.y) || !numberIn(row[Pct], 0, 100, out.pct)
        || !numberIn(row[Song], -kMaxTimeMs, kMaxTimeMs, out.songMs)
        || !numberIn(row[Speed], 0, kMaxSpeed, out.speed)) {
        return false;
    }
    if (row[Time].type != Cell::Type::Null) {
        double time = 0;
        if (!numberIn(row[Time], -kMaxTimeMs, kMaxTimeMs, time)) return false;
        out.timeMs = time;
    }
    out.kind = {push == 1, static_cast<int>(button), static_cast<int>(player)};
    return true;
}

Cell cellOf(const Json& value) {
    if (value.is_null()) return {Cell::Type::Null};
    if (!value.is_number()) return {};
    // An unsigned value past the signed range would wrap, and is past the
    // range of every column of integers.
    const bool fits = value.is_number_integer()
        && !(value.is_number_unsigned() && value.get<std::uint64_t>() > static_cast<std::uint64_t>(INT64_MAX));
    if (!fits) return {Cell::Type::Number, 0, value.get<double>()};
    return {Cell::Type::Integer, value.get<std::int64_t>(), value.get<double>()};
}

void addTrack(ClickTrack track, ClickLog& log) {
    const auto first = std::find_if(track.clicks.begin(), track.clicks.end(), [](const Click& click) {
        return click.kind != kRespawnRelease;
    });
    track.clicks.erase(track.clicks.begin(), first);
    log.tracks.push_back(std::move(track));
}

bool decodeTrack(const Json& json, ClickTrack& out) {
    const auto type = json.find("type");
    const auto version = json.find("v");
    const auto attempt = json.find("attempt");
    const auto clicks = json.find("clicks");
    if (type == json.end() || !type->is_string() || type->get<std::string>() != "clicks") return false;
    if (version == json.end() || !version->is_number_integer() || version->get<std::int64_t>() != kClickLogVersion) {
        return false;
    }
    if (attempt == json.end() || !attempt->is_string() || attempt->get<std::string>().empty()) return false;
    if (clicks == json.end() || !clicks->is_array() || clicks->size() > kMaxTrackClicks) return false;
    if (const auto truncated = json.find("truncated"); truncated != json.end() && !truncated->is_null()) {
        if (!truncated->is_boolean()) return false;
        out.truncated = truncated->get<bool>();
    }

    out.attempt = attempt->get<std::string>();
    out.clicks.reserve(clicks->size());
    for (const auto& values : *clicks) {
        if (!values.is_array() || values.size() != ColumnCount) return false;
        Row row;
        std::transform(values.begin(), values.end(), row.begin(), cellOf);
        Click click;
        if (!decodeClick(row, click)) return false;
        out.clicks.push_back(click);
    }
    return true;
}

// Reads a line that is spelled the way encodeLine spells one, which is nearly
// every line of a log, without building a JSON document of it: a log holds
// millions of values, and a level's is read while the player waits for the
// level. It gives up on anything else, a line the reader refuses included,
// and says nothing about it: decodeTrack is the reader of those.
class PlainLine {
public:
    explicit PlainLine(std::string_view line) : m_at(line.data()), m_end(line.data() + line.size()) {}

    std::optional<ClickTrack> read() {
        ClickTrack track;
        if (!skip(R"({"type":"clicks","v":1,"attempt":")") || !text(track.attempt)) return std::nullopt;
        track.truncated = skip(R"(,"truncated":true)");
        if (!skip(R"(,"clicks":[)")) return std::nullopt;
        const auto rows = static_cast<std::size_t>(std::count(m_at, m_end, '['));
        track.clicks.reserve(std::min(rows, kMaxTrackClicks));
        if (!skip("]")) {
            do {
                Row row;
                Click click;
                if (track.clicks.size() == kMaxTrackClicks || !cells(row) || !decodeClick(row, click)) {
                    return std::nullopt;
                }
                track.clicks.push_back(click);
            } while (skip(","));
            if (!skip("]")) return std::nullopt;
        }
        if (!skip("}") || m_at != m_end) return std::nullopt;
        return track;
    }

private:
    bool skip(std::string_view expected) {
        if (static_cast<std::size_t>(m_end - m_at) < expected.size()
            || std::string_view(m_at, expected.size()) != expected) {
            return false;
        }
        m_at += expected.size();
        return true;
    }

    // The rest of a string that needs no decoding, and its closing quote.
    bool text(std::string& out) {
        const char* const begin = m_at;
        while (m_at != m_end && *m_at >= ' ' && *m_at <= '~' && *m_at != '"' && *m_at != '\\') ++m_at;
        out.assign(begin, m_at);
        return !out.empty() && skip("\"");
    }

    bool cells(Row& row) {
        if (!skip("[")) return false;
        for (std::size_t i = 0; i < row.size(); ++i) {
            if (i > 0 && !skip(",")) return false;
            if (!number(row[i])) {
                if (!skip("null")) return false;
                row[i].type = Cell::Type::Null;
            }
        }
        return skip("]");
    }

    // A number of at most 15 digits, without an exponent. That many digits
    // and that power of ten are exact as doubles, so the one division rounds
    // to the double nearest the number, which is what a JSON parser gives.
    bool number(Cell& cell) {
        const char* at = m_at;
        const bool negative = at != m_end && *at == '-';
        if (negative) ++at;
        const char* const digits = at;
        std::int64_t value = 0;
        const auto digitsFrom = [&](const char* from) {
            for (at = from; at != m_end && *at >= '0' && *at <= '9' && at - digits <= 16; ++at) {
                value = value * 10 + (*at - '0');
            }
            return at - from;
        };
        const auto whole = digitsFrom(at);
        // JSON has no leading zero.
        if (whole == 0 || (whole > 1 && *digits == '0')) return false;
        if (at != m_end && *at == '.') {
            const auto decimals = digitsFrom(at + 1);
            if (decimals == 0 || whole + decimals > 15) return false;
            const double magnitude = static_cast<double>(value) / kPowersOfTen[static_cast<std::size_t>(decimals)];
            cell = {Cell::Type::Number, 0, negative ? -magnitude : magnitude};
        } else {
            if (whole > 15) return false;
            value = negative ? -value : value;
            cell = {Cell::Type::Integer, value, static_cast<double>(value)};
        }
        m_at = at;
        return true;
    }

    static constexpr std::array<double, 16> kPowersOfTen = {
        1, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11, 1e12, 1e13, 1e14, 1e15,
    };

    const char* m_at;
    const char* m_end;
};

} // namespace

Click storable(Click click) {
    click.kind.button = std::clamp(click.kind.button, 1, 3);
    click.kind.player = std::clamp(click.kind.player, 1, 2);
    click.step = std::clamp<std::int64_t>(click.step, 0, kMaxStep);
    if (click.timeMs && !(std::abs(*click.timeMs) <= kMaxTimeMs)) click.timeMs.reset();
    click.x = within(click.x, -kMaxPosition, kMaxPosition);
    click.y = within(click.y, -kMaxPosition, kMaxPosition);
    click.pct = within(click.pct, 0, 100);
    click.songMs = within(click.songMs, -kMaxTimeMs, kMaxTimeMs);
    click.speed = within(click.speed, 0, kMaxSpeed);
    return click;
}

void QueuedStamps::add(ClickKind kind, double seconds) {
    if (m_count == m_stamps.size()) return;
    m_stamps[m_count++] = {kind, seconds, false};
}

std::optional<double> QueuedStamps::take(ClickKind kind) {
    for (std::size_t i = 0; i < m_count; ++i) {
        Stamp& stamp = m_stamps[i];
        if (stamp.taken || stamp.kind != kind) continue;
        stamp.taken = true;
        return stamp.seconds;
    }
    return std::nullopt;
}

int playerMoved(const ClickKind& kind, bool twoPlayerLevel, bool dualMode) {
    return kind.player == 2 && twoPlayerLevel && dualMode ? 2 : 1;
}

std::optional<double> sinceSpawnMs(double stampSeconds, double spawnSeconds) {
    const double ms = (stampSeconds - spawnSeconds) * 1000.0;
    if (ms > -1000.0 && ms < 86'400'000.0) return ms;
    return std::nullopt;
}

std::string encodeLine(const ClickTrack& track) {
    Json rows = Json::array();
    for (const Click& click : track.clicks) {
        rows.push_back(Json::array({
            click.step,
            click.kind.push ? 1 : 0,
            click.kind.button,
            click.kind.player,
            click.timeMs ? Json(rounded(*click.timeMs, 1e3)) : Json(nullptr),
            rounded(click.x, 1e3),
            rounded(click.y, 1e3),
            rounded(click.pct, 1e5),
            rounded(click.songMs, 10),
            rounded(click.speed, 1e2),
        }));
    }
    Json json;
    json["type"] = "clicks";
    json["v"] = kClickLogVersion;
    json["attempt"] = track.attempt;
    if (track.truncated) json["truncated"] = true;
    json["clicks"] = std::move(rows);
    return json.dump(-1, ' ', false, Json::error_handler_t::replace);
}

void decodeClickLine(std::string_view line, ClickLog& log) {
    if (line.find_first_not_of(" \t\r\n") == std::string_view::npos) return;
    if (auto plain = PlainLine(line).read()) {
        addTrack(std::move(*plain), log);
        return;
    }

    const Json json = Json::parse(line, nullptr, false);
    ClickTrack track;
    if (json.is_object() && decodeTrack(json, track)) {
        addTrack(std::move(track), log);
    } else {
        ++log.malformedLines;
    }
}

ClickLog readClickLog(std::string_view text) {
    ClickLog log;
    while (!text.empty()) {
        const auto end = text.find('\n');
        decodeClickLine(text.substr(0, end), log);
        if (end == std::string_view::npos) break;
        text.remove_prefix(end + 1);
    }
    return log;
}

std::optional<ClickLog> readClickLogFile(const std::filesystem::path& path) {
    std::error_code error;
    const auto status = std::filesystem::status(path, error);
    if (status.type() == std::filesystem::file_type::not_found) return ClickLog{};

    const auto text = readFile(path);
    if (!text) return std::nullopt;
    return readClickLog(*text);
}

bool ClickFile::open(const std::filesystem::path& path) {
    close();
    auto log = readClickLogFile(path);
    if (!log || !m_writer.open(path)) return false;
    m_log = std::move(*log);
    return true;
}

void ClickFile::close() {
    m_writer.close();
    m_log = {};
}

bool ClickFile::append(const ClickTrack& track) {
    if (!isOpen()) return false;

    // Memory takes the track as the reader sees the line, and a line the
    // reader would refuse is not written.
    const std::string line = encodeLine(track);
    ClickLog decoded;
    decodeClickLine(line, decoded);
    if (decoded.tracks.size() != 1 || !m_writer.append(line)) return false;
    m_log.tracks.push_back(std::move(decoded.tracks.front()));
    return true;
}

} // namespace engram
