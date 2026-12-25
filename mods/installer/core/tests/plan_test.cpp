#include "installer/plan.hpp"

#include <doctest/doctest.h>

#include <string>
#include <utility>
#include <vector>

using namespace installer;

namespace {

// Three mods shaped like the repository's: the app needs the base, and the
// add-on needs the app.
constexpr std::size_t kBase = 0;
constexpr std::size_t kApp = 1;
constexpr std::size_t kAddon = 2;
constexpr ManagedMod kMods[] = {
    {"base", "dev.base", "Base", true},
    {"app", "dev.app", "App", true},
    {"addon", "dev.addon", "Addon", false},
};

Version version(const char* text) {
    const auto parsed = Version::parse(text);
    REQUIRE_MESSAGE(parsed.has_value(), text);
    return *parsed;
}

Need need(std::size_t mod, const char* requirement) {
    const auto parsed = Requirement::parse(requirement);
    REQUIRE_MESSAGE(parsed.has_value(), requirement);
    return {mod, *parsed};
}

Package package(std::size_t mod, const char* versionText, std::vector<Need> needs = {}) {
    Package made;
    made.mod = mod;
    made.version = version(versionText);
    made.location = std::string(kMods[mod].slug) + "-" + versionText;
    made.sha256 = std::string(64, 'a');
    made.size = 1000;
    made.needs = std::move(needs);
    return made;
}

using Holdings = std::vector<std::optional<Installed>>;

Installed has(const char* versionText, std::vector<Need> needs = {}) {
    return Installed{version(versionText), true, std::move(needs)};
}

// The changes of a set as "mod version" pairs, in order.
using Versions = std::vector<std::pair<std::size_t, Version>>;

Versions changed(const Planned& planned) {
    REQUIRE_MESSAGE(planned.ok(), planned.problem);
    Versions versions;
    for (const Change& change : planned.plan.changes) versions.emplace_back(change.package.mod, change.package.version);
    return versions;
}

} // namespace

TEST_CASE("a package whose requirements hold is a set of its own") {
    const Holdings installed = {has("v1.0.0"), has("v1.0.0", {need(kBase, ">=v1.0.0")}), std::nullopt};
    const std::vector<Package> packages = {package(kBase, "v1.1.0"), package(kApp, "v1.1.0", {need(kBase, ">=v1.0.0")})};

    const Planned planned = planSet(kMods, installed, packages, {&packages[1], 1});

    CHECK(changed(planned) == Versions{{kApp, version("v1.1.0")}});
    REQUIRE(planned.plan.changes.size() == 1);
    CHECK(planned.plan.changes[0].from == version("v1.0.0"));
    CHECK_FALSE(planned.plan.goesBack());
}

TEST_CASE("a package brings in the newest version that meets what it needs") {
    const std::vector<Package> packages = {
        package(kBase, "v1.0.0"), package(kBase, "v1.1.0"), package(kBase, "v1.2.0"),
        package(kApp, "v1.1.0", {need(kBase, ">=v1.1.0")}),
    };
    const Package& asked = packages[3];

    SUBCASE("the needed mod is too old") {
        const Holdings installed = {has("v1.0.0"), std::nullopt, std::nullopt};
        CHECK(changed(planSet(kMods, installed, packages, {&asked, 1})) == Versions{{kBase, version("v1.2.0")}, {kApp, version("v1.1.0")}});
    }
    SUBCASE("the needed mod is not installed") {
        const Holdings installed = {std::nullopt, std::nullopt, std::nullopt};
        CHECK(changed(planSet(kMods, installed, packages, {&asked, 1})) == Versions{{kBase, version("v1.2.0")}, {kApp, version("v1.1.0")}});
    }
    SUBCASE("the needed mod is new enough: it stays") {
        const Holdings installed = {has("v1.1.0"), std::nullopt, std::nullopt};
        CHECK(changed(planSet(kMods, installed, packages, {&asked, 1})) == Versions{{kApp, version("v1.1.0")}});
    }
}

