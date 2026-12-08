#include "core/ui_sounds.hpp"
#include <algorithm>
#include <cmath>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace switchlink {
namespace {

enum SndWave { SND_SINE = 0, SND_TRIANGLE = 1, SND_SQUARE = 2 };
struct SndNote { float hz, to, ms, gain, cut, at_ms, atk_ms; int wave; };

const SndNote paid_notes[] = {
    {587, 0, 170, 0.05f, 2600, 0, 5, 0},
    {880, 0, 460, 0.046f, 2800, 95, 6, 0},
    {1760, 0, 300, 0.009f, 0, 100, 8, 0},
};
const SndNote landed_notes[] = {
    {330, 620, 120, 0.018f, 1400, 0, 30, SND_TRIANGLE},
    {784, 0, 120, 0.04f, 2600, 70, 4, 0},
    {1047, 0, 130, 0.04f, 2800, 140, 4, 0},
    {1319, 0, 520, 0.044f, 3000, 210, 5, 0},
    {2638, 0, 320, 0.007f, 0, 215, 8, 0},
};
const SndNote drift_notes[]  = {{174, 155, 250, 0.034f, 640, 0, 28, 0}};
const SndNote hail_notes[]   = {{392, 0, 360, 0.051f, 560, 0, 90, 0}};
const SndNote purr_notes[]   = {{92, 0, 350, 0.046f, 1100, 0, 32, SND_TRIANGLE}};
const SndNote perk_notes[]   = {{330, 0, 360, 0.053f, 560, 0, 90, 0}};
const SndNote glide_notes[]  = {{397, 276, 205, 0.065f, 820, 0, 90, 0}};
const SndNote latch_notes[]  = {{256, 0, 90, 0.058f, 2400, 0, 10, SND_SQUARE}};
const SndNote boot_notes[]   = {{291, 0, 360, 0.043f, 560, 0, 90, 0}};

struct Biquad {
    double b0 = 0, b1 = 0, b2 = 0, a1 = 0, a2 = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    double tick(double x) {
        double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1; x1 = x; y2 = y1; y1 = y;
        return y;
    }
    void lowpass(double fs, double freq) {
        freq = std::clamp(freq, 10.0, fs * 0.45);
        double w0 = 2.0 * M_PI * freq / fs;
        double cw = std::cos(w0), alpha = std::sin(w0) * 0.5, a0 = 1.0 + alpha;
        b0 = (1.0 - cw) * 0.5 / a0; b1 = (1.0 - cw) / a0; b2 = b0;
        a1 = -2.0 * cw / a0; a2 = (1.0 - alpha) / a0;
    }
};

double poly_blep(double t, double dt) {
    if (t < dt) { t /= dt; return t + t - t * t - 1.0; }
    if (t > 1.0 - dt) { t = (t - 1.0) / dt; return t * t + t + t + 1.0; }
    return 0.0;
}

double env_at(double tr, double atk, double dur, double peak) {
    constexpr double kFl = 1e-4;
    if (tr <= 0.0) return 0.0;
    if (tr < atk) return kFl * std::pow(peak / kFl, tr / atk);
    double rel = dur - atk;
    if (rel <= 1e-9) return peak;
    double b = (tr - atk) / rel;
    return (b >= 1.0) ? kFl : (peak * std::pow(kFl / peak, b));
}

std::vector<int16_t> render_stereo(const SndNote* notes, size_t count, int rate, float vol) {
    float len_ms = 0.0f;
    for (size_t i = 0; i < count; ++i) len_ms = std::max(len_ms, notes[i].at_ms + notes[i].ms);
    const int frames = static_cast<int>((len_ms / 1000.0) * rate + 0.5) + rate / 50 + 2;
    std::vector<float> mono(static_cast<size_t>(frames), 0.0f);
    const double fs = rate;
    for (size_t idx = 0; idx < count; ++idx) {
        const SndNote& n = notes[idx];
        const double dur = n.ms / 1000.0, t0 = n.at_ms / 1000.0;
        const double k = (n.to > 0.0f) ? std::log(n.to / n.hz) : 0.0;
        const double peak = std::max(1e-4, static_cast<double>(n.gain) * vol);
        const double atk = std::clamp((n.atk_ms > 0 ? n.atk_ms : 4.0f) / 1000.0, 1e-5, dur * 0.6);
        int i0 = std::max(0, static_cast<int>(t0 * fs));
        int i1 = std::min(frames, static_cast<int>((t0 + dur) * fs));
        Biquad cut{};
        if (n.cut > 0) cut.lowpass(fs, n.cut);
        double phase = 0.0;
        for (int i = i0; i < i1; ++i) {
            const double tr = (i / fs) - t0;
            const double u = std::clamp(tr / dur, 0.0, 1.0);
            const double f = (n.to > 0.0f) ? (n.hz * std::exp(k * u)) : n.hz;
            const double dt = f / fs;
            double s = (n.wave == SND_SQUARE)
                ? ((phase < 0.5 ? 1.0 : -1.0) + poly_blep(phase, dt) - poly_blep(phase < 0.5 ? phase + 0.5 : phase - 0.5, dt))
                : ((n.wave == SND_TRIANGLE) ? (4.0 * std::fabs(phase - 0.5) - 1.0) : std::sin(2.0 * M_PI * phase));
            phase += dt;
            if (phase >= 1.0) phase -= 1.0;
            if (n.cut > 0) s = cut.tick(s);
            mono[static_cast<size_t>(i)] += static_cast<float>(s * env_at(tr, atk, dur, peak));
        }
    }
    std::vector<int16_t> out(static_cast<size_t>(frames) * 2u);
    for (int i = 0; i < frames; ++i) {
        float v = std::tanh(mono[static_cast<size_t>(i)]);
        int16_t s = static_cast<int16_t>(std::lrintf(std::clamp(v, -1.0f, 1.0f) * 32767.0f));
        out[static_cast<size_t>(i) * 2u] = s;
        out[static_cast<size_t>(i) * 2u + 1] = s;
    }
    return out;
}

} // namespace

