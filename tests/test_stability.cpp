#include "test_framework.hpp"
#include "core/config.hpp"
#include "stream/audio_pacer.hpp"
#include "stream/stream_governor.hpp"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>

extern "C" {
#include "crypto.h"
#include "ihs_queue.h"
#include "session/frame.h"
#include "session/packet.h"
#include "session/session_pri.h"
#include "session/window.h"

static uint64_t g_test_timer_now_ms = 1000;
uint64_t IHS_TimerNow() {
    return g_test_timer_now_ms;
}
}

using namespace switchlink;

namespace {

struct TestQueueVal {
    int value;
};

static bool match_int_pred(IHS_QueueItem* item, void* ctx) {
    return reinterpret_cast<TestQueueVal*>(item)->value == *static_cast<int*>(ctx);
}

static bool match_even_pred(IHS_QueueItem* item, void*) {
    return (reinterpret_cast<TestQueueVal*>(item)->value % 2) == 0;
}

static void noop_destroy(IHS_QueueItem*, void* ctx) {
    if (ctx) {
        ++(*static_cast<int*>(ctx));
    }
}

static IHS_SessionPacket make_test_packet(uint16_t pkt_id, uint32_t ts, uint8_t payload_byte,
                                          IHS_SessionPacketType type = IHS_SessionPacketTypeUnreliable,
                                          int16_t frag_id = 0) {
    IHS_SessionPacket pkt{};
    pkt.header.type = type;
    pkt.header.packetId = pkt_id;
    pkt.header.fragmentId = frag_id;
    pkt.header.sendTimestamp = ts;
    IHS_BufferInit(&pkt.body, 16, 64);
    IHS_BufferAppendMem(&pkt.body, &payload_byte, 1);
    return pkt;
}

} // namespace

SL_TEST("Config: dynamic_resolution defaults, preset preservation, and 12/14-field persistence") {
    AppConfig cfg;
    SL_EXPECT(cfg.handheld.dynamic_resolution);
    SL_EXPECT(cfg.docked.dynamic_resolution);

    cfg.handheld.dynamic_resolution = false;
    cfg.handheld.apply_preset(ProfilePreset::High, false);
    SL_EXPECT(!cfg.handheld.dynamic_resolution);
    SL_EXPECT(cfg.handheld.preset == ProfilePreset::High);

    cfg.docked.dynamic_resolution = true;
    GameProfile gp{99001, cfg.handheld, cfg.docked};
    gp.handheld.dynamic_resolution = true;
    gp.docked.dynamic_resolution = false;
    cfg.save_game_profile(gp);

    const std::string path = "/tmp/sl_test_dyn_res_cfg.ini";
    SL_EXPECT(cfg.save(path));

    AppConfig loaded;
    SL_EXPECT(loaded.load(path));
    std::filesystem::remove(path);

    SL_EXPECT(!loaded.handheld.dynamic_resolution);
    SL_EXPECT(loaded.docked.dynamic_resolution);
    const auto* saved_gp = loaded.find_game_profile(99001);
    SL_EXPECT(saved_gp != nullptr);
    SL_EXPECT(saved_gp->handheld.dynamic_resolution);
    SL_EXPECT(!saved_gp->docked.dynamic_resolution);

    // Legacy 12-field game_profile line without trailing dynamic_res flags defaults to true
    {
        std::ofstream f(path);
        f << "game_profile=777 2 1 60 22000 1 2 2 2 60 30000 1 2\n";
    }
    AppConfig legacy;
    SL_EXPECT(legacy.load(path));
    std::filesystem::remove(path);
    const auto* leg_gp = legacy.find_game_profile(777);
    SL_EXPECT(leg_gp != nullptr);
    SL_EXPECT(leg_gp->handheld.dynamic_resolution);
    SL_EXPECT(leg_gp->docked.dynamic_resolution);
}

