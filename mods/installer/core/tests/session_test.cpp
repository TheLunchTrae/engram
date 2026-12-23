#include "installer/session.hpp"

#include <doctest/doctest.h>

#include <string>
#include <utility>
#include <vector>

using namespace installer;

namespace {

constexpr std::size_t kMain = 0;
constexpr std::size_t kExtra = 1;
constexpr ManagedMod kMods[] = {
    {"main", "dev.main", "Main", true},
    {"extra", "dev.extra", "Extra", false},
};

Version version(const char* text) {
    const auto parsed = Version::parse(text);
    REQUIRE_MESSAGE(parsed.has_value(), text);
    return *parsed;
}

Release release(std::size_t mod, const char* versionText) {
    Release made;
    made.mod = mod;
    made.version = version(versionText);
    made.tag = std::string(kMods[mod].slug) + "-" + versionText;
    made.sha256 = std::string(64, 'a');
    made.size = 1000;
    return made;
}

void check(Session& session, std::vector<Release> releases) {
    REQUIRE(session.beginCheck());
    session.finishCheck(std::move(releases));
}

std::optional<Version> offered(const Session& session, std::size_t mod) {
    const auto& offer = session.entries()[mod].offer;
    return offer ? std::optional(offer->version) : std::nullopt;
}

using Mods = std::vector<std::size_t>;

} // namespace

TEST_CASE("a missing mod is brought up at startup only when it is installed by default") {
    Session session(kMods);
    check(session, {release(kMain, "v1.0.0"), release(kExtra, "v1.0.0")});

    CHECK(session.startupOffers() == Mods{kMain});
    // The other one is still there for the player to ask for.
    CHECK(offered(session, kExtra) == version("v1.0.0"));
}

TEST_CASE("an installed mod is brought up at startup when it has an update, whatever its default") {
    Session session(kMods);
    session.setInstalled(kMain, version("v1.0.0"));
    session.setInstalled(kExtra, version("v1.0.0"));
    check(session, {release(kMain, "v1.0.0"), release(kExtra, "v1.1.0")});

    CHECK(session.startupOffers() == Mods{kExtra});
}

TEST_CASE("the offer is the newest release that is newer than what is installed") {
    Session session(kMods);
    const std::vector<Release> releases = {release(kMain, "v1.0.0"), release(kMain, "v1.2.0"), release(kMain, "v1.1.0")};

    SUBCASE("nothing installed") {
        check(session, releases);
        CHECK(offered(session, kMain) == version("v1.2.0"));
    }
    SUBCASE("an older version installed") {
        session.setInstalled(kMain, version("v1.1.0"));
        check(session, releases);
        CHECK(offered(session, kMain) == version("v1.2.0"));
    }
    SUBCASE("the newest installed") {
        session.setInstalled(kMain, version("v1.2.0"));
        check(session, releases);
        CHECK_FALSE(offered(session, kMain));
    }
    SUBCASE("something newer than any release installed") {
        session.setInstalled(kMain, version("v2.0.0"));
        check(session, releases);
        CHECK_FALSE(offered(session, kMain));
    }
}

TEST_CASE("another mod's releases are not this mod's offer") {
    Session session(kMods);
    check(session, {release(kExtra, "v3.0.0")});

    CHECK_FALSE(offered(session, kMain));
}

TEST_CASE("prereleases are offered only when allowed") {
    Session session(kMods);
    const std::vector<Release> releases = {release(kMain, "v1.0.0"), release(kMain, "v1.1.0-beta.1")};

    SUBCASE("not allowed") {
        check(session, releases);
        CHECK(offered(session, kMain) == version("v1.0.0"));
    }
    SUBCASE("allowed") {
        session.setAllowPrereleases(true);
        check(session, releases);
        CHECK(offered(session, kMain) == version("v1.1.0-beta.1"));
    }
}

