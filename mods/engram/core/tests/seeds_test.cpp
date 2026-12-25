#include "engram/seeds.hpp"

#include "engram/file.hpp"

#include "support.hpp"

#include <doctest/doctest.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>

using namespace engram;

namespace {

constexpr std::uint64_t kFresh = 4'242;
constexpr double kTolerance = 0.3;

std::filesystem::path scratchFile(const char* name) {
    const auto dir = test::scratchDirectory() / "seeds" / name;
    std::filesystem::remove_all(dir);
    return dir / "seeds.json";
}

void write(const std::filesystem::path& path, const std::string& content) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary) << content;
}

SeedPlan practicePlan(const SeedBook& book, double startPct, std::optional<std::uint64_t> labSeed = std::nullopt) {
    return book.plan(Mode::Practice, startPct, kTolerance, labSeed, kFresh, false);
}

} // namespace

TEST_CASE("until the player chooses otherwise the seed is the game's own") {
    const SeedBook book = SeedBook::load(scratchFile("default"));

    CHECK(book.option() == SeedOption::Game);
    const SeedPlan plan = practicePlan(book, 0);
    CHECK(plan.source == SeedSource::Game);
    CHECK_FALSE(plan.seed);
}

TEST_CASE("each option gives a practice attempt its seed") {
    SeedBook book;

    book.useFresh();
    CHECK(practicePlan(book, 0).source == SeedSource::Fresh);
    CHECK(practicePlan(book, 0).seed == kFresh);

    book.keep(77);
    CHECK(practicePlan(book, 0).source == SeedSource::Kept);
    CHECK(practicePlan(book, 0).seed == 77);
    // A kept seed is for every starting point.
    CHECK(practicePlan(book, 63).seed == 77);

    book.useGame();
    CHECK_FALSE(practicePlan(book, 0).seed);
    CHECK_FALSE(book.keptSeed());
}

TEST_CASE("an attempt on the game's own seed does not go on from a fixed one") {
    SeedBook book;
    const auto plan = [&book](Mode mode, double startPct, bool afterFixed) {
        return book.plan(mode, startPct, kTolerance, std::nullopt, kFresh, afterFixed);
    };

    // The seed is new and the attempt still counts as one the game dealt.
    CHECK_FALSE(plan(Mode::Practice, 0, false).seed);
    CHECK(plan(Mode::Practice, 0, true).seed == kFresh);
    CHECK(plan(Mode::Practice, 0, true).source == SeedSource::Game);
    CHECK_FALSE(plan(Mode::Normal, 0, true).seed);

    // The same away from the starting point of the case in use.
    REQUIRE(book.addCase("left", 20, 5) == CaseError::None);
    REQUIRE(book.useCase("left"));
    CHECK(plan(Mode::Practice, 20, true).seed == 5);
    CHECK(plan(Mode::Practice, 60, true).seed == kFresh);
    CHECK_FALSE(plan(Mode::Practice, 60, false).seed);
}

TEST_CASE("outside practice mode no seed is set, whoever asks") {
    SeedBook book;
    book.keep(77);

    // The cases differ only in the mode.
    for (const Mode mode : {Mode::Normal, Mode::StartPos, Mode::Unknown}) {
        const SeedPlan plan = book.plan(mode, 0, kTolerance, 9, kFresh, false);
        CHECK(plan.source == SeedSource::Game);
        CHECK_FALSE(plan.seed);
    }
    CHECK(book.plan(Mode::Practice, 0, kTolerance, 9, kFresh, false).seed == 9);
}

TEST_CASE("the lab's seed goes before the player's option and does not depend on it") {
    SeedBook book;
    CHECK(practicePlan(book, 0, 9).source == SeedSource::Lab);
    CHECK(practicePlan(book, 0, 9).seed == 9);

    book.keep(77);
    CHECK(practicePlan(book, 0, 9).source == SeedSource::Lab);
    CHECK(practicePlan(book, 0, 9).seed == 9);
    // Released, the option is back.
    CHECK(practicePlan(book, 0).seed == 77);
}