SL_TEST("AudioPacer: prefill gating and bit-exact passthrough inside deadband") {
    AudioPacer pacer;
    pacer.reset(48000, 2, false);
    SL_EXPECT(!pacer.started());

    // 10ms stereo frame = 480 frames (1920 bytes)
    std::vector<int16_t> frame(480 * 2);
    for (size_t i = 0; i < frame.size(); ++i) {
        frame[i] = static_cast<int16_t>((static_cast<int>(i) * 37) % 16000 - 8000);
    }

    uint32_t queued_bytes = 0;
    // Frame 1 (10ms): below 38ms prefill -> stays paused
    auto r1 = pacer.process_frame(frame.data(), 480, queued_bytes, 125);
    SL_EXPECT(!r1.unpause_device);
    SL_EXPECT(!pacer.started());
    SL_EXPECT_EQ(r1.pcm_frames, 480u);
    queued_bytes += static_cast<uint32_t>(r1.pcm_frames * 4);

    // Frame 2 (20ms), Frame 3 (30ms), Frame 4 (40ms): still below 45ms prefill -> paused
    auto r2 = pacer.process_frame(frame.data(), 480, queued_bytes, 125);
    queued_bytes += static_cast<uint32_t>(r2.pcm_frames * 4);
    auto r3 = pacer.process_frame(frame.data(), 480, queued_bytes, 125);
    queued_bytes += static_cast<uint32_t>(r3.pcm_frames * 4);
    auto r4 = pacer.process_frame(frame.data(), 480, queued_bytes, 125);
    queued_bytes += static_cast<uint32_t>(r4.pcm_frames * 4);
    SL_EXPECT(!r2.unpause_device && !r3.unpause_device && !r4.unpause_device);

    // Frame 5 (50ms >= 45ms prefill): unpauses exactly once inside the deadband
    auto r4b = pacer.process_frame(frame.data(), 480, queued_bytes, 125);
    SL_EXPECT(r4b.unpause_device);
    SL_EXPECT(pacer.started());

    // Steady-state at 55ms target (2640 frames * 4 = 10560 bytes): bit-exact passthrough
    auto r5 = pacer.process_frame(frame.data(), 480, 2640 * 4, 125);
    SL_EXPECT(!r5.unpause_device);
    SL_EXPECT_EQ(r5.resample_ppm, 0);
    SL_EXPECT_EQ(r5.pcm_frames, 480u);
    SL_EXPECT_EQ(std::memcmp(r5.pcm_data, frame.data(), 480 * 2 * sizeof(int16_t)), 0);
}

SL_TEST("AudioPacer: bidirectional clock-drift resampling preserves C0 sine continuity without clicks") {
    AudioPacer pacer;
    pacer.reset(48000, 2, false);

    constexpr double kPi = 3.14159265358979323846;
    constexpr double kFreq = 440.0;
    constexpr double kAmp = 18000.0;
    uint64_t sample_cursor = 0;

    auto make_sine_packet = [&](std::vector<int16_t>& dst, size_t frames) {
        dst.resize(frames * 2);
        for (size_t i = 0; i < frames; ++i) {
            const int16_t s = static_cast<int16_t>(std::lround(
                kAmp * std::sin(2.0 * kPi * kFreq * static_cast<double>(sample_cursor++) / 48000.0)));
            dst[i * 2] = s;
            dst[i * 2 + 1] = s;
        }
    };

    std::vector<int16_t> pkt;
    // Prefill to 50ms (5 packets)
    uint32_t q_bytes = 0;
    for (int i = 0; i < 5; ++i) {
        make_sine_packet(pkt, 480);
        auto r = pacer.process_frame(pkt.data(), 480, q_bytes, 125);
        q_bytes += static_cast<uint32_t>(r.pcm_frames * 4);
    }
    SL_EXPECT(pacer.started());

    int16_t prev_sample = pkt.back();
    int32_t max_jump = 0;

    // 1. High buffer (95ms -> 4560 frames * 4 bytes): pacer must speed up (output fewer frames) smoothly
    size_t total_in = 0, total_out_high = 0;
    for (int i = 0; i < 40; ++i) {
        make_sine_packet(pkt, 480);
        auto r = pacer.process_frame(pkt.data(), 480, 4560 * 4, 125);
        total_in += 480;
        total_out_high += r.pcm_frames;
        for (size_t f = 0; f < r.pcm_frames; ++f) {
            const int16_t cur = r.pcm_data[f * 2];
            max_jump = std::max<int32_t>(max_jump, std::abs(static_cast<int32_t>(cur) - static_cast<int32_t>(prev_sample)));
            prev_sample = cur;
        }
    }
    SL_EXPECT(total_out_high < total_in);
    SL_EXPECT(pacer.current_resample_ppm() > 0);

    // 2. Low buffer (15ms -> 720 frames * 4 bytes, fast Switch DAC drift): pacer must stretch (output more frames)
    size_t total_out_low = 0;
    for (int i = 0; i < 60; ++i) {
        make_sine_packet(pkt, 480);
        auto r = pacer.process_frame(pkt.data(), 480, 720 * 4, 125);
        total_out_low += r.pcm_frames;
        for (size_t f = 0; f < r.pcm_frames; ++f) {
            const int16_t cur = r.pcm_data[f * 2];
            max_jump = std::max<int32_t>(max_jump, std::abs(static_cast<int32_t>(cur) - static_cast<int32_t>(prev_sample)));
            prev_sample = cur;
        }
    }
    SL_EXPECT(total_out_low > 60u * 480u);
    SL_EXPECT(pacer.current_resample_ppm() < 0);

    // Analytical max slope of 440Hz sine at 48kHz with A=18000 is ~1037/sample;
    // any click/drop discontinuity would jump by thousands (up to 36000).
    SL_EXPECT(max_jump < 1350);
}

