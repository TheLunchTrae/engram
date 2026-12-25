#include "engram/types.hpp"

#include <cmath>

namespace engram {

std::string_view nameOf(Mode mode) {
    switch (mode) {
        case Mode::Normal: return "normal";
        case Mode::Practice: return "practice";
        case Mode::StartPos: return "startpos";
        case Mode::Unknown: return "unknown";
    }
    return "normal";
}

std::string_view nameOf(Outcome outcome) {
    switch (outcome) {
        case Outcome::Died: return "died";
        case Outcome::Completed: return "completed";
        case Outcome::Aborted: return "aborted";
    }
    return "died";
}

std::string_view nameOf(Source source) {
    switch (source) {
        case Source::Live: return "live";
        case Source::DeathTracker: return "death-tracker";
        case Source::GdNative: return "gd-native";
    }
    return "live";
}

std::string_view nameOf(SeedSource source) {
    switch (source) {
        case SeedSource::Game: return "game";
        case SeedSource::Fresh: return "fresh";
        case SeedSource::Kept: return "kept";
        case SeedSource::Case: return "case";
        case SeedSource::Lab: return "lab";
    }
    return "game";
}

std::optional<Mode> modeFromString(std::string_view text) {
    if (text == "normal") return Mode::Normal;
    if (text == "practice") return Mode::Practice;
    if (text == "startpos") return Mode::StartPos;
    if (text == "unknown") return Mode::Unknown;
    return std::nullopt;
}

std::optional<Outcome> outcomeFromString(std::string_view text) {
    if (text == "died") return Outcome::Died;
    if (text == "completed") return Outcome::Completed;
    if (text == "aborted") return Outcome::Aborted;
    return std::nullopt;
}

std::optional<Source> sourceFromString(std::string_view text) {
    if (text == "live") return Source::Live;
    if (text == "death-tracker") return Source::DeathTracker;
    if (text == "gd-native") return Source::GdNative;
    return std::nullopt;
}

std::optional<SeedSource> seedSourceFromString(std::string_view text) {
    if (text == "game") return SeedSource::Game;
    if (text == "fresh") return SeedSource::Fresh;
    if (text == "kept") return SeedSource::Kept;
    if (text == "case") return SeedSource::Case;
    if (text == "lab") return SeedSource::Lab;
    return std::nullopt;
}

std::string seedText(std::uint64_t seed) {
    return std::to_string(seed);
}

std::optional<std::uint64_t> seedFromText(std::string_view text) {
    if (text.empty()) return std::nullopt;
    std::uint64_t seed = 0;
    for (const char digit : text) {
        if (digit < '0' || digit > '9') return std::nullopt;
        const auto value = static_cast<std::uint64_t>(digit - '0');
        if (seed > (UINT64_MAX - value) / 10) return std::nullopt;
        seed = seed * 10 + value;
    }
    return seed;
}

bool Attempt::onCase(const CaseKey& key, double tolerancePct) const {
    return seed.state && *seed.state == key.seed && std::abs(startPct - key.startPct) <= tolerancePct;
}

std::optional<Source> LevelLog::importedSource() const {
    for (const auto& attempt : attempts) {
        if (attempt.imported()) return attempt.source;
    }
    if (!aggregates.empty()) return aggregates.front().source;
    return std::nullopt;
}

std::optional<std::int64_t> LevelLog::firstLiveMs() const {
    std::optional<std::int64_t> first;
    for (const auto& attempt : attempts) {
        if (!attempt.imported() && (!first || attempt.timeMs < *first)) first = attempt.timeMs;
    }
    return first;
}

std::int64_t localDay(std::int64_t timeMs, int tzOffsetMin) {
    constexpr std::int64_t dayMs = 86'400'000;
    const std::int64_t local = timeMs + static_cast<std::int64_t>(tzOffsetMin) * 60'000;
    // Floor division, so times before the epoch land on the right day.
    return local >= 0 ? local / dayMs : -((-local + dayMs - 1) / dayMs);
}

} // namespace engram
