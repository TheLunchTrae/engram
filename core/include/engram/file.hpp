#pragma once

#include <cstdint>
#include <filesystem>
#include <iosfwd>
#include <optional>
#include <string>

namespace engram {

// The whole content of a regular file. Nothing when the path is missing, is
// not a file, cannot be opened, or cannot be read to its end: a file that
// could only be read in part is never taken for a shorter one.
std::optional<std::string> readFile(const std::filesystem::path& path);

// Reads `in` to its end. Nothing when a read fails, or when the stream ends
// before `size` bytes: some standard libraries report a failed read as the
// end of the file.
std::optional<std::string> readStream(std::istream& in, std::uintmax_t size);

} // namespace engram