TEST_CASE("what a package brings in brings in what it needs in turn") {
    const std::vector<Package> packages = {
        package(kBase, "v1.1.0"),
        package(kApp, "v1.1.0", {need(kBase, ">=v1.1.0")}),
        package(kAddon, "v1.1.0", {need(kApp, ">=v1.1.0")}),
    };
    const Holdings installed = {has("v1.0.0"), has("v1.0.0", {need(kBase, ">=v1.0.0")}), std::nullopt};

    const Planned planned = planSet(kMods, installed, packages, {&packages[2], 1});

    CHECK(changed(planned) == Versions{{kBase, version("v1.1.0")}, {kApp, version("v1.1.0")}, {kAddon, version("v1.1.0")}});
}

TEST_CASE("there is no set when no available version meets a requirement") {
    const std::vector<Package> packages = {package(kBase, "v1.0.0"), package(kApp, "v1.1.0", {need(kBase, ">=v1.1.0")})};
    const Holdings installed = {has("v1.0.0"), std::nullopt, std::nullopt};

    const Planned planned = planSet(kMods, installed, packages, {&packages[1], 1});

    CHECK_FALSE(planned.ok());
    CHECK(planned.problem == "App v1.1.0 needs Base v1.1.0 or later, and no such version is available for your game.");
}

// Geode does not load a mod next to another major version of a mod it needs.
TEST_CASE("a version with another major number does not meet a requirement") {
    const std::vector<Package> packages = {package(kBase, "v2.0.0"), package(kApp, "v1.1.0", {need(kBase, ">=v1.1.0")})};
    const Holdings installed = {has("v1.0.0"), std::nullopt, std::nullopt};

    CHECK_FALSE(planSet(kMods, installed, packages, {&packages[1], 1}).ok());
}

TEST_CASE("going back takes the mods that need the newer version back with it") {
    const std::vector<Package> packages = {
        package(kApp, "v1.0.0"), package(kApp, "v1.1.0"), package(kApp, "v1.2.0"),
        package(kAddon, "v1.0.0", {need(kApp, ">=v1.0.0")}),
        package(kAddon, "v1.1.0", {need(kApp, ">=v1.1.0")}),
        package(kAddon, "v1.2.0", {need(kApp, ">=v1.2.0")}),
    };
    Holdings installed = {std::nullopt, has("v1.2.0"), has("v1.2.0", {need(kApp, ">=v1.2.0")})};

    SUBCASE("to the newest earlier version that works with it") {
        const Planned planned = planSet(kMods, installed, packages, {&packages[1], 1});
        CHECK(changed(planned) == Versions{{kApp, version("v1.1.0")}, {kAddon, version("v1.1.0")}});
        CHECK(planned.plan.goesBack());
    }
    SUBCASE("a mod that works with the earlier version stays") {
        installed[kAddon] = has("v1.1.0", {need(kApp, ">=v1.1.0")});
        CHECK(changed(planSet(kMods, installed, packages, {&packages[1], 1})) == Versions{{kApp, version("v1.1.0")}});
    }
    SUBCASE("a mod that is not installed is not brought in") {
        installed[kAddon].reset();
        CHECK(changed(planSet(kMods, installed, packages, {&packages[1], 1})) == Versions{{kApp, version("v1.1.0")}});
    }
}

