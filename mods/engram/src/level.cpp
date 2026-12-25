#include "level.hpp"

#include <Geode/Geode.hpp>

#include <engram/prefs.hpp>

namespace engram::gd {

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
        ref.key = editorLevelKey(ref.name);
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
