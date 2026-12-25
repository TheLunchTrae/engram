#pragma once

#include <cstdint>
#include <filesystem>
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

// Moves a file that was read and not understood out of the way, next to
// itself, as `<name>.corrupt`, or `<name>.corrupt.2` and so on when that name
// is taken, so that a person can mend it. False when it could not be moved.
bool setAside(const std::filesystem::path& path);

} // namespace engram
