#include "stream/steam_client.hpp"
#include "core/platform.hpp"
#include "core/host_keys.hpp"
#include "core/cover_loader.hpp"
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <sys/socket.h>
#include <unistd.h>

#include <opus/opus.h>
extern "C" {
#include <libavcodec/packet.h>
}

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <random>
#include <utility>

#ifdef __SWITCH__
#include <switch.h>
#include <malloc.h>
extern "C" volatile uint64_t g_ihs_core2_busy_ticks;
#endif

namespace switchlink {

namespace {
Logger* g_ihs_logger = nullptr;

void fill_random_bytes(void* dst, size_t len) {
#ifdef __SWITCH__
    randomGet(dst, len);
#else
    std::random_device rd;
    uint8_t* p = static_cast<uint8_t*>(dst);
    for (size_t i = 0; i < len; ++i) {
        p[i] = static_cast<uint8_t>(rd() & 0xFF);
    }
#endif
}

void swap_frame_buffers(DecodedFrameNV12& dst, DecodedFrameNV12& src) {
    dst.swap(src);
}

struct SwitchSixAxisRuntime {
    bool started = false;
    HidNpadIdType npad_id = HidNpadIdType_Handheld;
    u64 style = 0;
    HidSixAxisSensorHandle handles[2]{};
    unsigned started_mask = 0;
    int handle_count = 0;
    int active_index = -1;
    u64 last_sampling_number = 0;
    bool logged_first = false;
    bool has_last_sent = false;
    bool resting_zeroed = false;
    float last_accel[3]{};
};

SwitchSixAxisRuntime g_sixaxis;

void stop_switch_sixaxis() {
    for (int i = 0; i < g_sixaxis.handle_count; ++i) {
        if (g_sixaxis.started_mask & (1u << i)) {
            hidStopSixAxisSensor(g_sixaxis.handles[i]);
        }
    }
    g_sixaxis = SwitchSixAxisRuntime{};
}

bool poll_switch_sixaxis(IHS_Session* session, SDL_JoystickID instance_id, Logger& logger) {
    if (!session || instance_id < 0 || !IHS_HIDSDLSensorEnabled(session, instance_id)) {
        if (g_sixaxis.started) {
            stop_switch_sixaxis();
            if (session && instance_id >= 0) {
                IHS_HIDSDLInjectSensor(session, instance_id, nullptr, nullptr);
            }
            logger.info("Switch 6-axis IMU sensor stopped (disabled by Steam host)");
        }
        return false;
    }

    HidNpadIdType id = HidNpadIdType_No1;
    u64 style = hidGetNpadStyleSet(id);
    if (hidGetNpadStyleSet(HidNpadIdType_Handheld) & HidNpadStyleTag_NpadHandheld) {
        id = HidNpadIdType_Handheld;
        style = hidGetNpadStyleSet(id);
    }

    HidNpadStyleTag tag;
    int count = 0;
    if (style & HidNpadStyleTag_NpadFullKey) {
        tag = HidNpadStyleTag_NpadFullKey;
        count = 1;
    } else if (style & HidNpadStyleTag_NpadHandheld) {
        tag = HidNpadStyleTag_NpadHandheld;
        count = 1;
    } else if (style & HidNpadStyleTag_NpadJoyDual) {
        tag = HidNpadStyleTag_NpadJoyDual;
        count = 2;
    } else if (style & HidNpadStyleTag_NpadJoyLeft) {
        tag = HidNpadStyleTag_NpadJoyLeft;
        count = 1;
    } else if (style & HidNpadStyleTag_NpadJoyRight) {
        tag = HidNpadStyleTag_NpadJoyRight;
        count = 1;
    } else {
        stop_switch_sixaxis();
        return false;
    }

    if (g_sixaxis.started && (g_sixaxis.npad_id != id || g_sixaxis.style != style)) {
        stop_switch_sixaxis();
    }

    if (!g_sixaxis.started) {
        if (R_FAILED(hidGetSixAxisSensorHandles(g_sixaxis.handles, count, id, tag))) {
            return false;
        }
        g_sixaxis.npad_id = id;
        g_sixaxis.style = style;
        g_sixaxis.handle_count = count;
        g_sixaxis.started_mask = 0;
        for (int i = 0; i < count; ++i) {
            if (R_SUCCEEDED(hidStartSixAxisSensor(g_sixaxis.handles[i]))) {
                g_sixaxis.started_mask |= (1u << i);
            }
        }
        if (g_sixaxis.started_mask == 0) {
            return false;
        }
        g_sixaxis.started = true;
        g_sixaxis.active_index = -1;
        g_sixaxis.last_sampling_number = 0;
        logger.info("Switch 6-axis IMU sensor started (style=" + std::to_string(style) +
                    ", handles=" + std::to_string(g_sixaxis.started_mask) + ")");
    }

    auto read_handle = [](int idx, HidSixAxisSensorState& out) -> int {
        if (idx < 0 || idx >= g_sixaxis.handle_count || !(g_sixaxis.started_mask & (1u << idx))) {
            return -1;
        }
        HidSixAxisSensorState states[8]{};
        const size_t n = hidGetSixAxisSensorStates(g_sixaxis.handles[idx], states, 8);
        if (n == 0) return -1;
        size_t best = 0;
        for (size_t i = 1; i < n; ++i) {
            if (states[i].sampling_number > states[best].sampling_number) best = i;
        }
        if (states[best].sampling_number != 0 &&
            states[best].sampling_number == g_sixaxis.last_sampling_number &&
            idx == g_sixaxis.active_index) {
            return 0;
        }
        g_sixaxis.last_sampling_number = states[best].sampling_number;
        g_sixaxis.active_index = idx;
        out = states[best];
        return 1;
    };

    HidSixAxisSensorState st{};
    int read = -1;
    if (g_sixaxis.style & HidNpadStyleTag_NpadJoyDual) {
        read = read_handle(1, st);
        if (read < 0) read = read_handle(0, st);
    } else {
        read = read_handle(0, st);
    }
    if (read <= 0) return false;

    constexpr float kRevPerSecToRadPerSec = 6.28318530717958647692f;
    constexpr float kStandardGravity = 9.80665f;

    const float gyro[3] = {
         st.angular_velocity.x * kRevPerSecToRadPerSec,
         st.angular_velocity.z * kRevPerSecToRadPerSec,
        -st.angular_velocity.y * kRevPerSecToRadPerSec
    };
    const float accel[3] = {
        -st.acceleration.x * kStandardGravity,
        -st.acceleration.z * kStandardGravity,
         st.acceleration.y * kStandardGravity
    };

    constexpr float kGyroRestThreshold = 0.006f; // ~0.34 deg/s stationary deadband
    constexpr float kAccelRestDelta = 0.08f;     // m/s^2 stationary deadband
    const bool gyro_quiet = std::fabs(gyro[0]) < kGyroRestThreshold &&
                            std::fabs(gyro[1]) < kGyroRestThreshold &&
                            std::fabs(gyro[2]) < kGyroRestThreshold;
    const bool accel_quiet = g_sixaxis.has_last_sent &&
                             std::fabs(accel[0] - g_sixaxis.last_accel[0]) < kAccelRestDelta &&
                             std::fabs(accel[1] - g_sixaxis.last_accel[1]) < kAccelRestDelta &&
                             std::fabs(accel[2] - g_sixaxis.last_accel[2]) < kAccelRestDelta;
    if (gyro_quiet && accel_quiet) {
        if (g_sixaxis.resting_zeroed) {
            return false;
        }
        const float zero_gyro[3] = {0.0f, 0.0f, 0.0f};
        g_sixaxis.resting_zeroed = true;
        return IHS_HIDSDLInjectSensor(session, instance_id, zero_gyro, g_sixaxis.last_accel);
    }
    g_sixaxis.has_last_sent = true;
    g_sixaxis.resting_zeroed = false;
    g_sixaxis.last_accel[0] = accel[0];
    g_sixaxis.last_accel[1] = accel[1];
    g_sixaxis.last_accel[2] = accel[2];

    if (IHS_HIDSDLInjectSensor(session, instance_id, gyro, accel)) {
        if (!g_sixaxis.logged_first) {
            g_sixaxis.logged_first = true;
            logger.info("Switch 6-axis IMU first sample injected into Steam HID stream (instanceId=" +
                        std::to_string(instance_id) + ")");
        }
        return true;
    }
    return false;
}

} // namespace

SteamClient::SteamClient(AppConfig& config, Logger& logger, TelemetryStore& telemetry, const I18n& i18n)
    : config_(config), logger_(logger), telemetry_(telemetry), i18n_(i18n), decoder_(&logger),
      connector_(Platform::data_dir(), [&logger](const std::string& line) { logger.info(line); }) {
    g_ihs_logger = &logger_;
    IHS_Init();
    load_or_create_identity();
    std::memcpy(legacy_key_, secret_key_, sizeof(legacy_key_));
}

SteamClient::~SteamClient() {
    stop();
    IHS_Quit();
    volatile uint8_t* sec = secret_key_;
    volatile uint8_t* leg = legacy_key_;
    for (size_t i = 0; i < sizeof(secret_key_); ++i) {
        sec[i] = 0;
        leg[i] = 0;
    }
    if (g_ihs_logger == &logger_) {
        g_ihs_logger = nullptr;
    }
}

bool SteamClient::load_or_create_identity() {
    const std::filesystem::path id_path = std::filesystem::path(Platform::data_dir()) / "device_identity.bin";
    if (id_path.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(id_path.parent_path(), ec);
    }

    std::ifstream in(id_path, std::ios::binary);
    if (in.is_open()) {
        in.read(reinterpret_cast<char*>(&device_id_), sizeof(device_id_));
        in.read(reinterpret_cast<char*>(secret_key_), sizeof(secret_key_));
        if (in.gcount() == static_cast<std::streamsize>(sizeof(secret_key_)) &&
            device_id_ != 0 && device_id_ != 6204874926517392238ULL) {
            logger_.info("Loaded device identity (deviceId=" + std::to_string(device_id_) + ")");
            return true;
        }
    }

    fill_random_bytes(&device_id_, sizeof(device_id_));
    if (device_id_ == 0) device_id_ = 0x5357495443484C4BULL;
    fill_random_bytes(secret_key_, sizeof(secret_key_));

    std::ofstream out(id_path, std::ios::binary | std::ios::trunc);
    if (out.is_open()) {
        out.write(reinterpret_cast<const char*>(&device_id_), sizeof(device_id_));
        out.write(reinterpret_cast<const char*>(secret_key_), sizeof(secret_key_));
    }
    logger_.info("Generated hardware-random device identity (deviceId=" + std::to_string(device_id_) + ")");
    return true;
}

bool SteamClient::save_identity(IHS_Client* client) {
    if (client) {
        IHS_ClientGetSecretKey(client, secret_key_);
    }
    const bool saved = write_host_key(Platform::data_dir(), current_host_.clientId, device_id_, secret_key_);
    if (!saved) logger_.warn("Cannot persist the pairing key for the selected host");
    return saved;
}

std::string SteamClient::generate_pin() const {
    uint32_t val = 0;
    constexpr uint32_t kLimit = (UINT32_MAX / 9000u) * 9000u;
    do {
        fill_random_bytes(&val, sizeof(val));
    } while (val >= kLimit);
    const int pin = 1000 + static_cast<int>(val % 9000u);
    return std::to_string(pin);
}

void SteamClient::start_decode_worker() {
    stop_decode_worker();
    {
        std::lock_guard<std::mutex> lock(decode_mutex_);
        packet_queue_.clear();
        need_keyframe_ = false;
        wait_for_keyframe_ = false;
        decode_running_ = true;
    }
    decode_thread_ = std::thread(&SteamClient::decode_worker_loop, this);
}

void SteamClient::stop_decode_worker() {
    {
        std::lock_guard<std::mutex> lock(decode_mutex_);
        decode_running_ = false;
        packet_queue_.clear();
    }
    decode_cv_.notify_all();
    if (decode_thread_.joinable()) {
        decode_thread_.join();
    }
}

void SteamClient::decode_worker_loop() {
#ifdef __SWITCH__
    svcSetThreadCoreMask(CUR_THREAD_HANDLE, 1, 0x7);
#endif
    DecodedFrameNV12 decoded;
    while (true) {
        QueuedVideoPacket qitem;
        {
            std::unique_lock<std::mutex> lock(decode_mutex_);
            decode_cv_.wait(lock, [this]() {
                return !decode_running_ || !packet_queue_.empty();
            });
            if (!decode_running_ && packet_queue_.empty()) {
                break;
            }
            const uint64_t now_tick = armGetSystemTick();
            if (decode_packet_expired(packet_queue_.front().timing.received_tick, now_tick)) {
                recover_decode_queue(session_, now_tick, IHS_VideoFrameResultDroppedDecodeSlow);
                if (packet_queue_.empty()) continue;
            }
            qitem = std::move(packet_queue_.front());
            packet_queue_.pop_front();
        }

        const uint64_t c1_t0 = armGetSystemTick();
        qitem.timing.decode_started_tick = c1_t0;
        window_bytes_ += qitem.packet->size;
        if (session_) {
            IHS_SessionReportVideoFrameStageNow(session_, qitem.timing.frame_id, IHS_VideoFrameStageDecodeBegin);
        }

        FrameInspection insp;
        const DecodeStatus dec_st = decoder_.decode(*qitem.packet, qitem.timing, decoded, &insp);
        const uint64_t decoded_tick = armGetSystemTick();
        if (dec_st == DecodeStatus::FrameReady) {
            session_had_video_.store(true);
            decoded.steam_frame_id = decoded.timing.received_tick ? decoded.timing.frame_id : qitem.timing.frame_id;
            decoded.decoded_tick = decoded_tick;
            if (session_) {
                IHS_SessionReportVideoFrameStageNow(session_, decoded.steam_frame_id, IHS_VideoFrameStageDecodeEnd);
            }
        }
        core1_busy_ticks_.fetch_add(decoded_tick - c1_t0, std::memory_order_relaxed);
        if (dec_st == DecodeStatus::FrameReady) {
            ++window_frames_;
            ++total_frames_decoded_;

            const auto now = std::chrono::steady_clock::now();
            const double elapsed = std::chrono::duration<double>(now - rate_window_start_).count();
            double fps = 0.0;
            double mbps = 0.0;
            double c1_pct = 0.0;
            double c2_pct = 0.0;
            uint32_t q_depth = 0;
            uint32_t aud_ms = 0;
            uint32_t ram_used = 0;
            uint32_t ram_total = 0;
            bool update_telemetry = (total_frames_decoded_ == 1);
            if (elapsed >= 0.5) {
                fps = window_frames_ / elapsed;
                mbps = (static_cast<double>(window_bytes_) * 8.0) / (elapsed * 1000000.0);
                const double window_ns = elapsed * 1000000000.0;
                const uint64_t c1_ticks = core1_busy_ticks_.exchange(0, std::memory_order_relaxed);
                const uint64_t c2_aud_ticks = core2_audio_ticks_.exchange(0, std::memory_order_relaxed);
                const uint64_t cur_net_ticks = __atomic_load_n(&g_ihs_core2_busy_ticks, __ATOMIC_RELAXED);
                const uint64_t c2_net_ticks = cur_net_ticks - last_core2_net_ticks_;
                last_core2_net_ticks_ = cur_net_ticks;

                c1_pct = std::min(100.0, (static_cast<double>(armTicksToNs(c1_ticks)) / window_ns) * 100.0);
                c2_pct = std::min(100.0, (static_cast<double>(armTicksToNs(c2_aud_ticks + c2_net_ticks)) / window_ns) * 100.0);

                {
                    std::lock_guard<std::mutex> qlock(decode_mutex_);
                    q_depth = static_cast<uint32_t>(packet_queue_.size());
                }
                aud_ms = last_audio_queued_ms_.load(std::memory_order_relaxed);
                u64 total_mem = 0, used_mem = 0;
                svcGetInfo(&total_mem, InfoType_TotalMemorySize, CUR_PROCESS_HANDLE, 0);
                svcGetInfo(&used_mem, InfoType_UsedMemorySize, CUR_PROCESS_HANDLE, 0);
                struct mallinfo mi = mallinfo();
                const uint64_t live_heap = static_cast<uint64_t>(static_cast<uint32_t>(mi.uordblks));
                ram_used = static_cast<uint32_t>((live_heap + (32u * 1024u * 1024u)) / (1024u * 1024u));
                ram_total = static_cast<uint32_t>(total_mem / (1024u * 1024u));

                rate_window_start_ = now;
                window_bytes_ = 0;
                window_frames_ = 0;
                update_telemetry = true;
            }

            const int w = decoded.width;
            const int h = decoded.height;
            const double dec_ms = decoded.decode_ms;
            const WireCodec wc = decoded.wire_codec;

            bool replaced_frame = false;
            {
                std::lock_guard<std::mutex> lock(frame_mutex_);
                replaced_frame = has_new_frame_;
                swap_frame_buffers(latest_frame_, decoded);
                has_new_frame_ = true;
            }
            frame_cv_.notify_one();
            if (replaced_frame) {
                // At 90/120 FPS the 60 Hz renderer intentionally skips decoded
                // frames. Count this separately from decoder/network recovery.
                if (requested_profile_.fps > 60) {
                    ++total_frames_skipped_;
                    if (session_) IHS_SessionReportVideoFrameComplete(session_, decoded.steam_frame_id,
                                                                     IHS_VideoFrameResultDroppedLate);
                } else {
                    report_frame_result(decoded.steam_frame_id, false);
                }
            }
            decoded.release_hw_frame();

            if (update_telemetry) {
                telemetry_.modify([&](StreamStats& s) {
                    s.width = w;
                    s.height = h;
                    s.decode_ms = dec_ms;
                    if (wc != WireCodec::Unknown) {
                        s.wire_codec = wc;
                    }
                    if (fps > 0.0) {
                        s.fps = fps;
                        s.bitrate_mbps = mbps;
                        s.cpu_core1_pct = c1_pct;
                        s.cpu_core2_pct = c2_pct;
                        s.decode_queue_depth = q_depth;
                        s.audio_buffer_ms = aud_ms;
                        s.ram_used_mb = ram_used;
                        s.ram_total_mb = ram_total;
                    }
                    s.frames_decoded = total_frames_decoded_;
                    s.frames_dropped = total_frames_dropped_;
                    s.frames_skipped = total_frames_skipped_;
                });
            }
        } else if (dec_st == DecodeStatus::Corrupt) {
            if (session_) {
                IHS_SessionReportVideoFrameComplete(session_, qitem.timing.frame_id, IHS_VideoFrameResultDroppedDecodeCorrupt);
            }
            ++total_frames_dropped_;
            {
                std::lock_guard<std::mutex> lock(decode_mutex_);
                if (decode_running_) recover_decode_queue(session_, armGetSystemTick(), IHS_VideoFrameResultDroppedReset);
            }
            if (insp.detected != WireCodec::Unknown) {
                telemetry_.modify([&](StreamStats& s) {
                    s.wire_codec = insp.detected;
                    s.frames_dropped = total_frames_dropped_;
                });
            }
        }
    }
}

void SteamClient::close_audio() {
    std::lock_guard<std::mutex> lock(audio_mutex_);
    if (audio_dev_ != 0) {
        SDL_CloseAudioDevice(audio_dev_);
        audio_dev_ = 0;
    }
    if (opus_decoder_) {
        opus_decoder_destroy(opus_decoder_);
        opus_decoder_ = nullptr;
    }
    audio_is_raw_ = false;
    last_audio_queued_ms_.store(0, std::memory_order_relaxed);
    last_audio_resample_ppm_.store(0, std::memory_order_relaxed);
}

bool SteamClient::init_ihs_client(uint64_t game_id, bool bridge_lan_test) {
    stop_transport();

    active_game_id_ = game_id;
    requested_profile_ = config_.active_profile();
    if (const auto* profile = config_.find_game_profile(game_id)) {
        requested_profile_ = AppConfig::is_docked_now() ? profile->docked : profile->handheld;
    }
    requested_profile_.fps = std::min(requested_profile_.fps, requested_profile_.max_fps());
    target_video_fps_.store(0);
    requested_codec_ = config_.codec;
    requested_launch_mode_ = config_.launch_mode;
    requested_host_ip_ = config_.selected_host_ip;
    const SavedHost* selected = config_.selected_host();
    requested_host_id_ = selected ? selected->client_id : 0;
    requested_host_port_ = selected ? selected->port : 0;
    requested_host_was_paired_ = selected && selected->paired;
    forgotten_host_ids_ = config_.forgotten_host_ids;
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        unicast_probed_ips_.clear();
    }
    show_forgotten_hosts_ = false;
    requested_fec_ = config_.fec_enabled;
    requested_low_latency_video_ = config_.low_latency_video;
    stream_volume_ = config_.stream_volume;
    low_latency_audio_.store(config_.low_latency_audio);

