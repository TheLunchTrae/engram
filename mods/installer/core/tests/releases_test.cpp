#include "installer/releases.hpp"

#include <doctest/doctest.h>
#include <nlohmann/json.hpp>

#include <string>
#include <vector>

using namespace installer;
using Json = nlohmann::json;

namespace {

constexpr ManagedMod kMods[] = {
    {"engram", "thelunchtrae.engram", "Engram", true},
    {"engram-extras", "thelunchtrae.engram-extras", "Engram Extras", false},
};

const std::string kHash(64, 'a');

Json asset(const std::string& name) {
    return {{"name", name}, {"state", "uploaded"}, {"size", 1000}, {"digest", "sha256:" + kHash}};
}

// A release as GitHub lists it, with the fields the installer reads.
Json release(const std::string& tag, Json assets) {
    return {{"tag_name", tag}, {"draft", false}, {"prerelease", false}, {"assets", std::move(assets)}};
}

Json engramRelease() {
    return release("engram-v1.2.3", Json::array({asset("thelunchtrae.engram.geode")}));
}

std::vector<Release> parse(const Json& list) {
    const auto releases = parseReleases(list.dump(), kMods);
    REQUIRE(releases.has_value());
    return *releases;
}

// How many releases are read from a list holding only `item`.
std::size_t countOf(const Json& item) {
    return parse(Json::array({item})).size();
}

} // namespace

TEST_CASE("a published release with the mod's package is read") {
    const auto releases = parse(Json::array({engramRelease()}));

    REQUIRE(releases.size() == 1);
    CHECK(releases[0].mod == 0);
    CHECK(releases[0].version == *Version::parse("v1.2.3"));
    CHECK(releases[0].tag == "engram-v1.2.3");
    CHECK(releases[0].sha256 == kHash);
    CHECK(releases[0].size == 1000);
}

TEST_CASE("the tag says which mod a release belongs to") {
    const Json both = Json::array({asset("thelunchtrae.engram.geode"), asset("thelunchtrae.engram-extras.geode")});

    SUBCASE("the slug and a version") {
        const auto releases = parse(Json::array({release("engram-extras-v0.3.0", both), release("engram-v0.2.0", both)}));
        REQUIRE(releases.size() == 2);
        CHECK(releases[0].mod == 1);
        CHECK(releases[1].mod == 0);
    }
    SUBCASE("anything else is no mod's release") {
        for (const char* tag : {"v1.2.3", "engram-1.2.3", "engramv1.2.3", "engram-v1.2", "other-v1.2.3", "Engram-v1.2.3"}) {
            CHECK_MESSAGE(countOf(release(tag, both)) == 0, tag);
        }
    }
}

TEST_CASE("a release is left out unless it is published and holds the mod's package") {
    REQUIRE(countOf(engramRelease()) == 1);

    SUBCASE("a draft") {
        Json item = engramRelease();
        item["draft"] = true;
        CHECK(countOf(item) == 0);
    }
    SUBCASE("no package") {
        Json item = engramRelease();
        item["assets"] = Json::array();
        CHECK(countOf(item) == 0);
    }
    SUBCASE("another mod's package only") {
        Json item = engramRelease();
        item["assets"][0]["name"] = "thelunchtrae.engram-extras.geode";
        CHECK(countOf(item) == 0);
    }
    SUBCASE("a package still uploading") {
        Json item = engramRelease();
        item["assets"][0]["state"] = "open";
        CHECK(countOf(item) == 0);
    }
}

TEST_CASE("a release is left out unless its package can be checked") {
    Json item = engramRelease();
    Json& package = item["assets"][0];

    SUBCASE("no digest") {
        package.erase("digest");
        CHECK(countOf(item) == 0);
    }
    SUBCASE("an empty digest") {
        package["digest"] = nullptr;
        CHECK(countOf(item) == 0);
    }
    SUBCASE("another kind of digest") {
        package["digest"] = "sha512:" + kHash;
        CHECK(countOf(item) == 0);
    }
    SUBCASE("a digest of the wrong length") {
        package["digest"] = "sha256:" + kHash.substr(1);
        CHECK(countOf(item) == 0);
    }
    SUBCASE("a digest that is not hex") {
        package["digest"] = "sha256:" + kHash.substr(1) + "g";
        CHECK(countOf(item) == 0);
    }
    SUBCASE("no size") {
        package["size"] = 0;
        CHECK(countOf(item) == 0);
    }
    SUBCASE("a size that is not a count") {
        package["size"] = "1000";
        CHECK(countOf(item) == 0);
    }
}

TEST_CASE("a package may be as large as the limit and no larger") {
    Json item = engramRelease();

    item["assets"][0]["size"] = kMaxPackageBytes;
    CHECK(countOf(item) == 1);

    item["assets"][0]["size"] = kMaxPackageBytes + 1;
    CHECK(countOf(item) == 0);
}

TEST_CASE("a digest in capitals is read in lowercase") {
    Json item = engramRelease();
    item["assets"][0]["digest"] = "sha256:" + std::string(64, 'A');

    const auto releases = parse(Json::array({item}));

    REQUIRE(releases.size() == 1);
    CHECK(releases[0].sha256 == kHash);
}

TEST_CASE("one unreadable item does not hide the releases around it") {
    const Json list = Json::array({1, "text", nullptr, Json::object(), engramRelease()});

    CHECK(parse(list).size() == 1);
}

TEST_CASE("an answer that is not a list is not a list of releases") {
    CHECK(parseReleases("[]", kMods).has_value());

    for (const char* answer : {"", "not json", "null", R"({"message":"API rate limit exceeded"})", "[1,"}) {
        CHECK_MESSAGE(!parseReleases(answer, kMods).has_value(), answer);
    }
}

TEST_CASE("the package is downloaded from its release in the repository") {
    const auto releases = parse(Json::array({engramRelease()}));
    REQUIRE(releases.size() == 1);

    CHECK(
        packageUrl(releases[0], kMods[0])
        == "https://github.com/TheLunchTrae/engram/releases/download/engram-v1.2.3/thelunchtrae.engram.geode"
    );
    CHECK(releaseListUrl() == "https://api.github.com/repos/TheLunchTrae/engram/releases?per_page=100");
}
