#pragma once

#include "engram/clicks.hpp"
#include "engram/types.hpp"

#include <doctest/doctest.h>

#include <cstdint>
#include <filesystem>
#include <random>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#if defined(__linux__)
#include <csignal>
#include <sys/resource.h>
#endif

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

// Inputs of the first player's jump button on a level that is 1,000 units
// long, so that a click's percent is a tenth of its x. The x speed is 300
// units a second: 3 units are 10 milliseconds.
inline Click press(double x) {
    Click click;
    click.kind = {true, 1, 1};
    click.x = x;
    click.pct = x / 10;
    click.songMs = x * 4;
    click.speed = 300;
    return click;
}

inline Click release(double x) {
    Click click = press(x);
    click.kind.push = false;
    return click;
}

// A log and a click log that grow together: every attempt has an ID and a
// click track.
struct ClickScene {
    LevelLog log;
    ClickLog clicks;

    Attempt& add(double startPct, double endPct, Outcome outcome, std::vector<Click> inputs) {
        Attempt attempt = run(startPct, endPct, outcome, static_cast<std::int64_t>(log.attempts.size()) * kMinute);
        attempt.id = "a" + std::to_string(log.attempts.size() + 1);
        attempt.startX = startPct * 10;
        attempt.endX = endPct * 10;
        clicks.tracks.push_back({attempt.id, std::move(inputs), false});
        log.attempts.push_back(std::move(attempt));
        return log.attempts.back();
    }
    // Runs from the level start: to the end, or to a death at `x`.
    void pass(std::vector<Click> inputs, int times = 1) {
        for (int i = 0; i < times; ++i) add(0, 100, Outcome::Completed, inputs);
    }
    void death(double x, std::vector<Click> inputs, int times = 1) {
        for (int i = 0; i < times; ++i) add(0, x / 10, Outcome::Died, inputs);
    }
};

#if defined(__linux__)

// While it lives, no file may grow past `bytes`: a write that would is cut
// short there, the way a full disk cuts it.
class FileSizeLimit {
public:
    explicit FileSizeLimit(std::uintmax_t bytes) {
        m_handler = std::signal(SIGXFSZ, SIG_IGN);
        REQUIRE(getrlimit(RLIMIT_FSIZE, &m_saved) == 0);
        rlimit tight = m_saved;
        tight.rlim_cur = bytes;
        REQUIRE(setrlimit(RLIMIT_FSIZE, &tight) == 0);
    }
    ~FileSizeLimit() {
        setrlimit(RLIMIT_FSIZE, &m_saved);
        std::signal(SIGXFSZ, m_handler);
    }
    FileSizeLimit(const FileSizeLimit&) = delete;
    FileSizeLimit& operator=(const FileSizeLimit&) = delete;

private:
    rlimit m_saved{};
    void (*m_handler)(int) = SIG_DFL;
};

#endif

} // namespace engram::test