    client_cfg_.deviceId = device_id_;
    client_cfg_.secretKey = secret_key_;
    client_cfg_.deviceName = "SwitchLink";

    client_cfg_.transport = nullptr;
    uint32_t gw = 0, d1 = 0, d2 = 0;
    local_ip_ = local_mask_ = 0;
    nifmGetCurrentIpConfigInfo(&local_ip_, &local_mask_, &gw, &d1, &d2);
    bridge_lan_test_ = bridge_lan_test;
    // The diagnostic opens only a DTLS tunnel. Start IHS after READY.
    return bridge_lan_test || create_client();
}

bool SteamClient::create_client() {
    client_ = IHS_ClientCreate(&client_cfg_);
    if (!client_) {
        logger_.error("IHS_ClientCreate failed");
        telemetry_.modify([this](StreamStats& st) {
            st.status_text = i18n_.tr("status_stream_error");
        });
        return false;
    }

    IHS_ClientSetLogFunction(client_, &SteamClient::on_ihs_log);

    static const IHS_ClientDiscoveryCallbacks disc_cb = {
        &SteamClient::on_discovered
    };
    static const IHS_ClientAuthorizationCallbacks auth_cb = {
        nullptr, // InProgress heartbeats must not replace the retry prompt.
        &SteamClient::on_auth_success,
        &SteamClient::on_auth_failed,
        &SteamClient::on_auth_retry
    };
    static const IHS_ClientStreamingCallbacks stream_cb = {
        &SteamClient::on_stream_progress,
        &SteamClient::on_stream_success,
        &SteamClient::on_stream_failed
    };

    IHS_ClientSetDiscoveryCallbacks(client_, &disc_cb, this);
    IHS_ClientSetAuthorizationCallbacks(client_, &auth_cb, this);
    IHS_ClientSetStreamingCallbacks(client_, &stream_cb, this);
    return true;
}

void SteamClient::ping_saved_hosts() {
    if (!client_) return;
    std::set<std::string> pinged_ips;
    auto ping_one = [&](const std::string& ip, uint16_t port) {
        if (ip.empty()) return;
        if (pinged_ips.insert(ip).second) {
            IHS_ClientDiscoveryPingAddress(client_, ip.c_str());
        }
        if (port != 0 && port != 27036 && port != 27047) {
            IHS_ClientDiscoveryPingAddressPort(client_, ip.c_str(), port);
        }
    };
    ping_one(config_.selected_host_ip, requested_host_port_);
    for (const auto& h : config_.saved_hosts) {
        ping_one(h.ip, h.port);
    }
}

bool SteamClient::start_discovery_only(bool show_forgotten) {
    reconnect_attempts_ = 0;
    if (!init_ihs_client()) return false;
    telemetry_.routes.reset();
    for (const auto& host : config_.saved_hosts) {
        if (host.client_id && host.paired)
            telemetry_.routes.link(host.client_id, connector_.linked(host.client_id, device_id_));
    }
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        host_locked_ = false;
        connect_on_discover_ = false;
        has_pending_session_ = false;
        show_forgotten_hosts_ = show_forgotten;
    }
    telemetry_.modify([this](StreamStats& st) {
        st.status_text = i18n_.tr("status_searching");
    });
    if (!IHS_ClientStartDiscovery(client_, 1500)) {
        logger_.error(std::string("IHS_ClientStartDiscovery failed: ") + IHS_ClientError(client_));
        return false;
    }
    ping_saved_hosts();
    logger_.info("Started LAN scan for Steam hosts (multi-PC discovery mode)");
    return true;
}

bool SteamClient::ping_manual_ip(const std::string& ip) {
    if (ip.empty()) return false;
    SavedHost sh;
    sh.hostname = ip;
    sh.ip = ip;
    config_.upsert_saved_host(sh);
    if (ip != config_.selected_host_ip || !config_.selected_host()) {
        if (const auto* saved = config_.find_saved_host(ip)) config_.select_host(*saved);
    }
    config_.save(Platform::config_path());
    if (!client_) {
        if (!start_discovery_only(true)) return false;
    }
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        show_forgotten_hosts_ = true;
    }
    logger_.info("Sending direct Steam discovery packet to manual IP " + ip);
    return IHS_ClientDiscoveryPingAddress(client_, ip.c_str());
}

bool SteamClient::start_network_test() {
    reconnect_attempts_ = 0;
    net_test_mode_.store(true);
    net_test_stop_requested_.store(false);
    net_test_bucket_bytes_.store(0);
    net_test_total_bytes_.store(0);
    net_test_packets_.store(0);
    net_test_last_idr_tick_.store(0);

    telemetry_.modify_net_test([this](NetTestStats& nt) {
        nt = NetTestStats{};
        nt.active = true;
        nt.finished = false;
        nt.failed = false;
        nt.duration_sec = 20.0;
        nt.status_text = i18n_.tr("status_searching");
    });

    pending_game_id_ = 0;
    if (!init_ihs_client()) {
        net_test_mode_.store(false);
        telemetry_.modify_net_test([](NetTestStats& nt) {
            nt.active = false;
            nt.failed = true;
        });
        return false;
    }

    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        host_locked_ = false;
        connect_on_discover_ = true;
        has_pending_session_ = false;
        has_pin_target_host_ = false;
        stream_pin_.clear();
        stream_pin_rejected_ = false;
        stream_pin_needed_.store(false);
    }

    if (!IHS_ClientStartDiscovery(client_, 2000)) {
        net_test_mode_.store(false);
        return false;
    }
    ping_saved_hosts();
    arm_bridge();
    logger_.info("Started 20-second Network Benchmark discovery");
    return true;
}

bool SteamClient::start_connect(uint64_t game_id, bool bridge_lan_test) {
    reconnect_attempts_ = 0;
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        stream_pin_.clear();
        stream_pin_rejected_ = false;
        has_pin_target_host_ = false;
    }
    stream_pin_needed_.store(false);
    return start_connect_attempt(game_id, bridge_lan_test);
}

bool SteamClient::start_connect_attempt(uint64_t game_id, bool bridge_lan_test) {
    net_test_mode_.store(false);
    net_test_stop_requested_.store(false);
    host_disconnected_.store(false);
    desktop_capture_failed_.store(false);
    pending_game_id_ = game_id;
    config_.sync_legacy_from_active();
    if (!init_ihs_client(game_id, bridge_lan_test)) return false;

    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        host_locked_ = false;
        connect_on_discover_ = true;
        has_pending_session_ = false;
        has_pin_target_host_ = false;
        stream_pin_needed_.store(false);
    }

    telemetry_.modify([this](StreamStats& st) {
        st.streaming = false;
        st.requested_codec = config_.codec;
        st.negotiated_codec = "—";
        st.wire_codec = WireCodec::Unknown;
        st.status_text = i18n_.tr(reconnect_attempts_ ? "status_reconnecting" : "status_searching");
    });

    if (bridge_lan_test) {
        const auto* selected = config_.selected_host();
        in_addr peer{};
        if (!selected || !requested_host_id_ || !requested_host_was_paired_ || requested_host_port_ == 27047 ||
            forgotten_host_ids_.contains(requested_host_id_) ||
            inet_pton(AF_INET, selected->ip.c_str(), &peer) != 1 ||
            !lan_test_peer(ntohl(local_ip_), ntohl(local_mask_), ntohl(peer.s_addr))) {
            fail_bridge("bridge_need_lan");
            return false;
        }
        requested_host_ip_ = selected->ip;
        return begin_bridge();
    }

    if (!IHS_ClientStartDiscovery(client_, 2000)) {
        logger_.error(std::string("IHS_ClientStartDiscovery failed: ") + IHS_ClientError(client_));
        telemetry_.modify([this](StreamStats& st) {
            st.status_text = i18n_.tr("status_stream_error");
        });
        return false;
    }

    ping_saved_hosts();
    arm_bridge();
    logger_.info("Started Steam LAN discovery for connection (target IP=" +
                 (config_.selected_host_ip.empty() ? std::string("auto") : config_.selected_host_ip) + ")");
    return true;
}

bool SteamClient::wake_host(const SavedHost& host) {
    std::array<uint8_t, 6> mac;
    if (!parse_mac_address(host.wake_mac, mac)) return false;
    std::array<uint8_t, 102> packet;
    std::fill_n(packet.begin(), 6, 0xff);
    for (size_t offset = 6; offset < packet.size(); offset += mac.size()) {
        std::copy(mac.begin(), mac.end(), packet.begin() + offset);
    }
    const int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) return false;
    const int enabled = 1;
    sockaddr_in destination{};
    destination.sin_family = AF_INET;
    destination.sin_port = htons(9);
    destination.sin_addr.s_addr = htonl(INADDR_BROADCAST);
    const bool sent = setsockopt(fd, SOL_SOCKET, SO_BROADCAST, &enabled, sizeof(enabled)) == 0 &&
        sendto(fd, packet.data(), packet.size(), 0, reinterpret_cast<sockaddr*>(&destination),
               sizeof(destination)) == static_cast<ssize_t>(packet.size());
    close(fd);
    return sent;
}

bool SteamClient::forget_host(const SavedHost& host) {
    // Join discovery and drain queued updates before removing the saved record.
    stop();
    AppConfig updated = config_;
    if (!updated.forget_host(host) || !updated.save(Platform::config_path())) {
        start_discovery_only();
        return false;
    }
    config_ = std::move(updated);

    if (host.client_id) {
        if (!connector_.forget(host.client_id)) logger_.warn("Cannot delete Bridge credential");
        std::error_code error;
        std::filesystem::remove(host_key_path(Platform::data_dir(), host.client_id), error);
        if (error) logger_.warn("Could not delete the old host key: " + error.message());
    }
    start_discovery_only();
    return true;
}

void SteamClient::stop() {
    reconnect_attempts_ = 0;
    waiting_for_network_ = false;
    reconnect_started_.store(false);
    stream_pin_needed_.store(false);
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        stream_pin_.clear();
        stream_pin_rejected_ = false;
        has_pin_target_host_ = false;
    }
    stop_transport();
}

void SteamClient::destroy_session() {
    if (session_) {
        logger_.info("Disconnecting active Steam session...");
        IHS_SessionDisconnect(session_);
        IHS_SessionThreadedJoin(session_);
        // SessionDestroy joins the video channel, whose stop callback owns
        // decoder shutdown. Joining the decoder here races that callback.
        IHS_SessionDestroy(session_);
        session_ = nullptr;
        // The session thread is joined. Delay decoding and SD writes until playback is over.
        for (const auto& icon : stream_icons_) {
            if (game_icon::store_stream(icon)) {
                logger_.info("Saved Steam game icon: gameId=" + std::to_string(icon.game) +
                             " size=" + std::to_string(icon.side));
            }
        }
        stream_icons_.clear();
    }
}

