#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace engram {

// How the game was being played when an attempt started. Practice wins over
// StartPos: a practice attempt that spawns on a start position is Practice.
// Unknown is for imported runs whose source does not record the mode.
enum class Mode { Normal, Practice, StartPos, Unknown };

// Aborted covers every attempt that ended without a death or a completion:
// a manual restart, leaving the level, or switching checkpoints mid-run.
enum class Outcome { Died, Completed, Aborted };

enum class Source { Live, DeathTracker, GdNative };

// What set the seed an attempt started from: the game, or Engram with a new
// random one, the kept one, a saved case's or the one the lab asked for.
enum class SeedSource { Game, Fresh, Kept, Case, Lab };

// The names records carry in the log and in exports.
std::string_view nameOf(Mode mode);
std::string_view nameOf(Outcome outcome);
std::string_view nameOf(Source source);
std::string_view nameOf(SeedSource source);
std::optional<Mode> modeFromString(std::string_view text);
std::optional<Outcome> outcomeFromString(std::string_view text);
std::optional<Source> sourceFromString(std::string_view text);
std::optional<SeedSource> seedSourceFromString(std::string_view text);

// A seed as files and the panel hold it: in decimal digits. A file holds it
// as a string, because a reader that keeps numbers as doubles rounds one
// above 2^53. Nothing for text that is not a 64-bit number in plain digits.
std::string seedText(std::uint64_t seed);
std::optional<std::uint64_t> seedFromText(std::string_view text);

// The seed an attempt started from: the state of the game's random generator
// at the spawn, which the level's random triggers draw from.
struct AttemptSeed {
    SeedSource source = SeedSource::Game;
    // The state at the spawn, after anything Engram set. Engram reads it in
    // practice mode on a tracked level and nowhere else.
    std::optional<std::uint64_t> state;
    // The saved case, when the source is Case.
    std::string caseName;

    // Engram set a seed that does not change from one attempt to the next,
    // so the attempt ran one case of the level and not the level as the game
    // deals it.
    bool fixed() const { return source != SeedSource::Game && source != SeedSource::Fresh; }
};

// One case of a level, as far as a seed decides one: where the attempt
// started and the seed it started from. The same seed from another starting
// point is another case, because the draws in between are not made.
struct CaseKey {
    double startPct = 0;
    std::uint64_t seed = 0;

    bool operator==(const CaseKey&) const = default;
};

// One run of the level, from a spawn to a death, a completion or an abort.
// Percent is the game's own progress measure and the coordinate every
// calculation uses; x is kept for fidelity where it is known.
struct Attempt {
    std::int64_t levelId = 0;
    // The attempt's own name, which its click track carries too: the session
    // and the spawn's number within it. Empty for imported attempts.
    std::string id;
    std::string session;
    std::int64_t timeMs = 0;    // attempt start, milliseconds since the Unix epoch (UTC)
    int tzOffsetMin = 0;        // local offset from UTC at that time, for practice days
    std::int64_t durationMs = 0;
    Mode mode = Mode::Normal;
    Outcome outcome = Outcome::Died;
    double startPct = 0;
    double endPct = 0;
    std::optional<double> startX;
    std::optional<double> endX;
    std::optional<double> levelLength;
    // The game's own number for the version of the level that was played.
    std::optional<int> levelVersion;
    // Width of the bucket a percent value was floored into: 0 for exact live
    // values, 1 for the integer percents of imported history.
    double pctResolution = 0;
    bool speedhack = false;
    bool noclip = false;
    // The lab played inputs back during the attempt, so the run is not the
    // player's own. It is logged and counts toward nothing.
    bool playback = false;
    Source source = Source::Live;
    AttemptSeed seed;

    bool flagged() const { return speedhack || noclip; }
    bool imported() const { return source != Source::Live; }
    // Whether anchors take the attempt in. `countFlagged` is the player's
    // choice about speedhack and noclip attempts.
    bool counted(bool countFlagged) const { return !playback && (countFlagged || !flagged()); }
    // Whether the statistics of sections and clicks take it in. An attempt
    // on a fixed seed started somewhere, which an anchor is about, and says
    // how one case goes, not how the level does.
    bool countedInStatistics(bool countFlagged) const { return counted(countFlagged) && !seed.fixed(); }
    // Whether the attempt ran the case: it started within `tolerancePct` of
    // the case's starting point, from the case's seed, whatever set it.
    bool onCase(const CaseKey& key, double tolerancePct) const;
};

// The most runs one aggregate stands for. The importers cap at it and the log
// reader refuses more.
inline constexpr int kMaxAggregateCount = 1'000'000'000;

// Imported runs that carry a count but no timestamps. They count toward
// anchor support and a tally of their own, and never toward pass rates, cold
// rates or mastery.
struct Aggregate {
    std::int64_t levelId = 0;
    Mode mode = Mode::Normal;
    Outcome outcome = Outcome::Died;
    double startPct = 0;
    double endPct = 0;
    double pctResolution = 1;
    int count = 0;
    Source source = Source::GdNative;
};

// Written once per level when history is imported; its presence blocks a
// second import.
struct ImportMarker {
    Source source = Source::GdNative;
    std::int64_t timeMs = 0;
    int attempts = 0;
    int aggregates = 0;
    int aggregateRuns = 0;
    int skippedCheated = 0;
    int skippedOverlap = 0;
    int skippedInvalid = 0;
    std::string note;
};

struct LevelLog {
    std::vector<Attempt> attempts;
    std::vector<Aggregate> aggregates;
    std::vector<ImportMarker> imports;
    int malformedLines = 0;

    bool hasImport() const { return !imports.empty(); }
    // The source of the imported records the log holds, if it holds any.
    // Without an import marker they are what an interrupted import left.
    std::optional<Source> importedSource() const;
    // Whether the log holds an attempt the mod recorded itself.
    bool hasLiveAttempts() const;
};

// The hour of local time at which a practice day starts. A visit that runs
// past midnight stays on the day it began.
inline constexpr int kPracticeDayStartHour = 5;

// Number of the practice day a time falls on, in the attempt's own local time.
std::int64_t practiceDay(std::int64_t timeMs, int tzOffsetMin);

} // namespace engram
