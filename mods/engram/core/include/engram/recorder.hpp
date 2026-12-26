#pragma once

#include "engram/clicks.hpp"
#include "engram/types.hpp"

#include <cstdint>
#include <optional>
#include <string>

namespace engram {

// Where the player is: world x and the game's own progress percent.
struct Position {
    double x = 0;
    double pct = 0;
};

// Turns the game's spawn, death, completion and restart events into attempt
// records. One attempt is open at a time, from begin() until die(), complete(),
// abort() or discard(); every other call while nothing is open does nothing.
class AttemptRecorder {
public:
    struct Start {
        Mode mode = Mode::Normal;
        Position at;
        std::int64_t timeMs = 0;
        int tzOffsetMin = 0;
        std::optional<double> levelLength;
        std::optional<int> levelVersion;
        // Whether the attempt keeps a click track.
        bool logClicks = false;
        // The seed the attempt starts from.
        AttemptSeed seed;
    };

    // An attempt that ends without a death or a completion is only a record if
    // the player moved at least this far in x. Switching checkpoints respawns
    // the player without a run in between, sometimes several times in a row,
    // and those respawns are not attempts.
    static constexpr double kMinAbortTravel = 0.5;

    AttemptRecorder() = default;
    AttemptRecorder(std::int64_t levelId, std::string session);

    bool isOpen() const { return m_open; }

    // A spawn. An attempt still open is dropped without a record: callers end
    // it with abort() first when it should count.
    void begin(const Start& start);

    // Sticky until the next begin().
    void flagSpeedhack();
    void flagNoclip();
    // The lab played inputs back in the open attempt.
    void flagPlayback();

    // An input of the open attempt, kept when the attempt logs clicks. Values
    // the click log cannot hold are brought into its ranges first, so that
    // one bad reading from the game does not cost the whole track. The release
    // that the game begins an attempt with is not kept.
    void click(Click click);
    // The click track of the open attempt, or of the attempt that closed
    // last, until the next begin(). Null when that attempt logs no clicks.
    const ClickTrack* track() const { return m_logClicks ? &m_track : nullptr; }

    std::optional<Attempt> die(Position at, std::int64_t timeMs);
    // The end percent of a completion is always 100.
    std::optional<Attempt> complete(Position at, std::int64_t timeMs);
    // A restart, a checkpoint switch or leaving the level. No record when the
    // player has not moved.
    std::optional<Attempt> abort(Position at, std::int64_t timeMs);
    void discard() { m_open = false; }

private:
    Attempt close(Outcome outcome, Position at, std::int64_t timeMs);

    std::int64_t m_levelId = 0;
    std::string m_session;
    Attempt m_current;
    ClickTrack m_track;
    // The open attempt has had its first input.
    bool m_inputSeen = false;
    int m_spawns = 0;
    bool m_logClicks = false;
    bool m_open = false;
};

} // namespace engram
