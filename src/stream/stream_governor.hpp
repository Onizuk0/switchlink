#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace switchlink {

struct ResolutionRung {
    uint32_t width;
    uint32_t height;
    uint32_t min_clean_kbps;
    uint32_t step_up_kbps;
};

struct StreamGovernorSample {
    uint64_t now_ms = 0;
    uint64_t dt_ms = 500;
    uint32_t rx_bitrate_kbps = 0;
    uint32_t video_rx_packets = 0;
    uint32_t video_missing_packets = 0;
    uint32_t video_discarded_slots = 0;
    uint32_t audio_missing_packets = 0;
    uint32_t audio_discarded_slots = 0;
    uint32_t audio_underruns_delta = 0;
    uint32_t keyframe_requests_delta = 0;
    uint32_t decode_drops_delta = 0;
    float ping_ms = 0.0f;
};

struct StreamGovernorDecision {
    bool cap_changed = false;
    bool config_changed = false;
    bool resolution_changed = false;
    uint32_t effective_cap_kbps = 0;
    int32_t desired_bitrate_kbps = -1;
    int32_t desired_quality = 2;
    uint32_t width = 1280;
    uint32_t height = 720;
    float loss_pct = 0.0f;
};

// Real-time "connect and play" stream stability controller:
// 1. Protects audio continuity and locked 60+ FPS delivery above raw video bitrate.
// 2. Cuts video bitrate cap FIRST on transient packet loss / window discards / audio distress.
// 3. When dynamic_resolution is enabled and congestion persists (or bitrate drops below
//    the clean-encoding floor of the current resolution), steps down ONE notch at a time
//    along a 7-level 16:9 ladder (1440p -> 1080p -> 900p -> 792p -> 720p -> 648p -> 540p).
// 4. Smoothly recovers bitrate and then resolution (one notch at a time with hysteresis)
//    once the wireless link stays loss-free.
class StreamGovernor {
public:
    static constexpr uint32_t kMinBitrateKbps = 3500u;

    static constexpr std::array<ResolutionRung, 7> kLadder = {{
        {2560u, 1440u, 18000u, 21000u},
        {1920u, 1080u, 11500u, 13800u},
        {1600u,  900u,  8500u, 10200u},
        {1408u,  792u,  6800u,  8200u},
        {1280u,  720u,  5200u,  6300u},
        {1152u,  648u,  4200u,  5100u},
        { 960u,  540u,  3500u,  4200u},
    }};

    void reset(uint32_t max_width, uint32_t max_height,
               int32_t configured_bitrate_kbps, uint32_t auto_ceiling_kbps,
               int32_t configured_quality, bool dynamic_resolution_enabled,
               uint64_t start_ms = 0) {
        max_width_ = max_width > 0 ? max_width : 1280u;
        max_height_ = max_height > 0 ? max_height : 720u;
        configured_bitrate_kbps_ = configured_bitrate_kbps;
        configured_quality_ = (configured_quality >= 1 && configured_quality <= 3) ? configured_quality : 2;
        dynamic_resolution_enabled_ = dynamic_resolution_enabled;

        if (configured_bitrate_kbps > 0) {
            ceiling_kbps_ = std::max<uint32_t>(kMinBitrateKbps, static_cast<uint32_t>(configured_bitrate_kbps));
        } else {
            ceiling_kbps_ = std::max<uint32_t>(kMinBitrateKbps, auto_ceiling_kbps > 0 ? auto_ceiling_kbps : 28000u);
        }
        current_cap_kbps_ = ceiling_kbps_;
        last_sent_cap_kbps_ = ceiling_kbps_;

        top_rung_ = find_top_rung(max_width_, max_height_);
        current_rung_ = top_rung_;

        start_ms_ = start_ms;
        last_bitrate_change_ms_ = start_ms;
        last_res_change_ms_ = start_ms;
        clean_duration_ms_ = 0;
        congested_streak_ = 0;
        clean_streak_ = 0;
        active_ = true;
    }

    StreamGovernorDecision set_dynamic_resolution(bool enabled, uint64_t now_ms) {
        StreamGovernorDecision dec = current_decision(0.0f);
        if (dynamic_resolution_enabled_ == enabled) {
            return dec;
        }
        dynamic_resolution_enabled_ = enabled;
        if (!enabled && current_rung_ != top_rung_) {
            current_rung_ = top_rung_;
            last_res_change_ms_ = now_ms;
            dec = current_decision(0.0f);
            dec.resolution_changed = true;
            dec.config_changed = true;
            last_sent_cap_kbps_ = current_cap_kbps_;
        }
        return dec;
    }

