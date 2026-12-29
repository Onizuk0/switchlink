#pragma once

#include "core/config.hpp"
#include "bridge/connector.hpp"
#include "core/game_icon.hpp"
#include "core/i18n.hpp"
#include "core/logger.hpp"
#include "core/telemetry.hpp"
#include "stream/audio_pacer.hpp"
#include "stream/stream_governor.hpp"
#include "video/video_decoder.hpp"
#include "video/decode_queue_policy.hpp"

#include <SDL2/SDL.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

extern "C" {
#include <ihslib/client.h>
#include <ihslib/session.h>
#include <ihslib/hid/sdl.h>
}

struct OpusDecoder;

namespace switchlink {

class SteamClient {
public:
    SteamClient(AppConfig& config, Logger& logger, TelemetryStore& telemetry, const I18n& i18n);
    ~SteamClient();

    SteamClient(const SteamClient&) = delete;
    SteamClient& operator=(const SteamClient&) = delete;

    bool start_connect(uint64_t game_id = 0, bool bridge_lan_test = false);
    bool wake_host(const SavedHost& host);
    bool forget_host(const SavedHost& host);
    bool start_discovery_only(bool show_forgotten = false);
    bool ping_manual_ip(const std::string& ip);
    bool start_network_test();
    bool configure_bridge(const SavedHost& host, std::string_view code);
    const char* take_bridge_notice() { return std::exchange(bridge_notice_, nullptr); }
    void stop();

    void tick();
    using ControllerGetter = std::function<SDL_GameController*()>;
    void set_controller_getter(ControllerGetter getter) { get_controller_ = std::move(getter); }
    void handle_sdl_event(const SDL_Event& ev);
    void poll_fast_input();
    void send_guide_pulse();
    void send_quit_game();
    void on_focus_lost();
    void on_focus_gained() { hid_resync_requested_.store(true); }
    void send_touch_event(int kind, uint64_t finger_id, float x, float y);
    bool wait_for_video_frame(int max_wait_ms);
    bool consume_video_frame(DecodedFrameNV12& out_frame);
    void report_frame_upload(uint16_t frame_id, bool complete);
    void report_frame_result(uint16_t frame_id, bool submitted);
    bool take_host_disconnected() { return host_disconnected_.exchange(false); }
    bool take_reconnect_started() { return reconnect_started_.exchange(false); }
    bool take_desktop_capture_failed() { return desktop_capture_failed_.exchange(false); }
    bool take_stream_pin_prompt(bool& out_rejected, std::string& out_host_name);
    void submit_stream_pin(const std::string& pin);

private:
    bool init_ihs_client(uint64_t game_id = 0, bool bridge_lan_test = false);
    bool create_client();
    void close_client();
    void arm_bridge();
    bool begin_bridge();
    void tick_bridge();
    void fail_bridge(const char* reason);
    bool start_connect_attempt(uint64_t game_id, bool bridge_lan_test = false);
    void stop_transport();
    void destroy_session();
    void tick_reconnect();
    void tick_stream_governor();
    bool load_or_create_identity();
    bool save_identity(IHS_Client* client);
    std::string generate_pin() const;
    void request_pairing(IHS_Client* client, const IHS_HostInfo& host);
    void request_streaming(const IHS_HostInfo& host);
    void ping_saved_hosts();

    void start_decode_worker();
    void stop_decode_worker();
    void decode_worker_loop();
    void start_net_test_worker(const std::string& host_ip, uint16_t session_port);
    void stop_net_test_worker();
    void net_test_worker_loop(std::string host_ip, uint16_t session_port);
    void close_audio();
    DecodeQueuePolicy decode_queue_policy() const;
    uint32_t decode_queue_capacity() const;
    bool decode_packet_expired(uint64_t received_tick, uint64_t now_tick) const;
    void discard_decode_packets(IHS_Session* session, size_t count, IHS_VideoFrameResult reason);
    void recover_decode_queue(IHS_Session* session, uint64_t now_tick, IHS_VideoFrameResult reason,
                              size_t reserved_slots = 0);
    void apply_config_updates();
    void queue_config_update(std::function<bool(AppConfig&)> update);

    // IHS_Client callbacks
    static void on_discovered(IHS_Client* client, const IHS_HostInfo* host, void* context);
    static void on_auth_retry(IHS_Client* client, const IHS_HostInfo* host, const char* pin, void* context);
    static void on_auth_success(IHS_Client* client, const IHS_HostInfo* host, uint64_t steam_id, void* context);
    static void on_auth_failed(IHS_Client* client, const IHS_HostInfo* host, IHS_AuthorizationResult result, void* context);
    static void on_stream_progress(IHS_Client* client, const IHS_HostInfo* host, void* context);
    static void on_stream_success(IHS_Client* client, const IHS_HostInfo* host, const IHS_SocketAddress* address,
                                  const uint8_t* session_key, size_t session_key_len, void* context);
    static void on_stream_failed(IHS_Client* client, const IHS_HostInfo* host, IHS_StreamingResult result, void* context);

