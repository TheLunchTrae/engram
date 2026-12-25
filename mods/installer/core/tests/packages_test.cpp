#include "installer/packages.hpp"

#include <doctest/doctest.h>
#include <nlohmann/json.hpp>

#include <string>
#include <vector>

using namespace installer;
using Json = nlohmann::json;

namespace {

constexpr std::size_t kEngram = 0;
constexpr std::size_t kExtras = 1;
constexpr ManagedMod kMods[] = {
    {"engram", "thelunchtrae.engram", "Engram", true},
    {"engram-extras", "thelunchtrae.engram-extras", "Engram Extras", false},
};

const std::string kHash(64, 'a');
const std::string kCommit(40, 'c');

Json asset(const std::string& name) {
    return {{"name", name}, {"state", "uploaded"}, {"size", 1000}, {"digest", "sha256:" + kHash}};
}

// A release as GitHub lists it, with the fields the installer reads.
Json release(const std::string& tag, Json assets, const std::string& notes = "- A change.\n") {
    return {{"tag_name", tag}, {"draft", false}, {"prerelease", false}, {"body", notes}, {"assets", std::move(assets)}};
}

Json engramRelease() {
    return release("engram-v1.2.3", Json::array({asset("thelunchtrae.engram.geode")}));
}

Json extrasRelease(const std::string& notes) {
    return release("engram-extras-v0.3.0", Json::array({asset("thelunchtrae.engram-extras.geode")}), notes);
}

std::vector<Package> parse(const Json& list) {
    const auto releases = parseReleases(list.dump(), kMods);
    REQUIRE(releases.has_value());
    return *releases;
}

// How many releases are read from a list holding only `item`.
std::size_t countOf(const Json& item) {
    return parse(Json::array({item})).size();
}

Need need(std::size_t mod, const char* requirement) {
    return {mod, *Requirement::parse(requirement)};
}

// One mod's entry in the beta site's list.
Json betaEntry(const std::string& id, const std::string& version) {
    return {{"id", id}, {"version", version}, {"size", 1000}, {"sha256", kHash}, {"requires", Json::object()}};
}

// The beta site's list, as the Build workflow writes it.
Json betaList() {
    Json extras = betaEntry("thelunchtrae.engram-extras", "v0.3.1-beta.57");
    extras["requires"] = {{"thelunchtrae.engram", ">=v1.2.4-beta.57"}, {"geode.node-ids", ">=v1.23.0"}};
    return {{"commit", kCommit}, {"mods", Json::array({betaEntry("thelunchtrae.engram", "v1.2.4-beta.57"), extras})}};
}

} // namespace

TEST_CASE("a published release with the mod's package is read") {
    const auto releases = parse(Json::array({engramRelease()}));

    REQUIRE(releases.size() == 1);
    CHECK(releases[0].mod == kEngram);
    CHECK(releases[0].version == *Version::parse("v1.2.3"));
    CHECK(releases[0].source == Package::Source::Release);
    CHECK(releases[0].location == "engram-v1.2.3");
    CHECK(releases[0].sha256 == kHash);
    CHECK(releases[0].size == 1000);
    CHECK(releases[0].needs.empty());
}

TEST_CASE("the tag says which mod a release belongs to") {
    const Json both = Json::array({asset("thelunchtrae.engram.geode"), asset("thelunchtrae.engram-extras.geode")});

    SUBCASE("the slug and a version") {
        const auto releases = parse(Json::array({release("engram-extras-v0.3.0", both), release("engram-v0.2.0", both)}));
        REQUIRE(releases.size() == 2);
        CHECK(releases[0].mod == kExtras);
        CHECK(releases[1].mod == kEngram);
    }
    SUBCASE("anything else is no mod's release") {
        for (const char* tag : {"v1.2.3", "engram-1.2.3", "engramv1.2.3", "engram_v1.2.3", "engram-v1.2", "other-v1.2.3",
                                "Engram-v1.2.3", "engram-v1.2.3/../../x", "engram-v1.2.3 ", "../engram-v1.2.3"}) {
            CHECK_MESSAGE(countOf(release(tag, both)) == 0, tag);
        }
    }
}

// Betas come from the beta site, so a release is a version without a suffix.
TEST_CASE("a release whose version has a suffix is left out") {
    const Json assets = Json::array({asset("thelunchtrae.engram.geode")});

    CHECK(countOf(release("engram-v1.2.3", assets)) == 1);
    CHECK(countOf(release("engram-v1.2.3-beta.1", assets)) == 0);
    CHECK(countOf(release("engram-v1.2.3-prerelease", assets)) == 0);
}

