#pragma once

#include <span>
#include <string_view>

namespace installer {

// The repository whose releases hold the packages.
inline constexpr std::string_view kRepository = "TheLunchTrae/engram";

// The site that holds the betas: the newest build of every mod from the main
// branch, published by the repository's Build workflow. It is asked only while
// betas are on.
inline constexpr std::string_view kBetaSite = "https://engram.traejks.dev";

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
