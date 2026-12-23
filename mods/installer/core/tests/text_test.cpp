#include "installer/text.hpp"

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace installer;

namespace {

constexpr std::size_t kMain = 0;
constexpr std::size_t kExtra = 1;
constexpr ManagedMod kMods[] = {
    {"main", "dev.main", "Main", true},
    {"extra", "dev.extra", "Extra", true},
};

Release release(std::size_t mod, const char* versionText) {
    Release made;
    made.mod = mod;
    made.version = *Version::parse(versionText);
    made.tag = std::string(kMods[mod].slug) + "-" + versionText;
    return made;
}

// A session that found v1.1.0 of both mods, with v1.0.0 of the second one
// installed.
Session found() {
    Session session(kMods);
    session.setInstalled(kExtra, Installed{*Version::parse("v1.0.0")});
    REQUIRE(session.beginCheck());
    session.finishCheck(std::vector<Release>{release(kMain, "v1.1.0"), release(kExtra, "v1.1.0")});
    return session;
}

std::string status(const Session& session, std::size_t mod, int percent = 0) {
    return statusText(session.entries()[mod], percent);
}

std::string action(const Session& session, std::size_t mod) {
    return actionText(session.entries()[mod]);
}

} // namespace

TEST_CASE("a mod at rest says what is installed and what is available") {
    Session session(kMods);
    session.setInstalled(kExtra, Installed{*Version::parse("v1.0.0")});

    SUBCASE("before anything is found") {
        CHECK(status(session, kMain) == "Not installed");
        CHECK(status(session, kExtra) == "v1.0.0 installed");
        CHECK(action(session, kMain).empty());
        CHECK(action(session, kExtra).empty());
    }
    SUBCASE("with an offer") {
        session = found();
        CHECK(status(session, kMain) == "Not installed, v1.1.0 available");
        CHECK(status(session, kExtra) == "v1.0.0 installed, v1.1.0 available");
        CHECK(action(session, kMain) == "Install");
        CHECK(action(session, kExtra) == "Update");
    }
}

TEST_CASE("a mod on its way says where it is and has no button") {
    Session session = found();
    REQUIRE(session.request(kMain));
    REQUIRE(session.request(kExtra));
    REQUIRE(session.startNext() == kMain);

    CHECK(status(session, kMain, 40) == "Downloading v1.1.0 (40%)");
    CHECK(status(session, kExtra, 40) == "Waiting to download v1.1.0");
    CHECK(action(session, kMain).empty());
    CHECK(action(session, kExtra).empty());
}

TEST_CASE("an installed package asks for a restart") {
    Session session = found();
    REQUIRE(session.request(kExtra));
    REQUIRE(session.startNext() == kExtra);
    session.finishDownload(std::nullopt);

    CHECK(status(session, kExtra) == "v1.1.0 installed. Restart the game to load it.");
    CHECK(action(session, kExtra).empty());
}

TEST_CASE("a disabled mod says so, and an update leaves it disabled") {
    Session session = found();
    session.setInstalled(kExtra, Installed{*Version::parse("v1.0.0"), false});

    CHECK(status(session, kExtra) == "v1.0.0 installed (disabled), v1.1.0 available");
    CHECK(startupOfferText(session) == "Main v1.1.0 is ready to install.\nExtra v1.1.0 is available. You have v1.0.0, which is disabled.");

    REQUIRE(session.request(kExtra));
    REQUIRE(session.startNext() == kExtra);
    session.finishDownload(std::nullopt);
    CHECK(status(session, kExtra) == "v1.1.0 installed. It stays disabled until you enable it.");

    session.setInstalled(kExtra, Installed{*Version::parse("v1.0.0"), true});
    CHECK(status(session, kExtra) == "v1.1.0 installed. Restart the game to load it.");
}

TEST_CASE("a disabled mod with nothing new says only that") {
    Session session(kMods);
    session.setInstalled(kExtra, Installed{*Version::parse("v1.0.0"), false});

    CHECK(status(session, kExtra) == "v1.0.0 installed (disabled)");
}

TEST_CASE("a failed install says why and can be tried again") {
    Session session = found();
    REQUIRE(session.request(kMain));
    REQUIRE(session.startNext() == kMain);
    session.finishDownload("The download does not match the release.");

    CHECK(status(session, kMain) == "Could not install v1.1.0. The download does not match the release.");
    CHECK(action(session, kMain) == "Try again");
}

TEST_CASE("the startup offer names each mod, its version and what it replaces") {
    const Session session = found();

    CHECK(startupOfferText(session) == "Main v1.1.0 is ready to install.\nExtra v1.1.0 is available. You have v1.0.0.");
}

TEST_CASE("a failed request is explained by its status") {
    CHECK(requestErrorText(-1) == "No answer came. Check the connection.");
    CHECK(requestErrorText(403) == requestErrorText(429));
    CHECK(requestErrorText(403) != requestErrorText(404));
    CHECK(requestErrorText(404) == "The file was not found.");
    CHECK(requestErrorText(500) == "The server answered with error 500.");
}