SL_TEST("AudioPacer: underrun cushion and overflow crossfade avoid hard waveform jumps") {
    AudioPacer pacer;
    pacer.reset(48000, 2, false);

    std::vector<int16_t> constant_hi(480 * 2, 12000);
    uint32_t q_bytes = 0;
    for (int i = 0; i < 5; ++i) {
        auto r = pacer.process_frame(constant_hi.data(), 480, q_bytes, 125);
        q_bytes += static_cast<uint32_t>(r.pcm_frames * 4);
    }
    SL_EXPECT(pacer.started());

    // Simulate hardware underrun (queued_bytes_before == 0)
    auto under = pacer.process_frame(constant_hi.data(), 480, 0, 125);
    SL_EXPECT(under.had_underrun);
    SL_EXPECT_EQ(pacer.underruns(), 1u);
    SL_EXPECT(under.pcm_frames > 480u + 600u); // 14ms cushion (~672 frames) + incoming audio
    // First sample ramps smoothly down from 12000 rather than snapping to 0
    SL_EXPECT(under.pcm_data[0] > 10000 && under.pcm_data[0] < 12000);

    // Simulate extreme burst overflow (queued >= 125ms = 6000 frames * 4 bytes)
    std::vector<int16_t> constant_lo(480 * 2, -12000);
    auto over = pacer.process_frame(constant_lo.data(), 480, 6200 * 4, 125);
    SL_EXPECT(over.had_overflow_trim);
    SL_EXPECT_EQ(over.pcm_frames, 64u);
    // Crossfade starts near +12000 and ends at -12000
    SL_EXPECT(over.pcm_data[0] > 10000);
    SL_EXPECT_EQ(over.pcm_data[(over.pcm_frames - 1) * 2], -12000);
}

SL_TEST("StreamGovernor: bitrate-first cuts, multi-level 16:9 step-down ladder, and step-up recovery") {
    StreamGovernor gov;
    gov.reset(1920, 1080, -1, 28000, 2, true, 1000);
    SL_EXPECT_EQ(gov.current_width(), 1920u);
    SL_EXPECT_EQ(gov.current_height(), 1080u);
    SL_EXPECT_EQ(gov.current_cap_kbps(), 28000u);

    uint64_t t = 3000;
    // 1. First moderate congestion blip: cuts bitrate cap FIRST while keeping 1920x1080!
    StreamGovernorSample s{};
    s.now_ms = t;
    s.dt_ms = 500;
    s.rx_bitrate_kbps = 22000;
    s.video_rx_packets = 98;
    s.video_missing_packets = 2; // 2% loss
    s.ping_ms = 8.0f;
    auto d1 = gov.evaluate(s);
    SL_EXPECT(d1.cap_changed);
    SL_EXPECT(d1.effective_cap_kbps < 28000u);
    SL_EXPECT(!d1.resolution_changed);
    SL_EXPECT_EQ(d1.width, 1920u);
    SL_EXPECT_EQ(d1.height, 1080u);

    // 2. Sustained congestion: steps smoothly down one 16:9 rung at a time (1080p -> 900p -> 792p -> 720p)
    std::vector<uint32_t> observed_heights{1080u};
    for (int step = 0; step < 18; ++step) {
        t += 1000;
        s.now_ms = t;
        s.rx_bitrate_kbps = std::max<uint32_t>(4500u, gov.current_cap_kbps() - 1000u);
        s.video_rx_packets = 95;
        s.video_missing_packets = 5; // 5% loss
        s.video_discarded_slots = 8;
        auto d = gov.evaluate(s);
        if (d.height != observed_heights.back()) {
            observed_heights.push_back(d.height);
        }
        if (d.height == 720u) {
            break;
        }
    }
    // Must pass through intermediate levels 900p and 792p — NEVER jump 1080p -> 720p!
    SL_EXPECT_EQ(observed_heights.size(), 4u);
    SL_EXPECT_EQ(observed_heights[0], 1080u);
    SL_EXPECT_EQ(observed_heights[1], 900u);
    SL_EXPECT_EQ(observed_heights[2], 792u);
    SL_EXPECT_EQ(observed_heights[3], 720u);

    // 3. Clean recovery: recovers bitrate cap back to 28000 and steps resolution up 720p -> 792p -> 900p -> 1080p
    std::vector<uint32_t> recovery_heights{gov.current_height()};
    for (int step = 0; step < 60; ++step) {
        t += 500;
        StreamGovernorSample clean{};
        clean.now_ms = t;
        clean.dt_ms = 500;
        clean.rx_bitrate_kbps = 14000;
        clean.video_rx_packets = 200;
        clean.video_missing_packets = 0;
        clean.ping_ms = 3.0f;
        auto d = gov.evaluate(clean);
        if (d.height != recovery_heights.back()) {
            recovery_heights.push_back(d.height);
        }
    }
    SL_EXPECT_EQ(gov.current_cap_kbps(), 28000u);
    SL_EXPECT_EQ(recovery_heights.size(), 4u);
    SL_EXPECT_EQ(recovery_heights[0], 720u);
    SL_EXPECT_EQ(recovery_heights[1], 792u);
    SL_EXPECT_EQ(recovery_heights[2], 900u);
    SL_EXPECT_EQ(recovery_heights[3], 1080u);
}