void SteamClient::close_client() {
    if (client_) {
        IHS_ClientStopDiscovery(client_);
        IHS_ClientStop(client_);
        IHS_ClientThreadedJoin(client_);
        IHS_ClientDestroy(client_);
        client_ = nullptr;
    }
}

bool SteamClient::configure_bridge(const SavedHost& host, std::string_view code) {
    if (connector_.busy() || tunnel_ || session_ || !host.client_id || !host.paired) return false;
    if (code.empty()) {
        if (!connector_.forget(host.client_id)) return false;
        telemetry_.routes.link(host.client_id, false);
        bridge_notice_ = "bridge_removed";
        return true;
    }
    // The keyboard applet can suspend discovery for longer than the tile's 5 s TTL.
    // The UI checked freshness before showing it. Recheck the current subnet here.
    uint32_t ip = 0, mask = 0, gw = 0, d1 = 0, d2 = 0;
    in_addr target{};
    if (host.port == 27047 || telemetry_.routes.get(host.client_id).direct != Route::Lan ||
        R_FAILED(nifmGetCurrentIpConfigInfo(&ip, &mask, &gw, &d1, &d2)) || !ip || !mask ||
        inet_pton(AF_INET, host.ip.c_str(), &target) != 1 || ((ip ^ target.s_addr) & mask)) return false;
    return connector_.begin(host.client_id, device_id_, host.ip, code);
}

void SteamClient::arm_bridge() {
    if (requested_host_was_paired_ && !forgotten_host_ids_.contains(requested_host_id_) &&
        connector_.linked(requested_host_id_, device_id_)) {
        fallback_at_ = std::chrono::steady_clock::now() + std::chrono::milliseconds(1800);
    }
}

bool SteamClient::begin_bridge() {
    telemetry_.modify([this](StreamStats& st) {
        st.route = bridge_lan_test_ ? Route::BridgeLanTest : Route::Bridge;
        st.status_text = i18n_.tr("bridge_connecting");
    });
    if (net_test_mode_.load()) telemetry_.modify_net_test([this](NetTestStats& nt) {
        nt.status_text = i18n_.tr("bridge_connecting");
    });
    if (connector_.begin(requested_host_id_, device_id_, requested_host_ip_, {}, bridge_lan_test_)) return true;
    fail_bridge("bridge_failed");
    return false;
}

void SteamClient::fail_bridge(const char* reason) {
    if (bridge_lan_test_ && std::string_view(reason) == "bridge_failed") reason = "bridge_test_failed";
    logger_.warn(std::string("[Bridge] stop=") + reason);
    logger_.flush();
    stop_transport();
    const auto msg = i18n_.tr(reason);
    telemetry_.modify([&](StreamStats& st) { st.status_text = msg; });
    if (net_test_mode_.exchange(false)) {
        telemetry_.modify_net_test([&](NetTestStats& nt) {
            nt.active = false;
            nt.failed = true;
            nt.status_text = msg;
        });
    }
    if (reconnect_attempts_) session_lost_.store(true);
}

void SteamClient::tick_bridge() {
    using namespace std::chrono;
    const auto now = steady_clock::now();
    if (fallback_at_ != steady_clock::time_point{} && now >= fallback_at_) {
        fallback_at_ = {};
        {
            // A late LAN callback either wins the selection or sees a disarmed client.
            std::lock_guard lock(state_mutex_);
            if (!connect_on_discover_ || host_locked_) return;
            connect_on_discover_ = false;
        }
        close_client();
        logger_.info("[Bridge] Steam discovery timeout (1800 ms), starting Internet fallback");
        if (!begin_bridge()) return;
    }
    if (connector_.done()) {
        auto connected = connector_.finish();
        if (connector_.pairing()) {
            if (connected) telemetry_.routes.link(connector_.host(), true);
            bridge_notice_ = connected ? "bridge_paired" : "bridge_pair_failed";
            return;
        }
        if (!connected) return fail_bridge("bridge_failed");
        tunnel_ = std::move(connected);
        client_cfg_.transport = tunnel_->adapter();
        // The outer endpoint never enters the saved LAN address or the IHS identity.
        if (!create_client()) return fail_bridge("bridge_failed");
        {
            std::lock_guard lock(state_mutex_);
            connect_on_discover_ = true;
            host_locked_ = false;
        }
        telemetry_.modify([this](StreamStats& st) {
            st.ping_ms = tunnel_->initial_rtt();
            st.status_text = i18n_.tr("bridge_steam");
        });
        if (net_test_mode_.load()) telemetry_.modify_net_test([this](NetTestStats& nt) {
            nt.status_text = i18n_.tr("bridge_steam");
        });
        logger_.info("[Bridge] Starting Steam discovery through DTLS (6000 ms)");
        bridge_deadline_ = steady_clock::now() + seconds(6);
        if (!IHS_ClientStartDiscovery(client_, 750)) return fail_bridge("bridge_failed");
    }
    if (tunnel_ && tunnel_->failed()) {
        if (!session_ || net_test_mode_.load() || !session_had_video_.load())
            return fail_bridge("bridge_failed");
        session_lost_.store(true);
        return;
    }
    if (tunnel_ && !session_ && now >= bridge_deadline_) {
        bool missing;
        {
            std::lock_guard lock(state_mutex_);
            missing = !host_locked_;
            if (missing) connect_on_discover_ = false;
        }
        if (missing) {
            logger_.warn("[Bridge] Steam discovery timeout, no matching Status");
            return fail_bridge("bridge_no_steam");
        }
        bridge_deadline_ = steady_clock::time_point::max();
    }
}

void SteamClient::stop_transport() {
    stop_switch_sixaxis();
    destroy_session();

    if (hid_provider_) {
        IHS_HIDProviderSDLDestroy(hid_provider_);
        hid_provider_ = nullptr;
    }

    stop_net_test_worker();
    stop_decode_worker();
    decoder_.shutdown();
    close_audio();

    close_client();
    if (connector_.busy() && connector_.pairing()) bridge_notice_ = "bridge_pair_cancelled";
    connector_.stop();
    tunnel_.reset();
    client_cfg_.transport = nullptr;
    fallback_at_ = bridge_deadline_ = {};
    bridge_lan_test_ = false;
    telemetry_.modify([](StreamStats& st) {
        st.route = Route::Unknown;
        st.ping_ms = 0;
    });

    {
        std::lock_guard<std::mutex> lock(frame_mutex_);
        has_new_frame_ = false;
        latest_frame_.release_hw_frame();
    }
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        volatile uint8_t* psk = pending_session_info_.sessionKey;
        for (size_t i = 0; i < sizeof(pending_session_info_.sessionKey); ++i) psk[i] = 0;
        pending_session_info_ = {};
        has_pending_session_ = false;
        connect_on_discover_ = false;
        has_pin_target_host_ = false;
    }
    stream_pin_needed_.store(false);
    guide_pulse_phase_ = 0;
    hid_input_dirty_ = false;
    last_hid_flush_ = {};
    hid_resync_requested_.store(false);
    hid_resync_attempts_ = 0;
    next_hid_resync_ = {};
    touch_mouse_down_ = false;
    touch_pending_motion_ = false;
    touch_last_send_time_ = {};
    active_touches_.clear();
    apply_config_updates();
    session_lost_.store(false);
    session_had_video_.store(false);
}

void SteamClient::apply_config_updates() {
    std::vector<std::function<bool(AppConfig&)>> updates;
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        updates.swap(config_updates_);
    }
    bool changed = false;
    for (auto& update : updates) changed = update(config_) || changed;
    if (changed) config_.save(Platform::config_path());
}

void SteamClient::queue_config_update(std::function<bool(AppConfig&)> update) {
    std::lock_guard<std::mutex> lock(state_mutex_);
    config_updates_.push_back(std::move(update));
}

void SteamClient::tick_reconnect() {
    using namespace std::chrono;
    const auto now = steady_clock::now();
    const bool lost = session_lost_.exchange(false);
    const bool had_video = session_had_video_.load();
    auto finish = [this]() {
        waiting_for_network_ = false;
        reconnect_attempts_ = 0;
        host_disconnected_.store(true);
    };
    auto offline = []() {
        // LAN play also works on networks without Internet access.
        u32 ip = 0;
        return R_FAILED(nifmGetCurrentIpAddress(&ip)) || ip == 0;
    };

    if (!waiting_for_network_) {
        if (lost && session_ && IHS_SessionPeerDisconnected(session_) && !reconnect_attempts_) {
            logger_.info("Stream ended by Steam, skipping reconnect");
            finish();
            return;
        }
        if (reconnect_attempts_ && had_video && !lost) {
            logger_.info("Reconnect succeeded, first frame decoded");
            reconnect_attempts_ = 0;
        }
        const bool expired = reconnect_attempts_ && now >= reconnect_deadline_;
        if (!lost && !expired) {
            if (!session_ || !had_video || now < next_link_check_) return;
            next_link_check_ = now + milliseconds(500);
            // The host sends control traffic even during a static or paused picture.
            const auto idle = IHS_SessionReceiveIdleMs(session_);
            if (idle < 2000 || (idle < 12000 && !offline())) return;
            logger_.warn("Stream stopped receiving packets for " + std::to_string(idle) + " ms");
        }
        if (bridge_lan_test_ || !config_.auto_reconnect || (!had_video && !reconnect_attempts_) || reconnect_attempts_ >= 3) {
            if (reconnect_attempts_) logger_.warn("Reconnect attempts exhausted");
            finish();
            return;
        }
        if (!reconnect_attempts_) {
            reconnect_started_.store(true);
            network_wait_deadline_ = now + seconds(60);
        }
        stop_transport();
        waiting_for_network_ = true;
        next_link_check_ = steady_clock::now();
        telemetry_.modify([this](StreamStats& st) {
            st.streaming = false;
            st.status_text = i18n_.tr("status_reconnecting");
        });
        logger_.info("Reconnect waiting for LAN address");
        return;
    }

    if (now >= network_wait_deadline_) {
        logger_.warn("Reconnect timed out waiting for network");
        finish();
        return;
    }
    if (now < next_link_check_) return;
    next_link_check_ = now + milliseconds(500);
    if (offline()) return;
    waiting_for_network_ = false;
    ++reconnect_attempts_;
    logger_.info("Reconnect attempt " + std::to_string(reconnect_attempts_) + "/3");
    const bool started = start_connect_attempt(pending_game_id_);
    reconnect_deadline_ = steady_clock::now() + (started ? seconds(fallback_at_ == steady_clock::time_point{} ? 10 : 32) : seconds(2));
}

void SteamClient::tick() {
    apply_config_updates();
    const bool low_lat_aud = config_.low_latency_audio;
    low_latency_audio_.store(low_lat_aud, std::memory_order_relaxed);
    if (session_) {
        IHS_SessionSetLowLatencyAudio(session_, low_lat_aud);
        if (net_test_mode_.load() && tunnel_) {
            IHS_SessionNetworkHealth health{};
            if (IHS_SessionGetNetworkHealth(session_, &health))
                telemetry_.modify([&](StreamStats& st) { st.ping_ms = health.pingMs; });
        }
    }
    if (net_test_stop_requested_.exchange(false)) {
        net_test_mode_.store(false);
        stop();
        return;
    }
    tick_bridge();
    tick_reconnect();
    if (host_disconnected_.load() || waiting_for_network_) return;
    IHS_SessionInfo info{};
    bool should_start = false;
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        if (has_pending_session_) {
            info = pending_session_info_;
            volatile uint8_t* psk = pending_session_info_.sessionKey;
            for (size_t i = 0; i < sizeof(pending_session_info_.sessionKey); ++i) psk[i] = 0;
            pending_session_info_ = {};
            has_pending_session_ = false;
            should_start = true;
        }
    }

    if (!should_start) {
        if (session_) {
            if (guide_pulse_phase_ != 0 && std::chrono::steady_clock::now() >= guide_pulse_due_) {
                const SDL_JoystickID jid = active_controller_instance_id();
                if (guide_pulse_phase_ == 1) {
                    if (jid >= 0 && IHS_HIDSDLSetGuideButton(session_, jid, true)) {
                        guide_pulse_phase_ = 2;
                        guide_pulse_due_ = std::chrono::steady_clock::now() + std::chrono::milliseconds(80);
                    } else {
                        guide_pulse_phase_ = 0;
                    }
                } else {
                    guide_pulse_phase_ = 0;
                    if (jid >= 0) IHS_HIDSDLSetGuideButton(session_, jid, false);
                }
            }
            IHS_HIDSDLTickSwitchRumble(session_);
            poll_fast_input();
            if (touch_mouse_down_ && touch_pending_motion_ && !net_test_mode_.load()) {
                const auto now = std::chrono::steady_clock::now();
                if (now - touch_last_send_time_ >= std::chrono::milliseconds(16)) {
                    touch_pending_motion_ = false;
                    touch_last_sent_x_ = touch_pending_x_;
                    touch_last_sent_y_ = touch_pending_y_;
                    touch_last_send_time_ = now;
                    IHS_SessionSendMousePosition(session_, touch_pending_x_, touch_pending_y_);
                }
            }
            tick_stream_governor();
            bool capture_timed_out = false;
            {
                std::lock_guard<std::mutex> lock(state_mutex_);
                capture_timed_out = !video_started_ && !net_test_mode_.load() && reconnect_attempts_ == 0 &&
                    requested_launch_mode_ == StreamLaunchMode::Desktop &&
                    session_connected_at_ != std::chrono::steady_clock::time_point{} &&
                    std::chrono::steady_clock::now() - session_connected_at_ >= std::chrono::milliseconds(3500);
            }
            if (capture_timed_out) {
                logger_.warn("Desktop capture timed out waiting for usable video");
                desktop_capture_failed_.store(true);
                host_disconnected_.store(true);
                stop();
                return;
            }
        }
        return;
    }

    // D-A103: Close discovery IHS_Client before opening the media IHS_Session
    // so the discovery UDP socket and thread do not compete for Switch bsd:u resources.
    close_client();

    destroy_session();
    if (hid_provider_) {
        IHS_HIDProviderSDLDestroy(hid_provider_);
        hid_provider_ = nullptr;
    }

    video_started_ = false;
    session_connected_at_ = {};
    if (tunnel_) tunnel_->set_session_port(info.address.port);
    session_ = IHS_SessionCreate(&client_cfg_, &info);
    {
        volatile uint8_t* isk = info.sessionKey;
        for (size_t i = 0; i < sizeof(info.sessionKey); ++i) isk[i] = 0;
    }
    if (session_ && net_test_mode_.load()) {
        net_test_host_target_kbps_.store(0);
        IHS_SessionEnableNetworkTest(session_, 15000, &SteamClient::on_net_test_packet, this);
    }
    if (!session_) {
        logger_.error("IHS_SessionCreate failed");
        telemetry_.modify([this](StreamStats& s) {
            s.status_text = i18n_.tr("status_session_init_error");
        });
        return;
    }

    IHS_SessionSetLogFunction(session_, &SteamClient::on_ihs_log);

    static const IHS_StreamSessionCallbacks sess_cb = {
        nullptr,
        nullptr,
        &SteamClient::on_session_configuring,
        &SteamClient::on_session_connected,
        &SteamClient::on_session_disconnected,
        nullptr,
        &SteamClient::on_activity_changed,
        &SteamClient::on_game_icon
    };
    static const IHS_StreamVideoCallbacks video_cb = {
        &SteamClient::on_video_start,
        &SteamClient::on_video_submit,
        &SteamClient::on_video_stop,
        nullptr,
        &SteamClient::on_video_target_framerate,
        nullptr,
        nullptr,
        nullptr
    };
    static const IHS_StreamAudioCallbacks audio_cb = {
        &SteamClient::on_audio_start,
        &SteamClient::on_audio_submit,
        &SteamClient::on_audio_stop
    };

    IHS_SessionSetSessionCallbacks(session_, &sess_cb, this);
    IHS_SessionSetVideoCallbacks(session_, &video_cb, this);
    IHS_SessionSetAudioCallbacks(session_, &audio_cb, this);

    static const IHS_HIDProviderSDLDeviceList kUnmanagedDeviceList = {
        &SteamClient::hid_list_count,
        &SteamClient::hid_list_index,
        &SteamClient::hid_list_instance_id,
        &SteamClient::hid_list_controller
    };
    if (!net_test_mode_.load()) {
        hid_provider_ = IHS_HIDProviderSDLCreateUnmanaged(&kUnmanagedDeviceList, this);
        if (hid_provider_) {
            IHS_SessionHIDAddProvider(session_, hid_provider_);
            logger_.info("Attached unmanaged single-controller SDL HID provider (count=" +
                         std::to_string(hid_list_count(this)) +
                         ", instanceId=" + std::to_string(active_controller_instance_id()) + ")");
        }
    }

    logged_deadzone_.fill(false);
    logger_.info("Connecting IHS_Session to Steam host, stick deadzones L=" +
                 std::to_string(config_.left_stick_deadzone) + "% R=" +
                 std::to_string(config_.right_stick_deadzone) + "%");
    if (!IHS_SessionConnect(session_)) {
        logger_.error("IHS_SessionConnect failed");
        telemetry_.modify([this](StreamStats& s) {
            s.status_text = i18n_.tr("status_video_connect_error");
        });
    }
}

