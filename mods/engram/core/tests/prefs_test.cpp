#include "engram/file.hpp"
#include "engram/prefs.hpp"

#include "support.hpp"

#include <doctest/doctest.h>

#include <clocale>
#include <filesystem>
#include <fstream>
#include <string>

#if defined(__linux__)
#include <unistd.h>
#endif

using namespace engram;

namespace {

std::filesystem::path scratchFile(const char* name) {
    const auto dir = test::scratchDirectory() / "prefs" / name;
    std::filesystem::remove_all(dir);
    return dir / "levels.json";
}

} // namespace

TEST_CASE("an editor level's key is the same plain ASCII under any locale") {
    CHECK(editorLevelKey("My Level!") == "editor-my-level-0db56f00");
    // The hash keeps apart what the slug folds together.
    CHECK(editorLevelKey("my level") != editorLevelKey("My Level!"));
    CHECK(editorLevelKey("").starts_with("editor-unnamed-"));
    CHECK(editorLevelKey(std::string(200, 'a')).size() == std::string("editor--").size() + 40 + 8);

    // "CAFE" with an accent in Latin-1, then a letter in UTF-8.
    const std::string name = "Caf\xC9 \xE3\x81\x82 2";
    const std::string key = editorLevelKey(name);
    CHECK(key.starts_with("editor-caf-2-"));
    // A locale that takes the accented byte for a letter. The game's process
    // runs under whatever locale the game or another mod set.
    for (const char* locale : {"en_US.ISO8859-1", "en_US.ISO-8859-1"}) {
        if (!std::setlocale(LC_CTYPE, locale)) continue;
        const std::string under = editorLevelKey(name);
        std::setlocale(LC_CTYPE, "C");
        CHECK(under == key);
    }
}

TEST_CASE("no level is tracked until the player turns tracking on") {
    const PrefsStore store = PrefsStore::load(scratchFile("empty"));

    CHECK_FALSE(store.tracked("123"));
    CHECK_FALSE(store.get("123").scheduler);
}

TEST_CASE("choices survive a save and a reload") {
    const auto path = scratchFile("round-trip");
    {
        PrefsStore store = PrefsStore::load(path);
        store.setTracked("123", true, "Stereo Madness");
        store.setTracked("456", true);
        store.setTracked("456", false);
        store.setScheduler("123", SchedulerMode::BackwardChain);
        REQUIRE(store.save());
    }

    const PrefsStore store = PrefsStore::load(path);
    CHECK(store.tracked("123"));
    CHECK(store.get("123").scheduler == SchedulerMode::BackwardChain);
    CHECK(store.get("123").name == "Stereo Madness");
    CHECK_FALSE(store.tracked("456"));
    CHECK_FALSE(store.tracked("789"));
    CHECK_FALSE(std::filesystem::exists(path.string() + ".tmp"));
}

TEST_CASE("turning tracking off keeps the level's name") {
    PrefsStore store = PrefsStore::load(scratchFile("name"));
    store.setTracked("123", true, "Stereo Madness");
    store.setTracked("123", false);

    CHECK(store.get("123").name == "Stereo Madness");
}

TEST_CASE("choosing a scheduler does not turn tracking on") {
    PrefsStore store = PrefsStore::load(scratchFile("scheduler-only"));
    store.setScheduler("123", SchedulerMode::Interleaved);

    CHECK_FALSE(store.tracked("123"));
}

TEST_CASE("a file that cannot be read tracks nothing and is kept aside") {
    const auto path = scratchFile("corrupt");
    std::filesystem::create_directories(path.parent_path());
    {
        std::ofstream out(path, std::ios::binary);
        out << "{\"levels\": {\"123\": {\"tracked\": tr";
    }

    PrefsStore store = PrefsStore::load(path);
    CHECK_FALSE(store.tracked("123"));
    CHECK(store.movedAside());
    CHECK(store.savable());
    CHECK(std::filesystem::exists(path.string() + ".corrupt"));

    store.setTracked("9", true);
    REQUIRE(store.save());
    CHECK(PrefsStore::load(path).tracked("9"));
}