SL_TEST("StreamGovernor: audio distress triggers immediate bitrate cut & disabled toggle locks resolution") {
    StreamGovernor gov;
    gov.reset(1920, 1080, 25000, 25000, 3, false, 1000);

    // Even with 0% video loss, audio underrun/discard cuts video bitrate immediately, while resolution stays locked
    for (int i = 0; i < 8; ++i) {
        StreamGovernorSample s{};
        s.now_ms = 3000 + static_cast<uint64_t>(i) * 1000u;
        s.dt_ms = 500;
        s.rx_bitrate_kbps = gov.current_cap_kbps();
        s.video_rx_packets = 150;
        s.video_missing_packets = 0;
        s.audio_discarded_slots = 2;
        s.audio_underruns_delta = 1;
        auto d = gov.evaluate(s);
        SL_EXPECT_EQ(d.width, 1920u);
        SL_EXPECT_EQ(d.height, 1080u);
    }
    SL_EXPECT(gov.current_cap_kbps() < 15000u);

    // Turning dynamic resolution OFF while stepped down immediately restores native resolution
    gov.reset(1920, 1080, -1, 20000, 2, true, 1000);
    for (int i = 0; i < 6; ++i) {
        StreamGovernorSample s{};
        s.now_ms = 3000 + static_cast<uint64_t>(i) * 1000u;
        s.dt_ms = 500;
        s.video_rx_packets = 80;
        s.video_missing_packets = 10;
        gov.evaluate(s);
    }
    SL_EXPECT(gov.current_height() < 1080u);
    auto restored = gov.set_dynamic_resolution(false, 12000);
    SL_EXPECT(restored.resolution_changed);
    SL_EXPECT(restored.config_changed);
    SL_EXPECT_EQ(restored.width, 1920u);
    SL_EXPECT_EQ(restored.height, 1080u);
}

