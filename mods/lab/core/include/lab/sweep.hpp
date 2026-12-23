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

// How far each click of a sweep is moved, in steps, later when positive.
// Entries past the sweep's clicks stay 0.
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
// recording's input of the same kind nearest the centre of the click's
// surviving timings. A chain of more than three clicks is swept as its three
// neighbouring clicks with the most deaths.
std::vector<Target> planTargets(const Recording& recording, const ClickAnalysis& analysis, Scope scope);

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
    // with while the sweep's other clicks stood at their recommended shifts.
    int best = 0;
    int low = 0;
    int high = 0;
    // Neither a death nor a move the recording cannot make marks this end of
    // the window: it reaches the sweep's edge, a run the sweep did not make,
    // or a run that was not trusted.
    bool lowOpen = false;
    bool highOpen = false;
    // Where the click was, as Engram measures clicks, at the three shifts.
    double x = 0;
    double lowX = 0;
    double highX = 0;
};

struct SweepResult {
    std::vector<ClickWindow> clicks;
    // Every click can be this many steps off its recommended shift, each in
    // either direction and all at once, and the run still passes.
    int margin = 0;
    int untrustedRuns = 0;
    // False when the sweep stopped at its run limit.
    bool complete = true;

    bool trusted() const { return untrustedRuns == 0; }
};

// Finds the shifts a recording still passes with. It starts from the
// recording as it is, which passes, and tries the neighbours of every set of
// shifts that passed, so it covers the whole region of passing shifts joined
// to the recording, and its edge, within `radius` steps.
class Sweep {
public:
    Sweep(const Recording& recording, Target target, int radius, int maxRuns);

    const Target& target() const { return m_target; }
    int runs() const { return m_runs; }

    // The shifts to try next, the same ones until they are reported. Nothing
    // when the sweep is over.
    std::optional<Shifts> next(const Recording& recording);
    // What the run with the shifts `next` gave did. For a run that passed,
    // `xs` holds where each of the sweep's clicks was.
    void report(RunOutcome outcome, std::span<const double> xs);

    // The shifts with the largest margin, and each click's window through
    // them. Of several with the same margin, the one that moves the clicks
    // least, and of those the earliest.
    SweepResult result() const;

private:
    enum class Cell : std::uint8_t { Unknown, Queued, Passed, Died, Untrusted, Impossible };

    int side() const { return 2 * m_radius + 1; }
    bool inside(const Shifts& shifts) const;
    std::size_t indexOf(const Shifts& shifts) const;
    Cell cellAt(const Shifts& shifts) const;
    void queueAround(const Shifts& shifts);

    Target m_target;
    int m_radius = 0;
    int m_maxRuns = 0;
    std::vector<Cell> m_cells;
    std::vector<std::array<double, kMaxSweepClicks>> m_xs;
    std::deque<Shifts> m_queue;
    std::optional<Shifts> m_pending;
    int m_runs = 0;
    int m_untrusted = 0;
    bool m_complete = true;
};

// The sweep's result as the timings Engram keeps, one for each click.
std::vector<LabTiming> toTimings(const Recording& recording, const SweepResult& result, std::int64_t nowMs);

} // namespace engram::lab
