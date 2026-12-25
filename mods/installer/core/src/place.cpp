#include "installer/place.hpp"

#include <vector>

namespace installer {

std::optional<std::string> placeSet(std::size_t packages, SetFiles& files) {
    using File = SetFiles::File;

    // For each package in place, whether it replaced one.
    std::vector<bool> replaced;
    std::optional<std::string> error;
    for (std::size_t package = 0; package < packages && !error; ++package) {
        // A copy that an earlier set left behind.
        (void)files.remove(package, File::Backup);
        const bool inUse = files.exists(package, File::Package);
        if (inUse && !files.copy(package, File::Package, File::Backup)) {
            error = "A package in the mods folder could not be copied.";
        } else if (!files.rename(package, File::Download, File::Package)) {
            error = "A package in the mods folder could not be replaced.";
        } else {
            replaced.push_back(inUse);
        }
    }
    if (!error) return std::nullopt;

    while (!replaced.empty()) {
        const std::size_t package = replaced.size() - 1;
        const bool undone = replaced.back() ? files.rename(package, File::Backup, File::Package)
                                            : files.remove(package, File::Package);
        if (!undone) return "Part of the set is in place. Restart the game to see what is installed.";
        replaced.pop_back();
    }
    return error;
}

} // namespace installer
