#pragma once

#include <Geode/Geode.hpp>
#include <asp/fs/std.hpp>

#include <filesystem>

namespace engram::gd {

// The SDK hands out its own path type; the core takes the standard one.
inline std::filesystem::path stdPath(const asp::fs::Path& path) {
    return path.toStdPath().unwrapOrDefault();
}

} // namespace engram::gd
