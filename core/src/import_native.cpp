#include "engram/import.hpp"

#include <algorithm>
#include <charconv>
#include <map>
#include <utility>

namespace engram {

namespace {

std::vector<std::string_view> split(std::string_view text, char separator) {
    std::vector<std::string_view> parts;
    if (text.empty()) return parts;
    std::size_t begin = 0;
    while (true) {
        const std::size_t end = text.find(separator, begin);
        parts.push_back(text.substr(begin, end == std::string_view::npos ? end : end - begin));
        if (end == std::string_view::npos) break;
        begin = end + 1;
    }
    return parts;
}

std::optional<int> integer(std::string_view text) {
    int value = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc() || end != text.data() + text.size()) return std::nullopt;
    return value;
}

using RunKey = std::pair<int, int>;      // start percent, end percent
using RunCounts = std::map<RunKey, int>;

bool valid(int start, int end) {
    return start >= 0 && start <= 99 && end >= start && end <= 100;
}

void add(RunCounts& counts, int start, int end, int count, int& invalid) {
    if (!valid(start, end) || count <= 0) {
        ++invalid;
        return;
    }
    int& slot = counts[{start, end}];
    slot = static_cast<int>(std::min<std::int64_t>(static_cast<std::int64_t>(slot) + count, kMaxAggregateCount));
}

// "12,3,57,1": deaths from 0% as percent and count.
void readDeathTotals(std::string_view text, RunCounts& counts, int& invalid) {
    const auto parts = split(text, ',');
    for (std::size_t i = 0; i + 1 < parts.size(); i += 2) {
        const auto percent = integer(parts[i]);
        const auto count = integer(parts[i + 1]);
        if (percent && count) add(counts, 0, *percent, *count, invalid);
        else ++invalid;
    }
    if (parts.size() % 2 != 0) ++invalid;
}

// "50,63,4,...": start position runs as start, end and count.
void readRunTotals(std::string_view text, RunCounts& counts, int& invalid) {
    const auto parts = split(text, ',');
    for (std::size_t i = 0; i + 2 < parts.size(); i += 3) {
        const auto start = integer(parts[i]);
        const auto end = integer(parts[i + 1]);
        const auto count = integer(parts[i + 2]);
        if (start && end && count) add(counts, *start, *end, *count, invalid);
        else ++invalid;
    }
    if (parts.size() % 3 != 0) ++invalid;
}

// "12,57x3,12": deaths from 0% in the order they happened, repeats folded.
void readDeathOrder(std::string_view text, RunCounts& counts, int& invalid) {
    for (const auto token : split(text, ',')) {
        const auto times = token.find('x');
        const auto percent = integer(token.substr(0, times));
        const auto count = times == std::string_view::npos ? std::optional<int>(1) : integer(token.substr(times + 1));
        if (percent && count) add(counts, 0, *percent, *count, invalid);
        else ++invalid;
    }
}

// "50,63,50,58": start position runs in order, as start and end pairs.
void readRunOrder(std::string_view text, RunCounts& counts, int& invalid) {
    const auto parts = split(text, ',');
    for (std::size_t i = 0; i + 1 < parts.size(); i += 2) {
        const auto start = integer(parts[i]);
        const auto end = integer(parts[i + 1]);
        if (start && end) add(counts, *start, *end, 1, invalid);
        else ++invalid;
    }
    if (parts.size() % 2 != 0) ++invalid;
}

} // namespace

ImportResult importNative(const NativeData& data, std::int64_t levelId) {
    ImportResult result;

    RunCounts totals;
    readDeathTotals(data.deathsPerPercent, totals, result.skippedInvalid);
    readRunTotals(data.startPosDeathCounts, totals, result.skippedInvalid);

    RunCounts sessions;
    for (const auto entry : split(data.sessionLog, '|')) {
        // unix start : deaths : runs : playtime : best
        const auto fields = split(entry, ':');
        if (fields.size() < 3) {
            if (!entry.empty()) ++result.skippedInvalid;
            continue;
        }
        readDeathOrder(fields[1], sessions, result.skippedInvalid);
        readRunOrder(fields[2], sessions, result.skippedInvalid);
    }
    readDeathOrder(data.currentSessionAttempts, sessions, result.skippedInvalid);
    readRunOrder(data.startPosAttemptHistory, sessions, result.skippedInvalid);

    RunCounts merged = totals;
    for (const auto& [key, count] : sessions) {
        int& slot = merged[key];
        slot = std::max(slot, count);
    }
    // Completions are also kept as a bare count; a 100% bucket, where one
    // exists, describes the same runs.
    if (data.completions > 0) {
        int& slot = merged[{0, 100}];
        slot = std::max(slot, std::min(data.completions, kMaxAggregateCount));
    }

    for (const auto& [key, count] : merged) {
        Aggregate aggregate;
        aggregate.levelId = levelId;
        aggregate.mode = key.first == 0 ? Mode::Normal : Mode::StartPos;
        aggregate.outcome = key.second >= 100 ? Outcome::Completed : Outcome::Died;
        aggregate.startPct = key.first;
        aggregate.endPct = key.second;
        aggregate.pctResolution = 1.0;
        aggregate.count = count;
        aggregate.source = Source::GdNative;
        result.aggregates.push_back(aggregate);
    }
    return result;
}

} // namespace engram
