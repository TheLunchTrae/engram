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

// Three mods shaped like the repository's: the app needs the base, and the
// add-on, which is not installed by default, needs the app.
constexpr std::size_t kBase = 0;
constexpr std::size_t kApp = 1;
constexpr std::size_t kAddon = 2;
constexpr ManagedMod kTrio[] = {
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

Package release(std::size_t mod, const char* versionText, std::vector<Need> needs = {}) {
    Package made;
    made.mod = mod;
    made.version = version(versionText);
    made.source = Package::Source::Release;
    made.location = "mod" + std::to_string(mod) + "-" + versionText;
    made.sha256 = std::string(64, 'a');
    made.size = 1000;
    made.needs = std::move(needs);
    return made;
}

Package beta(std::size_t mod, const char* versionText, std::vector<Need> needs = {}) {
    Package made = release(mod, versionText, std::move(needs));
    made.source = Package::Source::Beta;
    made.location = std::string(40, 'c');
    return made;
}

Installed has(const char* versionText, std::vector<Need> needs = {}) {
    return Installed{version(versionText), true, std::move(needs)};
}

Installed disabled(const char* versionText) {
    return Installed{version(versionText), false, {}};
}

void check(Session& session, std::vector<Package> releases, std::optional<std::vector<Package>> betas = std::nullopt) {
    REQUIRE(session.beginCheck());
    session.finishCheck(std::move(releases), std::move(betas));
}

std::optional<Version> offered(const Session& session, std::size_t mod) {
    const auto& offer = session.entries()[mod].offer;
    return offer ? std::optional(offer->version) : std::nullopt;
}

// Asks for the set that installs the mod's offer, as its button does.
bool requestOffer(Session& session, std::size_t mod) {
    const Session::Entry& entry = session.entries()[mod];
    return entry.offer && entry.blocked.empty() && session.request(entry.plan);
}

// Downloads the next package of the running set, with the requirements that
// were published for it, after GitHub's answer where the package needs a
// build record. Returns the package's mod.
std::size_t download(Session& session) {
    const auto next = session.startNext();
    REQUIRE(next.has_value());
    if (buildRecordUrl(next->package)) session.finishBuildRecord(std::nullopt);
    session.finishDownload(std::nullopt, next->package.needs);
    return next->mod;
}

// Downloads every package of the running set and puts the set in place.
std::vector<std::pair<std::size_t, Version>> install(Session& session) {
    while (!session.readyToInstall()) download(session);
    return session.finishSet(std::nullopt);
}

using Mods = std::vector<std::size_t>;

// The versions a set installs, by mod.
std::vector<std::pair<std::size_t, Version>> changes(const Plan& plan) {
    std::vector<std::pair<std::size_t, Version>> versions;
    for (const Change& change : plan.changes) versions.emplace_back(change.package.mod, change.package.version);
    return versions;
}

using Versions = std::vector<std::pair<std::size_t, Version>>;

// The trio with a release of each mod installed, and the releases found.
Session trioOnReleases() {
    Session session(kTrio);
    session.setInstalled(kBase, has("v1.0.0"));
    session.setInstalled(kApp, has("v1.0.0", {need(kBase, ">=v1.0.0")}));
    session.setInstalled(kAddon, has("v1.0.0", {need(kApp, ">=v1.0.0")}));
    return session;
}

std::vector<Package> trioReleases() {
    return {
        release(kBase, "v1.0.0"),
        release(kApp, "v1.0.0", {need(kBase, ">=v1.0.0")}),
        release(kAddon, "v1.0.0", {need(kApp, ">=v1.0.0")}),
    };
}

// The beta set after those releases: every mod needs the others at the
// versions of the same build.
std::vector<Package> trioBetas(const char* number = "57") {
    const std::string suffix = std::string("v1.0.1-beta.") + number;
    const std::string atLeast = ">=" + suffix;
    return {
        beta(kBase, suffix.c_str()),
        beta(kApp, suffix.c_str(), {need(kBase, atLeast.c_str())}),
        beta(kAddon, suffix.c_str(), {need(kApp, atLeast.c_str())}),
    };
}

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
    session.setInstalled(kMain, has("v1.0.0"));
    session.setInstalled(kExtra, has("v1.0.0"));
    check(session, {release(kMain, "v1.0.0"), release(kExtra, "v1.1.0")});

    CHECK(session.startupOffers() == Mods{kExtra});
}

TEST_CASE("the offer is the newest release that is newer than what is installed") {
    Session session(kMods);
    const std::vector<Package> releases = {release(kMain, "v1.0.0"), release(kMain, "v1.2.0"), release(kMain, "v1.1.0")};

    SUBCASE("nothing installed") {
        check(session, releases);
        CHECK(offered(session, kMain) == version("v1.2.0"));
    }
    SUBCASE("an older version installed") {
        session.setInstalled(kMain, has("v1.1.0"));
        check(session, releases);
        CHECK(offered(session, kMain) == version("v1.2.0"));
    }
    SUBCASE("the newest installed") {
        session.setInstalled(kMain, has("v1.2.0"));
        check(session, releases);
        CHECK_FALSE(offered(session, kMain));
    }
    SUBCASE("something newer than any release installed") {
        session.setInstalled(kMain, has("v2.0.0"));
        check(session, releases);
        CHECK_FALSE(offered(session, kMain));
    }
}

TEST_CASE("another mod's releases are not this mod's offer") {
    Session session(kMods);
    check(session, {release(kExtra, "v3.0.0")});

    CHECK_FALSE(offered(session, kMain));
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
    session.setInstalled(kExtra, has("v1.0.0"));
    check(session, {release(kMain, "v1.0.0"), release(kExtra, "v1.1.0")});

    const auto declined = session.decline(session.startupPlan().plan);

    REQUIRE(declined.size() == 2);
    CHECK(declined[0] == std::pair(kMain, version("v1.0.0")));
    CHECK(declined[1] == std::pair(kExtra, version("v1.1.0")));
    CHECK(session.startupOffers().empty());
}

// The question lists a plan, and a check may end while it is on screen.
TEST_CASE("declining a plan declines the versions it listed, whatever is offered by then") {
    Session session(kMods);
    session.setInstalled(kMain, has("v1.0.0"));
    check(session, {release(kMain, "v1.1.0")});
    const Plan listed = session.startupPlan().plan;
    check(session, {release(kMain, "v1.1.0"), release(kMain, "v1.2.0")});

    const auto declined = session.decline(listed);

    CHECK(declined == Versions{{kMain, version("v1.1.0")}});
    CHECK(session.startupOffers() == Mods{kMain});
}

// The question lists every change of the set, and the answer is about all of
// them.
TEST_CASE("declining a plan declines what it brings in too") {
    Session session(kTrio);
    session.setInstalled(kBase, has("v1.0.0"));
    session.setInstalled(kApp, has("v1.0.0", {need(kBase, ">=v1.0.0")}));
    check(session, {release(kBase, "v1.1.0"), release(kApp, "v1.1.0", {need(kBase, ">=v1.1.0")})});
    // The app's own set: asked for the app, and the base comes with it.
    const Plan listed = session.entries()[kApp].plan;
    REQUIRE(listed.asked.size() == 1);
    REQUIRE(session.startupOffers() == Mods{kBase, kApp});

    const auto declined = session.decline(listed);

    CHECK(declined == Versions{{kBase, version("v1.1.0")}, {kApp, version("v1.1.0")}});
    CHECK(session.startupOffers().empty());
}

TEST_CASE("an installed package counts as installed and waits for a restart") {
    Session session(kMods);
    check(session, {release(kMain, "v1.0.0")});
    REQUIRE(requestOffer(session, kMain));
    CHECK(session.busy());
    CHECK_FALSE(session.restartPending());

    install(session);

    const auto& entry = session.entries()[kMain];
    CHECK(entry.installed == version("v1.0.0"));
    CHECK(entry.restartPending);
    CHECK(entry.activity == Session::Activity::None);
    CHECK_FALSE(entry.offer);
    CHECK_FALSE(session.busy());
    CHECK(session.restartPending());
    CHECK(session.startupOffers().empty());
}

