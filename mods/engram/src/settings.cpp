#include "settings.hpp"

#include <Geode/Geode.hpp>

#include <algorithm>
#include <cstdint>

using namespace geode::prelude;

namespace engram::gd {

namespace {

int integer(std::string_view key) {
    return static_cast<int>(Mod::get()->getSettingValue<std::int64_t>(key));
}

double real(std::string_view key) {
    return Mod::get()->getSettingValue<double>(key);
}

constexpr std::pair<const char*, SchedulerMode> kSchedulers[] = {
    {"Blocked", SchedulerMode::Blocked},
    {"Interleaved review", SchedulerMode::Interleaved},
    {"Backward chain", SchedulerMode::BackwardChain},
    {"Growing windows", SchedulerMode::GrowingWindows},
};

} // namespace

double anchorTolerancePct(std::optional<double> levelLength) {
    if (!levelLength || !(*levelLength > 0)) return Config{}.anchorTolerancePct;
    return real("anchor-merge-distance") * kBlock / *levelLength * 100.0;
}

Config readConfig(std::optional<double> levelLength) {
    Config config;
    config.anchorTolerancePct = anchorTolerancePct(levelLength);
    config.anchorMinAttempts = integer("anchor-min-attempts");
    config.anchorMinSessions = integer("anchor-min-sessions");
    config.anchorFreshDays = integer("anchor-fresh-days");
    config.countFlagged = Mod::get()->getSettingValue<bool>("count-flagged");

    // Each pair is "passes out of a window": a window smaller than its passes
    // could never be met, so the window grows to fit.
    config.acquirePasses = integer("acquire-passes");
    config.acquireWindow = std::max(integer("acquire-window"), config.acquirePasses);
    config.coldAttemptsPerDay = integer("cold-attempts-per-day");
    config.coldPassesPerDay = std::min(integer("cold-passes-per-day"), config.coldAttemptsPerDay);
    config.coldDays = integer("cold-days");
    config.warmPasses = integer("warm-passes");
    config.warmWindow = std::max(integer("warm-window"), config.warmPasses);
    config.stablePasses = integer("stable-passes");
    config.stableWindow = std::max(integer("stable-window"), config.stablePasses);
    config.windowPasses = integer("window-passes");

    config.weightCold = real("weight-cold");
    config.weightRecency = real("weight-recency");
    config.weightEnd = real("weight-end");
    config.recencyHalfLifeDays = real("recency-half-life-days");
    config.interleaveRun = integer("interleave-run");

    config.clickMinPasses = integer("click-min-passes");
    config.killerShare = integer("killer-share") / 100.0;
    config.killerMinDeaths = integer("killer-min-deaths");
    // The settings are pass rates in percent. A fade that would end before
    // it starts ends where it starts.
    config.cueFadeFrom = integer("cue-fade-from") / 100.0;
    config.cueFadeTo = std::max(integer("cue-fade-to") / 100.0, config.cueFadeFrom);
    return config;
}

SchedulerMode defaultSchedulerMode() {
    const auto chosen = Mod::get()->getSettingValue<std::string>("scheduler-mode");
    for (const auto& [label, mode] : kSchedulers) {
        if (chosen == label) return mode;
    }
    return SchedulerMode::Blocked;
}

bool showPracticeLabel() {
    return Mod::get()->getSettingValue<bool>("show-practice-label");
}

bool detectSpeedhackByTiming() {
    return Mod::get()->getSettingValue<bool>("detect-speedhack-timing");
}

bool logNormalClicks() {
    return Mod::get()->getSettingValue<bool>("log-normal-clicks");
}

CueSettings readCueSettings() {
    CueSettings settings;
    settings.marker = Mod::get()->getSettingValue<bool>("cue-marker");
    settings.tick = Mod::get()->getSettingValue<bool>("cue-tick");
    settings.tickOffsetSeconds = integer("cue-tick-offset") / 1000.0;
    settings.tickVolume = static_cast<float>(integer("cue-tick-volume")) / 100.f;
    return settings;
}

std::string schedulerLabel(SchedulerMode mode) {
    for (const auto& [label, candidate] : kSchedulers) {
        if (candidate == mode) return label;
    }
    return "Blocked";
}

} // namespace engram::gd
