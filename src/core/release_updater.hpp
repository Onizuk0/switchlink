#pragma once

#include <atomic>
#include <thread>

namespace switchlink {

enum class UpdateStatus { Idle, Checking, Downloading, Current, Installed, Failed };

class Logger;

class ReleaseUpdater {
public:
    ~ReleaseUpdater();
    void start(Logger& logger);
    void stop();
    UpdateStatus status() const { return status_.load(); }

private:
    std::atomic<UpdateStatus> status_{UpdateStatus::Idle};
    std::atomic<bool> cancelled_{false};
    std::thread worker_;
};

} // namespace switchlink
