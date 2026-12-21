#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace switchlink {

// The compressed queue excludes the packet actively being decoded. Keep
// legacy 30/60 FPS behavior and bound both depth and age in high-rate modes.
struct DecodeQueuePolicy {
    std::size_t capacity;
    uint64_t max_age_ns;

    static constexpr DecodeQueuePolicy for_stream(int requested_fps, int target_fps, bool low_latency) {
        const uint64_t periods = low_latency ? 2 : 4;
        if (requested_fps <= 60) {
            return {low_latency ? 3u : 8u, periods * (requested_fps == 30 ? 34000000ULL : 17000000ULL)};
        }
        // A host may reduce its target rate under load. Allow a little more
        // time in that case, but never exceed the existing 60 FPS age limit.
        const int rate = std::clamp(target_fps > 0 ? target_fps : requested_fps, 60, 120);
        const uint64_t budget = (periods * 1000000000ULL + rate - 1) / rate;
        return {low_latency ? 2u : 4u, budget};
    }

    constexpr bool expired(uint64_t age_ns) const { return age_ns >= max_age_ns; }

    // Retain only a fresh keyframe and its contiguous dependent frames
    // that fit in the bounded queue. Otherwise wait for a fresh keyframe.
    template <class Queue, class IsExpired>
    std::size_t recovery_start(const Queue& queue, std::size_t reserved_slots, IsExpired is_expired) const {
        const auto available = reserved_slots < capacity ? capacity - reserved_slots : 0;
        for (std::size_t i = queue.size(); i > 0; --i) {
            const auto& packet = queue[i - 1];
            if (is_expired(packet)) break;
            if (packet.keyframe && queue.size() - (i - 1) <= available) return i - 1;
        }
        return queue.size();
    }
};

} // namespace switchlink
