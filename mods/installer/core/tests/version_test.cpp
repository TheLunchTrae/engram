#include "installer/version.hpp"

#include <doctest/doctest.h>

#include <string>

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
             "v1.2.3beta", "v1.2.1234567890",
         }) {
        CHECK_MESSAGE(!Version::parse(text).has_value(), text);
    }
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
