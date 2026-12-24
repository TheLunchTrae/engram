#include "lab/rhythm.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>

namespace engram::lab {

namespace {

constexpr double kShortestMs = 200.0;   // 300 beats a minute
constexpr double kLongestMs = 1000.0;   // 60 beats a minute
constexpr double kToleranceMs = 25.0;

// The most presses read. More add time and no certainty.
constexpr std::size_t kMostPresses = 400;
// How much of the level is read, from its first press. The search takes
// time in proportion to it, and a level keeps its beat from the start.
constexpr double kMostSpanMs = 240'000.0;
// How closely the presses keep a beat: the length of their mean direction
// when each press is a point on a circle that one period goes round once.
// 1 when every press is on the beat, near 0 when they fall anywhere.
constexpr double kFirmest = 0.8;
// With `n` presses that fall anywhere, n times the square of that length
// exceeds t with a chance of e^-t. The search tries a few hundred periods,
// so 14 keeps a false beat under one search in a thousand. It also takes at
// least 14 presses to get there.
constexpr double kLeastEvidence = 14.0;

struct Fit {
    double strength = 0;    // 0 to 1
    double phaseMs = 0;
};

Fit fit(std::span<const double> times, double periodMs) {
    double across = 0;
    double up = 0;
    for (const double time : times) {
        const double angle = 2 * std::numbers::pi * time / periodMs;
        across += std::cos(angle);
        up += std::sin(angle);
    }
    const auto count = static_cast<double>(times.size());
    Fit result;
    result.strength = std::hypot(across, up) / count;
    result.phaseMs = std::atan2(up, across) / (2 * std::numbers::pi) * periodMs;
    return result;
}

} // namespace

std::vector<double> pressTimes(const ClickAnalysis& analysis) {
    std::vector<double> times;
    for (const SectionClicks& section : analysis.sections) {
        if (section.patterns.empty()) continue;
        for (const ClickStat& click : section.patterns.front().clicks) {
            if (click.kind.push) times.push_back(click.songMs);
        }
    }
    return times;
}

std::optional<Beat> findBeat(std::span<const double> songMs) {
    if (songMs.empty()) return std::nullopt;
    const double first = *std::min_element(songMs.begin(), songMs.end());
    std::vector<double> early;
    for (const double time : songMs) {
        if (time - first <= kMostSpanMs) early.push_back(time);
    }
    if (early.empty()) return std::nullopt;
    std::vector<double> times;
    // Evenly spread over what is read, when there are more than are read.
    const std::size_t stride = (early.size() + kMostPresses - 1) / kMostPresses;
    for (std::size_t i = 0; i < early.size(); i += stride) times.push_back(early[i]);
    const double span = *std::max_element(times.begin(), times.end()) - first;
    if (!(span > kLongestMs)) return std::nullopt;

    // Two periods are told apart once the presses at the far end drift by
    // an eighth of a beat between them.
    std::vector<double> periods;
    std::vector<double> strengths;
    for (double period = kShortestMs; period <= kLongestMs; period += period * period / (8 * span)) {
        periods.push_back(period);
        strengths.push_back(fit(times, period).strength);
    }
    const double strongest = *std::max_element(strengths.begin(), strengths.end());
    const auto count = static_cast<double>(times.size());
    if (strongest < kFirmest || count * strongest * strongest < kLeastEvidence) return std::nullopt;

    // Presses on a beat are on every beat twice as fast too. The slowest
    // beat that fits about as well is the one to count along with.
    std::size_t best = periods.size();
    for (std::size_t i = 0; i < periods.size(); ++i) {
        const bool peak = (i == 0 || strengths[i] >= strengths[i - 1])
            && (i + 1 == periods.size() || strengths[i] >= strengths[i + 1]);
        if (peak && strengths[i] >= 0.9 * strongest) best = i;
    }
    if (best == periods.size()) return std::nullopt;

    // Between its neighbours the fit has one top, which a search by thirds
    // finds to well under a millisecond over the whole level.
    double low = periods[best > 0 ? best - 1 : best];
    double high = periods[best + 1 < periods.size() ? best + 1 : best];
    for (int i = 0; i < 60; ++i) {
        const double third = (high - low) / 3;
        if (fit(times, low + third).strength < fit(times, high - third).strength) {
            low += third;
        } else {
            high -= third;
        }
    }
    const double period = (low + high) / 2;
    return Beat{period, fit(times, period).phaseMs};
}

bool onBeat(const Beat& beat, double songMs) {
    if (!(beat.periodMs > 0)) return false;
    const double off = std::remainder(songMs - beat.phaseMs, beat.periodMs);
    return std::abs(off) <= std::min(kToleranceMs, beat.periodMs / 8);
}

} // namespace engram::lab
