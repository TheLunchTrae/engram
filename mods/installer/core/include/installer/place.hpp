#pragma once

#include <cstddef>
#include <optional>
#include <string>

namespace installer {

// The files of a set that is being put in place, and what is done with them.
// A package is named by its place in the order the packages are put in place
// in. No operation throws, and copy, rename and remove say whether they were
// done.
class SetFiles {
public:
    enum class File {
        // The checked download, under a name the game does not load.
        Download,
        // The package the game loads: the one in use, and then the new one.
        Package,
        // The copy of the package in use, kept until the set is in place.
        Backup,
    };

    virtual ~SetFiles() = default;

    virtual bool exists(std::size_t package, File file) = 0;
    // Need not replace a file at `to`.
    virtual bool copy(std::size_t package, File from, File to) = 0;
    // Replaces the file at `to`, when there is one, in one step.
    virtual bool rename(std::size_t package, File from, File to) = 0;
    // Done also when there is no such file.
    virtual bool remove(std::size_t package, File file) = 0;
};

// Puts the downloads of a set of `packages` packages in place, or leaves
// what was there before and returns why.
//
// Each package in use is copied aside before it is replaced. When a package
// cannot be put in place, the ones before it are taken out again, the last
// one first. That ends at one that cannot be taken out: the packages come in
// `placingOrder`, so the ones before it are a set that Geode loads only with
// it.
std::optional<std::string> placeSet(std::size_t packages, SetFiles& files);

} // namespace installer
