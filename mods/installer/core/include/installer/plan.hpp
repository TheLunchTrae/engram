#pragma once

#include "installer/catalog.hpp"
#include "installer/packages.hpp"
#include "installer/version.hpp"

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace installer {

// What Geode has of a mod.
struct Installed {
    Version version;
    // False when the player disabled the mod in Geode.
    bool enabled = true;
    // What the installed package needs of the other mods of the catalog, as
    // its own mod.json says.
    std::vector<Need> needs;
};

// One package of a set, and the version it replaces.
struct Change {
    Package package;
    // The installed version. Nothing when the mod is not installed.
    std::optional<Version> from;

    // The change installs a version older than the one installed.
    bool goesBack() const { return from && package.version < *from; }

    friend bool operator==(const Change&, const Change&) = default;
};

// A set: the packages to install together so that every requirement between
// the mods holds afterwards. It is installed whole or not at all.
struct Plan {
    // The packages that were asked for.
    std::vector<Package> asked;
    // Everything that changes: the packages asked for, and the versions of
    // the other mods they bring in. `planSet` gives them in the order of the
    // list of mods.
    std::vector<Change> changes;

    // The change of `mod`, when the set has one.
    const Change* changeOf(std::size_t mod) const;
    // Some change installs a version older than the one installed.
    bool goesBack() const;

    friend bool operator==(const Plan&, const Plan&) = default;
};

// A set, or why there is none.
struct Planned {
    Plan plan;
    // Empty when `plan` can be installed.
    std::string problem;

    bool ok() const { return problem.empty(); }
};

// The set that installs `asked`.
//
// Geode loads a mod only next to versions of the mods it requires that meet
// its requirements, so the set also holds:
// - for a package of the set that needs a version of another mod that is not
//   there, the newest of `packages` that meets the requirement;
// - for an installed mod whose requirement held and would not hold next to
//   the set, the newest of `packages` whose requirements hold next to the
//   set: among its earlier versions when the needed mod goes back, and among
//   its later ones when it moves up.
// When no such package exists, there is no set, and `problem` says why. A
// requirement that does not hold before the set and involves none of its
// packages is left as it is.
//
// `installed` has one entry for each of `mods`. `packages` are the packages
// that may be installed.
Planned planSet(
    std::span<const ManagedMod> mods,
    std::span<const std::optional<Installed>> installed,
    std::span<const Package> packages,
    std::span<const Package> asked
);

// The need of `needs` that is not met once `plan` is installed over
// `installed`, as a sentence, or nothing when all are. `mod` and `version`
// say whose needs they are.
std::optional<std::string> unmetNeed(
    std::span<const ManagedMod> mods,
    std::span<const std::optional<Installed>> installed,
    const Plan& plan,
    std::size_t mod,
    const Version& version,
    std::span<const Need> needs
);

// The changes of `plan` in the order to put their packages in place over
// `installed`, which has one entry for each mod.
//
// While part of the set is in place, the mods folder holds one mod at its
// new version next to another at its old one. A package comes before another
// when the other way round would leave a package that needs more of the
// other mod than it finds: the new one next to the old version, or the
// installed one next to the new version. So a package that needs the new
// version of another comes after it, and a package whose installed version
// needs the old version of another comes before it. The folder then holds a
// set that Geode loads after each package, whatever stops the rest. Needs
// that run in a circle have no such order, as when a needed mod moves to
// another major number and the mods that need it follow: the first change
// left is taken.
std::vector<Change> placingOrder(const Plan& plan, std::span<const std::optional<Installed>> installed);

} // namespace installer