bool UiSounds::init() {
    if (!clips_ready_) {
        constexpr float kVol = 12.5f;
        clips_[0] = render_stereo(paid_notes, 3, 48000, kVol);
        clips_[1] = render_stereo(landed_notes, 5, 48000, kVol);
        clips_[2] = render_stereo(drift_notes, 1, 48000, kVol);
        clips_[3] = render_stereo(hail_notes, 1, 48000, kVol);
        clips_[4] = render_stereo(purr_notes, 1, 48000, kVol);
        clips_[5] = render_stereo(perk_notes, 1, 48000, kVol);
        clips_[6] = render_stereo(glide_notes, 1, 48000, kVol);
        clips_[7] = render_stereo(latch_notes, 1, 48000, kVol);
        clips_[8] = render_stereo(boot_notes, 1, 48000, kVol);
        clips_ready_ = true;
    }
    resume();
    return dev_ != 0;
}

void UiSounds::suspend() {
    if (dev_ != 0) { SDL_CloseAudioDevice(dev_); dev_ = 0; }
}

void UiSounds::resume() {
    if (dev_ != 0) return;
    SDL_AudioSpec want{}, have{};
    want.freq = 48000; want.format = AUDIO_S16SYS; want.channels = 2; want.samples = 960;
    dev_ = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
    if (dev_ != 0) SDL_PauseAudioDevice(dev_, 0);
}

void UiSounds::shutdown() { suspend(); }
void UiSounds::set_volume(int percent) { volume_pct_ = std::clamp(percent, 0, 100); }

void UiSounds::play(UiSfx sfx) {
    if (dev_ == 0 || volume_pct_ <= 0) return;
    const int idx = static_cast<int>(sfx);
    if (idx < 0 || idx >= static_cast<int>(UiSfx::Count)) return;
    const uint64_t now = SDL_GetTicks64();
    if (sfx == UiSfx::Move) {
        if (now - last_move_ms_ < 55) return;
        last_move_ms_ = now;
    }
    const auto& buf = clips_[idx];
    if (buf.empty()) return;
    SDL_ClearQueuedAudio(dev_);
    if (volume_pct_ >= 100) {
        SDL_QueueAudio(dev_, buf.data(), static_cast<Uint32>(buf.size() * sizeof(int16_t)));
    } else {
        std::vector<int16_t> scaled(buf.size());
        const float g = static_cast<float>(volume_pct_) / 100.0f;
        for (size_t i = 0; i < buf.size(); ++i) scaled[i] = static_cast<int16_t>(std::lrintf(buf[i] * g));
        SDL_QueueAudio(dev_, scaled.data(), static_cast<Uint32>(scaled.size() * sizeof(int16_t)));
    }
}

} // namespace switchlink
