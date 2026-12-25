#include "engram/import.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iterator>
#include <locale>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace engram {

namespace {

using Json = nlohmann::json;

constexpr double kUnitsPerPercent = 1'000'000.0;
constexpr std::int64_t kMaxUnits = 100'000'000;
constexpr std::int64_t kMaxCount = kMaxAggregateCount;
constexpr std::int64_t kMaxUnixSeconds = 32'503'680'000;   // the year 3000

bool wholePercent(std::int64_t units) {
    return units % 1'000'000 == 0;
}

std::optional<std::int64_t> integer(const Json& json, const char* key) {
    const auto it = json.find(key);
    if (it == json.end() || !it->is_number()) return std::nullopt;
    if (it->is_number_float()) {
        const double value = it->get<double>();
        // Outside this range the conversion is not defined.
        if (!(std::abs(value) < 9e15)) return std::nullopt;
        return static_cast<std::int64_t>(std::llround(value));
    }
    if (it->is_number_unsigned() && it->get<std::uint64_t>() > static_cast<std::uint64_t>(INT64_MAX)) {
        return std::nullopt;
    }
    return it->get<std::int64_t>();
}

// A time the file may really hold, in Unix seconds.
std::optional<std::int64_t> timestamp(const Json& json, const char* key) {
    const auto value = integer(json, key);
    if (!value || *value <= 0 || *value > kMaxUnixSeconds) return std::nullopt;
    return value;
}

// The number at the start of `text`, after spaces: an optional minus, digits
// with at most one point among them, and an exponent when it is whole. As
// much as is numeric is read, because "12.5" and "12" both appear, and what
// follows is left alone.
//
// That is what std::from_chars reads. The standard library of macOS has it
// for floating point only from macOS 26, so the text is scanned here and
// converted by a stream in the classic locale, which reads the same in every
// locale and on every platform. A number whose first digit stands more than
// 300 decimal places from the point is no percent, and is not converted:
// near the limits of a double the libraries differ in what they report.
std::optional<double> number(std::string_view text) {
    const auto first = text.find_first_not_of(" \t");
    if (first == std::string_view::npos) return std::nullopt;
    text.remove_prefix(first);

    std::size_t at = 0;
    const auto digit = [&] { return at < text.size() && text[at] >= '0' && text[at] <= '9'; };
    if (at < text.size() && text[at] == '-') ++at;

    // The decimal place of the first digit that is not 0: 1 for "12.5", and
    // -3 for "0.005". Empty while every digit is 0.
    std::optional<std::int64_t> place;
    std::size_t digits = 0;
    for (; digit(); ++at, ++digits) {
        if (place) {
            ++*place;
        } else if (text[at] != '0') {
            place = 0;
        }
    }
    if (at < text.size() && text[at] == '.') {
        const std::size_t point = at++;
        for (std::int64_t behind = 1; digit(); ++at, ++digits, ++behind) {
            if (!place && text[at] != '0') place = -behind;
        }
        // A point with no digit on either side belongs to no number.
        if (digits == 0) at = point;
    }
    if (digits == 0) return std::nullopt;

    std::int64_t exponent = 0;
    if (at < text.size() && (text[at] == 'e' || text[at] == 'E')) {
        const std::size_t mark = at++;
        const bool negative = at < text.size() && text[at] == '-';
        if (at < text.size() && (text[at] == '-' || text[at] == '+')) ++at;
        if (digit()) {
            constexpr std::int64_t kFarOutside = 1'000'000;
            for (; digit(); ++at) exponent = std::min(exponent * 10 + (text[at] - '0'), kFarOutside);
            if (negative) exponent = -exponent;
        } else {
            // "12e" is 12, and the "e" is left alone.
            at = mark;
        }
    }

    if (!place) return text.front() == '-' ? -0.0 : 0.0;
    constexpr std::int64_t kMaxPlace = 300;
    if (std::abs(*place + exponent) > kMaxPlace) return std::nullopt;

    std::istringstream in{std::string(text.substr(0, at))};
    in.imbue(std::locale::classic());
    double value = 0;
    if (!(in >> value) || !std::isfinite(value)) return std::nullopt;
    return value;
}

// The times when the mod itself was recording the level, in Unix seconds,
// because that is what the file keeps: a run that began in the second of a
// live attempt's start is that attempt.
class RecordedTimes {
public:
    explicit RecordedTimes(const LevelLog& log) {
        for (const auto& attempt : log.attempts) {
            if (attempt.imported()) continue;
            m_spans.push_back({attempt.timeMs / 1000, (attempt.timeMs + attempt.durationMs) / 1000});
        }
        std::sort(m_spans.begin(), m_spans.end());
        // Joined where they meet, so that of the spans that begin before a
        // time only the last can hold it.
        std::size_t kept = 0;
        for (std::size_t i = 1; i < m_spans.size(); ++i) {
            if (m_spans[i].first <= m_spans[kept].second) {
                m_spans[kept].second = std::max(m_spans[kept].second, m_spans[i].second);
            } else {
                m_spans[++kept] = m_spans[i];
            }
        }
        if (!m_spans.empty()) m_spans.resize(kept + 1);
    }