    bool active() const { return active_; }
    bool dynamic_resolution_enabled() const { return dynamic_resolution_enabled_; }
    uint32_t ceiling_kbps() const { return ceiling_kbps_; }
    uint32_t current_cap_kbps() const { return current_cap_kbps_; }
    size_t top_rung_index() const { return top_rung_; }
    size_t current_rung_index() const { return current_rung_; }

    uint32_t current_width() const {
        return current_rung_ == top_rung_ ? max_width_ : kLadder[current_rung_].width;
    }
    uint32_t current_height() const {
        return current_rung_ == top_rung_ ? max_height_ : kLadder[current_rung_].height;
    }

    StreamGovernorDecision evaluate(const StreamGovernorSample& s) {
        const uint32_t total_pkts = s.video_rx_packets + s.video_missing_packets;
        const float loss_pct = (total_pkts >= 8u)
                                   ? (100.0f * static_cast<float>(s.video_missing_packets) / static_cast<float>(total_pkts))
                                   : (s.video_missing_packets > 0 ? 5.0f : 0.0f);

        StreamGovernorDecision dec = current_decision(loss_pct);
        if (!active_) {
            return dec;
        }

        if (start_ms_ == 0) {
            start_ms_ = s.now_ms;
            last_bitrate_change_ms_ = s.now_ms;
            last_res_change_ms_ = s.now_ms;
        }
        // Ignore the first 1.5s startup handshake / initial IDR burst unless audio is already dropping.
        const bool audio_distress = (s.audio_discarded_slots > 0 || s.audio_underruns_delta > 0 ||
                                     s.audio_missing_packets >= 2);
        if (!audio_distress && s.now_ms >= start_ms_ && (s.now_ms - start_ms_) < 1500u) {
            return dec;
        }

        const bool severe = audio_distress ||
                            loss_pct >= 3.5f ||
                            s.keyframe_requests_delta >= 2u ||
                            (s.video_discarded_slots > 0 && loss_pct >= 1.5f);
        const bool moderate = !severe &&
                              (loss_pct >= 1.0f ||
                               s.video_discarded_slots > 0 ||
                               s.keyframe_requests_delta >= 1u ||
                               s.ping_ms >= 50.0f);
        const bool clean = !severe && !moderate &&
                           loss_pct < 0.25f &&
                           s.audio_missing_packets == 0 &&
                           s.decode_drops_delta == 0;

        const uint32_t prev_cap = current_cap_kbps_;
        const size_t prev_rung = current_rung_;

        if (severe || moderate) {
            clean_duration_ms_ = 0;
            clean_streak_ = 0;
            ++congested_streak_;

            const uint64_t br_cooldown = severe ? 450u : 750u;
            if (s.now_ms >= last_bitrate_change_ms_ && (s.now_ms - last_bitrate_change_ms_) >= br_cooldown) {
                uint32_t anchor = current_cap_kbps_;
                if (s.rx_bitrate_kbps >= kMinBitrateKbps && s.rx_bitrate_kbps + 1500u < current_cap_kbps_) {
                    // Anchor near actual congested throughput so the cut takes effect immediately.
                    anchor = std::max(s.rx_bitrate_kbps + 1200u, (current_cap_kbps_ * 68u) / 100u);
                }
                const uint32_t factor_pct = severe ? (audio_distress ? 70u : 74u) : 84u;
                const uint32_t next_cap = std::max(kMinBitrateKbps, (anchor * factor_pct) / 100u);
                if (next_cap < current_cap_kbps_) {
                    current_cap_kbps_ = next_cap;
                    last_bitrate_change_ms_ = s.now_ms;
                }
            }

            if (dynamic_resolution_enabled_ &&
                current_rung_ + 1u < kLadder.size() &&
                s.now_ms >= last_res_change_ms_ &&
                (s.now_ms - last_res_change_ms_) >= 2500u) {
                const uint32_t rung_floor = kLadder[current_rung_].min_clean_kbps;
                const bool below_clean_floor = (current_cap_kbps_ < rung_floor && current_cap_kbps_ < ceiling_kbps_);
                const bool persistent_congestion =
                    (congested_streak_ >= 2u && current_cap_kbps_ <= (ceiling_kbps_ * 85u) / 100u) ||
                    (audio_distress && current_cap_kbps_ <= (ceiling_kbps_ * 80u) / 100u);
                if (below_clean_floor || persistent_congestion) {
                    ++current_rung_;
                    last_res_change_ms_ = s.now_ms;
                }
            }
        } else if (clean) {
            ++clean_streak_;
            if (clean_streak_ >= 2u) {
                congested_streak_ = 0;
            }
            clean_duration_ms_ += std::max<uint64_t>(100u, s.dt_ms);

            // Step bitrate back up first after 4s of clean streaming.
            if (current_cap_kbps_ < ceiling_kbps_ &&
                clean_duration_ms_ >= 4000u &&
                s.now_ms >= last_bitrate_change_ms_ &&
                (s.now_ms - last_bitrate_change_ms_) >= 1500u) {
                const uint32_t step = std::max<uint32_t>(1500u, (current_cap_kbps_ * 12u) / 100u);
                current_cap_kbps_ = std::min(ceiling_kbps_, current_cap_kbps_ + step);
                last_bitrate_change_ms_ = s.now_ms;
            }

            // Step resolution back up one notch at a time after 7.5s of clean streaming + sufficient headroom.
            if (dynamic_resolution_enabled_ &&
                current_rung_ > top_rung_ &&
                clean_duration_ms_ >= 7500u &&
                s.now_ms >= last_res_change_ms_ &&
                (s.now_ms - last_res_change_ms_) >= 6000u) {
                const size_t next_rung = current_rung_ - 1u;
                const uint32_t required_kbps = std::min(ceiling_kbps_, kLadder[next_rung].step_up_kbps);
                if (current_cap_kbps_ >= required_kbps) {
                    current_rung_ = next_rung;
                    last_res_change_ms_ = s.now_ms;
                    // Require another clean interval before climbing a second rung.
                    clean_duration_ms_ = 4500u;
                }
            }
        } else {
            // Mild jitter (<1% loss, 0 discards): hold steady without resetting clean progress completely.
            clean_streak_ = 0;
            if (clean_duration_ms_ > s.dt_ms) {
                clean_duration_ms_ -= s.dt_ms;
            } else {
                clean_duration_ms_ = 0;
            }
        }

        dec = current_decision(loss_pct);
        dec.cap_changed = (current_cap_kbps_ != prev_cap);
        dec.resolution_changed = (current_rung_ != prev_rung);

        const uint32_t cap_delta = (current_cap_kbps_ > last_sent_cap_kbps_)
                                       ? (current_cap_kbps_ - last_sent_cap_kbps_)
                                       : (last_sent_cap_kbps_ - current_cap_kbps_);
        const bool returned_to_ceiling = (current_cap_kbps_ == ceiling_kbps_ && last_sent_cap_kbps_ != ceiling_kbps_);
        if (dec.resolution_changed || returned_to_ceiling || cap_delta >= 1200u) {
            dec.config_changed = true;
            last_sent_cap_kbps_ = current_cap_kbps_;
        }
        return dec;
    }

private:
    static size_t find_top_rung(uint32_t w, uint32_t h) {
        const uint64_t target_pixels = static_cast<uint64_t>(w) * static_cast<uint64_t>(h);
        for (size_t i = 0; i < kLadder.size(); ++i) {
            const uint64_t rung_pixels =
                static_cast<uint64_t>(kLadder[i].width) * static_cast<uint64_t>(kLadder[i].height);
            if (rung_pixels <= target_pixels) {
                return i;
            }
        }
        return kLadder.size() - 1u;
    }

