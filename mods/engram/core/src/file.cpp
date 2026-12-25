#include "engram/file.hpp"

#include <fstream>
#include <istream>
#include <string>
#include <system_error>

namespace engram {

std::optional<std::string> readStream(std::istream& in, std::uintmax_t size) {
    std::string content;
    char buffer[16 * 1024];
    // read() turns an error from the file into the stream's bad state, where
    // reading through the buffer directly would let it out as an exception.
    while (in.read(buffer, sizeof buffer) || in.gcount() > 0) {
        content.append(buffer, static_cast<std::size_t>(in.gcount()));
    }
    if (in.bad() || content.size() < size) return std::nullopt;
    return content;
}

std::optional<std::string> readFile(const std::filesystem::path& path) {
    std::error_code error;
    // A pipe or a device could be read without end.
    if (!std::filesystem::is_regular_file(path, error)) return std::nullopt;
    const auto size = std::filesystem::file_size(path, error);
    if (error) return std::nullopt;

    std::ifstream in(path, std::ios::binary);
    if (!in) return std::nullopt;
    return readStream(in, size);
}

bool replaceFile(const std::filesystem::path& path, std::string_view content) {
    std::error_code error;
    if (path.has_parent_path()) std::filesystem::create_directories(path.parent_path(), error);

    auto temporary = path;
    temporary += ".tmp";
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        if (!out) return false;
        out.write(content.data(), static_cast<std::streamsize>(content.size()));
        out.flush();
        if (!out) return false;
    }
    std::filesystem::rename(temporary, path, error);
    return !error;
}

namespace {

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

Intake takeIn(const std::filesystem::path& path, const std::function<bool(const std::string&)>& understand) {
    std::error_code error;
    const auto status = std::filesystem::status(path, error);
    if (status.type() == std::filesystem::file_type::not_found) return Intake::Whole;

    const auto content = readFile(path);
    if (!content) return Intake::LeftInPlace;
    if (understand(*content)) return Intake::Whole;
    return setAside(path) ? Intake::MovedAside : Intake::LeftInPlace;
}

} // namespace engram
