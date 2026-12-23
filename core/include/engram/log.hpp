#pragma once

#include "engram/types.hpp"

#include <filesystem>
#include <fstream>
#include <iosfwd>
#include <string>
#include <string_view>
#include <vector>

namespace engram {

// The attempt log is JSON Lines: one self-describing object per line, only
// ever appended. docs/developer/formats.md describes every field.
inline constexpr int kLogVersion = 1;

std::string encodeLine(const Attempt& attempt);
std::string encodeLine(const Aggregate& aggregate);
std::string encodeLine(const ImportMarker& marker);

// Adds one line to the log. A line that is not a record this version reads is
// counted in malformedLines and skipped; blank lines are ignored.
void decodeLine(std::string_view line, LevelLog& log);

LevelLog readLog(std::istream& in);
LevelLog readLogFile(const std::filesystem::path& path);

// Appends whole lines to a log file and flushes each one, so a crash loses at
// most the line being written. The file stays open between lines: reopening
// it for every attempt would cost a file-system round trip at each death.
class LogWriter {
public:
    // Creates the file and its directories when missing. If an earlier write
    // was cut short, the torn line is closed first so that it cannot swallow
    // the next record.
    bool open(const std::filesystem::path& path);
    bool append(std::string_view line);
    void close();
    bool isOpen() const { return m_out.is_open(); }

private:
    std::ofstream m_out;
};

// Opens, appends every line and closes.
bool appendLines(const std::filesystem::path& path, const std::vector<std::string>& lines);

} // namespace engram
