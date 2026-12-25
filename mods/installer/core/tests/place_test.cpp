#include "installer/place.hpp"

#include <doctest/doctest.h>

#include <functional>
#include <map>
#include <string>
#include <utility>

using namespace installer;

namespace {

using File = SetFiles::File;

// A mods folder in memory. An operation that `fails` names is not done, and
// leaves the files as they are.
class Folder final : public SetFiles {
public:
    enum class Step { Copy, Rename, Remove };

    std::map<std::pair<std::size_t, File>, std::string> files;
    std::function<bool(Step, std::size_t package, File to)> fails;

    bool exists(std::size_t package, File file) override { return files.contains({package, file}); }
    bool copy(std::size_t package, File from, File to) override {
        if (!files.contains({package, from}) || files.contains({package, to})) return false;
        if (this->fail(Step::Copy, package, to)) return false;
        files[{package, to}] = files[{package, from}];
        return true;
    }
    bool rename(std::size_t package, File from, File to) override {
        if (!files.contains({package, from}) || this->fail(Step::Rename, package, to)) return false;
        files[{package, to}] = files[{package, from}];
        files.erase({package, from});
        return true;
    }
    bool remove(std::size_t package, File file) override {
        if (this->fail(Step::Remove, package, file)) return false;
        files.erase({package, file});
        return true;
    }

    // What the game would load.
    std::map<std::size_t, std::string> packages() const {
        std::map<std::size_t, std::string> found;
        for (const auto& [name, content] : files) {
            if (name.second == File::Package) found[name.first] = content;
        }
        return found;
    }

private:
    bool fail(Step step, std::size_t package, File to) const { return fails && fails(step, package, to); }
};

using Packages = std::map<std::size_t, std::string>;

// A set of three: the second package's mod is not installed. The game ended
// in the middle of an earlier set, which left its copies behind.
Folder folder() {
    Folder folder;
    for (std::size_t package = 0; package < 3; ++package) folder.files[{package, File::Download}] = "new";
    folder.files[{0, File::Package}] = "old";
    folder.files[{2, File::Package}] = "old";
    folder.files[{0, File::Backup}] = "stale";
    folder.files[{1, File::Backup}] = "stale";
    return folder;
}

const Packages kBefore{{0, "old"}, {2, "old"}};

} // namespace

TEST_CASE("a set is put in place whole") {
    Folder mods = folder();

    CHECK_FALSE(placeSet(3, mods).has_value());
    CHECK(mods.packages() == Packages{{0, "new"}, {1, "new"}, {2, "new"}});
}

TEST_CASE("a set that cannot be put in place whole leaves what was there before") {
    Folder mods = folder();

    SUBCASE("the last package in use cannot be copied") {
        mods.fails = [](Folder::Step step, std::size_t package, File) { return step == Folder::Step::Copy && package == 2; };
        CHECK(placeSet(3, mods) == "A package in the mods folder could not be copied.");
        CHECK(mods.packages() == kBefore);
    }
    SUBCASE("the last package cannot be replaced") {
        mods.fails = [](Folder::Step step, std::size_t package, File) { return step == Folder::Step::Rename && package == 2; };
        CHECK(placeSet(3, mods) == "A package in the mods folder could not be replaced.");
        CHECK(mods.packages() == kBefore);
    }
}

TEST_CASE("a package that cannot be taken out keeps the ones before it in place") {
    // They are a set that Geode loads only with it.
    Folder mods = folder();
    mods.fails = [](Folder::Step step, std::size_t package, File to) {
        return (step == Folder::Step::Rename && package == 2) || (step == Folder::Step::Remove && package == 1 && to == File::Package);
    };

    CHECK(placeSet(3, mods) == "Part of the set is in place. Restart the game to see what is installed.");
    CHECK(mods.packages() == Packages{{0, "new"}, {1, "new"}, {2, "old"}});
}
