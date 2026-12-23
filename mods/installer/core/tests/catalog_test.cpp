#include "installer/catalog.hpp"

#include <doctest/doctest.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>

using namespace installer;

namespace {

nlohmann::json modJson(const std::filesystem::path& directory) {
    std::ifstream file(directory / "mod.json");
    return nlohmann::json::parse(file, nullptr, false);
}

} // namespace

// The release workflow tags a mod's release <directory>-<version> and attaches
// <id>.geode, both read from the mod's directory. The catalog has to agree, or
// the installer looks for releases that are never made.
TEST_CASE("each catalog entry matches the mod.json in its directory") {
    for (const ManagedMod& mod : catalog()) {
        const auto json = modJson(std::filesystem::path(INSTALLER_MODS_DIR) / mod.slug);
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

// A tag is matched to a mod by its slug, so no two mods may share one.
TEST_CASE("slugs and IDs are unique") {
    std::set<std::string_view> slugs;
    std::set<std::string_view> ids;
    for (const ManagedMod& mod : catalog()) {
        CHECK(slugs.insert(mod.slug).second);
        CHECK(ids.insert(mod.id).second);
    }
}