TEST_CASE("the packages of a set download one at a time, and the set is installed when all are there") {
    Session session(kTrio);
    session.setInstalled(kBase, has("v1.0.0"));
    check(session, {release(kBase, "v1.1.0"), release(kApp, "v1.1.0", {need(kBase, ">=v1.1.0")})});
    REQUIRE(requestOffer(session, kApp));
    CHECK(session.entries()[kBase].activity == Session::Activity::Queued);
    CHECK(session.entries()[kApp].activity == Session::Activity::Queued);

    const auto first = session.startNext();
    REQUIRE(first.has_value());
    CHECK(first->mod == kBase);
    CHECK(first->package.version == version("v1.1.0"));
    CHECK(session.downloading() == kBase);
    CHECK(session.entries()[kBase].activity == Session::Activity::Downloading);
    CHECK_FALSE(session.startNext().has_value());
    CHECK_FALSE(session.readyToInstall());

    session.finishDownload(std::nullopt);
    // Downloaded, and not installed: the app's package is still to come.
    CHECK(session.entries()[kBase].activity == Session::Activity::Ready);
    CHECK(session.entries()[kBase].installed == version("v1.0.0"));
    CHECK_FALSE(session.readyToInstall());
    CHECK(session.finishSet(std::nullopt).empty());
    CHECK(session.busy());

    const auto second = session.startNext();
    REQUIRE(second.has_value());
    CHECK(second->mod == kApp);
    session.finishDownload(std::nullopt, {need(kBase, ">=v1.1.0")});
    CHECK(session.readyToInstall());

    session.finishSet(std::nullopt);
    CHECK(session.entries()[kBase].installed == version("v1.1.0"));
    CHECK(session.entries()[kApp].installed == version("v1.1.0"));
    CHECK_FALSE(session.busy());
}

TEST_CASE("a download that fails in the middle of a set installs none of it") {
    Session session(kTrio);
    session.setInstalled(kBase, has("v1.0.0"));
    check(session, {release(kBase, "v1.1.0"), release(kApp, "v1.1.0", {need(kBase, ">=v1.1.0")})});
    REQUIRE(requestOffer(session, kApp));
    download(session);
    REQUIRE(session.startNext().has_value());

    session.finishDownload("No connection");

    const auto& base = session.entries()[kBase];
    const auto& app = session.entries()[kApp];
    CHECK(base.installed == version("v1.0.0"));
    CHECK_FALSE(base.restartPending);
    CHECK_FALSE(app.installed.has_value());
    CHECK_FALSE(session.busy());
    CHECK_FALSE(session.readyToInstall());
    // The mod whose package failed says why, and the other one says whose.
    CHECK(app.activity == Session::Activity::Failed);
    CHECK(app.error == "No connection");
    CHECK(base.activity == Session::Activity::Failed);
    CHECK(base.error == "App v1.1.0 could not be installed, so nothing was.");

    SUBCASE("and the set can be asked for again as a whole") {
        const Planned again = session.retryPlan();
        REQUIRE(again.ok());
        REQUIRE(session.request(again.plan));
        CHECK(base.error.empty());
        install(session);
        CHECK(base.installed == version("v1.1.0"));
        CHECK(app.installed == version("v1.1.0"));
    }
}

// A beta's checksum comes from the site that also holds the package, so
// GitHub's build record is the one thing that says where it was built.
TEST_CASE("a beta is downloaded only with its build record") {
    Session session = trioOnReleases();
    session.setBetas(true);
    check(session, trioReleases(), trioBetas());
    REQUIRE(requestOffer(session, kBase));
    REQUIRE(session.startNext().has_value());
    const auto& base = session.entries()[kBase];

    SUBCASE("with it, the download counts") {
        session.finishBuildRecord(std::nullopt);
        CHECK(session.busy());
        session.finishDownload(std::nullopt);
        CHECK(session.readyToInstall());

        // An answer that comes when nothing is downloading changes nothing.
        session.finishBuildRecord("GitHub has no record of this build.");
        CHECK(session.readyToInstall());
    }
    SUBCASE("without it, the download does not") {
        session.finishDownload(std::nullopt);
        CHECK_FALSE(session.busy());
        CHECK(base.activity == Session::Activity::Failed);
        CHECK(base.error == "GitHub has no record of this build.");
        CHECK(base.installed == version("v1.0.0"));
    }
    SUBCASE("GitHub's answer that there is none ends the set") {
        session.finishBuildRecord("GitHub has no record of this build.");
        CHECK_FALSE(session.busy());
        CHECK(base.activity == Session::Activity::Failed);
        CHECK(base.error == "GitHub has no record of this build.");
        CHECK_FALSE(session.startNext().has_value());
    }
    SUBCASE("a set that was withdrawn meanwhile ends with the answer") {
        session.setInstalled(kBase, std::nullopt);
        REQUIRE(session.withdrawn());
        session.finishBuildRecord(std::nullopt);
        CHECK_FALSE(session.busy());
        CHECK(base.error == "It was uninstalled while it downloaded.");
    }
}

TEST_CASE("the build record of one beta does not stand for the next one of its set") {
    Session session = trioOnReleases();
    session.setBetas(true);
    check(session, trioReleases(), trioBetas());
    REQUIRE(requestOffer(session, kApp));
    REQUIRE(download(session) == kBase);
    const auto app = session.startNext();
    REQUIRE(app.has_value());
    REQUIRE(app->mod == kApp);

    session.finishDownload(std::nullopt, app->package.needs);

    CHECK_FALSE(session.busy());
    CHECK(session.entries()[kApp].error == "GitHub has no record of this build.");
    CHECK(session.entries()[kBase].installed == version("v1.0.0"));
    CHECK(session.entries()[kBase].error == "App v1.0.1-beta.57 could not be installed, so nothing was.");
}

TEST_CASE("a set that cannot be put in place installs nothing") {
    Session session(kTrio);
    session.setInstalled(kBase, has("v1.0.0"));
    check(session, {release(kBase, "v1.1.0"), release(kApp, "v1.1.0", {need(kBase, ">=v1.1.0")})});
    REQUIRE(requestOffer(session, kApp));
    download(session);
    download(session);
    REQUIRE(session.readyToInstall());

    session.finishSet("The package in the mods folder could not be replaced.");

    CHECK(session.entries()[kBase].installed == version("v1.0.0"));
    CHECK_FALSE(session.entries()[kApp].installed.has_value());
    CHECK_FALSE(session.restartPending());
    CHECK(session.entries()[kBase].activity == Session::Activity::Failed);
    CHECK(session.entries()[kApp].error == "The package in the mods folder could not be replaced.");
}

// What is published next to a package plans the set. What the package's own
// mod.json says is what Geode goes by.
TEST_CASE("a set is not installed when a downloaded package needs more than the set has") {
    Session session(kTrio);
    session.setInstalled(kBase, has("v1.0.0"));
    // Published without its requirement on the base.
    check(session, {release(kBase, "v1.1.0"), release(kApp, "v1.1.0")});
    REQUIRE(requestOffer(session, kApp));
    REQUIRE(changes(session.entries()[kApp].plan) == Versions{{kApp, version("v1.1.0")}});
    REQUIRE(session.startNext().has_value());

    SUBCASE("the package needs a newer base") {
        session.finishDownload(std::nullopt, {need(kBase, ">=v1.1.0")});
        CHECK(session.entries()[kApp].activity == Session::Activity::Failed);
        CHECK(session.entries()[kApp].error == "App v1.1.0 needs Base v1.1.0 or later.");
        CHECK_FALSE(session.entries()[kApp].installed.has_value());
    }
    SUBCASE("the package needs what is installed") {
        session.finishDownload(std::nullopt, {need(kBase, ">=v1.0.0")});
        CHECK(session.readyToInstall());
    }
}

TEST_CASE("only one set runs at a time") {
    Session session(kMods);
    check(session, {release(kMain, "v1.0.0"), release(kExtra, "v1.0.0")});

    REQUIRE(requestOffer(session, kMain));
    CHECK_FALSE(requestOffer(session, kExtra));
    CHECK(session.entries()[kExtra].activity == Session::Activity::None);

    install(session);
    CHECK(requestOffer(session, kExtra));
}

TEST_CASE("a set with nothing to change is not started") {
    Session session(kMods);
    session.setInstalled(kMain, has("v1.0.0"));
    check(session, {release(kMain, "v1.0.0")});

    CHECK_FALSE(session.request(session.entries()[kMain].plan));
    CHECK_FALSE(session.request(session.planFor(release(kMain, "v1.0.0")).plan));
    CHECK_FALSE(session.busy());
}

// The player sees a set before it is installed. What is installed can change
// between the look and the answer.
TEST_CASE("a set is not started when it is no longer what its packages need") {
    Session session(kTrio);
    session.setInstalled(kBase, has("v1.1.0"));
    check(session, {release(kBase, "v1.1.0"), release(kApp, "v1.1.0", {need(kBase, ">=v1.1.0")})});
    const Plan seen = session.entries()[kApp].plan;
    REQUIRE(changes(seen) == Versions{{kApp, version("v1.1.0")}});

    SUBCASE("nothing changed") {
        CHECK(session.request(seen));
    }
    SUBCASE("the base was replaced by an older one") {
        session.setInstalled(kBase, has("v1.0.0"));
        CHECK_FALSE(session.request(seen));
        // The set that is right now also updates the base.
        CHECK(changes(session.entries()[kApp].plan) == Versions{{kBase, version("v1.1.0")}, {kApp, version("v1.1.0")}});
    }
}

