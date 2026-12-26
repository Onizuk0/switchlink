#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace switchlink {

struct AudioPacerResult {
    const int16_t* pcm_data = nullptr;
    size_t pcm_frames = 0;
    bool unpause_device = false;
    bool had_underrun = false;
    bool had_overflow_trim = false;
    int32_t resample_ppm = 0;
    uint32_t estimated_queued_ms = 0;
};

// Keeps the audio playback buffer centered in a safe jitter window without clicks or pitch warble:
// 1. Holds playback paused until an initial prefill cushion is queued.
// 2. Smoothly resamples within an imperceptible +/-0.35% (+/-3500 ppm) ceiling outside a wide
//    deadband (bit-exact 1.0 inside) so PC-vs-Switch clock drift and normal Switch SDL2 audren
//    chunk drains never cause audible pitch warble or starvation.
// 3. Distinguishes normal SDL chunk pulls (packets arriving <=50ms apart) and intentional DTX
//    silence pauses (>=130ms) from true network starvation (51..129ms stall at 0 queued bytes),
//    so 14ms silence cushions are never injected into continuous music.
// 4. On extreme burst overflow (>= cap_ms), emits a 64-sample crossfaded bridge
//    from the last queued sample to the tail of the incoming frame instead of a hard drop.
class AudioPacer {
public:
    AudioPacer() {
        out_buf_.reserve(8192);
    }

    void reset(int freq, int channels, bool low_latency) {
        freq_ = freq > 0 ? freq : 48000;
        channels_ = (channels == 1 || channels == 2) ? channels : 2;
        low_latency_ = low_latency;
        started_ = false;
        ema_initialized_ = false;
        ema_queued_ms_ = 0.0;
        current_step_ = 1.0;
        phase_ = 0.0;
        has_prev_input_ = false;
        has_last_feed_ = false;
        last_feed_ms_ = 0;
        prev_in_sample_[0] = 0;
        prev_in_sample_[1] = 0;
        last_out_sample_[0] = 0;
        last_out_sample_[1] = 0;
        underruns_ = 0;
        overflow_trims_ = 0;
        out_buf_.clear();
    }

    void set_low_latency(bool low_latency) {
        low_latency_ = low_latency;
    }

    bool started() const { return started_; }
    uint64_t underruns() const { return underruns_; }
    uint64_t overflow_trims() const { return overflow_trims_; }
    double ema_queued_ms() const { return ema_queued_ms_; }
    int32_t current_resample_ppm() const {
        return static_cast<int32_t>(std::lround((current_step_ - 1.0) * 1000000.0));
    }

