#include "lab/sweep.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <utility>

namespace engram::lab {

namespace {

// How far outside a click's surviving range the recording's input may be and
// still be that click: nearer than two clicks of one kind can be.
constexpr double kMatchSlack = 10.0;

// The recording's input after index `after` that is Engram's click `stat`.
int findInput(const Recording& recording, const ClickStat& stat, int after) {
    int found = -1;
    double nearest = 0;
    for (std::size_t i = static_cast<std::size_t>(after + 1); i < recording.clicks.size(); ++i) {
        const Click& click = recording.clicks[i];
        if (click.kind != stat.kind) continue;
        if (click.x < stat.lowX - kMatchSlack || click.x > stat.highX + kMatchSlack) continue;
        const double distance = std::abs(click.x - stat.centreX);
        if (found < 0 || distance < nearest) {
            found = static_cast<int>(i);
            nearest = distance;
        }
    }
    return found;
}

// Calls `visit` with every neighbour of `shifts`: each of the first `dims`
// entries one step earlier, the same or one step later, apart from `shifts`
// itself.
template <class Visit>
void eachNeighbour(const Shifts& shifts, std::size_t dims, Visit&& visit) {
    Shifts step{};
    step.fill(-1);
    while (true) {
        Shifts next = shifts;
        bool moved = false;
        for (std::size_t i = 0; i < dims; ++i) {
            next[i] += step[i];
            moved = moved || step[i] != 0;
        }
        if (moved) visit(next);

        std::size_t i = 0;
        while (i < dims && step[i] == 1) step[i++] = -1;
        if (i == dims) return;
        ++step[i];
    }
}

} // namespace

std::vector<Target> planTargets(const Recording& recording, const ClickAnalysis& analysis, Scope scope) {
    std::vector<Target> targets;
    if (scope == Scope::Every) {
        for (std::size_t i = 0; i < recording.inputs.size(); ++i) {
            targets.push_back({{static_cast<int>(i)}});
        }
        return targets;
    }

    const auto swept = [&](int input) {
        return std::any_of(targets.begin(), targets.end(), [&](const Target& target) {
            return std::find(target.clicks.begin(), target.clicks.end(), input) != target.clicks.end();
        });
    };

    for (const SectionClicks& section : analysis.sections) {
        if (section.state != ClickState::Ready) continue;
        for (const ClickPattern& pattern : section.patterns) {
            for (const ClickChain& chain : pattern.chains) {
                int first = chain.first;
                int last = chain.last;
                if (first < 0 || last < first || static_cast<std::size_t>(last) >= pattern.clicks.size()) continue;
                const int most = static_cast<int>(kMaxSweepClicks);
                if (last - first + 1 > most) {
                    int bestFirst = first;
                    int bestDeaths = -1;
                    for (int from = first; from + most - 1 <= last; ++from) {
                        int deaths = 0;
                        for (int i = from; i < from + most; ++i) {
                            deaths += pattern.clicks[static_cast<std::size_t>(i)].deaths.total();
                        }
                        if (deaths > bestDeaths) {
                            bestDeaths = deaths;
                            bestFirst = from;
                        }
                    }
                    first = bestFirst;
                    last = bestFirst + most - 1;
                }

                Target target;
                int after = -1;
                for (int i = first; i <= last; ++i) {
                    after = findInput(recording, pattern.clicks[static_cast<std::size_t>(i)], after);
                    if (after < 0) break;
                    target.clicks.push_back(after);
                }
                if (after < 0) continue;
                if (std::any_of(target.clicks.begin(), target.clicks.end(), swept)) continue;
                targets.push_back(std::move(target));
            }
        }
    }

    for (const SectionClicks& section : analysis.sections) {
        if (section.state != ClickState::Ready) continue;
        for (const ClickPattern& pattern : section.patterns) {
            for (const ClickStat& click : pattern.clicks) {
                if (!click.killer) continue;
                const int input = findInput(recording, click, -1);
                if (input < 0 || swept(input)) continue;
                targets.push_back({{input}});
            }
        }
    }
    return targets;
}

Sweep::Sweep(const Recording& recording, Target target, int radius, int maxRuns)
    : m_target(std::move(target)), m_radius(std::max(radius, 1)), m_maxRuns(maxRuns) {
    if (m_target.clicks.size() > kMaxSweepClicks) m_target.clicks.resize(kMaxSweepClicks);
    std::size_t cells = 1;
    for (std::size_t i = 0; i < m_target.clicks.size(); ++i) cells *= static_cast<std::size_t>(this->side());
    m_cells.assign(cells, Cell::Unknown);
    m_xs.assign(cells, {});

    // The recording as it is passed: that is what made it a recording.
    const Shifts origin{};
    const std::size_t at = this->indexOf(origin);
    m_cells[at] = Cell::Passed;
    for (std::size_t i = 0; i < m_target.clicks.size(); ++i) {
        const auto input = static_cast<std::size_t>(m_target.clicks[i]);
        if (input < recording.clicks.size()) m_xs[at][i] = recording.clicks[input].x;
    }
    this->queueAround(origin);
}

bool Sweep::inside(const Shifts& shifts) const {
    for (std::size_t i = 0; i < m_target.clicks.size(); ++i) {
        if (std::abs(shifts[i]) > m_radius) return false;
    }
    return true;
}

std::size_t Sweep::indexOf(const Shifts& shifts) const {
    std::size_t index = 0;
    for (std::size_t i = 0; i < m_target.clicks.size(); ++i) {
        index = index * static_cast<std::size_t>(this->side()) + static_cast<std::size_t>(shifts[i] + m_radius);
    }
    return index;
}

Sweep::Cell Sweep::cellAt(const Shifts& shifts) const {
    return this->inside(shifts) ? m_cells[this->indexOf(shifts)] : Cell::Unknown;
}

void Sweep::queueAround(const Shifts& shifts) {
    eachNeighbour(shifts, m_target.clicks.size(), [&](const Shifts& next) {
        if (!this->inside(next)) return;
        Cell& cell = m_cells[this->indexOf(next)];
        if (cell != Cell::Unknown) return;
        cell = Cell::Queued;
        m_queue.push_back(next);
    });
}

std::optional<Shifts> Sweep::next(const Recording& recording) {
    if (m_pending) return m_pending;
    Schedule scratch;
    while (!m_queue.empty()) {
        if (m_runs >= m_maxRuns) {
            m_complete = false;
            return std::nullopt;
        }
        const Shifts shifts = m_queue.front();
        m_queue.pop_front();
        if (!plan(recording, m_target.clicks, std::span<const int>(shifts.data(), m_target.clicks.size()), scratch)) {
            m_cells[this->indexOf(shifts)] = Cell::Impossible;
            continue;
        }
        m_pending = shifts;
        return m_pending;
    }
    return std::nullopt;
}

void Sweep::report(RunOutcome outcome, std::span<const double> xs) {
    if (!m_pending) return;
    const Shifts shifts = *m_pending;
    m_pending.reset();
    ++m_runs;

    const std::size_t at = this->indexOf(shifts);
    switch (outcome) {
        case RunOutcome::Passed:
            m_cells[at] = Cell::Passed;
            for (std::size_t i = 0; i < m_target.clicks.size() && i < xs.size(); ++i) m_xs[at][i] = xs[i];
            this->queueAround(shifts);
            break;
        case RunOutcome::Died:
            m_cells[at] = Cell::Died;
            break;
        case RunOutcome::Untrusted:
            m_cells[at] = Cell::Untrusted;
            ++m_untrusted;
            break;
    }
}

SweepResult Sweep::result() const {
    const std::size_t dims = m_target.clicks.size();

    // For every set of shifts that passed, how many steps away the nearest
    // one is that did not pass or was not tried, counting a step on several
    // clicks at once as one step.
    std::vector<int> reach(m_cells.size(), 0);
    const int far = std::numeric_limits<int>::max() / 2;
    for (std::size_t i = 0; i < m_cells.size(); ++i) {
        if (m_cells[i] == Cell::Passed) reach[i] = far;
    }
    const auto eachPassed = [&](auto&& visit) {
        Shifts shifts{};
        for (std::size_t i = 0; i < dims; ++i) shifts[i] = -m_radius;
        while (true) {
            if (m_cells[this->indexOf(shifts)] == Cell::Passed) visit(shifts);
            std::size_t i = 0;
            while (i < dims && shifts[i] == m_radius) shifts[i++] = -m_radius;
            if (i == dims) return;
            ++shifts[i];
        }
    };
    for (bool changed = true; changed;) {
        changed = false;
        eachPassed([&](const Shifts& shifts) {
            int nearest = far;
            eachNeighbour(shifts, dims, [&](const Shifts& next) {
                nearest = std::min(nearest, this->inside(next) ? reach[this->indexOf(next)] : 0);
            });
            int& own = reach[this->indexOf(shifts)];
            if (nearest + 1 < own) {
                own = nearest + 1;
                changed = true;
            }
        });
    }

    const auto moved = [&](const Shifts& shifts) {
        int total = 0;
        for (std::size_t i = 0; i < dims; ++i) total += std::abs(shifts[i]);
        return total;
    };
    Shifts best{};
    int bestReach = 0;
    eachPassed([&](const Shifts& shifts) {
        const int own = reach[this->indexOf(shifts)];
        const bool better = own > bestReach
            || (own == bestReach
                && (moved(shifts) < moved(best)
                    || (moved(shifts) == moved(best)
                        && std::lexicographical_compare(
                            shifts.begin(), shifts.end(), best.begin(), best.end()
                        ))));
        if (better) {
            best = shifts;
            bestReach = own;
        }
    });

    SweepResult result;
    result.margin = std::max(bestReach - 1, 0);
    result.runs = m_runs;
    result.untrustedRuns = m_untrusted;
    result.complete = m_complete;
    for (std::size_t i = 0; i < dims; ++i) {
        ClickWindow window;
        window.input = m_target.clicks[i];
        window.best = best[i];
        window.x = m_xs[this->indexOf(best)][i];

        // Along this click alone, the passing shifts that reach the best one
        // without a gap.
        const auto walk = [&](int direction, int& end, bool& open, double& x) {
            Shifts at = best;
            Shifts beyond = best;
            beyond[i] += direction;
            while (this->cellAt(beyond) == Cell::Passed) {
                at = beyond;
                beyond[i] += direction;
            }
            end = at[i];
            x = m_xs[this->indexOf(at)][i];
            const Cell edge = this->cellAt(beyond);
            open = edge != Cell::Died && edge != Cell::Impossible;
        };
        walk(-1, window.low, window.lowOpen, window.lowX);
        walk(1, window.high, window.highOpen, window.highX);
        result.clicks.push_back(window);
    }
    return result;
}

std::vector<LabTiming> toTimings(const Recording& recording, const SweepResult& result, std::int64_t nowMs) {
    std::vector<LabTiming> timings;
    for (const ClickWindow& window : result.clicks) {
        const auto input = static_cast<std::size_t>(window.input);
        if (window.input < 0 || input >= recording.inputs.size()) continue;
        LabTiming timing;
        timing.kind = recording.inputs[input].kind;
        timing.baselineX = recording.clicks[input].x;
        timing.x = window.x;
        // x falls where the level runs backwards.
        timing.lowX = std::min(window.lowX, window.highX);
        timing.highX = std::max(window.lowX, window.highX);
        timing.clicks = static_cast<int>(result.clicks.size());
        timing.timeMs = nowMs;
        timings.push_back(timing);
    }
    return timings;
}

} // namespace engram::lab
