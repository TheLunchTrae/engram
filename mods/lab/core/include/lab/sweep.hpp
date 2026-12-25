#pragma once

#include "lab/recording.hpp"

#include <engram/cues.hpp>
#include <engram/patterns.hpp>

#include <array>
#include <cstdint>
#include <deque>
#include <optional>
#include <span>
#include <vector>

namespace engram::lab {

// The most clicks one sweep moves together.
inline constexpr std::size_t kMaxSweepClicks = 3;

// How far each click of a sweep is moved, in the recording's units, later
// when positive. Entries past the sweep's clicks stay 0.
using Shifts = std::array<int, kMaxSweepClicks>;

// The clicks one sweep moves: one to three inputs of the recording by index,
// ascending. More than one is a chain, moved jointly.
struct Target {
    std::vector<int> clicks;

    bool operator==(const Target&) const = default;
};

enum class Scope {
    Flagged,    // the chains Engram flags, then its killer clicks
    Every,      // every input of the recording, one at a time
};

// What to sweep, in the order to sweep it. A click of Engram's is the
// recording's input of the same kind within its reach that is at its place
// in the section, or else nearest the center of its surviving timings. A chain of more than three clicks is swept as its three
// neighboring clicks with the most deaths.
std::vector<Target> planTargets(const Recording& recording, const ClickAnalysis& analysis, Scope scope);

// Where one of a sweep's clicks was in a run that passed.
struct Landing {
    double x = 0;   // as Engram measures clicks
    // The click's player buffered it: the click went in before one whole
    // update, so x is where the step began, wherever inside the step the
    // click was.
    bool buffered = false;
};

enum class RunOutcome {
    Passed,     // alive at the recording's end
    Died,
    // The run left the recording's course before the first moved input could
    // have had an effect, so the level did not replay the same way and the
    // run says nothing.
    Untrusted,
};

// What a sweep found for one of its clicks.
struct ClickWindow {
    int input = 0;      // the click, as an index into the recording's inputs
    // The recommended shift, and the shifts around it that the run passed
    // with while the sweep's other clicks stood at their recommended shifts,
    // in the recording's units.
    int best = 0;
    int low = 0;
    int high = 0;
    // Neither a death nor another input of the click's button marks this end
    // of the window: it reaches the sweep's edge, the recording's start or
    // end, a run the sweep did not make, or a run that was not trusted.
    bool lowOpen = false;
    bool highOpen = false;
    // The window's marked ends are known to a unit that is finer than a
    // step. Otherwise they are known to a whole step: an end was not found
    // to a unit, or the click was buffered there, and then x says no more
    // than the step.
    bool fine = false;
    // Where the click was, as Engram measures clicks, at the three shifts.
    double x = 0;
    double lowX = 0;
    double highX = 0;
};

struct SweepResult {
    std::vector<ClickWindow> clicks;
    // The recording's units to a step, which the windows' shifts are in.
    int unitsInStep = 1;
    // Every click can be this many steps off its recommended shift, each in
    // either direction and all at once, and the run still passes.
    int margin = 0;
    int untrustedRuns = 0;
    // False when the sweep stopped at its run limit.
    bool complete = true;

    bool trusted() const { return untrustedRuns == 0; }
};

// Finds the shifts a recording still passes with, in three stages.
//
// It starts from the recording as it is, which passes, and tries the
// neighbors a whole step away of every set of shifts that passed, so it
// covers the whole region of passing shifts joined to the recording, and its
// edge, within `radius` steps.
//
// Where a unit is finer than a step, it then halves the step between the
// last shift that passed and the first that did not, at each marked end of
// each click's window, until the two are a unit apart. That takes the run to
// pass on one side of a single place inside the step and to fail on the
// other, which a wall of one obstacle gives.
//
// For a click on its own it last tries the middle of the window it found,
// which is the shift it recommends.
class Sweep {
public:
    Sweep(const Recording& recording, Target target, int radius, int maxRuns);

    const Target& target() const { return m_target; }
    int runs() const { return m_runs; }

    // The shifts to try next, the same ones until they are reported. Nothing
    // when the sweep is over.
    std::optional<Shifts> next(const Recording& recording);
    // What the run with the shifts `next` gave did. For a run that passed,
    // `landings` holds where each of the sweep's clicks was.
    void report(RunOutcome outcome, std::span<const Landing> landings);

    // The shifts with the largest margin, or none where no end of the region
    // was found, and each click's window through them. Of several with the same margin, the one that moves the clicks
    // least, and of those the earliest.
    SweepResult result() const;

private:
    enum class Cell : std::uint8_t { Unknown, Queued, Passed, Died, Untrusted, Blocked, Outside };
    enum class Stage : std::uint8_t { Steps, Ends, Middle };

    // Whether a set of shifts next to one that passed marks an end there: it
    // dies, or an input of the same button is in the way.
    static bool closes(Cell cell) { return cell == Cell::Died || cell == Cell::Blocked; }

    // One marked end of a click's window, while the step it is in is halved.
    struct End {
        std::size_t click = 0;
        int pass = 0;       // the furthest shift known to pass, in units
        int fail = 0;       // the nearest one known not to
        Landing at;         // where the click was at `pass`
        bool given = false; // a run in between was not trusted
    };

    int side() const { return 2 * m_radius + 1; }
    bool inside(const Shifts& steps) const;
    std::size_t indexOf(const Shifts& steps) const;
    Cell cellAt(const Shifts& steps) const;
    // Whether the shifts move a click away from the first or last step of
    // the recording, which says nothing about where the click survives.
    bool leavesOutside(const Shifts& shifts) const;
    void queueAround(const Shifts& steps);
    Shifts unitsOf(const Shifts& steps) const;
    // The result in whole steps, from the first stage alone.
    SweepResult stepsResult() const;
    void beginEnds();
    bool found(const End& end) const;
    bool fine(std::size_t click) const;

    Target m_target;
    int m_radius = 0;
    int m_maxRuns = 0;
    int m_units = 1;
    // Which of the sweep's clicks move by units finer than a step.
    std::array<bool, kMaxSweepClicks> m_fine{};

    // Sets of shifts in whole steps.
    std::vector<Cell> m_cells;
    // Where the clicks were at each set that passed.
    std::vector<std::array<Landing, kMaxSweepClicks>> m_landings;
    std::deque<Shifts> m_queue;

    Stage m_stage = Stage::Steps;
    // The recommended shifts of the first stage, which the later stages
    // move one click away from.
    Shifts m_best{};
    std::vector<End> m_ends;
    std::size_t m_end = 0;
    bool m_middleTried = false;
    // The middle of a single click's window, when it passed there.
    std::optional<int> m_middle;
    double m_middleX = 0;

    std::optional<Shifts> m_pending;    // in units
    int m_runs = 0;
    int m_untrusted = 0;
    bool m_complete = true;
};

// The sweep's result as the timings Engram keeps, one for each click.
std::vector<LabTiming> toTimings(const Recording& recording, const SweepResult& result, std::int64_t nowMs);

} // namespace engram::lab
