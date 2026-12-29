#pragma once

#include "core/config.hpp"
#include "core/routes.hpp"
#include "video/nal_inspector.hpp"

#include <cstdint>
#include <mutex>
#include <string>

namespace switchlink {

struct StreamStats {
    Route route = Route::Unknown;
    double ping_ms = 0.0;
    bool streaming = false;
    std::string host_name;
    std::string status_text = "Ready";

    CodecPreference requested_codec = CodecPreference::HEVC;
    std::string negotiated_codec = "—";
    WireCodec wire_codec = WireCodec::Unknown;
    std::string decoder_backend = "—";

    int width = 0;
    int height = 0;
    int requested_fps = 60;
    double target_fps = 0.0;
    double fps = 0.0;
    double bitrate_mbps = 0.0;
    double decode_ms = 0.0;
    double gpu_ms = 0.0;
    double cpu_core0_pct = 0.0;
    double cpu_core1_pct = 0.0;
    double cpu_core2_pct = 0.0;
    uint32_t ram_used_mb = 0;
    uint32_t ram_total_mb = 0;
    uint32_t vram_used_mb = 0;
    uint32_t decode_queue_depth = 0;
    uint32_t decode_queue_capacity = 0;
    uint32_t audio_buffer_ms = 0;
    uint64_t frames_decoded = 0;
    uint64_t frames_dropped = 0;
    uint64_t frames_skipped = 0;
};

struct NetTestStats {
    static constexpr int kBucketCount = 20; // 20 x 1.0s = 20.0s

    bool active = false;
    bool finished = false;
    bool failed = false;
    std::string host_name;
    std::string status_text;

    double elapsed_sec = 0.0;
    double duration_sec = 20.0;
    uint32_t host_target_kbps = 0;

    double current_mbps = 0.0;
    double sustained_mbps = 0.0; // Conservative throughput from the steady sample window.
    double avg_mbps = 0.0;
    double peak_mbps = 0.0;
    double buckets_mbps[kBucketCount]{};
    int buckets_filled = 0;

    double ping_cur_ms = 0.0;
    double ping_min_ms = 0.0;
    double ping_avg_ms = 0.0;
    double ping_max_ms = 0.0;
    double jitter_ms = 0.0;

    double total_mb = 0.0;
    uint64_t packets_received = 0;
    uint64_t tcp_probe_failures = 0;
    double tcp_probe_failure_pct = 0.0;

    ProfilePreset rec_handheld_preset = ProfilePreset::Medium;
    StreamResolution rec_handheld_res = StreamResolution::Res720p;
    int rec_handheld_fps = 60;
    int rec_handheld_bitrate_kbps = 15000;

    ProfilePreset rec_docked_preset = ProfilePreset::High;
    StreamResolution rec_docked_res = StreamResolution::Res1080p;
    int rec_docked_fps = 60;
    int rec_docked_bitrate_kbps = 25000;
};

class TelemetryStore {
public:
    Routes routes;
    StreamStats snapshot() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return stats_;
    }

    void update(const StreamStats& next) {
        std::lock_guard<std::mutex> lock(mutex_);
        stats_ = next;
    }

    template <typename Fn>
    void modify(Fn&& fn) {
        std::lock_guard<std::mutex> lock(mutex_);
        fn(stats_);
    }

    NetTestStats net_test_snapshot() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return net_test_;
    }

    template <typename Fn>
    void modify_net_test(Fn&& fn) {
        std::lock_guard<std::mutex> lock(mutex_);
        fn(net_test_);
    }

private:
    mutable std::mutex mutex_;
    StreamStats stats_;
    NetTestStats net_test_;
};

} // namespace switchlink
