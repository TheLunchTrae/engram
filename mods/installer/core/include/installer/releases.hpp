#pragma once

#include "installer/catalog.hpp"
#include "installer/version.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace installer {

// A package larger than this is not offered.
inline constexpr std::uint64_t kMaxPackageBytes = 64ull * 1024 * 1024;

// One published package of a managed mod.
struct Release {
    // The mod's place in the list of mods the release was read with.
    std::size_t mod = 0;
    Version version;
    // The tag as GitHub has it, such as engram-v0.2.0.
    std::string tag;
    // The SHA-256 of the package that GitHub reports: 64 lowercase hex digits.
    std::string sha256;
    // The size of the package in bytes.
    std::uint64_t size = 0;
};

// Where the list of releases is read from.
std::string releaseListUrl();

// Where the package of `release` is downloaded from.
std::string packageUrl(const Release& release, const ManagedMod& mod);

// The releases of `mods` in `json`, GitHub's answer to "list releases".
// Nothing when `json` is not such a list, which is what GitHub sends when it
// refuses the request.
//
// A release counts when it is published, its tag is a mod's slug and a
// version, and it holds that mod's package, fully uploaded, no larger than
// kMaxPackageBytes and with a SHA-256. Any other release is left out: it could
// not be installed and checked.
std::optional<std::vector<Release>> parseReleases(std::string_view json, std::span<const ManagedMod> mods);

// Why a download is not the package of `release`, or nothing when it has the
// release's size and SHA-256. `sha256` is the download's, in lowercase hex.
std::optional<std::string> downloadProblem(const Release& release, std::uint64_t size, std::string_view sha256);

// Why a package is not the one that was asked for, or nothing when it holds
// `mod` at the version of `release`. `id` and `version` are what the package's
// own mod.json says.
std::optional<std::string> packageProblem(
    const Release& release, const ManagedMod& mod, std::string_view id, std::string_view version
);

} // namespace installer