SL_TEST("ihslib: IHS_Queue O(1) tail pointer handles append, poll, pollBy, and pollEach") {
    IHS_Queue* q = IHS_QueueCreate(sizeof(TestQueueVal));
    SL_EXPECT(IHS_QueueIsEmpty(q));

    for (int i = 1; i <= 5; ++i) {
        auto* item = reinterpret_cast<TestQueueVal*>(IHS_QueueItemObtain(q));
        item->value = i;
        IHS_QueueAppend(q, reinterpret_cast<IHS_QueueItem*>(item));
    }
    SL_EXPECT(!IHS_QueueIsEmpty(q));

    // PollBy removing tail element (5), then head element (1)
    int target = 5;
    auto* tail_item = reinterpret_cast<TestQueueVal*>(IHS_QueuePollBy(q, match_int_pred, &target));
    SL_EXPECT(tail_item != nullptr && tail_item->value == 5);
    IHS_QueueItemFree(reinterpret_cast<IHS_QueueItem*>(tail_item));

    target = 1;
    auto* head_item = reinterpret_cast<TestQueueVal*>(IHS_QueuePollBy(q, match_int_pred, &target));
    SL_EXPECT(head_item != nullptr && head_item->value == 1);
    IHS_QueueItemFree(reinterpret_cast<IHS_QueueItem*>(head_item));

    // Append 6 after tail removal to verify tail pointer was updated to 4
    auto* six = reinterpret_cast<TestQueueVal*>(IHS_QueueItemObtain(q));
    six->value = 6;
    IHS_QueueAppend(q, reinterpret_cast<IHS_QueueItem*>(six));

    // PollEach removing even elements (2, 4, 6), leaving only 3
    int destroyed = 0;
    IHS_QueuePollEach(q, match_even_pred, nullptr, noop_destroy, &destroyed);
    SL_EXPECT_EQ(destroyed, 3);

    // Append 7 after PollEach removed the tail (6)
    auto* seven = reinterpret_cast<TestQueueVal*>(IHS_QueueItemObtain(q));
    seven->value = 7;
    IHS_QueueAppend(q, reinterpret_cast<IHS_QueueItem*>(seven));

    auto* first = reinterpret_cast<TestQueueVal*>(IHS_QueuePoll(q));
    auto* second = reinterpret_cast<TestQueueVal*>(IHS_QueuePoll(q));
    SL_EXPECT(first != nullptr && first->value == 3);
    SL_EXPECT(second != nullptr && second->value == 7);
    SL_EXPECT(IHS_QueuePoll(q) == nullptr);
    SL_EXPECT(IHS_QueueIsEmpty(q));

    IHS_QueueItemFree(reinterpret_cast<IHS_QueueItem*>(first));
    IHS_QueueItemFree(reinterpret_cast<IHS_QueueItem*>(second));
    IHS_QueueDestroy(q, nullptr, nullptr);
}

SL_TEST("ihslib: PacketsWindow wraps cleanly at exact capacity and counts true missing wire holes") {
    g_test_timer_now_ms = 1000;
    // Small capacity=4 exercises AdvancePos wrap at pos == capacity (4 -> 0) immediately
    IHS_SessionPacketsWindow* win = IHS_SessionPacketsWindowCreate(4);
    IHS_SessionFrame frame{};
    IHS_BufferInit(&frame.body, 16, 256);

    for (uint16_t id = 0; id < 12; ++id) {
        IHS_SessionPacket pkt = make_test_packet(id, 1000u + id * 100u, static_cast<uint8_t>(id & 0xFF));
        SL_EXPECT(IHS_SessionPacketsWindowAdd(win, &pkt));
        SL_EXPECT(IHS_SessionPacketsWindowPoll(win, &frame));
        SL_EXPECT_EQ(frame.body.size, 1u);
        SL_EXPECT_EQ(IHS_BufferPointer(&frame.body)[0], static_cast<uint8_t>(id & 0xFF));
        IHS_SessionPacketsWindowReleaseFrame(&frame);
    }
    SL_EXPECT_EQ(IHS_SessionPacketsWindowSize(win), 0u);

    // Full-capacity 4-fragment frame starting right at wrap boundary (packetIds 12..15)
    IHS_SessionPacket f0 = make_test_packet(12, 2000u, 0x10, IHS_SessionPacketTypeUnreliable, 3);
    IHS_SessionPacket f1 = make_test_packet(13, 2000u, 0x20, IHS_SessionPacketTypeUnreliableFrag, 0);
    IHS_SessionPacket f2 = make_test_packet(14, 2000u, 0x30, IHS_SessionPacketTypeUnreliableFrag, 1);
    IHS_SessionPacket f3 = make_test_packet(15, 2000u, 0x40, IHS_SessionPacketTypeUnreliableFrag, 2);
    SL_EXPECT(IHS_SessionPacketsWindowAdd(win, &f0));
    SL_EXPECT(IHS_SessionPacketsWindowAdd(win, &f1));
    SL_EXPECT(IHS_SessionPacketsWindowAdd(win, &f2));
    SL_EXPECT(IHS_SessionPacketsWindowAdd(win, &f3));
    SL_EXPECT_EQ(IHS_SessionPacketsWindowSize(win), 4u);
    SL_EXPECT(IHS_SessionPacketsWindowPoll(win, &frame));
    SL_EXPECT_EQ(frame.body.size, 4u);
    IHS_SessionPacketsWindowReleaseFrame(&frame);
    SL_EXPECT_EQ(IHS_SessionPacketsWindowSize(win), 0u);

    // Multi-fragment frame at packetId=16 (2 fragments: 16=head(fragId=1), 17=missing hole!), followed by packetId=18
    IHS_SessionPacket head_pkt = make_test_packet(16, 5000u, 0xAA, IHS_SessionPacketTypeUnreliable, 1);
    SL_EXPECT(IHS_SessionPacketsWindowAdd(win, &head_pkt));
    // Skip packetId=17 (lost on Wi-Fi), insert packetId=18 with timestamp +5000 ticks (~76ms later)
    g_test_timer_now_ms = 1080;
    IHS_SessionPacket next_pkt = make_test_packet(18, 10000u, 0xBB, IHS_SessionPacketTypeUnreliable, 0);
    SL_EXPECT(IHS_SessionPacketsWindowAdd(win, &next_pkt));

    uint16_t missing_holes = 0;
    // Discard threshold 35ms (~2293 ticks): drops packet 12 (received) + slot 13 (1 missing hole!), leaves packet 14 pollable
    const uint16_t discarded = IHS_SessionPacketsWindowDiscardEx(win, 2293u, &missing_holes);
    SL_EXPECT_EQ(discarded, 2u);
    SL_EXPECT_EQ(missing_holes, 1u);
    SL_EXPECT(IHS_SessionPacketsWindowPoll(win, &frame));
    SL_EXPECT_EQ(IHS_BufferPointer(&frame.body)[0], 0xBB);
    IHS_SessionPacketsWindowReleaseFrame(&frame);

    IHS_BufferClear(&frame.body, true);
    IHS_SessionPacketsWindowDestroy(win);
}

