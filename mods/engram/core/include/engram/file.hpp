#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <iosfwd>
#include <optional>
#include <string>
#include <string_view>

namespace engram {

// The whole content of a regular file. Nothing when the path is missing, is
// not a file, cannot be opened, or cannot be read to its end: a file that
// could only be read in part is never taken for a shorter one.
std::optional<std::string> readFile(const std::filesystem::path& path);

// Reads `in` to its end. Nothing when a read fails, or when the stream ends
// before `size` bytes: some standard libraries report a failed read as the
// end of the file.
std::optional<std::string> readStream(std::istream& in, std::uintmax_t size);

// Puts `content` in the place of the file at `path`, creating its directories
// when missing: written to a temporary file beside it and renamed over it, so
// that the file is never left half written. False when it could not be done;
// the old file is then as it was.
bool replaceFile(const std::filesystem::path& path, std::string_view content);

// How a file that its store rewrites whole at every save was taken in.
enum class Intake {
    Whole,          // understood, or missing
    MovedAside,     // not understood, and kept under another name
    LeftInPlace,    // not read, or not moved aside: the store must never save over it
};

// Gives the content of the file at `path` to `understand`, which says whether
// it could take all of it in. A file it could not is moved out of the way,
// next to itself, as `<name>.corrupt`, or `<name>.corrupt.2` and so on when
// that name is taken, so that a person can mend it and the next save does not
// replace it.
Intake takeIn(const std::filesystem::path& path, const std::function<bool(const std::string&)>& understand);

} // namespace engram
