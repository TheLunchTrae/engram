#pragma once

#include "engram/types.hpp"

#include <cstdint>
#include <filesystem>
#include <random>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace engram::test {

// A directory of this test run's own, removed when the run ends, so that two
// runs on one machine do not write over each other.
inline const std::filesystem::path& scratchDirectory() {
    struct Scratch {
        std::filesystem::path path = std::filesystem::temp_directory_path()
            / ("engram-core-tests-" + std::to_string(std::random_device{}()));
        ~Scratch() {
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }
    };
    static const Scratch scratch;
    return scratch.path;
}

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
    // The session of the attempts added from here on.
    LogBuilder& session(std::string id) {
        m_session = std::move(id);
        return *this;
    }
    Attempt& last() { return log.attempts.back(); }

    LevelLog log;

private:
    LogBuilder& add(double start, double end, Outcome outcome, int times) {
        for (int i = 0; i < times; ++i) {
            log.attempts.push_back(run(start, end, outcome, m_time));
            log.attempts.back().session = m_session;
            m_time += kMinute;
        }
        return *this;
    }

    std::int64_t m_time;
    std::string m_session = "s1";
};

} // namespace engram::test
