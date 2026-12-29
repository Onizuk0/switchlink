#include <chrono>

#ifdef __SWITCH__
#include <sys/socket.h>
#include <unistd.h>
#endif
#include "core/config.hpp"
#include "core/i18n.hpp"
#include "core/logger.hpp"
#include "core/platform.hpp"
#include "core/shortcut_installer.hpp"
#include "core/telemetry.hpp"
#include "stream/steam_client.hpp"
#include "ui/app_ui.hpp"
#include "video/video_decoder.hpp"

using namespace switchlink;

int main(int argc, char* argv[]) {
    ShortcutInstaller::init_source_path(argc, argv);
    if (!Platform::init()) {
        return 1;
    }

    Logger logger;
    logger.init(Platform::log_path());
    logger.info("=== SwitchLink started on " + std::string(Platform::name()) + " ===");
#ifdef __SWITCH__
    {
        int probe_fd = socket(AF_INET, SOCK_DGRAM, 0);
        if (probe_fd >= 0) {
            int rcvbuf = 0;
            socklen_t len = sizeof(rcvbuf);
            if (getsockopt(probe_fd, SOL_SOCKET, SO_RCVBUF, &rcvbuf, &len) == 0) {
                logger.info("Switch UDP SO_RCVBUF = " + std::to_string(rcvbuf) + " bytes");
            }
            close(probe_fd);
        }
    }
#endif

    AppConfig config;
    if (config.load(Platform::config_path())) {
        logger.info("Loaded config from " + Platform::config_path());
    } else {
        config.first_run = true;
        config.save(Platform::config_path());
        logger.info("Created default config at " + Platform::config_path());
    }

    I18n i18n;
    if (i18n.load_or_create(Platform::lang_path())) {
        logger.info("Loaded/synced language dictionary at " + Platform::lang_path());
    }
    i18n.set_language(config.language_index);

    TelemetryStore telemetry;
    const std::string dec_backend = "Tegra NVDEC + deko3d";

    telemetry.modify([&](StreamStats& s) {
        s.requested_codec = config.codec;
        s.decoder_backend = dec_backend;
        s.status_text = i18n.tr("status_ready") + " (" + dec_backend + ")";
    });

    SteamClient steam_client(config, logger, telemetry, i18n);
    AppUI ui(config, logger, telemetry, i18n);

    ui.set_connect_callback([&](uint64_t game_id, bool bridge_lan_test) {
        steam_client.start_connect(game_id, bridge_lan_test);
    });
    ui.set_scan_hosts_callback([&]() {
        steam_client.start_discovery_only(true);
    });
    ui.set_resume_discovery_callback([&]() {
        steam_client.start_discovery_only(false);
    });
    ui.set_stream_pin_requester([&](bool& rejected, std::string& host_name) {
        return steam_client.take_stream_pin_prompt(rejected, host_name);
    });
    ui.set_stream_pin_submitter([&](const std::string& pin) {
        steam_client.submit_stream_pin(pin);
    });
    ui.set_bridge_callbacks([&](const SavedHost& host, std::string_view code) {
        return steam_client.configure_bridge(host, code);
    }, [&] { return steam_client.take_bridge_notice(); });
    ui.set_forget_host_callback([&](const SavedHost& host) { return steam_client.forget_host(host); });
    ui.set_net_test_callback([&]() {
        steam_client.start_network_test();
    });
    ui.set_disconnect_callback([&]() {
        steam_client.stop();
    });
    ui.set_quit_game_callback([&]() {
        steam_client.send_quit_game();
    });
    ui.set_guide_pulse_callback([&]() {
        steam_client.send_guide_pulse();
    });
    ui.set_focus_lost_callback([&]() {
        steam_client.on_focus_lost();
    });
    ui.set_focus_gained_callback([&]() {
        steam_client.on_focus_gained();
    });
    ui.set_fast_input_callback([&]() {
        steam_client.poll_fast_input();
    });
    ui.set_touch_callback([&](int kind, uint64_t fid, float x, float y) {
        steam_client.send_touch_event(kind, fid, x, y);
    });
    ui.set_manual_ip_callback([&](const std::string& ip) {
        steam_client.ping_manual_ip(ip);
    });
    steam_client.set_controller_getter([&]() {
        return ui.controller();
    });
    ui.set_sdl_event_callback([&](const SDL_Event& ev) {
        steam_client.handle_sdl_event(ev);
    });
    ui.set_frame_waiter([&](int ms) {
        return steam_client.wait_for_video_frame(ms);
    });
    ui.set_frame_upload([&](uint16_t id, bool complete) {
        steam_client.report_frame_upload(id, complete);
    });
    ui.set_frame_result([&](uint16_t id, bool submitted) {
        steam_client.report_frame_result(id, submitted);
    });
    ui.set_frame_consumer([&](DecodedFrameNV12& out) {
        return steam_client.consume_video_frame(out);
    });
    ui.set_host_disconnected_checker([&]() {
        return steam_client.take_host_disconnected();
    });
    ui.set_reconnect_checker([&]() { return steam_client.take_reconnect_started(); });
    ui.set_wake_callback([&](const SavedHost& host) { return steam_client.wake_host(host); });
    ui.set_desktop_failed_checker([&]() {
        return steam_client.take_desktop_capture_failed();
    });

    if (ui.init()) {
        if (!config.first_run && !ui.launch_home_game()) {
            steam_client.start_discovery_only();
        }
        const auto log_flush_interval = std::chrono::seconds(1);
        auto next_log_flush = std::chrono::steady_clock::now() + log_flush_interval;
        while (true) {
            steam_client.tick();
            if (!ui.poll_and_render()) {
                break;
            }
            const auto now = std::chrono::steady_clock::now();
            if (now >= next_log_flush) {
                logger.flush();
                next_log_flush = now + log_flush_interval;
            }
        }
        steam_client.stop();
        ui.shutdown();
    }

    logger.info("=== SwitchLink exited cleanly ===");
    logger.flush();
    Platform::shutdown();
    return 0;
}