// The player saw a set, and a check may end before the answer. What was
// asked for has to be what may be installed still: the same file, with the
// same checksum.
TEST_CASE("a set is not started when what it was asked for is not published any more") {
    Session session(kMods);
    session.setInstalled(kMain, has("v1.0.0"));

    SUBCASE("a release") {
        check(session, {release(kMain, "v1.1.0")});
        const Plan seen = session.entries()[kMain].plan;
        REQUIRE(seen.changes.size() == 1);

        SUBCASE("which is published still") {
            check(session, {release(kMain, "v1.1.0")});
            CHECK(session.request(seen));
        }
        SUBCASE("whose version is published with another checksum") {
            Package other = release(kMain, "v1.1.0");
            other.sha256 = std::string(64, 'b');
            check(session, {other});
            CHECK_FALSE(session.request(seen));
            CHECK_FALSE(session.busy());
        }
    }
    SUBCASE("a beta of a build that the next one replaced") {
        session.setBetas(true);
        check(session, {release(kMain, "v1.0.0")}, std::vector<Package>{beta(kMain, "v1.0.1-beta.57")});
        const Plan seen = session.entries()[kMain].plan;
        REQUIRE(seen.changes.size() == 1);

        check(session, {release(kMain, "v1.0.0")}, std::vector<Package>{beta(kMain, "v1.0.1-beta.58")});

        CHECK_FALSE(session.request(seen));
    }
}

TEST_CASE("starting another set forgets the set that failed") {
    Session session(kTrio);
    session.setInstalled(kBase, has("v1.0.0"));
    session.setInstalled(kApp, has("v1.0.0", {need(kBase, ">=v1.0.0")}));
    check(session, {release(kBase, "v1.1.0"), release(kApp, "v1.1.0", {need(kBase, ">=v1.1.0")})});
    REQUIRE(requestOffer(session, kApp));
    REQUIRE(session.startNext().has_value());
    session.finishDownload("The download failed.");
    REQUIRE(session.entries()[kApp].activity == Session::Activity::Failed);

    // The base alone: the app is not part of this set.
    REQUIRE(changes(session.entries()[kBase].plan) == Versions{{kBase, version("v1.1.0")}});
    REQUIRE(requestOffer(session, kBase));

    CHECK(session.entries()[kApp].activity == Session::Activity::None);
    CHECK(session.entries()[kApp].error.empty());
    CHECK_FALSE(session.retryPlan().ok());
}

