#include "level.hpp"

#include <Geode/Geode.hpp>

#include <cctype>

namespace engram::gd {

namespace {

// Editor levels have no ID of their own, so they are keyed by name: a
// readable slug, plus a hash so that names differing only in punctuation or
// case stay apart.
std::string editorKey(const std::string& name) {
    std::string slug;
    for (const char c : name) {
        const auto byte = static_cast<unsigned char>(c);
        if (std::isalnum(byte)) {
            slug.push_back(static_cast<char>(std::tolower(byte)));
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
    return fmt::format("editor-{}-{:08x}", slug, hash);
}

} // namespace

LevelRef describeLevel(GJGameLevel* level) {
    LevelRef ref;
    if (!level) return ref;

    ref.id = level->m_levelID.value();
    ref.name = level->m_levelName;
    if (level->m_levelType == GJLevelType::Main && ref.id > 0) {
        ref.key = fmt::format("main-{}", ref.id);
    } else if (level->m_levelType != GJLevelType::Editor && ref.id > 0) {
        ref.key = fmt::format("{}", ref.id);
    } else {
        ref.key = editorKey(ref.name);
    }
    return ref;
}

bool isSupported(GJGameLevel* level) {
    return level && !level->isPlatformer();
}

std::string deathTrackerKey(GJGameLevel* level) {
    if (!level || level->m_levelType == GJLevelType::Editor) return {};

    std::string key = fmt::format("{}", level->m_levelID.value());
    if (level->m_levelType == GJLevelType::Main) key += "-local";
    if (level->m_dailyID.value() > 0) key += "-daily";
    if (level->m_gauntletLevel) key += "-gauntlet";
    return key;
}

} // namespace engram::gd