// The mod that follows moves the way the mod it needs moved, also when a
// version on the other side would work.
TEST_CASE("a mod follows the mod it needs in the direction that one moved") {
    SUBCASE("going back, it does not take a later version") {
        const std::vector<Package> packages = {
            package(kApp, "v1.0.0"),
            package(kAddon, "v1.0.0", {need(kApp, ">=v1.0.0")}),
            package(kAddon, "v1.3.0", {need(kApp, ">=v1.0.0")}),
        };
        const Holdings installed = {std::nullopt, has("v1.2.0"), has("v1.2.0", {need(kApp, ">=v1.2.0")})};

        const Planned planned = planSet(kMods, installed, packages, {&packages[0], 1});

        CHECK(changed(planned) == Versions{{kApp, version("v1.0.0")}, {kAddon, version("v1.0.0")}});
    }
    SUBCASE("moving up, it does not take an earlier one") {
        const std::vector<Package> packages = {
            package(kApp, "v2.0.0"),
            package(kAddon, "v1.0.0", {need(kApp, ">=v2.0.0")}),
        };
        const Holdings installed = {std::nullopt, has("v1.0.0"), has("v1.1.0", {need(kApp, ">=v1.0.0")})};

        const Planned planned = planSet(kMods, installed, packages, {&packages[0], 1});

        CHECK_FALSE(planned.ok());
        // An update waits for the other mod: there is nothing to uninstall.
        CHECK(planned.problem == "Addon v1.1.0 needs App v1.0.0 or later, and no later version of Addon works with App v2.0.0.");
    }
}

TEST_CASE("there is no way back while a mod that needs the newer version has no earlier one") {
    const std::vector<Package> packages = {package(kApp, "v1.0.0"), package(kAddon, "v1.2.0", {need(kApp, ">=v1.2.0")})};
    const Holdings installed = {std::nullopt, has("v1.2.0"), has("v1.2.0", {need(kApp, ">=v1.2.0")})};

    const Planned planned = planSet(kMods, installed, packages, {&packages[0], 1});

    CHECK_FALSE(planned.ok());
    CHECK(
        planned.problem
        == "Addon v1.2.0 needs App v1.2.0 or later, and no earlier version of Addon works with App v1.0.0. "
           "Uninstall Addon in Geode first."
    );
}

TEST_CASE("going back runs down the whole chain of mods that need each other") {
    const std::vector<Package> packages = {
        package(kBase, "v1.0.0"),
        package(kApp, "v1.0.0", {need(kBase, ">=v1.0.0")}),
        package(kAddon, "v1.0.0", {need(kApp, ">=v1.0.0")}),
    };
    const Holdings installed = {
        has("v1.1.0"), has("v1.1.0", {need(kBase, ">=v1.1.0")}), has("v1.1.0", {need(kApp, ">=v1.1.0")}),
    };

    const Planned planned = planSet(kMods, installed, packages, {&packages[0], 1});

    CHECK(changed(planned) == Versions{{kBase, version("v1.0.0")}, {kApp, version("v1.0.0")}, {kAddon, version("v1.0.0")}});
}

TEST_CASE("a mod follows a new major version of a mod it needs, to its newest version that works") {
    const std::vector<Package> packages = {
        package(kApp, "v2.0.0"),
        package(kAddon, "v1.1.0", {need(kApp, ">=v1.0.0")}),
        package(kAddon, "v2.0.0", {need(kApp, ">=v2.0.0")}),
        package(kAddon, "v2.1.0", {need(kApp, ">=v2.0.0")}),
        package(kAddon, "v3.0.0", {need(kApp, ">=v3.0.0")}),
    };
    const Holdings installed = {std::nullopt, has("v1.0.0"), has("v1.0.0", {need(kApp, ">=v1.0.0")})};

    const Planned planned = planSet(kMods, installed, packages, {&packages[0], 1});

    CHECK(changed(planned) == Versions{{kApp, version("v2.0.0")}, {kAddon, version("v2.1.0")}});
}

