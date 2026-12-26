#include "lab/sweep.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <utility>

namespace engram::lab {

namespace {

// The recording's input after index `after` that is click number `place` of
// a pattern of Engram's, whose section starts at `anchorPct`: the input at
// that place where the recording has one, and otherwise the nearest. Nothing
// when that input is not one to sweep.
int findInput(
    const Recording& recording, const ClickPattern& pattern, int place, double anchorPct, int after
) {
    const ClickStat& stat = pattern.clicks[static_cast<std::size_t>(place)];
    const int order = orderOf(pattern.clicks, static_cast<std::size_t>(place)).place;
    int found = -1;
    double nearest = 0;
    for (std::size_t i = static_cast<std::size_t>(after + 1); i < recording.clicks.size(); ++i) {
        const Click& click = recording.clicks[i];
        if (click.kind != stat.kind) continue;
        if (click.x < stat.lowX - kClickReach || click.x > stat.highX + kClickReach) continue;
        if (i < recording.places.size() && recording.places[i] && recording.places[i]->place == order
            && recording.places[i]->anchorPct == anchorPct) {
            found = static_cast<int>(i);
            break;
        }
        const double distance = std::abs(click.x - stat.centerX);
        if (found < 0 || distance < nearest) {
            found = static_cast<int>(i);
            nearest = distance;
        }
    }
    return found >= 0 && recording.sweepable(found) ? found : -1;
}

// Calls `visit` with every neighbor of `shifts`: each of the first `dims`
// entries one step earlier, the same or one step later, apart from `shifts`
// itself.
template <class Visit>
void eachNeighbor(const Shifts& shifts, std::size_t dims, Visit&& visit) {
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
        for (int i = 0; i < static_cast<int>(recording.inputs.size()); ++i) {
            if (recording.sweepable(i)) targets.push_back({{i}});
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
                            deaths += pattern.clicks[static_cast<std::size_t>(i)].latestDeaths.total();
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
                // The recording can have two players' clicks the other way
                // around than the pattern.
                std::array<int, 2> after{-1, -1};
                bool found = true;
                for (int i = first; found && i <= last; ++i) {
                    int& input = after[pattern.clicks[static_cast<std::size_t>(i)].kind.player == 2 ? 1 : 0];
                    input = findInput(recording, pattern, i, section.fromPct, input);
                    found = input >= 0;
                    target.clicks.push_back(input);
                }
                if (!found) continue;
                std::sort(target.clicks.begin(), target.clicks.end());
                if (std::any_of(target.clicks.begin(), target.clicks.end(), swept)) continue;
                targets.push_back(std::move(target));
            }
        }
    }

    for (const SectionClicks& section : analysis.sections) {
        if (section.state != ClickState::Ready) continue;
        for (const ClickPattern& pattern : section.patterns) {
            for (std::size_t click = 0; click < pattern.clicks.size(); ++click) {
                if (!pattern.clicks[click].killer) continue;
                const int input = findInput(recording, pattern, static_cast<int>(click), section.fromPct, -1);
                if (input < 0 || swept(input)) continue;
                targets.push_back({{input}});
            }
        }
    }
    return targets;
}

Sweep::Sweep(const Recording& recording, Target target, int radius, int maxRuns)
    : m_target(std::move(target)), m_radius(std::max(radius, 1)), m_maxRuns(maxRuns),
      m_units(recording.unitsInStep()) {
    if (m_target.clicks.size() > kMaxSweepClicks) m_target.clicks.resize(kMaxSweepClicks);
    std::size_t cells = 1;
    for (std::size_t i = 0; i < m_target.clicks.size(); ++i) cells *= static_cast<std::size_t>(this->side());
    m_cells.assign(cells, Cell::Unknown);
    m_landings.assign(cells, {});

    // The recording as it is passed: that is what made it a recording.
    const Shifts origin{};
    const std::size_t at = this->indexOf(origin);
    m_cells[at] = Cell::Passed;
    for (std::size_t i = 0; i < m_target.clicks.size(); ++i) {
        const auto input = static_cast<std::size_t>(m_target.clicks[i]);
        if (input >= recording.clicks.size()) continue;
        const Input& recorded = recording.inputs[input];
        m_landings[at][i] = {recording.clicks[input].x, recorded.place == Place::InStep && !recorded.split};
        m_fine[i] = recording.fine(m_target.clicks[i]);
    }
    this->queueAround(origin);
}

bool Sweep::inside(const Shifts& steps) const {
    for (std::size_t i = 0; i < m_target.clicks.size(); ++i) {
        if (std::abs(steps[i]) > m_radius) return false;
    }
    return true;
}