SDL_JoystickID SteamClient::active_controller_instance_id() const {
    SDL_GameController* ctrl = get_controller_ ? get_controller_() : nullptr;
    if (!ctrl) return -1;
    SDL_Joystick* joy = SDL_GameControllerGetJoystick(ctrl);
    return joy ? SDL_JoystickInstanceID(joy) : -1;
}

size_t SteamClient::hid_list_count(void* context) {
    auto* self = static_cast<SteamClient*>(context);
    return (self && self->get_controller_ && self->get_controller_() != nullptr) ? 1u : 0u;
}

int SteamClient::hid_list_index(SDL_JoystickID instance_id, void* context) {
    auto* self = static_cast<SteamClient*>(context);
    if (!self) return -1;
    const SDL_JoystickID active = self->active_controller_instance_id();
    return (active >= 0 && active == instance_id) ? 0 : -1;
}

SDL_JoystickID SteamClient::hid_list_instance_id(int index, void* context) {
    auto* self = static_cast<SteamClient*>(context);
    if (!self || index != 0) return -1;
    return self->active_controller_instance_id();
}

SDL_GameController* SteamClient::hid_list_controller(int index, void* context) {
    auto* self = static_cast<SteamClient*>(context);
    if (!self || index != 0 || !self->get_controller_) return nullptr;
    return self->get_controller_();
}

void SteamClient::handle_sdl_event(const SDL_Event& ev) {
    if (!session_ || !session_had_video_.load() || session_lost_.load()) return;
    const SDL_JoystickID active_id = active_controller_instance_id();
    switch (ev.type) {
        case SDL_CONTROLLERDEVICEADDED:
            // AppUI owns the single Switch controller; ignore extra SDL slots 1..7
            // so we never trigger spurious DeviceChange notifications in Steam.
            return;
        case SDL_CONTROLLERDEVICEREMOVED:
            if (active_id < 0 || ev.cdevice.which != active_id) return;
            break;
        case SDL_CONTROLLERBUTTONDOWN:
        case SDL_CONTROLLERBUTTONUP:
            if (active_id < 0 || ev.cbutton.which != active_id) return;
            break;
        case SDL_CONTROLLERAXISMOTION:
            if (active_id < 0 || ev.caxis.which != active_id) return;
            if (ev.caxis.axis <= SDL_CONTROLLER_AXIS_RIGHTY && get_controller_) {
                const bool left = ev.caxis.axis <= SDL_CONTROLLER_AXIS_LEFTY;
                const int deadzone = left ? config_.left_stick_deadzone : config_.right_stick_deadzone;
                auto* controller = get_controller_();
                if (deadzone > 0 && controller) {
                    const auto x = left ? SDL_CONTROLLER_AXIS_LEFTX : SDL_CONTROLLER_AXIS_RIGHTX;
                    const auto y = left ? SDL_CONTROLLER_AXIS_LEFTY : SDL_CONTROLLER_AXIS_RIGHTY;
                    const auto raw_x = SDL_GameControllerGetAxis(controller, x);
                    const auto raw_y = SDL_GameControllerGetAxis(controller, y);
                    const auto filtered = apply_stick_deadzone(raw_x, raw_y, deadzone);
                    auto& logged = logged_deadzone_[left ? 0 : 1];
                    if (!logged && (raw_x || raw_y) && !filtered[0] && !filtered[1]) {
                        logged = true;
                        logger_.info(std::string("Stick deadzone suppressed input: ") + (left ? "L" : "R"));
                    }
                    SDL_Event axis_event = ev;
                    axis_event.caxis.axis = x;
                    axis_event.caxis.value = filtered[0];
                    hid_input_dirty_ |= IHS_HIDHandleSDLEvent(session_, &axis_event);
                    axis_event.caxis.axis = y;
                    axis_event.caxis.value = filtered[1];
                    hid_input_dirty_ |= IHS_HIDHandleSDLEvent(session_, &axis_event);
                    return;
                }
            }
            break;
        case SDL_CONTROLLERSENSORUPDATE:
            if (active_id < 0 || ev.csensor.which != active_id) return;
            break;
        default:
            return;
    }
    const bool handled = IHS_HIDHandleSDLEvent(session_, &ev);
    if (handled && (ev.type == SDL_CONTROLLERAXISMOTION || ev.type == SDL_CONTROLLERSENSORUPDATE)) {
        hid_input_dirty_ = true;
    } else if (!handled && ev.type == SDL_CONTROLLERBUTTONDOWN &&
               ev.cbutton.button <= SDL_CONTROLLER_BUTTON_DPAD_RIGHT &&
               std::chrono::steady_clock::now() >= next_hid_resync_) {
        // A button with no matching open device can trigger recovery even when
        // Steam kept the same activity throughout the game.
        hid_resync_requested_.store(true);
    }
}


void SteamClient::poll_fast_input() {
    if (!session_ || !session_had_video_.load() || session_lost_.load()) return;
    const SDL_JoystickID id = active_controller_instance_id();
    if (hid_resync_requested_.exchange(false)) hid_resync_attempts_ = 3;
    if (hid_resync_attempts_ && id >= 0 && std::chrono::steady_clock::now() >= next_hid_resync_) {
        next_hid_resync_ = std::chrono::steady_clock::now() + std::chrono::seconds(2);
        --hid_resync_attempts_;
        if (IHS_HIDSDLResendInput(session_, id)) {
            hid_resync_attempts_ = 0;
            logger_.info("Resent full controller state to Steam (instanceId=" + std::to_string(id) + ")");
        } else if (IHS_SessionHIDNotifyDeviceChange(session_)) {
            logger_.info("Advertised controller again while waiting for Steam to start reports (instanceId=" +
                         std::to_string(id) + ")");
        }
    }
    if (poll_switch_sixaxis(session_, id, logger_)) {
        hid_input_dirty_ = true;
    }
    if (hid_input_dirty_ && id >= 0) {
        const auto now = std::chrono::steady_clock::now();
        if (last_hid_flush_ == std::chrono::steady_clock::time_point{} ||
            now - last_hid_flush_ >= std::chrono::milliseconds(8)) {
            hid_input_dirty_ = false;
            last_hid_flush_ = now;
            IHS_HIDSDLFlushDevice(session_, id);
        }
    }
}

void SteamClient::send_guide_pulse() {
    if (!session_ || net_test_mode_.load()) return;
    const SDL_JoystickID jid = active_controller_instance_id();
    if (jid < 0) return;
    (void)jid;
    IHS_HIDResetSDLGameControllers(session_);
    guide_pulse_phase_ = 1;
    guide_pulse_due_ = std::chrono::steady_clock::now() + std::chrono::milliseconds(25);
    logger_.info("Queued clean 2-phase Steam Guide pulse (L+R+MINUS)");
}

void SteamClient::send_quit_game() {
    if (!session_) return;
    on_focus_lost();
    IHS_SessionSendQuitGame(session_);
    std::this_thread::sleep_for(std::chrono::milliseconds(120));
    stop();
}

void SteamClient::on_focus_lost() {
    stop_switch_sixaxis();
    IHS_HIDSDLZeroRumble();
    if (session_ && !net_test_mode_.load()) {
        if (guide_pulse_phase_ != 0) {
            guide_pulse_phase_ = 0;
            const SDL_JoystickID jid = active_controller_instance_id();
            if (jid >= 0) IHS_HIDSDLSetGuideButton(session_, jid, false);
        }
        IHS_HIDResetSDLGameControllers(session_);
        active_touches_.clear();
        touch_pending_motion_ = false;
        if (touch_mouse_down_) {
            IHS_SessionSendMouseUp(session_, IHS_MOUSE_BUTTON_LEFT);
            touch_mouse_down_ = false;
        }
    } else {
        active_touches_.clear();
        touch_pending_motion_ = false;
        touch_mouse_down_ = false;
    }
}

void SteamClient::send_touch_event(int kind, uint64_t finger_id, float x, float y) {
    if (!session_ || net_test_mode_.load() || !config_.touch_input_enabled) return;
    x = std::clamp(x, 0.0f, 1.0f);
    y = std::clamp(y, 0.0f, 1.0f);
    const auto now = std::chrono::steady_clock::now();
    if (kind == 0) {
        active_touches_[finger_id] = {x, y};
        if (!touch_mouse_down_) {
            touch_mouse_down_ = true;
            touch_primary_finger_ = finger_id;
            touch_last_sent_x_ = x;
            touch_last_sent_y_ = y;
            touch_pending_motion_ = false;
            touch_last_send_time_ = now;
            IHS_SessionSendMousePosition(session_, x, y);
            IHS_SessionSendMouseDown(session_, IHS_MOUSE_BUTTON_LEFT);
        }
    } else if (kind == 1) {
        active_touches_[finger_id] = {x, y};
        if (touch_mouse_down_ && finger_id == touch_primary_finger_) {
            constexpr float kDeadbandX = 1.2f / 1280.0f;
            constexpr float kDeadbandY = 1.2f / 720.0f;
            if (std::fabs(x - touch_last_sent_x_) < kDeadbandX &&
                std::fabs(y - touch_last_sent_y_) < kDeadbandY) {
                return;
            }
            if (touch_last_send_time_ == std::chrono::steady_clock::time_point{} ||
                now - touch_last_send_time_ >= std::chrono::milliseconds(16)) {
                touch_pending_motion_ = false;
                touch_last_sent_x_ = x;
                touch_last_sent_y_ = y;
                touch_last_send_time_ = now;
                IHS_SessionSendMousePosition(session_, x, y);
            } else {
                touch_pending_motion_ = true;
                touch_pending_x_ = x;
                touch_pending_y_ = y;
            }
        }
    } else {
        active_touches_.erase(finger_id);
        if (touch_mouse_down_ && finger_id == touch_primary_finger_) {
            constexpr float kFlushEpsX = 0.75f / 1280.0f;
            constexpr float kFlushEpsY = 0.75f / 720.0f;
            const float final_x = touch_pending_motion_ ? touch_pending_x_ : x;
            const float final_y = touch_pending_motion_ ? touch_pending_y_ : y;
            if (touch_pending_motion_ ||
                std::fabs(final_x - touch_last_sent_x_) >= kFlushEpsX ||
                std::fabs(final_y - touch_last_sent_y_) >= kFlushEpsY) {
                IHS_SessionSendMousePosition(session_, final_x, final_y);
            }
            IHS_SessionSendMouseUp(session_, IHS_MOUSE_BUTTON_LEFT);
            touch_mouse_down_ = false;
            touch_pending_motion_ = false;
            touch_last_send_time_ = now;
        }
    }
}

bool SteamClient::wait_for_video_frame(int max_wait_ms) {
    std::unique_lock<std::mutex> lock(frame_mutex_);
    if (has_new_frame_) return true;
    return frame_cv_.wait_for(lock, std::chrono::milliseconds(max_wait_ms), [this]() { return has_new_frame_; });
}

bool SteamClient::consume_video_frame(DecodedFrameNV12& out_frame) {
    std::lock_guard<std::mutex> lock(frame_mutex_);
    if (!has_new_frame_) return false;
    swap_frame_buffers(out_frame, latest_frame_);
    has_new_frame_ = false;
    return true;
}

void SteamClient::report_frame_upload(uint16_t frame_id, bool complete) {
    if (!session_) return;
    IHS_SessionReportVideoFrameStageNow(session_, frame_id,
        complete ? IHS_VideoFrameStageUploadEnd : IHS_VideoFrameStageUploadBegin);
}

void SteamClient::report_frame_result(uint16_t frame_id, bool submitted) {
    if (!session_) return;
    if (!submitted) ++total_frames_dropped_;
    IHS_SessionReportVideoFrameComplete(session_, frame_id,
        submitted ? IHS_VideoFrameResultDisplayed : IHS_VideoFrameResultDroppedLate);
}

bool SteamClient::take_stream_pin_prompt(bool& out_rejected, std::string& out_host_name) {
    if (!stream_pin_needed_.exchange(false)) return false;
    std::lock_guard<std::mutex> lock(state_mutex_);
    if (!client_ || !has_pin_target_host_) return false;
    out_rejected = stream_pin_rejected_;
    out_host_name = pin_target_host_.hostname[0] ? pin_target_host_.hostname : session_host_ip_;
    return true;
}

void SteamClient::submit_stream_pin(const std::string& pin) {
    if (!AppConfig::is_valid_stream_pin(pin)) {
        stop();
        return;
    }
    IHS_HostInfo target{};
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        if (!client_ || !has_pin_target_host_) return;
        stream_pin_ = pin;
        stream_pin_rejected_ = false;
        target = pin_target_host_;
    }
    telemetry_.modify([this, target](StreamStats& st) {
        st.status_text = std::string(target.hostname) + " — " + i18n_.tr("status_stream_wait");
    });
    if (net_test_mode_.load()) {
        telemetry_.modify_net_test([this](NetTestStats& nt) {
            nt.status_text = i18n_.tr("status_stream_wait");
        });
    }
    request_streaming(target);
}

void SteamClient::request_streaming(const IHS_HostInfo& host) {
    const StreamProfile& prof = requested_profile_;

    IHS_StreamingRequest req{};
    req.pin[0] = '\0';
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        if (AppConfig::is_valid_stream_pin(stream_pin_)) {
            std::snprintf(req.pin, sizeof(req.pin), "%s", stream_pin_.c_str());
        }
    }
    req.streamingEnable.video = true;
    req.streamingEnable.audio = true;
    req.streamingEnable.input = true;
    req.maxResolution.x = prof.width();
    req.maxResolution.y = prof.height();
    req.audioChannelCount = 2;
    req.streamingInterface = (requested_launch_mode_ == StreamLaunchMode::Desktop)
                             ? IHS_StreamInterfaceDesktop
                             : IHS_StreamInterfaceBigPicture;
    req.maxFps = net_test_mode_.load() ? 60 : prof.fps;
    if (net_test_mode_.load()) {
        req.maxResolution.x = 1920;
        req.maxResolution.y = 1080;
    }
    req.gameId = net_test_mode_.load() ? 0 : pending_game_id_;
    req.networkTest = net_test_mode_.load();

    logger_.info(std::string("Sending streaming request to ") + host.hostname +
                 " (gameId=" + std::to_string(req.gameId) + ", " +
                 std::to_string(req.maxResolution.x) + "x" + std::to_string(req.maxResolution.y) +
                 "@" + std::to_string(req.maxFps) + ", " +
                 std::to_string(prof.bitrate_kbps) + " kbps, mode=" +
                 AppConfig::launch_mode_to_string(requested_launch_mode_) + ")");
    if (!IHS_ClientStreamingRequest(client_, &host, &req) && client_cfg_.transport) {
        logger_.warn("[Bridge] Failed to start Steam launch request");
        on_stream_failed(client_, &host, IHS_StreamingFailed, this);
    }
}

