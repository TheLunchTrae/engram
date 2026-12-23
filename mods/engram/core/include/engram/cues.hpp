#pragma once

#include "engram/clicks.hpp"
#include "engram/config.hpp"
#include "engram/patterns.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <vector>

namespace engram {

// A timing the lab found for one click by replaying the level with the click
// moved. Like every click position it is an x.
struct LabTiming {
    ClickKind kind;
    // Where the click was in the run the lab replayed. It says which click
    // of the level the timing is for.
    double baselineX = 0;
    // Where the lab recommends the click, and the window it found: the run
    // still passed with the click anywhere from lowX to highX.
    double x = 0;
    double lowX = 0;
    double highX = 0;
    // How many clicks the lab moved together to find it: 1 for a click on
    // its own.
    int clicks = 1;
    std::int64_t timeMs = 0;    // when the lab found it, Unix milliseconds
};

// A level's lab timings, kept in one small JSON file that is rewritten whole
// on every change. They can be found again by running the lab, so a file
// that cannot be read or understood is an empty store, and the next save
// replaces it.
class LabTimings {
public:
    static LabTimings load(const std::filesystem::path& path);

    const std::vector<LabTiming>& all() const { return m_timings; }
    // Takes the place of an earlier timing for the same click: one of the
    // same kind whose baseline is nearer than two clicks of one kind can be.
    // False for a timing that a reload would not keep: a value that is not a
    // number, a window the wrong way round, a button, player or number of
    // clicks that cannot be.
    bool add(const LabTiming& timing);
    bool save() const;

private:
    std::filesystem::path m_path;
    std::vector<LabTiming> m_timings;
};

// Where the cue helper marks a click: `click` is the click's place in the
// most used pattern of `section`.
struct Cue {
    int section = 0;
    int click = 0;
    ClickKind kind;
    double x = 0;
    bool fromLab = false;
};

// One cue for every killer click of each ready section's most used pattern:
// at the newest lab timing whose baseline lies in the click's surviving
// range, and otherwise at the centre of the player's own surviving timings.
std::vector<Cue> planCues(const ClickAnalysis& clicks, const std::vector<LabTiming>& timings);

// The cues of attempt number `attempt` of a visit, counted from 0, in level
// order. A section's cues show on a share of the attempts: all of them while
// its recent pass rate is at most `cueFadeFrom`, none from `cueFadeTo`, and
// a share that falls in a straight line between. The attempts with cues are
// spread evenly.
std::vector<Cue> cuesForAttempt(
    const std::vector<Cue>& cues, const Analysis& analysis, const Config& config, int attempt
);

// The delay to hand a cue's tick to the mixer with, in seconds, for a player
// `distance` units before the cue and advancing `speed` units a second.
// `offsetSeconds` moves the tick: negative is earlier. Nothing while the
// player is more than 0.1 seconds from the cue, or from the tick's own
// moment when the offset moves it earlier, and nothing when the speed is not
// known.
std::optional<double> tickDelay(double distance, double speed, double offsetSeconds);

} // namespace engram