std::size_t Sweep::indexOf(const Shifts& steps) const {
    std::size_t index = 0;
    for (std::size_t i = 0; i < m_target.clicks.size(); ++i) {
        index = index * static_cast<std::size_t>(this->side()) + static_cast<std::size_t>(steps[i] + m_radius);
    }
    return index;
}

Sweep::Cell Sweep::cellAt(const Shifts& steps) const {
    return this->inside(steps) ? m_cells[this->indexOf(steps)] : Cell::Unknown;
}

void Sweep::queueAround(const Shifts& steps) {
    eachNeighbor(steps, m_target.clicks.size(), [&](const Shifts& next) {
        if (!this->inside(next)) return;
        Cell& cell = m_cells[this->indexOf(next)];
        if (cell != Cell::Unknown) return;
        cell = Cell::Queued;
        m_queue.push_back(next);
    });
}

Shifts Sweep::unitsOf(const Shifts& steps) const {
    Shifts units = steps;
    for (int& shift : units) shift *= m_units;
    return units;
}

bool Sweep::found(const End& end) const {
    return !end.given && std::abs(end.fail - end.pass) <= 1;
}

bool Sweep::fine(std::size_t click) const {
    bool any = false;
    for (const End& end : m_ends) {
        if (end.click != click) continue;
        // A click that was buffered at the end of its window was at no
        // place inside that step.
        if (!this->found(end) || end.at.buffered) return false;
        any = true;
    }
    return any;
}

void Sweep::beginEnds() {
    m_stage = Stage::Ends;
    const SweepResult steps = this->stepsResult();
    for (std::size_t i = 0; i < steps.clicks.size(); ++i) m_best[i] = steps.clicks[i].best;
    for (std::size_t i = 0; i < steps.clicks.size(); ++i) {
        if (!m_fine[i]) continue;
        const ClickWindow& window = steps.clicks[i];
        const auto end = [&](int pass, int direction) {
            Shifts at = m_best;
            at[i] = pass;
            m_ends.push_back({i, pass * m_units, (pass + direction) * m_units, m_landings[this->indexOf(at)][i]});
        };
        if (!window.lowOpen) end(window.low, -1);
        if (!window.highOpen) end(window.high, 1);
    }
}

std::optional<Shifts> Sweep::next(const Recording& recording) {
    if (m_pending) return m_pending;
    const std::size_t dims = m_target.clicks.size();
    Schedule scratch;
    const auto moved = [&](const Shifts& units) {
        return plan(recording, m_target.clicks, std::span<const int>(units.data(), dims), scratch);
    };
    const auto spent = [&] {
        if (m_runs < m_maxRuns) return false;
        m_complete = false;
        return true;
    };

    while (!m_queue.empty()) {
        if (spent()) return std::nullopt;
        const Shifts steps = m_queue.front();
        m_queue.pop_front();
        const Shifts units = this->unitsOf(steps);
        if (const Move move = moved(units); move != Move::Possible) {
            m_cells[this->indexOf(steps)] = move == Move::Blocked ? Cell::Blocked : Cell::Outside;
            continue;
        }
        m_pending = units;
        return m_pending;
    }
    // A sweep that stopped short has not found the windows to look into.
    if (!m_complete || m_units == 1) return std::nullopt;

    if (m_stage == Stage::Steps) this->beginEnds();
    for (; m_end < m_ends.size(); ++m_end) {
        End& end = m_ends[m_end];
        while (!end.given && std::abs(end.fail - end.pass) > 1) {
            const int middle = end.pass + (end.fail - end.pass) / 2;
            Shifts units = this->unitsOf(m_best);
            units[end.click] = middle;
            if (moved(units) != Move::Possible) {
                end.fail = middle;
                continue;
            }
            if (spent()) return std::nullopt;
            m_pending = units;
            return m_pending;
        }
    }

    // The window of a click on its own is all the sweep has to judge the
    // shift by, so the middle of the window as it is known by now is the
    // one to recommend.
    if (dims == 1 && !m_middleTried && this->fine(0)) {
        m_middleTried = true;
        m_stage = Stage::Middle;
        const SweepResult found = this->result();
        const int middle = (found.clicks[0].low + found.clicks[0].high) / 2;
        Shifts units{};
        units[0] = middle;
        if (this->leavesOutside(units)) return std::nullopt;
        if (middle % m_units == 0) {
            // A whole step, which the first stage tried.
            Shifts steps{};
            steps[0] = middle / m_units;
            m_middle = middle;
            m_middleX = m_landings[this->indexOf(steps)][0].x;
        } else if (moved(units) == Move::Possible) {
            if (spent()) return std::nullopt;
            m_pending = units;
            return m_pending;
        }
    }
    return std::nullopt;
}