void SteamClient::request_pairing(IHS_Client* client, const IHS_HostInfo& host) {
    const std::string pin = generate_pin();
    if (!IHS_ClientAuthorizationRequest(client, &host, pin.c_str())) {
        on_auth_failed(client, &host, IHS_AuthorizationFailed, this);
        return;
    }
    logger_.info("Requesting PIN pairing");
    telemetry_.modify([&](StreamStats& st) {
        st.status_text = std::string(host.hostname) + " — " + i18n_.tr("status_pin_prompt") + pin;
    });
}

void SteamClient::on_discovered(IHS_Client* client, const IHS_HostInfo* host, void* context) {
    auto* self = static_cast<SteamClient*>(context);
    if (!host) return;
    const bool remote = self->client_cfg_.transport != nullptr;
    if (remote && (host->clientId != self->requested_host_id_ ||
                   host->address.port != bridge::kSteamPort)) return;
    uint32_t ip4 = 0;
    std::memcpy(&ip4, host->address.ip.v4.data, sizeof(ip4));
    const bool local = self->local_mask_ && ((ip4 ^ self->local_ip_) & self->local_mask_) == 0;
    const Route route = remote ? (self->bridge_lan_test_ ? Route::BridgeLanTest : Route::Bridge)
                               : local ? Route::Lan : Route::Direct;
    if (!remote) self->telemetry_.routes.observed(host->clientId, route);

    char* ip_str = IHS_IPAddressToString(&host->address.ip);
    const std::string ip = ip_str ? ip_str : "";
    if (ip_str) std::free(ip_str);
    if (ip.empty()) return;

    bool should_connect = false;
    bool probe_sibling_ports = false;
    const bool forgotten = self->forgotten_host_ids_.contains(host->clientId);
    {
        std::lock_guard<std::mutex> lock(self->state_mutex_);
        SavedHost sh;
        sh.hostname = host->hostname;
        sh.ip = ip;
        sh.client_id = host->clientId;
        sh.port = host->address.port;
        if (!remote && !self->connect_on_discover_ && self->unicast_probed_ips_.insert(ip).second) {
            probe_sibling_ports = true;
        }
        if (forgotten && !self->show_forgotten_hosts_ &&
            (!self->connect_on_discover_ || self->requested_host_id_ != sh.client_id)) {
            if (probe_sibling_ports) {
                // Still probe sibling ports (e.g. 27047 ASL alongside forgotten 27036 Steam)
                IHS_ClientDiscoveryPingAddress(client, ip.c_str());
            }
            return;
        }
        if (self->connect_on_discover_ && !self->host_locked_ &&
            AppConfig::matches_discovery(self->requested_host_id_, self->requested_host_ip_, sh)) {
            self->host_locked_ = true;
            self->connect_on_discover_ = false;
            self->current_host_ = *host;
            self->session_host_ip_ = ip;
            should_connect = true;
        }
        if (!remote) self->config_updates_.push_back([sh = std::move(sh), should_connect](AppConfig& config) {
            const auto* previous = config.find_saved_host(sh.ip, sh.client_id);
            bool changed = !previous || previous->ip != sh.ip || previous->hostname != sh.hostname ||
                           (sh.port != 0 && previous->port != sh.port);
            if (changed) config.upsert_saved_host(sh);
            if (config.selected_host_ip.empty() || should_connect ||
                (!config.selected_host_id && config.selected_host_ip == sh.ip)) {
                config.select_host(sh);
                changed = true;
            }
            return changed;
        });
    }

    if (probe_sibling_ports && !should_connect) {
        IHS_ClientDiscoveryPingAddress(client, ip.c_str());
    }

    if (!should_connect) {
        return;
    }

    if (remote) self->logger_.info("[Bridge] Steam Status matched, requesting stream");
    // Keep the legacy key available to previously paired hosts during migration.
    if (forgotten || !read_host_key(Platform::data_dir(), host->clientId, self->device_id_, self->secret_key_)) {
        if (!forgotten && self->requested_host_was_paired_) {
            std::memcpy(self->secret_key_, self->legacy_key_, sizeof(self->secret_key_));
        } else {
            fill_random_bytes(self->secret_key_, sizeof(self->secret_key_));
        }
    }
    IHS_ClientUpdateSecretKey(client, self->secret_key_);
    IHS_ClientStopDiscovery(client);

    self->telemetry_.modify([self, host, ip, route](StreamStats& st) {
        st.route = route;
        st.host_name = host->hostname;
        st.status_text = std::string(host->hostname) + (via_bridge(route) ? "" : " (" + ip + ")") +
                         " — " + self->i18n_.tr("status_found_connecting");
    });

    if (forgotten) self->request_pairing(client, *host);
    else self->request_streaming(*host);
}

void SteamClient::on_auth_retry(IHS_Client*, const IHS_HostInfo* host, const char* pin, void* context) {
    auto* self = static_cast<SteamClient*>(context);
    self->telemetry_.modify([self, host, pin](StreamStats& st) {
        st.status_text = std::string(host ? host->hostname : "Steam") + " — " +
                         self->i18n_.tr("status_pin_retry") + pin;
    });
}

void SteamClient::on_auth_success(IHS_Client* client, const IHS_HostInfo* host, uint64_t steam_id, void* context) {
    auto* self = static_cast<SteamClient*>(context);
    self->logger_.info("Authorization succeeded! steamId=" + std::to_string(steam_id));
    const bool key_saved = self->save_identity(client);

    if (host) {
        char* ip_str = IHS_IPAddressToString(&host->address.ip);
        if (ip_str) {
            SavedHost sh;
            sh.hostname = host->hostname;
            sh.ip = ip_str;
            sh.client_id = host->clientId;
            sh.paired = true;
            sh.port = host->address.port;
            std::free(ip_str);
            self->queue_config_update([sh = std::move(sh), key_saved](AppConfig& config) {
                config.upsert_saved_host(sh);
                if (key_saved) config.forgotten_host_ids.erase(sh.client_id);
                return true;
            });
        }
    }

    self->telemetry_.modify([self](StreamStats& st) {
        st.status_text = self->i18n_.tr("status_auth_ok");
    });
    if (host) {
        self->request_streaming(*host);
    }
}

void SteamClient::on_auth_failed(IHS_Client* /*client*/, const IHS_HostInfo* /*host*/,
                                 IHS_AuthorizationResult result, void* context) {
    auto* self = static_cast<SteamClient*>(context);
    self->logger_.error("Authorization failed, result=" + std::to_string(static_cast<int>(result)));
    self->telemetry_.modify([self](StreamStats& st) {
        st.status_text = self->i18n_.tr("status_auth_fail");
    });
    if (self->net_test_mode_.load()) {
        self->telemetry_.modify_net_test([self](NetTestStats& nt) {
            nt.active = false;
            nt.failed = true;
            nt.status_text = self->i18n_.tr("status_auth_fail");
        });
    }
}

void SteamClient::on_stream_progress(IHS_Client* /*client*/, const IHS_HostInfo* /*host*/, void* context) {
    auto* self = static_cast<SteamClient*>(context);
    self->telemetry_.modify([self](StreamStats& st) {
        st.status_text = self->i18n_.tr("status_stream_wait");
    });
}

void SteamClient::on_stream_success(IHS_Client* client, const IHS_HostInfo* host,
                                    const IHS_SocketAddress* address,
                                    const uint8_t* session_key, size_t session_key_len, void* context) {
    auto* self = static_cast<SteamClient*>(context);
    if (!address || address->port == 0 || !session_key ||
        (session_key_len != 16 && session_key_len != 32)) {
        self->logger_.error("Rejected streaming grant with invalid session key or port (keyLen=" +
                            std::to_string(session_key_len) + ")");
        on_stream_failed(client, host, IHS_StreamingFailed, context);
        return;
    }
    if (self->client_cfg_.transport) self->logger_.info("[Bridge] Steam session granted");
    self->logger_.info("Streaming request granted by host! Preparing session...");
    const bool key_saved = self->save_identity(client);

    if (host && !self->client_cfg_.transport) {
        char* ip_str = IHS_IPAddressToString(&host->address.ip);
        if (ip_str) {
            SavedHost sh;
            sh.hostname = host->hostname;
            sh.ip = ip_str;
            sh.client_id = host->clientId;
            sh.paired = true;
            sh.port = host->address.port;
            std::free(ip_str);
            self->queue_config_update([sh = std::move(sh), key_saved](AppConfig& config) {
                config.upsert_saved_host(sh);
                if (key_saved) config.forgotten_host_ids.erase(sh.client_id);
                return true;
            });
        }
    }

    {
        std::lock_guard<std::mutex> lock(self->state_mutex_);
        std::memset(&self->pending_session_info_, 0, sizeof(self->pending_session_info_));
        self->pending_session_info_.address = *address;
        self->session_stream_port_ = address->port;
        std::memcpy(self->pending_session_info_.sessionKey, session_key, session_key_len);
        self->pending_session_info_.sessionKeyLen = session_key_len;
        self->has_pin_target_host_ = false;
        self->stream_pin_rejected_ = false;
        self->has_pending_session_ = true;
    }
    self->stream_pin_needed_.store(false);

    self->telemetry_.modify([self](StreamStats& st) {
        st.status_text = self->i18n_.tr("status_stream_wait");
    });
}

void SteamClient::on_stream_failed(IHS_Client* client, const IHS_HostInfo* host,
                                   IHS_StreamingResult result, void* context) {
    auto* self = static_cast<SteamClient*>(context);
    self->logger_.warn("Streaming request returned result=" + std::to_string(static_cast<int>(result)));

    if (result == IHS_StreamingUnauthorized && self->client_cfg_.transport) {
        const auto msg = self->i18n_.tr("bridge_repair");
        self->telemetry_.modify([&](StreamStats& st) { st.status_text = msg; });
        if (self->net_test_mode_.load()) self->telemetry_.modify_net_test([&](NetTestStats& nt) {
            nt.active = false;
            nt.failed = true;
            nt.status_text = msg;
        });
        return;
    }
    if (result == IHS_StreamingUnauthorized && host) {
        self->request_pairing(client, *host);
        return;
    }

    if (result == IHS_StreamingPINRequired && host) {
        bool rejected = false;
        {
            std::lock_guard<std::mutex> lock(self->state_mutex_);
            rejected = !self->stream_pin_.empty();
            self->stream_pin_.clear();
            self->stream_pin_rejected_ = rejected;
            self->pin_target_host_ = *host;
            self->has_pin_target_host_ = true;
        }
        self->reconnect_attempts_ = 0;
        self->waiting_for_network_ = false;
        const std::string msg = self->i18n_.tr(rejected ? "host_pin_retry" : "status_host_pin_wait");
        self->telemetry_.modify([host, msg](StreamStats& st) {
            st.status_text = std::string(host->hostname) + " — " + msg;
        });
        if (self->net_test_mode_.load()) {
            self->telemetry_.modify_net_test([msg](NetTestStats& nt) {
                nt.status_text = msg;
            });
        }
        self->stream_pin_needed_.store(true);
        return;
    }

    if (self->net_test_mode_.load()) {
        self->telemetry_.modify_net_test([self, result](NetTestStats& nt) {
            nt.active = false;
            nt.failed = true;
            nt.status_text = self->i18n_.tr("status_stream_error") +
                             " (#" + std::to_string(static_cast<int>(result)) + ")";
        });
    }

    self->telemetry_.modify([self, result](StreamStats& st) {
        if (result == IHS_StreamingScreenLocked) {
            st.status_text = self->i18n_.tr("status_screen_locked");
        } else {
            st.status_text = self->i18n_.tr("status_stream_error") +
                             " (#" + std::to_string(static_cast<int>(result)) + ")";
        }
    });
}

void SteamClient::on_session_configuring(IHS_Session* /*session*/, IHS_SessionConfig* config, void* context) {
    auto* self = static_cast<SteamClient*>(context);
    const StreamProfile& prof = self->requested_profile_;

    config->enableAudio = true;
    config->enableHevc = (self->requested_codec_ != CodecPreference::H264);
    config->maxBitrateKbps = self->net_test_mode_.load() ? 45000 : prof.bitrate_kbps;
    config->maxWidth = prof.width();
    config->maxHeight = prof.height();
    config->maxFps = self->net_test_mode_.load() ? 60 : prof.fps;
    config->quality = static_cast<int32_t>(prof.host_quality);
    config->enableFec = self->requested_fec_;
    config->lowLatencyVideo = self->requested_low_latency_video_;
    config->lowLatencyAudio = self->low_latency_audio_.load(std::memory_order_relaxed);
    const bool docked = AppConfig::is_docked_now();
    uint32_t auto_cap_kbps = self->client_cfg_.transport ? 8000u : (docked ? 35000u : 28000u);
    {
        std::lock_guard<std::mutex> lock(self->state_mutex_);
        if (self->tested_bitrate_limit_kbps_ > 0 && self->tested_bridge_ == bool(self->client_cfg_.transport) &&
            self->session_host_ip_ == self->tested_host_ip_ &&
            docked == self->network_test_docked_) {
            auto_cap_kbps = self->tested_bitrate_limit_kbps_;
        }
        if (config->maxBitrateKbps == -1) {
            config->autoBitrateLimitKbps = auto_cap_kbps;
        }
        if (!self->net_test_mode_.load()) {
            const auto now_tp = std::chrono::steady_clock::now();
            const uint64_t now_ms = static_cast<uint64_t>(
                std::chrono::duration_cast<std::chrono::milliseconds>(now_tp.time_since_epoch()).count());
            self->governor_.reset(static_cast<uint32_t>(config->maxWidth),
                                  static_cast<uint32_t>(config->maxHeight),
                                  config->maxBitrateKbps,
                                  auto_cap_kbps,
                                  config->quality,
                                  prof.dynamic_resolution,
                                  now_ms);
            self->prev_net_health_ = {};
            self->prev_log_health_ = {};
            self->prev_gov_drops_ = 0;
            self->prev_gov_aud_underruns_ = 0;
            self->prev_log_aud_plc_ = 0;
            self->prev_log_aud_underruns_ = 0;
            self->quiet_health_intervals_ = 0;
            self->last_governor_tick_ = now_tp;
            self->next_governor_tick_ = now_tp + std::chrono::milliseconds(500);
            self->next_health_log_ = now_tp + std::chrono::seconds(5);
        }
    }

    self->logger_.info("Session configuring (" +
                       std::string(docked ? "Docked" : "Handheld") +
                       "): enableHevc=" + std::string(config->enableHevc ? "true" : "false") +
                       " bitrate=" + std::to_string(config->maxBitrateKbps) +
                       " autoCapKbps=" + std::to_string(config->autoBitrateLimitKbps) +
                       " dynRes=" + std::string(prof.dynamic_resolution ? "true" : "false") +
                       " res=" + std::to_string(config->maxWidth) + "x" + std::to_string(config->maxHeight) +
                       "@" + std::to_string(config->maxFps));
}

