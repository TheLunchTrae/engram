#pragma once

#include "engram/import.hpp"
#include "engram/types.hpp"

#include <filesystem>
#include <fstream>
#include <iosfwd>
#include <optional>
#include <string>
#include <string_view>

namespace engram {

// The attempt log is JSON Lines: one self-describing object per line, only
// ever appended. docs/developer/formats.md describes every field.
inline constexpr int kLogVersion = 1;

std::string encodeLine(const Attempt& attempt);
std::string encodeLine(const Aggregate& aggregate);
std::string encodeLine(const ImportMarker& marker);

// Adds one line to the log. A line that is not a record this version reads,
// or that carries a value of the wrong type or outside its range, is counted
// in malformedLines and skipped; blank lines are ignored.
void decodeLine(std::string_view line, LevelLog& log);

// Every line of a log's text.
LevelLog readLog(std::string_view text);
// A missing file is an empty log. Something that is there and is not a file,
// or a file that cannot be read to its end, gives nothing, so that it is
// never taken for an empty or a shorter log.
std::optional<LevelLog> readLogFile(const std::filesystem::path& path);

// Appends whole lines to a log file, each append as one unbuffered write, so
// a crash loses at most the line being written. The file stays open between
// lines: reopening it for every attempt would cost a file-system round trip
// at each death.
class LogWriter {
public:
    // Creates the file and its directories when missing.
    bool open(const std::filesystem::path& path);
    // `text` is one line, or several separated by newlines, without the last
    // newline. After a write that failed or was cut short, in this run or an
    // earlier one, the next append starts on a line of its own, so the
    // fragment costs one line and cannot swallow a record.
    bool append(std::string_view text);
    void close();
    bool isOpen() const { return m_out.is_open(); }

private:
    std::ofstream m_out;
    std::string m_pending;
    bool m_torn = false;
};

// A level's log on disk together with what it holds. The two stay the same:
// a record reaches memory only once its line is written, and as that line
// reads back.
class LogFile {
public:
    // Reads the log and opens it for appending. Fails, and stays closed, when
    // the file exists and cannot be read, or cannot be opened for writing.
    bool open(const std::filesystem::path& path);
    // Closes the file and forgets its contents.
    void close();
    bool isOpen() const { return m_writer.isOpen(); }
    const LevelLog& log() const { return m_log; }

    // False when the attempt is not in the log: the write failed, or the
    // reader would refuse the record. Both are counted as lost. Also false,
    // and not counted, when the file is closed.
    bool append(const Attempt& attempt);
    // The records of a history import and then its marker, as one write.
    // Records already in the log are left out, so an import that was cut
    // short can be run again without doubling what it managed to write.
    // True when the log holds the marker afterwards. Refused when an
    // unfinished import in the log came from the other source, or when the
    // reader would refuse the marker. If the write fails and the file cannot
    // be read back, the log closes.
    bool appendImport(const ImportResult& result, const ImportMarker& marker);
    // Attempts that could not be written since the log was opened.
    int lostAttempts() const { return m_lost; }

private:
    std::filesystem::path m_path;
    LevelLog m_log;
    LogWriter m_writer;
    int m_lost = 0;
};

} // namespace engram