// The player's install may already hold a mod that Geode does not load. A set
// that has nothing to do with it neither fails nor grows because of it.
TEST_CASE("a requirement that did not hold before is not the set's to repair") {
    const std::vector<Package> packages = {package(kBase, "v1.1.0"), package(kApp, "v1.1.0"), package(kApp, "v1.3.0")};
    const Holdings installed = {has("v1.0.0"), has("v1.0.0"), has("v1.2.0", {need(kApp, ">=v1.2.0")})};

    SUBCASE("a set of another mod") {
        CHECK(changed(planSet(kMods, installed, packages, {&packages[0], 1})) == Versions{{kBase, version("v1.1.0")}});
    }
    SUBCASE("a set that moves the needed mod without meeting the requirement") {
        CHECK(changed(planSet(kMods, installed, packages, {&packages[1], 1})) == Versions{{kApp, version("v1.1.0")}});
    }
}

TEST_CASE("several packages asked for together make one set") {
    const std::vector<Package> packages = {
        package(kBase, "v1.1.0"), package(kApp, "v1.1.0", {need(kBase, ">=v1.1.0")}),
        package(kAddon, "v1.1.0", {need(kApp, ">=v1.1.0")}),
    };
    const Holdings installed = {has("v1.0.0"), has("v1.0.0"), has("v1.0.0", {need(kApp, ">=v1.0.0")})};

    const Planned planned = planSet(kMods, installed, packages, packages);

    CHECK(changed(planned) == Versions{{kBase, version("v1.1.0")}, {kApp, version("v1.1.0")}, {kAddon, version("v1.1.0")}});
    CHECK(planned.plan.asked == packages);
}

TEST_CASE("packages asked for together that do not go together are no set") {
    const std::vector<Package> packages = {package(kBase, "v1.0.0"), package(kApp, "v1.1.0", {need(kBase, ">=v1.1.0")})};
    const Holdings installed = {has("v1.1.0"), std::nullopt, std::nullopt};

    const Planned planned = planSet(kMods, installed, packages, packages);

    CHECK_FALSE(planned.ok());
    CHECK(planned.problem == "App v1.1.0 needs Base v1.1.0 or later, and Base v1.0.0 is in the same set.");
}

TEST_CASE("two versions of one mod are no set") {
    const std::vector<Package> packages = {package(kBase, "v1.0.0"), package(kBase, "v1.1.0")};
    const Holdings installed = {std::nullopt, std::nullopt, std::nullopt};

    CHECK_FALSE(planSet(kMods, installed, packages, packages).ok());
}

TEST_CASE("asking for the version that is installed changes nothing") {
    const std::vector<Package> packages = {package(kBase, "v1.0.0")};
    const Holdings installed = {has("v1.0.0"), std::nullopt, std::nullopt};

    const Planned planned = planSet(kMods, installed, packages, packages);

    CHECK(planned.ok());
    CHECK(planned.plan.changes.empty());
}

// The published requirements plan the set. The package's own are the ones
// Geode goes by, so they are checked against the set before it is installed.
TEST_CASE("a package's own requirements are checked against the set") {
    const std::vector<Package> packages = {package(kBase, "v1.1.0"), package(kApp, "v1.1.0")};
    const Holdings installed = {has("v1.0.0"), std::nullopt, std::nullopt};
    const Version app = version("v1.1.0");
    const std::vector<Need> needs = {need(kBase, ">=v1.1.0")};

    SUBCASE("met by a package of the set") {
        const Plan plan = planSet(kMods, installed, packages, packages).plan;
        CHECK_FALSE(unmetNeed(kMods, installed, plan, kApp, app, needs).has_value());
    }
    SUBCASE("not met by what is installed") {
        const Plan plan = planSet(kMods, installed, packages, {&packages[1], 1}).plan;
        CHECK(unmetNeed(kMods, installed, plan, kApp, app, needs) == "App v1.1.0 needs Base v1.1.0 or later.");
    }
    SUBCASE("not met by a mod that is not there") {
        const Plan plan = planSet(kMods, installed, packages, {&packages[1], 1}).plan;
        const std::vector<Need> onAddon = {need(kAddon, "*")};
        CHECK(unmetNeed(kMods, installed, plan, kApp, app, onAddon) == "App v1.1.0 needs Addon.");
    }
}

