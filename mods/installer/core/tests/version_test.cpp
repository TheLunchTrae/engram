#include "installer/version.hpp"

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace installer;

namespace {

Version version(const char* text) {
    const auto parsed = Version::parse(text);
    REQUIRE_MESSAGE(parsed.has_value(), text);
    return *parsed;
}

} // namespace

TEST_CASE("a version reads back as it was written") {
    for (const char* text : {"v0.1.0", "v12.34.56", "v1.2.3-alpha", "v1.2.3-beta.2", "v1.2.3-prerelease.10"}) {
        CHECK(version(text).toString() == text);
    }
}

TEST_CASE("pr is the short form of prerelease") {
    CHECK(version("v1.0.0-pr.3") == version("v1.0.0-prerelease.3"));
}

TEST_CASE("only a whole version in Geode's form is a version") {
    for (const char* text : {
             "", "v", "1.2.3", "v1.2", "v1.2.3.4", "v1.2.x", "v1..3", "v1.2.3-", "v1.2.3-rc.1", "v1.2.3-Beta",
             "v1.2.3-beta.", "v1.2.3-beta.x", "v1.2.3-beta.1.2", "v1.2.3 ", " v1.2.3", "v1.2.3\n", "v-1.2.3",
             "v1.2.3beta", "v1.2.3-beta2", "v1.2.1234567890",
         }) {
        CHECK_MESSAGE(!Version::parse(text).has_value(), text);
    }
}

TEST_CASE("a list of versions reads back, without what is no version") {
    const std::vector<Version> versions{version("v0.3.0"), version("v0.3.1-beta.2")};
    CHECK(versionList(versions) == "v0.3.0 v0.3.1-beta.2");
    CHECK(parseVersionList(versionList(versions)) == versions);
    CHECK(parseVersionList("").empty());
    CHECK(parseVersionList(" v0.3.0  x v0.3.1-beta.2 ") == versions);
}

TEST_CASE("versions are ordered by their numbers first") {
    CHECK(version("v0.9.9") < version("v1.0.0"));
    CHECK(version("v1.2.9") < version("v1.3.0"));
    CHECK(version("v1.2.3") < version("v1.2.4"));
    CHECK(version("v1.2.10") > version("v1.2.9"));
    CHECK(version("v1.2.4-alpha") > version("v1.2.3"));
}

TEST_CASE("a version with a suffix comes before the same numbers without one") {
    const char* ascending[] = {
        "v1.0.0-alpha", "v1.0.0-alpha.1", "v1.0.0-alpha.2", "v1.0.0-beta", "v1.0.0-beta.1",
        "v1.0.0-prerelease", "v1.0.0-prerelease.1", "v1.0.0",
    };
    for (std::size_t i = 0; i + 1 < std::size(ascending); ++i) {
        CHECK_MESSAGE(version(ascending[i]) < version(ascending[i + 1]), ascending[i]);
    }
}

// The Build workflow stamps a build of main as <next version>-beta.<number>,
// with a number that goes up with every commit, and a test build of a branch
// as an alpha, whose number can be higher than main's.
TEST_CASE("a beta comes after the release before it and every earlier beta, and before the release it leads to") {
    const char* ascending[] = {
        "v0.2.0", "v0.2.1-alpha.70", "v0.2.1-beta.56", "v0.2.1-beta.57", "v0.2.1", "v0.3.0-beta.58", "v0.3.0-beta.70", "v0.3.0",
    };
    for (std::size_t i = 0; i + 1 < std::size(ascending); ++i) {
        CHECK_MESSAGE(version(ascending[i]) < version(ascending[i + 1]), ascending[i]);
    }
}

TEST_CASE("a requirement reads back as Geode writes it") {
    for (const char* text : {">=v1.2.3", ">=v0.2.1-beta.57", "*"}) {
        const auto requirement = Requirement::parse(text);
        REQUIRE_MESSAGE(requirement.has_value(), text);
        CHECK(requirement->toString() == text);
    }
    // A bare version means that version or a later one.
    CHECK(Requirement::parse("v1.2.3") == Requirement::parse(">=v1.2.3"));
}

// Geode refuses a dependency with any other comparison.
TEST_CASE("only a version or later, or any version, is a requirement") {
    for (const char* text : {"", ">=", ">v1.2.3", "=v1.2.3", "<=v1.2.3", "<v1.2.3", ">= v1.2.3", ">=1.2.3", "**", "v1.2"}) {
        CHECK_MESSAGE(!Requirement::parse(text).has_value(), text);
    }
}

// Geode's rule: ComparableVersionInfo::compareWithReason.
TEST_CASE("a requirement is met by a version that is not older and has the same major number") {
    const auto metBy = [](const char* requirement, const char* text) {
        const auto parsed = Requirement::parse(requirement);
        REQUIRE_MESSAGE(parsed.has_value(), requirement);
        return parsed->metBy(version(text));
    };

    CHECK(metBy(">=v0.2.0", "v0.2.0"));
    CHECK(metBy(">=v0.2.0", "v0.3.1"));
    CHECK_FALSE(metBy(">=v0.2.0", "v0.1.9"));
    CHECK_FALSE(metBy(">=v0.2.0", "v1.0.0"));
    CHECK(metBy("*", "v9.9.9-alpha"));

    SUBCASE("a beta counts by its place in the order") {
        // A beta of the next version is past the release.
        CHECK(metBy(">=v0.2.0", "v0.2.1-beta.57"));
        // A beta of the version itself comes before it.
        CHECK_FALSE(metBy(">=v0.2.0", "v0.2.0-beta.57"));
    }
    SUBCASE("a requirement on a beta") {
        CHECK(metBy(">=v0.2.1-beta.57", "v0.2.1-beta.57"));
        CHECK(metBy(">=v0.2.1-beta.57", "v0.2.1-beta.58"));
        CHECK(metBy(">=v0.2.1-beta.57", "v0.2.1"));
        CHECK_FALSE(metBy(">=v0.2.1-beta.57", "v0.2.1-beta.56"));
        // The release before the beta: going back to it takes a mod that
        // needs the beta back as well.
        CHECK_FALSE(metBy(">=v0.2.1-beta.57", "v0.2.0"));
    }
}