SL_TEST("AudioPacer: normal Switch SDL chunk drains & DTX pauses avoid false underruns and cap pitch <= 3500 ppm") {
    AudioPacer pacer;
    pacer.reset(48000, 2, false);

    constexpr double kPi = 3.14159265358979323846;
    uint64_t cursor = 0;
    auto next_sine = [&](std::vector<int16_t>& buf, size_t frames) {
        buf.resize(frames * 2);
        for (size_t i = 0; i < frames; ++i) {
            const int16_t s = static_cast<int16_t>(
                std::lround(16000.0 * std::sin(2.0 * kPi * 440.0 * static_cast<double>(cursor++) / 48000.0)));
            buf[i * 2] = s;
            buf[i * 2 + 1] = s;
        }
    };

    std::vector<int16_t> pkt;
    uint64_t t_ms = 1000;
    uint32_t q_bytes = 0;
    for (int i = 0; i < 5; ++i) {
        next_sine(pkt, 480);
        auto r = pacer.process_frame(pkt.data(), 480, q_bytes, 125, t_ms);
        q_bytes += static_cast<uint32_t>(r.pcm_frames * 4);
        t_ms += 10;
    }
    SL_EXPECT(pacer.started());

    // 1. Normal Switch SDL2 audren chunk drain: queued_bytes hits 0 while packets arrive right on 10ms schedule!
    // Must NOT count an underrun, must NOT inject a 14ms silence gap, and must keep waveform C0-continuous.
    int16_t prev = pkt.back();
    next_sine(pkt, 480);
    auto sdl_drain = pacer.process_frame(pkt.data(), 480, 0, 125, t_ms);
    SL_EXPECT(!sdl_drain.had_underrun);
    SL_EXPECT_EQ(pacer.underruns(), 0u);
    SL_EXPECT(sdl_drain.pcm_frames >= 478u && sdl_drain.pcm_frames <= 483u);
    int32_t max_jump = 0;
    for (size_t f = 0; f < sdl_drain.pcm_frames; ++f) {
        const int16_t cur = sdl_drain.pcm_data[f * 2];
        max_jump = std::max<int32_t>(max_jump, std::abs(static_cast<int32_t>(cur) - static_cast<int32_t>(prev)));
        prev = cur;
    }
    SL_EXPECT(max_jump < 1300);

    // 2. Intentional DTX silence pause (>=130ms gap): must NOT count an underrun or inject 14ms zero delay
    t_ms += 500;
    next_sine(pkt, 480);
    auto dtx_resume = pacer.process_frame(pkt.data(), 480, 0, 125, t_ms);
    SL_EXPECT(!dtx_resume.had_underrun);
    SL_EXPECT_EQ(pacer.underruns(), 0u);
    SL_EXPECT_EQ(dtx_resume.pcm_frames, 480u);

    // 3. Genuine packet stall (80ms gap during active audio at 0 queued bytes): DOES trigger underrun cushion
    t_ms += 80;
    next_sine(pkt, 480);
    auto real_stall = pacer.process_frame(pkt.data(), 480, 0, 125, t_ms);
    SL_EXPECT(real_stall.had_underrun);
    SL_EXPECT_EQ(pacer.underruns(), 1u);

    // 4. Maximum drift rate is strictly bounded within +/-3500 ppm (+/-0.35%) to prevent audible pitch warble
    for (int i = 0; i < 80; ++i) {
        t_ms += 10;
        next_sine(pkt, 480);
        auto hi = pacer.process_frame(pkt.data(), 480, 5600 * 4, 125, t_ms);
        SL_EXPECT(std::abs(hi.resample_ppm) <= 3500);
    }
}

