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
    session.setInstalled(kMain, Installed{version("v1.0.0")});
    session.setInstalled(kExtra, Installed{version("v1.0.0")});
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
        session.setInstalled(kMain, Installed{version("v1.1.0")});
        check(session, releases);
        CHECK(offered(session, kMain) == version("v1.2.0"));
    }
    SUBCASE("the newest installed") {
        session.setInstalled(kMain, Installed{version("v1.2.0")});
        check(session, releases);
        CHECK_FALSE(offered(session, kMain));
    }
    SUBCASE("something newer than any release installed") {
        session.setInstalled(kMain, Installed{version("v2.0.0")});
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
    session.setInstalled(kMain, Installed{version("v1.1.0-beta.1")});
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
    session.setInstalled(kExtra, Installed{version("v1.0.0")});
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
    session.setInstalled(kExtra, Installed{version("v1.0.0")});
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

TEST_CASE("a mod the player took out is not brought up at startup, and stays in the list") {
    Session session(kMods);

    SUBCASE("never seen installed: brought up") {
        session.setInstalled(kMain, std::nullopt);
        check(session, {release(kMain, "v1.0.0")});
        CHECK(session.startupOffers() == std::vector<std::size_t>{kMain});
        CHECK(session.presence(kMain) == Presence::Unknown);
    }
    SUBCASE("installed when the game last ran, and gone: not brought up") {
        session.setPresence(kMain, Presence::Installed);
        session.setInstalled(kMain, std::nullopt);
        check(session, {release(kMain, "v1.0.0"), release(kMain, "v1.1.0")});
        CHECK(session.startupOffers().empty());
        CHECK(session.presence(kMain) == Presence::Removed);
        REQUIRE(session.entries()[kMain].offer.has_value());
        CHECK(session.entries()[kMain].offer->version == version("v1.1.0"));
    }
    SUBCASE("removed in an earlier run: still not brought up") {
        session.setPresence(kMain, Presence::Removed);
        session.setInstalled(kMain, std::nullopt);
        check(session, {release(kMain, "v1.0.0")});
        CHECK(session.startupOffers().empty());
        CHECK(session.presence(kMain) == Presence::Removed);
    }
    SUBCASE("taken out while the game runs: not brought up") {
        session.setInstalled(kMain, Installed{version("v1.0.0")});
        CHECK(session.presence(kMain) == Presence::Installed);
        session.setInstalled(kMain, std::nullopt);
        check(session, {release(kMain, "v1.0.0")});
        CHECK(session.startupOffers().empty());
        CHECK(session.presence(kMain) == Presence::Removed);
    }
}

TEST_CASE("a package Geode cannot read is not a removal, and the mod is offered") {
    Session session(kMods);
    session.setPresence(kMain, Presence::Installed);

    SUBCASE("no package: removed, and not brought up") {
        session.setInstalled(kMain, std::nullopt);
        check(session, {release(kMain, "v1.0.0")});
        CHECK(session.presence(kMain) == Presence::Removed);
        CHECK(session.startupOffers().empty());
    }
    SUBCASE("an unreadable package: still installed as far as the player goes, and brought up") {
        session.setUnreadable(kMain);
        check(session, {release(kMain, "v1.0.0")});
        CHECK(session.presence(kMain) == Presence::Installed);
        CHECK_FALSE(session.entries()[kMain].installed.has_value());
        CHECK(session.startupOffers() == std::vector<std::size_t>{kMain});
    }
}

TEST_CASE("a version that does not fit is not brought up, next to the one the player declined") {
    Session session(kMods);
    session.setInstalled(kMain, Installed{version("v1.0.0")});
    session.setDeclined(kMain, version("v1.1.0"));
    session.setUnfit(kMain, version("v1.2.0-beta.1"));

    SUBCASE("the declined version") {
        check(session, {release(kMain, "v1.1.0"), release(kMain, "v1.2.0-beta.1")});
        CHECK(session.startupOffers().empty());
    }
    SUBCASE("the version that does not fit") {
        session.setAllowPrereleases(true);
        check(session, {release(kMain, "v1.1.0"), release(kMain, "v1.2.0-beta.1")});
        CHECK(session.startupOffers().empty());
    }
    SUBCASE("any other version") {
        check(session, {release(kMain, "v1.1.0"), release(kMain, "v1.2.0")});
        CHECK(session.startupOffers() == std::vector<std::size_t>{kMain});
    }
}

TEST_CASE("uninstalling a mod withdraws the download that was asked for before") {
    Session session(kMods);
    session.setInstalled(kMain, Installed{version("v1.0.0")});
    session.setInstalled(kExtra, Installed{version("v1.0.0")});
    check(session, {release(kMain, "v1.1.0"), release(kExtra, "v1.1.0")});
    REQUIRE(session.request(kMain));
    REQUIRE(session.request(kExtra));
    REQUIRE(session.startNext() == kMain);

    SUBCASE("the one that is downloading is not installed") {
        session.setInstalled(kMain, std::nullopt);
        CHECK(session.downloadWithdrawn());

        session.finishDownload(std::nullopt);
        CHECK_FALSE(session.entries()[kMain].installed.has_value());
        CHECK_FALSE(session.entries()[kMain].restartPending);
        CHECK(session.entries()[kMain].activity == Session::Activity::Failed);
        CHECK(session.presence(kMain) == Presence::Removed);

        SUBCASE("and the next download is its own") {
            REQUIRE(session.startNext() == kExtra);
            CHECK_FALSE(session.downloadWithdrawn());
            session.finishDownload(std::nullopt);
            CHECK(session.entries()[kExtra].installed == version("v1.1.0"));
        }
    }
    SUBCASE("the one that is waiting is not downloaded") {
        session.setInstalled(kExtra, std::nullopt);
        CHECK(session.entries()[kExtra].activity == Session::Activity::None);
        CHECK_FALSE(session.downloadWithdrawn());

        session.finishDownload(std::nullopt);
        CHECK_FALSE(session.startNext().has_value());
        CHECK(session.entries()[kMain].installed == version("v1.1.0"));
    }
    SUBCASE("disabling it withdraws nothing") {
        session.setInstalled(kMain, Installed{version("v1.0.0"), false});
        CHECK_FALSE(session.downloadWithdrawn());

        session.finishDownload(std::nullopt);
        CHECK(session.entries()[kMain].installed == version("v1.1.0"));
    }
}

TEST_CASE("a download is withdrawn only for a mod that Geode had a package of") {
    Session session(kMods);

    SUBCASE("a mod that was never there keeps downloading while Geode reports nothing") {
        session.setInstalled(kMain, std::nullopt);
        check(session, {release(kMain, "v1.0.0")});
        REQUIRE(session.request(kMain));
        REQUIRE(session.startNext() == kMain);

        session.setInstalled(kMain, std::nullopt);
        CHECK_FALSE(session.downloadWithdrawn());
    }
    SUBCASE("an unreadable package that is uninstalled withdraws the download") {
        session.setUnreadable(kMain);
        check(session, {release(kMain, "v1.0.0")});
        REQUIRE(session.request(kMain));
        REQUIRE(session.startNext() == kMain);

        session.setInstalled(kMain, std::nullopt);
        CHECK(session.downloadWithdrawn());
    }
}

TEST_CASE("a second update of a mod is withdrawn when the mod is uninstalled") {
    Session session(kMods);
    session.setInstalled(kMain, Installed{version("v1.0.0")});
    check(session, {release(kMain, "v1.1.0")});
    REQUIRE(session.request(kMain));
    REQUIRE(session.startNext() == kMain);
    session.finishDownload(std::nullopt);
    check(session, {release(kMain, "v1.2.0")});
    REQUIRE(session.request(kMain));

    SUBCASE("while it waits") {
        const unsigned before = session.revision();
        session.setInstalled(kMain, std::nullopt);
        CHECK(session.entries()[kMain].activity == Session::Activity::None);
        CHECK_FALSE(session.startNext().has_value());
        CHECK(session.revision() != before);
    }
    SUBCASE("while it downloads") {
        REQUIRE(session.startNext() == kMain);
        session.setInstalled(kMain, std::nullopt);
        CHECK(session.downloadWithdrawn());

        session.finishDownload(std::nullopt);
        CHECK(session.entries()[kMain].activity == Session::Activity::Failed);
        CHECK(session.entries()[kMain].installed == version("v1.1.0"));
    }
}

TEST_CASE("a mod that is taken out while it is up to date is offered in the list at once") {
    Session session(kMods);
    session.setInstalled(kMain, Installed{version("v1.0.0")});
    check(session, {release(kMain, "v1.0.0")});
    REQUIRE_FALSE(session.entries()[kMain].offer.has_value());

    session.setInstalled(kMain, std::nullopt);

    REQUIRE(session.entries()[kMain].offer.has_value());
    CHECK(session.entries()[kMain].offer->version == version("v1.0.0"));
}

TEST_CASE("a removed mod that is installed again is brought up for updates again") {
    Session session(kMods);
    session.setPresence(kMain, Presence::Removed);
    session.setInstalled(kMain, std::nullopt);
    check(session, {release(kMain, "v1.0.0")});
    REQUIRE(session.startupOffers().empty());

    SUBCASE("from the list") {
        REQUIRE(session.request(kMain));
        REQUIRE(session.startNext() == kMain);
        session.finishDownload(std::nullopt);
        CHECK(session.presence(kMain) == Presence::Installed);
    }
    SUBCASE("by hand") {
        session.setInstalled(kMain, Installed{version("v0.9.0")});
        CHECK(session.presence(kMain) == Presence::Installed);
        CHECK(session.startupOffers() == std::vector<std::size_t>{kMain});
    }
}

TEST_CASE("a saved presence is read back, and other text is unknown") {
    for (const Presence presence : {Presence::Unknown, Presence::Installed, Presence::Removed}) {
        CHECK(parsePresence(presenceName(presence)) == presence);
    }
    CHECK(parsePresence("gone") == Presence::Unknown);
}

TEST_CASE("an update of a disabled mod is offered, and installing it leaves the mod disabled") {
    Session session(kMods);
    session.setInstalled(kMain, Installed{version("v1.0.0"), false});
    check(session, {release(kMain, "v1.1.0")});

    CHECK(session.entries()[kMain].disabled);
    CHECK(session.startupOffers() == std::vector<std::size_t>{kMain});

    REQUIRE(session.request(kMain));
    REQUIRE(session.startNext() == kMain);
    session.finishDownload(std::nullopt);
    CHECK(session.entries()[kMain].disabled);
}

// Geode keeps reporting the package it loaded when the game started.
TEST_CASE("what Geode reports does not undo a package installed since the game started") {
    Session session(kMods);
    session.setInstalled(kMain, Installed{version("v1.0.0")});
    check(session, {release(kMain, "v1.1.0")});
    REQUIRE(session.request(kMain));
    REQUIRE(session.startNext() == kMain);
    session.finishDownload(std::nullopt);

    session.setInstalled(kMain, Installed{version("v1.0.0")});
    CHECK(session.entries()[kMain].installed == version("v1.1.0"));
    CHECK_FALSE(session.entries()[kMain].offer.has_value());
    CHECK(session.entries()[kMain].restartPending);

    SUBCASE("its switch in Geode is still followed, and the list shows the change") {
        const unsigned before = session.revision();
        session.setInstalled(kMain, Installed{version("v1.0.0"), false});
        CHECK(session.entries()[kMain].disabled);
        CHECK(session.entries()[kMain].installed == version("v1.1.0"));
        CHECK(session.revision() != before);

        SUBCASE("and kept when Geode stops reporting the mod") {
            session.setInstalled(kMain, std::nullopt);
            CHECK(session.entries()[kMain].disabled);
        }
    }
    SUBCASE("a mod Geode has not loaded yet stays installed") {
        session.setInstalled(kMain, std::nullopt);
        CHECK(session.entries()[kMain].installed == version("v1.1.0"));
        CHECK(session.presence(kMain) == Presence::Installed);
    }
}

TEST_CASE("the main menu asks once the check made for it has offers to bring up") {
    Session session(kMods);
    using Question = Session::StartupQuestion;

    SUBCASE("no check was made for it") {
        check(session, {release(kMain, "v1.0.0")});
        CHECK(session.startupQuestion() == Question::None);
    }
    SUBCASE("a check was made for it") {
        session.expectStartupQuestion();
        CHECK(session.startupQuestion() == Question::Waiting);
        REQUIRE(session.beginCheck());
        CHECK(session.startupQuestion() == Question::Waiting);

        SUBCASE("it found something to bring up") {
            session.finishCheck(std::vector<Release>{release(kMain, "v1.0.0")});
            CHECK(session.startupQuestion() == Question::Due);

            session.dropStartupQuestion();
            CHECK(session.startupQuestion() == Question::None);
        }
        SUBCASE("it found nothing to bring up") {
            session.finishCheck(std::vector<Release>{release(kExtra, "v1.0.0")});
            CHECK(session.startupQuestion() == Question::None);
        }
        SUBCASE("it failed") {
            session.finishCheck(std::nullopt);
            CHECK(session.startupQuestion() == Question::None);
        }
    }
}

TEST_CASE("a download keeps its release when the offers are worked out again") {
    Session session(kMods);
    session.setAllowPrereleases(true);
    check(session, {release(kMain, "v1.0.0"), release(kMain, "v1.1.0-beta.1")});
    REQUIRE(session.request(kMain));
    REQUIRE(session.startNext() == kMain);
    REQUIRE(session.entries()[kMain].offer->version == version("v1.1.0-beta.1"));

    session.setAllowPrereleases(false);

    CHECK(session.entries()[kMain].offer->version == version("v1.1.0-beta.1"));
}

TEST_CASE("allowing prereleases offers one that was found already") {
    Session session(kMods);
    check(session, {release(kMain, "v1.0.0"), release(kMain, "v1.1.0-beta.1")});
    REQUIRE(session.entries()[kMain].offer->version == version("v1.0.0"));

    session.setAllowPrereleases(true);

    CHECK(session.entries()[kMain].offer->version == version("v1.1.0-beta.1"));
}

TEST_CASE("an answer that no check is waiting for is ignored") {
    Session session(kMods);

    session.finishCheck(std::vector<Release>{release(kMain, "v1.0.0")});

    CHECK(session.check() == Session::Check::NotRun);
    CHECK_FALSE(session.entries()[kMain].offer.has_value());
}

// The list on screen is drawn again only when the revision has changed, and
// it tells the session what Geode has many times a second.
TEST_CASE("telling the session what it knows already does not move the revision") {
    Session session(kMods);
    session.setInstalled(kMain, Installed{version("v1.0.0")});
    session.setInstalled(kExtra, std::nullopt);
    const unsigned before = session.revision();

    session.setInstalled(kMain, Installed{version("v1.0.0")});
    session.setInstalled(kExtra, std::nullopt);
    CHECK(session.revision() == before);

    session.setInstalled(kMain, Installed{version("v1.0.0"), false});
    CHECK(session.revision() != before);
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