TEST_CASE("a case's seed is set where the case starts and nowhere else") {
    SeedBook book;
    REQUIRE(book.addCase("Left path", 40, 1'234) == CaseError::None);
    REQUIRE(book.useCase("Left path"));

    const SeedPlan at = practicePlan(book, 40.2);
    CHECK(at.source == SeedSource::Case);
    CHECK(at.seed == 1'234);
    CHECK(at.caseName == "Left path");

    // The cases differ only in how far the start is from the case's.
    const SeedPlan away = practicePlan(book, 40.4);
    CHECK(away.source == SeedSource::Game);
    CHECK_FALSE(away.seed);
    CHECK(away.caseName.empty());
}

TEST_CASE("a saved case is not in use until it is selected") {
    SeedBook book;
    REQUIRE(book.addCase("Left path", 0, 1'234) == CaseError::None);

    CHECK(book.option() == SeedOption::Game);
    CHECK_FALSE(book.selectedCase());
    CHECK_FALSE(book.useCase("Right path"));
    CHECK(book.option() == SeedOption::Game);
}

TEST_CASE("a name is tidied, and one that cannot be shown or told apart is refused") {
    SeedBook book;
    REQUIRE(book.addCase("  Left   path ", 0, 1) == CaseError::None);
    CHECK(book.cases().front().name == "Left path");

    CHECK(book.addCase("", 0, 2) == CaseError::NameEmpty);
    CHECK(book.addCase("   ", 0, 2) == CaseError::NameEmpty);
    CHECK(book.addCase(std::string(kMaxCaseName, 'a'), 0, 2) == CaseError::None);
    CHECK(book.addCase(std::string(kMaxCaseName + 1, 'a'), 0, 2) == CaseError::NameTooLong);
    // Markup in the game's alerts, a line break in the panel's list.
    CHECK(book.addCase("<cr>red", 0, 2) == CaseError::NameCharacter);
    CHECK(book.addCase("two\nlines", 0, 2) == CaseError::NameCharacter);
    // One name, whatever the case of its letters and its spaces.
    CHECK(book.addCase("left  PATH", 50, 2) == CaseError::NameTaken);
    CHECK(book.addCase("Right path", 101, 2) == CaseError::BadStart);
    CHECK(book.cases().size() == 2);
}

TEST_CASE("a level keeps a bounded number of cases") {
    SeedBook book;
    for (std::size_t i = 0; i < kMaxCases; ++i) {
        REQUIRE(book.addCase("case " + std::to_string(i), 0, i) == CaseError::None);
    }
    CHECK(book.addCase("one more", 0, 1) == CaseError::TooMany);

    REQUIRE(book.removeCase("case 0"));
    CHECK(book.addCase("one more", 0, 1) == CaseError::None);
}

TEST_CASE("removing the selected case goes back to the game's own seed, removing another does not") {
    SeedBook book;
    REQUIRE(book.addCase("Left", 0, 1) == CaseError::None);
    REQUIRE(book.addCase("Right", 0, 2) == CaseError::None);
    REQUIRE(book.useCase("right"));

    REQUIRE(book.removeCase("Left"));
    REQUIRE(book.selectedCase());
    CHECK(book.selectedCase()->name == "Right");
    CHECK(practicePlan(book, 0).seed == 2);

    REQUIRE(book.removeCase("Right"));
    CHECK(book.option() == SeedOption::Game);
    CHECK_FALSE(practicePlan(book, 0).seed);
    CHECK_FALSE(book.removeCase("Right"));
}

TEST_CASE("the option and the cases survive a save and a reload, with every digit of a seed") {
    const auto path = scratchFile("round-trip");
    // Past 2^53, where a number held as a double is rounded.
    constexpr std::uint64_t kLarge = 18'446'744'073'709'551'615ull;
    constexpr std::uint64_t kOdd = 9'007'199'254'740'993ull;
    {
        SeedBook book = SeedBook::load(path);
        REQUIRE(book.addCase("Left path", 12.3456, kLarge) == CaseError::None);
        REQUIRE(book.addCase("Right path", 0, kOdd) == CaseError::None);
        REQUIRE(book.useCase("Right path"));
        REQUIRE(book.save());
    }
    {
        SeedBook book = SeedBook::load(path);
        CHECK_FALSE(book.movedAside());
        REQUIRE(book.cases().size() == 2);
        CHECK(book.cases()[0].name == "Left path");
        CHECK(book.cases()[0].startPct == doctest::Approx(12.3456));
        CHECK(book.cases()[0].seed == kLarge);
        CHECK(book.cases()[1].seed == kOdd);
        REQUIRE(book.selectedCase());
        CHECK(book.selectedCase()->name == "Right path");

        book.keep(kOdd);
        REQUIRE(book.save());
    }
    const SeedBook book = SeedBook::load(path);
    CHECK(book.option() == SeedOption::Kept);
    CHECK(book.keptSeed() == kOdd);
    CHECK_FALSE(book.selectedCase());
    CHECK(book.cases().size() == 2);
    CHECK_FALSE(std::filesystem::exists(path.string() + ".tmp"));
    // A seed is text in the file, so that no reader rounds it.
    CHECK(readFile(path).value_or("").find("\"seed\": \"18446744073709551615\"") != std::string::npos);
}

TEST_CASE("a file that holds a case this version cannot take in is kept aside whole") {
    // The second case's seed is a number, as an edit by hand might leave it:
    // taking the first case in alone would lose the second at the next save.
    const std::string content = R"({"v":1,"option":"game","cases":[
        {"name":"Left path","start_pct":0,"seed":"11"},
        {"name":"Right path","start_pct":0,"seed":12}]})";
    const auto path = scratchFile("one-bad-case");
    write(path, content);

    SeedBook book = SeedBook::load(path);
    CHECK(book.cases().empty());
    CHECK(book.movedAside());
    CHECK(readFile(path.string() + ".corrupt") == content);

    // The book starts over beside the file that was kept.
    REQUIRE(book.addCase("New", 0, 1) == CaseError::None);
    REQUIRE(book.save());
    CHECK(SeedBook::load(path).cases().size() == 1);
    CHECK(readFile(path.string() + ".corrupt") == content);
}

TEST_CASE("a file this version did not write is kept aside, not read in part") {
    const std::string files[] = {
        "{\"v\":1,\"cases\":[{\"name\":\"Left\",\"start_pct\":0,\"seed\":\"1",    // cut short
        R"({"v":2,"cases":[]})",                                                    // a later version's
        R"({"v":1})",                                                               // no list of cases
        R"({"v":1,"cases":[{"name":"Left","start_pct":0,"seed":"1"},{"name":"left","start_pct":5,"seed":"2"}]})",
        R"({"v":1,"cases":[{"name":"Left","start_pct":0,"seed":"1"},7]})",
        R"({"v":1,"cases":[{"name":" Left","start_pct":0,"seed":"1"}]})",           // a name the book would change
        R"({"v":1,"cases":[{"name":"Left","start_pct":120,"seed":"1"}]})",
        R"({"v":1,"cases":[{"name":"Left","start_pct":0,"seed":"18446744073709551616"}]})",
    };
    for (const std::string& content : files) {
        CAPTURE(content);
        const auto path = scratchFile("foreign");
        write(path, content);

        const SeedBook book = SeedBook::load(path);
        CHECK(book.cases().empty());
        CHECK(book.option() == SeedOption::Game);
        CHECK(book.movedAside());
        CHECK(book.savable());
        CHECK(readFile(path.string() + ".corrupt") == content);
    }
}

TEST_CASE("an option that cannot be read is the game's own, and the cases are kept") {
    const std::string options[] = {
        R"("option":"sideways",)",
        R"("option":7,)",
        R"("option":"kept",)",                          // no kept seed
        R"("option":"kept","kept":"twelve",)",
        R"("option":"case","case":"Right path",)",      // no such case
        "",
    };
    for (const std::string& option : options) {
        CAPTURE(option);
        const auto path = scratchFile("bad-option");
        write(path, "{\"v\":1," + option + R"("cases":[{"name":"Left path","start_pct":0,"seed":"11"}]})");

        const SeedBook book = SeedBook::load(path);
        CHECK(book.option() == SeedOption::Game);
        CHECK_FALSE(book.movedAside());
        REQUIRE(book.cases().size() == 1);
        CHECK(book.cases()[0].seed == 11);
    }

    // The same file with an option that can be read.
    const auto path = scratchFile("good-option");
    write(path, R"({"v":1,"option":"case","case":"Left path","cases":[{"name":"Left path","start_pct":0,"seed":"11"}]})");
    CHECK(SeedBook::load(path).option() == SeedOption::Case);
}

TEST_CASE("a book whose file could not be read never replaces it") {
    // A directory where the file belongs: it can be neither read nor, with
    // something in it, replaced by a rename.
    const auto path = scratchFile("unreadable");
    std::filesystem::create_directories(path / "inside");

    SeedBook book = SeedBook::load(path);
    CHECK_FALSE(book.savable());
    CHECK_FALSE(book.movedAside());
    // A choice still holds until the level is left.
    book.keep(5);
    CHECK(practicePlan(book, 0).seed == 5);
    CHECK_FALSE(book.save());
    CHECK(std::filesystem::is_directory(path / "inside"));
}

TEST_CASE("a book that was never loaded has no file to save to") {
    SeedBook book;
    book.useFresh();
    CHECK_FALSE(book.savable());
    CHECK_FALSE(book.save());
}
