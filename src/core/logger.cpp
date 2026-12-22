#include "core/logger.hpp"

#include <filesystem>
#include <iomanip>
#include <sstream>
#include <vector>

namespace switchlink {

namespace {
constexpr const char* kEpochHeaderPrefix = "# LOG_START_EPOCH=";
}

Logger::~Logger() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (stream_.is_open()) {
        stream_.flush();
        stream_.close();
    }
}

bool Logger::init(const std::string& file_path, ClockFn clock_fn) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (stream_.is_open()) {
        stream_.flush();
        stream_.close();
    }

    file_path_ = file_path;
    clock_fn_ = clock_fn ? std::move(clock_fn) : []() { return std::time(nullptr); };

    std::filesystem::path p(file_path_);
    if (p.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(p.parent_path(), ec);
    }

    const std::time_t now = now_epoch_locked();
    std::time_t existing_epoch = 0;

    if (read_existing_epoch_locked(existing_epoch) &&
        now >= existing_epoch &&
        (now - existing_epoch) < kRotationPeriodSec) {
        start_epoch_ = existing_epoch;
        trim_if_too_large_locked();
        stream_.open(file_path_, std::ios::app);
        initialized_ = stream_.is_open();
        return initialized_;
    }

    if (!reset_file_locked(now)) {
        initialized_ = false;
        return false;
    }

    initialized_ = true;
    return true;
}

void Logger::log(LogLevel level, const std::string& message) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!initialized_) {
        return;
    }

    const std::time_t now = now_epoch_locked();
    if (now < start_epoch_ || (now - start_epoch_) >= kRotationPeriodSec) {
        if (!reset_file_locked(now)) {
            return;
        }
    }

    if (!stream_.is_open()) {
        stream_.open(file_path_, std::ios::app);
        if (!stream_.is_open()) {
            return;
        }
    }

    const char* prefix = "";
    switch (level) {
        case LogLevel::Info:  prefix = ""; break;
        case LogLevel::Warn:  prefix = "[WARN] "; break;
        case LogLevel::Error: prefix = "[ERROR] "; break;
    }

    stream_ << "[" << format_time(now) << "] " << prefix << message << "\n";
    const bool check_size = ++writes_since_size_check_ >= 200;
    if (level == LogLevel::Error || check_size) stream_.flush();
    if (check_size) {
        writes_since_size_check_ = 0;
        trim_if_too_large_locked();
    }
}

void Logger::flush() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (stream_.is_open()) stream_.flush();
}

bool Logger::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!initialized_) {
        return false;
    }
    const std::time_t now = now_epoch_locked();
    if (!reset_file_locked(now)) {
        return false;
    }
    stream_ << "[" << format_time(now) << "] Лог очищен пользователем\n";
    stream_.flush();
    return true;
}

std::string Logger::file_path() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return file_path_;
}

std::time_t Logger::start_epoch() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return start_epoch_;
}

bool Logger::read_existing_epoch_locked(std::time_t& out_epoch) {
    std::ifstream in(file_path_);
    if (!in.is_open()) {
        return false;
    }

    std::string first_line;
    if (!std::getline(in, first_line)) {
        return false;
    }

    const std::string prefix(kEpochHeaderPrefix);
    if (first_line.rfind(prefix, 0) != 0) {
        return false;
    }

    try {
        out_epoch = static_cast<std::time_t>(std::stoll(first_line.substr(prefix.size())));
        return out_epoch > 0;
    } catch (...) {
        return false;
    }
}

bool Logger::reset_file_locked(std::time_t now) {
    if (stream_.is_open()) {
        stream_.flush();
        stream_.close();
    }
    stream_.open(file_path_, std::ios::trunc);
    if (!stream_.is_open()) {
        return false;
    }

    start_epoch_ = now;
    writes_since_size_check_ = 0;
    stream_ << kEpochHeaderPrefix << static_cast<long long>(start_epoch_) << "\n";
    stream_.flush();
    return stream_.good();
}

void Logger::trim_if_too_large_locked() {
    std::error_code ec;
    const auto sz = std::filesystem::file_size(file_path_, ec);
    if (ec || sz <= kMaxLogBytes) {
        return;
    }
    const bool was_open = stream_.is_open();
    if (was_open) {
        stream_.flush();
        stream_.close();
    }
    std::vector<std::string> lines;
    {
        std::ifstream in(file_path_);
        std::string line;
        bool first = true;
        while (std::getline(in, line)) {
            if (first) {
                first = false;
                if (line.rfind(kEpochHeaderPrefix, 0) == 0) continue;
            }
            lines.push_back(std::move(line));
        }
    }
    const size_t drop = (lines.size() * 3) / 4; // drop oldest 75%, keep newest 25%
    std::ofstream out(file_path_, std::ios::trunc);
    if (out.is_open()) {
        out << kEpochHeaderPrefix << static_cast<long long>(start_epoch_) << "\n";
        for (size_t i = drop; i < lines.size(); ++i) {
            out << lines[i] << "\n";
        }
        out.flush();
    }
    if (was_open) {
        stream_.open(file_path_, std::ios::app);
    }
}

std::time_t Logger::now_epoch_locked() const {
    return clock_fn_ ? clock_fn_() : std::time(nullptr);
}

std::string Logger::format_time(std::time_t t) {
    std::tm tm_buf{};
    localtime_r(&t, &tm_buf);
    std::ostringstream oss;
    oss << std::setfill('0')
        << std::setw(2) << tm_buf.tm_hour << ":"
        << std::setw(2) << tm_buf.tm_min << ":"
        << std::setw(2) << tm_buf.tm_sec;
    return oss.str();
}

} // namespace switchlink
