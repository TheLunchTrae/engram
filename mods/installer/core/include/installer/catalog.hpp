#pragma once

#include <span>
#include <string_view>

namespace installer {

// The repository whose releases hold the packages.
inline constexpr std::string_view kRepository = "TheLunchTrae/engram";

// One mod the installer looks after.
struct ManagedMod {
    // The mod's directory in mods/. A release of the mod has the tag
    // <slug>-<version>.
    std::string_view slug;
    // The Geode mod ID. The package is the file <id>.geode.
    std::string_view id;
    std::string_view name;
    // A mod installed by default is offered when the game starts and the mod
    // is missing. Any other mod is installed only when the player asks.
    bool installedByDefault = false;
};

// Every mod the installer looks after, itself included, in the order the
// list shows them.
std::span<const ManagedMod> catalog();

} // namespace installer