void Sweep::report(RunOutcome outcome, std::span<const Landing> landings) {
    if (!m_pending) return;
    const Shifts units = *m_pending;
    m_pending.reset();
    ++m_runs;
    if (outcome == RunOutcome::Untrusted) ++m_untrusted;

    if (m_stage == Stage::Middle) {
        if (outcome == RunOutcome::Passed && !landings.empty()) {
            m_middle = units[0];
            m_middleX = landings[0].x;
        }
        return;
    }
    if (m_stage == Stage::Ends) {
        End& end = m_ends[m_end];
        switch (outcome) {
            case RunOutcome::Passed:
                end.pass = units[end.click];
                if (end.click < landings.size()) end.at = landings[end.click];
                break;
            case RunOutcome::Died: end.fail = units[end.click]; break;
            case RunOutcome::Untrusted: end.given = true; break;
        }
        return;
    }

    Shifts steps = units;
    for (int& shift : steps) shift /= m_units;
    const std::size_t at = this->indexOf(steps);
    switch (outcome) {
        case RunOutcome::Passed:
            m_cells[at] = Cell::Passed;
            for (std::size_t i = 0; i < m_target.clicks.size() && i < landings.size(); ++i) {
                m_landings[at][i] = landings[i];
            }
            this->queueAround(steps);
            break;
        case RunOutcome::Died: m_cells[at] = Cell::Died; break;
        case RunOutcome::Untrusted: m_cells[at] = Cell::Untrusted; break;
    }
}

bool Sweep::leavesOutside(const Shifts& shifts) const {
    for (std::size_t i = 0; i < m_target.clicks.size(); ++i) {
        if (shifts[i] == 0) continue;
        Shifts at{};
        while (this->cellAt(at) == Cell::Passed) at[i] += shifts[i] > 0 ? -1 : 1;
        if (this->cellAt(at) == Cell::Outside) return true;
    }
    return false;
}

SweepResult Sweep::stepsResult() const {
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
            eachNeighbor(shifts, dims, [&](const Shifts& next) {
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
    // Where nothing stops the clicks as far as the sweep looked, no shift is
    // known to be better than the recording's.
    Shifts best{};
    int bestReach = reach[this->indexOf(best)];
    if (std::any_of(m_cells.begin(), m_cells.end(), closes)) {
        eachPassed([&](const Shifts& shifts) {
            if (this->leavesOutside(shifts)) return;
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
    }

    SweepResult result;
    result.margin = std::max(bestReach - 1, 0);
    for (std::size_t i = 0; i < dims; ++i) {
        ClickWindow window;
        window.input = m_target.clicks[i];
        window.best = best[i];
        window.x = m_landings[this->indexOf(best)][i].x;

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
            x = m_landings[this->indexOf(at)][i].x;
            const Cell edge = this->cellAt(beyond);
            open = !closes(edge);
        };
        walk(-1, window.low, window.lowOpen, window.lowX);
        walk(1, window.high, window.highOpen, window.highX);
        result.clicks.push_back(window);
    }
    return result;
}

SweepResult Sweep::result() const {
    SweepResult result = this->stepsResult();
    result.unitsInStep = m_units;
    result.untrustedRuns = m_untrusted;
    result.complete = m_complete;
    for (std::size_t i = 0; i < result.clicks.size(); ++i) {
        ClickWindow& window = result.clicks[i];
        window.best *= m_units;
        window.low *= m_units;
        window.high *= m_units;
        // A window with an end that was not found to a unit stays in whole
        // steps at both.
        if (!this->fine(i)) continue;
        window.fine = true;
        for (const End& end : m_ends) {
            if (end.click != i) continue;
            (end.fail < end.pass ? window.low : window.high) = end.pass;
            (end.fail < end.pass ? window.lowX : window.highX) = end.at.x;
        }
    }
    if (m_middle) {
        result.clicks[0].best = *m_middle;
        result.clicks[0].x = m_middleX;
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
        if (input < recording.places.size()) timing.place = recording.places[input];
        timing.x = window.x;
        timing.lowX = window.lowX;
        timing.highX = window.highX;
        timing.lowOpen = window.lowOpen;
        timing.highOpen = window.highOpen;
        // x falls where the level runs backward.
        if (timing.lowX > timing.highX) {
            std::swap(timing.lowX, timing.highX);
            std::swap(timing.lowOpen, timing.highOpen);
        }
        timing.grain = window.fine ? 1.0 / result.unitsInStep : 1.0;
        timing.clicks = static_cast<int>(result.clicks.size());
        timing.timeMs = nowMs;
        timing.ofCase = recording.ofCase();
        timings.push_back(timing);
    }
    return timings;
}

} // namespace engram::lab
