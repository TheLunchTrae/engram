#include "engram/prefs.hpp"

#include "engram/file.hpp"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <system_error>

namespace engram {

namespace {

using Json = nlohmann::ordered_json;

constexpr int kPrefsVersion = 1;

// The file as this version writes it: anything else is not understood.
bool understood(const Json& root) {
    if (!root.is_object()) return false;
    const auto version = root.find("v");
    const auto levels = root.find("levels");
    return version != root.end() && version->is_number_integer() && version->get<std::int64_t>() == kPrefsVersion
        && levels != root.end() && levels->is_object();
}

std::map<std::string, LevelPrefs, std::less<>> parse(const Json& root) {
    std::map<std::string, LevelPrefs, std::less<>> levels;
    for (const auto& [key, value] : root["levels"].items()) {
        if (!value.is_object()) continue;
        LevelPrefs prefs;
        if (const auto it = value.find("tracked"); it != value.end() && it->is_boolean()) {
            prefs.tracked = it->get<bool>();
        }
        if (const auto it = value.find("scheduler"); it != value.end() && it->is_string()) {
            prefs.scheduler = schedulerModeFromString(it->get<std::string>());
        }
        if (const auto it = value.find("name"); it != value.end() && it->is_string()) {
            prefs.name = it->get<std::string>();
        }
        levels.emplace(key, std::move(prefs));
    }
    return levels;
}

// Moves a file that was read and not understood out of the way, next to
// itself, under a name no earlier one holds.
bool setAside(const std::filesystem::path& path) {
    for (int attempt = 1; attempt <= 100; ++attempt) {
        auto aside = path;
        aside += attempt == 1 ? ".corrupt" : ".corrupt." + std::to_string(attempt);
        std::error_code error;
        if (std::filesystem::exists(aside, error) || error) continue;
        std::filesystem::rename(path, aside, error);
        return !error;
    }
    return false;
}

} // namespace

std::string editorLevelKey(std::string_view name) {
    // Compared as bytes: <cctype> answers by the process's locale, under
    // which a byte outside ASCII can count as a letter.
    std::string slug;
    for (const char c : name) {
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
            slug.push_back(c);
        } else if (c >= 'A' && c <= 'Z') {
            slug.push_back(static_cast<char>(c - 'A' + 'a'));
        } else if (!slug.empty() && slug.back() != '-') {
            slug.push_back('-');
        }
        if (slug.size() >= 40) break;
    }
    while (!slug.empty() && slug.back() == '-') slug.pop_back();
    if (slug.empty()) slug = "unnamed";

    std::uint32_t hash = 2166136261u;   // FNV-1a
    for (const char c : name) {
        hash ^= static_cast<unsigned char>(c);
        hash *= 16777619u;
    }
    char digits[9];
    std::snprintf(digits, sizeof digits, "%08x", static_cast<unsigned>(hash));
    return "editor-" + slug + "-" + digits;
}

PrefsStore PrefsStore::load(const std::filesystem::path& path) {
    PrefsStore store;
    store.m_path = path;

    std::error_code error;
    const auto status = std::filesystem::status(path, error);
    if (status.type() == std::filesystem::file_type::not_found) return store;

    // Saving replaces the file, so a store that could not take the file's
    // choices in, or move it out of the way, never saves.
    const auto content = readFile(path);
    if (!content) {
        store.m_path.clear();
        return store;
    }
    const Json root = Json::parse(*content, nullptr, false);
    if (understood(root)) {
        store.m_levels = parse(root);
    } else if (!setAside(path)) {
        store.m_path.clear();
    }
    return store;
}

LevelPrefs PrefsStore::get(std::string_view levelKey) const {
    const auto it = m_levels.find(levelKey);
    return it == m_levels.end() ? LevelPrefs{} : it->second;
}

void PrefsStore::setTracked(std::string_view levelKey, bool tracked, std::string_view levelName) {
    auto& prefs = m_levels[std::string(levelKey)];
    prefs.tracked = tracked;
    if (!levelName.empty()) prefs.name = std::string(levelName);
}

void PrefsStore::setScheduler(std::string_view levelKey, SchedulerMode mode) {
    m_levels[std::string(levelKey)].scheduler = mode;
}

bool PrefsStore::save() const {
    if (m_path.empty()) return false;

    Json levels = Json::object();
    for (const auto& [key, prefs] : m_levels) {
        Json entry = Json::object();
        entry["tracked"] = prefs.tracked;
        if (prefs.scheduler) entry["scheduler"] = std::string(nameOf(*prefs.scheduler));
        if (!prefs.name.empty()) entry["name"] = prefs.name;
        levels[key] = std::move(entry);
    }
    Json root = Json::object();
    root["v"] = kPrefsVersion;
    root["levels"] = std::move(levels);

    // A level name is whatever its author typed: replace bytes that are not
    // UTF-8 instead of failing the whole save.
    return replaceFile(m_path, root.dump(2, ' ', false, Json::error_handler_t::replace) + '\n');
}

} // namespace engram
