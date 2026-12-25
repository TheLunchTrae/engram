#include "installer/text.hpp"

#include "installer/packages.hpp"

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
    {"extra", "dev.extra", "Extra", true},
};

Version version(const char* text) {
    const auto parsed = Version::parse(text);
    REQUIRE_MESSAGE(parsed.has_value(), text);
    return *parsed;
}

Package release(std::size_t mod, const char* versionText, std::vector<Need> needs = {}) {
    Package made;
    made.mod = mod;
    made.version = version(versionText);
    made.source = Package::Source::Release;
    made.location = std::string(kMods[mod].slug) + "-" + versionText;
    made.sha256 = std::string(64, 'a');
    made.size = 1000;
    made.needs = std::move(needs);
    return made;
}

Need needsMain(const char* requirement) {
    return {kMain, *Requirement::parse(requirement)};
}

void check(Session& session, std::vector<Package> releases) {
    REQUIRE(session.beginCheck());
    session.finishCheck(std::move(releases));
}

// A session that found v1.1.0 of both mods, with v1.0.0 of the second one
// installed.
Session found() {
    Session session(kMods);
    session.setInstalled(kExtra, Installed{version("v1.0.0"), true, {}});
    check(session, {release(kMain, "v1.1.0"), release(kExtra, "v1.1.0")});
    return session;
}

// A session where the second mod's update needs the first one's.
Session foundSet() {
    Session session(kMods);
    session.setInstalled(kMain, Installed{version("v1.0.0"), true, {}});
    session.setInstalled(kExtra, Installed{version("v1.0.0"), true, {needsMain(">=v1.0.0")}});
    check(session, {
        release(kMain, "v1.0.0"),
        release(kMain, "v1.1.0"),
        release(kExtra, "v1.0.0", {needsMain(">=v1.0.0")}),
        release(kExtra, "v1.1.0", {needsMain(">=v1.1.0")}),
    });
    return session;
}

void install(Session& session) {
    while (!session.readyToInstall()) {
        const auto next = session.startNext();
        REQUIRE(next.has_value());
        session.finishDownload(std::nullopt, next->package.needs);
    }
    session.finishSet(std::nullopt);
}

} // namespace

TEST_CASE("a mod at rest says what is installed and what is available") {
    Session session(kMods);
    session.setInstalled(kExtra, Installed{version("v1.0.0"), true, {}});

    SUBCASE("before anything is found") {
        CHECK(statusText(session, kMain, 0) == "Not installed");
        CHECK(statusText(session, kExtra, 0) == "v1.0.0 installed");
        CHECK(actionText(session, kMain).empty());
        CHECK(actionText(session, kExtra).empty());
    }
    SUBCASE("with an offer") {
        session = found();
        CHECK(statusText(session, kMain, 0) == "Not installed, v1.1.0 available");
        CHECK(statusText(session, kExtra, 0) == "v1.0.0 installed, v1.1.0 available");
        CHECK(actionText(session, kMain) == "Install");
        CHECK(actionText(session, kExtra) == "Update");
    }
}

TEST_CASE("the mods of a running set say where they are, and no mod has a button") {
    Session session = foundSet();
    REQUIRE(session.request(session.entries()[kExtra].plan));

    CHECK(statusText(session, kMain, 0) == "Waiting to download v1.1.0");
    CHECK(actionText(session, kMain).empty());

    REQUIRE(session.startNext().has_value());
    CHECK(statusText(session, kMain, 40) == "Downloading v1.1.0 (40%)");
    CHECK(statusText(session, kExtra, 40) == "Waiting to download v1.1.0");

    session.finishDownload(std::nullopt);
    REQUIRE(session.startNext().has_value());
    CHECK(statusText(session, kMain, 70) == "Downloaded v1.1.0. Waiting for the rest.");
    CHECK(statusText(session, kExtra, 70) == "Downloading v1.1.0 (70%)");
    CHECK(actionText(session, kMain).empty());
    CHECK(actionText(session, kExtra).empty());
}

TEST_CASE("an installed package asks for a restart") {
    Session session = found();
    REQUIRE(session.request(session.entries()[kExtra].plan));
    install(session);

    CHECK(statusText(session, kExtra, 0) == "v1.1.0 installed. Restart the game to load it.");
    CHECK(actionText(session, kExtra).empty());
}

