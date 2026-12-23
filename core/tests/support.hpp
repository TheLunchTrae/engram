#pragma once

#include "engram/types.hpp"

#include <cstdint>
#include <initializer_list>
#include <vector>

namespace engram::test {

inline constexpr std::int64_t kMinute = 60'000;
inline constexpr std::int64_t kDay = 86'400'000;

inline Attempt run(double start, double end, Outcome outcome, std::int64_t timeMs) {
    Attempt attempt;
    attempt.levelId = 1;
    attempt.session = "s1";
    attempt.timeMs = timeMs;
    attempt.startPct = start;
    attempt.endPct = end;
    attempt.outcome = outcome;
    return attempt;
}

// Builds a log whose attempts are one minute apart, starting at `timeMs`.
class LogBuilder {
public:
    explicit LogBuilder(std::int64_t timeMs = 0) : m_time(timeMs) {}

    LogBuilder& died(double start, double end, int times = 1) {
        return add(start, end, Outcome::Died, times);
    }
    LogBuilder& completed(double start, int times = 1) {
        return add(start, 100, Outcome::Completed, times);
    }
    LogBuilder& aborted(double start, double end, int times = 1) {
        return add(start, end, Outcome::Aborted, times);
    }
    LogBuilder& at(std::int64_t timeMs) {
        m_time = timeMs;
        return *this;
    }
    LogBuilder& nextDay() {
        m_time = (m_time / kDay + 1) * kDay;
        return *this;
    }
    Attempt& last() { return log.attempts.back(); }

    LevelLog log;

private:
    LogBuilder& add(double start, double end, Outcome outcome, int times) {
        for (int i = 0; i < times; ++i) {
            log.attempts.push_back(run(start, end, outcome, m_time));
            m_time += kMinute;
        }
        return *this;
    }

    std::int64_t m_time;
};

} // namespace engram::test
