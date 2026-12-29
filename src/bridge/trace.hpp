#pragma once

#include <chrono>
#include <functional>
#include <string>

namespace switchlink::bridge {
// Log only fixed stage names, numeric results and library error descriptions.
// Never pass a URL, topic, identity, endpoint or message body to the sink.
using LogSink = std::function<void(const std::string&)>;

struct Trace {
    using Clock = std::chrono::steady_clock;
    LogSink sink;
    Clock::time_point start = Clock::now();

    void operator()(const std::string& event) const {
        if (!sink) return;
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-start).count();
        sink("[Bridge] +" + std::to_string(ms) + "ms " + event);
    }

    void socket_error(const char* operation, int error) const {
        (*this)(std::string(operation) + " errno=" + std::to_string(error));
    }
};
} // namespace switchlink::bridge