    // IHS_Session callbacks
    static void on_session_configuring(IHS_Session* session, IHS_SessionConfig* config, void* context);
    static void on_session_connected(IHS_Session* session, void* context);
    static void on_session_disconnected(IHS_Session* session, void* context);
    static void on_game_icon(IHS_Session*, uint64_t game_id, uint32_t side,
                             const uint8_t* data, size_t size, void* context);
    std::deque<game_icon::StreamIcon> stream_icons_;
    static void on_activity_changed(IHS_Session* session, uint64_t game_id, const char* game_name, void* context);
    static void on_net_test_packet(uint32_t bytes, uint16_t packet_id, uint32_t host_target_kbps, void* context);

    // IHS_Video callbacks
    static int on_video_start(IHS_Session* session, const IHS_StreamVideoConfig* config, void* context);
    static IHS_StreamVideoSubmitResult on_video_submit(IHS_Session* session, IHS_Buffer* data,
                                                       IHS_StreamVideoFrameFlag flags, void* context);
    static void on_video_stop(IHS_Session* session, void* context);
    static void on_video_target_framerate(IHS_Session* session, uint32_t numerator, uint32_t denominator,
                                          uint32_t reasons, void* context);

    // IHS_Audio callbacks
    static int on_audio_start(IHS_Session* session, const IHS_StreamAudioConfig* config, void* context);
    static int on_audio_submit(IHS_Session* session, IHS_Buffer* data, void* context);
    static void on_audio_stop(IHS_Session* session, void* context);

    static void on_ihs_log(IHS_LogLevel level, const char* tag, const char* message);

    SDL_JoystickID active_controller_instance_id() const;
    static size_t hid_list_count(void* context);
    static int hid_list_index(SDL_JoystickID instance_id, void* context);
    static SDL_JoystickID hid_list_instance_id(int index, void* context);
    static SDL_GameController* hid_list_controller(int index, void* context);

    AppConfig& config_;
    Logger& logger_;
    TelemetryStore& telemetry_;
    const I18n& i18n_;
    VideoDecoder decoder_;

    bridge::Connector connector_;
    std::unique_ptr<bridge::Tunnel> tunnel_;
    std::chrono::steady_clock::time_point fallback_at_{}, bridge_deadline_{};
    const char* bridge_notice_ = nullptr;
    uint32_t local_ip_ = 0, local_mask_ = 0;
    bool tested_bridge_ = false;
    bool bridge_lan_test_ = false;

    uint64_t device_id_ = 0;
    uint8_t secret_key_[32]{};
    uint8_t legacy_key_[32]{};
    IHS_ClientConfig client_cfg_{};

    IHS_Client* client_ = nullptr;
    IHS_Session* session_ = nullptr;
    IHS_HIDProvider* hid_provider_ = nullptr;
    ControllerGetter get_controller_;

    std::mutex audio_mutex_;
    OpusDecoder* opus_decoder_ = nullptr;
    SDL_AudioDeviceID audio_dev_ = 0;
    int audio_channels_ = 2;
    int audio_freq_ = 48000;
    bool audio_is_raw_ = false;
    int last_opus_samples_ = 480;
    AudioPacer audio_pacer_;
    int stream_volume_ = 100;
    std::vector<int16_t> scaled_audio_;
    std::atomic<uint32_t> last_audio_queued_ms_{0};
    std::atomic<int32_t> last_audio_resample_ppm_{0};
    std::atomic<uint64_t> audio_plc_frames_{0};
    std::atomic<uint64_t> audio_underruns_{0};

    std::mutex state_mutex_;
    std::vector<std::function<bool(AppConfig&)>> config_updates_;
    StreamProfile requested_profile_;
    CodecPreference requested_codec_{};
    StreamLaunchMode requested_launch_mode_{};
    std::string requested_host_ip_;
    uint64_t requested_host_id_ = 0;
    uint16_t requested_host_port_ = 0;
    bool requested_host_was_paired_ = false;
    std::set<uint64_t> forgotten_host_ids_;
    std::set<std::string> unicast_probed_ips_;
    bool show_forgotten_hosts_ = false;
    std::string session_host_ip_;
    uint16_t session_stream_port_ = 0;
    bool requested_fec_ = false;
    bool requested_low_latency_video_ = false;
    std::atomic<int> target_video_fps_{0};
    std::atomic<bool> low_latency_audio_{false};
    bool host_locked_ = false;
    bool connect_on_discover_ = false;
    IHS_HostInfo current_host_{};
    std::string stream_pin_;
    bool stream_pin_rejected_ = false;
    bool has_pin_target_host_ = false;
    IHS_HostInfo pin_target_host_{};
    std::atomic<bool> stream_pin_needed_{false};

