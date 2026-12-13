#pragma once

#include <cstdint>
#include <ctime>
#include <fstream>
#include <functional>
#include <mutex>
#include <string>

namespace switchlink {

enum class LogLevel {
    Info,
    Warn,
    Error
};

class Logger {
public:
    static constexpr std::time_t kRotationPeriodSec = 24 * 60 * 60; // 24 hours
    static constexpr size_t kMaxLogBytes = 256 * 1024; // 256 KiB

    using ClockFn = std::function<std::time_t()>;

    Logger() = default;
    ~Logger();

    bool init(const std::string& file_path, ClockFn clock_fn = nullptr);
    void log(LogLevel level, const std::string& message);
    void flush();
    bool clear();

    void info(const std::string& message)  { log(LogLevel::Info, message); }
    void warn(const std::string& message)  { log(LogLevel::Warn, message); }
    void error(const std::string& message) { log(LogLevel::Error, message); }

    std::string file_path() const;
    std::time_t start_epoch() const;

private:
    bool read_existing_epoch_locked(std::time_t& out_epoch);
    bool reset_file_locked(std::time_t now);
    void trim_if_too_large_locked();
    std::time_t now_epoch_locked() const;
    static std::string format_time(std::time_t t);

    mutable std::mutex mutex_;
    std::string file_path_;
    std::ofstream stream_;
    ClockFn clock_fn_;
    std::time_t start_epoch_ = 0;
    bool initialized_ = false;
    uint32_t writes_since_size_check_ = 0;
};

} // namespace switchlink