SL_TEST("StreamGovernor: VBR visual-novel 0%-loss immunity, Auto capped-VBR, and fixed-1080p clean floor") {
    // 1. Auto bitrate (-1) on a static VBR visual novel (rx=1500 kbps while cap=28000 kbps, 0% wire loss)
    // must keep full 28000 kbps desired_bitrate_kbps and Beautiful(3) quality without ever slashing bitrate!
    StreamGovernor gov;
    gov.reset(1920, 1080, -1, 28000, 3, true, 1000);
    for (int i = 0; i < 30; ++i) {
        StreamGovernorSample s{};
        s.now_ms = 3500 + static_cast<uint64_t>(i) * 500u;
        s.dt_ms = 500;
        s.rx_bitrate_kbps = 1500;      // Static dialogue screen in visual novel
        s.video_rx_packets = 65;
        s.video_missing_packets = 0;   // 0.00% wire loss!
        s.video_discarded_slots = (i == 5) ? 4u : 0u; // SPS change flush without wire loss
        s.audio_underruns_delta = (i % 4 == 0) ? 1u : 0u; // Local SDL drain without wire audio loss
        s.ping_ms = 2.5f;
        auto d = gov.evaluate(s);
        SL_EXPECT(!d.cap_changed);
        SL_EXPECT(!d.resolution_changed);
        SL_EXPECT_EQ(d.effective_cap_kbps, 28000u);
        SL_EXPECT_EQ(d.desired_bitrate_kbps, 28000);
        SL_EXPECT_EQ(d.desired_quality, 3);
        SL_EXPECT_EQ(d.width, 1920u);
        SL_EXPECT_EQ(d.height, 1080u);
    }

    // 2. Dynamic Resolution OFF at 1080p: moderate loss (2%) never crushes 1080p below its clean floor (8050 kbps)
    gov.reset(1920, 1080, -1, 28000, 3, false, 1000);
    for (int i = 0; i < 25; ++i) {
        StreamGovernorSample s{};
        s.now_ms = 3500 + static_cast<uint64_t>(i) * 1000u;
        s.dt_ms = 500;
        s.rx_bitrate_kbps = 3200;
        s.video_rx_packets = 98;
        s.video_missing_packets = 2; // 2% moderate loss
        s.ping_ms = 4.0f;
        auto d = gov.evaluate(s);
        SL_EXPECT_EQ(d.width, 1920u);
        SL_EXPECT_EQ(d.height, 1080u);
        SL_EXPECT(d.effective_cap_kbps >= 8050u);
        SL_EXPECT(d.desired_quality >= 2);
    }
}

