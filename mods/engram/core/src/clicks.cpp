#include "engram/clicks.hpp"

#include "engram/file.hpp"

#include "records.hpp"

#include <algorithm>
#include <cmath>
#include <system_error>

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

bool integerIn(const Json& value, std::int64_t low, std::int64_t high, std::int64_t& out) {
    if (!value.is_number_integer()) return false;
    if (value.is_number_unsigned() && value.get<std::uint64_t>() > static_cast<std::uint64_t>(high)) return false;
    out = value.get<std::int64_t>();
    return out >= low && out <= high;
}

bool numberIn(const Json& value, double low, double high, double& out) {
    if (!value.is_number()) return false;
    out = value.get<double>();
    // Written this way around so that NaN fails too.
    return out >= low && out <= high;
}

bool decodeClick(const Json& row, Click& out) {
    if (!row.is_array() || row.size() != ColumnCount) return false;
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
    if (!row[Time].is_null()) {
        double time = 0;
        if (!numberIn(row[Time], -kMaxTimeMs, kMaxTimeMs, time)) return false;
        out.timeMs = time;
    }
    out.kind = {push == 1, static_cast<int>(button), static_cast<int>(player)};
    return true;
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
    for (const auto& row : *clicks) {
        Click click;
        if (!decodeClick(row, click)) return false;
        out.clicks.push_back(click);
    }
    return true;
}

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

    const Json json = Json::parse(line, nullptr, false);
    ClickTrack track;
    if (json.is_object() && decodeTrack(json, track)) {
        log.tracks.push_back(std::move(track));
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
