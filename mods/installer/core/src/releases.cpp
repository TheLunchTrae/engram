#include "installer/releases.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>

namespace installer {

namespace {

using Json = nlohmann::json;

constexpr std::string_view kDigestPrefix = "sha256:";
constexpr std::size_t kSha256HexDigits = 64;

const std::string* textOf(const Json& object, const char* key) {
    const auto it = object.find(key);
    return it != object.end() && it->is_string() ? &it->get_ref<const std::string&>() : nullptr;
}

// The version in a tag of the form <slug>-<version>.
std::optional<Version> versionInTag(std::string_view tag, std::string_view slug) {
    if (!tag.starts_with(slug)) return std::nullopt;
    tag.remove_prefix(slug.size());
    if (!tag.starts_with('-')) return std::nullopt;
    tag.remove_prefix(1);
    return Version::parse(tag);
}

// The hex digits of a digest of the form sha256:<64 hex digits>, in lowercase.
std::optional<std::string> sha256In(std::string_view digest) {
    if (!digest.starts_with(kDigestPrefix)) return std::nullopt;
    digest.remove_prefix(kDigestPrefix.size());
    if (digest.size() != kSha256HexDigits) return std::nullopt;
    std::string hex;
    hex.reserve(digest.size());
    for (const char c : digest) {
        if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')) {
            hex.push_back(c);
        } else if (c >= 'A' && c <= 'F') {
            hex.push_back(static_cast<char>(c - 'A' + 'a'));
        } else {
            return std::nullopt;
        }
    }
    return hex;
}

struct Package {
    std::string sha256;
    std::uint64_t size = 0;
};

// The package named `name` among a release's assets, when it can be
// downloaded and checked.
std::optional<Package> packageIn(const Json& assets, std::string_view name) {
    for (const Json& asset : assets) {
        if (!asset.is_object()) continue;
        const std::string* assetName = textOf(asset, "name");
        if (!assetName || *assetName != name) continue;

        const std::string* state = textOf(asset, "state");
        const std::string* digest = textOf(asset, "digest");
        const auto size = asset.find("size");
        if (!state || *state != "uploaded" || !digest) return std::nullopt;
        if (size == asset.end() || !size->is_number_unsigned()) return std::nullopt;

        Package package;
        package.size = size->get<std::uint64_t>();
        if (package.size == 0 || package.size > kMaxPackageBytes) return std::nullopt;
        auto sha256 = sha256In(*digest);
        if (!sha256) return std::nullopt;
        package.sha256 = std::move(*sha256);
        return package;
    }
    return std::nullopt;
}

} // namespace

std::string releaseListUrl() {
    return "https://api.github.com/repos/" + std::string(kRepository) + "/releases?per_page=100";
}

std::string packageUrl(const Release& release, const ManagedMod& mod) {
    return "https://github.com/" + std::string(kRepository) + "/releases/download/" + release.tag + "/"
        + std::string(mod.id) + ".geode";
}

std::optional<std::vector<Release>> parseReleases(std::string_view json, std::span<const ManagedMod> mods) {
    const Json root = Json::parse(json, nullptr, false);
    if (!root.is_array()) return std::nullopt;

    std::vector<Release> releases;
    for (const Json& item : root) {
        if (!item.is_object()) continue;
        const auto draft = item.find("draft");
        if (draft == item.end() || !draft->is_boolean() || draft->get<bool>()) continue;
        const std::string* tag = textOf(item, "tag_name");
        const auto assets = item.find("assets");
        if (!tag || assets == item.end() || !assets->is_array()) continue;

        for (std::size_t mod = 0; mod < mods.size(); ++mod) {
            const auto version = versionInTag(*tag, mods[mod].slug);
            if (!version) continue;
            if (auto package = packageIn(*assets, std::string(mods[mod].id) + ".geode")) {
                Release release;
                release.mod = mod;
                release.version = *version;
                release.tag = *tag;
                release.sha256 = std::move(package->sha256);
                release.size = package->size;
                releases.push_back(std::move(release));
            }
            break;
        }
    }
    return releases;
}

std::optional<std::string> downloadProblem(const Release& release, std::uint64_t size, std::string_view sha256) {
    if (size != release.size) return "The download is not complete.";
    if (sha256 != release.sha256) return "The download does not match the release.";
    return std::nullopt;
}

std::optional<std::string> packageProblem(
    const Release& release, const ManagedMod& mod, std::string_view id, std::string_view version
) {
    if (id != mod.id) return "The package holds another mod.";
    if (Version::parse(version) != release.version) return "The package holds another version.";
    return std::nullopt;
}

} // namespace installer
