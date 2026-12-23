#pragma once

#include <compare>
#include <optional>
#include <string>
#include <string_view>

namespace installer {

// A mod version as Geode reads one: v1.2.3, with at most one of the suffixes
// -alpha, -beta and -prerelease (also written -pr), and at most a number
// after the suffix, as in v1.2.3-beta.2.
//
// Versions are ordered the way releases are made: a version with a suffix
// comes before the same numbers without one. Geode's own VersionInfo puts the
// suffixed one after, so the installer compares versions with this type only.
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

} // namespace installer
