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
// 1. Drives Steam's encoder in explicit capped-VBR mode at full ceiling (28-35 Mbps on Auto)
//    so low-motion VBR scenes (visual novels, menus, 2D games) always keep instant burst headroom
//    instead of suffering Steam's legacy 3 Mbps Autodetect ramp-up grain/blur.
// 2. Reacts ONLY to genuine wire packet loss (video missing packets / wire audio discards),
//    never cutting bitrate on 0% loss VBR dips or local SDL chunk drains.
// 3. When dynamic_resolution is disabled, enforces a resolution-appropriate clean bitrate floor
//    and preserves encoder quality preset so 1080p never collapses into macroblock blur.
// 4. When dynamic_resolution is enabled and congestion persists, steps down ONE notch at a time
//    along a 7-level 16:9 ladder and smoothly recovers bitrate and resolution once loss clears.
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
        last_config_send_ms_ = start_ms;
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
        bool changed = false;
        if (!enabled) {
            if (current_rung_ != top_rung_) {
                current_rung_ = top_rung_;
                last_res_change_ms_ = now_ms;
                changed = true;
            }
            const uint32_t fixed_floor =
                std::min(ceiling_kbps_, std::max(kMinBitrateKbps, (kLadder[top_rung_].min_clean_kbps * 70u) / 100u));
            if (current_cap_kbps_ < fixed_floor) {
                current_cap_kbps_ = fixed_floor;
                last_bitrate_change_ms_ = now_ms;
                changed = true;
            }
        }
        if (changed) {
            dec = current_decision(0.0f);
            dec.resolution_changed = true;
            dec.cap_changed = true;
            dec.config_changed = true;
            last_sent_cap_kbps_ = current_cap_kbps_;
            last_config_send_ms_ = now_ms;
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
            last_config_send_ms_ = s.now_ms;
        }

        // Only count audio distress when actual wire audio packets/slots were lost (never on 0-loss SDL pulls).
        const bool audio_distress =
            (s.audio_discarded_slots > 0 && (s.audio_missing_packets > 0 || s.audio_underruns_delta > 0)) ||
            (s.audio_missing_packets >= 3u);

        // Ignore the first 2.0s after video start (initial IDR burst) unless wire audio is already dropping.
        if (!audio_distress && s.now_ms >= start_ms_ && (s.now_ms - start_ms_) < 2000u) {
            return dec;
        }

        const bool severe = audio_distress ||
                            loss_pct >= 3.5f ||
                            (s.keyframe_requests_delta >= 2u && s.video_missing_packets > 0) ||
                            (s.video_discarded_slots > 0 && loss_pct >= 1.5f);
        const bool moderate = !severe &&
                              (loss_pct >= 1.2f ||
                               (s.video_discarded_slots > 0 && s.video_missing_packets > 0) ||
                               (s.keyframe_requests_delta >= 1u && s.video_missing_packets > 0) ||
                               (s.ping_ms >= 65.0f && loss_pct >= 0.5f));
        const bool clean = !severe && !moderate &&
                           loss_pct < 0.30f &&
                           s.audio_missing_packets == 0 &&
                           s.decode_drops_delta == 0;

        const uint32_t prev_cap = current_cap_kbps_;
        const size_t prev_rung = current_rung_;

        if (severe || moderate) {
            clean_duration_ms_ = 0;
            clean_streak_ = 0;
            ++congested_streak_;

            const uint64_t br_cooldown = severe ? 650u : 1000u;
            if (s.now_ms >= last_bitrate_change_ms_ && (s.now_ms - last_bitrate_change_ms_) >= br_cooldown) {
                uint32_t anchor = current_cap_kbps_;
                // Never anchor to VBR rx_bitrate_kbps on static/low-motion scenes; only anchor when
                // high packet loss (>=10%) occurs under active multi-Mbps load.
                if (loss_pct >= 10.0f && s.rx_bitrate_kbps >= 6000u && s.rx_bitrate_kbps + 2000u < current_cap_kbps_) {
                    anchor = std::max(s.rx_bitrate_kbps + 1500u, (current_cap_kbps_ * 72u) / 100u);
                }
                const uint32_t factor_pct = severe ? (audio_distress ? 74u : 78u) : 88u;

                uint32_t min_floor = kMinBitrateKbps;
                if (!dynamic_resolution_enabled_) {
                    const uint32_t clean_70 = (kLadder[top_rung_].min_clean_kbps * 70u) / 100u;
                    const uint32_t emergency_floor = (kLadder[top_rung_].min_clean_kbps * 48u) / 100u;
                    const bool extreme_loss = (loss_pct >= 8.0f || (audio_distress && congested_streak_ >= 5u));
                    min_floor = std::min(ceiling_kbps_,
                                         std::max(kMinBitrateKbps, extreme_loss ? emergency_floor : clean_70));
                }

                const uint32_t next_cap = std::max(min_floor, (anchor * factor_pct) / 100u);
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

            // Step bitrate back up first after 3.5s of clean streaming.
            if (current_cap_kbps_ < ceiling_kbps_ &&
                clean_duration_ms_ >= 3500u &&
                s.now_ms >= last_bitrate_change_ms_ &&
                (s.now_ms - last_bitrate_change_ms_) >= 1400u) {
                const uint32_t step = std::max<uint32_t>(1800u, (current_cap_kbps_ * 14u) / 100u);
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
            // Mild jitter (<1.2% loss, 0 discards): hold steady without resetting clean progress completely.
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
        const bool config_cooldown_ok = (s.now_ms >= last_config_send_ms_ && (s.now_ms - last_config_send_ms_) >= 2500u);
        if (dec.resolution_changed || returned_to_ceiling || (cap_delta >= 2200u && config_cooldown_ok)) {
            dec.config_changed = true;
            last_sent_cap_kbps_ = current_cap_kbps_;
            last_config_send_ms_ = s.now_ms;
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
        dec.desired_bitrate_kbps = static_cast<int32_t>(current_cap_kbps_);
        if (current_cap_kbps_ <= 5000u && congested_streak_ >= 3u) {
            dec.desired_quality = 1;
        } else if (current_cap_kbps_ < (ceiling_kbps_ * 55u) / 100u) {
            dec.desired_quality = std::max<int32_t>(2, configured_quality_ - 1);
        } else {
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
    uint64_t last_config_send_ms_ = 0;
    uint64_t clean_duration_ms_ = 0;
    uint32_t congested_streak_ = 0;
    uint32_t clean_streak_ = 0;
};

} // namespace switchlink