// --- The order to put a set in place ---

namespace {

std::vector<std::size_t> placed(const Plan& plan, const Holdings& installed) {
    std::vector<std::size_t> mods;
    for (const Change& change : placingOrder(plan, installed)) mods.push_back(change.package.mod);
    return mods;
}

using Order = std::vector<std::size_t>;

} // namespace

// Between two packages, the folder holds part of the old set and part of the
// new. Geode loads it as long as no package there needs more than it finds.
TEST_CASE("a package is put in place after a package of the set that it needs") {
    Holdings installed = {has("v1.0.0"), has("v1.0.0", {need(kBase, ">=v1.0.0")}), has("v1.0.0", {need(kApp, ">=v1.0.0")})};
    Plan plan;
    // In the order of some list of mods, which is not the order of the needs.
    plan.changes = {
        {package(kAddon, "v1.1.0", {need(kApp, ">=v1.1.0")}), version("v1.0.0")},
        {package(kApp, "v1.1.0", {need(kBase, ">=v1.1.0")}), version("v1.0.0")},
        {package(kBase, "v1.1.0"), version("v1.0.0")},
    };

    CHECK(placed(plan, installed) == Order{kBase, kApp, kAddon});

    SUBCASE("also when the needed mod is installed for the first time") {
        installed[kBase].reset();
        plan.changes[2].from.reset();
        CHECK(placed(plan, installed) == Order{kBase, kApp, kAddon});
    }
    SUBCASE("unless it works with the version that is there") {
        plan.changes[0].package.needs = {need(kApp, ">=v1.0.0")};
        CHECK(placed(plan, installed) == Order{kAddon, kBase, kApp});
    }
}

// The installed package is the one that stays next to the earlier version.
TEST_CASE("a package is put in place before a package that goes back, when the installed one needs the newer version") {
    Holdings installed = {has("v1.1.0"), has("v1.1.0", {need(kBase, ">=v1.1.0")}), has("v1.1.0", {need(kApp, ">=v1.1.0")})};
    Plan plan;
    plan.changes = {
        {package(kBase, "v1.0.0"), version("v1.1.0")},
        {package(kApp, "v1.0.0", {need(kBase, ">=v1.0.0")}), version("v1.1.0")},
        {package(kAddon, "v1.0.0", {need(kApp, ">=v1.0.0")}), version("v1.1.0")},
    };

    CHECK(placed(plan, installed) == Order{kAddon, kApp, kBase});

    SUBCASE("also when its new version needs nothing of that mod") {
        plan.changes[1].package.needs.clear();
        CHECK(placed(plan, installed) == Order{kAddon, kApp, kBase});
    }
    SUBCASE("unless the installed one works with the earlier version") {
        installed[kApp]->needs = {need(kBase, ">=v1.0.0")};
        CHECK(placed(plan, installed) == Order{kBase, kAddon, kApp});
    }
}

TEST_CASE("packages that do not need each other keep their order") {
    const Holdings installed = {has("v1.0.0"), std::nullopt, has("v1.0.0")};
    Plan plan;
    plan.changes = {
        {package(kAddon, "v1.1.0"), version("v1.0.0")},
        {package(kBase, "v1.1.0"), version("v1.0.0")},
    };

    CHECK(placed(plan, installed) == Order{kAddon, kBase});
}

TEST_CASE("needs that run in a circle still give every package a place") {
    const Holdings installed = {has("v1.0.0"), has("v1.0.0"), std::nullopt};
    Plan plan;
    plan.changes = {
        {package(kBase, "v1.1.0", {need(kApp, ">=v1.1.0")}), version("v1.0.0")},
        {package(kApp, "v1.1.0", {need(kBase, ">=v1.1.0")}), version("v1.0.0")},
    };

    CHECK(placed(plan, installed) == Order{kBase, kApp});
}
