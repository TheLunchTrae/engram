#pragma once

#include "engram/log.hpp"

#include <compare>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace engram {

// What makes two inputs the same input: the button, the player and whether it
// went down or up. Buttons carry the game's own numbers: 1 jump, 2 left,
// 3 right.
struct ClickKind {
    bool push = true;
    int button = 1;
    int player = 1;

    auto operator<=>(const ClickKind&) const = default;
};

// One press or release, as the game applied it.
struct Click {
    ClickKind kind;
    // The game's own step counter when the input was applied. It restarts at
    // a level start and a start position and continues from a checkpoint's
    // value.
    std::int64_t step = 0;
    // The input's own timestamp, in milliseconds since the attempt spawned.
    // Finer than a step. Absent when the input did not come with one.
    std::optional<double> timeMs;
    // Where the input's player was. x is the coordinate click timing is
    // measured in: see docs/developer/architecture.md.
    double x = 0;
    double y = 0;
    double pct = 0;
    // Where the level's song stands at this point of the level.
    double songMs = 0;
    // How fast x was advancing, in units per second of real time. 0 when it
    // was not known. It turns a distance in x into a time.
    double speed = 0;
};

// The click with every value inside the ranges the click log holds: a value
// that is not a number becomes 0, one outside its range moves to the nearest
// end, and a timestamp outside its range is dropped.
Click storable(Click click);

// Every input of one attempt, in the order the game applied them.
struct ClickTrack {
    std::string attempt;        // the attempt's id
    std::vector<Click> clicks;
    // The attempt had more inputs than a track holds; the rest are missing.
    bool truncated = false;
};

// The most inputs one track holds. The recorder stops there and the reader
// refuses more.
inline constexpr std::size_t kMaxTrackClicks = 20'000;

struct ClickLog {
    std::vector<ClickTrack> tracks;
    int malformedLines = 0;
};

// The click log is JSON Lines like the attempt log, one track per line, in a
// file of its own. docs/developer/formats.md describes it.
inline constexpr int kClickLogVersion = 1;

std::string encodeLine(const ClickTrack& track);
// Adds one line to the log, under the rules of the attempt log's reader: a
// line this version cannot use is counted and skipped.
void decodeClickLine(std::string_view line, ClickLog& log);
ClickLog readClickLog(std::string_view text);
// A missing file is an empty log; a file that cannot be read to its end
// gives nothing.
std::optional<ClickLog> readClickLogFile(const std::filesystem::path& path);

// A level's click log on disk together with what it holds, kept the same the
// way LogFile keeps the attempt log.
class ClickFile {
public:
    bool open(const std::filesystem::path& path);
    void close();
    bool isOpen() const { return m_writer.isOpen(); }
    const ClickLog& log() const { return m_log; }

    // False when the track is not in the log: the write failed, the reader
    // would refuse the line, or the file is closed.
    bool append(const ClickTrack& track);

private:
    ClickLog m_log;
    LogWriter m_writer;
};

} // namespace engram