void SteamClient::tick_stream_governor() {
    if (!session_ || !session_had_video_.load() || session_lost_.load() || net_test_mode_.load()) {
        return;
    }
    const auto now = std::chrono::steady_clock::now();
    bool dyn_enabled = config_.active_profile().dynamic_resolution;
    if (const auto* gp = config_.find_game_profile(active_game_id_)) {
        dyn_enabled = AppConfig::is_docked_now() ? gp->docked.dynamic_resolution : gp->handheld.dynamic_resolution;
    }

    const uint64_t now_ms = static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count());

    StreamGovernorDecision toggle_dec{};
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        toggle_dec = governor_.set_dynamic_resolution(dyn_enabled, now_ms);
    }
    if (toggle_dec.config_changed) {
        IHS_SessionUpdateStreamingConfig(session_, toggle_dec.width, toggle_dec.height,
                                         toggle_dec.desired_bitrate_kbps, toggle_dec.desired_quality);
        logger_.info("StreamGovernor restored target resolution to " +
                     std::to_string(toggle_dec.width) + "x" + std::to_string(toggle_dec.height) +
                     " (Dynamic Resolution disabled)");
    }

    if (now < next_governor_tick_) {
        return;
    }

    IHS_SessionNetworkHealth cur{};
    if (!IHS_SessionGetNetworkHealth(session_, &cur)) {
        return;
    }

    telemetry_.modify([&](StreamStats& st) { st.ping_ms = cur.pingMs; });
    const uint64_t cur_drops = total_frames_dropped_.load(std::memory_order_relaxed);
    const uint64_t cur_aud_und = audio_underruns_.load(std::memory_order_relaxed);
    const uint64_t cur_aud_plc = audio_plc_frames_.load(std::memory_order_relaxed);

    StreamGovernorDecision dec{};
    uint32_t cur_cap = 0;
    uint32_t ceiling_cap = 0;
    uint32_t cur_w = 0;
    uint32_t cur_h = 0;
    bool emit_health_log = false;
    uint64_t log_rx_kbps = 0;
    uint32_t log_vpkts = 0, log_vmiss = 0, log_vdisc = 0;
    uint32_t log_amiss = 0, log_adisc = 0, log_kf = 0;
    uint64_t log_plc = 0, log_und = 0;

    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        const uint64_t dt_ms = static_cast<uint64_t>(std::max<int64_t>(
            100, std::chrono::duration_cast<std::chrono::milliseconds>(now - last_governor_tick_).count()));
        last_governor_tick_ = now;
        next_governor_tick_ = now + std::chrono::milliseconds(500);

        const uint64_t d_bytes = cur.videoRxBytes >= prev_net_health_.videoRxBytes
                                     ? (cur.videoRxBytes - prev_net_health_.videoRxBytes) : 0;
        StreamGovernorSample sample{};
        sample.now_ms = now_ms;
        sample.dt_ms = dt_ms;
        sample.rx_bitrate_kbps = static_cast<uint32_t>((static_cast<double>(d_bytes) * 8.0) / static_cast<double>(dt_ms));
        sample.video_rx_packets = cur.videoRxPackets - prev_net_health_.videoRxPackets;
        sample.video_missing_packets = cur.videoMissingPackets - prev_net_health_.videoMissingPackets;
        sample.video_discarded_slots = cur.videoDiscardedSlots - prev_net_health_.videoDiscardedSlots;
        sample.audio_missing_packets = cur.audioMissingPackets - prev_net_health_.audioMissingPackets;
        sample.audio_discarded_slots = cur.audioDiscardedSlots - prev_net_health_.audioDiscardedSlots;
        sample.audio_underruns_delta = static_cast<uint32_t>(cur_aud_und - prev_gov_aud_underruns_);
        sample.keyframe_requests_delta = cur.keyframeRequests - prev_net_health_.keyframeRequests;
        sample.decode_drops_delta = static_cast<uint32_t>(cur_drops - prev_gov_drops_);
        sample.ping_ms = cur.pingMs;

        prev_net_health_ = cur;
        prev_gov_drops_ = cur_drops;
        prev_gov_aud_underruns_ = cur_aud_und;

        dec = governor_.evaluate(sample);
        cur_cap = governor_.current_cap_kbps();
        ceiling_cap = governor_.ceiling_kbps();
        cur_w = governor_.current_width();
        cur_h = governor_.current_height();

        if (now >= next_health_log_) {
            next_health_log_ = now + std::chrono::seconds(5);
            const uint64_t l_bytes = cur.videoRxBytes >= prev_log_health_.videoRxBytes
                                         ? (cur.videoRxBytes - prev_log_health_.videoRxBytes) : 0;
            log_rx_kbps = (l_bytes * 8ULL) / 5000ULL;
            log_vpkts = cur.videoRxPackets - prev_log_health_.videoRxPackets;
            log_vmiss = cur.videoMissingPackets - prev_log_health_.videoMissingPackets;
            log_vdisc = cur.videoDiscardedSlots - prev_log_health_.videoDiscardedSlots;
            log_amiss = cur.audioMissingPackets - prev_log_health_.audioMissingPackets;
            log_adisc = cur.audioDiscardedSlots - prev_log_health_.audioDiscardedSlots;
            log_kf = cur.keyframeRequests - prev_log_health_.keyframeRequests;
            log_plc = cur_aud_plc - prev_log_aud_plc_;
            log_und = cur_aud_und - prev_log_aud_underruns_;

            prev_log_health_ = cur;
            prev_log_aud_plc_ = cur_aud_plc;
            prev_log_aud_underruns_ = cur_aud_und;

            const bool noteworthy = (log_vmiss > 0 || log_vdisc > 0 || log_amiss > 0 ||
                                     log_adisc > 0 || log_kf > 0 || log_plc > 0 ||
                                     log_und > 0 || cur_cap < ceiling_cap);
            if (noteworthy || ++quiet_health_intervals_ >= 6u) {
                quiet_health_intervals_ = 0;
                emit_health_log = true;
            }
        }
    }

    if (dec.cap_changed) {
        IHS_SessionSetLinkBandwidthCap(session_, dec.effective_cap_kbps);
    }
    if (dec.config_changed) {
        IHS_SessionUpdateStreamingConfig(session_, dec.width, dec.height,
                                         dec.desired_bitrate_kbps, dec.desired_quality);
        char loss_buf[24];
        std::snprintf(loss_buf, sizeof(loss_buf), "%.2f", static_cast<double>(dec.loss_pct));
        char ping_buf[24];
        std::snprintf(ping_buf, sizeof(ping_buf), "%.1f", static_cast<double>(cur.pingMs));
        logger_.info("StreamGovernor adapted: target=" + std::to_string(dec.width) + "x" +
                     std::to_string(dec.height) + " cap=" + std::to_string(dec.effective_cap_kbps) +
                     "kbps desiredBr=" + std::to_string(dec.desired_bitrate_kbps) +
                     " qual=" + std::to_string(dec.desired_quality) +
                     " loss=" + loss_buf + "% ping=" + ping_buf + "ms");
    }

    if (emit_health_log) {
        const uint32_t tot_vp = log_vpkts + log_vmiss;
        const double v_loss = tot_vp > 0 ? (100.0 * static_cast<double>(log_vmiss) / static_cast<double>(tot_vp)) : 0.0;
        char summary[256];
        std::snprintf(summary, sizeof(summary),
                      "StreamHealth: rx=%llukbps cap=%u/%ukbps res=%ux%u loss=%.2f%%(miss=%u,disc=%u) "
                      "kf=%u ping=%.1fms aud=%ums(miss=%u,plc=%llu,und=%llu,ppm=%d)",
                      static_cast<unsigned long long>(log_rx_kbps),
                      cur_cap, ceiling_cap, cur_w, cur_h, v_loss, log_vmiss, log_vdisc,
                      log_kf, static_cast<double>(cur.pingMs),
                      last_audio_queued_ms_.load(std::memory_order_relaxed),
                      log_amiss,
                      static_cast<unsigned long long>(log_plc),
                      static_cast<unsigned long long>(log_und),
                      static_cast<int>(last_audio_resample_ppm_.load(std::memory_order_relaxed)));
        logger_.info(summary);
    }
}

void SteamClient::on_session_connected(IHS_Session* session, void* context) {
    auto* self = static_cast<SteamClient*>(context);
    self->logger_.info("Steam Remote Play session connected!");
    if (self->net_test_mode_.load()) {
        self->telemetry_.modify([self](StreamStats& st) {
            st.status_text = self->i18n_.tr("net_title_running");
        });
        self->start_net_test_worker(self->session_host_ip_, self->session_stream_port_);
        return;
    }
    {
        std::lock_guard<std::mutex> lock(self->state_mutex_);
        self->session_connected_at_ = std::chrono::steady_clock::now();
    }
    IHS_SessionHIDNotifyDeviceChange(session);
    self->hid_resync_requested_.store(true);
    self->telemetry_.modify([self](StreamStats& st) {
        st.status_text = self->i18n_.tr("status_stream_wait");
    });
}

void SteamClient::on_session_disconnected(IHS_Session* /*session*/, void* context) {
    auto* self = static_cast<SteamClient*>(context);
    self->logger_.info("Steam Remote Play session disconnected");
    if (!self->net_test_mode_.load()) {
        self->session_lost_.store(true);
    }
    self->telemetry_.modify([self](StreamStats& st) {
        st.streaming = false;
        st.status_text = self->i18n_.tr("status_disconnected");
    });
}

DecodeQueuePolicy SteamClient::decode_queue_policy() const {
    return DecodeQueuePolicy::for_stream(requested_profile_.fps, target_video_fps_.load(),
                                         requested_low_latency_video_);
}

uint32_t SteamClient::decode_queue_capacity() const {
    return static_cast<uint32_t>(decode_queue_policy().capacity);
}

bool SteamClient::decode_packet_expired(uint64_t received_tick, uint64_t now_tick) const {
    return now_tick >= received_tick &&
           decode_queue_policy().expired(armTicksToNs(now_tick - received_tick));
}

void SteamClient::on_video_target_framerate(IHS_Session*, uint32_t numerator, uint32_t denominator,
                                           uint32_t reasons, void* context) {
    auto* self = static_cast<SteamClient*>(context);
    if (!numerator || !denominator || self->net_test_mode_.load()) return;
    const double fps = static_cast<double>(numerator) / denominator;
    if (fps < 1.0 || fps > 1000.0) return;
    self->target_video_fps_.store(static_cast<int>(std::lround(fps)));
    self->logger_.info("Host target video rate: " + std::to_string(numerator) + "/" +
                       std::to_string(denominator) + " FPS (limiter=" + std::to_string(reasons) + ")");
    self->telemetry_.modify([&](StreamStats& s) { s.target_fps = fps; });
}

void SteamClient::discard_decode_packets(IHS_Session* session, size_t count, IHS_VideoFrameResult reason) {
    total_frames_dropped_ += count;
    while (count-- > 0) {
        if (session) {
            IHS_SessionReportVideoFrameComplete(session, packet_queue_.front().timing.frame_id, reason);
        }
        packet_queue_.pop_front();
    }
}

void SteamClient::recover_decode_queue(IHS_Session* session, uint64_t now_tick, IHS_VideoFrameResult reason,
                                       size_t reserved_slots) {
    const auto policy = decode_queue_policy();
    const size_t keep_from = policy.recovery_start(packet_queue_, reserved_slots,
        [&](const QueuedVideoPacket& packet) {
            const auto received = packet.timing.received_tick;
            return now_tick >= received && policy.expired(armTicksToNs(now_tick - received));
        });
    discard_decode_packets(session, keep_from, reason);
    if (packet_queue_.empty() && !wait_for_keyframe_) need_keyframe_ = true;
    wait_for_keyframe_ = packet_queue_.empty();
}

int SteamClient::on_video_start(IHS_Session* /*session*/, const IHS_StreamVideoConfig* vcfg, void* context) {
    auto* self = static_cast<SteamClient*>(context);
    if (!vcfg) return -1;

    self->stop_decode_worker();
    if (self->net_test_mode_.load()) {
        self->start_net_test_worker(self->session_host_ip_, self->session_stream_port_);
        return 0;
    }

    if (vcfg->width == 0 || vcfg->width > 4096 || vcfg->height == 0 || vcfg->height > 4096) {
        self->logger_.error("Rejected out-of-range video dimensions: " +
                            std::to_string(vcfg->width) + "x" + std::to_string(vcfg->height));
        return -1;
    }

    WireCodec codec = WireCodec::Unknown;
    std::string codec_label = "UNKNOWN";
    if (vcfg->codec == IHS_StreamVideoCodecHEVC) {
        codec = WireCodec::HEVC;
        codec_label = "H.265 (HEVC)";
    } else if (vcfg->codec == IHS_StreamVideoCodecH264) {
        codec = WireCodec::H264;
        codec_label = "H.264 (AVC)";
    }

    self->logger_.info("Video stream starting: negotiated=" + codec_label +
                       " (" + std::to_string(vcfg->width) + "x" + std::to_string(vcfg->height) +
                       ", extradata=" + std::to_string(vcfg->codecDataLen) + " bytes)");

    const int init_w = std::max(static_cast<int>(vcfg->width), self->requested_profile_.width());
    const int init_h = std::max(static_cast<int>(vcfg->height), self->requested_profile_.height());
    if (!self->decoder_.init(codec, init_w, init_h,
                             vcfg->codecData, vcfg->codecDataLen)) {
        self->logger_.error("Failed to initialize VideoDecoder for " + codec_label);
        return -1;
    }

    {
        std::lock_guard<std::mutex> lock(self->state_mutex_);
        self->video_started_ = true;
        if (!self->net_test_mode_.load()) {
            const auto now_tp = std::chrono::steady_clock::now();
            const uint64_t now_ms = static_cast<uint64_t>(
                std::chrono::duration_cast<std::chrono::milliseconds>(now_tp.time_since_epoch()).count());
            const bool docked = AppConfig::is_docked_now();
            uint32_t auto_cap_kbps = self->client_cfg_.transport ? 8000u : (docked ? 35000u : 28000u);
            if (self->tested_bitrate_limit_kbps_ > 0 && self->tested_bridge_ == bool(self->client_cfg_.transport) &&
                self->session_host_ip_ == self->tested_host_ip_ &&
                docked == self->network_test_docked_) {
                auto_cap_kbps = self->tested_bitrate_limit_kbps_;
            }
            bool dyn_enabled = self->requested_profile_.dynamic_resolution;
            if (const auto* gp = self->config_.find_game_profile(self->active_game_id_)) {
                dyn_enabled = docked ? gp->docked.dynamic_resolution : gp->handheld.dynamic_resolution;
            }
            self->governor_.reset(static_cast<uint32_t>(self->requested_profile_.width()),
                                  static_cast<uint32_t>(self->requested_profile_.height()),
                                  self->requested_profile_.bitrate_kbps,
                                  auto_cap_kbps,
                                  static_cast<int32_t>(self->requested_profile_.host_quality),
                                  dyn_enabled,
                                  now_ms);
            if (self->session_) {
                IHS_SessionGetNetworkHealth(self->session_, &self->prev_net_health_);
                self->prev_log_health_ = self->prev_net_health_;
            } else {
                self->prev_net_health_ = {};
                self->prev_log_health_ = {};
            }
            self->prev_gov_drops_ = 0;
            self->prev_gov_aud_underruns_ = self->audio_underruns_.load(std::memory_order_relaxed);
            self->prev_log_aud_plc_ = self->audio_plc_frames_.load(std::memory_order_relaxed);
            self->prev_log_aud_underruns_ = self->prev_gov_aud_underruns_;
            self->quiet_health_intervals_ = 0;
            self->last_governor_tick_ = now_tp;
            self->next_governor_tick_ = now_tp + std::chrono::milliseconds(500);
            self->next_health_log_ = now_tp + std::chrono::seconds(5);
        }
    }
    self->rate_window_start_ = std::chrono::steady_clock::now();
    self->window_bytes_ = 0;
    self->window_frames_ = 0;
    self->total_frames_decoded_ = 0;
    self->total_frames_dropped_ = 0;
    self->total_frames_skipped_ = 0;

    self->telemetry_.modify([&](StreamStats& s) {
        s.streaming = true;
        s.negotiated_codec = codec_label;
        s.decoder_backend = self->decoder_.backend_name();
        s.width = static_cast<int>(vcfg->width);
        s.height = static_cast<int>(vcfg->height);
        s.requested_fps = self->requested_profile_.fps;
        s.target_fps = self->target_video_fps_.load();
        s.fps = 0.0;
        s.frames_decoded = s.frames_dropped = s.frames_skipped = 0;
        s.decode_queue_depth = 0;
        s.decode_queue_capacity = self->decode_queue_capacity();
        s.status_text = self->i18n_.tr("status_streaming_active") + " (" + codec_label + ")";
    });

    IHS_SessionStatsSetFullReporting(self->session_, true);
    self->start_decode_worker();
    return 0;
}

