#include "installer/catalog.hpp"
#include "installer/version.hpp"

#include <doctest/doctest.h>
#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <set>
#include <string>

using namespace installer;

namespace {

std::string aboutText(const ManagedMod& mod) {
    std::ifstream file(std::filesystem::path(INSTALLER_MODS_DIR) / mod.slug / "about.md");
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

nlohmann::json modJson(const ManagedMod& mod) {
    std::ifstream file(std::filesystem::path(INSTALLER_MODS_DIR) / mod.slug / "mod.json");
    return nlohmann::json::parse(file, nullptr, false);
}

const ManagedMod* inCatalog(std::string_view id) {
    for (const ManagedMod& mod : catalog()) {
        if (mod.id == id) return &mod;
    }
    return nullptr;
}

// What `mod` requires of the catalog mod `other`, as its mod.json says it in
// the short form "<id>": "<requirement>". Nothing when it does not name it.
std::optional<std::string> requirementOn(const ManagedMod& mod, std::string_view other) {
    const auto json = modJson(mod);
    const auto dependencies = json.find("dependencies");
    if (dependencies == json.end()) return std::nullopt;
    const auto found = dependencies->find(std::string(other));
    if (found == dependencies->end() || !found->is_string()) return std::nullopt;
    return found->get<std::string>();
}

} // namespace

// The release workflow tags a mod's release <directory>-<version> and attaches
// <id>.geode, both read from the mod's directory. The catalog has to agree, or
// the installer looks for releases that are never made.
TEST_CASE("each catalog entry matches the mod.json in its directory") {
    for (const ManagedMod& mod : catalog()) {
        const auto json = modJson(mod);
        REQUIRE_MESSAGE(json.is_object(), std::string(mod.slug));
        CHECK(json.value("id", "") == mod.id);
        CHECK(json.value("name", "") == mod.name);
    }
}

TEST_CASE("every mod in the repository is in the catalog") {
    std::set<std::string> inCatalog;
    for (const ManagedMod& mod : catalog()) inCatalog.emplace(mod.slug);

    std::set<std::string> inRepository;
    for (const auto& entry : std::filesystem::directory_iterator(INSTALLER_MODS_DIR)) {
        if (std::filesystem::exists(entry.path() / "mod.json")) inRepository.insert(entry.path().filename().string());
    }

    CHECK(inCatalog == inRepository);
}

// The lab plays inputs back, so it reaches a player only by their own choice:
// the game never offers it by itself while it is missing.
TEST_CASE("the lab is installed only when the player asks for it") {
    bool found = false;
    for (const ManagedMod& mod : catalog()) {
        if (mod.slug != "lab") continue;
        found = true;
        CHECK_FALSE(mod.installedByDefault);
    }
    CHECK(found);
}

// A tag is matched to a mod by its slug, so no two mods may share one.
TEST_CASE("slugs and IDs are unique") {
    std::set<std::string_view> slugs;
    std::set<std::string_view> ids;
    for (const ManagedMod& mod : catalog()) {
        CHECK(slugs.insert(mod.slug).second);
        CHECK(ids.insert(mod.id).second);
    }
}

// The build stamps a beta as <version>-beta.<number>, and a release has the
// version as it is. A suffix in mod.json would break both.
TEST_CASE("the version in each mod.json is a final one") {
    for (const ManagedMod& mod : catalog()) {
        const auto version = Version::parse(modJson(mod).value("version", ""));
        REQUIRE_MESSAGE(version.has_value(), std::string(mod.slug));
        CHECK_MESSAGE(version->isFinal(), std::string(mod.slug));
    }
}

// The package a player gets has a mod's about.md and nothing else that could
// carry the notices these libraries' licenses ask for in every copy.
TEST_CASE("each mod's about.md has the licenses of the libraries that every mod contains") {
    const char* notices[] = {
        "Copyright (c) 2013-2025 Niels Lohmann",
        "Copyright (c) 2026 dank_meme",
        "Copyright (c) 2022, Zhihao Yuan",
        "Permission is hereby granted, free of charge",
        "Redistributions in binary form must reproduce the above copyright notice",
    };
    for (const ManagedMod& mod : catalog()) {
        const std::string about = aboutText(mod);
        for (const char* notice : notices) {
            const std::string missing = std::string(mod.slug) + " lacks: " + notice;
            CHECK_MESSAGE(about.find(notice) != std::string::npos, missing);
        }
    }
}

TEST_CASE("the lab's about.md has the license of the code it takes from Click Between Frames") {
    for (const ManagedMod& mod : catalog()) {
        if (mod.slug == "lab") CHECK(aboutText(mod).find("Copyright (c) 2025 theyareonit") != std::string::npos);
    }
}

// Geode loads a mod only when its required dependencies are loaded. Engram
// requires the installer and the lab requires Engram, so neither runs without
// the installer, and no mod has code of its own for that.
TEST_CASE("Engram requires the installer, and the lab requires Engram") {
    const ManagedMod* engram = inCatalog("thelunchtrae.engram");
    const ManagedMod* installer = inCatalog("thelunchtrae.engram-installer");
    const ManagedMod* lab = inCatalog("thelunchtrae.engram-lab");
    REQUIRE(engram);
    REQUIRE(installer);
    REQUIRE(lab);

    CHECK(requirementOn(*engram, installer->id).has_value());
    CHECK(requirementOn(*lab, engram->id).has_value());
}

// The installer installs the other mods and repairs what is wrong with them,
// so it has to load whatever else is in the mods folder. Geode does not load a
// mod while one that it requires is missing, disabled or too old, and that
// holds for a mod of another project as it does for the mods here.
TEST_CASE("the installer requires no mod") {
    const ManagedMod* installer = inCatalog("thelunchtrae.engram-installer");
    REQUIRE(installer);
    const auto json = modJson(*installer);
    REQUIRE(json.is_object());
    const auto dependencies = json.find("dependencies");
    CHECK((dependencies == json.end() || dependencies->empty()));
}

// The installer reads these requirements from the published packages and
// plans sets with them. One it cannot read, or one that the versions in the
// repository do not meet, makes a build whose mods Geode does not load
// together.
TEST_CASE("the mods in the repository meet what they require of each other") {
    for (const ManagedMod& mod : catalog()) {
        const auto json = modJson(mod);
        const auto dependencies = json.find("dependencies");
        if (dependencies == json.end()) continue;
        for (const auto& [id, value] : dependencies->items()) {
            const ManagedMod* other = inCatalog(id);
            if (!other) continue;
            const std::string pair = std::string(mod.slug) + " on " + id;
            // The long form with "required": false is not used between the
            // mods here, so a requirement is always a string.
            REQUIRE_MESSAGE(value.is_string(), pair);
            const auto requirement = Requirement::parse(value.get<std::string>());
            REQUIRE_MESSAGE(requirement.has_value(), pair);
            const auto version = Version::parse(modJson(*other).value("version", ""));
            REQUIRE(version.has_value());
            CHECK_MESSAGE(requirement->metBy(*version), pair);
        }
    }
}
