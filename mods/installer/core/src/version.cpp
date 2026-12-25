#include "installer/version.hpp"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <system_error>

namespace installer {

namespace {

bool take(std::string_view& text, std::string_view prefix) {
    if (!text.starts_with(prefix)) return false;
    text.remove_prefix(prefix.size());
    return true;
}

// Takes a run of digits off the front of `text`. Nothing when there is no
// digit, or more digits than any real version number has.
std::optional<unsigned> takeNumber(std::string_view& text) {
    constexpr std::size_t kMaxDigits = 9;
    std::size_t length = 0;
    while (length < text.size() && text[length] >= '0' && text[length] <= '9') ++length;
    if (length == 0 || length > kMaxDigits) return std::nullopt;
    unsigned value = 0;
    if (std::from_chars(text.data(), text.data() + length, value).ec != std::errc{}) return std::nullopt;
    text.remove_prefix(length);
    return value;
}

} // namespace

std::optional<Version> Version::parse(std::string_view text) {
    if (!take(text, "v")) return std::nullopt;
    const auto major = takeNumber(text);
    if (!major || !take(text, ".")) return std::nullopt;
    const auto minor = takeNumber(text);
    if (!minor || !take(text, ".")) return std::nullopt;
    const auto patch = takeNumber(text);
    if (!patch) return std::nullopt;

    Version version;
    version.major = *major;
    version.minor = *minor;
    version.patch = *patch;
    if (text.empty()) return version;

    if (!take(text, "-")) return std::nullopt;
    if (take(text, "alpha")) {
        version.stage = Stage::Alpha;
    } else if (take(text, "beta")) {
        version.stage = Stage::Beta;
    } else if (take(text, "prerelease") || take(text, "pr")) {
        version.stage = Stage::Prerelease;
    } else {
        return std::nullopt;
    }
    if (text.empty()) return version;

    if (!take(text, ".")) return std::nullopt;
    version.stageNumber = takeNumber(text);
    if (!version.stageNumber || !text.empty()) return std::nullopt;
    return version;
}

std::string Version::toString() const {
    std::string text = "v" + std::to_string(major) + "." + std::to_string(minor) + "." + std::to_string(patch);
    switch (stage) {
        case Stage::Alpha: text += "-alpha"; break;
        case Stage::Beta: text += "-beta"; break;
        case Stage::Prerelease: text += "-prerelease"; break;
        case Stage::Final: return text;
    }
    if (stageNumber) text += "." + std::to_string(*stageNumber);
    return text;
}

std::string versionList(std::span<const Version> versions) {
    std::string text;
    for (const Version& version : versions) {
        if (!text.empty()) text += " ";
        text += version.toString();
    }
    return text;
}

std::vector<Version> parseVersionList(std::string_view text) {
    std::vector<Version> versions;
    while (!text.empty()) {
        const std::size_t end = std::min(text.find(' '), text.size());
        if (const auto version = Version::parse(text.substr(0, end))) versions.push_back(*version);
        text.remove_prefix(std::min(end + 1, text.size()));
    }
    return versions;
}

std::optional<Requirement> Requirement::parse(std::string_view text) {
    if (text == "*") return Requirement{};
    take(text, ">=");
    const auto version = Version::parse(text);
    if (!version) return std::nullopt;
    return Requirement{*version};
}

std::string Requirement::toString() const {
    return atLeast ? ">=" + atLeast->toString() : "*";
}

bool Requirement::metBy(const Version& version) const {
    if (!atLeast) return true;
    return version.major == atLeast->major && version >= *atLeast;
}

} // namespace installer
