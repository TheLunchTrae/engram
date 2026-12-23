#pragma once

#include <chrono>
#include <cstdint>
#include <ctime>
#include <string>

namespace engram::gd {

// Milliseconds since the Unix epoch, UTC.
inline std::int64_t nowMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

// The local offset from UTC at `timeMs`, in minutes. Attempts carry it so a
// calendar day means the player's day wherever the log is read later.
inline int tzOffsetMinutes(std::int64_t timeMs) {
    const std::time_t utc = static_cast<std::time_t>(timeMs / 1000);
    std::tm local{};
#ifdef _WIN32
    if (localtime_s(&local, &utc) != 0) return 0;
    // Reading the local wall-clock fields as if they were UTC gives a time
    // that differs from the real one by exactly the offset.
    const auto shifted = _mkgmtime(&local);
#else
    if (!localtime_r(&utc, &local)) return 0;
    const auto shifted = timegm(&local);
#endif
    if (shifted == static_cast<decltype(shifted)>(-1)) return 0;
    return static_cast<int>((shifted - utc) / 60);
}

// "20261223-071500" in local time, for file names.
inline std::string fileStamp(std::int64_t timeMs) {
    const std::time_t utc = static_cast<std::time_t>(timeMs / 1000);
    std::tm local{};
#ifdef _WIN32
    if (localtime_s(&local, &utc) != 0) return std::to_string(timeMs);
#else
    if (!localtime_r(&utc, &local)) return std::to_string(timeMs);
#endif
    char buffer[32];
    if (std::strftime(buffer, sizeof(buffer), "%Y%m%d-%H%M%S", &local) == 0) return std::to_string(timeMs);
    return buffer;
}

} // namespace engram::gd