    StreamGovernorDecision current_decision(float loss_pct) const {
        StreamGovernorDecision dec{};
        dec.effective_cap_kbps = current_cap_kbps_;
        if (current_cap_kbps_ < ceiling_kbps_) {
            dec.desired_bitrate_kbps = static_cast<int32_t>(current_cap_kbps_);
            dec.desired_quality = (current_cap_kbps_ <= 7500u) ? 1 : std::min<int32_t>(configured_quality_, 2);
        } else {
            dec.desired_bitrate_kbps = configured_bitrate_kbps_;
            dec.desired_quality = configured_quality_;
        }
        dec.width = current_width();
        dec.height = current_height();
        dec.loss_pct = loss_pct;
        return dec;
    }

    bool active_ = false;
    uint32_t max_width_ = 1280u;
    uint32_t max_height_ = 720u;
    int32_t configured_bitrate_kbps_ = -1;
    int32_t configured_quality_ = 2;
    bool dynamic_resolution_enabled_ = true;

    uint32_t ceiling_kbps_ = 28000u;
    uint32_t current_cap_kbps_ = 28000u;
    uint32_t last_sent_cap_kbps_ = 28000u;

    size_t top_rung_ = 4u;
    size_t current_rung_ = 4u;

    uint64_t start_ms_ = 0;
    uint64_t last_bitrate_change_ms_ = 0;
    uint64_t last_res_change_ms_ = 0;
    uint64_t clean_duration_ms_ = 0;
    uint32_t congested_streak_ = 0;
    uint32_t clean_streak_ = 0;
};

} // namespace switchlink
