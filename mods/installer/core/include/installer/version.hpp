#pragma once

#include <compare>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace installer {

// A mod version as Geode reads one: v1.2.3, with at most one of the suffixes
// -alpha, -beta and -prerelease (also written -pr), and at most a number
// after the suffix, as in v1.2.3-beta.2.
//
// Versions are ordered the way releases are made: a version with a suffix
// comes before the same numbers without one.
struct Version {
    enum class Stage { Alpha, Beta, Prerelease, Final };

    unsigned major = 0;
    unsigned minor = 0;
    unsigned patch = 0;
    Stage stage = Stage::Final;
    // The number after the suffix. A suffix without a number comes before the
    // same suffix with one.
    std::optional<unsigned> stageNumber;

    // Nothing unless the whole of `text` is one version, leading "v" included.
    static std::optional<Version> parse(std::string_view text);

    std::string toString() const;

    bool isFinal() const { return stage == Stage::Final; }

    friend bool operator==(const Version&, const Version&) = default;
    friend std::strong_ordering operator<=>(const Version&, const Version&) = default;
};

// Versions as one text, with a space between them, and the versions such a
// text holds. What is no version is left out.
std::string versionList(std::span<const Version> versions);
std::vector<Version> parseVersionList(std::string_view text);

// What one mod needs of another, as Geode reads a dependency in mod.json: a
// version or a later one, or any version.
struct Requirement {
    // The lowest version that will do. Nothing when any version will.
    std::optional<Version> atLeast;

    // ">=v1.2.3", "v1.2.3", which means the same, or "*". Nothing for any
    // other text: Geode refuses a dependency with another comparison.
    static std::optional<Requirement> parse(std::string_view text);

    std::string toString() const;

    // Whether Geode loads a mod that has this requirement next to `version`
    // of the mod it needs: a version that is not older and has the same major
    // number.
    bool metBy(const Version& version) const;

    friend bool operator==(const Requirement&, const Requirement&) = default;
};

} // namespace installer