SL_TEST("Security: AES key validation, constant-time HMAC & short-frame underflow guard, and PingRequest MTU cap") {
    // 1. Reject empty/weak AES keys (0, 8, 15 bytes) and round-trip valid 16/32-byte keys
    const uint8_t msg[23] = "SwitchLinkSecurityTest";
    uint8_t cipher[128]{};
    uint8_t plain[128]{};
    uint8_t bad_key[15]{1, 2, 3};
    size_t clen = sizeof(cipher);
    SL_EXPECT(IHS_CryptoSymmetricEncrypt(msg, sizeof(msg), nullptr, 0, cipher, &clen) != 0);
    clen = sizeof(cipher);
    SL_EXPECT(IHS_CryptoSymmetricEncrypt(msg, sizeof(msg), bad_key, sizeof(bad_key), cipher, &clen) != 0);

    uint8_t key16[16];
    for (size_t i = 0; i < sizeof(key16); ++i) key16[i] = static_cast<uint8_t>(0xA0u + i);
    clen = sizeof(cipher);
    SL_EXPECT_EQ(IHS_CryptoSymmetricEncrypt(msg, sizeof(msg), key16, sizeof(key16), cipher, &clen), 0);
    size_t plen = sizeof(plain);
    SL_EXPECT_EQ(IHS_CryptoSymmetricDecrypt(cipher, clen, key16, sizeof(key16), plain, &plen), 0);
    SL_EXPECT_EQ(plen, sizeof(msg));
    SL_EXPECT_EQ(std::memcmp(plain, msg, sizeof(msg)), 0);

    // 2. IHS_SessionFrameEncrypt / Decrypt: guard <32-byte runt frames (no size_t underflow), verify HMAC & sequence
    IHS_Session fake_sess{};
    std::memcpy(fake_sess.info.sessionKey, key16, sizeof(key16));
    fake_sess.info.sessionKeyLen = sizeof(key16);

    IHS_Buffer runt{};
    IHS_Buffer out{};
    IHS_BufferInit(&runt, 32, 64);
    IHS_BufferInit(&out, 64, 256);
    const uint8_t five_bytes[5] = {1, 2, 3, 4, 5};
    IHS_BufferAppendMem(&runt, five_bytes, sizeof(five_bytes));
    uint64_t actual_seq = 0;
    SL_EXPECT_EQ(IHS_SessionFrameDecrypt(&fake_sess, &runt, &out, 0, &actual_seq), IHS_SessionFrameDecryptFailed);

    uint8_t frame_cipher[128]{};
    size_t fclen = sizeof(frame_cipher);
    SL_EXPECT_EQ(IHS_SessionFrameEncrypt(&fake_sess, msg, sizeof(msg), frame_cipher, &fclen, 42ULL), 0);

    IHS_Buffer enc_buf{};
    IHS_BufferInit(&enc_buf, 128, 256);
    IHS_BufferAppendMem(&enc_buf, frame_cipher, fclen);
    SL_EXPECT_EQ(IHS_SessionFrameDecrypt(&fake_sess, &enc_buf, &out, 42ULL, &actual_seq), IHS_SessionFrameDecryptOK);
    SL_EXPECT_EQ(actual_seq, 42ULL);
    SL_EXPECT_EQ(out.size, sizeof(msg));
    SL_EXPECT_EQ(std::memcmp(IHS_BufferPointer(&out), msg, sizeof(msg)), 0);

    // Old / replayed sequence is rejected as OldSequence
    IHS_BufferClear(&out, false);
    SL_EXPECT_EQ(IHS_SessionFrameDecrypt(&fake_sess, &enc_buf, &out, 43ULL, &actual_seq),
                 IHS_SessionFrameDecryptOldSequence);

    // 1-bit HMAC tamper is rejected as HashMismatch and zeroizes unauthenticated output
    IHS_BufferPointer(&enc_buf)[0] ^= 0x01;
    IHS_BufferClear(&out, false);
    SL_EXPECT_EQ(IHS_SessionFrameDecrypt(&fake_sess, &enc_buf, &out, 42ULL, &actual_seq),
                 IHS_SessionFrameDecryptHashMismatch);
    SL_EXPECT_EQ(out.size, 0u);

    IHS_BufferClear(&runt, true);
    IHS_BufferClear(&enc_buf, true);
    IHS_BufferClear(&out, true);

    // 3. IHS_SessionPacketPadTo clamps maliciously large requested sizes (e.g. 100 MB) to <= 1472 MTU without crashing
    IHS_SessionPacket ping_resp{};
    IHS_SessionPacketBodyInitialize(&ping_resp.body, true);
    const uint8_t b2 = 0x02;
    IHS_BufferAppendMem(&ping_resp.body, &b2, 1);
    IHS_SessionPacketPadTo(&ping_resp, 100u * 1024u * 1024u);
    SL_EXPECT_EQ(IHS_PACKET_HEADER_SIZE + ping_resp.body.size, 1472u);
    IHS_SessionPacketClear(&ping_resp, true);
}