TEST_CASE("the final release replaces a prerelease of the same numbers") {
    Session session(kMods);
    session.setInstalled(kMain, version("v1.1.0-beta.1"));
    check(session, {release(kMain, "v1.1.0")});

    CHECK(offered(session, kMain) == version("v1.1.0"));
}

TEST_CASE("a declined version is not brought up again, and a newer one is") {
    Session session(kMods);
    session.setDeclined(kMain, version("v1.0.0"));

    check(session, {release(kMain, "v1.0.0")});
    CHECK(session.startupOffers().empty());
    // It can still be asked for.
    CHECK(offered(session, kMain) == version("v1.0.0"));

    check(session, {release(kMain, "v1.0.0"), release(kMain, "v1.0.1")});
    CHECK(session.startupOffers() == Mods{kMain});
}

TEST_CASE("declining the startup offers says what to remember and stops bringing them up") {
    Session session(kMods);
    session.setInstalled(kExtra, version("v1.0.0"));
    check(session, {release(kMain, "v1.0.0"), release(kExtra, "v1.1.0")});

    const auto declined = session.declineStartupOffers();

    REQUIRE(declined.size() == 2);
    CHECK(declined[0] == std::pair(kMain, version("v1.0.0")));
    CHECK(declined[1] == std::pair(kExtra, version("v1.1.0")));
    CHECK(session.startupOffers().empty());
}

TEST_CASE("downloads run one at a time, in the order they were asked for") {
    Session session(kMods);
    check(session, {release(kMain, "v1.0.0"), release(kExtra, "v1.0.0")});

    REQUIRE(session.request(kExtra));
    REQUIRE(session.request(kMain));
    CHECK(session.entries()[kMain].activity == Session::Activity::Queued);

    CHECK(session.startNext() == kExtra);
    CHECK(session.downloading() == kExtra);
    CHECK(session.entries()[kExtra].activity == Session::Activity::Downloading);
    CHECK_FALSE(session.startNext());

    session.finishDownload(std::nullopt);
    CHECK(session.busy());
    CHECK(session.startNext() == kMain);

    session.finishDownload(std::nullopt);
    CHECK_FALSE(session.busy());
    CHECK_FALSE(session.startNext());
}

TEST_CASE("an installed package counts as installed and waits for a restart") {
    Session session(kMods);
    check(session, {release(kMain, "v1.0.0")});
    REQUIRE(session.request(kMain));
    REQUIRE(session.startNext() == kMain);
    CHECK_FALSE(session.restartPending());

    session.finishDownload(std::nullopt);

    const auto& entry = session.entries()[kMain];
    CHECK(entry.installed == version("v1.0.0"));
    CHECK(entry.restartPending);
    CHECK(entry.activity == Session::Activity::None);
    CHECK_FALSE(entry.offer);
    CHECK(session.restartPending());
    CHECK(session.startupOffers().empty());
}

TEST_CASE("a failed download keeps its offer and can be asked for again") {
    Session session(kMods);
    check(session, {release(kMain, "v1.0.0")});
    REQUIRE(session.request(kMain));
    REQUIRE(session.startNext() == kMain);

    session.finishDownload("No connection");

    const auto& entry = session.entries()[kMain];
    CHECK(entry.activity == Session::Activity::Failed);
    CHECK(entry.error == "No connection");
    CHECK_FALSE(entry.installed);
    CHECK_FALSE(entry.restartPending);
    CHECK_FALSE(session.busy());

    CHECK(session.request(kMain));
    CHECK(entry.activity == Session::Activity::Queued);
    CHECK(entry.error.empty());
}

TEST_CASE("a failed download does not hold up the one after it") {
    Session session(kMods);
    check(session, {release(kMain, "v1.0.0"), release(kExtra, "v1.0.0")});
    REQUIRE(session.request(kMain));
    REQUIRE(session.request(kExtra));
    REQUIRE(session.startNext() == kMain);

    session.finishDownload("No connection");

    CHECK(session.startNext() == kExtra);
}

