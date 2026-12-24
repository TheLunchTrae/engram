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

// What a package needs of another mod of the catalog.
struct Need {
    // The needed mod's place in the list of mods the package was read with.
    std::size_t mod = 0;
    Requirement requirement;

    friend bool operator==(const Need&, const Need&) = default;
};

// One published package of a managed mod: a release, or the mod's part of
// the beta set.
struct Package {
    enum class Source {
        // A GitHub release of the repository.
        Release,
        // The newest build of the main branch, on the beta site.
        Beta,
    };

    // The mod's place in the list of mods the package was read with.
    std::size_t mod = 0;
    Version version;
    Source source = Source::Release;
    // Where the package is: a release's tag as GitHub has it, such as
    // engram-v0.2.0, or the commit a beta was built from.
    std::string location;
    // The published SHA-256 of the package: 64 lowercase hex digits.
    std::string sha256;
    // The size of the package in bytes.
    std::uint64_t size = 0;
    // What the package needs of the other mods of the catalog, as published
    // next to it. The package's own mod.json is checked against the set it is
    // installed with before anything is installed.
    std::vector<Need> needs;

    friend bool operator==(const Package&, const Package&) = default;
};

// Where the list of releases is read from.
std::string releaseListUrl();

// Where the list of the beta set is read from.
std::string betaListUrl();

// Where `package` is downloaded from. The address is built from the tag or
// the commit and the mod's ID, and never taken from an answer.
std::string packageUrl(const Package& package, const ManagedMod& mod);

// The releases of `mods` in `json`, GitHub's answer to "list releases".
// Nothing when `json` is not such a list, which is what GitHub sends when it
// refuses the request.
//
// A release counts when it is published, its tag is a mod's slug and a
// version without a suffix, and it holds that mod's package, fully uploaded,
// no larger than kMaxPackageBytes and with a SHA-256. Its needs are the lines
// under "## Requires" in its text that name a mod of `mods`. Any other release
// is left out: it could not be installed and checked.
std::optional<std::vector<Package>> parseReleases(std::string_view json, std::span<const ManagedMod> mods);

// The packages of `mods` in `json`, the beta site's list of the newest build.
// Nothing when `json` is not such a list, or when what it says of one of
// `mods` cannot be used: a beta set is installed from one build or not at all.
// A mod the list names that is not in `mods` is left out.
std::optional<std::vector<Package>> parseBetas(std::string_view json, std::span<const ManagedMod> mods);

// Where GitHub is asked for the build record of `package`: the attestations
// the repository holds for a file with the package's SHA-256. Nothing for a
// release, whose SHA-256 GitHub itself reports. A beta's SHA-256 comes from
// the site that also holds the package, so a beta is installed only when
// GitHub has a build record of it.
std::optional<std::string> buildRecordUrl(const Package& package);

// Why `json`, GitHub's answer to "list attestations", is no build record, or
// nothing when it lists an attestation. The answer is an object whose
// `attestations` is a list of objects, under both versions of GitHub's API.
std::optional<std::string> buildRecordProblem(std::string_view json);

// Why a download is not `package`, or nothing when it has the published size
// and SHA-256. `sha256` is the download's, in lowercase hex.
std::optional<std::string> downloadProblem(const Package& package, std::uint64_t size, std::string_view sha256);

// Why a file is not the package that was asked for, or nothing when it holds
// `mod` at the version of `package`. `id` and `version` are what the file's
// own mod.json says.
std::optional<std::string> packageProblem(
    const Package& package, const ManagedMod& mod, std::string_view id, std::string_view version
);

} // namespace installer