    AudioPacerResult process_frame(const int16_t* in_pcm, size_t in_frames,
                                   uint32_t queued_bytes_before, uint32_t cap_ms,
                                   uint64_t now_ms = 0) {
        AudioPacerResult res{};
        if (!in_pcm || in_frames == 0 || freq_ <= 0 || (channels_ != 1 && channels_ != 2)) {
            return res;
        }

        const bool has_wall_clock = (now_ms > 0);
        const bool had_prior_wall_feed = (has_wall_clock && has_last_feed_);
        const uint64_t dt_feed_ms = (had_prior_wall_feed && now_ms >= last_feed_ms_)
                                        ? (now_ms - last_feed_ms_)
                                        : 0;
        if (has_wall_clock) {
            last_feed_ms_ = now_ms;
            has_last_feed_ = true;
        }

        const uint32_t bytes_per_frame = static_cast<uint32_t>(channels_) * static_cast<uint32_t>(sizeof(int16_t));
        const uint32_t queued_frames_before = queued_bytes_before / bytes_per_frame;
        const double queued_ms_before =
            (static_cast<double>(queued_frames_before) * 1000.0) / static_cast<double>(freq_);

        const double prefill_ms = low_latency_ ? 26.0 : 48.0;
        const double target_ms = low_latency_ ? 34.0 : 62.0;
        const double deadband_ms = low_latency_ ? 10.0 : 18.0;

        out_buf_.clear();
        size_t fade_in_limit = 0;

        auto update_drift_step = [&](double ema_alpha) {
            ema_queued_ms_ = ema_initialized_
                                 ? ((1.0 - ema_alpha) * ema_queued_ms_ + ema_alpha * queued_ms_before)
                                 : queued_ms_before;
            ema_initialized_ = true;

            const double err_ms = ema_queued_ms_ - target_ms;
            double target_step = 1.0;
            if (err_ms > deadband_ms) {
                const double excess = err_ms - deadband_ms;
                target_step = 1.0 + std::min(0.0035, excess * 0.00022);
                if (cap_ms > 0 && queued_ms_before > static_cast<double>(cap_ms) * 0.85) {
                    target_step = std::max(target_step, 1.0035);
                }
            } else if (err_ms < -deadband_ms) {
                const double deficit = (-err_ms) - deadband_ms;
                target_step = 1.0 - std::min(0.0035, deficit * 0.00018);
                if (queued_ms_before < 12.0) {
                    target_step = std::min(target_step, 0.9965);
                }
            }

            current_step_ += std::clamp(target_step - current_step_, -0.0006, 0.0006);
            if (target_step == 1.0 && std::fabs(current_step_ - 1.0) < 1e-5) {
                current_step_ = 1.0;
            }
        };

        if (started_ && queued_bytes_before == 0) {
            if (had_prior_wall_feed && dt_feed_ms >= 130u) {
                // Intentional DTX / silent interval on host: resume cleanly without injecting 14ms delay
                ema_queued_ms_ = target_ms;
                ema_initialized_ = true;
                current_step_ = 1.0;
                phase_ = 0.0;
                has_prev_input_ = false;
                fade_in_limit = 32u;
            } else if (had_prior_wall_feed && dt_feed_ms <= 50u) {
                // Normal Switch SDL2 audren chunk drain: hardware DMA ring still has audio playing.
                // Never inject a 14ms zero gap into continuous music; rebuild cushion smoothly.
                update_drift_step(0.06);
            } else {
                // Genuine packet stall (or synthetic 0-timestamp unit test): smooth ramp + cushion
                res.had_underrun = true;
                ++underruns_;

                const size_t cushion_frames = std::max<size_t>(32u, static_cast<size_t>((freq_ * 14) / 1000));
                const size_t decay_frames =
                    std::min<size_t>(cushion_frames, std::max<size_t>(16u, static_cast<size_t>(freq_ / 1000)));
                for (size_t f = 0; f < decay_frames; ++f) {
                    const float w = 1.0f - static_cast<float>(f + 1) / static_cast<float>(decay_frames);
                    for (int c = 0; c < channels_; ++c) {
                        out_buf_.push_back(clamp_i16(std::lround(static_cast<float>(last_out_sample_[c]) * w)));
                    }
                }
                for (size_t f = decay_frames; f < cushion_frames; ++f) {
                    for (int c = 0; c < channels_; ++c) {
                        out_buf_.push_back(0);
                    }
                }

                fade_in_limit = 64u;
                ema_queued_ms_ = (static_cast<double>(cushion_frames) * 1000.0) / static_cast<double>(freq_);
                ema_initialized_ = true;
                current_step_ = 0.9975;
                phase_ = 0.0;
                has_prev_input_ = false;
            }
        } else if (!started_) {
            current_step_ = 1.0;
            phase_ = 0.0;
        } else {
            update_drift_step(0.12);
        }

        const size_t audio_start_idx = out_buf_.size();

        if (started_ && cap_ms > 0 && queued_ms_before >= static_cast<double>(cap_ms)) {
            // Smooth crossfade trim: blend from previous output sample into the tail
            // of the incoming frame so latency never exceeds cap_ms and waveform stays C0-continuous.
            res.had_overflow_trim = true;
            ++overflow_trims_;
            const size_t bridge_frames = std::min<size_t>(in_frames, 64u);
            const size_t tail_start = in_frames - bridge_frames;
            const int16_t anchor0 = has_prev_input_ ? prev_in_sample_[0] : in_pcm[0];
            const int16_t anchor1 = has_prev_input_ ? prev_in_sample_[1] : in_pcm[channels_ - 1];
            const int16_t anchors[2] = {anchor0, anchor1};
            for (size_t i = 0; i < bridge_frames; ++i) {
                const float alpha = static_cast<float>(i + 1) / static_cast<float>(bridge_frames);
                const size_t src_idx = (tail_start + i) * static_cast<size_t>(channels_);
                for (int c = 0; c < channels_; ++c) {
                    const float blended =
                        (1.0f - alpha) * static_cast<float>(anchors[c]) +
                        alpha * static_cast<float>(in_pcm[src_idx + static_cast<size_t>(c)]);
                    out_buf_.push_back(clamp_i16(std::lround(blended)));
                }
            }
            for (int c = 0; c < channels_; ++c) {
                prev_in_sample_[c] = in_pcm[(in_frames - 1) * static_cast<size_t>(channels_) + static_cast<size_t>(c)];
            }
            has_prev_input_ = true;
            phase_ = 0.0;
        } else if (current_step_ == 1.0 && std::fabs(phase_) < 1e-4) {
            // Bit-exact zero-overhead passthrough inside deadband.
            phase_ = 0.0;
            out_buf_.insert(out_buf_.end(), in_pcm, in_pcm + in_frames * static_cast<size_t>(channels_));
            for (int c = 0; c < channels_; ++c) {
                prev_in_sample_[c] = in_pcm[(in_frames - 1) * static_cast<size_t>(channels_) + static_cast<size_t>(c)];
            }
            has_prev_input_ = true;
        } else {
            double effective_step = current_step_;
            if (current_step_ == 1.0 && std::fabs(phase_) >= 1e-4) {
                // Gently guide fractional phase back to 0.0 so bit-exact passthrough resumes.
                effective_step = 1.0 - std::clamp(phase_ * 0.002, -0.0005, 0.0005);
            }

            auto sample_at = [&](int idx, int ch) -> float {
                if (idx < 0) {
                    return static_cast<float>(has_prev_input_ ? prev_in_sample_[ch] : in_pcm[ch]);
                }
                const size_t clamped = std::min<size_t>(static_cast<size_t>(idx), in_frames - 1);
                return static_cast<float>(in_pcm[clamped * static_cast<size_t>(channels_) + static_cast<size_t>(ch)]);
            };

            const double limit = static_cast<double>(in_frames) - 1.0;
            while (phase_ <= limit) {
                const int i0 = static_cast<int>(std::floor(phase_));
                const float frac = static_cast<float>(phase_ - static_cast<double>(i0));
                for (int c = 0; c < channels_; ++c) {
                    const float s0 = sample_at(i0, c);
                    const float s1 = sample_at(i0 + 1, c);
                    const float interp = s0 + frac * (s1 - s0);
                    out_buf_.push_back(clamp_i16(std::lround(interp)));
                }
                phase_ += effective_step;
            }
            phase_ -= static_cast<double>(in_frames);
            if (current_step_ == 1.0 && std::fabs(phase_) < 1e-4) {
                phase_ = 0.0;
            }
            for (int c = 0; c < channels_; ++c) {
                prev_in_sample_[c] = in_pcm[(in_frames - 1) * static_cast<size_t>(channels_) + static_cast<size_t>(c)];
            }
            has_prev_input_ = true;
        }

        if (fade_in_limit > 0 && out_buf_.size() > audio_start_idx) {
            const size_t avail_frames = (out_buf_.size() - audio_start_idx) / static_cast<size_t>(channels_);
            const size_t fade_frames = std::min<size_t>(avail_frames, fade_in_limit);
            for (size_t f = 0; f < fade_frames; ++f) {
                const float gain = static_cast<float>(f + 1) / static_cast<float>(fade_frames);
                const size_t base = audio_start_idx + f * static_cast<size_t>(channels_);
                for (int c = 0; c < channels_; ++c) {
                    out_buf_[base + static_cast<size_t>(c)] =
                        clamp_i16(std::lround(static_cast<float>(out_buf_[base + static_cast<size_t>(c)]) * gain));
                }
            }
        }

        const size_t out_frames = out_buf_.size() / static_cast<size_t>(channels_);
        if (out_frames > 0) {
            const size_t last_base = (out_frames - 1) * static_cast<size_t>(channels_);
            for (int c = 0; c < channels_; ++c) {
                last_out_sample_[c] = out_buf_[last_base + static_cast<size_t>(c)];
            }
        }

        const double total_queued_ms =
            (static_cast<double>(queued_frames_before + out_frames) * 1000.0) / static_cast<double>(freq_);
        if (!started_ && total_queued_ms >= prefill_ms) {
            started_ = true;
            res.unpause_device = true;
            ema_queued_ms_ = target_ms;
            ema_initialized_ = true;
        }

        res.pcm_data = out_buf_.empty() ? nullptr : out_buf_.data();
        res.pcm_frames = out_frames;
        res.resample_ppm = current_resample_ppm();
        res.estimated_queued_ms = static_cast<uint32_t>(std::max(0L, std::lround(total_queued_ms)));
        return res;
    }

private:
    static int16_t clamp_i16(long v) {
        if (v > 32767L) return 32767;
        if (v < -32768L) return -32768;
        return static_cast<int16_t>(v);
    }

    int freq_ = 48000;
    int channels_ = 2;
    bool low_latency_ = false;
    bool started_ = false;
    bool ema_initialized_ = false;
    double ema_queued_ms_ = 0.0;
    double current_step_ = 1.0;
    double phase_ = 0.0;
    bool has_prev_input_ = false;
    bool has_last_feed_ = false;
    uint64_t last_feed_ms_ = 0;
    int16_t prev_in_sample_[2]{0, 0};
    int16_t last_out_sample_[2]{0, 0};
    uint64_t underruns_ = 0;
    uint64_t overflow_trims_ = 0;
    std::vector<int16_t> out_buf_;
};

} // namespace switchlink