TEST_CASE("a release is left out unless it is published and holds the mod's package") {
    REQUIRE(countOf(engramRelease()) == 1);

    SUBCASE("a draft") {
        Json item = engramRelease();
        item["draft"] = true;
        CHECK(countOf(item) == 0);
    }
    SUBCASE("a release that does not say whether it is a draft") {
        Json item = engramRelease();
        item.erase("draft");
        CHECK(countOf(item) == 0);
        item["draft"] = "false";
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
        for (const Json& size : {Json("1000"), Json(-1000), Json(1000.5)}) {
            package["size"] = size;
            CHECK_MESSAGE(countOf(item) == 0, size.dump());
        }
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

// The release workflow writes the requirements of a package's mod.json under
// this heading, one list item each.
TEST_CASE("a release's requirements are the items under the Requires heading of its text") {
    const auto needsOf = [](const std::string& notes) {
        const auto releases = parse(Json::array({extrasRelease(notes)}));
        REQUIRE(releases.size() == 1);
        return releases[0].needs;
    };
    using Needs = std::vector<Need>;

    CHECK(needsOf("- A change.\n\n## Requires\n\n- thelunchtrae.engram >=v1.2.0\n") == Needs{need(kEngram, ">=v1.2.0")});

    SUBCASE("line ends as Windows writes them") {
        CHECK(needsOf("- A change.\r\n\r\n## Requires\r\n\r\n- thelunchtrae.engram >=v1.2.0\r\n") == Needs{need(kEngram, ">=v1.2.0")});
    }
    SUBCASE("a mod that is not the installer's is Geode's to find") {
        CHECK(needsOf("## Requires\n\n- geode.node-ids >=v1.23.0\n- thelunchtrae.engram *\n") == Needs{need(kEngram, "*")});
    }
    SUBCASE("a line about the release's own mod is not a requirement") {
        CHECK(
            needsOf("## Requires\n\n- thelunchtrae.engram-extras >=v9.0.0\n- thelunchtrae.engram >=v1.2.0\n")
            == Needs{need(kEngram, ">=v1.2.0")}
        );
    }
    SUBCASE("no heading: nothing is needed") {
        CHECK(needsOf("- A change.\n- thelunchtrae.engram >=v1.2.0\n").empty());
        CHECK(needsOf("").empty());
    }
    SUBCASE("only the items right under the heading count") {
        CHECK(needsOf("- thelunchtrae.engram >=v9.0.0\n\n## Requires\n\nNothing.\n\n- thelunchtrae.engram >=v8.0.0\n").empty());
    }
    SUBCASE("text that is not there at all") {
        Json item = extrasRelease("");
        item["body"] = nullptr;
        const auto releases = parse(Json::array({item}));
        REQUIRE(releases.size() == 1);
        CHECK(releases[0].needs.empty());
    }
}

TEST_CASE("a release is left out when a requirement on one of the mods cannot be read") {
    REQUIRE(countOf(extrasRelease("## Requires\n\n- thelunchtrae.engram >=v1.2.0\n")) == 1);

    for (const char* notes : {
             "## Requires\n\n- thelunchtrae.engram\n",
             "## Requires\n\n- thelunchtrae.engram >v1.2.0\n",
             "## Requires\n\n- thelunchtrae.engram 1.2.0\n",
             "## Requires\n\n- thelunchtrae.engram >=v1.2.0 or so\n",
             "## Requires\n\n- thelunchtrae.engram >=v1.2.0\n- thelunchtrae.engram >=v1.3.0\n",
         }) {
        CHECK_MESSAGE(countOf(extrasRelease(notes)) == 0, notes);
    }
}

TEST_CASE("the beta site's list gives one package for each mod, all from one commit") {
    const auto betas = parseBetas(betaList().dump(), kMods);

    REQUIRE(betas.has_value());
    REQUIRE(betas->size() == 2);
    const Package& engram = (*betas)[0];
    CHECK(engram.mod == kEngram);
    CHECK(engram.version == *Version::parse("v1.2.4-beta.57"));
    CHECK(engram.source == Package::Source::Beta);
    CHECK(engram.location == kCommit);
    CHECK(engram.sha256 == kHash);
    CHECK(engram.size == 1000);
    CHECK(engram.needs.empty());

    const Package& extras = (*betas)[1];
    CHECK(extras.mod == kExtras);
    CHECK(extras.location == kCommit);
    // A requirement on a mod that is not the installer's is Geode's to find.
    CHECK(extras.needs == std::vector<Need>{need(kEngram, ">=v1.2.4-beta.57")});
}

TEST_CASE("a beta's requirement on its own mod is not one") {
    Json list = betaList();
    list["mods"][1]["requires"]["thelunchtrae.engram-extras"] = ">=v9.0.0";

    const auto betas = parseBetas(list.dump(), kMods);

    REQUIRE(betas.has_value());
    CHECK((*betas)[1].needs == std::vector<Need>{need(kEngram, ">=v1.2.4-beta.57")});
}

TEST_CASE("a mod the installer does not know is left out of the beta set") {
    Json list = betaList();
    list["mods"].push_back(betaEntry("thelunchtrae.engram-new", "v0.1.0-beta.57"));

    const auto betas = parseBetas(list.dump(), kMods);

    REQUIRE(betas.has_value());
    CHECK(betas->size() == 2);
}

// A beta set is one build. A list that is wrong about one mod is not a set
// to take the others from.
TEST_CASE("a beta list that cannot be used for one mod is not used at all") {
    REQUIRE(parseBetas(betaList().dump(), kMods).has_value());

    const auto refused = [](const Json& list) { return !parseBetas(list.dump(), kMods).has_value(); };
    Json list = betaList();
    Json& engram = list["mods"][0];

    SUBCASE("no commit") {
        list.erase("commit");
        CHECK(refused(list));
    }
    SUBCASE("a commit that is not one") {
        for (const char* commit : {"", "main", "../../releases", "cccccccccccccccccccccccccccccccccccccccc/x"}) {
            list["commit"] = commit;
            CHECK_MESSAGE(refused(list), commit);
        }
        list["commit"] = kCommit.substr(1);
        CHECK(refused(list));
    }
    SUBCASE("no list of mods") {
        list["mods"] = Json::object();
        CHECK(refused(list));
    }
    SUBCASE("an entry that is not one") {
        list["mods"].push_back("thelunchtrae.engram");
        CHECK(refused(list));
    }
    SUBCASE("an entry without an ID") {
        engram.erase("id");
        CHECK(refused(list));
    }
    SUBCASE("a version that is not one") {
        engram["version"] = "1.2.4";
        CHECK(refused(list));
    }
    SUBCASE("a version without a suffix, which is a release's") {
        engram["version"] = "v1.2.4";
        CHECK(refused(list));
    }
    SUBCASE("a size that is not a count, or too large") {
        for (const Json& size : {Json(0), Json("1000"), Json(kMaxPackageBytes + 1)}) {
            engram["size"] = size;
            CHECK_MESSAGE(refused(list), size.dump());
        }
    }
    SUBCASE("no checksum, or one that is not a SHA-256") {
        engram.erase("sha256");
        CHECK(refused(list));
        engram["sha256"] = kHash.substr(1);
        CHECK(refused(list));
        engram["sha256"] = "sha256:" + kHash;
        CHECK(refused(list));
    }
    SUBCASE("a requirement on one of the mods that cannot be read") {
        list["mods"][1]["requires"]["thelunchtrae.engram"] = ">v1.2.4";
        CHECK(refused(list));
        list["mods"][1]["requires"]["thelunchtrae.engram"] = 1;
        CHECK(refused(list));
        list["mods"][1]["requires"] = Json::array();
        CHECK(refused(list));
    }
    SUBCASE("no requirements at all, not even an empty object") {
        engram.erase("requires");
        CHECK(refused(list));
    }
    SUBCASE("a mod listed twice") {
        list["mods"].push_back(engram);
        CHECK(refused(list));
    }
}

TEST_CASE("an answer that is not a beta list is not one") {
    for (const char* answer : {"", "not json", "null", "[]", "<!DOCTYPE html><html></html>", R"({"commit":)"}) {
        CHECK_MESSAGE(!parseBetas(answer, kMods).has_value(), answer);
    }
}

TEST_CASE("a beta's checksum in capitals is read in lowercase") {
    Json list = betaList();
    list["mods"][0]["sha256"] = std::string(64, 'A');

    const auto betas = parseBetas(list.dump(), kMods);

    REQUIRE(betas.has_value());
    CHECK((*betas)[0].sha256 == kHash);
}

TEST_CASE("the lists are read from GitHub and from the beta site") {
    CHECK(releaseListUrl() == "https://api.github.com/repos/TheLunchTrae/engram/releases?per_page=100");
    CHECK(betaListUrl() == std::string(kBetaSite) + "/beta.json");
}

TEST_CASE("the beta site is asked over HTTPS") {
    CHECK(kBetaSite.starts_with("https://"));
    CHECK_FALSE(kBetaSite.ends_with("/"));
}

TEST_CASE("a release's package is downloaded from its release in the repository") {
    const auto releases = parse(Json::array({engramRelease()}));
    REQUIRE(releases.size() == 1);

    CHECK(
        packageUrl(releases[0], kMods[kEngram])
        == "https://github.com/TheLunchTrae/engram/releases/download/engram-v1.2.3/thelunchtrae.engram.geode"
    );
}

// Each build has a path of its own, so the packages of two builds cannot be
// mixed: a list read before the site was replaced leads to files that are
// gone.
TEST_CASE("a beta's package is downloaded from the path of the commit it was built from") {
    const auto betas = parseBetas(betaList().dump(), kMods);
    REQUIRE(betas.has_value());

    CHECK(
        packageUrl((*betas)[1], kMods[kExtras])
        == std::string(kBetaSite) + "/beta/" + kCommit + "/thelunchtrae.engram-extras.geode"
    );
}

// A beta's checksum comes from the site that also holds the package, so the
// repository's own record of the build is asked of GitHub. A release's
// checksum is GitHub's already.
TEST_CASE("the build record of a beta is asked of GitHub by the package's SHA-256, and a release has none to ask") {
    const auto betas = parseBetas(betaList().dump(), kMods);
    REQUIRE(betas.has_value());
    const Package release = parse(Json::array({engramRelease()})).at(0);

    CHECK(buildRecordUrl((*betas)[0]) == "https://api.github.com/repos/TheLunchTrae/engram/attestations/sha256:" + kHash);
    CHECK_FALSE(buildRecordUrl(release).has_value());
}

TEST_CASE("GitHub's answer is a build record only when it lists an attestation") {
    // An attestation as GitHub lists it.
    const Json attestation = {{"repository_id", 1}, {"bundle_url", "https://example.com/bundle"}, {"initiator", "user"}};
    const auto answer = [](Json attestations) { return Json{{"attestations", std::move(attestations)}}.dump(); };

    CHECK_FALSE(buildRecordProblem(answer(Json::array({attestation}))).has_value());
    CHECK(buildRecordProblem(answer(Json::array())) == "GitHub has no record of this build.");
}

TEST_CASE("an answer that is not a list of attestations is not a build record") {
    const std::string unreadable = "GitHub's answer could not be read.";

    // What GitHub sends when it refuses a request.
    CHECK(buildRecordProblem(R"({"message": "Not Found", "status": "404"})") == unreadable);
    CHECK(buildRecordProblem(R"({"attestations": {"bundle_url": ""}})") == unreadable);
    CHECK(buildRecordProblem(R"({"attestations": [null]})") == unreadable);
    CHECK(buildRecordProblem(R"([{"bundle_url": ""}])") == unreadable);
    CHECK(buildRecordProblem("") == unreadable);
}

TEST_CASE("a download is the package only with its size and its SHA-256") {
    const Package release = parse(Json::array({engramRelease()})).at(0);

    CHECK_FALSE(downloadProblem(release, 1000, kHash).has_value());
    CHECK(downloadProblem(release, 999, kHash).has_value());
    CHECK(downloadProblem(release, 1001, kHash).has_value());
    CHECK(downloadProblem(release, 1000, std::string(64, 'b')).has_value());
    CHECK(downloadProblem(release, 1000, "").has_value());
}

TEST_CASE("a package is the one asked for only when it holds that mod at that version") {
    const Package release = parse(Json::array({engramRelease()})).at(0);

    CHECK_FALSE(packageProblem(release, kMods[kEngram], "thelunchtrae.engram", "v1.2.3").has_value());
    CHECK(packageProblem(release, kMods[kEngram], "thelunchtrae.engram-extras", "v1.2.3").has_value());
    CHECK(packageProblem(release, kMods[kEngram], "thelunchtrae.engram", "v1.2.4").has_value());
    CHECK(packageProblem(release, kMods[kEngram], "thelunchtrae.engram", "v1.2.3-beta.1").has_value());
    CHECK(packageProblem(release, kMods[kEngram], "thelunchtrae.engram", "not a version").has_value());
}