    bool holdStart(std::int64_t unixSeconds) const { return this->hold(unixSeconds, 0); }

    // Death Tracker stamps a death from 0% when it saves it: at the next
    // pause, or when the level is completed or left. That can be most of a
    // run after the last attempt the mod logged, when tracking was turned
    // off in that pause.
    bool holdSave(std::int64_t unixSeconds) const { return this->hold(unixSeconds, 5 * 60); }

private:
    bool hold(std::int64_t unixSeconds, std::int64_t slackSeconds) const {
        const auto after = std::upper_bound(
            m_spans.begin(), m_spans.end(), unixSeconds,
            [](std::int64_t time, const Span& span) { return time < span.first; }
        );
        return after != m_spans.begin() && unixSeconds <= std::prev(after)->second + slackSeconds;
    }

    using Span = std::pair<std::int64_t, std::int64_t>;     // first and last second
    std::vector<Span> m_spans;
};

struct Reader {
    std::int64_t levelId;
    RecordedTimes recorded;
    ImportResult result;

    void aggregate(Mode mode, double startPct, double endPct, double resolution, std::int64_t count) {
        if (count <= 0) return;
        Aggregate entry;
        entry.levelId = levelId;
        entry.mode = mode;
        entry.outcome = endPct >= 100.0 ? Outcome::Completed : Outcome::Died;
        entry.startPct = startPct;
        entry.endPct = std::min(endPct, 100.0);
        entry.pctResolution = resolution;
        entry.count = static_cast<int>(std::min(count, kMaxCount));
        entry.source = Source::DeathTracker;
        result.aggregates.push_back(entry);
    }

