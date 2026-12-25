#include "engram/config.hpp"

#include <doctest/doctest.h>

using namespace engram;

TEST_CASE("thresholds that cannot hold together are made to, and the others stay as they are") {
    Config config;
    config.acquirePasses = 12;          // of 10
    config.warmPasses = 11;             // of 10
    config.stablePasses = 40;
    config.stableWindow = 30;
    config.coldPassesPerDay = 5;        // of 3
    config.cueFadeFrom = 0.9;           // to 0.8

    const Config fixed = consistent(config);

    CHECK(fixed.acquirePasses == 12);
    CHECK(fixed.acquireWindow == 12);
    CHECK(fixed.warmWindow == 11);
    CHECK(fixed.stableWindow == 40);
    CHECK(fixed.coldAttemptsPerDay == 3);
    CHECK(fixed.coldPassesPerDay == 3);
    CHECK(fixed.cueFadeFrom == 0.9);
    CHECK(fixed.cueFadeTo == 0.9);

    const Config defaults;
    const Config kept = consistent(defaults);
    CHECK(kept.acquireWindow == defaults.acquireWindow);
    CHECK(kept.warmWindow == defaults.warmWindow);
    CHECK(kept.stableWindow == defaults.stableWindow);
    CHECK(kept.coldPassesPerDay == defaults.coldPassesPerDay);
    CHECK(kept.cueFadeTo == defaults.cueFadeTo);
}