TEST_CASE("only a mod with an offer that is not already on its way can be asked for") {
    Session session(kMods);
    session.setInstalled(kExtra, version("v1.0.0"));
    check(session, {release(kMain, "v1.0.0"), release(kExtra, "v1.0.0")});

    CHECK_FALSE(session.request(kExtra));
    CHECK_FALSE(session.request(std::size(kMods)));

    CHECK(session.request(kMain));
    CHECK_FALSE(session.request(kMain));
    REQUIRE(session.startNext() == kMain);
    CHECK_FALSE(session.request(kMain));
}

TEST_CASE("checks and downloads do not overlap") {
    Session session(kMods);
    check(session, {release(kMain, "v1.0.0")});

    SUBCASE("no download is asked for during a check") {
        REQUIRE(session.beginCheck());
        CHECK_FALSE(session.beginCheck());
        CHECK_FALSE(session.request(kMain));
        session.finishCheck(std::vector<Release>{release(kMain, "v1.0.0")});
        CHECK(session.request(kMain));
    }
    SUBCASE("no check starts while a download is queued or running") {
        REQUIRE(session.request(kMain));
        CHECK_FALSE(session.beginCheck());
        REQUIRE(session.startNext() == kMain);
        CHECK_FALSE(session.beginCheck());
        session.finishDownload(std::nullopt);
        CHECK(session.beginCheck());
    }
}

TEST_CASE("a failed check keeps what the check before it found") {
    Session session(kMods);

    SUBCASE("the first check") {
        REQUIRE(session.beginCheck());
        session.finishCheck(std::nullopt);
        CHECK(session.check() == Session::Check::Failed);
        CHECK_FALSE(offered(session, kMain));
        CHECK(session.startupOffers().empty());
    }
    SUBCASE("a later check") {
        check(session, {release(kMain, "v1.0.0")});
        REQUIRE(session.beginCheck());
        session.finishCheck(std::nullopt);
        CHECK(session.check() == Session::Check::Failed);
        CHECK(offered(session, kMain) == version("v1.0.0"));
        // And the next one can run.
        CHECK(session.beginCheck());
    }
}

TEST_CASE("a failure is forgotten once a check offers a different release") {
    Session session(kMods);
    check(session, {release(kMain, "v1.0.0")});
    REQUIRE(session.request(kMain));
    REQUIRE(session.startNext() == kMain);
    session.finishDownload("Hash mismatch");

    SUBCASE("the same release is still failed") {
        check(session, {release(kMain, "v1.0.0")});
        CHECK(session.entries()[kMain].activity == Session::Activity::Failed);
        CHECK(session.entries()[kMain].error == "Hash mismatch");
    }
    SUBCASE("a newer release starts clean") {
        check(session, {release(kMain, "v1.0.0"), release(kMain, "v1.0.1")});
        CHECK(session.entries()[kMain].activity == Session::Activity::None);
        CHECK(session.entries()[kMain].error.empty());
        CHECK(offered(session, kMain) == version("v1.0.1"));
    }
}

// The list on screen is drawn again only when the revision has changed.
TEST_CASE("every change a view shows moves the revision") {
    Session session(kMods);
    unsigned last = session.revision();
    const auto moved = [&] {
        const bool changed = session.revision() != last;
        last = session.revision();
        return changed;
    };

    REQUIRE(session.beginCheck());
    CHECK(moved());
    session.finishCheck(std::vector<Release>{release(kMain, "v1.0.0"), release(kExtra, "v1.0.0")});
    CHECK(moved());
    REQUIRE(session.request(kMain));
    CHECK(moved());
    REQUIRE(session.startNext() == kMain);
    CHECK(moved());
    session.finishDownload("No connection");
    CHECK(moved());
    session.declineStartupOffers();
    CHECK(moved());
}