TEST_CASE("checks and sets do not overlap") {
    Session session(kMods);
    check(session, {release(kMain, "v1.0.0")});

    SUBCASE("no set is started during a check") {
        REQUIRE(session.beginCheck());
        CHECK_FALSE(session.beginCheck());
        CHECK_FALSE(requestOffer(session, kMain));
        session.finishCheck(std::vector<Package>{release(kMain, "v1.0.0")});
        CHECK(requestOffer(session, kMain));
    }
    SUBCASE("no check starts while a set is running") {
        REQUIRE(requestOffer(session, kMain));
        CHECK_FALSE(session.beginCheck());
        REQUIRE(session.startNext().has_value());
        CHECK_FALSE(session.beginCheck());
        session.finishDownload(std::nullopt);
        CHECK_FALSE(session.beginCheck());
        session.finishSet(std::nullopt);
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

TEST_CASE("a failure is forgotten once a check finds other packages") {
    Session session(kMods);
    check(session, {release(kMain, "v1.0.0")});
    REQUIRE(requestOffer(session, kMain));
    REQUIRE(session.startNext().has_value());
    session.finishDownload("Hash mismatch");
    REQUIRE(session.entries()[kMain].target.has_value());

    SUBCASE("the same packages: still failed") {
        check(session, {release(kMain, "v1.0.0")});
        CHECK(session.entries()[kMain].activity == Session::Activity::Failed);
        CHECK(session.entries()[kMain].error == "Hash mismatch");
        CHECK(session.retryPlan().ok());
    }
    SUBCASE("a newer release starts clean") {
        check(session, {release(kMain, "v1.0.0"), release(kMain, "v1.0.1")});
        CHECK(session.entries()[kMain].activity == Session::Activity::None);
        CHECK(session.entries()[kMain].error.empty());
        CHECK_FALSE(session.entries()[kMain].target.has_value());
        CHECK(offered(session, kMain) == version("v1.0.1"));
        CHECK_FALSE(session.retryPlan().ok());
    }
}

TEST_CASE("a mod the player took out is not brought up at startup, and stays in the list") {
    Session session(kMods);

    SUBCASE("never seen installed: brought up") {
        session.setInstalled(kMain, std::nullopt);
        check(session, {release(kMain, "v1.0.0")});
        CHECK(session.startupOffers() == Mods{kMain});
        CHECK(session.presence(kMain) == Presence::Unknown);
    }
    SUBCASE("installed when the game last ran, and gone: not brought up") {
        session.setPresence(kMain, Presence::Installed);
        session.setInstalled(kMain, std::nullopt);
        check(session, {release(kMain, "v1.0.0"), release(kMain, "v1.1.0")});
        CHECK(session.startupOffers().empty());
        CHECK(session.presence(kMain) == Presence::Removed);
        CHECK(offered(session, kMain) == version("v1.1.0"));
    }
    SUBCASE("removed in an earlier run: still not brought up") {
        session.setPresence(kMain, Presence::Removed);
        session.setInstalled(kMain, std::nullopt);
        check(session, {release(kMain, "v1.0.0")});
        CHECK(session.startupOffers().empty());
        CHECK(session.presence(kMain) == Presence::Removed);
    }
    SUBCASE("taken out while the game runs: not brought up") {
        session.setInstalled(kMain, has("v1.0.0"));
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
        CHECK(session.startupOffers() == Mods{kMain});
    }
}

TEST_CASE("a version that does not fit is not brought up, next to the one the player declined") {
    Session session(kMods);
    session.setInstalled(kMain, has("v1.0.0"));

    SUBCASE("the declined version") {
        session.setDeclined(kMain, version("v1.1.0"));
        check(session, {release(kMain, "v1.1.0")});
        CHECK(session.startupOffers().empty());
    }
    SUBCASE("the version that does not fit") {
        session.addUnfit(kMain, version("v1.1.0"));
        check(session, {release(kMain, "v1.1.0")});
        CHECK(session.startupOffers().empty());
    }
    SUBCASE("any other version") {
        session.setDeclined(kMain, version("v1.1.0"));
        session.addUnfit(kMain, version("v1.1.0"));
        check(session, {release(kMain, "v1.1.0"), release(kMain, "v1.2.0")});
        CHECK(session.startupOffers() == Mods{kMain});
    }
}

// The newest declined version is the one remembered. When it is not
// published any more, what is offered in its place was not asked for either.
TEST_CASE("a version earlier than the declined one is not brought up") {
    Session session(kMods);
    session.setInstalled(kMain, has("v1.0.0"));
    session.setDeclined(kMain, version("v1.2.0"));

    SUBCASE("earlier") {
        check(session, {release(kMain, "v1.1.0")});
        CHECK(session.startupOffers().empty());
        CHECK(offered(session, kMain) == version("v1.1.0"));
    }
    SUBCASE("later") {
        check(session, {release(kMain, "v1.3.0")});
        CHECK(session.startupOffers() == Mods{kMain});
    }
}

// A version the player turned down or went back from does not come up by
// itself again, also not as what another mod's new version needs.
TEST_CASE("an offer is not brought up when its set needs a version that was declined") {
    Session session(kTrio);
    session.setInstalled(kBase, has("v1.0.0"));
    session.setInstalled(kApp, has("v1.0.0", {need(kBase, ">=v1.0.0")}));
    session.setDeclined(kBase, version("v1.1.0"));

    SUBCASE("the app's new version needs the declined base") {
        check(session, {release(kBase, "v1.1.0"), release(kApp, "v1.1.0", {need(kBase, ">=v1.1.0")})});
        CHECK(session.startupOffers().empty());
        // The list has it, and shows both changes first.
        CHECK(changes(session.entries()[kApp].plan) == Versions{{kBase, version("v1.1.0")}, {kApp, version("v1.1.0")}});
    }
    SUBCASE("it works with the installed base") {
        check(session, {release(kBase, "v1.1.0"), release(kApp, "v1.1.0", {need(kBase, ">=v1.0.0")})});
        CHECK(session.startupOffers() == Mods{kApp});
    }
    SUBCASE("it needs a base that was not declined") {
        check(session, {
            release(kBase, "v1.1.0"), release(kBase, "v1.2.0"), release(kApp, "v1.1.0", {need(kBase, ">=v1.1.0")}),
        });
        CHECK(session.startupOffers() == Mods{kBase, kApp});
    }
}

// The startup offers are installed as one set.
TEST_CASE("a startup offer that does not go with the ones before it is left out") {
    Session session(kTrio);
    session.setInstalled(kBase, has("v0.2.0"));
    session.expectStartupQuestion();
    const std::vector<Package> releases = {release(kBase, "v0.2.0"), release(kApp, "v0.3.0", {need(kBase, ">=v0.2.0")})};

    SUBCASE("the app works with the base that is offered") {
        check(session, releases);
        CHECK(session.startupOffers() == Mods{kApp});
    }
    SUBCASE("the base is offered at another major version, which the app does not work with") {
        std::vector<Package> found = releases;
        found.push_back(release(kBase, "v1.0.0"));
        check(session, found);

        // Each is a set by itself.
        REQUIRE(session.entries()[kBase].blocked.empty());
        REQUIRE(session.entries()[kApp].blocked.empty());
        CHECK(session.startupOffers() == Mods{kBase});
        CHECK(session.startupPlan().ok());
        CHECK(session.startupQuestion() == Session::StartupQuestion::Due);
    }
}

// An offer whose set would fail the same way every time is not brought up.
TEST_CASE("an offer is not brought up when its set needs a version that does not fit") {
    Session session(kTrio);
    session.setInstalled(kBase, has("v1.0.0"));
    session.setInstalled(kApp, has("v1.0.0", {need(kBase, ">=v1.0.0")}));

    SUBCASE("the base fits") {
        check(session, {release(kBase, "v1.1.0"), release(kApp, "v1.1.0", {need(kBase, ">=v1.1.0")})});
        CHECK(session.startupOffers() == Mods{kBase, kApp});
    }
    SUBCASE("the base does not fit") {
        session.addUnfit(kBase, version("v1.1.0"));
        check(session, {release(kBase, "v1.1.0"), release(kApp, "v1.1.0", {need(kBase, ">=v1.1.0")})});
        CHECK(session.startupOffers().empty());
    }
}

TEST_CASE("a version that does not fit makes way for an earlier one that does") {
    Session session(kTrio);
    const std::vector<Package> releases{
        release(kApp, "v1.0.0"), release(kApp, "v1.1.0"), release(kApp, "v1.2.0"), release(kApp, "v1.3.0"),
        release(kAddon, "v1.0.0", {need(kApp, ">=v1.0.0")}),
    };
    session.setInstalled(kApp, has("v1.0.0"));
    check(session, releases);
    REQUIRE(offered(session, kApp) == version("v1.3.0"));

    // Every one that did not fit is remembered, so that the offer does not
    // go back and forth between two of them.
    session.addUnfit(kApp, version("v1.3.0"));
    CHECK(offered(session, kApp) == version("v1.2.0"));
    const auto unfit = session.addUnfit(kApp, version("v1.2.0"));
    CHECK(std::vector(unfit.begin(), unfit.end()) == std::vector{version("v1.3.0"), version("v1.2.0")});
    CHECK(offered(session, kApp) == version("v1.1.0"));
    CHECK(session.startupOffers() == Mods{kApp});

    SUBCASE("and none is offered when no newer one fits") {
        session.addUnfit(kApp, version("v1.1.0"));
        CHECK_FALSE(offered(session, kApp).has_value());
        CHECK(session.entries()[kApp].unfit == version("v1.3.0"));
        CHECK(session.startupOffers().empty());
    }
    SUBCASE("also in the set of a mod that needs it") {
        session.setInstalled(kApp, std::nullopt);
        CHECK(changes(session.entries()[kAddon].plan) == Versions{{kApp, version("v1.1.0")}, {kAddon, version("v1.0.0")}});
    }
    SUBCASE("but the player can still ask for that very version") {
        const Planned planned = session.planFor(releases[3]);
        REQUIRE(planned.ok());
        CHECK(session.versions(kApp).size() == 3);
        CHECK(session.request(planned.plan));
    }
}

TEST_CASE("a version that needs one that does not fit makes way for an earlier one") {
    Session session(kTrio);
    session.setInstalled(kApp, has("v1.0.0"));
    session.setInstalled(kAddon, has("v1.0.0", {need(kApp, ">=v1.0.0")}));
    std::vector<Package> releases{release(kApp, "v1.2.0"), release(kAddon, "v1.2.0", {need(kApp, ">=v1.2.0")})};

    SUBCASE("when there is an earlier one with a set") {
        releases.push_back(release(kApp, "v1.1.0"));
        releases.push_back(release(kAddon, "v1.1.0", {need(kApp, ">=v1.1.0")}));
        check(session, releases);
        REQUIRE(requestOffer(session, kAddon));
        REQUIRE(session.startNext()->mod == kApp);
        session.addUnfit(kApp, version("v1.2.0"));
        session.finishDownload("It does not fit.");

        CHECK_FALSE(session.canRetry());
        CHECK(offered(session, kAddon) == version("v1.1.0"));
        CHECK(changes(session.entries()[kAddon].plan) == Versions{{kApp, version("v1.1.0")}, {kAddon, version("v1.1.0")}});
        CHECK(session.startupOffers() == Mods{kApp, kAddon});
    }
    SUBCASE("and says why when there is none") {
        check(session, releases);
        session.addUnfit(kApp, version("v1.2.0"));
        CHECK(session.entries()[kAddon].blocked
            == "Addon v1.2.0 needs App v1.2.0 or later, and no such version is available for your game.");
        CHECK(session.startupOffers().empty());
    }
}

TEST_CASE("a set is tried again only when what was asked for may still fit") {
    Session session(kTrio);
    check(session, {release(kApp, "v1.0.0"), release(kApp, "v1.1.0"), release(kAddon, "v1.0.0", {need(kApp, ">=v1.0.0")})});
    CHECK_FALSE(session.canRetry());

    SUBCASE("the package that does not fit was asked for") {
        REQUIRE(requestOffer(session, kApp));
        REQUIRE(session.startNext().has_value());
        session.addUnfit(kApp, version("v1.1.0"));
        session.finishDownload("It does not fit.");
        CHECK_FALSE(session.canRetry());
    }
    SUBCASE("it was brought in, and an earlier one takes its place") {
        REQUIRE(requestOffer(session, kAddon));
        REQUIRE(session.startNext().has_value());
        session.addUnfit(kApp, version("v1.1.0"));
        session.finishDownload("It does not fit.");
        CHECK(session.canRetry());
        CHECK(changes(session.retryPlan().plan) == Versions{{kApp, version("v1.0.0")}, {kAddon, version("v1.0.0")}});
    }
}

TEST_CASE("a disabled mod that a mod needs is found through the ones between them") {
    Session session = trioOnReleases();
    CHECK_FALSE(session.disabledNeed(kAddon).has_value());

    session.setInstalled(kBase, disabled("v1.0.0"));
    CHECK(session.disabledNeed(kAddon) == kBase);
    CHECK(session.disabledNeed(kApp) == kBase);
    CHECK_FALSE(session.disabledNeed(kBase).has_value());

    // Needs that run in a circle end the search too.
    session.setInstalled(kBase, has("v1.0.0", {need(kAddon, ">=v1.0.0")}));
    CHECK_FALSE(session.disabledNeed(kAddon).has_value());
}

TEST_CASE("an offer that is blocked is not brought up, also when the offers before it would unblock it") {
    Session session(kTrio);
    session.setInstalled(kApp, has("v0.3.0"));
    session.setInstalled(kAddon, has("v0.1.0", {need(kApp, ">=v0.1.0")}));
    // The app moves to a major version that the installed add-on does not
    // work with. The add-on's update does, and needs the base.
    check(session, {
        release(kBase, "v0.2.0"), release(kApp, "v1.0.0"), release(kAddon, "v0.2.0", {need(kBase, ">=v0.2.0")}),
    });

    REQUIRE_FALSE(session.entries()[kApp].blocked.empty());
    CHECK(session.startupOffers() == Mods{kBase, kAddon});
}

TEST_CASE("installing a mod replaces a package of it that Geode cannot read") {
    Session session(kMods);
    session.setUnreadable(kMain);
    check(session, {release(kMain, "v1.0.0")});
    REQUIRE(requestOffer(session, kMain));
    REQUIRE(session.startNext().has_value());

    // Geode is asked again when the download has ended.
    session.setUnreadable(kMain);
    CHECK_FALSE(session.withdrawn());
    session.finishDownload(std::nullopt);
    session.finishSet(std::nullopt);

    CHECK(session.entries()[kMain].installed == version("v1.0.0"));
}

TEST_CASE("a set that is withdrawn between two downloads names the uninstalled mod and ends") {
    Session session = trioOnReleases();
    auto releases = trioReleases();
    releases.push_back(release(kBase, "v1.1.0"));
    releases.push_back(release(kApp, "v1.1.0", {need(kBase, ">=v1.1.0")}));
    check(session, releases);
    REQUIRE(requestOffer(session, kApp));
    REQUIRE(download(session) == kBase);

    session.setInstalled(kApp, std::nullopt);
    // The mod layer goes on to the next download, whose end ends the set.
    REQUIRE(session.startNext().has_value());
    session.finishDownload(std::nullopt);

    CHECK_FALSE(session.busy());
    CHECK(session.entries()[kApp].error == "It was uninstalled while it downloaded.");
    CHECK(session.entries()[kBase].error == "App was uninstalled, so nothing was installed.");
}

TEST_CASE("uninstalling a mod of the running set withdraws the whole set") {
    Session session(kTrio);
    session.setInstalled(kBase, has("v1.0.0"));
    session.setInstalled(kApp, has("v1.0.0", {need(kBase, ">=v1.0.0")}));
    check(session, {release(kBase, "v1.1.0"), release(kApp, "v1.1.0", {need(kBase, ">=v1.1.0")})});
    REQUIRE(requestOffer(session, kApp));
    REQUIRE(session.startNext().has_value());

    SUBCASE("the one that is downloading") {
        session.setInstalled(kBase, std::nullopt);
        CHECK(session.withdrawn());

        session.finishDownload(std::nullopt);
        CHECK_FALSE(session.entries()[kBase].installed.has_value());
        CHECK(session.entries()[kBase].activity == Session::Activity::Failed);
        CHECK(session.entries()[kBase].error == "It was uninstalled while it downloaded.");
        CHECK(session.presence(kBase) == Presence::Removed);
        // Nothing of the set is installed without it.
        CHECK(session.entries()[kApp].installed == version("v1.0.0"));
        CHECK(session.entries()[kApp].error == "Base was uninstalled, so nothing was installed.");
        CHECK_FALSE(session.busy());

        SUBCASE("and the next set is its own") {
            REQUIRE(requestOffer(session, kBase));
            CHECK_FALSE(session.withdrawn());
            install(session);
            CHECK(session.entries()[kBase].installed == version("v1.1.0"));
        }
    }
    SUBCASE("one that is waiting") {
        session.setInstalled(kApp, std::nullopt);
        CHECK(session.withdrawn());

        session.finishDownload(std::nullopt);
        CHECK(session.entries()[kBase].installed == version("v1.0.0"));
        CHECK(session.entries()[kApp].activity == Session::Activity::Failed);
        CHECK_FALSE(session.startNext().has_value());
    }
    SUBCASE("one that is downloaded already") {
        session.finishDownload(std::nullopt);
        download(session);
        REQUIRE(session.readyToInstall());
        session.setInstalled(kBase, std::nullopt);

        CHECK(session.finishSet(std::nullopt).empty());
        CHECK(session.entries()[kApp].installed == version("v1.0.0"));
        CHECK_FALSE(session.restartPending());
    }
    SUBCASE("disabling it withdraws nothing") {
        session.setInstalled(kBase, disabled("v1.0.0"));
        CHECK_FALSE(session.withdrawn());

        session.finishDownload(std::nullopt);
        install(session);
        CHECK(session.entries()[kBase].installed == version("v1.1.0"));
    }
    SUBCASE("uninstalling a mod that is not in the set withdraws nothing") {
        session.setInstalled(kAddon, has("v1.0.0"));
        session.setInstalled(kAddon, std::nullopt);
        CHECK_FALSE(session.withdrawn());
    }
}

TEST_CASE("a set is withdrawn only for a mod that Geode had a package of") {
    Session session(kMods);

    SUBCASE("a mod that was never there keeps downloading while Geode reports nothing") {
        session.setInstalled(kMain, std::nullopt);
        check(session, {release(kMain, "v1.0.0")});
        REQUIRE(requestOffer(session, kMain));
        REQUIRE(session.startNext().has_value());

        session.setInstalled(kMain, std::nullopt);
        CHECK_FALSE(session.withdrawn());
    }
    SUBCASE("an unreadable package that is uninstalled withdraws the set") {
        session.setUnreadable(kMain);
        check(session, {release(kMain, "v1.0.0")});
        REQUIRE(requestOffer(session, kMain));
        REQUIRE(session.startNext().has_value());

        session.setInstalled(kMain, std::nullopt);
        CHECK(session.withdrawn());
    }
}

TEST_CASE("a second update of a mod is withdrawn when the mod is uninstalled") {
    Session session(kMods);
    session.setInstalled(kMain, has("v1.0.0"));
    check(session, {release(kMain, "v1.1.0")});
    REQUIRE(requestOffer(session, kMain));
    install(session);
    check(session, {release(kMain, "v1.2.0")});
    REQUIRE(requestOffer(session, kMain));
    REQUIRE(session.startNext().has_value());

    session.setInstalled(kMain, std::nullopt);
    CHECK(session.withdrawn());

    session.finishDownload(std::nullopt);
    CHECK(session.entries()[kMain].activity == Session::Activity::Failed);
    CHECK(session.entries()[kMain].installed == version("v1.1.0"));
}

TEST_CASE("a mod that is taken out while it is up to date is offered in the list at once") {
    Session session(kMods);
    session.setInstalled(kMain, has("v1.0.0"));
    check(session, {release(kMain, "v1.0.0")});
    REQUIRE_FALSE(session.entries()[kMain].offer.has_value());

    session.setInstalled(kMain, std::nullopt);

    CHECK(offered(session, kMain) == version("v1.0.0"));
}

TEST_CASE("a removed mod that is installed again is brought up for updates again") {
    Session session(kMods);
    session.setPresence(kMain, Presence::Removed);
    session.setInstalled(kMain, std::nullopt);
    check(session, {release(kMain, "v1.0.0")});
    REQUIRE(session.startupOffers().empty());

    SUBCASE("from the list") {
        REQUIRE(requestOffer(session, kMain));
        install(session);
        CHECK(session.presence(kMain) == Presence::Installed);
    }
    SUBCASE("by hand") {
        session.setInstalled(kMain, has("v0.9.0"));
        CHECK(session.presence(kMain) == Presence::Installed);
        CHECK(session.startupOffers() == Mods{kMain});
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
    session.setInstalled(kMain, disabled("v1.0.0"));
    check(session, {release(kMain, "v1.1.0")});

    CHECK(session.entries()[kMain].disabled);
    CHECK(session.startupOffers() == Mods{kMain});

    REQUIRE(requestOffer(session, kMain));
    install(session);
    CHECK(session.entries()[kMain].disabled);
}

// Geode keeps reporting the package it loaded when the game started.
TEST_CASE("what Geode reports does not undo a package installed since the game started") {
    Session session(kMods);
    session.setInstalled(kMain, has("v1.0.0"));
    check(session, {release(kMain, "v1.1.0")});
    REQUIRE(requestOffer(session, kMain));
    install(session);

    session.setInstalled(kMain, has("v1.0.0"));
    CHECK(session.entries()[kMain].installed == version("v1.1.0"));
    CHECK_FALSE(session.entries()[kMain].offer.has_value());
    CHECK(session.entries()[kMain].restartPending);

    SUBCASE("its switch in Geode is still followed, and the list shows the change") {
        const unsigned before = session.revision();
        session.setInstalled(kMain, disabled("v1.0.0"));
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

// Geode reports what the package it loaded needs. The package installed since
// then may need something else, and later sets go by that.
TEST_CASE("what a package installed since the game started needs is what its own mod.json said") {
    Session session(kTrio);
    session.setInstalled(kApp, has("v1.1.0"));
    session.setInstalled(kAddon, has("v1.0.0", {need(kApp, ">=v1.0.0")}));
    // Published without what it needs.
    check(session, {release(kApp, "v1.0.0"), release(kApp, "v1.1.0"), release(kAddon, "v1.1.0")});
    REQUIRE(requestOffer(session, kAddon));
    REQUIRE(session.startNext().has_value());
    session.finishDownload(std::nullopt, {need(kApp, ">=v1.1.0")});
    session.finishSet(std::nullopt);
    session.setInstalled(kAddon, has("v1.0.0", {need(kApp, ">=v1.0.0")}));

    // The app cannot go back under the add-on, which has no earlier version.
    CHECK_FALSE(session.planFor(release(kApp, "v1.0.0")).ok());
}

TEST_CASE("a mod whose requirements alone changed is planned with the new ones") {
    Session session(kTrio);
    session.setInstalled(kBase, has("v1.1.0"));
    session.setInstalled(kApp, has("v1.1.0"));
    check(session, {release(kBase, "v1.0.0"), release(kBase, "v1.1.0")});
    REQUIRE(session.planFor(release(kBase, "v1.0.0")).ok());

    session.setInstalled(kApp, has("v1.1.0", {need(kBase, ">=v1.1.0")}));

    CHECK_FALSE(session.planFor(release(kBase, "v1.0.0")).ok());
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
            session.finishCheck(std::vector<Package>{release(kMain, "v1.0.0")});
            CHECK(session.startupQuestion() == Question::Due);

            session.dropStartupQuestion();
            CHECK(session.startupQuestion() == Question::None);
        }
        SUBCASE("it found nothing to bring up") {
            session.finishCheck(std::vector<Package>{release(kExtra, "v1.0.0")});
            CHECK(session.startupQuestion() == Question::None);
        }
        SUBCASE("it failed") {
            session.finishCheck(std::nullopt);
            CHECK(session.startupQuestion() == Question::None);
        }
    }
}

// A later check in the same run, such as the one a change of the betas
// setting makes, is not the one the main menu asks after.
TEST_CASE("the main menu asks only after the check that was made for it") {
    Session session(kMods);
    session.expectStartupQuestion();
    REQUIRE(session.beginCheck());

    SUBCASE("which found nothing to bring up") {
        session.finishCheck(std::vector<Package>{release(kExtra, "v1.0.0")});
    }
    SUBCASE("which failed") {
        session.finishCheck(std::nullopt);
    }

    check(session, {release(kMain, "v1.0.0")});

    CHECK(session.startupOffers() == Mods{kMain});
    CHECK(session.startupQuestion() == Session::StartupQuestion::None);
}

// The player may be elsewhere when the startup check ends, and a change of
// the betas setting makes another check before the main menu can ask.
TEST_CASE("a question that is due stays through a later check that leaves its offers") {
    Session session(kMods);
    session.expectStartupQuestion();
    check(session, {release(kMain, "v1.0.0")});
    REQUIRE(session.startupQuestion() == Session::StartupQuestion::Due);
    REQUIRE(session.beginCheck());
    CHECK(session.startupQuestion() == Session::StartupQuestion::Waiting);

    SUBCASE("which failed: the offers are the ones found before") {
        session.finishCheck(std::nullopt);
        CHECK(session.startupQuestion() == Session::StartupQuestion::Due);
    }
    SUBCASE("which found the same") {
        session.finishCheck(std::vector<Package>{release(kMain, "v1.0.0")});
        CHECK(session.startupQuestion() == Session::StartupQuestion::Due);
    }
    SUBCASE("which found nothing to bring up: the question is gone") {
        session.finishCheck(std::vector<Package>{});
        CHECK(session.startupQuestion() == Session::StartupQuestion::None);
    }
}

TEST_CASE("an answer that no check is waiting for is ignored") {
    Session session(kMods);

    session.finishCheck(std::vector<Package>{release(kMain, "v1.0.0")});

    CHECK(session.check() == Session::Check::NotRun);
    CHECK_FALSE(session.entries()[kMain].offer.has_value());
}

// The list on screen is drawn again only when the revision has changed, and
// it tells the session what Geode has many times a second.
TEST_CASE("telling the session what it knows already does not move the revision") {
    Session session(kMods);
    session.setInstalled(kMain, has("v1.0.0", {need(kExtra, ">=v1.0.0")}));
    session.setInstalled(kExtra, std::nullopt);
    session.setBetas(false);
    const unsigned before = session.revision();

    session.setInstalled(kMain, has("v1.0.0", {need(kExtra, ">=v1.0.0")}));
    session.setInstalled(kExtra, std::nullopt);
    session.setBetas(false);
    CHECK(session.revision() == before);

    session.setInstalled(kMain, disabled("v1.0.0"));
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
    session.finishCheck(std::vector<Package>{release(kMain, "v1.0.0"), release(kExtra, "v1.0.0")});
    CHECK(moved());
    REQUIRE(requestOffer(session, kMain));
    CHECK(moved());
    REQUIRE(session.startNext().has_value());
    CHECK(moved());
    session.finishDownload(std::nullopt);
    CHECK(moved());
    session.finishSet("The package could not be written.");
    CHECK(moved());
    session.decline(session.startupPlan().plan);
    CHECK(moved());
    session.setBetas(true);
    CHECK(moved());
}

// --- Sets between mods that need each other ---

TEST_CASE("an update brings in the versions of the other mods it needs, and says so before it happens") {
    Session session = trioOnReleases();
    check(session, {
        release(kBase, "v1.1.0"),
        release(kApp, "v1.1.0", {need(kBase, ">=v1.1.0")}),
        release(kAddon, "v1.1.0", {need(kApp, ">=v1.1.0")}),
    });

    // The add-on's update is a set of all three.
    CHECK(changes(session.entries()[kAddon].plan) == Versions{{kBase, version("v1.1.0")}, {kApp, version("v1.1.0")}, {kAddon, version("v1.1.0")}});
    // The base's is the base alone.
    CHECK(changes(session.entries()[kBase].plan) == Versions{{kBase, version("v1.1.0")}});

    REQUIRE(requestOffer(session, kAddon));
    install(session);
    for (const std::size_t mod : {kBase, kApp, kAddon}) {
        CHECK(session.entries()[mod].installed == version("v1.1.0"));
        CHECK(session.entries()[mod].restartPending);
    }
}

TEST_CASE("an offer that needs a version that is not published is blocked, and not brought up") {
    Session session = trioOnReleases();

    SUBCASE("the base it needs is published") {
        check(session, {release(kBase, "v1.1.0"), release(kApp, "v1.1.0", {need(kBase, ">=v1.1.0")})});
        CHECK(session.entries()[kApp].blocked.empty());
        CHECK(session.startupOffers() == Mods{kBase, kApp});
    }
    SUBCASE("the base it needs is not") {
        check(session, {release(kApp, "v1.1.0", {need(kBase, ">=v1.1.0")})});
        CHECK(offered(session, kApp) == version("v1.1.0"));
        CHECK(session.entries()[kApp].blocked == "App v1.1.0 needs Base v1.1.0 or later, and no such version is available for your game.");
        CHECK(session.entries()[kApp].plan.changes.empty());
        CHECK(session.startupOffers().empty());
        CHECK_FALSE(requestOffer(session, kApp));
    }
}

TEST_CASE("the startup offers are installed as one set") {
    Session session = trioOnReleases();
    session.expectStartupQuestion();
    check(session, {
        release(kBase, "v1.1.0"),
        release(kApp, "v1.1.0", {need(kBase, ">=v1.1.0")}),
        release(kAddon, "v1.1.0", {need(kApp, ">=v1.1.0")}),
    });
    REQUIRE(session.startupQuestion() == Session::StartupQuestion::Due);

    const Planned planned = session.startupPlan();

    REQUIRE(planned.ok());
    CHECK(changes(planned.plan) == Versions{{kBase, version("v1.1.0")}, {kApp, version("v1.1.0")}, {kAddon, version("v1.1.0")}});
    REQUIRE(session.request(planned.plan));
    install(session);
    CHECK(session.startupOffers().empty());
}

// The add-on reaches a player only by their own choice.
TEST_CASE("the game does not bring up a set that installs a mod the player does not have") {
    Session session(kTrio);
    session.setInstalled(kBase, has("v1.0.0"));
    const std::vector<Package> releases = {
        release(kBase, "v1.0.0"),
        release(kApp, "v1.1.0", {need(kBase, ">=v1.0.0")}),
        release(kAddon, "v1.1.0", {need(kApp, ">=v1.1.0")}),
    };

    SUBCASE("a mod that is installed by default is brought up while it was never there") {
        check(session, releases);
        CHECK(session.startupOffers() == Mods{kApp});
    }
    SUBCASE("an installed mod whose update needs a mod the player removed is not") {
        session.setInstalled(kAddon, has("v1.0.0", {need(kApp, ">=v1.0.0")}));
        session.setPresence(kApp, Presence::Removed);
        check(session, releases);
        CHECK(session.startupOffers().empty());
        // The list still has it, and shows the app as part of the set.
        CHECK(changes(session.entries()[kAddon].plan) == Versions{{kApp, version("v1.1.0")}, {kAddon, version("v1.1.0")}});
    }
}

// --- Going back ---

TEST_CASE("every other published version of a mod can be asked for, newest first") {
    Session session(kMods);
    session.setInstalled(kMain, has("v1.1.0"));
    check(session, {release(kMain, "v1.0.0"), release(kMain, "v1.2.0"), release(kMain, "v1.1.0"), release(kExtra, "v3.0.0")});

    const auto versions = session.versions(kMain);

    REQUIRE(versions.size() == 2);
    CHECK(versions[0].version == version("v1.2.0"));
    CHECK(versions[1].version == version("v1.0.0"));
}

TEST_CASE("going back installs the earlier version, and the version left is not brought up again") {
    Session session(kMods);
    session.setInstalled(kMain, has("v1.1.0"));
    const std::vector<Package> releases = {release(kMain, "v1.0.0"), release(kMain, "v1.1.0")};
    check(session, releases);
    const Planned back = session.planFor(releases[0]);
    REQUIRE(back.ok());
    CHECK(back.plan.goesBack());
    REQUIRE(session.request(back.plan));

    const auto declined = install(session);

    CHECK(session.entries()[kMain].installed == version("v1.0.0"));
    // What to remember: the version that was left.
    CHECK(declined == Versions{{kMain, version("v1.1.0")}});
    // It stays in the list, and the game does not bring it up.
    CHECK(offered(session, kMain) == version("v1.1.0"));
    CHECK(session.startupOffers().empty());

    SUBCASE("a newer version is brought up") {
        check(session, {release(kMain, "v1.0.0"), release(kMain, "v1.1.0"), release(kMain, "v1.2.0")});
        CHECK(session.startupOffers() == Mods{kMain});
    }
}

// One version is remembered for a mod: the newest one the player turned down
// or went back from, which is the one that would be offered.
TEST_CASE("going back again does not bring up a newer version that was left or declined before") {
    Session session(kMods);
    const std::vector<Package> releases = {release(kMain, "v1.0.0"), release(kMain, "v1.1.0"), release(kMain, "v1.2.0")};
    const auto goBack = [&](const Package& to) {
        const Planned planned = session.planFor(to);
        REQUIRE(planned.ok());
        REQUIRE(session.request(planned.plan));
        return install(session);
    };

    SUBCASE("it was left by an earlier step back") {
        session.setInstalled(kMain, has("v1.2.0"));
        check(session, releases);
        CHECK(goBack(releases[1]) == Versions{{kMain, version("v1.2.0")}});
        CHECK(goBack(releases[0]) == Versions{{kMain, version("v1.2.0")}});
    }
    SUBCASE("it was turned down") {
        session.setInstalled(kMain, has("v1.1.0"));
        session.setDeclined(kMain, version("v1.2.0"));
        check(session, releases);
        CHECK(goBack(releases[0]) == Versions{{kMain, version("v1.2.0")}});
    }

    CHECK(session.entries()[kMain].installed == version("v1.0.0"));
    CHECK(offered(session, kMain) == version("v1.2.0"));
    CHECK(session.startupOffers().empty());
}

// Which of the two is offered changes with the betas setting, and with
// whether the beta list could be read. Both stay declined.
TEST_CASE("a release and a beta that were declined are remembered apart") {
    Session session(kMods);
    session.setInstalled(kMain, has("v1.2.0"));
    session.setDeclined(kMain, version("v1.2.1-beta.57"));
    const std::vector<Package> releases = {release(kMain, "v1.1.0"), release(kMain, "v1.2.0")};
    check(session, releases, std::vector<Package>{beta(kMain, "v1.2.1-beta.57")});
    const Planned back = session.planFor(releases[0]);
    REQUIRE(back.ok());
    REQUIRE(session.request(back.plan));

    // Betas are off: the release that is left is the one offered.
    CHECK(install(session) == Versions{{kMain, version("v1.2.0")}});
    CHECK(offered(session, kMain) == version("v1.2.0"));
    CHECK(session.startupOffers().empty());

    session.setBetas(true);
    CHECK(offered(session, kMain) == version("v1.2.1-beta.57"));
    CHECK(session.startupOffers().empty());

    SUBCASE("a newer beta is brought up") {
        check(session, releases, std::vector<Package>{beta(kMain, "v1.2.1-beta.58")});
        CHECK(session.startupOffers() == Mods{kMain});
    }
    SUBCASE("a beta that is turned down leaves the release declined") {
        check(session, releases, std::vector<Package>{beta(kMain, "v1.2.1-beta.58")});
        CHECK(session.decline(session.startupPlan().plan) == Versions{{kMain, version("v1.2.1-beta.58")}});
        session.setBetas(false);
        CHECK(offered(session, kMain) == version("v1.2.0"));
        CHECK(session.startupOffers().empty());
    }
}

TEST_CASE("an update leaves nothing to remember as declined") {
    Session session(kMods);
    session.setInstalled(kMain, has("v1.0.0"));
    check(session, {release(kMain, "v1.1.0")});
    REQUIRE(requestOffer(session, kMain));

    CHECK(install(session).empty());
}

TEST_CASE("going back with a mod takes the mods that need the newer version back with it") {
    Session session(kTrio);
    session.setInstalled(kBase, has("v1.1.0"));
    session.setInstalled(kApp, has("v1.1.0", {need(kBase, ">=v1.1.0")}));
    session.setInstalled(kAddon, has("v1.1.0", {need(kApp, ">=v1.1.0")}));
    std::vector<Package> releases = trioReleases();
    releases.push_back(release(kBase, "v1.1.0"));
    releases.push_back(release(kApp, "v1.1.0", {need(kBase, ">=v1.1.0")}));
    releases.push_back(release(kAddon, "v1.1.0", {need(kApp, ">=v1.1.0")}));
    check(session, releases);

    const Planned back = session.planFor(releases[1]);

    REQUIRE(back.ok());
    CHECK(changes(back.plan) == Versions{{kApp, version("v1.0.0")}, {kAddon, version("v1.0.0")}});
    REQUIRE(session.request(back.plan));
    CHECK(install(session) == Versions{{kApp, version("v1.1.0")}, {kAddon, version("v1.1.0")}});
    CHECK(session.entries()[kBase].installed == version("v1.1.0"));
}

// --- Betas ---

TEST_CASE("betas are offered only while betas are on") {
    Session session = trioOnReleases();

    SUBCASE("off: the beta set is not offered, even when it was read") {
        check(session, trioReleases(), trioBetas());
        for (const std::size_t mod : {kBase, kApp, kAddon}) CHECK_FALSE(offered(session, mod));
        CHECK(session.versions(kApp).empty());
    }
    SUBCASE("on: every mod's beta is offered") {
        session.setBetas(true);
        check(session, trioReleases(), trioBetas());
        for (const std::size_t mod : {kBase, kApp, kAddon}) CHECK(offered(session, mod) == version("v1.0.1-beta.57"));
    }
    SUBCASE("turned on after the check: what was read is offered at once") {
        check(session, trioReleases(), trioBetas());
        session.setBetas(true);
        CHECK(offered(session, kApp) == version("v1.0.1-beta.57"));
    }
}

TEST_CASE("with betas on, the installed mods are updated to the beta set together") {
    Session session = trioOnReleases();
    session.setBetas(true);
    session.expectStartupQuestion();
    check(session, trioReleases(), trioBetas());

    // A beta needs the others from its own build, so one mod's beta is a set.
    CHECK(changes(session.entries()[kApp].plan) == Versions{{kBase, version("v1.0.1-beta.57")}, {kApp, version("v1.0.1-beta.57")}});

    REQUIRE(session.startupQuestion() == Session::StartupQuestion::Due);
    const Planned planned = session.startupPlan();
    REQUIRE(planned.ok());
    REQUIRE(session.request(planned.plan));
    install(session);
    for (const std::size_t mod : {kBase, kApp, kAddon}) {
        CHECK(session.entries()[mod].installed == version("v1.0.1-beta.57"));
    }

    SUBCASE("and to the next beta set after it") {
        check(session, trioReleases(), trioBetas("58"));
        CHECK(session.startupOffers() == Mods{kBase, kApp, kAddon});
        CHECK(offered(session, kAddon) == version("v1.0.1-beta.58"));
    }
    SUBCASE("the same beta set offers nothing") {
        check(session, trioReleases(), trioBetas());
        CHECK(session.startupOffers().empty());
    }
}

TEST_CASE("the beta set does not add a mod the player has not installed") {
    Session session(kTrio);
    session.setInstalled(kBase, has("v1.0.0"));
    session.setInstalled(kApp, has("v1.0.0", {need(kBase, ">=v1.0.0")}));
    session.setBetas(true);
    check(session, trioReleases(), trioBetas());

    CHECK(session.startupOffers() == Mods{kBase, kApp});
    const Planned planned = session.startupPlan();
    REQUIRE(planned.ok());
    CHECK(planned.plan.changeOf(kAddon) == nullptr);
    // It is in the list for the player to ask for.
    CHECK(offered(session, kAddon) == version("v1.0.1-beta.57"));
}

TEST_CASE("a release that is newer than the beta set is offered while betas are on") {
    Session session = trioOnReleases();
    session.setBetas(true);
    std::vector<Package> releases = trioReleases();
    releases.push_back(release(kBase, "v1.0.1"));

    check(session, releases, trioBetas());

    CHECK(offered(session, kBase) == version("v1.0.1"));
    CHECK(session.entries()[kBase].offer->source == Package::Source::Release);
}

// Betas are on and their list did not arrive, or could not be used.
TEST_CASE("without a beta list the releases stand alone, and nothing goes back") {
    Session session(kTrio);
    session.setInstalled(kBase, has("v1.0.1-beta.57"));
    session.setInstalled(kApp, has("v1.0.1-beta.57", {need(kBase, ">=v1.0.1-beta.57")}));
    session.setBetas(true);
    session.expectStartupQuestion();

    check(session, trioReleases(), std::nullopt);

    CHECK(session.check() == Session::Check::Done);
    CHECK_FALSE(offered(session, kBase));
    CHECK_FALSE(offered(session, kApp));
    CHECK(session.startupQuestion() == Session::StartupQuestion::None);

    SUBCASE("a release that is newer than the installed beta is still offered") {
        std::vector<Package> releases = trioReleases();
        releases.push_back(release(kBase, "v1.0.1"));
        check(session, releases, std::nullopt);
        CHECK(offered(session, kBase) == version("v1.0.1"));
    }
}

TEST_CASE("turning betas off offers the way back to the newest releases") {
    Session session(kTrio);
    session.setInstalled(kBase, has("v1.0.1-beta.57"));
    session.setInstalled(kApp, has("v1.0.1-beta.57", {need(kBase, ">=v1.0.1-beta.57")}));
    session.setInstalled(kAddon, has("v1.0.1-beta.57", {need(kApp, ">=v1.0.1-beta.57")}));
    session.setBetas(true);
    check(session, trioReleases(), trioBetas());
    REQUIRE(session.startupOffers().empty());

    session.setBetas(false);
    session.expectStartupQuestion();

    for (const std::size_t mod : {kBase, kApp, kAddon}) CHECK(offered(session, mod) == version("v1.0.0"));
    // The base's way back takes the app, and the app's the add-on: each needs
    // the beta of the one before.
    CHECK(changes(session.entries()[kBase].plan) == Versions{{kBase, version("v1.0.0")}, {kApp, version("v1.0.0")}, {kAddon, version("v1.0.0")}});
    CHECK(changes(session.entries()[kAddon].plan) == Versions{{kAddon, version("v1.0.0")}});

    REQUIRE(session.startupQuestion() == Session::StartupQuestion::Due);
    const Planned planned = session.startupPlan();
    REQUIRE(planned.ok());
    CHECK(planned.plan.goesBack());
    REQUIRE(session.request(planned.plan));
    const auto declined = install(session);

    for (const std::size_t mod : {kBase, kApp, kAddon}) CHECK(session.entries()[mod].installed == version("v1.0.0"));
    CHECK(declined.size() == 3);
    CHECK(session.startupOffers().empty());
}

TEST_CASE("declining the way back keeps the beta and stops the question") {
    Session session(kMods);
    session.setInstalled(kMain, has("v1.0.1-beta.57"));
    check(session, {release(kMain, "v1.0.0")});
    REQUIRE(session.startupOffers() == Mods{kMain});

    const auto declined = session.decline(session.startupPlan().plan);

    CHECK(declined == Versions{{kMain, version("v1.0.0")}});
    CHECK(session.startupOffers().empty());
    CHECK(offered(session, kMain) == version("v1.0.0"));
}

TEST_CASE("a mod with no release keeps its beta when betas are turned off") {
    Session session(kTrio);
    session.setInstalled(kBase, has("v1.0.1-beta.57"));
    session.setInstalled(kApp, has("v1.0.1-beta.57", {need(kBase, ">=v1.0.1-beta.57")}));
    session.setInstalled(kAddon, has("v0.1.0-beta.57", {need(kApp, ">=v1.0.1-beta.57")}));
    // The add-on was never released.
    const std::vector<Package> releases = {release(kBase, "v1.0.0"), release(kApp, "v1.0.0", {need(kBase, ">=v1.0.0")})};

    check(session, releases);

    CHECK_FALSE(offered(session, kAddon));

    SUBCASE("a mod it needs cannot go back under it") {
        CHECK(offered(session, kApp) == version("v1.0.0"));
        CHECK(
            session.entries()[kApp].blocked
            == "Addon v0.1.0-beta.57 needs App v1.0.1-beta.57 or later, and no earlier version of Addon works with "
               "App v1.0.0. Uninstall Addon in Geode first."
        );
        CHECK(session.startupOffers().empty());
    }
    SUBCASE("once it is uninstalled, the others go back") {
        session.setInstalled(kAddon, std::nullopt);
        CHECK(session.entries()[kApp].blocked.empty());
        CHECK(session.startupOffers() == Mods{kBase, kApp});
    }
}

TEST_CASE("a release replaces the beta that led to it") {
    Session session(kMods);
    session.setInstalled(kMain, has("v1.1.0-beta.57"));

    SUBCASE("betas off") {
        check(session, {release(kMain, "v1.0.0"), release(kMain, "v1.1.0")});
        CHECK(offered(session, kMain) == version("v1.1.0"));
    }
    SUBCASE("betas on") {
        session.setBetas(true);
        check(session, {release(kMain, "v1.0.0"), release(kMain, "v1.1.0")}, std::vector<Package>{beta(kMain, "v1.1.0-beta.57")});
        CHECK(offered(session, kMain) == version("v1.1.0"));
    }
}

// Nothing is asked of the beta site while betas are off.
TEST_CASE("turning betas off ends a running set that has a beta in it") {
    Session session(kMods);
    session.setInstalled(kMain, has("v1.0.0"));
    session.setBetas(true);

    SUBCASE("a beta") {
        check(session, {release(kMain, "v1.0.0")}, std::vector<Package>{beta(kMain, "v1.0.1-beta.57")});
        REQUIRE(requestOffer(session, kMain));
        REQUIRE(session.startNext().has_value());

        session.setBetas(false);

        CHECK_FALSE(session.busy());
        CHECK(session.entries()[kMain].activity == Session::Activity::None);
        CHECK_FALSE(session.entries()[kMain].target);
        // It did not fail, so there is nothing to try again.
        CHECK_FALSE(session.retryPlan().ok());
        // The answer to the download that was running changes nothing.
        session.finishDownload(std::nullopt);
        CHECK(session.finishSet(std::nullopt).empty());
        CHECK(session.entries()[kMain].installed == version("v1.0.0"));
        CHECK_FALSE(session.restartPending());
    }
    SUBCASE("a set of releases goes on") {
        check(session, {release(kMain, "v1.1.0")}, std::vector<Package>{beta(kMain, "v1.0.1-beta.57")});
        REQUIRE(requestOffer(session, kMain));
        REQUIRE(session.startNext().has_value());

        session.setBetas(false);

        REQUIRE(session.busy());
        session.finishDownload(std::nullopt);
        session.finishSet(std::nullopt);
        CHECK(session.entries()[kMain].installed == version("v1.1.0"));
    }
}

TEST_CASE("a set with a beta in it is not started while betas are off") {
    Session session(kMods);
    session.setBetas(true);
    check(session, {release(kMain, "v1.0.0")}, std::vector<Package>{beta(kMain, "v1.0.1-beta.57")});
    const Plan seen = session.entries()[kMain].plan;
    REQUIRE(seen.changes.size() == 1);

    SUBCASE("betas were turned off since the player saw it") {
        session.setBetas(false);
        CHECK_FALSE(session.request(seen));
        CHECK_FALSE(session.busy());
    }
    SUBCASE("betas are on") {
        CHECK(session.request(seen));
    }
}

// The mods folder holds a set that Geode loads after each package: see
// placingOrder.
TEST_CASE("the packages of a set come in the order to put them in place") {
    const auto order = [](Session& session) {
        Mods mods;
        while (!session.readyToInstall()) mods.push_back(download(session));
        return mods;
    };

    SUBCASE("moving up, a mod comes after the mods it needs") {
        Session session = trioOnReleases();
        session.setBetas(true);
        check(session, trioReleases(), trioBetas());
        REQUIRE(requestOffer(session, kAddon));
        CHECK(order(session) == Mods{kBase, kApp, kAddon});
    }
    SUBCASE("going back, it comes before them") {
        Session session(kTrio);
        session.setInstalled(kBase, has("v1.0.1-beta.57"));
        session.setInstalled(kApp, has("v1.0.1-beta.57", {need(kBase, ">=v1.0.1-beta.57")}));
        session.setInstalled(kAddon, has("v1.0.1-beta.57", {need(kApp, ">=v1.0.1-beta.57")}));
        check(session, trioReleases());
        REQUIRE(requestOffer(session, kBase));
        CHECK(order(session) == Mods{kAddon, kApp, kBase});
    }
}