TEST_CASE("a disabled mod says so, and an update leaves it disabled") {
    Session session = found();
    session.setInstalled(kExtra, Installed{version("v1.0.0"), false, {}});

    CHECK(statusText(session, kExtra, 0) == "v1.0.0 installed (disabled), v1.1.0 available");
    CHECK(startupOfferText(session) == "Main v1.1.0 is ready to install.\nExtra v1.1.0 is available. You have v1.0.0, which is disabled.");

    REQUIRE(session.request(session.entries()[kExtra].plan));
    install(session);
    CHECK(statusText(session, kExtra, 0) == "v1.1.0 installed. It stays disabled until you enable it.");

    session.setInstalled(kExtra, Installed{version("v1.0.0"), true, {}});
    CHECK(statusText(session, kExtra, 0) == "v1.1.0 installed. Restart the game to load it.");
}

TEST_CASE("an installed package that needs a disabled mod says to enable that one") {
    Session session(kMods);
    session.setInstalled(kMain, Installed{version("v1.0.0"), false, {}});
    check(session, {release(kExtra, "v1.0.0", {needsMain(">=v1.0.0")})});
    REQUIRE(session.request(session.entries()[kExtra].plan));
    install(session);

    CHECK(statusText(session, kExtra, 0) == "v1.0.0 installed. Enable Main to load it.");

    session.setInstalled(kMain, Installed{version("v1.0.0"), true, {}});
    CHECK(statusText(session, kExtra, 0) == "v1.0.0 installed. Restart the game to load it.");
}

TEST_CASE("a mod whose only new version does not fit says so") {
    Session session = found();
    session.addUnfit(kMain, version("v1.1.0"));
    session.addUnfit(kExtra, version("v1.1.0"));

    CHECK(statusText(session, kMain, 0) == "Not installed. v1.1.0 is made for another version of the game or of Geode.");
    CHECK(statusText(session, kExtra, 0) == "v1.0.0 installed. v1.1.0 is made for another version of the game or of Geode.");
    CHECK(actionText(session, kExtra).empty());
}

TEST_CASE("after a version that does not fit, the button installs the one that takes its place") {
    Session session(kMods);
    session.setInstalled(kMain, Installed{version("v1.0.0"), true, {}});
    check(session, {release(kMain, "v1.1.0"), release(kMain, "v1.2.0")});
    REQUIRE(session.request(session.entries()[kMain].plan));
    REQUIRE(session.startNext().has_value());
    session.addUnfit(kMain, version("v1.2.0"));
    session.finishDownload(unfitText());

    CHECK(
        statusText(session, kMain, 0)
        == "Could not install v1.2.0. It is made for another version of the game or of Geode. v1.1.0 is available."
    );
    CHECK(actionText(session, kMain) == "Update");
}

TEST_CASE("a disabled mod with nothing new says only that") {
    Session session(kMods);
    session.setInstalled(kExtra, Installed{version("v1.0.0"), false, {}});

    CHECK(statusText(session, kExtra, 0) == "v1.0.0 installed (disabled)");
}

TEST_CASE("a failed install says why and can be tried again") {
    Session session = found();
    REQUIRE(session.request(session.entries()[kMain].plan));
    REQUIRE(session.startNext().has_value());
    session.finishDownload("The download does not match the published checksum.");

    CHECK(statusText(session, kMain, 0) == "Could not install v1.1.0. The download does not match the published checksum.");
    CHECK(actionText(session, kMain) == "Try again");
    // The mod that was not part of the set keeps its own button.
    CHECK(actionText(session, kExtra) == "Update");
}

TEST_CASE("the startup offer names each mod, its version and what it replaces") {
    const Session session = found();

    CHECK(startupOfferText(session) == "Main v1.1.0 is ready to install.\nExtra v1.1.0 is available. You have v1.0.0.");
}

TEST_CASE("a set says every change before it happens") {
    const Session session = foundSet();
    const Plan& plan = session.entries()[kExtra].plan;

    CHECK(planText(session, plan) == "Main will be updated from v1.0.0 to v1.1.0.\nExtra will be updated from v1.0.0 to v1.1.0.");
}

TEST_CASE("a set that installs a mod says so") {
    Session session(kMods);
    check(session, {release(kMain, "v1.1.0"), release(kExtra, "v1.1.0", {needsMain(">=v1.1.0")})});

    CHECK(planText(session, session.entries()[kExtra].plan) == "Main v1.1.0 will be installed.\nExtra v1.1.0 will be installed.");
}

