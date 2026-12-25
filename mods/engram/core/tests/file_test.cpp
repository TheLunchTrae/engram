#include "engram/file.hpp"

#include "support.hpp"

#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#if defined(__linux__)
#include <unistd.h>
#endif

using namespace engram;

TEST_CASE("a file is read whole, or not at all") {
    const auto path = test::scratchDirectory() / "file" / "text.txt";
    std::filesystem::create_directories(path.parent_path());
    const std::string content(40'000, 'x');         // more than one read
    std::ofstream(path, std::ios::binary) << content;

    CHECK(readFile(path) == content);
    CHECK_FALSE(readFile(path.parent_path()).has_value());             // a directory
    CHECK_FALSE(readFile(path.parent_path() / "missing.txt").has_value());
}

TEST_CASE("a stream that ends before the file's size is a failed read, not a shorter file") {
    // Some standard libraries report a read error as the end of the file.
    // The cases differ only in whether the stream holds what the size says.
    std::istringstream whole("three lines\nof a\nlog\n");
    std::istringstream cutShort("three lines\nof a\n");

    CHECK(readStream(whole, 21) == "three lines\nof a\nlog\n");
    CHECK_FALSE(readStream(cutShort, 21).has_value());

    // A file that grew after its size was taken is read as it is by then.
    std::istringstream grown("three lines\nof a\nlog\nand one more\n");
    CHECK(readStream(grown, 21) == "three lines\nof a\nlog\nand one more\n");
}

TEST_CASE("a file that cannot be put in place is not reported as written") {
    const auto path = test::scratchDirectory() / "file" / "in-the-way";
    std::filesystem::create_directories(path / "inside");

    CHECK_FALSE(replaceFile(path, "new"));
    CHECK(std::filesystem::is_directory(path / "inside"));
}

#if defined(__linux__)

TEST_CASE("a write cut short by a full disk leaves the old file as it was") {
    const auto path = test::scratchDirectory() / "file" / "full-disk.json";
    REQUIRE(replaceFile(path, "old"));
    bool replaced = true;
    {
        const test::FileSizeLimit limit(20);
        replaced = replaceFile(path, std::string(100, 'x'));
    }

    CHECK_FALSE(replaced);
    CHECK(readFile(path) == "old");
    CHECK(replaceFile(path, "new"));
    CHECK(readFile(path) == "new");
}

TEST_CASE("a read error gives nothing and does not throw") {
    // A regular file by its type, and every read of it fails.
    const std::filesystem::path unreadable = "/proc/self/mem";
    REQUIRE(std::filesystem::is_regular_file(unreadable));

    CHECK_FALSE(readFile(unreadable).has_value());
}

// The administrator opens every file, so this has nothing to test as one.
TEST_CASE("a file that cannot be opened is not an empty file" * doctest::skip(geteuid() == 0)) {
    const auto path = test::scratchDirectory() / "file" / "closed.txt";
    std::filesystem::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary).flush();
    REQUIRE(readFile(path) == "");
    std::filesystem::permissions(path, std::filesystem::perms::none);

    const auto content = readFile(path);
    std::filesystem::permissions(path, std::filesystem::perms::owner_all);

    CHECK_FALSE(content.has_value());
}

#endif
