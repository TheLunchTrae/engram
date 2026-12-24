#include "installer/packages.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>

namespace installer {

namespace {

using Json = nlohmann::json;

constexpr std::string_view kDigestPrefix = "sha256:";
constexpr std::size_t kSha256HexDigits = 64;
constexpr std::size_t kCommitHexDigits = 40;
// The heading the release workflow writes over a release's requirements.
constexpr std::string_view kRequiresHeading = "## Requires";

const std::string* textOf(const Json& object, const char* key) {
    const auto it = object.find(key);
    return it != object.end() && it->is_string() ? &it->get_ref<const std::string&>() : nullptr;
}

std::optional<std::size_t> modWithId(std::span<const ManagedMod> mods, std::string_view id) {
    for (std::size_t mod = 0; mod < mods.size(); ++mod) {
        if (mods[mod].id == id) return mod;
    }
    return std::nullopt;
}

// The version in a tag of the form <slug>-<version>.
std::optional<Version> versionInTag(std::string_view tag, std::string_view slug) {
    if (!tag.starts_with(slug)) return std::nullopt;
    tag.remove_prefix(slug.size());
    if (!tag.starts_with('-')) return std::nullopt;
    tag.remove_prefix(1);
    return Version::parse(tag);
}

// `text` as `digits` hex digits, in lowercase.
std::optional<std::string> hexOf(std::string_view text, std::size_t digits) {
    if (text.size() != digits) return std::nullopt;
    std::string hex;
    hex.reserve(text.size());
    for (const char c : text) {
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

// The hex digits of a digest of the form sha256:<64 hex digits>, in lowercase.
std::optional<std::string> sha256In(std::string_view digest) {
    if (!digest.starts_with(kDigestPrefix)) return std::nullopt;
    digest.remove_prefix(kDigestPrefix.size());
    return hexOf(digest, kSha256HexDigits);
}

// A package's size, when it is one that is offered.
std::optional<std::uint64_t> sizeIn(const Json& object) {
    const auto size = object.find("size");
    if (size == object.end() || !size->is_number_unsigned()) return std::nullopt;
    const auto bytes = size->get<std::uint64_t>();
    if (bytes == 0 || bytes > kMaxPackageBytes) return std::nullopt;
    return bytes;
}

struct Asset {
    std::string sha256;
    std::uint64_t size = 0;
};

// The package named `name` among a release's assets, when it can be
// downloaded and checked.
std::optional<Asset> packageIn(const Json& assets, std::string_view name) {
    for (const Json& asset : assets) {
        if (!asset.is_object()) continue;
        const std::string* assetName = textOf(asset, "name");
        if (!assetName || *assetName != name) continue;

        const std::string* state = textOf(asset, "state");
        const std::string* digest = textOf(asset, "digest");
        const auto size = sizeIn(asset);
        if (!state || *state != "uploaded" || !digest || !size) return std::nullopt;
        auto sha256 = sha256In(*digest);
        if (!sha256) return std::nullopt;
        return Asset{std::move(*sha256), *size};
    }
    return std::nullopt;
}

std::string_view trimmedEnd(std::string_view line) {
    while (!line.empty() && (line.back() == ' ' || line.back() == '\t' || line.back() == '\r')) line.remove_suffix(1);
    return line;
}

// What a release of `self` needs of the other mods, from the list items under
// the "## Requires" heading of its text: "- <mod ID> <requirement>". Nothing
// when an item that names one of `mods` cannot be read. An item that names
// any other mod is Geode's to resolve and is left out.
std::optional<std::vector<Need>> needsInNotes(std::string_view notes, std::span<const ManagedMod> mods, std::size_t self) {
    std::vector<Need> needs;
    bool listed = false;
    while (!notes.empty()) {
        const std::size_t end = notes.find('\n');
        const std::string_view line = trimmedEnd(notes.substr(0, end));
        notes.remove_prefix(end == std::string_view::npos ? notes.size() : end + 1);

        if (!listed) {
            listed = line == kRequiresHeading;
            continue;
        }
        if (line.empty()) continue;
        if (!line.starts_with("- ")) break;

        const std::string_view item = line.substr(2);
        const std::size_t space = item.find(' ');
        const auto mod = modWithId(mods, item.substr(0, space));
        if (!mod || *mod == self) continue;
        if (space == std::string_view::npos) return std::nullopt;
        const auto requirement = Requirement::parse(item.substr(space + 1));
        const bool twice = std::ranges::any_of(needs, [&](const Need& need) { return need.mod == *mod; });
        if (!requirement || twice) return std::nullopt;
        needs.push_back({*mod, *requirement});
    }
    return needs;
}

// What a beta of `self` needs of the other mods, from the "requires" object
// of its entry in the list: mod ID to requirement.
std::optional<std::vector<Need>> needsInEntry(const Json& entry, std::span<const ManagedMod> mods, std::size_t self) {
    std::vector<Need> needs;
    const auto requires_ = entry.find("requires");
    if (requires_ == entry.end() || !requires_->is_object()) return std::nullopt;
    for (const auto& [id, value] : requires_->items()) {
        const auto mod = modWithId(mods, id);
        if (!mod || *mod == self) continue;
        if (!value.is_string()) return std::nullopt;
        const auto requirement = Requirement::parse(value.get_ref<const std::string&>());
        if (!requirement) return std::nullopt;
        needs.push_back({*mod, *requirement});
    }
    return needs;
}

} // namespace

std::string releaseListUrl() {
    return "https://api.github.com/repos/" + std::string(kRepository) + "/releases?per_page=100";
}

std::string betaListUrl() {
    return std::string(kBetaSite) + "/beta.json";
}

std::string packageUrl(const Package& package, const ManagedMod& mod) {
    const std::string file = std::string(mod.id) + ".geode";
    switch (package.source) {
        case Package::Source::Beta: return std::string(kBetaSite) + "/beta/" + package.location + "/" + file;
        case Package::Source::Release: break;
    }
    return "https://github.com/" + std::string(kRepository) + "/releases/download/" + package.location + "/" + file;
}

std::optional<std::vector<Package>> parseReleases(std::string_view json, std::span<const ManagedMod> mods) {
    const Json root = Json::parse(json, nullptr, false);
    if (!root.is_array()) return std::nullopt;

    std::vector<Package> releases;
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
            // A version with a suffix is a beta, and betas come from the
            // beta site.
            if (!version->isFinal()) break;
            const auto asset = packageIn(*assets, std::string(mods[mod].id) + ".geode");
            const std::string* notes = textOf(item, "body");
            auto needs = needsInNotes(notes ? std::string_view(*notes) : std::string_view(), mods, mod);
            if (asset && needs) {
                Package release;
                release.mod = mod;
                release.version = *version;
                release.source = Package::Source::Release;
                release.location = *tag;
                release.sha256 = asset->sha256;
                release.size = asset->size;
                release.needs = std::move(*needs);
                releases.push_back(std::move(release));
            }
            break;
        }
    }
    return releases;
}

std::optional<std::vector<Package>> parseBetas(std::string_view json, std::span<const ManagedMod> mods) {
    const Json root = Json::parse(json, nullptr, false);
    if (!root.is_object()) return std::nullopt;
    const std::string* commitText = textOf(root, "commit");
    const auto entries = root.find("mods");
    if (!commitText || entries == root.end() || !entries->is_array()) return std::nullopt;
    // The commit becomes part of an address, so it is taken only as the hex
    // digits that name one.
    const auto commit = hexOf(*commitText, kCommitHexDigits);
    if (!commit) return std::nullopt;

    std::vector<Package> betas;
    for (const Json& entry : *entries) {
        if (!entry.is_object()) return std::nullopt;
        const std::string* id = textOf(entry, "id");
        if (!id) return std::nullopt;
        const auto mod = modWithId(mods, *id);
        if (!mod) continue;

        const std::string* versionText = textOf(entry, "version");
        const std::string* sha256Text = textOf(entry, "sha256");
        const auto version = versionText ? Version::parse(*versionText) : std::nullopt;
        const auto sha256 = sha256Text ? hexOf(*sha256Text, kSha256HexDigits) : std::nullopt;
        const auto size = sizeIn(entry);
        auto needs = needsInEntry(entry, mods, *mod);
        // A beta has a suffix: it sorts below the release it leads to.
        if (!version || version->isFinal() || !sha256 || !size || !needs) return std::nullopt;
        if (std::ranges::any_of(betas, [&](const Package& beta) { return beta.mod == *mod; })) return std::nullopt;

        Package beta;
        beta.mod = *mod;
        beta.version = *version;
        beta.source = Package::Source::Beta;
        beta.location = *commit;
        beta.sha256 = *sha256;
        beta.size = *size;
        beta.needs = std::move(*needs);
        betas.push_back(std::move(beta));
    }
    return betas;
}

std::optional<std::string> buildRecordUrl(const Package& package) {
    switch (package.source) {
        case Package::Source::Release: return std::nullopt;
        case Package::Source::Beta: break;
    }
    return "https://api.github.com/repos/" + std::string(kRepository) + "/attestations/" + std::string(kDigestPrefix)
        + package.sha256;
}

std::optional<std::string> buildRecordProblem(std::string_view json) {
    const Json root = Json::parse(json, nullptr, false);
    const auto attestations = root.is_object() ? root.find("attestations") : root.end();
    if (attestations == root.end() || !attestations->is_array()) return "GitHub's answer could not be read.";
    const bool recorded = std::any_of(attestations->begin(), attestations->end(), [](const Json& attestation) {
        return attestation.is_object();
    });
    if (!recorded) return "GitHub has no record of this build.";
    return std::nullopt;
}

std::optional<std::string> downloadProblem(const Package& package, std::uint64_t size, std::string_view sha256) {
    if (size != package.size) return "The download is not complete.";
    if (sha256 != package.sha256) return "The download does not match the published checksum.";
    return std::nullopt;
}

std::optional<std::string> packageProblem(
    const Package& package, const ManagedMod& mod, std::string_view id, std::string_view version
) {
    if (id != mod.id) return "The package holds another mod.";
    if (Version::parse(version) != package.version) return "The package holds another version.";
    return std::nullopt;
}

} // namespace installer