    // An entry of the current format: fixed-point percents, a total count and
    // the subset of that count that carries timestamps.
    void entry(const Json& json, bool fromZero) {
        const auto endUnits = integer(json, "endUnits");
        const auto total = integer(json, "deaths");
        const auto startUnits = fromZero ? std::optional<std::int64_t>(0) : integer(json, "startUnits");
        const std::int64_t start = startUnits.value_or(0);
        if (!json.is_object() || !endUnits || !total || *total <= 0 || *endUnits < 0
            || *endUnits > kMaxUnits || start < 0 || start > *endUnits) {
            ++result.skippedInvalid;
            return;
        }

        const double startPct = static_cast<double>(start) / kUnitsPerPercent;
        const double endPct = static_cast<double>(*endUnits) / kUnitsPerPercent;
        // Deaths from 0% are normal mode. Runs mix start positions and
        // practice, and the file does not say which.
        const Mode mode = fromZero ? Mode::Normal : Mode::Unknown;

        std::int64_t listed = 0;
        std::int64_t untimed = 0;
        const auto occurrences = json.find("occurrences");
        if (occurrences != json.end() && occurrences->is_array()) {
            for (const auto& occurrence : *occurrences) {
                // Anything that is not an occurrence stays in the count.
                if (!occurrence.is_object()) continue;
                ++listed;
                const auto cheated = occurrence.find("cheated");
                if (cheated != occurrence.end() && cheated->is_boolean() && cheated->get<bool>()) {
                    ++result.skippedCheated;
                    continue;
                }
                const auto began = timestamp(occurrence, "runStartTimestamp");
                const auto ended = timestamp(occurrence, "runEndTimestamp");
                if (began ? recorded.holdStart(*began) : ended && recorded.holdSave(*ended)) {
                    ++result.skippedOverlap;
                    continue;
                }
                // Deaths from 0% are stamped in batches when the game saves,
                // with no start time: their order is unknown, so they cannot
                // be replayed and stay counts.
                if (!began) {
                    ++untimed;
                    continue;
                }
                Attempt attempt;
                attempt.levelId = levelId;
                attempt.session = std::string(kImportedSession);
                attempt.timeMs = *began * 1000;
                attempt.durationMs = ended && *ended >= *began ? (*ended - *began) * 1000 : 0;
                attempt.mode = mode;
                attempt.outcome = endPct >= 100.0 ? Outcome::Completed : Outcome::Died;
                attempt.startPct = startPct;
                attempt.endPct = endPct;
                attempt.source = Source::DeathTracker;
                result.attempts.push_back(std::move(attempt));
            }
        }

        // Whole percents with no timestamps are converted or ported counts,
        // which were floored to integers; anything else is an exact value.
        const double resolution = wholePercent(*endUnits) && wholePercent(start) ? 1.0 : 0.0;
        aggregate(mode, startPct, endPct, resolution, std::max<std::int64_t>(0, *total - listed) + untimed);
    }

    // The older format: {"57": count} for deaths, {"50-63": count} for runs.
    void legacy(const Json& map, bool fromZero) {
        for (const auto& [key, value] : map.items()) {
            if (!value.is_number()) {
                ++result.skippedInvalid;
                continue;
            }
            const double counted = value.get<double>();
            const auto count = counted >= 1 && counted <= static_cast<double>(kMaxCount)
                ? static_cast<std::int64_t>(counted)
                : std::int64_t{0};
            std::optional<double> start = 0.0;
            std::optional<double> end;
            if (fromZero) {
                end = number(key);
            } else {
                const auto dash = key.find('-');
                if (dash != std::string::npos) {
                    start = number(std::string_view(key).substr(0, dash));
                    end = number(std::string_view(key).substr(dash + 1));
                }
            }
            if (!start || !end || count <= 0 || *start < 0 || *end > 100 || *start > *end) {
                ++result.skippedInvalid;
                continue;
            }
            aggregate(fromZero ? Mode::Normal : Mode::Unknown, std::floor(*start), std::floor(*end), 1.0, count);
        }
    }

    void deathMap(const Json& root, const char* key, bool fromZero) {
        const auto it = root.find(key);
        if (it == root.end()) return;
        if (!it->is_object()) {
            ++result.skippedInvalid;
            return;
        }
        const auto entries = it->find("entries");
        if (entries != it->end() && entries->is_array()) {
            for (const auto& item : *entries) entry(item, fromZero && !item.contains("startUnits"));
        } else {
            legacy(*it, fromZero);
        }
    }
};

} // namespace

ImportResult importDeathTracker(std::string_view generalJson, std::int64_t levelId, const LevelLog& log) {
    Reader reader{levelId, RecordedTimes(log), {}};
    const Json root = Json::parse(generalJson, nullptr, false);
    if (!root.is_object()) {
        reader.result.error = "general.dt is not a JSON object";
        return reader.result;
    }
    // A file that says something, but nothing under a name known here, is one
    // that could not be read, not one without history.
    if (!root.empty() && !root.contains("deaths") && !root.contains("runs")) ++reader.result.skippedInvalid;
    reader.deathMap(root, "deaths", true);
    reader.deathMap(root, "runs", false);

    std::stable_sort(
        reader.result.attempts.begin(), reader.result.attempts.end(),
        [](const Attempt& a, const Attempt& b) {
            if (a.timeMs != b.timeMs) return a.timeMs < b.timeMs;
            return a.durationMs < b.durationMs;
        }
    );
    return reader.result;
}

} // namespace engram