IHS_StreamVideoSubmitResult SteamClient::on_video_submit(IHS_Session* session, IHS_Buffer* data,
                                                         IHS_StreamVideoFrameFlag flags, void* context) {
    auto* self = static_cast<SteamClient*>(context);
    if (!data || data->size == 0) {
        return IHS_StreamVideoSubmitOK;
    }
    if (self->net_test_mode_.load()) {
        self->net_test_bucket_bytes_.fetch_add(data->size, std::memory_order_relaxed);
        self->net_test_total_bytes_.fetch_add(data->size, std::memory_order_relaxed);
        self->net_test_packets_.fetch_add(1, std::memory_order_relaxed);
        const uint64_t now_t = armGetSystemTick();
        const uint64_t prev_t = self->net_test_last_idr_tick_.load(std::memory_order_relaxed);
        if (prev_t == 0 || armTicksToNs(now_t - prev_t) >= 350000000ULL) {
            self->net_test_last_idr_tick_.store(now_t, std::memory_order_relaxed);
            return IHS_StreamVideoSubmitReportLost; // Force host NVENC to emit IDR bursts during benchmark
        }
        return IHS_StreamVideoSubmitOK;
    }

    const uint64_t received_tick = armGetSystemTick();
    const uint8_t* ptr = IHS_BufferPointer(data);
    const uint16_t fid = IHS_SessionLastVideoFrameId(session);
    {
        std::lock_guard<std::mutex> lock(self->decode_mutex_);
        if (!self->decode_running_) return IHS_StreamVideoSubmitOK;
        auto& queue = self->packet_queue_;
        const bool overloaded = queue.size() >= self->decode_queue_capacity() ||
            (!queue.empty() && self->decode_packet_expired(queue.front().timing.received_tick, received_tick));
        bool keyframe = (flags & IHS_StreamVideoFrameKeyFrame) != 0;
        if (!keyframe && (overloaded || self->wait_for_keyframe_)) {
            keyframe = NalInspector::inspect_annexb(ptr, data->size).is_keyframe;
        }
        if (overloaded) {
            if (keyframe) {
                self->discard_decode_packets(session, queue.size(), IHS_VideoFrameResultDroppedDecodeSlow);
            } else {
                self->recover_decode_queue(session, received_tick, IHS_VideoFrameResultDroppedDecodeSlow, 1);
            }
        }
        if (self->wait_for_keyframe_ && !keyframe) {
            ++self->total_frames_dropped_;
            const bool request = std::exchange(self->need_keyframe_, false);
            if (!request) IHS_SessionReportVideoFrameComplete(session, fid, IHS_VideoFrameResultDroppedReset);
            return request ? IHS_StreamVideoSubmitReportLost : IHS_StreamVideoSubmitOK;
        }

        auto packet = VideoDecoder::make_packet(ptr, data->size);
        if (!packet) {
            self->discard_decode_packets(session, queue.size(), IHS_VideoFrameResultDroppedReset);
            ++self->total_frames_dropped_;
            self->wait_for_keyframe_ = true;
            self->need_keyframe_ = false;
            return IHS_StreamVideoSubmitReportLost;
        }
        self->wait_for_keyframe_ = false;
        self->need_keyframe_ = false;
        queue.push_back({std::move(packet), {fid, received_tick, 0}, keyframe});
    }
    self->decode_cv_.notify_one();
    self->core1_busy_ticks_.fetch_add(armGetSystemTick() - received_tick, std::memory_order_relaxed);
    return IHS_StreamVideoSubmitOK;
}

void SteamClient::on_video_stop(IHS_Session* /*session*/, void* context) {
    auto* self = static_cast<SteamClient*>(context);
    self->logger_.info("Video stream stopped");
    self->stop_decode_worker();
    self->decoder_.shutdown();
}

int SteamClient::on_audio_start(IHS_Session* /*session*/, const IHS_StreamAudioConfig* acfg, void* context) {
    auto* self = static_cast<SteamClient*>(context);
    self->close_audio();
    if (self->net_test_mode_.load() || !acfg) {
        return 0;
    }
    const bool is_opus = (acfg->codec == IHS_StreamAudioCodecOpus);
    const bool is_raw = (acfg->codec == IHS_StreamAudioCodecRaw);
    if (!is_opus && !is_raw) {
        return 0;
    }

    const int freq = acfg->frequency > 0 ? static_cast<int>(acfg->frequency) : 48000;
    const int chans = acfg->channels > 0 ? static_cast<int>(acfg->channels) : 2;
    if (chans < 1 || chans > 2 || freq < 8000 || freq > 48000) {
        self->logger_.warn("Rejected unsupported audio format: " +
                           std::to_string(freq) + "Hz " + std::to_string(chans) + "ch");
        return 0;
    }
    if (is_opus && freq != 8000 && freq != 12000 && freq != 16000 && freq != 24000 && freq != 48000) {
        self->logger_.warn("Rejected unsupported Opus sample rate: " + std::to_string(freq));
        return 0;
    }

    std::lock_guard<std::mutex> lock(self->audio_mutex_);
    self->audio_freq_ = freq;
    self->audio_channels_ = chans;
    self->audio_is_raw_ = is_raw;

    if (is_opus) {
        int opus_err = OPUS_OK;
        self->opus_decoder_ = opus_decoder_create(self->audio_freq_, self->audio_channels_, &opus_err);
        if (opus_err != OPUS_OK || !self->opus_decoder_) {
            self->opus_decoder_ = nullptr;
            self->logger_.warn("Failed to create Opus audio decoder");
            return 0;
        }
    }

    SDL_AudioSpec want{};
    SDL_AudioSpec have{};
    want.freq = self->audio_freq_;
    want.format = AUDIO_S16LSB;
    want.channels = static_cast<Uint8>(self->audio_channels_);
    want.samples = 960;

    self->audio_dev_ = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
    if (self->audio_dev_ != 0) {
        const bool low_lat = self->low_latency_audio_.load(std::memory_order_relaxed);
        self->last_opus_samples_ = std::max(120, (self->audio_freq_ * 10) / 1000);
        self->audio_pacer_.reset(self->audio_freq_, self->audio_channels_, low_lat);
        self->last_audio_queued_ms_.store(0, std::memory_order_relaxed);
        self->last_audio_resample_ppm_.store(0, std::memory_order_relaxed);
        self->audio_plc_frames_.store(0, std::memory_order_relaxed);
        self->audio_underruns_.store(0, std::memory_order_relaxed);
        // Keep device paused until AudioPacer prefill reaches target cushion (38ms / 22ms low-lat).
        SDL_PauseAudioDevice(self->audio_dev_, 1);
        self->logger_.info(std::string("Audio started: ") + (is_raw ? "PCM " : "Opus ") +
                           std::to_string(self->audio_freq_) + "Hz " +
                           std::to_string(self->audio_channels_) + "ch");
    }
    return 0;
}

int SteamClient::on_audio_submit(IHS_Session* session, IHS_Buffer* data, void* context) {
    auto* self = static_cast<SteamClient*>(context);
    if (self->net_test_mode_.load() || !data || data->size == 0) {
        if (session) IHS_SessionAudioTakeMissingFrames(session);
        return 0;
    }

    const uint64_t c2_aud_t0 = armGetSystemTick();
    {
        std::lock_guard<std::mutex> lock(self->audio_mutex_);
        if (self->audio_dev_ == 0 || self->audio_channels_ < 1 || self->audio_channels_ > 2 ||
            self->audio_freq_ < 8000 || self->audio_freq_ > 48000) {
            if (session) IHS_SessionAudioTakeMissingFrames(session);
            return 0;
        }
        const bool low_lat = self->low_latency_audio_.load(std::memory_order_relaxed);
        self->audio_pacer_.set_low_latency(low_lat);
        const uint32_t cap_ms = low_lat ? 65u : 125u;
        const size_t frame_bytes = static_cast<size_t>(self->audio_channels_) * sizeof(int16_t);

        const uint64_t now_ms = static_cast<uint64_t>(std::max<uint64_t>(
            1ULL,
            static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count())));

        auto feed_pcm = [&](const int16_t* pcm, size_t frames) {
            const Uint32 queued_before = SDL_GetQueuedAudioSize(self->audio_dev_);
            const AudioPacerResult pr = self->audio_pacer_.process_frame(pcm, frames, queued_before, cap_ms, now_ms);
            if (pr.pcm_data && pr.pcm_frames > 0) {
                const auto bytes = static_cast<Uint32>(pr.pcm_frames * frame_bytes);
                const int16_t* samples = pr.pcm_data;
                if (self->stream_volume_ < 100) {
                    auto& buf = self->scaled_audio_;
                    buf.resize(bytes / sizeof(int16_t));
                    for (size_t i = 0; i < buf.size(); ++i)
                        buf[i] = static_cast<int16_t>(samples[i] * self->stream_volume_ / 100);
                    samples = buf.data();
                }
                SDL_QueueAudio(self->audio_dev_, samples, bytes);
            }
            if (pr.unpause_device) {
                SDL_PauseAudioDevice(self->audio_dev_, 0);
            }
            if (pr.had_underrun) {
                self->audio_underruns_.fetch_add(1, std::memory_order_relaxed);
            }
            self->last_audio_queued_ms_.store(pr.estimated_queued_ms, std::memory_order_relaxed);
            self->last_audio_resample_ppm_.store(pr.resample_ppm, std::memory_order_relaxed);
        };

        const uint32_t missing = session ? IHS_SessionAudioTakeMissingFrames(session) : 0u;
        if (self->audio_is_raw_) {
            const size_t in_frames = data->size / frame_bytes;
            if (in_frames > 0 && in_frames * frame_bytes <= 65536) {
                feed_pcm(reinterpret_cast<const int16_t*>(IHS_BufferPointer(data)), in_frames);
            }
        } else if (self->opus_decoder_) {
            const uint8_t* payload = IHS_BufferPointer(data);
            const opus_int32 payload_len = static_cast<opus_int32>(data->size);
            if (missing > 0 && self->audio_pacer_.started()) {
                int pkt_samples = opus_decoder_get_nb_samples(self->opus_decoder_, payload, payload_len);
                if (pkt_samples <= 0 || pkt_samples > 2880) {
                    pkt_samples = self->last_opus_samples_;
                }
                const uint32_t conceal = std::min<uint32_t>(missing, 3u);
                int16_t conceal_pcm[2880 * 2];
                for (uint32_t i = 0; i + 1 < conceal; ++i) {
                    const int plc_samples = opus_decode(self->opus_decoder_, nullptr, 0, conceal_pcm, pkt_samples, 0);
                    if (plc_samples > 0) {
                        feed_pcm(conceal_pcm, static_cast<size_t>(plc_samples));
                        self->audio_plc_frames_.fetch_add(1, std::memory_order_relaxed);
                    }
                }
                const int fec_samples = opus_decode(self->opus_decoder_, payload, payload_len, conceal_pcm, pkt_samples, 1);
                if (fec_samples > 0) {
                    feed_pcm(conceal_pcm, static_cast<size_t>(fec_samples));
                    self->audio_plc_frames_.fetch_add(1, std::memory_order_relaxed);
                }
            }
            int16_t pcm[2880 * 2];
            const int samples = opus_decode(
                self->opus_decoder_,
                payload,
                payload_len,
                pcm,
                2880,
                0
            );
            if (samples > 0) {
                self->last_opus_samples_ = samples;
                feed_pcm(pcm, static_cast<size_t>(samples));
            }
        }
    }
    self->core2_audio_ticks_.fetch_add(armGetSystemTick() - c2_aud_t0, std::memory_order_relaxed);
    return 0;
}

void SteamClient::on_audio_stop(IHS_Session* /*session*/, void* context) {
    auto* self = static_cast<SteamClient*>(context);
    self->close_audio();
}

void SteamClient::on_game_icon(IHS_Session*, uint64_t game_id, uint32_t side,
                               const uint8_t* data, size_t size, void* context) {
    auto* self = static_cast<SteamClient*>(context);
    if (!game_id || !data || self->net_test_mode_.load()) return;
    auto& icons = self->stream_icons_;
    for (const auto& icon : icons)
        if (icon.game == game_id && icon.side >= side) return;
    std::erase_if(icons, [game_id](const auto& icon) { return icon.game == game_id; });
    if (icons.size() >= 12) icons.pop_front();
    icons.push_back({self->current_host_.clientId, game_id, side, {data, data + size}});
}

void SteamClient::on_activity_changed(IHS_Session* /*session*/, uint64_t game_id, const char* game_name, void* context) {
    auto* self = static_cast<SteamClient*>(context);
    if (self->net_test_mode_.load()) return;
    self->hid_resync_requested_.store(true);
    if (!game_name || game_id == 0) return;
    const std::string title(game_name);
    if (title.empty() || title == "Steam Big Picture") return;

    self->logger_.info("Steam activity changed: gameId=" + std::to_string(game_id) + " title=\"" + title + "\"");
    self->queue_config_update([game_id, title, host_id = self->current_host_.clientId](AppConfig& config) {
        config.upsert_recent_game(game_id, title, host_id);
        return true;
    });

}

void SteamClient::on_net_test_packet(uint32_t bytes, uint16_t /*packet_id*/, uint32_t host_target_kbps, void* context) {
    auto* self = static_cast<SteamClient*>(context);
    self->net_test_bucket_bytes_.fetch_add(bytes + 28u, std::memory_order_relaxed);
    self->net_test_total_bytes_.fetch_add(bytes + 28u, std::memory_order_relaxed);
    self->net_test_packets_.fetch_add(1, std::memory_order_relaxed);
    if (host_target_kbps > 0) {
        self->net_test_host_target_kbps_.store(host_target_kbps, std::memory_order_relaxed);
    }
}

void SteamClient::start_net_test_worker(const std::string& host_ip, uint16_t session_port) {
    stop_net_test_worker();
    net_test_running_.store(true);
    net_test_thread_ = std::thread(&SteamClient::net_test_worker_loop, this, host_ip, session_port);
}

void SteamClient::stop_net_test_worker() {
    net_test_running_.store(false);
    if (net_test_thread_.joinable()) {
        net_test_thread_.join();
    }
}

