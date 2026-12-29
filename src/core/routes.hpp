#pragma once

#include <chrono>
#include <cstdint>
#include <mutex>
#include <unordered_map>

namespace switchlink {
enum class Route { Unknown, Lan, Direct, Bridge, BridgeLanTest };

inline bool via_bridge(Route route) {
    return route == Route::Bridge || route == Route::BridgeLanTest;
}

// Host byte order. A LAN test must also work when direct Steam discovery is blocked.
inline bool lan_test_peer(uint32_t local, uint32_t mask, uint32_t peer) {
    const auto first = peer >> 24;
    return local && mask && peer != local && first && first != 127 && first < 224 &&
           ((local ^ peer) & mask) == 0 && (peer & ~mask) && (peer & ~mask) != ~mask;
}

// A saved address alone never proves reachability on the current network.
struct HostRoute {
    using Clock = std::chrono::steady_clock;
    Route direct = Route::Unknown;
    Clock::time_point seen{};
    bool linked = false;
    Route recent(Clock::time_point now = Clock::now()) const {
        return now >= seen && now-seen < std::chrono::seconds(5) ? direct : Route::Unknown;
    }
};

class Routes {
public:
    HostRoute get(uint64_t id) const {
        std::lock_guard lock(mutex_);
        auto it = hosts_.find(id);
        return it == hosts_.end() ? HostRoute{} : it->second;
    }
    void observed(uint64_t id, Route route) {
        if (!id) return;
        std::lock_guard lock(mutex_);
        auto& host = hosts_[id];
        host.direct = route;
        host.seen = HostRoute::Clock::now();
    }
    void link(uint64_t id, bool linked) {
        std::lock_guard lock(mutex_);
        hosts_[id].linked = linked;
    }
    void reset() {
        std::lock_guard lock(mutex_);
        hosts_.clear();
    }
private:
    mutable std::mutex mutex_;
    std::unordered_map<uint64_t, HostRoute> hosts_;
};
} // namespace switchlink