TEST_CASE("a set that goes back says so, and warns about what was saved since") {
    Session session = foundSet();
    REQUIRE(session.request(session.entries()[kExtra].plan));
    install(session);
    const Planned back = session.planFor(release(kMain, "v1.0.0"));
    REQUIRE(back.ok());

    CHECK(
        planText(session, back.plan)
        == "Main will go back from v1.1.0 to v1.0.0.\nExtra will go back from v1.1.0 to v1.0.0.\n"
           "An earlier version may not read everything a newer one saved."
    );
}

// The player is asked before anything they did not point at changes, and
// before any step back.
TEST_CASE("a set is confirmed first when it changes more than the mod asked for, or goes back") {
    const Session session = foundSet();

    SUBCASE("one mod, forward: not asked") {
        CHECK_FALSE(asksFirst(session.entries()[kMain].plan));
    }
    SUBCASE("two mods: asked") {
        CHECK(asksFirst(session.entries()[kExtra].plan));
    }
    SUBCASE("one mod, back: asked") {
        Session installed(kMods);
        installed.setInstalled(kMain, Installed{version("v1.1.0"), true, {}});
        check(installed, {release(kMain, "v1.0.0"), release(kMain, "v1.1.0")});
        const Planned back = installed.planFor(release(kMain, "v1.0.0"));
        REQUIRE(back.ok());
        REQUIRE(back.plan.changes.size() == 1);
        CHECK(asksFirst(back.plan));
    }
}

TEST_CASE("an earlier version is gone back to, and a later one updated to") {
    Session session(kMods);
    session.setInstalled(kMain, Installed{version("v1.1.0"), true, {}});
    check(session, {release(kMain, "v1.0.0"), release(kMain, "v1.2.0"), release(kExtra, "v1.0.0")});

    CHECK(versionActionText(session, release(kMain, "v1.0.0")) == "Go back");
    CHECK(versionActionText(session, release(kMain, "v1.2.0")) == "Update");
    CHECK(versionActionText(session, release(kExtra, "v1.0.0")) == "Install");
}

TEST_CASE("a beta that is installed while betas are off says where its mod can go") {
    Session session(kMods);
    session.setInstalled(kMain, Installed{version("v1.0.1-beta.57"), true, {}});

    SUBCASE("to its newest release") {
        check(session, {release(kMain, "v1.0.0")});
        CHECK(statusText(session, kMain, 0) == "v1.0.1-beta.57 installed. Latest release: v1.0.0");
        CHECK(actionText(session, kMain) == "Go back");
        CHECK(
            startupOfferText(session)
            == "Main v1.0.0 is the version to go back to. You have v1.0.1-beta.57.\n"
               "An earlier version may not read everything a newer one saved."
        );
    }
    SUBCASE("nowhere, when it has no release") {
        check(session, {});
        CHECK(statusText(session, kMain, 0) == "v1.0.1-beta.57 installed. No release to go back to.");
        CHECK(actionText(session, kMain).empty());
    }
    SUBCASE("and with betas on it says only what is installed") {
        session.setBetas(true);
        check(session, {});
        CHECK(statusText(session, kMain, 0) == "v1.0.1-beta.57 installed");
    }
}

TEST_CASE("a failed request is explained by its status and by who was asked") {
    using Source = Package::Source;
    CHECK(requestErrorText(Source::Release, -1) == "No answer came. Check the connection.");
    CHECK(requestErrorText(Source::Release, 403) == "GitHub is limiting requests from this network. Try again later.");
    CHECK(requestErrorText(Source::Release, 429) == requestErrorText(Source::Release, 403));
    CHECK(requestErrorText(Source::Beta, 403) == "The beta site is limiting requests from this network. Try again later.");
    CHECK(requestErrorText(Source::Release, 404) == "The file was not found.");
    CHECK(requestErrorText(Source::Beta, 500) == "The server answered with error 500.");
}

TEST_CASE("GitHub's \"not found\" for a build record reads as its empty list does, and any other failure as GitHub's") {
    const auto noRecord = buildRecordProblem(R"({"attestations": []})");
    REQUIRE(noRecord.has_value());

    CHECK(buildRecordErrorText(404) == *noRecord);
    CHECK(buildRecordErrorText(403) == requestErrorText(Package::Source::Release, 403));
    CHECK(buildRecordErrorText(-1) == requestErrorText(Package::Source::Release, -1));
}