TEST_CASE("a file this version did not write is kept aside, not overwritten") {
    const auto path = scratchFile("foreign");
    std::filesystem::create_directories(path.parent_path());
    for (const std::string foreign : {
             R"({"v": 2, "levels": {"123": {"tracked": true}}})",
             R"({"v": 1, "levels": ["123"]})",
         }) {
        CAPTURE(foreign);
        std::filesystem::remove(path.string() + ".corrupt");
        std::ofstream(path, std::ios::binary) << foreign;

        PrefsStore store = PrefsStore::load(path);
        CHECK_FALSE(store.tracked("123"));
        store.setTracked("9", true);
        REQUIRE(store.save());

        CHECK(readFile(path.string() + ".corrupt") == foreign);
    }
}

TEST_CASE("a file that is not understood and cannot be moved aside is never replaced") {
    const auto path = scratchFile("no-name-left");
    std::filesystem::create_directories(path.parent_path());
    const std::string foreign = R"({"v": 2, "levels": {}})";
    std::ofstream(path, std::ios::binary) << foreign;
    std::ofstream(path.string() + ".corrupt") << 1;
    for (int i = 2; i <= 100; ++i) std::ofstream(path.string() + ".corrupt." + std::to_string(i)) << i;

    PrefsStore store = PrefsStore::load(path);
    store.setTracked("9", true);

    CHECK_FALSE(store.savable());
    CHECK_FALSE(store.movedAside());
    CHECK_FALSE(store.save());
    CHECK(readFile(path) == foreign);
}

TEST_CASE("entries of the wrong shape are ignored") {
    const auto path = scratchFile("odd");
    std::filesystem::create_directories(path.parent_path());
    {
        std::ofstream out(path, std::ios::binary);
        out << R"({"v": 1, "levels": {"1": true, "2": {"tracked": "yes", "scheduler": "nonsense"},
                   "3": {"tracked": true, "scheduler": 4}}})";
    }

    const PrefsStore store = PrefsStore::load(path);
    CHECK_FALSE(store.tracked("1"));
    CHECK_FALSE(store.tracked("2"));
    CHECK_FALSE(store.get("2").scheduler);
    CHECK(store.tracked("3"));
    CHECK_FALSE(store.get("3").scheduler);
}

TEST_CASE("a level name that is not UTF-8 does not fail the save") {
    const auto path = scratchFile("bytes");
    PrefsStore store = PrefsStore::load(path);
    store.setTracked("1", true, "caf\xe9");

    REQUIRE(store.save());
    CHECK(PrefsStore::load(path).tracked("1"));
}

TEST_CASE("something that is not a file in the store's place is left there and never replaced") {
    const auto path = scratchFile("not-a-file");
    std::filesystem::create_directories(path);

    PrefsStore store = PrefsStore::load(path);
    store.setTracked("123", true);

    CHECK_FALSE(store.savable());
    CHECK_FALSE(store.movedAside());
    CHECK_FALSE(store.save());
    CHECK(std::filesystem::is_directory(path));
    auto aside = path;
    aside += ".corrupt";
    CHECK_FALSE(std::filesystem::exists(aside));
}

#if defined(__linux__)

// The administrator reads every file, so this has nothing to test as one.
TEST_CASE("choices that cannot be read are left where they are and never replaced" * doctest::skip(geteuid() == 0)) {
    const auto path = scratchFile("unreadable");
    {
        PrefsStore store = PrefsStore::load(path);
        store.setTracked("123", true);
        REQUIRE(store.save());
    }
    std::filesystem::permissions(path, std::filesystem::perms::owner_write);

    PrefsStore store = PrefsStore::load(path);
    store.setTracked("456", true);
    const bool saved = store.save();
    std::filesystem::permissions(path, std::filesystem::perms::owner_all);

    // The choices in the file are valid and merely out of reach: setting the
    // file aside, or saving over it, would lose them.
    CHECK_FALSE(saved);
    auto aside = path;
    aside += ".corrupt";
    CHECK_FALSE(std::filesystem::exists(aside));
    CHECK(PrefsStore::load(path).tracked("123"));
}

#endif

TEST_CASE("a second file kept aside does not replace the first") {
    const auto path = scratchFile("aside-twice");
    std::filesystem::create_directories(path.parent_path());
    auto first = path;
    first += ".corrupt";
    auto second = path;
    second += ".corrupt.2";
    for (const char* content : {"first", "second"}) {
        std::ofstream(path, std::ios::binary) << content;
        PrefsStore::load(path);
    }

    CHECK(readFile(first) == "first");
    CHECK(readFile(second) == "second");
}
