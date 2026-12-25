#include "level.hpp"

#include <Geode/Geode.hpp>

#include <engram/prefs.hpp>

namespace engram::gd {

LevelRef describeLevel(GJGameLevel* level) {
    LevelRef ref;
    if (!level) return ref;

    ref.id = level->m_levelID.value();
    ref.name = level->m_levelName;
    ref.version = level->m_levelVersion;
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

} // namespace engram::gd