    bool has_pending_session_ = false;
    IHS_SessionInfo pending_session_info_{};

    std::mutex decode_mutex_;
    std::condition_variable decode_cv_;
    struct QueuedVideoPacket {
        VideoPacket packet;
        VideoFrameTiming timing;
        bool keyframe = false;
    };
    std::deque<QueuedVideoPacket> packet_queue_;
    std::thread decode_thread_;
    bool decode_running_ = false;
    bool need_keyframe_ = false;
    bool wait_for_keyframe_ = false;

    std::mutex frame_mutex_;
    std::condition_variable frame_cv_;
    DecodedFrameNV12 latest_frame_;
    bool has_new_frame_ = false;
    bool hid_input_dirty_ = false;
    std::chrono::steady_clock::time_point last_hid_flush_{};
    std::atomic<bool> hid_resync_requested_{false};
    unsigned hid_resync_attempts_ = 0;
    std::chrono::steady_clock::time_point next_hid_resync_{};
    bool touch_mouse_down_ = false;
    uint64_t touch_primary_finger_ = 0;
    float touch_last_sent_x_ = 0.0f;
    float touch_last_sent_y_ = 0.0f;
    bool touch_pending_motion_ = false;
    float touch_pending_x_ = 0.0f;
    float touch_pending_y_ = 0.0f;
    std::chrono::steady_clock::time_point touch_last_send_time_{};
    std::unordered_map<uint64_t, std::pair<float, float>> active_touches_;
    bool video_started_ = false;
    std::chrono::steady_clock::time_point session_connected_at_{};
    int guide_pulse_phase_ = 0; // 0: idle, 1: wait 25ms after reset -> press Guide, 2: wait 80ms -> release
    std::chrono::steady_clock::time_point guide_pulse_due_{};

    std::chrono::steady_clock::time_point rate_window_start_{};
    size_t window_bytes_ = 0;
    uint32_t window_frames_ = 0;
    uint64_t total_frames_decoded_ = 0;
    std::atomic<uint64_t> total_frames_dropped_{0};
    std::atomic<uint64_t> total_frames_skipped_{0};
    std::atomic<uint64_t> core1_busy_ticks_{0};
    std::atomic<uint64_t> core2_audio_ticks_{0};
    uint64_t last_core2_net_ticks_ = 0;

    uint64_t pending_game_id_ = 0;
    uint64_t active_game_id_ = 0;
    StreamGovernor governor_;
    IHS_SessionNetworkHealth prev_net_health_{};
    uint64_t prev_gov_drops_ = 0;
    uint64_t prev_gov_aud_underruns_ = 0;
    std::chrono::steady_clock::time_point next_governor_tick_{};
    std::chrono::steady_clock::time_point last_governor_tick_{};
    std::chrono::steady_clock::time_point next_health_log_{};
    IHS_SessionNetworkHealth prev_log_health_{};
    uint64_t prev_log_aud_plc_ = 0;
    uint64_t prev_log_aud_underruns_ = 0;
    uint32_t quiet_health_intervals_ = 0;
    std::atomic<bool> net_test_mode_{false};
    std::atomic<bool> host_disconnected_{false};
    std::atomic<bool> session_lost_{false};
    std::atomic<bool> session_had_video_{false};
    std::atomic<bool> reconnect_started_{false};
    unsigned reconnect_attempts_ = 0;
    bool waiting_for_network_ = false;
    std::array<bool, 2> logged_deadzone_{};
    std::chrono::steady_clock::time_point network_wait_deadline_{};
    std::chrono::steady_clock::time_point next_link_check_{};
    std::chrono::steady_clock::time_point reconnect_deadline_{};
    std::atomic<bool> desktop_capture_failed_{false};
    std::atomic<bool> net_test_running_{false};
    std::atomic<bool> net_test_stop_requested_{false};
    std::atomic<uint64_t> net_test_bucket_bytes_{0};
    std::atomic<uint64_t> net_test_total_bytes_{0};
    std::atomic<uint64_t> net_test_packets_{0};
    std::atomic<uint64_t> net_test_last_idr_tick_{0};
    std::atomic<uint32_t> net_test_host_target_kbps_{0};
    std::thread net_test_thread_;
    // Guarded by state_mutex_. Benchmarks are scoped to the tested host and mode.
    std::string tested_host_ip_;
    std::chrono::steady_clock::time_point network_test_completed_{};
    uint32_t tested_bitrate_limit_kbps_ = 0;
    bool network_test_docked_ = false;
};

} // namespace switchlink