void SteamClient::net_test_worker_loop(std::string host_ip, uint16_t session_port) {
#ifdef __SWITCH__
    svcSetThreadCoreMask(CUR_THREAD_HANDLE, 1, 0x7);
#endif
    const bool started_docked = AppConfig::is_docked_now();
    auto compute_crc32c = [](const uint8_t* buf, size_t len) -> uint32_t {
        uint32_t crc = 0xFFFFFFFFu;
        for (size_t i = 0; i < len; ++i) {
            crc ^= buf[i];
            for (int b = 0; b < 8; ++b) {
                crc = (crc >> 1) ^ (0x82F63B78u & (0u - (crc & 1u)));
            }
        }
        return ~crc;
    };

    auto measure_udp_rtt_ms = [&compute_crc32c](const std::string& ip, uint16_t port, uint8_t seq) -> double {
        if (ip.empty() || port == 0) return -1.0;
        int fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (fd < 0) return -1.0;
        if (fd >= FD_SETSIZE) {
            close(fd);
            return -1.0;
        }
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(port);
        if (inet_pton(AF_INET, ip.c_str(), &addr.sin_addr) != 1) {
            close(fd);
            return -1.0;
        }
        // Unconnected (type=0, has_crc=1) on Discovery channel (ch=0) with CDiscoveryPingRequest
        uint8_t pkt[26]{};
        pkt[0] = 0x80; // CRC present, type 0 (Unconnected)
        pkt[13] = 1;   // k_EStreamDiscoveryPingRequest
        pkt[14] = 4;   // protobuf size = 4 bytes LE
        pkt[18] = 0x08;
        pkt[19] = static_cast<uint8_t>(seq & 0x7Fu);
        pkt[20] = 0x10;
        pkt[21] = 0x40; // packet_size_requested = 64
        const uint32_t crc = compute_crc32c(pkt, 22);
        pkt[22] = static_cast<uint8_t>(crc & 0xFFu);
        pkt[23] = static_cast<uint8_t>((crc >> 8) & 0xFFu);
        pkt[24] = static_cast<uint8_t>((crc >> 16) & 0xFFu);
        pkt[25] = static_cast<uint8_t>((crc >> 24) & 0xFFu);

        const auto t0 = std::chrono::steady_clock::now();
        if (sendto(fd, pkt, sizeof(pkt), 0, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
            close(fd);
            return -1.0;
        }
        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(fd, &rfds);
        timeval tv{0, 140000}; // 140ms timeout
        uint8_t rx[256]{};
        ssize_t n = -1;
        if (select(fd + 1, &rfds, nullptr, nullptr, &tv) > 0) {
            n = recvfrom(fd, rx, sizeof(rx), 0, nullptr, nullptr);
        }
        const auto t1 = std::chrono::steady_clock::now();
        close(fd);
        if (n < 18 || (rx[0] & 0x7Fu) != 0 || rx[4] != 0 || rx[13] != 2) {
            return -1.0;
        }
        return std::chrono::duration<double, std::milli>(t1 - t0).count();
    };

    auto measure_tcp_rtt_ms = [](const std::string& ip) -> double {
        if (ip.empty()) return -1.0;
        int fd = socket(AF_INET, SOCK_STREAM, 0);
        if (fd < 0) return -1.0;
        const int flags = fcntl(fd, F_GETFL, 0);
        if (flags < 0 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0 || fd >= FD_SETSIZE) {
            close(fd);
            return -1.0;
        }

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(27036);
        if (inet_pton(AF_INET, ip.c_str(), &addr.sin_addr) != 1) {
            close(fd);
            return -1.0;
        }

        const auto t0 = std::chrono::steady_clock::now();
        int rc = connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
        if (rc < 0 && errno == EINPROGRESS) {
            fd_set wfds;
            FD_ZERO(&wfds);
            FD_SET(fd, &wfds);
            timeval tv{0, 200000}; // 200ms timeout
            int error = 0;
            socklen_t error_len = sizeof(error);
            rc = select(fd + 1, nullptr, &wfds, nullptr, &tv) > 0 &&
                 getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &error_len) == 0 && error == 0 ? 0 : -1;
        }
        const auto t1 = std::chrono::steady_clock::now();
        close(fd);
        if (rc < 0) return -1.0;
        return std::chrono::duration<double, std::milli>(t1 - t0).count();
    };

    double ping_min = 9999.0;
    double ping_max = 0.0;
    double ping_sum = 0.0;
    int ping_count = 0;
    double prev_ping = -1.0;
    double jitter = 0.0;
    uint64_t ping_misses = 0;
    std::vector<double> bucket_history;
    bucket_history.reserve(NetTestStats::kBucketCount);
    std::vector<double> steady_samples;
    steady_samples.reserve(NetTestStats::kBucketCount);

    const auto test_start = std::chrono::steady_clock::now();
    auto bucket_start = test_start;

    int overload_streak = 0;
    double best_clean_mbps = 0.0;
    bool udp_ping_supported = (session_port != 0);
    bool udp_ping_verified = false;
    uint8_t ping_seq = 1;
    for (int tick_100ms = 1; tick_100ms <= 200 && net_test_running_.load(); ++tick_100ms) {
        const auto step_t0 = std::chrono::steady_clock::now();
        if (tick_100ms % 3 == 1 && overload_streak == 0) {
            double rtt = -1.0;
            if (client_cfg_.transport) {
                // No separate UDP/TCP probes to the saved private address on a foreign network.
                const double ping = telemetry_.snapshot().ping_ms;
                if (ping > 0) rtt = ping;
            } else if (udp_ping_supported) {
                rtt = measure_udp_rtt_ms(host_ip, session_port, ping_seq++);
                if (rtt >= 0.0) {
                    udp_ping_verified = true;
                } else if (!udp_ping_verified) {
                    const double tcp_rtt = measure_tcp_rtt_ms(host_ip);
                    if (tcp_rtt >= 0.0) {
                        udp_ping_supported = false;
                        rtt = tcp_rtt;
                    }
                }
            } else {
                rtt = measure_tcp_rtt_ms(host_ip);
            }
            if (rtt >= 0.0) {
                ping_min = std::min(ping_min, rtt);
                ping_max = std::max(ping_max, rtt);
                ping_sum += rtt;
                ++ping_count;
                if (prev_ping > 0.0) {
                    const double diff = std::abs(rtt - prev_ping);
                    if (diff < 25.0 || ping_count <= 3) {
                        jitter = (ping_count <= 2) ? diff : (jitter + (diff - jitter) / 8.0);
                    }
                }
                prev_ping = rtt;
            } else if (!host_ip.empty()) {
                ++ping_misses;
            }
        }

        const auto spent = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - step_t0);
        if (spent.count() < 100) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100 - spent.count()));
        }

        const auto now = std::chrono::steady_clock::now();
        const double total_elapsed = std::chrono::duration<double>(now - test_start).count();

        if (tick_100ms % 10 == 0) {
            const int b_idx = (tick_100ms / 10) - 1;
            const double b_sec = std::max(0.1, std::chrono::duration<double>(now - bucket_start).count());
            bucket_start = now;
            const uint64_t b_bytes = net_test_bucket_bytes_.exchange(0, std::memory_order_relaxed);
            const double b_mbps = (static_cast<double>(b_bytes) * 8.0) / (b_sec * 1000000.0);
            const uint32_t host_kbps = net_test_host_target_kbps_.load(std::memory_order_relaxed);
            bucket_history.push_back(b_mbps);
            if ((b_idx + 1) % 5 == 0) {
                logger_.info("NetTest t=" + std::to_string(b_idx + 1) + "s: rx=" +
                             std::to_string(b_mbps).substr(0, 5) + " Mbps, hostTarget=" +
                             std::to_string(host_kbps) + " kbps, pkts=" +
                             std::to_string(net_test_packets_.load(std::memory_order_relaxed)));
            }

            std::vector<double> valid;
            for (double v : bucket_history) {
                if (v > 0.3) valid.push_back(v);
            }
            double sum_bw = 0.0, peak_bw = 0.0;
            for (double v : valid) {
                sum_bw += v;
                peak_bw = std::max(peak_bw, v);
            }
            const double avg_bw = valid.empty() ? 0.0 : (sum_bw / static_cast<double>(valid.size()));

            if (best_clean_mbps > 5.0 && b_mbps < 1.0) {
                logger_.info("NetTest host stream ended cleanly (best clean=" +
                             std::to_string(best_clean_mbps).substr(0, 5) + " Mbps)");
                break;
            }
            const double host_mbps = static_cast<double>(host_kbps) / 1000.0;
            const bool overloaded = (host_mbps >= 20.0 && b_mbps < host_mbps * 0.72);
            if (b_idx >= 2 && b_mbps > 0.3) steady_samples.push_back(b_mbps);
            if (!overloaded && b_mbps > 0.5) {
                best_clean_mbps = std::max(best_clean_mbps, b_mbps);
                overload_streak = 0;
            } else if (overloaded) {
                ++overload_streak;
            }
            double sustained_bw = peak_bw * 0.80;
            if (!steady_samples.empty()) {
                // Steam ramps the offered load from 3 Mbps. Low early targets
                // measure the sender, not available bandwidth. Include drops
                // under load, tolerating one partial bucket at the end.
                const size_t count = std::min<size_t>(steady_samples.size(), 6);
                std::vector<double> ordered(steady_samples.end() - count, steady_samples.end());
                const size_t index = count / 5;
                std::nth_element(ordered.begin(), ordered.begin() + index, ordered.end());
                sustained_bw = ordered[index] * 0.88;
            }
            if (jitter > 6.0 && overload_streak == 0) {
                sustained_bw *= std::max(0.80, 1.0 - (jitter - 6.0) * 0.012);
            }

            const uint64_t tot_bytes = net_test_total_bytes_.load(std::memory_order_relaxed);
            const uint64_t tot_pkts = net_test_packets_.load(std::memory_order_relaxed);
            const double tcp_probe_failure_pct = (ping_count + ping_misses > 0)
                ? (static_cast<double>(ping_misses) * 100.0 / static_cast<double>(ping_count + ping_misses))
                : 0.0;

            telemetry_.modify_net_test([&](NetTestStats& nt) {
                nt.elapsed_sec = std::min(20.0, total_elapsed);
                nt.host_target_kbps = host_kbps;
                nt.current_mbps = b_mbps;
                nt.avg_mbps = avg_bw;
                nt.peak_mbps = peak_bw;
                nt.sustained_mbps = sustained_bw;
                if (b_idx >= 0 && b_idx < NetTestStats::kBucketCount) {
                    nt.buckets_mbps[b_idx] = b_mbps;
                    nt.buckets_filled = b_idx + 1;
                }
                if (ping_count > 0) {
                    nt.ping_cur_ms = prev_ping;
                    nt.ping_min_ms = ping_min;
                    nt.ping_avg_ms = ping_sum / static_cast<double>(ping_count);
                    nt.ping_max_ms = ping_max;
                    nt.jitter_ms = jitter;
                }
                nt.total_mb = static_cast<double>(tot_bytes) / (1024.0 * 1024.0);
                nt.packets_received = tot_pkts;
                nt.tcp_probe_failures = ping_misses;
                nt.tcp_probe_failure_pct = tcp_probe_failure_pct;
            });
            if (overload_streak >= 2 && b_idx >= 8) {
                logger_.info("NetTest reached Wi-Fi ceiling (best clean=" + std::to_string(best_clean_mbps).substr(0, 5) + " Mbps), finishing early");
                break;
            }
        }
    }

    if (net_test_running_.load()) {
        telemetry_.modify_net_test([this, test_start](NetTestStats& nt) {
            nt.active = false;
            nt.finished = true;
            nt.elapsed_sec = std::min(nt.duration_sec, std::chrono::duration<double>(
                std::chrono::steady_clock::now() - test_start).count());

            const double s_mbps = nt.sustained_mbps;
            const int safe_kbps = std::clamp(static_cast<int>((s_mbps * 0.82) + 0.5) * 1000, 4000, 45000);

            if (s_mbps >= 34.0 && nt.jitter_ms < 16.0) {
                nt.rec_handheld_preset = ProfilePreset::VeryHigh;
                nt.rec_handheld_res = StreamResolution::Res1080p;
                nt.rec_handheld_fps = 60;
                nt.rec_handheld_bitrate_kbps = std::min(30000, safe_kbps);

                nt.rec_docked_preset = ProfilePreset::VeryHigh;
                nt.rec_docked_res = StreamResolution::Res1080p;
                nt.rec_docked_fps = 60;
                nt.rec_docked_bitrate_kbps = std::min(AppConfig::kRecommendedMaxBitrateKbps, safe_kbps);
            } else if (s_mbps >= 34.0 || (s_mbps >= 22.0 && nt.jitter_ms < 20.0)) {
                nt.rec_handheld_preset = ProfilePreset::High;
                nt.rec_handheld_res = StreamResolution::Res900p;
                nt.rec_handheld_fps = 60;
                nt.rec_handheld_bitrate_kbps = std::min(22000, safe_kbps);

                nt.rec_docked_preset = ProfilePreset::High;
                nt.rec_docked_res = StreamResolution::Res1080p;
                nt.rec_docked_fps = 60;
                nt.rec_docked_bitrate_kbps = std::min(30000, safe_kbps);
            } else if (s_mbps >= 12.0) {
                nt.rec_handheld_preset = ProfilePreset::Medium;
                nt.rec_handheld_res = StreamResolution::Res720p;
                nt.rec_handheld_fps = 60;
                nt.rec_handheld_bitrate_kbps = std::min(15000, safe_kbps);

                nt.rec_docked_preset = ProfilePreset::Medium;
                nt.rec_docked_res = StreamResolution::Res1080p;
                nt.rec_docked_fps = 60;
                nt.rec_docked_bitrate_kbps = std::min(20000, safe_kbps);
            } else {
                nt.rec_handheld_preset = ProfilePreset::Low;
                nt.rec_handheld_res = StreamResolution::Res720p;
                nt.rec_handheld_fps = 30;
                nt.rec_handheld_bitrate_kbps = std::max(5000, safe_kbps);

                nt.rec_docked_preset = ProfilePreset::Low;
                nt.rec_docked_res = StreamResolution::Res1080p;
                nt.rec_docked_fps = 30;
                nt.rec_docked_bitrate_kbps = std::max(8000, safe_kbps);
            }

            logger_.info("Network Benchmark completed: sustained=" + std::to_string(nt.sustained_mbps) +
                         " Mbps, peak=" + std::to_string(nt.peak_mbps) +
                         " Mbps, ping_avg=" + std::to_string(nt.ping_avg_ms) +
                         " ms, jitter=" + std::to_string(nt.jitter_ms) + " ms");
        });
        const auto result = telemetry_.net_test_snapshot();
        if (steady_samples.size() >= 5 && result.sustained_mbps >= 4.0 && !host_ip.empty() &&
            AppConfig::is_docked_now() == started_docked) {
            std::lock_guard<std::mutex> lock(state_mutex_);
            tested_bridge_ = client_cfg_.transport != nullptr;
            tested_host_ip_ = host_ip;
            network_test_completed_ = std::chrono::steady_clock::now();
            tested_bitrate_limit_kbps_ = std::min(45000u, static_cast<uint32_t>(result.sustained_mbps * 820.0));
            logger_.info("NetTest Auto limit: " + std::to_string(tested_bitrate_limit_kbps_) + " kbps");
            network_test_docked_ = started_docked;
        }
        net_test_stop_requested_.store(true);
    }
}

void SteamClient::on_ihs_log(IHS_LogLevel level, const char* tag, const char* message) {
    if (!g_ihs_logger || !message) return;
    if (level > IHS_LogLevelInfo) return;
    const std::string full = std::string("[IHS/") + (tag ? tag : "?") + "] " + message;
    switch (level) {
        case IHS_LogLevelFatal:
        case IHS_LogLevelError:
            g_ihs_logger->error(full);
            break;
        case IHS_LogLevelWarn:
            g_ihs_logger->warn(full);
            break;
        case IHS_LogLevelInfo:
            g_ihs_logger->info(full);
            break;
        default:
            break;
    }
}

} // namespace switchlink
